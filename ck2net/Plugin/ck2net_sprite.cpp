// CK2NET sprite declarations and worker pipeline: validation, the pending queue rolled back
// with a rejected Configure, the content-window handoff to the worker FIFO, mod-root path
// resolution, decode/transform/strip on the worker thread, the completion list drained by
// SpriteTick and HasSprite.
#include "ck2net_internal.h"

#include <atomic>
#include <condition_variable>
#include <cstring>
#include <cwchar>
#include <cwctype>
#include <deque>
#include <exception>
#include <limits>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace ck2net {

namespace {

bool IsAsciiLetter(char c) noexcept {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

std::size_t CodePointCount(const char* text) noexcept {
    std::size_t count = 0;
    for (const unsigned char* cursor = reinterpret_cast<const unsigned char*>(text); *cursor != 0;
         ++cursor) {
        if ((*cursor & 0xC0) != 0x80) ++count;
    }
    return count;
}

}  // namespace

const char* SpriteNameProblem(const char* text) noexcept {
    if (text == nullptr) return "is null";
    const std::size_t length = std::strlen(text);
    if (length == 0) return "is empty";
    if (length > 511) return "is longer than 511 bytes";
    for (std::size_t index = 0; index < length; ++index) {
        const unsigned char c = static_cast<unsigned char>(text[index]);
        if (c == '/' || c == '\\')
            return "contains a path separator (it is a map key, not a path)";
        if (c < 0x21 || c > 0x7E)
            return "has a character outside printable ASCII 0x21..0x7E";
    }
    return nullptr;
}

const char* SpriteSourceProblem(const char* text) noexcept {
    if (text == nullptr) return "is null";
    const std::size_t length = std::strlen(text);
    if (length == 0) return "is empty";
    if (CodePointCount(text) > 512) return "is longer than 512 characters";
    if (length >= 2 && text[1] == ':' && IsAsciiLetter(text[0]))
        return "is rooted (drive letter) - it must be relative to the mod root";
    if (text[0] == '/' || text[0] == '\\')
        return "is rooted (leading separator) - it must be relative to the mod root";
    for (std::size_t index = 0; index < length; ++index) {
        const unsigned char c = static_cast<unsigned char>(text[index]);
        if (c < 0x20 || c == 0x7F) return "has a control character";
    }
    std::size_t start = 0;
    while (start <= length) {
        std::size_t end = start;
        while (end < length && text[end] != '/' && text[end] != '\\') ++end;
        if (end - start == 2 && text[start] == '.' && text[start + 1] == '.')
            return "has a '..' segment - it must stay under the mod root";
        if (end >= length) break;
        start = end + 1;
    }
    return nullptr;
}

}  // namespace ck2net

