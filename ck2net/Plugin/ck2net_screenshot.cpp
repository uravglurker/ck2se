// POST /game/screenshot core: path rules, resampling, the ABI 168 submit/poll/cancel state
// machine and the plugin worker that encodes and writes the PNG off the game thread.
#include <windows.h>

#include "ck2net_screenshot.h"

#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <cwctype>

namespace ck2net {

namespace {

enum class Phase : int { Idle = 0, Armed = 1, Encoding = 2, Done = 3 };

struct Job {
    int id;
    int mode;
    ScreenshotPath path;
    int sourceWidth;
    int sourceHeight;
    int outWidth;
    int outHeight;
    unsigned char* pixels;
    int failure;
    unsigned long long pngBytes;
};

SRWLOCK g_lock = SRWLOCK_INIT;
CONDITION_VARIABLE g_workerCv = CONDITION_VARIABLE_INIT;
Phase g_phase = Phase::Idle;
Job g_job{};
int g_nextJobId = 1;
bool g_workerStarted = false;

std::atomic<bool> g_captureArmed{false};
std::atomic<bool> g_rendererReady{false};
std::atomic<bool> g_deviceCooperative{false};
std::atomic<const ScreenshotBackend*> g_backend{nullptr};

ScreenshotUserDirectoryFn g_userDirectorySource = nullptr;
ScreenshotLogFn g_logHandler = nullptr;

char g_testUserDir[1024] = {};
char g_testGameDir[1024] = {};
int g_fakeObserveValid = 0;
int g_fakeObserveCooperative = 0;
int g_fakeCaptureFailure = 0;
int g_fakeFrameWidth = 0;
int g_fakeFrameHeight = 0;
unsigned char* g_fakeFrame = nullptr;

void LogLine(int level, const char* format, ...) noexcept {
    if (g_logHandler == nullptr) return;
    char text[512];
    va_list arguments;
    va_start(arguments, format);
    const int written = std::vsnprintf(text, sizeof(text), format, arguments);
    va_end(arguments);
    if (written < 0) return;
    text[sizeof(text) - 1] = '\0';
    g_logHandler(level, text);
}

bool IsAsciiLetterW(wchar_t c) noexcept {
    return (c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z');
}

bool Utf8ToWide(const char* utf8, wchar_t* out, std::size_t capacity) noexcept {
    if (utf8 == nullptr || out == nullptr || capacity == 0) return false;
    out[0] = L'\0';
    const int written = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8, -1, out,
                                            static_cast<int>(capacity));
    return written > 0 && static_cast<std::size_t>(written) <= capacity;
}

void WideToUtf8(const wchar_t* wide, char* out, std::size_t capacity) noexcept {
    if (out == nullptr || capacity == 0) return;
    out[0] = '\0';
    if (wide == nullptr) return;
    if (WideCharToMultiByte(CP_UTF8, 0, wide, -1, out, static_cast<int>(capacity), nullptr,
                            nullptr) <= 0)
        out[0] = '\0';
}

void StripTrailingSeparators(wchar_t* path) noexcept {
    std::size_t length = std::wcslen(path);
    while (length > 3 && (path[length - 1] == L'\\' || path[length - 1] == L'/'))
        path[--length] = L'\0';
}

bool IsAtOrUnderPathW(const wchar_t* path, const wchar_t* root) noexcept {
    if (path == nullptr || root == nullptr || root[0] == L'\0') return false;
    wchar_t r[kScreenshotWideMax];
    wchar_t p[kScreenshotWideMax];
    if (std::wcslen(root) >= kScreenshotWideMax || std::wcslen(path) >= kScreenshotWideMax)
        return false;
    wcscpy_s(r, root);
    wcscpy_s(p, path);
    StripTrailingSeparators(r);
    StripTrailingSeparators(p);
    const std::size_t rootLength = std::wcslen(r);
    const std::size_t pathLength = std::wcslen(p);
    if (rootLength == 0 || pathLength < rootLength) return false;
    if (_wcsnicmp(p, r, rootLength) != 0) return false;
    if (pathLength == rootLength) return true;
    return r[rootLength - 1] == L'\\' || p[rootLength] == L'\\';
}

bool CheckPathNoReparse(const wchar_t* base, const wchar_t* target) noexcept {
    const std::size_t baseLength = std::wcslen(base);
    const std::size_t targetLength = std::wcslen(target);
    if (baseLength == 0 || baseLength >= kScreenshotWideMax || targetLength >= kScreenshotWideMax)
        return false;
    const bool driveRoot = baseLength == 3 && base[1] == L':' && base[2] == L'\\';
    if (!driveRoot) {
        const DWORD attributes = GetFileAttributesW(base);
        if (attributes != INVALID_FILE_ATTRIBUTES &&
            (attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0)
            return false;
    }
    if (targetLength < baseLength || _wcsnicmp(target, base, baseLength) != 0) return false;
    wchar_t prefix[kScreenshotWideMax];
    std::memcpy(prefix, base, (baseLength + 1) * sizeof(wchar_t));
    std::size_t length = baseLength;
    std::size_t position = baseLength;
    while (position < targetLength) {
        while (position < targetLength && target[position] == L'\\') ++position;
        if (position >= targetLength) break;
        const std::size_t segmentStart = position;
        while (position < targetLength && target[position] != L'\\') ++position;
        const std::size_t segmentLength = position - segmentStart;
        if (length + 1 + segmentLength >= kScreenshotWideMax) return false;
        if (prefix[length - 1] != L'\\') prefix[length++] = L'\\';
        std::memcpy(prefix + length, target + segmentStart, segmentLength * sizeof(wchar_t));
        length += segmentLength;
        prefix[length] = L'\0';
        const DWORD attributes = GetFileAttributesW(prefix);
        if (attributes == INVALID_FILE_ATTRIBUTES) break;
        if ((attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0) return false;
    }
    return true;
}

bool IsReservedSegment(const wchar_t* segment, std::size_t length) noexcept {
    std::size_t stemLength = length;
    for (std::size_t index = 0; index < length; ++index) {
        if (segment[index] == L'.') {
            stemLength = index;
            break;
        }
    }
    while (stemLength > 0 && segment[stemLength - 1] == L' ') --stemLength;
    if (stemLength == 0 || stemLength >= 8) return false;
    wchar_t upper[8];
    for (std::size_t index = 0; index < stemLength; ++index)
        upper[index] = static_cast<wchar_t>(std::towupper(segment[index]));
    upper[stemLength] = L'\0';
    static const wchar_t* const kReserved[] = {
        L"CON", L"PRN", L"AUX", L"NUL",
        L"COM1", L"COM2", L"COM3", L"COM4", L"COM5", L"COM6", L"COM7", L"COM8", L"COM9",
        L"LPT1", L"LPT2", L"LPT3", L"LPT4", L"LPT5", L"LPT6", L"LPT7", L"LPT8", L"LPT9",
    };
    for (const wchar_t* name : kReserved) {
        if (_wcsicmp(upper, name) == 0) return true;
    }
    return false;
}

bool ValidatePathWide(const wchar_t* raw, bool* absolute, wchar_t* normalized,
                      std::size_t capacity) noexcept {
    const std::size_t length = std::wcslen(raw);
    if (length == 0 || length >= capacity) return false;
    if (length <= 4 || _wcsicmp(raw + length - 4, L".png") != 0) return false;
    const bool isAbsolute =
        length >= 3 && IsAsciiLetterW(raw[0]) && raw[1] == L':' &&
        (raw[2] == L'\\' || raw[2] == L'/');
    if (!isAbsolute && (raw[0] == L'\\' || raw[0] == L'/')) return false;
    for (std::size_t index = 0; index < length; ++index) {
        const wchar_t c = raw[index];
        if (c < 0x20 || c == 0x7f) return false;
        if (c == L'*' || c == L'?' || c == L'"' || c == L'<' || c == L'>' || c == L'|')
            return false;
        if (c == L':' && !(isAbsolute && index == 1)) return false;
    }
    for (std::size_t index = 0; index < length; ++index)
        normalized[index] = raw[index] == L'/' ? L'\\' : raw[index];
    normalized[length] = L'\0';
    std::size_t position = isAbsolute ? 3 : 0;
    if (position >= length) return false;
    while (position < length) {
        const std::size_t segmentStart = position;
        while (position < length && normalized[position] != L'\\') ++position;
        const std::size_t segmentLength = position - segmentStart;
        if (segmentLength == 0) return false;
        const wchar_t* segment = normalized + segmentStart;
        if ((segmentLength == 1 && segment[0] == L'.') ||
            (segmentLength == 2 && segment[0] == L'.' && segment[1] == L'.'))
            return false;
        if (IsReservedSegment(segment, segmentLength)) return false;
        if (position < length) {
            ++position;
            if (position >= length) return false;
        }
    }
    *absolute = isAbsolute;
    return true;
}

bool GetGameInstallDirW(wchar_t* out, std::size_t capacity) noexcept {
    out[0] = L'\0';
    if (g_testGameDir[0] != '\0')
        return Utf8ToWide(g_testGameDir, out, capacity);
    wchar_t exe[kScreenshotWideMax * 2];
    const DWORD length =
        GetModuleFileNameW(nullptr, exe, static_cast<DWORD>(sizeof(exe) / sizeof(exe[0])));
    if (length == 0 || length >= sizeof(exe) / sizeof(exe[0])) return false;
    std::size_t slash = length;
    while (slash > 0 && exe[slash - 1] != L'\\' && exe[slash - 1] != L'/') --slash;
    if (slash == 0) return false;
    while (slash > 3 && (exe[slash - 1] == L'\\' || exe[slash - 1] == L'/')) --slash;
    if (slash + 1 > capacity) return false;
    std::memcpy(out, exe, slash * sizeof(wchar_t));
    out[slash] = L'\0';
    return true;
}

int GetActiveUserDirW(wchar_t* out, std::size_t capacity) noexcept {
    out[0] = L'\0';
    bool converted = false;
    if (g_testUserDir[0] != '\0') {
        converted = Utf8ToWide(g_testUserDir, out, capacity);
    } else if (g_userDirectorySource != nullptr) {
        char utf8[2048] = {};
        const std::uint32_t bytes =
            g_userDirectorySource(utf8, static_cast<std::uint32_t>(sizeof(utf8) - 16));
        if (bytes > 0 && bytes < sizeof(utf8) - 16 && utf8[0] != '\0') {
            const int written =
                MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8, static_cast<int>(bytes),
                                    out, static_cast<int>(capacity - 1));
            if (written > 0 && static_cast<std::size_t>(written) < capacity) {
                out[written] = L'\0';
                converted = true;
            }
        }
    }
    if (!converted) return kScreenshotUserDirUnavailable;
    StripTrailingSeparators(out);
    if (!(std::wcslen(out) >= 3 && IsAsciiLetterW(out[0]) && out[1] == L':' &&
          out[2] == L'\\'))
        return kScreenshotUserDirUnavailable;
    return 0;
}

void FakeObserve(void* /*graphics*/, bool* rendererValid, bool* deviceCooperative) noexcept {
    if (rendererValid != nullptr) *rendererValid = g_fakeObserveValid != 0;
    if (deviceCooperative != nullptr) *deviceCooperative = g_fakeObserveCooperative != 0;
}

int FakeCapture(void* /*graphics*/, int* width, int* height, unsigned char** bgra) noexcept {
    if (g_fakeCaptureFailure != 0) return g_fakeCaptureFailure;
    if (g_fakeFrameWidth <= 0 || g_fakeFrameHeight <= 0 || g_fakeFrame == nullptr)
        return kScreenshotCaptureFailed;
    const std::size_t bytes = static_cast<std::size_t>(g_fakeFrameWidth) *
                              static_cast<std::size_t>(g_fakeFrameHeight) * 4u;
    auto* copy = static_cast<unsigned char*>(std::malloc(bytes));
    if (copy == nullptr) return kScreenshotCaptureFailed;
    std::memcpy(copy, g_fakeFrame, bytes);
    *width = g_fakeFrameWidth;
    *height = g_fakeFrameHeight;
    *bgra = copy;
    return 0;
}

const ScreenshotBackend g_fakeBackend{&FakeObserve, &FakeCapture};

void ResizeLine(const unsigned char* sourceBase, std::size_t sourceStride,
                unsigned char* destinationBase, std::size_t destinationStride, int sourceCount,
                int destinationCount) noexcept {
    if (destinationCount < sourceCount) {
        for (int index = 0; index < destinationCount; ++index) {
            const long long start = static_cast<long long>(index) * sourceCount;
            const long long end = static_cast<long long>(index + 1) * sourceCount;
            long long sums[4] = {0, 0, 0, 0};
            const long long first = start / destinationCount;
            const long long last = (end - 1) / destinationCount;
            for (long long pixel = first; pixel <= last; ++pixel) {
                const long long pixelStart = pixel * destinationCount;
                const long long pixelEnd = (pixel + 1) * destinationCount;
                const long long low = start > pixelStart ? start : pixelStart;
                const long long high = end < pixelEnd ? end : pixelEnd;
                const long long weight = high - low;
                if (weight <= 0) continue;
                const unsigned char* source =
                    sourceBase + static_cast<std::size_t>(pixel) * sourceStride;
                for (int channel = 0; channel < 4; ++channel)
                    sums[channel] += static_cast<long long>(source[channel]) * weight;
            }
            unsigned char* destination =
                destinationBase + static_cast<std::size_t>(index) * destinationStride;
            for (int channel = 0; channel < 4; ++channel) {
                long long value = (sums[channel] + sourceCount / 2) / sourceCount;
                if (value < 0) value = 0;
                if (value > 255) value = 255;
                destination[channel] = static_cast<unsigned char>(value);
            }
        }
        return;
    }

    const long long maxFixed = static_cast<long long>(sourceCount - 1) * 65536;
    for (int index = 0; index < destinationCount; ++index) {
        const long long numerator =
            (static_cast<long long>(2 * index + 1) * sourceCount) - destinationCount;
        long long fixed = 0;
        if (numerator > 0)
            fixed = (numerator * 65536) / (static_cast<long long>(2) * destinationCount);
        if (fixed < 0) fixed = 0;
        if (fixed > maxFixed) fixed = maxFixed;
        int left = static_cast<int>(fixed >> 16);
        int fraction = static_cast<int>(fixed & 0xFFFF);
        if (left >= sourceCount - 1) {
            left = sourceCount - 1;
            fraction = 0;
        }
        int right = left + 1 < sourceCount ? left + 1 : sourceCount - 1;
        const unsigned char* a = sourceBase + static_cast<std::size_t>(left) * sourceStride;
        const unsigned char* b = sourceBase + static_cast<std::size_t>(right) * sourceStride;
        unsigned char* destination =
            destinationBase + static_cast<std::size_t>(index) * destinationStride;
        for (int channel = 0; channel < 4; ++channel) {
            const int value = static_cast<int>(a[channel]) * (65536 - fraction) +
                              static_cast<int>(b[channel]) * fraction;
            int rounded = (value + 32768) >> 16;
            if (rounded < 0) rounded = 0;
            if (rounded > 255) rounded = 255;
            destination[channel] = static_cast<unsigned char>(rounded);
        }
    }
}

DWORD WINAPI WorkerThreadProc(LPVOID parameter) noexcept;

bool EnsureWorkerLocked() noexcept {
    if (g_workerStarted) return true;
    HANDLE thread = CreateThread(nullptr, 0, &WorkerThreadProc, nullptr, 0, nullptr);
    if (thread == nullptr) {
        LogLine(2, "screenshot: the PNG worker thread could not start (%lu)", GetLastError());
        return false;
    }
    CloseHandle(thread);
    g_workerStarted = true;
    return true;
}

DWORD WINAPI WorkerThreadProc(LPVOID /*parameter*/) noexcept {
    AcquireSRWLockExclusive(&g_lock);
    for (;;) {
        while (g_phase != Phase::Encoding)
            SleepConditionVariableSRW(&g_workerCv, &g_lock, INFINITE, 0);

        const int jobId = g_job.id;
        const int mode = g_job.mode;
        const ScreenshotPath path = g_job.path;
        const int sourceWidth = g_job.sourceWidth;
        const int sourceHeight = g_job.sourceHeight;
        unsigned char* pixels = g_job.pixels;
        g_job.pixels = nullptr;
        ReleaseSRWLockExclusive(&g_lock);

        int outWidth = 0;
        int outHeight = 0;
        int failure = 0;
        unsigned long long bytes = 0;
        long hr = 0;
        unsigned long win32Error = 0;
        int failStage = 0;

        if (pixels == nullptr || sourceWidth <= 0 || sourceHeight <= 0) {
            failure = kScreenshotWriteFailed;
            failStage = 1;
            hr = static_cast<long>(E_UNEXPECTED);
        } else {
            ScreenshotLayout layout{};
            ScreenshotComputeLayout(mode, sourceWidth, sourceHeight, &layout);
            const std::size_t outputBytes = static_cast<std::size_t>(layout.outWidth) *
                                            static_cast<std::size_t>(layout.outHeight) * 4u;
            auto* output = static_cast<unsigned char*>(std::malloc(outputBytes));
            if (output == nullptr) {
                failure = kScreenshotWriteFailed;
                failStage = 1;
                hr = static_cast<long>(E_OUTOFMEMORY);
            } else if (!ScreenshotResample(pixels, sourceWidth, sourceHeight, output, layout)) {
                std::free(output);
                output = nullptr;
                failure = kScreenshotWriteFailed;
                failStage = 1;
                hr = static_cast<long>(E_OUTOFMEMORY);
            } else {
                std::free(pixels);
                pixels = nullptr;
                if (path.createRoot != 0) CreateDirectoryW(path.root, nullptr);
                const int written = WriteScreenshotPngAtomic(path.target, layout.outWidth,
                                                             layout.outHeight, output, &bytes,
                                                             &hr, &win32Error);
                std::free(output);
                output = nullptr;
                if (written != 0) {
                    failure = kScreenshotWriteFailed;
                    failStage = written;
                } else {
                    outWidth = layout.outWidth;
                    outHeight = layout.outHeight;
                }
            }
        }
        if (pixels != nullptr) std::free(pixels);

        // Publish only if this job still owns the slot: a cancel/done-reap may have freed it
        // while this worker was encoding, and the stale result must not clobber a newer job.
        AcquireSRWLockExclusive(&g_lock);
        const bool owner = g_phase == Phase::Encoding && g_job.id == jobId;
        if (owner) {
            g_job.outWidth = outWidth;
            g_job.outHeight = outHeight;
            g_job.pngBytes = bytes;
            g_job.failure = failure;
            g_phase = Phase::Done;
        }
        ReleaseSRWLockExclusive(&g_lock);

        if (owner && failure != 0) {
            char targetUtf8[512];
            WideToUtf8(path.target, targetUtf8, sizeof(targetUtf8));
            LogLine(1,
                    "screenshot: write failed for '%s' (stage=%d hr=0x%08lX error=%lu) - 500",
                    targetUtf8, failStage, static_cast<unsigned long>(hr), win32Error);
        }

        AcquireSRWLockExclusive(&g_lock);
    }
}

unsigned char SubmitScreenshot(int mode, const char* pathUtf8, int* out) noexcept {
    if (out == nullptr) return kScreenshotInvalid;
    for (int index = 0; index < 8; ++index) out[index] = 0;
    if (mode < kScreenshotModeNative || mode > kScreenshotMode1080p) return kScreenshotInvalid;
    if (pathUtf8 == nullptr) return kScreenshotInvalid;
    if (std::strlen(pathUtf8) == 0 || std::strlen(pathUtf8) > kScreenshotPathMax) {
        LogLine(1, "screenshot: refused path (empty or longer than 512 bytes) - 400");
        return kScreenshotPathRefused;
    }

    AcquireSRWLockExclusive(&g_lock);
    const bool busy = g_phase == Phase::Armed || g_phase == Phase::Encoding;
    ReleaseSRWLockExclusive(&g_lock);
    if (busy) return kScreenshotBusy;

    ScreenshotPath resolved{};
    const int resolution = ResolveScreenshotPath(pathUtf8, &resolved);
    if (resolution != 0) {
        char shown[160];
        std::snprintf(shown, sizeof(shown), "%s", pathUtf8);
        LogLine(1, "screenshot: refused path '%s' (%d) - 400", shown, resolution);
        return static_cast<unsigned char>(resolution);
    }

    AcquireSRWLockExclusive(&g_lock);
    if (g_phase == Phase::Armed || g_phase == Phase::Encoding) {
        ReleaseSRWLockExclusive(&g_lock);
        return kScreenshotBusy;
    }
    if (g_phase == Phase::Done) {
        // Reap an unclaimed Done slot; monotonic job ids make a stale poll of it unknown.
        if (g_job.pixels != nullptr) std::free(g_job.pixels);
        std::memset(&g_job, 0, sizeof(g_job));
        g_phase = Phase::Idle;
    }
    if (!g_rendererReady.load(std::memory_order_acquire)) {
        ReleaseSRWLockExclusive(&g_lock);
        return kScreenshotRendererUnavailable;
    }
    if (!g_deviceCooperative.load(std::memory_order_acquire)) {
        ReleaseSRWLockExclusive(&g_lock);
        return kScreenshotDeviceLost;
    }
    if (!EnsureWorkerLocked()) {
        ReleaseSRWLockExclusive(&g_lock);
        return kScreenshotInvalid;
    }
    if (g_job.pixels != nullptr) std::free(g_job.pixels);
    std::memset(&g_job, 0, sizeof(g_job));
    const int id = g_nextJobId;
    ++g_nextJobId;
    if (g_nextJobId <= 0) g_nextJobId = 1;
    g_job.id = id;
    g_job.mode = mode;
    g_job.path = resolved;
    g_phase = Phase::Armed;
    g_captureArmed.store(true, std::memory_order_release);
    out[0] = id;
    ReleaseSRWLockExclusive(&g_lock);
    return kScreenshotAccepted;
}

unsigned char PollScreenshot(int jobId, int* out) noexcept {
    if (out == nullptr) return kScreenshotInvalid;
    for (int index = 0; index < 8; ++index) out[index] = 0;
    AcquireSRWLockExclusive(&g_lock);
    if (g_phase == Phase::Idle || g_job.id != jobId) {
        ReleaseSRWLockExclusive(&g_lock);
        return kScreenshotUnknownJob;
    }
    if (g_phase == Phase::Armed || g_phase == Phase::Encoding) {
        ReleaseSRWLockExclusive(&g_lock);
        return kScreenshotPending;
    }
    const int failure = g_job.failure;
    if (failure == 0) {
        out[0] = g_job.id;
        out[1] = g_job.outWidth;
        out[2] = g_job.outHeight;
        out[3] = g_job.sourceWidth;
        out[4] = g_job.sourceHeight;
        out[5] = static_cast<int>(g_job.pngBytes);
        out[6] = g_job.mode;
        out[7] = 0;
    }
    if (g_job.pixels != nullptr) std::free(g_job.pixels);
    std::memset(&g_job, 0, sizeof(g_job));
    g_phase = Phase::Idle;
    ReleaseSRWLockExclusive(&g_lock);
    return static_cast<unsigned char>(failure);
}

// Safe from any thread: it only touches the plugin job slot under g_lock (never the engine,
// D3D or renderer), so a stalled pump or aborted HTTP request can still abandon the slot.
unsigned char CancelScreenshot(int jobId) noexcept {
    AcquireSRWLockExclusive(&g_lock);
    if (g_phase == Phase::Idle || g_job.id != jobId) {
        ReleaseSRWLockExclusive(&g_lock);
        return 1;
    }
    const unsigned char status = g_phase == Phase::Armed ? 0 : 2;
    if (g_phase == Phase::Armed) g_captureArmed.store(false, std::memory_order_release);
    if (g_job.pixels != nullptr) std::free(g_job.pixels);
    std::memset(&g_job, 0, sizeof(g_job));
    g_phase = Phase::Idle;
    ReleaseSRWLockExclusive(&g_lock);
    return status;
}

}  // namespace

void SetScreenshotActiveUserDirectorySource(ScreenshotUserDirectoryFn source) noexcept {
    g_userDirectorySource = source;
}

void SetScreenshotLogHandler(ScreenshotLogFn handler) noexcept {
    g_logHandler = handler;
}

void ScreenshotSetBackend(const ScreenshotBackend* backend) noexcept {
    g_backend.store(backend, std::memory_order_release);
}

void ScreenshotOnPresent(void* graphics) noexcept {
    const ScreenshotBackend* backend = g_backend.load(std::memory_order_acquire);
    bool rendererValid = false;
    bool deviceCooperative = false;
    if (backend != nullptr && backend->observe != nullptr)
        backend->observe(graphics, &rendererValid, &deviceCooperative);
    if (rendererValid) {
        g_rendererReady.store(true, std::memory_order_release);
        g_deviceCooperative.store(deviceCooperative, std::memory_order_release);
    } else {
        g_deviceCooperative.store(false, std::memory_order_release);
    }

    if (!g_captureArmed.load(std::memory_order_acquire)) return;
    AcquireSRWLockExclusive(&g_lock);
    if (g_phase == Phase::Armed) {
        if (!rendererValid || !deviceCooperative) {
            g_job.failure = kScreenshotPollDeviceLost;
            g_phase = Phase::Done;
            g_captureArmed.store(false, std::memory_order_release);
            LogLine(1, "screenshot: the renderer is lost or resetting at Present - 503");
        } else {
            int width = 0;
            int height = 0;
            unsigned char* pixels = nullptr;
            const int code = backend != nullptr && backend->capture != nullptr
                                 ? backend->capture(graphics, &width, &height, &pixels)
                                 : static_cast<int>(kScreenshotCaptureFailed);
            if (code != 0 || pixels == nullptr || width <= 0 || height <= 0 || width > 16384 ||
                height > 16384 ||
                static_cast<long long>(width) * static_cast<long long>(height) >
                    64ll * 1024ll * 1024ll) {
                if (pixels != nullptr) std::free(pixels);
                const bool backendReported = code != 0 && backend != nullptr &&
                                             backend->capture != nullptr;
                g_job.failure = code == static_cast<int>(kScreenshotPollDeviceLost)
                                    ? static_cast<int>(kScreenshotPollDeviceLost)
                                    : static_cast<int>(kScreenshotCaptureFailed);
                g_phase = Phase::Done;
                g_captureArmed.store(false, std::memory_order_release);
                if (!backendReported)
                    LogLine(1, "screenshot: the frame capture returned an invalid frame - 500");
            } else {
                g_job.sourceWidth = width;
                g_job.sourceHeight = height;
                g_job.pixels = pixels;
                g_phase = Phase::Encoding;
                g_captureArmed.store(false, std::memory_order_release);
                WakeConditionVariable(&g_workerCv);
            }
        }
    }
    ReleaseSRWLockExclusive(&g_lock);
}

unsigned char __cdecl CaptureScreenshot(int op, int jobId, int mode, const char* pathUtf8,
                                        int* out) noexcept {
    if (op == kScreenshotOpSubmit) return SubmitScreenshot(mode, pathUtf8, out);
    if (op == kScreenshotOpPoll) return PollScreenshot(jobId, out);
    if (op == kScreenshotOpCancel) return CancelScreenshot(jobId);
    return kScreenshotInvalid;
}

int ResolveScreenshotPath(const char* utf8Path, ScreenshotPath* out) noexcept {
    if (out == nullptr || utf8Path == nullptr) return kScreenshotPathRefused;
    std::memset(out, 0, sizeof(*out));
    const std::size_t length = std::strlen(utf8Path);
    if (length == 0 || length > kScreenshotPathMax) return kScreenshotPathRefused;

    wchar_t raw[kScreenshotWideMax];
    if (!Utf8ToWide(utf8Path, raw, kScreenshotWideMax)) return kScreenshotPathRefused;
    bool absolute = false;
    wchar_t normalized[kScreenshotWideMax];
    if (!ValidatePathWide(raw, &absolute, normalized, kScreenshotWideMax))
        return kScreenshotPathRefused;

    wchar_t gameDir[kScreenshotWideMax];
    if (!GetGameInstallDirW(gameDir, kScreenshotWideMax)) return kScreenshotPathRefused;

    if (absolute) {
        wchar_t full[kScreenshotWideMax];
        const DWORD written =
            GetFullPathNameW(normalized, static_cast<DWORD>(kScreenshotWideMax), full, nullptr);
        if (written == 0 || written >= kScreenshotWideMax) return kScreenshotPathRefused;
        if (!(written >= 3 && IsAsciiLetterW(full[0]) && full[1] == L':' && full[2] == L'\\'))
            return kScreenshotPathRefused;
        if (IsAtOrUnderPathW(full, gameDir)) return kScreenshotPathRefused;
        const wchar_t driveRoot[4] = {full[0], L':', L'\\', L'\0'};
        if (!CheckPathNoReparse(driveRoot, full)) return kScreenshotPathRefused;
        wcscpy_s(out->target, full);
        return 0;
    }

    wchar_t userDir[kScreenshotWideMax];
    const int userResult = GetActiveUserDirW(userDir, kScreenshotWideMax);
    if (userResult != 0) return userResult;
    if (std::wcslen(userDir) + std::wcslen(L"\\Screenshots") >= kScreenshotWideMax)
        return kScreenshotPathRefused;
    wchar_t root[kScreenshotWideMax];
    if (swprintf_s(root, L"%ls\\Screenshots", userDir) < 0) return kScreenshotPathRefused;
    // No filesystem side effect on the game thread: the worker creates the folder only once a
    // frame has actually been captured and the PNG is being written.
    const DWORD rootAttributes = GetFileAttributesW(root);
    if (rootAttributes != INVALID_FILE_ATTRIBUTES &&
        (rootAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0)
        return kScreenshotPathRefused;
    if (std::wcslen(root) + 1 + std::wcslen(normalized) >= kScreenshotWideMax)
        return kScreenshotPathRefused;
    wchar_t target[kScreenshotWideMax];
    if (swprintf_s(target, L"%ls\\%ls", root, normalized) < 0) return kScreenshotPathRefused;
    if (!CheckPathNoReparse(root, target)) return kScreenshotPathRefused;
    if (IsAtOrUnderPathW(target, gameDir)) return kScreenshotPathRefused;
    wcscpy_s(out->target, target);
    wcscpy_s(out->root, root);
    out->createRoot = 1;
    return 0;
}

void ScreenshotComputeLayout(int mode, int sourceWidth, int sourceHeight,
                             ScreenshotLayout* layout) noexcept {
    if (layout == nullptr) return;
    std::memset(layout, 0, sizeof(*layout));
    if (sourceWidth <= 0 || sourceHeight <= 0) return;
    if (mode == kScreenshotMode720p || mode == kScreenshotMode1080p) {
        const int targetWidth = mode == kScreenshotMode720p ? kScreenshot720Width
                                                             : kScreenshot1080Width;
        const int targetHeight = mode == kScreenshotMode720p ? kScreenshot720Height
                                                              : kScreenshot1080Height;
        layout->outWidth = targetWidth;
        layout->outHeight = targetHeight;
        long long destWidth = 0;
        long long destHeight = 0;
        if (static_cast<long long>(sourceWidth) * targetHeight >=
            static_cast<long long>(targetWidth) * sourceHeight) {
            destWidth = targetWidth;
            destHeight = (static_cast<long long>(sourceHeight) * targetWidth + sourceWidth / 2) /
                         sourceWidth;
            if (destHeight < 1) destHeight = 1;
            if (destHeight > targetHeight) destHeight = targetHeight;
        } else {
            destHeight = targetHeight;
            destWidth = (static_cast<long long>(sourceWidth) * targetHeight + sourceHeight / 2) /
                        sourceHeight;
            if (destWidth < 1) destWidth = 1;
            if (destWidth > targetWidth) destWidth = targetWidth;
        }
        layout->destWidth = static_cast<int>(destWidth);
        layout->destHeight = static_cast<int>(destHeight);
        layout->offsetX = (targetWidth - layout->destWidth) / 2;
        layout->offsetY = (targetHeight - layout->destHeight) / 2;
        return;
    }
    layout->outWidth = sourceWidth;
    layout->outHeight = sourceHeight;
    layout->destWidth = sourceWidth;
    layout->destHeight = sourceHeight;
    layout->offsetX = 0;
    layout->offsetY = 0;
}

bool ScreenshotResample(const unsigned char* source, int sourceWidth, int sourceHeight,
                        unsigned char* output, const ScreenshotLayout& layout) noexcept {
    if (source == nullptr || output == nullptr || sourceWidth <= 0 || sourceHeight <= 0 ||
        layout.outWidth <= 0 || layout.outHeight <= 0 || layout.destWidth <= 0 ||
        layout.destHeight <= 0 || layout.offsetX < 0 || layout.offsetY < 0 ||
        layout.offsetX + layout.destWidth > layout.outWidth ||
        layout.offsetY + layout.destHeight > layout.outHeight)
        return false;
    const std::size_t outputPixels =
        static_cast<std::size_t>(layout.outWidth) * static_cast<std::size_t>(layout.outHeight);
    for (std::size_t pixel = 0; pixel < outputPixels; ++pixel) {
        output[pixel * 4 + 0] = 0;
        output[pixel * 4 + 1] = 0;
        output[pixel * 4 + 2] = 0;
        output[pixel * 4 + 3] = 255;
    }
    if (layout.destWidth == sourceWidth && layout.destHeight == sourceHeight &&
        layout.offsetX == 0 && layout.offsetY == 0 && layout.outWidth == sourceWidth &&
        layout.outHeight == sourceHeight) {
        std::memcpy(output, source,
                    static_cast<std::size_t>(sourceWidth) * static_cast<std::size_t>(sourceHeight) *
                        4u);
        for (std::size_t pixel = 0; pixel < outputPixels; ++pixel)
            output[pixel * 4 + 3] = 255;
        return true;
    }
    const std::size_t scratchBytes = static_cast<std::size_t>(layout.destWidth) *
                                     static_cast<std::size_t>(sourceHeight) * 4u;
    auto* scratch = static_cast<unsigned char*>(std::malloc(scratchBytes));
    if (scratch == nullptr) return false;

    const std::size_t sourceRow = static_cast<std::size_t>(sourceWidth) * 4u;
    const std::size_t scratchRow = static_cast<std::size_t>(layout.destWidth) * 4u;
    for (int y = 0; y < sourceHeight; ++y) {
        ResizeLine(source + static_cast<std::size_t>(y) * sourceRow, 4,
                   scratch + static_cast<std::size_t>(y) * scratchRow, 4, sourceWidth,
                   layout.destWidth);
    }
    const std::size_t outputRow = static_cast<std::size_t>(layout.outWidth) * 4u;
    for (int x = 0; x < layout.destWidth; ++x) {
        ResizeLine(scratch + static_cast<std::size_t>(x) * 4u, scratchRow,
                   output + (static_cast<std::size_t>(layout.offsetY) * outputRow) +
                       static_cast<std::size_t>(layout.offsetX) * 4u +
                       static_cast<std::size_t>(x) * 4u,
                   outputRow, sourceHeight, layout.destHeight);
    }
    std::free(scratch);
    for (std::size_t pixel = 0; pixel < outputPixels; ++pixel)
        output[pixel * 4 + 3] = 255;
    return true;
}

void ScreenshotTestReset() noexcept {
    AcquireSRWLockExclusive(&g_lock);
    g_captureArmed.store(false, std::memory_order_release);
    if (g_job.pixels != nullptr) std::free(g_job.pixels);
    std::memset(&g_job, 0, sizeof(g_job));
    g_phase = Phase::Idle;
    ReleaseSRWLockExclusive(&g_lock);
    g_rendererReady.store(false, std::memory_order_release);
    g_deviceCooperative.store(false, std::memory_order_release);
    g_backend.store(&g_fakeBackend, std::memory_order_release);
    g_fakeObserveValid = 0;
    g_fakeObserveCooperative = 0;
    g_fakeCaptureFailure = 0;
    if (g_fakeFrame != nullptr) {
        std::free(g_fakeFrame);
        g_fakeFrame = nullptr;
    }
    g_fakeFrameWidth = 0;
    g_fakeFrameHeight = 0;
}

void ScreenshotTestSetUserDir(const char* utf8) noexcept {
    std::snprintf(g_testUserDir, sizeof(g_testUserDir), "%s", utf8 != nullptr ? utf8 : "");
}

void ScreenshotTestSetGameDir(const char* utf8) noexcept {
    std::snprintf(g_testGameDir, sizeof(g_testGameDir), "%s", utf8 != nullptr ? utf8 : "");
}

void ScreenshotTestSetFrame(int width, int height, const unsigned char* bgra) noexcept {
    if (g_fakeFrame != nullptr) {
        std::free(g_fakeFrame);
        g_fakeFrame = nullptr;
    }
    g_fakeFrameWidth = 0;
    g_fakeFrameHeight = 0;
    if (width <= 0 || height <= 0 || bgra == nullptr) return;
    const std::size_t bytes =
        static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4u;
    auto* copy = static_cast<unsigned char*>(std::malloc(bytes));
    if (copy == nullptr) return;
    std::memcpy(copy, bgra, bytes);
    g_fakeFrame = copy;
    g_fakeFrameWidth = width;
    g_fakeFrameHeight = height;
}

void ScreenshotTestSetCaptureFailure(int status) noexcept {
    g_fakeCaptureFailure = status;
}

int ScreenshotTestPhase() noexcept {
    AcquireSRWLockExclusive(&g_lock);
    const int phase = static_cast<int>(g_phase);
    ReleaseSRWLockExclusive(&g_lock);
    return phase;
}

void ScreenshotTestPresent(int rendererValid, int deviceCooperative) noexcept {
    g_fakeObserveValid = rendererValid;
    g_fakeObserveCooperative = deviceCooperative;
    ScreenshotOnPresent(nullptr);
}

}  // namespace ck2net