namespace ck2net_internal {

namespace {

struct PendingSprite {
    std::string modId;
    std::string name;
    std::string source;   // normalised to '/' for the log and the worker
    std::string modRoot;  // the configuring mod's root, captured at record time
    ck2net::SpriteOptions options{};
};

struct SpriteWorkItem {
    std::string modId;
    std::string name;
    std::string source;
    std::string modRoot;
    ck2net::SpriteOptions options{};
};

struct FinishedSprite {
    std::string modId;
    std::string name;
    std::string source;
    ck2net::SpriteStrip strip;
    bool playOnShow = true;
};

std::vector<PendingSprite> g_pendingSprites;  // game thread, rolled back with a Configure
std::vector<PendingSprite> g_workerSprites;   // handed to the worker (game thread view, HasSprite)
std::vector<std::string> g_registeredSprites;

std::mutex g_spriteMutex;
std::condition_variable g_spriteCv;
std::deque<SpriteWorkItem> g_spriteQueue;    // FIFO between ApplyPendingSprites and the worker
std::vector<FinishedSprite> g_spriteReady;   // completion list drained by SpriteTick
std::vector<std::string> g_spriteFailed;     // names whose job failed, drained by SpriteTick
bool g_spriteWorkerStarted = false;
bool g_spriteWorkerStop = false;
bool g_spriteWorkerBusy = false;
std::thread g_spriteWorkerThread;
std::atomic<bool> g_spriteShutdown{false};
#if defined(CK2NET_TEST_SEAMS)
char g_testSpriteGameDir[1024] = {};
#endif

void SetErrorText(std::string* error, const char* text) {
    if (error != nullptr) *error = text != nullptr ? text : "";
}

std::string NormalizeSource(const char* source) {
    std::string normalised(source != nullptr ? source : "");
    for (char& c : normalised) {
        if (c == '\\') c = '/';
    }
    return normalised;
}

bool ContainsName(const std::vector<PendingSprite>& values, const char* name) {
    for (const PendingSprite& value : values) {
        if (value.name == name) return true;
    }
    return false;
}

bool SpriteUtf8ToWide(const char* utf8, wchar_t* out, std::size_t capacity) {
    if (utf8 == nullptr || out == nullptr || capacity == 0) return false;
    out[0] = L'\0';
    const int written = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8, -1, out,
                                            static_cast<int>(capacity));
    return written > 0 && static_cast<std::size_t>(written) <= capacity;
}

bool IsAsciiLetterW(wchar_t c) noexcept {
    return (c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z');
}

void StripTrailingSeparatorsW(wchar_t* path) noexcept {
    std::size_t length = std::wcslen(path);
    while (length > 3 && (path[length - 1] == L'\\' || path[length - 1] == L'/'))
        path[--length] = L'\0';
}

bool IsAtOrUnderPathW(const wchar_t* path, const wchar_t* root) noexcept {
    if (path == nullptr || root == nullptr || root[0] == L'\0') return false;
    wchar_t r[kSpritePathWideMax];
    wchar_t p[kSpritePathWideMax];
    if (std::wcslen(root) >= kSpritePathWideMax || std::wcslen(path) >= kSpritePathWideMax)
        return false;
    wcscpy_s(r, root);
    wcscpy_s(p, path);
    StripTrailingSeparatorsW(r);
    StripTrailingSeparatorsW(p);
    const std::size_t rootLength = std::wcslen(r);
    const std::size_t pathLength = std::wcslen(p);
    if (rootLength == 0 || pathLength < rootLength) return false;
    if (_wcsnicmp(p, r, rootLength) != 0) return false;
    if (pathLength == rootLength) return true;
    return r[rootLength - 1] == L'\\' || p[rootLength] == L'\\';
}

// Every existing component from base down to target must be free of reparse points; the walk
// stops at the first component that does not exist (a missing file is the decoder's failure).
bool CheckPathNoReparseW(const wchar_t* base, const wchar_t* target) noexcept {
    const std::size_t baseLength = std::wcslen(base);
    const std::size_t targetLength = std::wcslen(target);
    if (baseLength == 0 || baseLength >= kSpritePathWideMax || targetLength >= kSpritePathWideMax)
        return false;
    const bool driveRoot = baseLength == 3 && base[1] == L':' && base[2] == L'\\';
    if (!driveRoot) {
        const DWORD attributes = GetFileAttributesW(base);
        if (attributes != INVALID_FILE_ATTRIBUTES &&
            (attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0)
            return false;
    }
    if (targetLength < baseLength || _wcsnicmp(target, base, baseLength) != 0) return false;
    wchar_t prefix[kSpritePathWideMax];
    std::memcpy(prefix, base, (baseLength + 1) * sizeof(wchar_t));
    std::size_t length = baseLength;
    std::size_t position = baseLength;
    while (position < targetLength) {
        while (position < targetLength && target[position] == L'\\') ++position;
        if (position >= targetLength) break;
        const std::size_t segmentStart = position;
        while (position < targetLength && target[position] != L'\\') ++position;
        const std::size_t segmentLength = position - segmentStart;
        if (length + 1 + segmentLength >= kSpritePathWideMax) return false;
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

bool IsReservedSegmentW(const wchar_t* segment, std::size_t length) noexcept {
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
        L"CON", L"PRN", L"AUX", L"NUL", L"COM1", L"COM2", L"COM3", L"COM4",
        L"COM5", L"COM6", L"COM7", L"COM8", L"COM9", L"LPT1", L"LPT2", L"LPT3",
        L"LPT4", L"LPT5", L"LPT6", L"LPT7", L"LPT8", L"LPT9",
    };
    for (const wchar_t* name : kReserved) {
        if (_wcsicmp(upper, name) == 0) return true;
    }
    return false;
}

bool ValidateSourceWide(const wchar_t* raw, wchar_t* normalized, std::size_t capacity,
                        std::string* error) {
    const std::size_t length = std::wcslen(raw);
    if (length == 0) {
        SetErrorText(error, "the source is empty");
        return false;
    }
    if (length >= capacity) {
        SetErrorText(error, "the source is too long");
        return false;
    }
    if ((length >= 2 && raw[1] == L':' && IsAsciiLetterW(raw[0])) || raw[0] == L'/' ||
        raw[0] == L'\\') {
        SetErrorText(error, "the source is rooted");
        return false;
    }
    for (std::size_t index = 0; index < length; ++index) {
        const wchar_t c = raw[index];
        if (c < 0x20 || c == 0x7f) {
            SetErrorText(error, "the source has a control character");
            return false;
        }
        if (c == L':' || c == L'*' || c == L'?' || c == L'"' || c == L'<' || c == L'>' ||
            c == L'|') {
            SetErrorText(error, "the source has an invalid character");
            return false;
        }
        normalized[index] = c == L'/' ? L'\\' : c;
    }
    normalized[length] = L'\0';
    std::size_t position = 0;
    while (position < length) {
        const std::size_t segmentStart = position;
        while (position < length && normalized[position] != L'\\') ++position;
        const std::size_t segmentLength = position - segmentStart;
        const wchar_t* segment = normalized + segmentStart;
        if (segmentLength == 0) {
            SetErrorText(error, "the source has an empty path segment");
            return false;
        }
        if (segmentLength == 1 && segment[0] == L'.') {
            SetErrorText(error, "the source has a '.' segment");
            return false;
        }
        if (segmentLength == 2 && segment[0] == L'.' && segment[1] == L'.') {
            SetErrorText(error, "the source has a '..' segment");
            return false;
        }
        if (IsReservedSegmentW(segment, segmentLength)) {
            SetErrorText(error, "the source names a reserved device");
            return false;
        }
        if (position < length) {
            ++position;
            if (position >= length) {
                SetErrorText(error, "the source ends with a separator");
                return false;
            }
        }
    }
    return true;
}

bool GetSpriteGameInstallDirW(wchar_t* out, std::size_t capacity) {
    out[0] = L'\0';
#if defined(CK2NET_TEST_SEAMS)
    if (g_testSpriteGameDir[0] != '\0')
        return SpriteUtf8ToWide(g_testSpriteGameDir, out, capacity);
#endif
    wchar_t exe[kSpritePathWideMax * 2];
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

const char* ImageStatusText(ck2net::ImageDecodeStatus status) noexcept {
    using ck2net::ImageDecodeStatus;
    switch (status) {
        case ImageDecodeStatus::Ok: return "ok";
        case ImageDecodeStatus::InvalidArgument: return "invalid argument";
        case ImageDecodeStatus::UnsupportedFormat: return "unsupported format";
        case ImageDecodeStatus::Malformed: return "malformed";
        case ImageDecodeStatus::LimitExceeded: return "limit exceeded";
        case ImageDecodeStatus::OutOfMemory: return "out of memory";
    }
    return "decode failed";
}

void PublishSpriteOutcome(const SpriteWorkItem& item, FinishedSprite* finished,
                          const char* failure) {
    if (finished != nullptr) {
        std::lock_guard<std::mutex> lock(g_spriteMutex);
        g_spriteReady.push_back(std::move(*finished));
        g_spriteWorkerBusy = false;
        return;
    }
    Log(1, "sprite '%s' (mod '%s'): source '%s' failed: %s - nothing registered",
        item.name.c_str(), item.modId.c_str(), item.source.c_str(), failure);
    std::lock_guard<std::mutex> lock(g_spriteMutex);
    g_spriteFailed.push_back(item.name);
    g_spriteWorkerBusy = false;
}

void ProcessSpriteWorkItem(const SpriteWorkItem& item) {
    std::string failure;
    ck2net::DecodedImage decoded;
    ck2net::SpriteStrip strip;
    bool built = false;
    try {
        wchar_t path[kSpritePathWideMax];
        if (!ResolveSpritePath(item.modRoot.c_str(), item.source.c_str(), path,
                               kSpritePathWideMax, &failure)) {
            failure = "path refused: " + failure;
        } else {
            const ck2net::ImageDecodeStatus status =
                ck2net::DecodeImageFile(path, &decoded, &failure);
            if (status != ck2net::ImageDecodeStatus::Ok) {
                failure = std::string(ImageStatusText(status)) +
                          (failure.empty() ? std::string() : " (" + failure + ")");
            } else if (!ck2net::ApplySpriteTransform(&decoded, item.options, &failure)) {
            } else if (ck2net::BuildSpriteStrip(decoded, item.options, &strip, &failure)) {
                built = true;
            }
        }
    } catch (const std::exception& exception) {
        failure = std::string("the worker failed: ") + exception.what();
    } catch (...) {
        failure = "the worker failed";
    }
    if (!built) {
        PublishSpriteOutcome(item, nullptr, failure.empty() ? "unknown failure" : failure.c_str());
        return;
    }
    FinishedSprite finished;
    finished.modId = item.modId;
    finished.name = item.name;
    finished.source = item.source;
    finished.playOnShow = (item.options.flags & ck2net::kSpriteFlagPlayOnShow) != 0;
    finished.strip = std::move(strip);
    PublishSpriteOutcome(item, &finished, nullptr);
}

void SpriteWorkerProc() {
    for (;;) {
        SpriteWorkItem item;
        {
            std::unique_lock<std::mutex> lock(g_spriteMutex);
            g_spriteCv.wait(lock, [] { return g_spriteWorkerStop || !g_spriteQueue.empty(); });
            if (g_spriteWorkerStop) return;
            item = std::move(g_spriteQueue.front());
            g_spriteQueue.pop_front();
            g_spriteWorkerBusy = true;
        }
        ProcessSpriteWorkItem(item);
    }
}

bool EnsureSpriteWorkerLocked() {
    if (g_spriteWorkerStarted) return true;
    try {
        g_spriteWorkerThread = std::thread(&SpriteWorkerProc);
    } catch (...) {
        return false;
    }
    g_spriteWorkerStarted = true;
    g_spriteWorkerStop = false;
    return true;
}

// Stops and joins the worker (when one ever started) and drops queued, finished and failed work.
void StopSpriteWorker() {
    std::thread joining;
    {
        std::lock_guard<std::mutex> lock(g_spriteMutex);
        g_spriteWorkerStop = true;
        g_spriteQueue.clear();
        joining.swap(g_spriteWorkerThread);
    }
    g_spriteCv.notify_all();
    if (joining.joinable()) {
        try {
            joining.join();
        } catch (...) {
        }
    }
    std::lock_guard<std::mutex> lock(g_spriteMutex);
    g_spriteWorkerStarted = false;
    g_spriteWorkerStop = false;
    g_spriteWorkerBusy = false;
    g_spriteQueue.clear();
    g_spriteReady.clear();
    g_spriteFailed.clear();
}

// The game-thread consumer of one finished job: the texture upload, the texture-slot
// registration and the sprite-type registration land here in the game-thread stage; this build
// holds the seam and drops the job.
void ConsumeFinishedSprite(FinishedSprite& job) noexcept {
    (void)job;
}

#if defined(CK2NET_TEST_SEAMS)
const FinishedSprite* FindReadySpriteLocked(const char* name) {
    if (name == nullptr) return nullptr;
    for (const FinishedSprite& job : g_spriteReady) {
        if (job.name == name) return &job;
    }
    return nullptr;
}
#endif

}  // namespace

unsigned char __cdecl TableDeclareSprite(const char* modId, const char* name,
                                         const char* source,
                                         const ck2net::SpriteOptions* options) {
    if (modId == nullptr || modId[0] == '\0') {
        Log(2, "a sprite declaration was made without a mod - refused");
        return 0;
    }
    if (name == nullptr || name[0] == '\0') {
        Log(2, "a sprite declaration (mod '%s') was made without a name - refused", modId);
        return 0;
    }
    if (g_currentMod[0] == '\0') {
        Log(2, "sprite '%s' (mod '%s') declared outside a mod's Configure - refused", name,
            modId);
        return 0;
    }
    if (source == nullptr || source[0] == '\0') {
        Log(2, "sprite '%s' (mod '%s'): the source is missing - refused", name, modId);
        return 0;
    }
    if (const char* problem = ck2net::SpriteNameProblem(name)) {
        Log(2, "sprite '%s' (mod '%s'): the name %s - refused", name, modId, problem);
        return 0;
    }
    if (const char* problem = ck2net::SpriteSourceProblem(source)) {
        Log(2, "sprite '%s' (mod '%s'): the source '%s' %s - refused", name, modId, source,
            problem);
        return 0;
    }
    if (options == nullptr) {
        Log(2, "sprite '%s' (mod '%s'): the options block is missing - refused", name, modId);
        return 0;
    }
    if (options->size < ck2net::kSpriteOptionsSize) {
        Log(2, "sprite '%s' (mod '%s'): the options block is %d bytes, need at least %d - refused",
            name, modId, options->size, ck2net::kSpriteOptionsSize);
        return 0;
    }
    if (options->version != ck2net::kSpriteOptionsVersion) {
        Log(2, "sprite '%s' (mod '%s'): options version %d is not supported - refused", name,
            modId, options->version);
        return 0;
    }
    if (options->reserved != 0) {
        Log(2, "sprite '%s' (mod '%s'): the options reserved word is not zero - refused", name,
            modId);
        return 0;
    }
    if (options->transformKind != 0) {
        Log(2, "sprite '%s' (mod '%s'): transformKind %d is not carried in this build - refused",
            name, modId, options->transformKind);
        return 0;
    }
    if (options->loopCount < -1) {
        Log(2, "sprite '%s' (mod '%s'): loop count %d is below -1 - refused", name, modId,
            options->loopCount);
        return 0;
    }
    if ((options->flags & ck2net::kSpriteFlagLoopCount) != 0 && options->loopCount < 0) {
        Log(2, "sprite '%s' (mod '%s'): loop count %d is negative with the loop flag set - refused",
            name, modId, options->loopCount);
        return 0;
    }

    PendingSprite pending;
    pending.modId = modId;
    pending.name = name;
    pending.source = NormalizeSource(source);
    pending.modRoot = g_currentModRoot;
    pending.options = *options;
    g_pendingSprites.push_back(std::move(pending));
    Log(0, "sprite '%s' (mod '%s'): recorded for the content window (source '%s')", name, modId,
        g_pendingSprites.back().source.c_str());
    return 1;
}

unsigned char __cdecl TableHasSprite(const char* name) {
    if (name == nullptr || name[0] == '\0') return 0;
    if (ContainsName(g_pendingSprites, name) || ContainsName(g_workerSprites, name)) return 1;
    for (const std::string& registered : g_registeredSprites) {
        if (registered == name) return 1;
    }
    return 0;
}

bool SpriteHasPending() noexcept {
    return !g_pendingSprites.empty();
}

std::size_t SpritePendingMark() noexcept {
    return g_pendingSprites.size();
}

std::size_t SpritePendingRollback(std::size_t keep) noexcept {
    if (g_pendingSprites.size() <= keep) return 0;
    const std::size_t dropped = g_pendingSprites.size() - keep;
    g_pendingSprites.resize(keep);
    return dropped;
}

std::size_t SpriteWorkerCount() noexcept {
    return g_workerSprites.size();
}

void ApplyPendingSprites() {
    if (g_pendingSprites.empty()) return;
    std::vector<PendingSprite> handed;
    handed.swap(g_pendingSprites);
    if (g_spriteShutdown.load(std::memory_order_acquire)) {
        Log(1, "sprite worker: shut down - %zu declaration(s) dropped", handed.size());
        return;
    }
    {
        std::lock_guard<std::mutex> lock(g_spriteMutex);
        if (!EnsureSpriteWorkerLocked()) {
            Log(2, "sprite worker: the worker thread could not start - %zu declaration(s) dropped",
                handed.size());
            return;
        }
        // The handoff lines are emitted while the mutex is held so a freshly started worker
        // cannot pop and log its own line against the same handler at the same time.
        for (const PendingSprite& pending : handed) {
            SpriteWorkItem item;
            item.modId = pending.modId;
            item.name = pending.name;
            item.source = pending.source;
            item.modRoot = pending.modRoot;
            item.options = pending.options;
            g_spriteQueue.push_back(std::move(item));
            g_workerSprites.push_back(pending);
            Log(0, "sprite '%s' (mod '%s'): handed to the worker (source '%s')",
                pending.name.c_str(), pending.modId.c_str(), pending.source.c_str());
        }
    }
    g_spriteCv.notify_all();
}

void SpriteTick() {
    if (g_spriteShutdown.load(std::memory_order_acquire)) return;
    std::vector<FinishedSprite> ready;
    std::vector<std::string> failed;
    {
        std::lock_guard<std::mutex> lock(g_spriteMutex);
        ready.swap(g_spriteReady);
        failed.swap(g_spriteFailed);
    }
    for (const std::string& name : failed) {
        for (std::size_t index = 0; index < g_workerSprites.size();) {
            if (g_workerSprites[index].name == name) {
                g_workerSprites.erase(g_workerSprites.begin() + static_cast<std::ptrdiff_t>(index));
            } else {
                ++index;
            }
        }
    }
    for (FinishedSprite& job : ready) ConsumeFinishedSprite(job);
}

// Game-thread only: joins the worker, so it must never be called from DllMain or with a loader
// lock held. CK2SE keeps a loaded plugin for the process lifetime; process exit ends the worker
// and it holds no game pointer, so there is no detach hook.
void SpriteShutdown() {
    g_spriteShutdown.store(true, std::memory_order_release);
    StopSpriteWorker();
    g_pendingSprites.clear();
    g_workerSprites.clear();
    g_registeredSprites.clear();
}

void SpriteClearPending() noexcept {
    StopSpriteWorker();
    g_spriteShutdown.store(false, std::memory_order_release);
    g_pendingSprites.clear();
    g_workerSprites.clear();
    g_registeredSprites.clear();
}

void SpriteMarkRegistered(const char* name) {
    if (name == nullptr || name[0] == '\0') return;
    for (const std::string& registered : g_registeredSprites) {
        if (registered == name) return;
    }
    g_registeredSprites.emplace_back(name);
}

#if defined(CK2NET_TEST_SEAMS)
void SpriteTestSetGameDir(const char* utf8) noexcept {
    std::snprintf(g_testSpriteGameDir, sizeof(g_testSpriteGameDir), "%s",
                  utf8 != nullptr ? utf8 : "");
}
#endif

bool ResolveSpritePath(const char* modRootUtf8, const char* sourceUtf8, wchar_t* out,
                       std::size_t capacity, std::string* error) {
    if (out != nullptr && capacity > 0) out[0] = L'\0';
    if (out == nullptr || capacity == 0) {
        SetErrorText(error, "the path buffer is missing");
        return false;
    }
    if (modRootUtf8 == nullptr || modRootUtf8[0] == '\0') {
        SetErrorText(error, "the mod root is empty");
        return false;
    }
    if (sourceUtf8 == nullptr || sourceUtf8[0] == '\0') {
        SetErrorText(error, "the source is empty");
        return false;
    }

    wchar_t rootRaw[kSpritePathWideMax];
    if (!SpriteUtf8ToWide(modRootUtf8, rootRaw, kSpritePathWideMax)) {
        SetErrorText(error, "the mod root is not valid UTF-8");
        return false;
    }
    const std::size_t rootRawLength = std::wcslen(rootRaw);
    if (!(rootRawLength >= 3 && IsAsciiLetterW(rootRaw[0]) && rootRaw[1] == L':' &&
          rootRaw[2] == L'\\')) {
        SetErrorText(error, "the mod root is not an absolute path");
        return false;
    }
    wchar_t root[kSpritePathWideMax];
    const DWORD rootLength = GetFullPathNameW(rootRaw, static_cast<DWORD>(kSpritePathWideMax),
                                              root, nullptr);
    if (rootLength == 0 || rootLength >= kSpritePathWideMax) {
        SetErrorText(error, "the mod root could not be resolved");
        return false;
    }
    if (!(rootLength >= 3 && IsAsciiLetterW(root[0]) && root[1] == L':' && root[2] == L'\\')) {
        SetErrorText(error, "the mod root is not an absolute path");
        return false;
    }
    StripTrailingSeparatorsW(root);

    wchar_t source[kSpritePathWideMax];
    if (!SpriteUtf8ToWide(sourceUtf8, source, kSpritePathWideMax)) {
        SetErrorText(error, "the source is not valid UTF-8");
        return false;
    }
    wchar_t normalized[kSpritePathWideMax];
    if (!ValidateSourceWide(source, normalized, kSpritePathWideMax, error)) return false;
    if (std::wcslen(root) + 1 + std::wcslen(normalized) >= kSpritePathWideMax) {
        SetErrorText(error, "the resolved path is too long");
        return false;
    }
    wchar_t joined[kSpritePathWideMax];
    if (swprintf_s(joined, L"%ls\\%ls", root, normalized) < 0) {
        SetErrorText(error, "the resolved path is too long");
        return false;
    }
    wchar_t full[kSpritePathWideMax];
    const DWORD fullLength = GetFullPathNameW(joined, static_cast<DWORD>(kSpritePathWideMax),
                                              full, nullptr);
    if (fullLength == 0 || fullLength >= kSpritePathWideMax) {
        SetErrorText(error, "the resolved path could not be canonicalised");
        return false;
    }
    if (!(fullLength >= 3 && IsAsciiLetterW(full[0]) && full[1] == L':' && full[2] == L'\\')) {
        SetErrorText(error, "the resolved path is not absolute");
        return false;
    }
    if (!IsAtOrUnderPathW(full, root)) {
        SetErrorText(error, "the path leaves the mod root");
        return false;
    }
    wchar_t gameDir[kSpritePathWideMax];
    if (GetSpriteGameInstallDirW(gameDir, kSpritePathWideMax) && gameDir[0] != L'\0' &&
        IsAtOrUnderPathW(full, gameDir)) {
        SetErrorText(error, "the path is inside the game install");
        return false;
    }
    if (!CheckPathNoReparseW(root, full)) {
        SetErrorText(error, "a reparse point lies on the path");
        return false;
    }
    if (std::wcslen(full) >= capacity) {
        SetErrorText(error, "the resolved path is too long");
        return false;
    }
    wcscpy_s(out, capacity, full);
    return true;
}

#if defined(CK2NET_TEST_SEAMS)
std::size_t SpriteReadyCount() noexcept {
    std::lock_guard<std::mutex> lock(g_spriteMutex);
    return g_spriteReady.size();
}

bool SpriteWorkerIdle() noexcept {
    std::lock_guard<std::mutex> lock(g_spriteMutex);
    return g_spriteQueue.empty() && !g_spriteWorkerBusy;
}

bool SpriteWorkerRunning() noexcept {
    std::lock_guard<std::mutex> lock(g_spriteMutex);
    return g_spriteWorkerStarted && !g_spriteWorkerStop;
}

bool SpriteReadyInfo(const char* name, int* out) {
    if (out == nullptr) return false;
    for (int index = 0; index < 9; ++index) out[index] = 0;
    std::lock_guard<std::mutex> lock(g_spriteMutex);
    const FinishedSprite* job = FindReadySpriteLocked(name);
    if (job == nullptr) return false;
    out[0] = job->strip.width;
    out[1] = job->strip.height;
    out[2] = job->strip.frameWidth;
    out[3] = job->strip.frameHeight;
    out[4] = job->strip.frameCount;
    out[5] = static_cast<int>(job->strip.totalPlays);
    out[6] = job->strip.looping ? 1 : 0;
    out[7] = job->playOnShow ? 1 : 0;
    out[8] = static_cast<int>(job->strip.delays.size());
    return true;
}

bool SpriteReadyName(int index, char* out, std::size_t capacity) {
    if (out == nullptr || capacity == 0) return false;
    out[0] = '\0';
    std::lock_guard<std::mutex> lock(g_spriteMutex);
    if (index < 0 || static_cast<std::size_t>(index) >= g_spriteReady.size()) return false;
    std::snprintf(out, capacity, "%s",
                  g_spriteReady[static_cast<std::size_t>(index)].name.c_str());
    return true;
}

bool SpriteReadyPixel(const char* name, int x, int y, unsigned char* rgba) {
    if (rgba == nullptr) return false;
    std::lock_guard<std::mutex> lock(g_spriteMutex);
    const FinishedSprite* job = FindReadySpriteLocked(name);
    if (job == nullptr) return false;
    if (x < 0 || y < 0 || x >= job->strip.width || y >= job->strip.height) return false;
    const std::size_t offset =
        (static_cast<std::size_t>(y) * static_cast<std::size_t>(job->strip.width) +
         static_cast<std::size_t>(x)) * 4u;
    if (offset + 4u > job->strip.rgba.size()) return false;
    std::memcpy(rgba, job->strip.rgba.data() + offset, 4u);
    return true;
}
#endif

}  // namespace ck2net_internal
