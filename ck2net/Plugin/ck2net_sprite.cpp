// CK2NET sprite declarations and worker pipeline: validation, the pending queue rolled back
// with a rejected Configure, the content-window handoff to the worker FIFO, mod-root path
// resolution, decode/transform/strip on the worker thread, the completion list drained by
// SpriteTick and HasSprite.
#include "ck2net_internal.h"

#include <d3d9.h>

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstring>
#include <cwchar>
#include <cwctype>
#include <deque>
#include <exception>
#include <iterator>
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

void SpriteAnimAdvance(SpriteAnimState* state, const float* delays, int frameCount,
                       std::uint32_t totalPlays, bool playOnShow, float delta) noexcept {
    if (state == nullptr || delays == nullptr || frameCount < 1) return;
    // Finished check first: a finished animation holds the last frame and playsDone stays put.
    if (totalPlays != 0 && state->playsDone >= totalPlays) return;
    // The tick gate: the playing byte or the definition's play_on_show opens it.
    if (!state->playing && !playOnShow) return;
    int cur = state->frame;
    if (cur < 1) cur = 1;
    if (cur > frameCount) cur = frameCount;
    float acc = state->accumulator + delta;
    for (;;) {
        const float delay = delays[cur - 1];
        // Delays are clamped positive at strip build; a bad value cannot advance the frame.
        if (!(delay > 0.0f)) break;
        if (!(acc >= delay)) break;
        acc -= delay;
        if (cur < frameCount) {
            cur += 1;
            continue;
        }
        ++state->playsDone;
        if (totalPlays != 0 && state->playsDone >= totalPlays) {
            cur = frameCount;  // hold the last frame, never frames + 1
            state->playing = false;
            acc = 0.0f;
            break;
        }
        cur = 1;
    }
    state->accumulator = acc;
    state->frame = cur;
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
    int loopCount = -1;  // the declared builder LoopCount (-1 container, 0 forever, n repeat)
};

struct SpriteTextureSlotRecord {
    std::string modId;
    std::string name;
    std::string key;
    int index = -1;
    int width = 0;
    int height = 0;
    int frames = 0;
    bool playOnShow = true;
    int loopCount = -1;
    void* definition = nullptr;
    void* handler = nullptr;
};

std::vector<PendingSprite> g_pendingSprites;  // game thread, rolled back with a Configure
std::vector<PendingSprite> g_workerSprites;   // handed to the worker (game thread view, HasSprite)
std::vector<std::string> g_registeredSprites;
std::vector<SpriteTextureSlotRecord> g_spriteSlots;  // game thread, process lifetime
// The CK2NET sprite-type definitions BuildSpriteType inserted, kept sorted (game thread only).
// The tick's origin test and the GFX_ helper's hit test are membership here: engine definitions
// are 0x190 bytes, so reading a field past them would be an out-of-bounds read on a hot path.
std::vector<const void*> g_spriteDefinitions;

bool IsSpriteDefinition(const void* definition) noexcept {
    if (definition == nullptr) return false;
    return std::binary_search(g_spriteDefinitions.begin(), g_spriteDefinitions.end(), definition);
}

void AddSpriteDefinition(const void* definition) {
    if (definition == nullptr) return;
    auto at = std::lower_bound(g_spriteDefinitions.begin(), g_spriteDefinitions.end(), definition);
    if (at != g_spriteDefinitions.end() && *at == definition) return;
    g_spriteDefinitions.insert(at, definition);
}

void RemoveSpriteDefinition(const void* definition) {
    if (definition == nullptr) return;
    auto at = std::lower_bound(g_spriteDefinitions.begin(), g_spriteDefinitions.end(), definition);
    if (at != g_spriteDefinitions.end() && *at == definition)
        g_spriteDefinitions.erase(at);
}

void ClearSpriteDefinitions() noexcept { g_spriteDefinitions.clear(); }

std::mutex g_spriteMutex;
std::condition_variable g_spriteCv;
std::deque<SpriteWorkItem> g_spriteQueue;    // FIFO between ApplyPendingSprites and the worker
std::vector<FinishedSprite> g_spriteReady;   // completion list drained by SpriteTick
std::vector<std::string> g_spriteFailed;     // names whose job failed, drained by SpriteTick
bool g_spriteWorkerStarted = false;
bool g_spriteWorkerStop = false;
bool g_spriteWorkerBusy = false;
// Process exit does not run SpriteShutdown, so the thread object is heap-owned and deliberately
// never destructed there: a static std::thread still joinable at DLL detach calls std::terminate
// (0xC0000409 fastfail). StopSpriteWorker deletes it after joining; at process exit the OS ends
// the worker thread and the pointer is simply dropped.
std::thread* g_spriteWorkerThread = nullptr;
std::atomic<bool> g_spriteShutdown{false};
bool g_spriteDeferLogged = false;  // game thread: the non-cooperative warning is one-shot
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

// ---- game-thread texture upload and handler slot registration ----

constexpr std::uint32_t kSpriteGraphicsCellRva = 0x17675C8;  // DAT_1417675c8
constexpr std::uint32_t kSpritePotOptionCellRva = 0x1768D61; // DAT_141768d61
constexpr std::size_t kSpriteWrapperBytes = 0x20;
constexpr int kSpriteTextureHandlerSlots = 10000;
constexpr std::size_t kSpriteTextureSlotStride = 0x38;
constexpr std::size_t kSpriteDeviceHolderOffset = 0x88;
constexpr std::size_t kSpriteDeviceCooperativeOffset = 0x638;
constexpr std::size_t kSpriteTextureHandlerOffset = 0x1D0;
constexpr std::size_t kSpriteTextureSlotCountOffset = 0x88BA0;
constexpr std::size_t kSpriteTypeMapOffset = 0x100;

struct SpriteUploadBackend {
    void* (*resolveGraphics)();
    int (*potOptionEnabled)();
    void* (*allocate)(std::size_t);
    void (*freeBlock)(void*);
    int (*registerSlot)(void* handler, const void* name, void* wrapper, const int dims[2]);
    void (*releaseSlot)(void* handler, int index);
    int (*slotCount)(void* handler);
    int (*readSlot)(void* handler, int index, void** wrapper, int* width, int* height);
    void* (*findSpriteType)(void* graphics, const void* name);
    int (*deviceState)(void* graphics, void** device, void** handler, int* cooperative);
    int (*deviceCaps)(void* device, int* maxWidth, int* maxHeight);
    int (*createTexture)(void* device, int width, int height, void** texture);
    int (*lockTexture)(void* texture, int* pitch, void** bits);
    int (*unlockTexture)(void* texture);
    void (*releaseTexture)(void* texture);
};

using SpriteAllocFn = void* (__cdecl*)(std::size_t);
using SpriteFreeFn = void (__cdecl*)(void*);
using SpriteRegisterSlotFn = int (__cdecl*)(void*, const void*, void*, const int*);
using SpriteReleaseSlotFn = void (__cdecl*)(void*, int);
using SpriteMapFindFn = void* (__cdecl*)(void*, const void*);

struct SpriteUploadEngine {
    int state = 0;  // 0 untried, 1 resolved, 2 refused
    SpriteAllocFn allocate = nullptr;
    SpriteFreeFn freeBlock = nullptr;
    SpriteRegisterSlotFn registerSlot = nullptr;
    SpriteReleaseSlotFn releaseSlot = nullptr;
    SpriteMapFindFn mapFind = nullptr;
};

SpriteUploadEngine g_spriteUploadEngine;

bool EnsureSpriteUploadEngine() {
    if (g_spriteUploadEngine.state == 1) return true;
    if (g_spriteUploadEngine.state == 2) return false;
    g_spriteUploadEngine.state = 2;
    std::uintptr_t allocate = 0;
    std::uintptr_t freeBlock = 0;
    std::uintptr_t registerSlot = 0;
    std::uintptr_t releaseSlot = 0;
    std::uintptr_t mapFind = 0;
    if (!ResolveId(kIdSpriteOperatorNew, "the sprite wrapper allocation (operator_new)",
                   allocate) ||
        !ResolveId(kIdSpriteFreeBase, "the sprite wrapper free (_free_base)", freeBlock) ||
        !ResolveId(kIdSpriteTextureRegister, "the texture handler slot registration", registerSlot) ||
        !ResolveId(kIdSpriteTextureRelease, "the texture handler slot release", releaseSlot) ||
        !ResolveId(kIdSpriteMapFind, "the sprite-type map finder", mapFind)) {
        Log(2, "sprite upload: the engine texture seam did not resolve - sprites cannot be "
               "uploaded");
        return false;
    }
    g_spriteUploadEngine.allocate = reinterpret_cast<SpriteAllocFn>(allocate);
    g_spriteUploadEngine.freeBlock = reinterpret_cast<SpriteFreeFn>(freeBlock);
    g_spriteUploadEngine.registerSlot = reinterpret_cast<SpriteRegisterSlotFn>(registerSlot);
    g_spriteUploadEngine.releaseSlot = reinterpret_cast<SpriteReleaseSlotFn>(releaseSlot);
    g_spriteUploadEngine.mapFind = reinterpret_cast<SpriteMapFindFn>(mapFind);
    g_spriteUploadEngine.state = 1;
    return true;
}

void* DefaultSpriteResolveGraphics() {
    void** cell = static_cast<void**>(ContentResolveRva(kSpriteGraphicsCellRva));
    if (cell == nullptr) return nullptr;
    __try {
        return *cell;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}

int DefaultSpritePotOptionEnabled() {
    auto* flag = static_cast<unsigned char*>(ContentResolveRva(kSpritePotOptionCellRva));
    if (flag == nullptr) return 0;
    __try {
        return *flag != 0 ? 1 : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

void* DefaultSpriteAllocate(std::size_t size) { return g_spriteUploadEngine.allocate(size); }

void DefaultSpriteFreeBlock(void* block) { g_spriteUploadEngine.freeBlock(block); }

int DefaultSpriteRegisterSlot(void* handler, const void* name, void* wrapper,
                              const int dims[2]) {
    return g_spriteUploadEngine.registerSlot(handler, name, wrapper, dims);
}

void DefaultSpriteReleaseSlot(void* handler, int index) {
    g_spriteUploadEngine.releaseSlot(handler, index);
}

int DefaultSpriteSlotCount(void* handler) {
    if (handler == nullptr) return kSpriteTextureHandlerSlots;
    __try {
        return *reinterpret_cast<const int*>(static_cast<const unsigned char*>(handler) +
                                             kSpriteTextureSlotCountOffset);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return kSpriteTextureHandlerSlots;
    }
}

int DefaultSpriteReadSlot(void* handler, int index, void** wrapper, int* width, int* height) {
    if (handler == nullptr || index < 0 || index >= kSpriteTextureHandlerSlots) return 0;
    __try {
        const unsigned char* slot = static_cast<const unsigned char*>(handler) +
                                    static_cast<std::size_t>(index) * kSpriteTextureSlotStride;
        if (wrapper != nullptr) *wrapper = *reinterpret_cast<void* const*>(slot + 8);
        if (width != nullptr) *width = *reinterpret_cast<const int*>(slot + 0x30);
        if (height != nullptr) *height = *reinterpret_cast<const int*>(slot + 0x34);
        return 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

void* DefaultSpriteFindSpriteType(void* graphics, const void* name) {
    if (graphics == nullptr || name == nullptr) return nullptr;
    // mapFind divides by the bucket count at graphics+0x104: an early or bogus graphics
    // pointer must fault into this guard, not take down the tick.
    __try {
        return g_spriteUploadEngine.mapFind(
            static_cast<unsigned char*>(graphics) + kSpriteTypeMapOffset, name);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}

int DefaultSpriteDeviceState(void* graphics, void** device, void** handler, int* cooperative) {
    if (device != nullptr) *device = nullptr;
    if (handler != nullptr) *handler = nullptr;
    if (cooperative != nullptr) *cooperative = 0;
    if (graphics == nullptr) return 0;
    __try {
        void* holder = *reinterpret_cast<void* const*>(static_cast<unsigned char*>(graphics) +
                                                        kSpriteDeviceHolderOffset);
        if (device != nullptr && holder != nullptr)
            *device = *reinterpret_cast<void* const*>(static_cast<unsigned char*>(holder) + 8);
        if (handler != nullptr)
            *handler = *reinterpret_cast<void* const*>(static_cast<unsigned char*>(graphics) +
                                                       kSpriteTextureHandlerOffset);
        if (cooperative != nullptr)
            *cooperative = *reinterpret_cast<const unsigned char*>(
                               static_cast<const unsigned char*>(graphics) +
                               kSpriteDeviceCooperativeOffset) != 0
                               ? 1
                               : 0;
        return 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        if (device != nullptr) *device = nullptr;
        if (handler != nullptr) *handler = nullptr;
        if (cooperative != nullptr) *cooperative = 0;
        return 0;
    }
}

int DefaultSpriteDeviceCaps(void* device, int* maxWidth, int* maxHeight) {
    if (device == nullptr) return 0;
    __try {
        D3DCAPS9 caps{};
        auto* d3dDevice = static_cast<IDirect3DDevice9*>(device);
        if (FAILED(d3dDevice->GetDeviceCaps(&caps))) return 0;
        if (maxWidth != nullptr) *maxWidth = static_cast<int>(caps.MaxTextureWidth);
        if (maxHeight != nullptr) *maxHeight = static_cast<int>(caps.MaxTextureHeight);
        return 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

int DefaultSpriteCreateTexture(void* device, int width, int height, void** texture) {
    if (device == nullptr || texture == nullptr) return 0;
    __try {
        IDirect3DTexture9* created = nullptr;
        auto* d3dDevice = static_cast<IDirect3DDevice9*>(device);
        const HRESULT hr = d3dDevice->CreateTexture(
            static_cast<UINT>(width), static_cast<UINT>(height), 1, 0, D3DFMT_A8R8G8B8,
            D3DPOOL_MANAGED, &created, nullptr);
        if (FAILED(hr) || created == nullptr) {
            if (created != nullptr) created->Release();
            return 0;
        }
        *texture = created;
        return 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

int DefaultSpriteLockTexture(void* texture, int* pitch, void** bits) {
    if (texture == nullptr || pitch == nullptr || bits == nullptr) return 0;
    __try {
        D3DLOCKED_RECT rect{};
        auto* d3dTexture = static_cast<IDirect3DTexture9*>(texture);
        if (FAILED(d3dTexture->LockRect(0, &rect, nullptr, 0))) return 0;
        *pitch = static_cast<int>(rect.Pitch);
        *bits = rect.pBits;
        return 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

int DefaultSpriteUnlockTexture(void* texture) {
    if (texture == nullptr) return 0;
    __try {
        auto* d3dTexture = static_cast<IDirect3DTexture9*>(texture);
        return SUCCEEDED(d3dTexture->UnlockRect(0)) ? 1 : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

void DefaultSpriteReleaseTexture(void* texture) {
    if (texture == nullptr) return;
    __try {
        static_cast<IDirect3DTexture9*>(texture)->Release();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

const SpriteUploadBackend g_defaultSpriteUploadBackend{
    &DefaultSpriteResolveGraphics, &DefaultSpritePotOptionEnabled, &DefaultSpriteAllocate,
    &DefaultSpriteFreeBlock, &DefaultSpriteRegisterSlot, &DefaultSpriteReleaseSlot,
    &DefaultSpriteSlotCount, &DefaultSpriteReadSlot,
    &DefaultSpriteFindSpriteType, &DefaultSpriteDeviceState, &DefaultSpriteDeviceCaps,
    &DefaultSpriteCreateTexture, &DefaultSpriteLockTexture, &DefaultSpriteUnlockTexture,
    &DefaultSpriteReleaseTexture};

#if defined(CK2NET_TEST_SEAMS)
struct SpriteUploadFakeSlot {
    std::string key;
    void* wrapper = nullptr;
    int width = 0;
    int height = 0;
    int index = -1;
};

struct SpriteFakeMapEntry {
    std::string name;
    void* object = nullptr;
};

struct SpriteUploadFakeState {
    char graphicsToken[8] = {};
    char deviceToken[8] = {};
    char handlerToken[8] = {};
    char mapToken[8] = {};
    char textureToken[8] = {};
    void* graphics = graphicsToken;
    void* device = deviceToken;
    void* handler = handlerToken;
    bool fakeGraphics = true;
    bool fakeDevice = true;
    bool fakeHandler = true;
    int cooperative = 1;
    int potOption = 0;
    int maxWidth = 4096;
    int maxHeight = 4096;
    int faultMask = 0;
    int mapHasName = 0;
    int nextIndex = 0;
    int createCalls = 0;
    int lockCalls = 0;
    int unlockCalls = 0;
    int releaseTextureCalls = 0;
    int allocCalls = 0;
    int freeCalls = 0;
    int registerCalls = 0;
    int releaseSlotCalls = 0;
    int mapLookupCalls = 0;
    int liveTextures = 0;
    int liveWrappers = 0;
    int pixelProbes = 0;
    int width = 0;
    int height = 0;
    int pitch = 0;
    int slotIndex = -1;
    int lastWrapperOk = 0;
    std::vector<SpriteUploadFakeSlot> slots;
    std::vector<unsigned char> locked;
    std::vector<unsigned char> captured;
    int capturedWidth = 0;
    int capturedHeight = 0;
    int capturedPitch = 0;
    // Sprite-type registration double.
    int registryFaultMask = 0;
    int typeAllocCalls = 0;
    int typeAllocSize = 0;
    int typeFreeCalls = 0;
    int liveTypeBlocks = 0;
    int delayAllocCalls = 0;
    int delayAllocSize = 0;
    int registryCtorCalls = 0;
    int registryAssignCalls = 0;
    int registryInsertCalls = 0;
    int registryFindCalls = 0;
    int registryFinaliseCalls = 0;
    int registryFinaliseFlag = -1;
    int registryFinaliseGraphicsOk = 0;
    int registryReleaseCalls = 0;
    int registryDestroyCalls = 0;
    int registryEngineAnimDestroyCalls = 0;
    int registryVtableCopyCalls = 0;
    int registryFactoryCalls = 0;
    int registryInstanceAllocCalls = 0;
    int registryInstanceAllocSize = 0;
    int registryInstanceRegisterCalls = 0;
    int gfxPhysfsProbes = 0;
    int gfxSlotD0Calls = 0;
    int gfxTrampolineCalls = 0;
    int gfxMissLogged = 0;
    int animTickTrampolineCalls = 0;
    int animTickLastDeltaBits = 0;
    void* animTickLastInstance = nullptr;
    std::vector<SpriteFakeMapEntry> typeMap;
    std::vector<void*> typeInstances;
};

SpriteUploadFakeState& FakeUpload() {
    static SpriteUploadFakeState state;
    return state;
}

void FakeUploadResetState(SpriteUploadFakeState& state, int potOption, int maxWidth,
                          int maxHeight) {
    state = SpriteUploadFakeState{};
    state.graphics = state.graphicsToken;
    state.device = state.deviceToken;
    state.handler = state.handlerToken;
    state.potOption = potOption;
    state.maxWidth = maxWidth;
    state.maxHeight = maxHeight;
}

void FakeUploadSetScene(SpriteUploadFakeState& state, int graphics, int device, int handler,
                        int cooperative) {
    state.fakeGraphics = graphics != 0;
    state.fakeDevice = device != 0;
    state.fakeHandler = handler != 0;
    state.graphics = state.fakeGraphics ? state.graphicsToken : nullptr;
    state.device = state.fakeDevice ? state.deviceToken : nullptr;
    state.handler = state.fakeHandler ? state.handlerToken : nullptr;
    state.cooperative = cooperative != 0 ? 1 : 0;
}

void* FakeSpriteResolveGraphics() {
    SpriteUploadFakeState& state = FakeUpload();
    return state.graphics;
}

int FakeSpritePotOptionEnabled() { return FakeUpload().potOption; }

void* FakeSpriteAllocate(std::size_t size) {
    SpriteUploadFakeState& state = FakeUpload();
    ++state.allocCalls;
    if ((state.faultMask & 8) != 0) return nullptr;
    void* block = std::malloc(size);
    if (block == nullptr) return nullptr;
    std::memset(block, 0, size);
    ++state.liveWrappers;
    return block;
}

void FakeSpriteFreeBlock(void* block) {
    SpriteUploadFakeState& state = FakeUpload();
    ++state.freeCalls;
    if (block != nullptr) {
        --state.liveWrappers;
        std::free(block);
    }
}

int FakeSpriteRegisterSlot(void* handler, const void* name, void* wrapper,
                           const int dims[2]) {
    SpriteUploadFakeState& state = FakeUpload();
    ++state.registerCalls;
    (void)handler;
    bool layoutOk = wrapper != nullptr && name != nullptr && dims != nullptr;
    if (layoutOk) {
        auto* bytes = static_cast<unsigned char*>(wrapper);
        if (*static_cast<void**>(wrapper) != static_cast<void*>(state.textureToken))
            layoutOk = false;
        for (std::size_t index = 8; index < kSpriteWrapperBytes; ++index) {
            if (bytes[index] != 0) layoutOk = false;
        }
    }
    state.lastWrapperOk = layoutOk ? 1 : 0;
    if ((state.faultMask & 16) != 0) return -1;
    if (name == nullptr || dims == nullptr) return -1;
    const std::string& key = *static_cast<const std::string*>(name);
    SpriteUploadFakeSlot slot;
    slot.key = key;
    slot.wrapper = wrapper;
    slot.width = dims[0];
    slot.height = dims[1];
    slot.index = state.nextIndex++;
    state.slots.push_back(slot);
    state.slotIndex = slot.index;
    return slot.index;
}

void FakeSpriteReleaseSlot(void* handler, int index) {
    (void)handler;
    SpriteUploadFakeState& state = FakeUpload();
    ++state.releaseSlotCalls;
    for (std::size_t at = 0; at < state.slots.size(); ++at) {
        if (state.slots[at].index != index) continue;
        SpriteUploadFakeSlot slot = state.slots[at];
        state.slots.erase(state.slots.begin() + static_cast<std::ptrdiff_t>(at));
        if (slot.wrapper != nullptr) {
            void* texture = *static_cast<void**>(slot.wrapper);
            if (texture != nullptr) {
                ++state.releaseTextureCalls;
                if (state.liveTextures > 0) --state.liveTextures;
            }
            ++state.freeCalls;
            if (state.liveWrappers > 0) --state.liveWrappers;
            std::free(slot.wrapper);
        }
        return;
    }
}

int FakeSpriteSlotCount(void* handler) {
    (void)handler;
    SpriteUploadFakeState& state = FakeUpload();
    if ((state.faultMask & 64) != 0) return kSpriteTextureHandlerSlots;
    return static_cast<int>(state.slots.size());
}

int FakeSpriteReadSlot(void* handler, int index, void** wrapper, int* width, int* height) {
    (void)handler;
    SpriteUploadFakeState& state = FakeUpload();
    for (const SpriteUploadFakeSlot& slot : state.slots) {
        if (slot.index != index) continue;
        if (wrapper != nullptr) *wrapper = slot.wrapper;
        if (width != nullptr) *width = slot.width;
        if (height != nullptr) *height = slot.height;
        return 1;
    }
    return 0;
}

int FakeSpriteLookupSlot(void* handler, const void* name, int* index, int* width,
                         int* height) {
    (void)handler;
    SpriteUploadFakeState& state = FakeUpload();
    ++state.mapLookupCalls;
    if (name == nullptr) return 0;
    const std::string& key = *static_cast<const std::string*>(name);
    for (const SpriteUploadFakeSlot& slot : state.slots) {
        if (slot.key != key) continue;
        if (index != nullptr) *index = slot.index;
        if (width != nullptr) *width = slot.width;
        if (height != nullptr) *height = slot.height;
        return 1;
    }
    return 0;
}

void* FakeSpriteFindSpriteType(void* graphics, const void* name) {
    (void)graphics;
    SpriteUploadFakeState& state = FakeUpload();
    if (state.mapHasName != 0) return static_cast<void*>(state.mapToken);
    if (name == nullptr) return nullptr;
    const std::string& key = *static_cast<const std::string*>(name);
    for (std::size_t at = state.typeMap.size(); at > 0; --at) {
        if (state.typeMap[at - 1].name == key) return state.typeMap[at - 1].object;
    }
    return nullptr;
}

int FakeSpriteDeviceState(void* graphics, void** device, void** handler, int* cooperative) {
    (void)graphics;
    SpriteUploadFakeState& state = FakeUpload();
    if (device != nullptr) *device = state.device;
    if (handler != nullptr) *handler = state.handler;
    if (cooperative != nullptr) *cooperative = state.cooperative;
    return 1;
}

int FakeSpriteDeviceCaps(void* device, int* maxWidth, int* maxHeight) {
    (void)device;
    SpriteUploadFakeState& state = FakeUpload();
    if ((state.faultMask & 32) != 0) return 0;
    if (maxWidth != nullptr) *maxWidth = state.maxWidth;
    if (maxHeight != nullptr) *maxHeight = state.maxHeight;
    return 1;
}

int FakeSpriteCreateTexture(void* device, int width, int height, void** texture) {
    (void)device;
    SpriteUploadFakeState& state = FakeUpload();
    ++state.createCalls;
    state.width = width;
    state.height = height;
    state.capturedWidth = width;
    state.capturedHeight = height;
    if ((state.faultMask & 1) != 0) return 0;
    ++state.liveTextures;
    if (texture != nullptr) *texture = state.textureToken;
    return 1;
}

int FakeSpriteLockTexture(void* texture, int* pitch, void** bits) {
    (void)texture;
    SpriteUploadFakeState& state = FakeUpload();
    ++state.lockCalls;
    if ((state.faultMask & 2) != 0) return 0;
    const int rowPitch = state.width * 4 + 8;
    state.locked.assign(static_cast<std::size_t>(rowPitch) *
                            static_cast<std::size_t>(state.height),
                        0);
    state.pitch = rowPitch;
    if (pitch != nullptr) *pitch = rowPitch;
    if (bits != nullptr) *bits = state.locked.data();
    return 1;
}

int FakeSpriteUnlockTexture(void* texture) {
    (void)texture;
    SpriteUploadFakeState& state = FakeUpload();
    ++state.unlockCalls;
    if ((state.faultMask & 4) != 0) return 0;
    state.captured = state.locked;
    state.capturedPitch = state.pitch;
    return 1;
}

void FakeSpriteReleaseTexture(void* texture) {
    (void)texture;
    SpriteUploadFakeState& state = FakeUpload();
    ++state.releaseTextureCalls;
    if (state.liveTextures > 0) --state.liveTextures;
}

const SpriteUploadBackend g_fakeSpriteUploadBackend{
    &FakeSpriteResolveGraphics, &FakeSpritePotOptionEnabled, &FakeSpriteAllocate,
    &FakeSpriteFreeBlock, &FakeSpriteRegisterSlot, &FakeSpriteReleaseSlot,
    &FakeSpriteSlotCount, &FakeSpriteReadSlot,
    &FakeSpriteFindSpriteType, &FakeSpriteDeviceState, &FakeSpriteDeviceCaps,
    &FakeSpriteCreateTexture, &FakeSpriteLockTexture, &FakeSpriteUnlockTexture,
    &FakeSpriteReleaseTexture};
#endif

const SpriteUploadBackend* CurrentSpriteUploadBackend() {
#if defined(CK2NET_TEST_SEAMS)
    return &g_fakeSpriteUploadBackend;
#else
    return EnsureSpriteUploadEngine() ? &g_defaultSpriteUploadBackend : nullptr;
#endif
}

#if defined(CK2NET_TEST_SEAMS)
const SpriteUploadBackend* CurrentSeamSpriteUploadBackend() {
    return &g_fakeSpriteUploadBackend;
}

bool FakeSpritePixel(int x, int y, unsigned char* bgra) {
    if (bgra == nullptr) return false;
    SpriteUploadFakeState& state = FakeUpload();
    ++state.pixelProbes;
    if (x < 0 || y < 0 || x >= state.capturedWidth || y >= state.capturedHeight) return false;
    const std::size_t offset = static_cast<std::size_t>(y) *
                                   static_cast<std::size_t>(state.capturedPitch) +
                               static_cast<std::size_t>(x) * 4u;
    if (offset + 4u > state.captured.size()) return false;
    std::memcpy(bgra, state.captured.data() + offset, 4u);
    return true;
}
#endif

// ---- game-thread sprite-type registration (graphics+0x100) and the GFX_ helper ----
//
// Design 3.1/3.2/3.3/3.5: an engine spriteType (0x188 class, allocation 0x1a8 for the CK2NET
// extension at +0x190) or frameAnimatedSpriteType (0x1a8, one plugin copy of the engine vtable
// 0x1410E1998 with slot 0x00 and slot 0xb0 patched), name at +0x10 before the insert, the
// injected texture key at +0x78, noOfFrames at +0x98, insert with FUN_1401ac860, then the
// engine's finalise order: +0x4c = 1 and vtable slot 0x30.

constexpr std::size_t kSpriteTypeBytes = 0x1A8;
constexpr std::size_t kSpriteTypeVtableBytes = 248;
constexpr std::size_t kSpriteTypeVtableSlots = kSpriteTypeVtableBytes / sizeof(void*);
constexpr std::uint32_t kSpriteTypeMagic = 0x434B3253;  // 'CK2S'
constexpr std::size_t kSpriteTypeKindOffset = 0x08;
constexpr std::uint32_t kSpriteTypeKindPlain = 0x36;        // spriteType token
constexpr std::uint32_t kSpriteTypeKindAnimated = 0x1E2;    // frameAnimatedSpriteType token
constexpr std::size_t kSpriteTypeNameOffset = 0x10;
constexpr std::size_t kSpriteTypeTextureFileOffset = 0x78;
constexpr std::size_t kSpriteTypeNoOfFramesOffset = 0x98;
constexpr std::size_t kSpriteTypeLoadedFlagOffset = 0x4C;
constexpr std::size_t kSpriteTypeAnimationRateOffset = 0x188;
constexpr std::size_t kSpriteTypeLoopingOffset = 0x18C;
constexpr std::size_t kSpriteTypePlayOnShowOffset = 0x18D;
constexpr std::size_t kSpriteTypeMagicOffset = 0x190;
constexpr std::size_t kSpriteTypeFrameCountOffset = 0x194;
constexpr std::size_t kSpriteTypeDelaysOffset = 0x198;
constexpr std::size_t kSpriteTypeTotalPlaysOffset = 0x1A0;
constexpr std::size_t kSpriteTypeReservedOffset = 0x1A4;
constexpr std::size_t kSpriteTypeSlotDestroy = 0;           // vtable slot 0x00
constexpr std::size_t kSpriteTypeSlotFinalise = 6;          // vtable slot 0x30
constexpr std::size_t kSpriteTypeSlotRelease = 7;           // vtable slot 0x38
constexpr std::size_t kSpriteTypeSlotCreateInstance = 22;   // vtable slot 0xb0
constexpr std::size_t kSpriteAnimInstanceBytes = 0x200;
constexpr std::size_t kSpriteAnimInstanceFrameOffset = 0x62;
constexpr std::size_t kSpriteAnimInstanceDefinitionOffset = 0x1E8;
constexpr std::size_t kSpriteAnimInstanceAccumulatorOffset = 0x1F0;
constexpr std::size_t kSpriteAnimInstancePlayingOffset = 0x1F4;
constexpr std::size_t kSpriteAnimInstancePlaysDoneOffset = 0x1F8;
constexpr std::size_t kSpriteAnimInstanceReservedOffset = 0x1FC;
constexpr std::uint32_t kSpriteGfxGraphicsCellRva = 0x1666BD8;      // DAT_141666bd8
constexpr std::uint32_t kSpriteAnimInstanceVtableRva = 0x10E10A0;   // PTR_LAB_1410e10a0

struct SpriteRegistryBackend {
    void* (*resolveGraphics)();
    void* (*allocate)(std::size_t);
    void (*freeBlock)(void*);
    void (*constructType)(void* object, void* graphics);
    void* (*assignString)(void* stringObject, const char* text, std::size_t length);
    void (*insertType)(void* map, void* object);
    void* (*findType)(void* map, const void* nameString);
    int (*copyVtable)(void* out, const void* source);
    const void* (*animatedVtable)();
    void (*destroyEngineAnimated)(void* object, int flags);
    void (*animInstanceCtor)(void* instance, int flags, void* definition);
    void (*animInstanceRegister)(void* instance);
    const void* (*animInstanceVtable)();
    void* (*animVectorBegin)();
    void* (*animVectorEnd)();
};

constexpr std::uint32_t kSpriteAnimVectorRva = 0x1777820;  // DAT_141777820 begin, +8 end

const SpriteRegistryBackend* CurrentSpriteRegistryBackend();

using SpriteTypeCtorFn = void* (__cdecl*)(void*, void*);
using SpriteStringAssignFn = void* (__cdecl*)(void*, const void*, std::size_t);
using SpriteMapInsertFn = void (__cdecl*)(void*, void*);
using SpriteMapFindFn2 = void* (__cdecl*)(void*, const void*);
using SpriteAnimDestroyFn = void (__cdecl*)(void*, int);
using SpriteAnimInstanceCtorFn = void (__cdecl*)(void*, int, void*);
using SpriteAnimInstanceRegisterFn = void (__cdecl*)(void*);
using SpriteFinaliseFn = void (__cdecl*)(void*, void*);
using SpriteDestroyFn = void (__cdecl*)(void*, int);
using SpriteGfxHelperOriginalFn = int (__cdecl*)(const char*, const void*, int);

struct SpriteRegistryEngine {
    int state = 0;
    SpriteAllocFn allocate = nullptr;
    SpriteFreeFn freeBlock = nullptr;
    SpriteTypeCtorFn constructType = nullptr;
    SpriteStringAssignFn assignString = nullptr;
    SpriteMapInsertFn insertType = nullptr;
    SpriteMapFindFn2 findType = nullptr;
    void* animatedVtable = nullptr;
    SpriteAnimDestroyFn destroyEngineAnimated = nullptr;
    SpriteAnimInstanceCtorFn animInstanceCtor = nullptr;
    SpriteAnimInstanceRegisterFn animInstanceRegister = nullptr;
    void* animInstanceVtable = nullptr;
};

SpriteRegistryEngine g_spriteRegistryEngine;

bool EnsureSpriteRegistryEngine() {
    if (g_spriteRegistryEngine.state == 1) return true;
    if (g_spriteRegistryEngine.state == 2) return false;
    g_spriteRegistryEngine.state = 2;
    std::uintptr_t allocate = 0;
    std::uintptr_t freeBlock = 0;
    std::uintptr_t ctor = 0;
    std::uintptr_t assign = 0;
    std::uintptr_t insert = 0;
    std::uintptr_t find = 0;
    std::uintptr_t animVtable = 0;
    std::uintptr_t animDestroy = 0;
    std::uintptr_t instCtor = 0;
    std::uintptr_t instRegister = 0;
    const bool resolved =
        ResolveId(kIdSpriteOperatorNew, "the sprite type allocation (operator_new)", allocate) &&
        ResolveId(kIdSpriteFreeBase, "the sprite type free (_free_base)", freeBlock) &&
        ResolveId(kIdSpriteTypeCtor, "the sprite type constructor", ctor) &&
        ResolveId(kIdStringAssign, "std::string::assign", assign) &&
        ResolveId(kIdSpriteMapInsert, "the sprite-type map inserter", insert) &&
        ResolveId(kIdSpriteMapFind, "the sprite-type map finder", find) &&
        ResolveId(kIdSpriteAnimatedVtable, "the frameAnimatedSpriteType vtable", animVtable) &&
        ResolveId(kIdSpriteAnimDestructor, "the frameAnimatedSpriteType destructor", animDestroy) &&
        ResolveId(kIdSpriteAnimInstanceCtor, "the animated sprite instance constructor", instCtor) &&
        ResolveId(kIdSpriteAnimInstanceRegister, "the animated sprite instance register",
                  instRegister);
    void* instanceVtable = ContentResolveRva(kSpriteAnimInstanceVtableRva);
    if (!resolved || instanceVtable == nullptr) {
        Log(2, "sprite registration: the engine sprite-type seam did not resolve - sprites "
               "cannot be registered as sprite types");
        return false;
    }
    g_spriteRegistryEngine.allocate = reinterpret_cast<SpriteAllocFn>(allocate);
    g_spriteRegistryEngine.freeBlock = reinterpret_cast<SpriteFreeFn>(freeBlock);
    g_spriteRegistryEngine.constructType = reinterpret_cast<SpriteTypeCtorFn>(ctor);
    g_spriteRegistryEngine.assignString = reinterpret_cast<SpriteStringAssignFn>(assign);
    g_spriteRegistryEngine.insertType = reinterpret_cast<SpriteMapInsertFn>(insert);
    g_spriteRegistryEngine.findType = reinterpret_cast<SpriteMapFindFn2>(find);
    g_spriteRegistryEngine.animatedVtable = reinterpret_cast<void*>(animVtable);
    g_spriteRegistryEngine.destroyEngineAnimated =
        reinterpret_cast<SpriteAnimDestroyFn>(animDestroy);
    g_spriteRegistryEngine.animInstanceCtor =
        reinterpret_cast<SpriteAnimInstanceCtorFn>(instCtor);
    g_spriteRegistryEngine.animInstanceRegister =
        reinterpret_cast<SpriteAnimInstanceRegisterFn>(instRegister);
    g_spriteRegistryEngine.animInstanceVtable = instanceVtable;
    g_spriteRegistryEngine.state = 1;
    return true;
}

void* DefaultRegistryResolveGraphics() {
    void** cell = static_cast<void**>(ContentResolveRva(kSpriteGfxGraphicsCellRva));
    if (cell == nullptr) return nullptr;
    __try {
        return *cell;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}

void* DefaultRegistryAllocate(std::size_t size) { return g_spriteRegistryEngine.allocate(size); }

void DefaultRegistryFreeBlock(void* block) {
    if (block != nullptr) g_spriteRegistryEngine.freeBlock(block);
}

void DefaultRegistryConstructType(void* object, void* graphics) {
    g_spriteRegistryEngine.constructType(object, graphics);
}

void* DefaultRegistryAssignString(void* stringObject, const char* text, std::size_t length) {
    return g_spriteRegistryEngine.assignString(stringObject, text, length);
}

void DefaultRegistryInsertType(void* map, void* object) {
    g_spriteRegistryEngine.insertType(map, object);
}

void* DefaultRegistryFindType(void* map, const void* nameString) {
    return g_spriteRegistryEngine.findType(map, nameString);
}

int DefaultRegistryCopyVtable(void* out, const void* source) {
    if (out == nullptr || source == nullptr) return 0;
    __try {
        std::memcpy(out, source, kSpriteTypeVtableBytes);
        return 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

const void* DefaultRegistryAnimatedVtable() { return g_spriteRegistryEngine.animatedVtable; }

void DefaultRegistryDestroyEngineAnimated(void* object, int flags) {
    g_spriteRegistryEngine.destroyEngineAnimated(object, flags);
}

void DefaultRegistryAnimInstanceCtor(void* instance, int flags, void* definition) {
    g_spriteRegistryEngine.animInstanceCtor(instance, flags, definition);
}

void DefaultRegistryAnimInstanceRegister(void* instance) {
    g_spriteRegistryEngine.animInstanceRegister(instance);
}

const void* DefaultRegistryAnimInstanceVtable() {
    return g_spriteRegistryEngine.animInstanceVtable;
}

void* DefaultRegistryAnimVectorCell(std::size_t word) {
    void** cell = static_cast<void**>(ContentResolveRva(kSpriteAnimVectorRva));
    if (cell == nullptr) return nullptr;
    __try {
        return cell[word];
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}

void* DefaultRegistryAnimVectorBegin() { return DefaultRegistryAnimVectorCell(0); }
void* DefaultRegistryAnimVectorEnd() { return DefaultRegistryAnimVectorCell(1); }

const SpriteRegistryBackend g_defaultSpriteRegistryBackend{
    &DefaultRegistryResolveGraphics, &DefaultRegistryAllocate, &DefaultRegistryFreeBlock,
    &DefaultRegistryConstructType, &DefaultRegistryAssignString, &DefaultRegistryInsertType,
    &DefaultRegistryFindType, &DefaultRegistryCopyVtable, &DefaultRegistryAnimatedVtable,
    &DefaultRegistryDestroyEngineAnimated, &DefaultRegistryAnimInstanceCtor,
    &DefaultRegistryAnimInstanceRegister, &DefaultRegistryAnimInstanceVtable,
    &DefaultRegistryAnimVectorBegin, &DefaultRegistryAnimVectorEnd};

// One plugin copy of the frameAnimatedSpriteType vtable 0x1410E1998, slots 0x00 (destructor
// freeing the delay table) and 0xb0 (animated instance factory) patched (design 5.3).
alignas(8) void* g_spriteAnimDefinitionVtable[kSpriteTypeVtableSlots] = {};
bool g_spriteAnimDefinitionVtableReady = false;

void __cdecl SpriteAnimDefinitionDestroy(void* object, int flags) {
    if (object == nullptr) return;
    RemoveSpriteDefinition(object);
    const SpriteRegistryBackend* registry = CurrentSpriteRegistryBackend();
    auto* bytes = static_cast<unsigned char*>(object);
    void* delays = nullptr;
    __try {
        delays = *reinterpret_cast<void* const*>(bytes + kSpriteTypeDelaysOffset);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        delays = nullptr;
    }
    if (delays != nullptr && registry != nullptr && registry->freeBlock != nullptr) {
        registry->freeBlock(delays);
        __try {
            *reinterpret_cast<void**>(bytes + kSpriteTypeDelaysOffset) = nullptr;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    }
    if (registry != nullptr && registry->destroyEngineAnimated != nullptr)
        registry->destroyEngineAnimated(object, flags);
}

void* __cdecl SpriteAnimInstanceFactory(void* definition, int flags) {
    const SpriteRegistryBackend* registry = CurrentSpriteRegistryBackend();
    if (registry == nullptr || definition == nullptr || registry->allocate == nullptr)
        return nullptr;
    void* instance = registry->allocate(kSpriteAnimInstanceBytes);
    if (instance == nullptr) return nullptr;
    std::memset(instance, 0, kSpriteAnimInstanceBytes);
    if (registry->animInstanceCtor != nullptr)
        registry->animInstanceCtor(instance, flags, definition);
    const void* vtable =
        registry->animInstanceVtable != nullptr ? registry->animInstanceVtable() : nullptr;
    if (vtable == nullptr) {
        if (registry->freeBlock != nullptr) registry->freeBlock(instance);
        return nullptr;
    }
    auto* bytes = static_cast<unsigned char*>(instance);
    *reinterpret_cast<void**>(instance) = const_cast<void*>(vtable);
    *reinterpret_cast<void**>(bytes + kSpriteAnimInstanceDefinitionOffset) = definition;
    *reinterpret_cast<std::uint32_t*>(bytes + kSpriteAnimInstanceAccumulatorOffset) = 0;
    *reinterpret_cast<unsigned char*>(bytes + kSpriteAnimInstancePlayingOffset) = 0;
    *reinterpret_cast<std::int16_t*>(bytes + kSpriteAnimInstanceFrameOffset) = 1;
    *reinterpret_cast<std::uint32_t*>(bytes + kSpriteAnimInstancePlaysDoneOffset) = 0;
    *reinterpret_cast<std::uint32_t*>(bytes + kSpriteAnimInstanceReservedOffset) = 0;
    if (registry->animInstanceRegister != nullptr) registry->animInstanceRegister(instance);
    return instance;
}

bool EnsureSpriteAnimDefinitionVtable(const SpriteRegistryBackend* registry) {
    if (g_spriteAnimDefinitionVtableReady) return true;
    if (registry == nullptr || registry->animatedVtable == nullptr ||
        registry->copyVtable == nullptr)
        return false;
    const void* source = registry->animatedVtable();
    if (source == nullptr) return false;
    if (!registry->copyVtable(g_spriteAnimDefinitionVtable, source)) return false;
    g_spriteAnimDefinitionVtable[kSpriteTypeSlotDestroy] =
        reinterpret_cast<void*>(&SpriteAnimDefinitionDestroy);
    g_spriteAnimDefinitionVtable[kSpriteTypeSlotCreateInstance] =
        reinterpret_cast<void*>(&SpriteAnimInstanceFactory);
    g_spriteAnimDefinitionVtableReady = true;
    return true;
}

void AbandonSpriteType(void* object, const SpriteRegistryBackend* registry) {
    if (object == nullptr) return;
    bool destroyed = false;
    __try {
        auto* vtable = *reinterpret_cast<void***>(object);
        if (vtable != nullptr && vtable[kSpriteTypeSlotDestroy] != nullptr) {
            reinterpret_cast<SpriteDestroyFn>(vtable[kSpriteTypeSlotDestroy])(object, 1);
            destroyed = true;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        destroyed = false;
    }
    if (!destroyed && registry != nullptr && registry->freeBlock != nullptr)
        registry->freeBlock(object);
}

int CallSpriteTypeFinaliseSafe(void* object, void* graphics) {
    __try {
        auto* vtable = *reinterpret_cast<void***>(object);
        auto finalise = vtable != nullptr
                            ? reinterpret_cast<SpriteFinaliseFn>(vtable[kSpriteTypeSlotFinalise])
                            : nullptr;
        if (finalise != nullptr) finalise(object, graphics);
        return 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

void* LookupSpriteTypeSafe(const SpriteRegistryBackend* registry, void* map, const void* name) {
    __try {
        return registry->findType(map, name);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}

bool BuildSpriteType(const FinishedSprite& job, const std::string& key, void* graphics,
                     const SpriteRegistryBackend* registry, std::string* failure,
                     void** outDefinition = nullptr) {
    if (outDefinition != nullptr) *outDefinition = nullptr;
    auto fail = [failure](const char* text) {
        if (failure != nullptr) *failure = text;
        return false;
    };
    if (registry == nullptr) return fail("the engine sprite-type seam is unavailable");
    const ck2net::SpriteStrip& strip = job.strip;
    const bool animated = strip.frameCount >= 2;
    if (animated && !EnsureSpriteAnimDefinitionVtable(registry))
        return fail("the animated definition vtable could not be built");
    if (registry->constructType == nullptr || registry->assignString == nullptr ||
        registry->insertType == nullptr)
        return fail("the engine sprite-type seam is incomplete");
    void* object = registry->allocate(kSpriteTypeBytes);
    if (object == nullptr) return fail("the 0x1a8 sprite type allocation failed");
    auto* bytes = static_cast<unsigned char*>(object);
    std::memset(bytes, 0, kSpriteTypeBytes);
    registry->constructType(object, graphics);
    registry->assignString(bytes + kSpriteTypeNameOffset, job.name.c_str(), job.name.length());
    registry->assignString(bytes + kSpriteTypeTextureFileOffset, key.c_str(), key.length());
    *reinterpret_cast<std::uint32_t*>(bytes + kSpriteTypeKindOffset) =
        animated ? kSpriteTypeKindAnimated : kSpriteTypeKindPlain;
    *reinterpret_cast<std::int32_t*>(bytes + kSpriteTypeNoOfFramesOffset) = strip.frameCount;
    *reinterpret_cast<std::uint32_t*>(bytes + kSpriteTypeMagicOffset) = kSpriteTypeMagic;
    *reinterpret_cast<std::uint32_t*>(bytes + kSpriteTypeFrameCountOffset) =
        static_cast<std::uint32_t>(strip.frameCount);
    *reinterpret_cast<void**>(bytes + kSpriteTypeDelaysOffset) = nullptr;
    *reinterpret_cast<std::uint32_t*>(bytes + kSpriteTypeTotalPlaysOffset) = strip.totalPlays;
    *reinterpret_cast<std::uint32_t*>(bytes + kSpriteTypeReservedOffset) = 0;
    if (animated) {
        *reinterpret_cast<void**>(object) = &g_spriteAnimDefinitionVtable[0];
        *reinterpret_cast<float*>(bytes + kSpriteTypeAnimationRateOffset) = 1.0f;
        *reinterpret_cast<unsigned char*>(bytes + kSpriteTypeLoopingOffset) =
            strip.looping ? 1 : 0;
        *reinterpret_cast<unsigned char*>(bytes + kSpriteTypePlayOnShowOffset) =
            job.playOnShow ? 1 : 0;
        if (strip.delays.size() < static_cast<std::size_t>(strip.frameCount)) {
            AbandonSpriteType(object, registry);
            return fail("the frame delay table is missing");
        }
        void* delays =
            registry->allocate(static_cast<std::size_t>(strip.frameCount) * sizeof(float));
        if (delays == nullptr) {
            AbandonSpriteType(object, registry);
            return fail("the frame delay table allocation failed");
        }
        std::memcpy(delays, strip.delays.data(),
                    static_cast<std::size_t>(strip.frameCount) * sizeof(float));
        *reinterpret_cast<void**>(bytes + kSpriteTypeDelaysOffset) = delays;
    }
    registry->insertType(static_cast<unsigned char*>(graphics) + kSpriteTypeMapOffset, object);
    // The tick's origin test: the type is live in the map from here on, and a faulting slot
    // 0x30 does not unregister it, so the definition is ours from this point.
    AddSpriteDefinition(object);
    if (outDefinition != nullptr) *outDefinition = object;
    // The engine post-.gfx pass order (FUN_140c4bfd0): the loaded flag first, then slot 0x30.
    *reinterpret_cast<unsigned char*>(bytes + kSpriteTypeLoadedFlagOffset) = 1;
    if (CallSpriteTypeFinaliseSafe(object, graphics) == 0) {
        Log(2, "sprite '%s' (mod '%s'): the sprite type finalise (slot 0x30) faulted after the "
               "insert - the type stays in the sprite-type map",
            job.name.c_str(), job.modId.c_str());
    }
    return true;
}

int SpriteGfxHelperRun(const char* baseName, const void* prefixList, int republicFlag,
                       SpriteGfxHelperOriginalFn original) {
    if (original == nullptr) return 0;
    if (baseName == nullptr || baseName[0] == '\0')
        return original(baseName, prefixList, republicFlag);
    const SpriteRegistryBackend* registry = CurrentSpriteRegistryBackend();
    if (registry == nullptr || registry->findType == nullptr)
        return original(baseName, prefixList, republicFlag);
    void* graphics =
        registry->resolveGraphics != nullptr ? registry->resolveGraphics() : nullptr;
    if (graphics == nullptr) return original(baseName, prefixList, republicFlag);
    std::string name("GFX_");
    name += baseName;
    void* definition = LookupSpriteTypeSafe(
        registry, static_cast<unsigned char*>(graphics) + kSpriteTypeMapOffset, &name);
    if (definition != nullptr && IsSpriteDefinition(definition)) return 1;
    return original(baseName, prefixList, republicFlag);
}

ck2se::HookHandle g_spriteGfxHook{};

int __cdecl SpriteGfxHelperDetour(const char* baseName, const void* prefixList, int republicFlag) {
    SpriteGfxHelperOriginalFn original = ck2se::hook_original<SpriteGfxHelperOriginalFn>(g_spriteGfxHook);
    return SpriteGfxHelperRun(baseName, prefixList, republicFlag, original);
}

// ---- animated instance tick detour (design 5.1) ----

using SpriteAnimTickFn = void (__cdecl*)(void*, float);

ck2se::HookHandle g_spriteAnimTickHook{};

#if defined(CK2NET_TEST_SEAMS)
// Reads the type name std::string at def+0x10 (MSVC layout: 16-byte buffer, size at +0x10,
// capacity at +0x18). POD-only for the SEH guard.
bool ReadSpriteTypeNameSafe(const void* definition, char* out, std::size_t capacity) noexcept {
    if (out == nullptr || capacity == 0) return false;
    out[0] = '\0';
    if (definition == nullptr) return false;
    __try {
        const auto* text =
            static_cast<const unsigned char*>(definition) + kSpriteTypeNameOffset;
        std::uint64_t size = 0;
        std::uint64_t cap = 0;
        std::memcpy(&size, text + 0x10, 8);
        std::memcpy(&cap, text + 0x18, 8);
        if (size >= capacity || size > 511 || cap < size) return false;
        const char* data = nullptr;
        if (cap < 0x10) {
            data = reinterpret_cast<const char*>(text);
        } else {
            std::memcpy(&data, text, 8);
        }
        if (data == nullptr) return false;
        std::memcpy(out, data, static_cast<std::size_t>(size));
        out[size] = '\0';
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        out[0] = '\0';
        return false;
    }
}
#endif

// The tick body: a CK2NET-owned definition runs the per-frame schedule, anything else takes
// the trampoline. The definition is ours only when BuildSpriteType inserted it (pointer set),
// never by reading a field past an engine definition.
void SpriteAnimTickRun(void* instance, float delta, SpriteAnimTickFn original) {
    void* definition = nullptr;
    bool ours = false;
    if (instance != nullptr) {
        __try {
            definition = *reinterpret_cast<void* const*>(
                static_cast<unsigned char*>(instance) + kSpriteAnimInstanceDefinitionOffset);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            definition = nullptr;
        }
        ours = IsSpriteDefinition(definition);
    }
    if (!ours) {
        if (original != nullptr) {
            original(instance, delta);
            return;
        }
        static LONG said = 0;
        if (InterlockedCompareExchange(&said, 1, 0) == 0)
            Log(2, "sprite animation: tick trampoline missing at detour entry - refusing to call "
                   "the target directly");
        return;
    }
    const auto* defBytes = static_cast<const unsigned char*>(definition);
    std::uint32_t kind = 0;
    const float* delays = nullptr;
    std::uint32_t frameCount = 0;
    std::uint32_t totalPlays = 0;
    unsigned char playOnShow = 0;
    __try {
        kind = *reinterpret_cast<const std::uint32_t*>(defBytes + kSpriteTypeKindOffset);
        delays = *reinterpret_cast<const float* const*>(defBytes + kSpriteTypeDelaysOffset);
        frameCount =
            *reinterpret_cast<const std::uint32_t*>(defBytes + kSpriteTypeFrameCountOffset);
        totalPlays = *reinterpret_cast<const std::uint32_t*>(defBytes + kSpriteTypeTotalPlaysOffset);
        playOnShow = defBytes[kSpriteTypePlayOnShowOffset];
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        delays = nullptr;
    }
    // A CK2NET plain definition (kind 0x36, no delay table) is not animated; leave the
    // instance alone. Set members are our 0x1a8 allocations, so +0x08 is safe to read.
    if (kind != kSpriteTypeKindAnimated || delays == nullptr || frameCount < 1) return;
    auto* bytes = static_cast<unsigned char*>(instance);
    ck2net::SpriteAnimState state;
    state.frame = *reinterpret_cast<const std::int16_t*>(bytes + kSpriteAnimInstanceFrameOffset);
    state.playing = bytes[kSpriteAnimInstancePlayingOffset] != 0;
    state.accumulator =
        *reinterpret_cast<const float*>(bytes + kSpriteAnimInstanceAccumulatorOffset);
    state.playsDone =
        *reinterpret_cast<const std::uint32_t*>(bytes + kSpriteAnimInstancePlaysDoneOffset);
    ck2net::SpriteAnimAdvance(&state, delays, static_cast<int>(frameCount), totalPlays,
                              playOnShow != 0, delta);
    *reinterpret_cast<std::int16_t*>(bytes + kSpriteAnimInstanceFrameOffset) =
        static_cast<std::int16_t>(state.frame);
    bytes[kSpriteAnimInstancePlayingOffset] = state.playing ? 1 : 0;
    std::memcpy(bytes + kSpriteAnimInstanceAccumulatorOffset, &state.accumulator, 4);
    std::memcpy(bytes + kSpriteAnimInstancePlaysDoneOffset, &state.playsDone, 4);
}

void __cdecl SpriteAnimTickDetour(void* instance, float delta) {
    SpriteAnimTickFn original = ck2se::hook_original<SpriteAnimTickFn>(g_spriteAnimTickHook);
    SpriteAnimTickRun(instance, delta, original);
}

#if defined(CK2NET_TEST_SEAMS)
void FakeRegistryEnsureVtables();
void __cdecl FakeRegistryTypeDestroy(void* object, int flags);
void __cdecl FakeRegistryTypeFinalise(void* object, void* graphics);
void __cdecl FakeRegistryTypeRelease(void* object);
void* __cdecl FakeRegistryTypeCreateInstance(void* definition, int flags);
void FakeRegistryDestroyEngineAnimated(void* object, int flags);
void* __cdecl FakeRegistryEngineAnimFactoryFake(void* definition, int flags);

alignas(8) void* g_fakePlainSpriteVtable[kSpriteTypeVtableSlots] = {};
alignas(8) void* g_fakeAnimatedSpriteVtable[kSpriteTypeVtableSlots] = {};
alignas(8) void* g_fakeAnimatedInstanceVtable[kSpriteTypeVtableSlots] = {};
bool g_fakeSpriteVtablesReady = false;

void FakeRegistryEnsureVtables() {
    if (g_fakeSpriteVtablesReady) return;
    g_fakeSpriteVtablesReady = true;
    for (std::size_t slot = 0; slot < kSpriteTypeVtableSlots; ++slot) {
        g_fakePlainSpriteVtable[slot] =
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x1000 + slot));
        g_fakeAnimatedSpriteVtable[slot] =
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x2000 + slot));
        g_fakeAnimatedInstanceVtable[slot] =
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x3000 + slot));
    }
    g_fakePlainSpriteVtable[kSpriteTypeSlotDestroy] =
        reinterpret_cast<void*>(&FakeRegistryTypeDestroy);
    g_fakePlainSpriteVtable[kSpriteTypeSlotFinalise] =
        reinterpret_cast<void*>(&FakeRegistryTypeFinalise);
    g_fakePlainSpriteVtable[kSpriteTypeSlotRelease] =
        reinterpret_cast<void*>(&FakeRegistryTypeRelease);
    g_fakePlainSpriteVtable[kSpriteTypeSlotCreateInstance] =
        reinterpret_cast<void*>(&FakeRegistryTypeCreateInstance);
    g_fakeAnimatedSpriteVtable[kSpriteTypeSlotDestroy] =
        reinterpret_cast<void*>(&FakeRegistryDestroyEngineAnimated);
    g_fakeAnimatedSpriteVtable[kSpriteTypeSlotFinalise] =
        reinterpret_cast<void*>(&FakeRegistryTypeFinalise);
    g_fakeAnimatedSpriteVtable[kSpriteTypeSlotRelease] =
        reinterpret_cast<void*>(&FakeRegistryTypeRelease);
    g_fakeAnimatedSpriteVtable[kSpriteTypeSlotCreateInstance] =
        reinterpret_cast<void*>(&FakeRegistryEngineAnimFactoryFake);
}

void FakeInitString(void* stringObject) {
    auto* bytes = static_cast<unsigned char*>(stringObject);
    std::uint64_t size = 0;
    std::uint64_t cap = 15;
    bytes[0] = 0;
    std::memcpy(bytes + 0x10, &size, 8);
    std::memcpy(bytes + 0x18, &cap, 8);
}

void FakeFreeString(void* stringObject) {
    auto* bytes = static_cast<unsigned char*>(stringObject);
    std::uint64_t cap = 0;
    std::memcpy(&cap, bytes + 0x18, 8);
    if (cap >= 0x10) {
        void* data = nullptr;
        std::memcpy(&data, bytes, 8);
        if (data != nullptr && data != bytes) std::free(data);
    }
}

void FakeAssignString(void* stringObject, const char* text, std::size_t length) {
    auto* bytes = static_cast<unsigned char*>(stringObject);
    FakeFreeString(stringObject);
    const char* source = text != nullptr ? text : "";
    std::uint64_t size = static_cast<std::uint64_t>(length);
    if (length <= 15) {
        std::memcpy(bytes, source, length);
        bytes[length] = 0;
        std::uint64_t cap = 15;
        std::memcpy(bytes + 0x10, &size, 8);
        std::memcpy(bytes + 0x18, &cap, 8);
        return;
    }
    void* data = std::malloc(length + 1);
    if (data != nullptr) {
        std::memcpy(data, source, length);
        static_cast<char*>(data)[length] = 0;
    }
    std::uint64_t cap = static_cast<std::uint64_t>(length) + 1;
    std::memcpy(bytes, &data, 8);
    std::memcpy(bytes + 0x10, &size, 8);
    std::memcpy(bytes + 0x18, &cap, 8);
}

bool FakeReadString(const void* stringObject, std::string* out) {
    const auto* bytes = static_cast<const unsigned char*>(stringObject);
    std::uint64_t size = 0;
    std::uint64_t cap = 0;
    std::memcpy(&size, bytes + 0x10, 8);
    std::memcpy(&cap, bytes + 0x18, 8);
    if (size > 4096 || cap < size) return false;
    const char* data = nullptr;
    if (cap < 0x10) {
        data = reinterpret_cast<const char*>(bytes);
    } else {
        std::memcpy(&data, bytes, 8);
    }
    if (data == nullptr) return false;
    if (out != nullptr) out->assign(data, static_cast<std::size_t>(size));
    return true;
}

void FakeRegistryFreeStrings(void* object) {
    auto* bytes = static_cast<unsigned char*>(object);
    FakeFreeString(bytes + kSpriteTypeNameOffset);
    FakeFreeString(bytes + 0x58);
    FakeFreeString(bytes + kSpriteTypeTextureFileOffset);
    FakeFreeString(bytes + 0x160);
}

void* FakeRegistryResolveGraphics() { return FakeUpload().graphics; }

void* FakeRegistryAllocate(std::size_t size) {
    SpriteUploadFakeState& state = FakeUpload();
    if (size == kSpriteTypeBytes) {
        ++state.typeAllocCalls;
        state.typeAllocSize = static_cast<int>(size);
        if ((state.registryFaultMask & 1) != 0) return nullptr;
    } else if (size == kSpriteAnimInstanceBytes) {
        ++state.registryInstanceAllocCalls;
        state.registryInstanceAllocSize = static_cast<int>(size);
        if ((state.registryFaultMask & 8) != 0) return nullptr;
    } else {
        ++state.delayAllocCalls;
        state.delayAllocSize = static_cast<int>(size);
        if ((state.registryFaultMask & 2) != 0) return nullptr;
    }
    void* block = std::malloc(size);
    if (block == nullptr) return nullptr;
    std::memset(block, 0, size);
    ++state.liveTypeBlocks;
    return block;
}

void FakeRegistryFree(void* block) {
    SpriteUploadFakeState& state = FakeUpload();
    ++state.typeFreeCalls;
    if (block == nullptr) return;
    if (state.liveTypeBlocks > 0) --state.liveTypeBlocks;
    std::free(block);
}

void FakeRegistryConstructType(void* object, void* graphics) {
    FakeRegistryEnsureVtables();
    SpriteUploadFakeState& state = FakeUpload();
    auto* bytes = static_cast<unsigned char*>(object);
    std::memset(bytes, 0, kSpriteTypeBytes);
    FakeInitString(bytes + kSpriteTypeNameOffset);
    FakeInitString(bytes + 0x58);
    FakeInitString(bytes + kSpriteTypeTextureFileOffset);
    FakeInitString(bytes + 0x160);
    *reinterpret_cast<unsigned short*>(bytes + 0x44) = 0x101;
    *reinterpret_cast<unsigned char*>(bytes + kSpriteTypeLoadedFlagOffset) = 0;
    *reinterpret_cast<void**>(bytes + 0x50) = graphics;
    *reinterpret_cast<std::int32_t*>(bytes + kSpriteTypeNoOfFramesOffset) = 1;
    *reinterpret_cast<std::int32_t*>(bytes + 0x150) = -1;
    *reinterpret_cast<void**>(object) = &g_fakePlainSpriteVtable[0];
    *reinterpret_cast<std::int32_t*>(bytes + kSpriteTypeKindOffset) = 0x18e;
    ++state.registryCtorCalls;
}

void* FakeRegistryAssignString(void* stringObject, const char* text, std::size_t length) {
    ++FakeUpload().registryAssignCalls;
    FakeAssignString(stringObject, text, length);
    return stringObject;
}

void FakeRegistryInsertType(void* map, void* object) {
    (void)map;
    SpriteUploadFakeState& state = FakeUpload();
    ++state.registryInsertCalls;
    std::string name;
    FakeReadString(static_cast<unsigned char*>(object) + kSpriteTypeNameOffset, &name);
    state.typeMap.push_back(SpriteFakeMapEntry{name, object});
}

void* FakeRegistryFindType(void* map, const void* nameString) {
    (void)map;
    SpriteUploadFakeState& state = FakeUpload();
    ++state.registryFindCalls;
    if (state.mapHasName != 0) return static_cast<void*>(state.mapToken);
    if (nameString == nullptr) return nullptr;
    const std::string& key = *static_cast<const std::string*>(nameString);
    for (std::size_t at = state.typeMap.size(); at > 0; --at) {
        if (state.typeMap[at - 1].name == key) return state.typeMap[at - 1].object;
    }
    return nullptr;
}

int FakeRegistryCopyVtable(void* out, const void* source) {
    if ((FakeUpload().registryFaultMask & 4) != 0) return 0;
    FakeRegistryEnsureVtables();
    if (out == nullptr || source == nullptr) return 0;
    std::memcpy(out, source, kSpriteTypeVtableBytes);
    ++FakeUpload().registryVtableCopyCalls;
    return 1;
}

const void* FakeRegistryAnimatedVtable() {
    FakeRegistryEnsureVtables();
    return g_fakeAnimatedSpriteVtable;
}

void FakeRegistryDestroyEngineAnimated(void* object, int flags) {
    SpriteUploadFakeState& state = FakeUpload();
    ++state.registryEngineAnimDestroyCalls;
    if (object == nullptr) return;
    FakeRegistryFreeStrings(object);
    if ((flags & 1) != 0) FakeRegistryFree(object);
}

void FakeRegistryAnimInstanceCtor(void* instance, int flags, void* definition) {
    (void)flags;
    auto* bytes = static_cast<unsigned char*>(instance);
    *reinterpret_cast<void**>(bytes + 0x1A8) = definition;
    *reinterpret_cast<void**>(bytes + 0x28) = definition;
    *reinterpret_cast<void**>(instance) = &g_fakeAnimatedInstanceVtable[0];
}

void FakeRegistryAnimInstanceRegister(void* instance) {
    SpriteUploadFakeState& state = FakeUpload();
    ++state.registryInstanceRegisterCalls;
    state.typeInstances.push_back(instance);
}

const void* FakeRegistryAnimInstanceVtable() {
    FakeRegistryEnsureVtables();
    return g_fakeAnimatedInstanceVtable;
}

void* FakeRegistryAnimVectorBegin() {
    SpriteUploadFakeState& state = FakeUpload();
    return state.typeInstances.empty() ? nullptr : state.typeInstances.data();
}

void* FakeRegistryAnimVectorEnd() {
    SpriteUploadFakeState& state = FakeUpload();
    return state.typeInstances.empty()
               ? nullptr
               : state.typeInstances.data() + state.typeInstances.size();
}

void __cdecl FakeRegistryTypeDestroy(void* object, int flags) {
    ++FakeUpload().registryDestroyCalls;
    if (object == nullptr) return;
    FakeRegistryFreeStrings(object);
    if ((flags & 1) != 0) FakeRegistryFree(object);
}

void __cdecl FakeRegistryTypeFinalise(void* object, void* graphics) {
    SpriteUploadFakeState& state = FakeUpload();
    ++state.registryFinaliseCalls;
    if ((state.registryFaultMask & 16) != 0)
        RaiseException(0xC0000005u, 0, 0, nullptr);
    auto* bytes = static_cast<unsigned char*>(object);
    state.registryFinaliseFlag =
        *reinterpret_cast<const unsigned char*>(bytes + kSpriteTypeLoadedFlagOffset);
    void* storedGraphics = *reinterpret_cast<void**>(bytes + 0x50);
    state.registryFinaliseGraphicsOk =
        (graphics != nullptr && storedGraphics == graphics) ? 1 : 0;
}

void __cdecl FakeRegistryTypeRelease(void* object) {
    ++FakeUpload().registryReleaseCalls;
    if (object != nullptr)
        *reinterpret_cast<std::int32_t*>(static_cast<unsigned char*>(object) + 0x150) = -1;
}

void* __cdecl FakeRegistryTypeCreateInstance(void* definition, int flags) {
    (void)definition;
    (void)flags;
    return nullptr;
}

void* __cdecl FakeRegistryEngineAnimFactoryFake(void* definition, int flags) {
    (void)definition;
    (void)flags;
    return nullptr;
}

void* FakeTypeObjectFor(const char* name) {
    if (name == nullptr) return nullptr;
    SpriteUploadFakeState& state = FakeUpload();
    for (std::size_t at = state.typeMap.size(); at > 0; --at) {
        if (state.typeMap[at - 1].name == name) return state.typeMap[at - 1].object;
    }
    return nullptr;
}

int __cdecl FakeGfxHelperOriginal(const char* baseName, const void*, int) {
    SpriteUploadFakeState& state = FakeUpload();
    ++state.gfxTrampolineCalls;
    std::string name("GFX_");
    if (baseName != nullptr) name += baseName;
    void* found = FakeTypeObjectFor(name.c_str());
    if (found == nullptr) {
        ++state.gfxMissLogged;
        Log(1, "Attempting to interface texture on inexistent sprite type: %s", name.c_str());
        return 0;
    }
    ++state.gfxPhysfsProbes;
    ++state.gfxSlotD0Calls;
    return 1;
}

const SpriteRegistryBackend g_fakeSpriteRegistryBackend{
    &FakeRegistryResolveGraphics, &FakeRegistryAllocate, &FakeRegistryFree,
    &FakeRegistryConstructType, &FakeRegistryAssignString, &FakeRegistryInsertType,
    &FakeRegistryFindType, &FakeRegistryCopyVtable, &FakeRegistryAnimatedVtable,
    &FakeRegistryDestroyEngineAnimated, &FakeRegistryAnimInstanceCtor,
    &FakeRegistryAnimInstanceRegister, &FakeRegistryAnimInstanceVtable,
    &FakeRegistryAnimVectorBegin, &FakeRegistryAnimVectorEnd};
#endif

const SpriteRegistryBackend* CurrentSpriteRegistryBackend() {
#if defined(CK2NET_TEST_SEAMS)
    return &g_fakeSpriteRegistryBackend;
#else
    return EnsureSpriteRegistryEngine() ? &g_defaultSpriteRegistryBackend : nullptr;
#endif
}

bool IsPowerOfTwoSize(int value) noexcept {
    return value > 0 && (value & (value - 1)) == 0;
}

int NextPowerOfTwoSize(int value) noexcept {
    if (value <= 0) return 0;
    if (value > 0x40000000) return 0;
    int result = 1;
    while (result < value) result <<= 1;
    return result;
}

void CopyStripToLocked(const std::uint8_t* rgba, int width, int height, void* bits, int pitch) {
    auto* destination = static_cast<unsigned char*>(bits);
    for (int y = 0; y < height; ++y) {
        const std::uint8_t* sourceRow = rgba + static_cast<std::size_t>(y) *
                                                  static_cast<std::size_t>(width) * 4u;
        unsigned char* destinationRow =
            destination + static_cast<long long>(y) * static_cast<long long>(pitch);
        for (int x = 0; x < width; ++x) {
            const std::uint8_t* source = sourceRow + static_cast<std::size_t>(x) * 4u;
            unsigned char* target = destinationRow + static_cast<std::size_t>(x) * 4u;
            target[0] = source[2];  // D3DFMT_A8R8G8B8 in little-endian memory: B, G, R, A
            target[1] = source[1];
            target[2] = source[0];
            target[3] = source[3];
        }
    }
}

void RemoveWorkerSprite(const std::string& name) {
    for (std::size_t index = 0; index < g_workerSprites.size();) {
        if (g_workerSprites[index].name == name) {
            g_workerSprites.erase(g_workerSprites.begin() + static_cast<std::ptrdiff_t>(index));
        } else {
            ++index;
        }
    }
}

// The newest registration record for a name: overrides append a record, so the latest one is
// the definition the map currently resolves.
const SpriteTextureSlotRecord* LatestRegisteredRecord(const std::string& name) {
    for (auto it = g_spriteSlots.rbegin(); it != g_spriteSlots.rend(); ++it) {
        if (it->name == name) return &*it;
    }
    return nullptr;
}

bool RegisteredByMod(const std::string& name, const std::string& modId) {
    for (const SpriteTextureSlotRecord& record : g_spriteSlots) {
        if (record.name == name && record.modId == modId) return true;
    }
    return false;
}

// The previous definition's builder options for a Configure-time prefill: an earlier CK2NET
// declaration (pending, queued or registered) answers its declared options; otherwise the live
// engine map is consulted by ReadLiveSpriteOptions. Returns false when the name is unknown.
bool DeclaredSpriteOptions(const std::string& name, bool* playOnShow, int* loopCount) {
    auto fromOptions = [&](const ck2net::SpriteOptions& options) {
        *playOnShow = (options.flags & ck2net::kSpriteFlagPlayOnShow) != 0;
        *loopCount = (options.flags & ck2net::kSpriteFlagLoopCount) != 0 ? options.loopCount : -1;
    };
    for (auto it = g_pendingSprites.rbegin(); it != g_pendingSprites.rend(); ++it) {
        if (it->name == name) {
            fromOptions(it->options);
            return true;
        }
    }
    for (auto it = g_workerSprites.rbegin(); it != g_workerSprites.rend(); ++it) {
        if (it->name == name) {
            fromOptions(it->options);
            return true;
        }
    }
    const SpriteTextureSlotRecord* record = LatestRegisteredRecord(name);
    if (record != nullptr) {
        *playOnShow = record->playOnShow;
        *loopCount = record->loopCount;
        return true;
    }
    return false;
}

void ReadLiveSpriteOptions(void* definition, const SpriteRegistryBackend* registry,
                           bool* playOnShow, int* loopCount) {
    *playOnShow = true;
    *loopCount = -1;
    if (definition == nullptr) return;
    if (IsSpriteDefinition(definition)) {
        // A registered CK2NET definition normally answers from its declaration record; this
        // fallback derives the options from the stored animation fields (plain keeps defaults).
        __try {
            const auto* bytes = static_cast<const unsigned char*>(definition);
            const auto kind = *reinterpret_cast<const std::uint32_t*>(bytes + kSpriteTypeKindOffset);
            if (kind == kSpriteTypeKindAnimated) {
                *playOnShow = bytes[kSpriteTypePlayOnShowOffset] != 0;
                *loopCount = bytes[kSpriteTypeLoopingOffset] != 0 ? 0 : -1;
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            *playOnShow = true;
            *loopCount = -1;
        }
        return;
    }
    // Only a frameAnimatedSpriteType has the +0x188..+0x18d run: a plain spriteType object is
    // 0x188 bytes, so the vtable identity gates the read.
    __try {
        void* vtable = *reinterpret_cast<void* const*>(definition);
        const void* engineAnimated = registry != nullptr && registry->animatedVtable != nullptr
                                         ? registry->animatedVtable()
                                         : nullptr;
        const void* patchedAnimated =
            g_spriteAnimDefinitionVtableReady ? &g_spriteAnimDefinitionVtable[0] : nullptr;
        const bool animated =
            (engineAnimated != nullptr && vtable == const_cast<void*>(engineAnimated)) ||
            (patchedAnimated != nullptr && vtable == patchedAnimated);
        if (animated) {
            const auto* bytes = static_cast<const unsigned char*>(definition);
            *playOnShow = bytes[kSpriteTypePlayOnShowOffset] != 0;
            *loopCount = bytes[kSpriteTypeLoopingOffset] != 0 ? 0 : -1;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        *playOnShow = true;
        *loopCount = -1;
    }
}

struct SpriteUploadContext {
    const SpriteUploadBackend* backend = nullptr;
    void* graphics = nullptr;
    void* device = nullptr;
    void* handler = nullptr;
    bool potOption = false;
    int maxWidth = 0;
    int maxHeight = 0;
};

void ConsumeFinishedSprite(FinishedSprite& job, const SpriteUploadContext& context) {
    const SpriteUploadBackend* backend = context.backend;
    if (backend == nullptr) return;
    const std::string& name = job.name;
    const std::string& mod = job.modId;

    // Same-mod duplicate: a duplicate inside one Configure still reaches the worker and is
    // refused here; a later mod overriding an earlier mod's or a .gfx definition is an override.
    if (RegisteredByMod(name, mod)) {
        Log(1, "sprite '%s' (mod '%s'): this mod already registered that name - refused, "
               "nothing registered", name.c_str(), mod.c_str());
        return;
    }
    void* previousType = nullptr;
    if (backend->findSpriteType != nullptr) {
        std::string lookupName(name);
        previousType = backend->findSpriteType(context.graphics, &lookupName);
    }
    const SpriteTextureSlotRecord* previousRecord = LatestRegisteredRecord(name);
    const bool overriding = previousType != nullptr || previousRecord != nullptr;

    const ck2net::SpriteStrip& strip = job.strip;
    int width = strip.width;
    int height = strip.height;
    const std::size_t expectedBytes = static_cast<std::size_t>(strip.width) *
                                      static_cast<std::size_t>(strip.height) * 4u;
    if (strip.width <= 0 || strip.height <= 0 || strip.frameCount <= 0 ||
        strip.rgba.size() < expectedBytes) {
        Log(1, "sprite '%s' (mod '%s'): the finished strip is empty or malformed - refused, "
               "nothing registered", name.c_str(), mod.c_str());
        return;
    }

    int textureWidth = width;
    int textureHeight = height;
    if (context.potOption) {
        // FUN_140c9c110 divides the registered texture width into frameCount equal columns, so a
        // padded width moves every frame boundary off its column; only a single frame (one
        // column) or a width that is already a power of two keeps the frame columns.
        if (strip.frameCount > 1 && !IsPowerOfTwoSize(width)) {
            Log(1, "sprite '%s' (mod '%s'): forced power-of-two textures is on and the %dx%d "
                   "strip of %d frames has a non-power-of-two width - refused, nothing registered",
                name.c_str(), mod.c_str(), width, height, strip.frameCount);
            return;
        }
        textureWidth = NextPowerOfTwoSize(width);
        textureHeight = NextPowerOfTwoSize(height);
        if (textureWidth <= 0 || textureHeight <= 0) {
            Log(1, "sprite '%s' (mod '%s'): the %dx%d strip cannot be padded to a power of two - "
                   "refused, nothing registered", name.c_str(), mod.c_str(), width, height);
            return;
        }
    }

    // The caps check covers the padded texture size, before the padded vector is allocated;
    // the refusal line stays in source-strip dimensions.
    if (textureWidth > context.maxWidth || textureHeight > context.maxHeight) {
        Log(1, "sprite '%s' (mod '%s'): strip %dx%d exceeds the device texture limit %dx%d - "
               "refused, nothing registered", name.c_str(), mod.c_str(), width, height,
            context.maxWidth, context.maxHeight);
        return;
    }

    std::vector<std::uint8_t> padded;
    if (textureWidth != width || textureHeight != height) {
        const std::size_t paddedBytes = static_cast<std::size_t>(textureWidth) *
                                        static_cast<std::size_t>(textureHeight) * 4u;
        padded.assign(paddedBytes, 0);
        const std::size_t rowBytes = static_cast<std::size_t>(width) * 4u;
        for (int y = 0; y < height; ++y) {
            std::memcpy(padded.data() + static_cast<std::size_t>(y) *
                                            static_cast<std::size_t>(textureWidth) * 4u,
                        strip.rgba.data() + static_cast<std::size_t>(y) * rowBytes, rowBytes);
        }
        Log(0, "sprite '%s' (mod '%s'): strip %dx%d padded to %dx%d for the forced "
               "power-of-two texture option", name.c_str(), mod.c_str(), width, height,
            textureWidth, textureHeight);
        width = textureWidth;
        height = textureHeight;
    }
    // FUN_140c973c0 writes the slot before checking the allocator's -1, so a full table is
    // refused here rather than letting the engine write one slot before the table start.
    if (backend->slotCount != nullptr &&
        backend->slotCount(context.handler) >= kSpriteTextureHandlerSlots) {
        Log(1, "sprite '%s' (mod '%s'): the texture handler has no free slot (%d slots) - "
               "refused, nothing registered", name.c_str(), mod.c_str(),
            kSpriteTextureHandlerSlots);
        return;
    }

    void* texture = nullptr;
    if (backend->createTexture == nullptr ||
        !backend->createTexture(context.device, width, height, &texture) || texture == nullptr) {
        Log(1, "sprite '%s' (mod '%s'): CreateTexture %dx%d A8R8G8B8 MANAGED failed - nothing "
               "registered", name.c_str(), mod.c_str(), width, height);
        return;
    }
    int pitch = 0;
    void* bits = nullptr;
    const int locked = backend->lockTexture(texture, &pitch, &bits);
    if (!locked || bits == nullptr ||
        static_cast<long long>(pitch) < static_cast<long long>(width) * 4) {
        if (locked) backend->unlockTexture(texture);
        backend->releaseTexture(texture);
        Log(1, "sprite '%s' (mod '%s'): LockRect %dx%d failed - nothing registered",
            name.c_str(), mod.c_str(), width, height);
        return;
    }
    const std::uint8_t* pixels = padded.empty() ? strip.rgba.data() : padded.data();
    CopyStripToLocked(pixels, width, height, bits, pitch);
    if (!backend->unlockTexture(texture)) {
        backend->releaseTexture(texture);
        Log(1, "sprite '%s' (mod '%s'): UnlockRect %dx%d failed - nothing registered",
            name.c_str(), mod.c_str(), width, height);
        return;
    }

    void* wrapper = backend->allocate(kSpriteWrapperBytes);
    if (wrapper == nullptr) {
        backend->releaseTexture(texture);
        Log(1, "sprite '%s' (mod '%s'): the 0x20 texture wrapper allocation failed - nothing "
               "registered", name.c_str(), mod.c_str());
        return;
    }
    std::memset(wrapper, 0, kSpriteWrapperBytes);
    *static_cast<void**>(wrapper) = texture;

    const std::string key = "ck2net/sprite/" + mod + "/" + name;
    int dims[2] = {width, height};
    const int index = backend->registerSlot(context.handler, &key, wrapper, dims);
    if (index < 0 || index >= kSpriteTextureHandlerSlots) {
        backend->releaseTexture(texture);
        backend->freeBlock(wrapper);
        Log(1, "sprite '%s' (mod '%s'): the texture handler refused the slot (%d slots) - "
               "nothing registered", name.c_str(), mod.c_str(), kSpriteTextureHandlerSlots);
        return;
    }

    void* storedWrapper = nullptr;
    int storedWidth = width;
    int storedHeight = height;
    const bool readBack = backend->readSlot != nullptr &&
                          backend->readSlot(context.handler, index, &storedWrapper, &storedWidth,
                                            &storedHeight);
    if (!readBack) {
        storedWidth = width;
        storedHeight = height;
    }
    Log(0, "sprite '%s' (mod '%s'): texture slot %d registered (key '%s', %dx%d, %d frame(s), "
           "source '%s')", name.c_str(), mod.c_str(), index, key.c_str(), storedWidth,
        storedHeight, strip.frameCount, job.source.c_str());

    const SpriteRegistryBackend* registry = CurrentSpriteRegistryBackend();
    std::string typeFailure;
    void* definition = nullptr;
    if (!BuildSpriteType(job, key, context.graphics, registry, &typeFailure, &definition)) {
        Log(1, "sprite '%s' (mod '%s'): registering the sprite type failed (%s) - the texture "
               "slot was released, nothing registered", name.c_str(), mod.c_str(),
            typeFailure.c_str());
        SpriteReleaseTextureSlot(context.handler, index);
        return;
    }
    if (overriding) {
        // The earlier type object is never freed here: the prepending map insert leaves its
        // node in the bucket chain (so map teardown destroys it like any other element) and
        // live instances keep pointing at it and at its texture.
        if (previousRecord != nullptr &&
            (previousType == nullptr || IsSpriteDefinition(previousType))) {
            Log(0, "sprite '%s' (mod '%s'): overrides the existing sprite definition "
                   "(previous: CK2NET sprite from mod '%s', texture slot %d retained)",
                name.c_str(), mod.c_str(), previousRecord->modId.c_str(), previousRecord->index);
        } else {
            Log(0, "sprite '%s' (mod '%s'): overrides the existing sprite definition "
                   "(previous: .gfx engine type, the old type object stays mapped for its live "
                   "instances)", name.c_str(), mod.c_str());
        }
    }
    Log(0, "sprite '%s' (mod '%s'): registered (%s, %dx%d x %d frames, strip %dx%d, texture "
           "slot %d, source '%s')", name.c_str(), mod.c_str(),
        strip.frameCount >= 2 ? "animated" : "plain", strip.frameWidth, strip.frameHeight,
        strip.frameCount, storedWidth, storedHeight, index, job.source.c_str());

    SpriteMarkRegistered(name.c_str());
    SpriteTextureSlotRecord record;
    record.modId = mod;
    record.name = name;
    record.key = key;
    record.index = index;
    record.width = storedWidth;
    record.height = storedHeight;
    record.frames = strip.frameCount;
    record.playOnShow = job.playOnShow;
    record.loopCount = job.loopCount;
    record.definition = definition;
    record.handler = context.handler;
    g_spriteSlots.push_back(std::move(record));
}

void RetainFinishedSprites(std::vector<FinishedSprite>& ready, std::size_t from) {
    if (from >= ready.size()) return;
    std::lock_guard<std::mutex> lock(g_spriteMutex);
    g_spriteReady.insert(g_spriteReady.begin(),
                         std::make_move_iterator(ready.begin() + static_cast<std::ptrdiff_t>(from)),
                         std::make_move_iterator(ready.end()));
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
    finished.loopCount = (item.options.flags & ck2net::kSpriteFlagLoopCount) != 0
                             ? item.options.loopCount
                             : -1;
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
        g_spriteWorkerThread = new std::thread(&SpriteWorkerProc);
    } catch (...) {
        g_spriteWorkerThread = nullptr;
        return false;
    }
    g_spriteWorkerStarted = true;
    g_spriteWorkerStop = false;
    return true;
}

// Stops and joins the worker (when one ever started) and drops queued, finished and failed work.
void StopSpriteWorker() {
    std::thread* joining = nullptr;
    {
        std::lock_guard<std::mutex> lock(g_spriteMutex);
        g_spriteWorkerStop = true;
        g_spriteQueue.clear();
        joining = g_spriteWorkerThread;
        g_spriteWorkerThread = nullptr;
    }
    g_spriteCv.notify_all();
    if (joining != nullptr) {
        try {
            if (joining->joinable()) joining->join();
        } catch (...) {
        }
        // A failed join (for example a self-join) leaves the handle joinable; destroying a
        // joinable std::thread calls std::terminate, so detach first and never delete one that
        // is still joinable.
        if (joining->joinable()) {
            try {
                joining->detach();
            } catch (...) {
            }
        }
        if (!joining->joinable()) delete joining;
    }
    std::lock_guard<std::mutex> lock(g_spriteMutex);
    g_spriteWorkerStarted = false;
    g_spriteWorkerStop = false;
    g_spriteWorkerBusy = false;
    g_spriteQueue.clear();
    g_spriteReady.clear();
    g_spriteFailed.clear();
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

#if defined(CK2NET_TEST_SEAMS)
// The live frame query (game thread only): walk the global animated instance vector at
// DAT_141777820 (begin, end at +8) and answer the 1-based frame (instance + 0x62) of the first
// instance whose definition name (def + 0x10) matches; 0 when none matches. Harness only: the
// shipped plugin exports Ck2sePlugin_Load and Ck2sePlugin_Version and nothing else.
int SpriteLiveFrame(const char* name) noexcept {
    if (name == nullptr || name[0] == '\0') return 0;
    const SpriteRegistryBackend* registry = CurrentSpriteRegistryBackend();
    if (registry == nullptr || registry->animVectorBegin == nullptr ||
        registry->animVectorEnd == nullptr)
        return 0;
    const unsigned char* begin = static_cast<const unsigned char*>(registry->animVectorBegin());
    const unsigned char* end = static_cast<const unsigned char*>(registry->animVectorEnd());
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    __try {
        for (const unsigned char* slot = begin; slot + sizeof(void*) <= end;
             slot += sizeof(void*)) {
            const void* instance = nullptr;
            std::memcpy(&instance, slot, sizeof(instance));
            if (instance == nullptr) continue;
            void* definition = nullptr;
            std::memcpy(&definition,
                        static_cast<const unsigned char*>(instance) +
                            kSpriteAnimInstanceDefinitionOffset,
                        sizeof(definition));
            if (definition == nullptr) continue;
            char typeName[512];
            if (!ReadSpriteTypeNameSafe(definition, typeName, sizeof(typeName))) continue;
            if (std::strcmp(typeName, name) != 0) continue;
            std::int16_t frame = 0;
            std::memcpy(&frame,
                        static_cast<const unsigned char*>(instance) +
                            kSpriteAnimInstanceFrameOffset,
                        2);
            return frame > 0 ? static_cast<int>(frame) : 0;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
    return 0;
}
#endif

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

unsigned char __cdecl TableReadSpriteOptions(const char* name, int* outPlayOnShow,
                                             int* outLoopCount) {
    if (name == nullptr || name[0] == '\0' || outPlayOnShow == nullptr ||
        outLoopCount == nullptr)
        return 6;
    bool playOnShow = true;
    int loopCount = -1;
    if (DeclaredSpriteOptions(std::string(name), &playOnShow, &loopCount)) {
        *outPlayOnShow = playOnShow ? 1 : 0;
        *outLoopCount = loopCount;
        return 0;
    }
    const SpriteRegistryBackend* registry = CurrentSpriteRegistryBackend();
    if (registry != nullptr && registry->findType != nullptr) {
        void* graphics =
            registry->resolveGraphics != nullptr ? registry->resolveGraphics() : nullptr;
        if (graphics != nullptr) {
            std::string lookup(name);
            void* definition = LookupSpriteTypeSafe(
                registry, static_cast<unsigned char*>(graphics) + kSpriteTypeMapOffset, &lookup);
            if (definition != nullptr) {
                ReadLiveSpriteOptions(definition, registry, &playOnShow, &loopCount);
                *outPlayOnShow = playOnShow ? 1 : 0;
                *outLoopCount = loopCount;
                return 0;
            }
        }
    }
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
    for (const std::string& name : failed) RemoveWorkerSprite(name);
    if (ready.empty()) return;

    const SpriteUploadBackend* backend = CurrentSpriteUploadBackend();
    if (backend == nullptr) {
        Log(2, "sprite upload: the engine texture seam is unavailable - %zu finished sprite(s) "
               "dropped", ready.size());
        for (const FinishedSprite& job : ready) RemoveWorkerSprite(job.name);
        return;
    }
    void* graphics = backend->resolveGraphics != nullptr ? backend->resolveGraphics() : nullptr;
    if (graphics == nullptr) {
        for (const FinishedSprite& job : ready) {
            Log(1, "sprite '%s' (mod '%s'): the renderer is not ready - dropped",
                job.name.c_str(), job.modId.c_str());
            RemoveWorkerSprite(job.name);
        }
        return;
    }
    void* device = nullptr;
    void* handler = nullptr;
    int cooperative = 0;
    const int sceneRead = backend->deviceState != nullptr
                              ? backend->deviceState(graphics, &device, &handler, &cooperative)
                              : 0;
    if (sceneRead == 0 || device == nullptr || cooperative == 0) {
        if (!g_spriteDeferLogged) {
            g_spriteDeferLogged = true;
            Log(1, "sprite upload: the device is not cooperative (renderer not ready) - %zu "
                   "sprite(s) wait for the next tick", ready.size());
        }
        RetainFinishedSprites(ready, 0);
        return;
    }
    if (handler == nullptr) {
        for (const FinishedSprite& job : ready) {
            Log(1, "sprite '%s' (mod '%s'): the texture handler is unavailable - dropped",
                job.name.c_str(), job.modId.c_str());
            RemoveWorkerSprite(job.name);
        }
        return;
    }
    int maxWidth = 0;
    int maxHeight = 0;
    if (backend->deviceCaps == nullptr ||
        !backend->deviceCaps(device, &maxWidth, &maxHeight) || maxWidth <= 0 ||
        maxHeight <= 0) {
        for (const FinishedSprite& job : ready) {
            Log(1, "sprite '%s' (mod '%s'): the device texture limits did not resolve - dropped",
                job.name.c_str(), job.modId.c_str());
            RemoveWorkerSprite(job.name);
        }
        return;
    }
    g_spriteDeferLogged = false;

    SpriteUploadContext context;
    context.backend = backend;
    context.graphics = graphics;
    context.device = device;
    context.handler = handler;
    context.potOption = backend->potOptionEnabled != nullptr && backend->potOptionEnabled() != 0;
    context.maxWidth = maxWidth;
    context.maxHeight = maxHeight;
    for (FinishedSprite& job : ready) {
        try {
            ConsumeFinishedSprite(job, context);
        } catch (const std::exception& exception) {
            Log(2, "sprite '%s' (mod '%s'): the game-thread upload failed: %s", job.name.c_str(),
                job.modId.c_str(), exception.what());
        } catch (...) {
            Log(2, "sprite '%s' (mod '%s'): the game-thread upload failed", job.name.c_str(),
                job.modId.c_str());
        }
        RemoveWorkerSprite(job.name);
    }
}

// Game-thread only: joins the worker, so it must never be called from DllMain or with a loader
// lock held. CK2SE keeps a loaded plugin for the process lifetime; process exit ends the worker
// and it holds no game pointer, so there is no detach hook.
void SpriteShutdown() {
    g_spriteShutdown.store(true, std::memory_order_release);
    g_spriteDeferLogged = false;
    StopSpriteWorker();
    g_pendingSprites.clear();
    g_workerSprites.clear();
    g_registeredSprites.clear();
    g_spriteSlots.clear();
    ClearSpriteDefinitions();
#if defined(CK2NET_TEST_SEAMS)
    FakeUpload().slots.clear();
    FakeUpload().typeMap.clear();
    FakeUpload().typeInstances.clear();
    g_spriteAnimDefinitionVtableReady = false;
#endif
}

void SpriteClearPending() noexcept {
    StopSpriteWorker();
    g_spriteShutdown.store(false, std::memory_order_release);
    g_spriteDeferLogged = false;
    g_pendingSprites.clear();
    g_workerSprites.clear();
    g_registeredSprites.clear();
    g_spriteSlots.clear();
    ClearSpriteDefinitions();
#if defined(CK2NET_TEST_SEAMS)
    FakeUpload().slots.clear();
    FakeUpload().typeMap.clear();
    FakeUpload().typeInstances.clear();
    g_spriteAnimDefinitionVtableReady = false;
#endif
}

void SpriteMarkRegistered(const char* name) {
    if (name == nullptr || name[0] == '\0') return;
    for (const std::string& registered : g_registeredSprites) {
        if (registered == name) return;
    }
    g_registeredSprites.emplace_back(name);
}

void SpriteReleaseTextureSlot(void* handler, int index) noexcept {
    if (handler == nullptr || index < 0) return;
    const SpriteUploadBackend* backend = CurrentSpriteUploadBackend();
    if (backend == nullptr || backend->releaseSlot == nullptr) return;
    backend->releaseSlot(handler, index);
    for (std::size_t at = 0; at < g_spriteSlots.size(); ++at) {
        if (g_spriteSlots[at].handler != handler || g_spriteSlots[at].index != index) continue;
        const std::string releasedName = g_spriteSlots[at].name;
        g_spriteSlots.erase(g_spriteSlots.begin() + static_cast<std::ptrdiff_t>(at));
        // An override keeps the old slot record, so the name stays registered while any
        // record for it remains.
        bool stillRegistered = false;
        for (const SpriteTextureSlotRecord& record : g_spriteSlots) {
            if (record.name == releasedName) {
                stillRegistered = true;
                break;
            }
        }
        if (!stillRegistered) {
            for (std::size_t name = 0; name < g_registeredSprites.size();) {
                if (g_registeredSprites[name] == releasedName) {
                    g_registeredSprites.erase(g_registeredSprites.begin() +
                                              static_cast<std::ptrdiff_t>(name));
                } else {
                    ++name;
                }
            }
        }
        break;
    }
}

void InstallSpriteGfxHelper() {
#if defined(CK2NET_TEST_SEAMS)
    // The harness has no game image; the test seam drives the detour body with a fake trampoline.
    return;
#else
    std::uintptr_t helper = 0;
    if (!ResolveId(kIdSpriteGfxHelper, "the GFX_ interface texture helper", helper)) {
        Log(1, "the GFX_ interface texture helper (FUN_1406849f0) is not resolvable - CK2NET "
               "sprites still resolve through the sprite-type map, only the GFX_ helper path "
               "degrades");
        return;
    }
    if (!g_trampoline->InstallByID(g_handle, kIdSpriteGfxHelper,
                                   reinterpret_cast<void*>(&SpriteGfxHelperDetour),
                                   &g_spriteGfxHook)) {
        Log(1, "the detour at id %llu (0x1406849f0) was refused - CK2NET sprites still resolve "
               "through the sprite-type map, only the GFX_ helper path degrades",
            static_cast<unsigned long long>(kIdSpriteGfxHelper));
        return;
    }
    Log(0, "detour installed: GFX_ interface texture helper 0x%llx (id %llu), trampoline %p",
        static_cast<unsigned long long>(helper),
        static_cast<unsigned long long>(kIdSpriteGfxHelper), g_spriteGfxHook.trampoline);
#endif
}

void InstallSpriteAnimTick() {
#if defined(CK2NET_TEST_SEAMS)
    // The harness drives SpriteAnimTickRun with a fake trampoline.
    return;
#else
    std::uintptr_t tick = 0;
    if (!ResolveId(kIdSpriteAnimTick, "the animated sprite tick", tick)) {
        Log(1, "the animated sprite tick (FUN_140C83FC0) is not resolvable - CK2NET animated "
               "sprites fall back to the engine tick");
        return;
    }
    if (!g_trampoline->InstallByID(g_handle, kIdSpriteAnimTick,
                                   reinterpret_cast<void*>(&SpriteAnimTickDetour),
                                   &g_spriteAnimTickHook)) {
        Log(1, "the detour at id %llu (0x140c83fc0) was refused - CK2NET animated sprites fall "
               "back to the engine tick",
            static_cast<unsigned long long>(kIdSpriteAnimTick));
        return;
    }
    Log(0, "detour installed: animated sprite tick 0x%llx (id %llu), trampoline %p",
        static_cast<unsigned long long>(tick),
        static_cast<unsigned long long>(kIdSpriteAnimTick), g_spriteAnimTickHook.trampoline);
#endif
}

#if defined(CK2NET_TEST_SEAMS)
void SpriteTestSetGameDir(const char* utf8) noexcept {
    std::snprintf(g_testSpriteGameDir, sizeof(g_testSpriteGameDir), "%s",
                  utf8 != nullptr ? utf8 : "");
}

void SpriteTestUploadReset(int potOption, int maxWidth, int maxHeight) noexcept {
    FakeUploadResetState(FakeUpload(), potOption, maxWidth, maxHeight);
    g_spriteAnimDefinitionVtableReady = false;
}

void SpriteTestUploadScene(int graphics, int device, int handler, int cooperative) noexcept {
    FakeUploadSetScene(FakeUpload(), graphics, device, handler, cooperative);
}

void SpriteTestUploadFault(int mask) noexcept { FakeUpload().faultMask = mask; }

void SpriteTestUploadMapHit(int hit) noexcept { FakeUpload().mapHasName = hit != 0 ? 1 : 0; }

void SpriteTestUploadMetrics(int* out) noexcept {
    if (out == nullptr) return;
    for (int index = 0; index < 17; ++index) out[index] = 0;
    SpriteUploadFakeState& state = FakeUpload();
    out[0] = state.createCalls;
    out[1] = state.lockCalls;
    out[2] = state.unlockCalls;
    out[3] = state.releaseTextureCalls;
    out[4] = state.allocCalls;
    out[5] = state.freeCalls;
    out[6] = state.registerCalls;
    out[7] = state.releaseSlotCalls;
    out[8] = state.mapLookupCalls;
    out[9] = state.width;
    out[10] = state.height;
    out[11] = state.pitch;
    out[12] = state.slotIndex;
    out[13] = state.liveTextures;
    out[14] = state.liveWrappers;
    out[15] = state.pixelProbes;
    out[16] = state.lastWrapperOk;
}

bool SpriteTestUploadPixel(int x, int y, unsigned char* bgra) noexcept {
    return FakeSpritePixel(x, y, bgra);
}

bool SpriteTestTextureSlot(const char* name, int* out) noexcept {
    if (name == nullptr || out == nullptr) return false;
    for (std::size_t at = g_spriteSlots.size(); at > 0; --at) {
        const SpriteTextureSlotRecord& record = g_spriteSlots[at - 1];
        if (record.name != name) continue;
        std::string key = record.key;
        int index = -1;
        int width = 0;
        int height = 0;
        if (!FakeSpriteLookupSlot(record.handler, &key, &index, &width, &height)) return false;
        if (index != record.index || width != record.width || height != record.height) return false;
        out[0] = width;
        out[1] = height;
        out[2] = index;
        out[3] = record.frames;
        return true;
    }
    return false;
}

bool SpriteTestTextureSlotKey(const char* name, char* out, std::size_t capacity) noexcept {
    if (name == nullptr || out == nullptr || capacity == 0) return false;
    out[0] = '\0';
    for (std::size_t at = g_spriteSlots.size(); at > 0; --at) {
        const SpriteTextureSlotRecord& record = g_spriteSlots[at - 1];
        if (record.name != name) continue;
        std::snprintf(out, capacity, "%s", record.key.c_str());
        return true;
    }
    return false;
}

bool SpriteTestReleaseTextureSlot(const char* name) noexcept {
    if (name == nullptr) return false;
    for (std::size_t at = g_spriteSlots.size(); at > 0; --at) {
        if (g_spriteSlots[at - 1].name != name) continue;
        void* handler = g_spriteSlots[at - 1].handler;
        const int index = g_spriteSlots[at - 1].index;
        SpriteReleaseTextureSlot(handler, index);
        return true;
    }
    return false;
}

void SpriteTestRegistryFault(int mask) noexcept { FakeUpload().registryFaultMask = mask; }

void SpriteTestRegistryMetrics(int* out) noexcept {
    if (out == nullptr) return;
    for (int index = 0; index < 18; ++index) out[index] = 0;
    SpriteUploadFakeState& state = FakeUpload();
    out[0] = state.typeAllocCalls;
    out[1] = state.typeFreeCalls;
    out[2] = state.liveTypeBlocks;
    out[3] = state.delayAllocCalls;
    out[4] = state.registryCtorCalls;
    out[5] = state.registryAssignCalls;
    out[6] = state.registryInsertCalls;
    out[7] = state.registryFindCalls;
    out[8] = state.registryFinaliseCalls;
    out[9] = state.registryFinaliseFlag;
    out[10] = state.registryDestroyCalls;
    out[11] = state.registryEngineAnimDestroyCalls;
    out[12] = state.registryVtableCopyCalls;
    out[13] = state.registryFactoryCalls;
    out[14] = state.registryInstanceAllocCalls;
    out[15] = state.registryInstanceRegisterCalls;
    out[16] = state.registryReleaseCalls;
    out[17] = state.registryFinaliseGraphicsOk;
}

bool SpriteTestTypeInfo(const char* name, int* out) noexcept {
    if (out == nullptr) return false;
    for (int index = 0; index < 18; ++index) out[index] = 0;
    void* object = FakeTypeObjectFor(name);
    if (object == nullptr) return false;
    const auto* bytes = static_cast<const unsigned char*>(object);
    void* vtable = *reinterpret_cast<void* const*>(object);
    out[0] = 1;
    out[1] = *reinterpret_cast<const std::int32_t*>(bytes + kSpriteTypeKindOffset);
    out[2] = *reinterpret_cast<const std::int32_t*>(bytes + kSpriteTypeNoOfFramesOffset);
    std::uint32_t magic = 0;
    std::memcpy(&magic, bytes + kSpriteTypeMagicOffset, 4);
    out[3] = static_cast<int>(magic);
    std::uint32_t frameCount = 0;
    std::memcpy(&frameCount, bytes + kSpriteTypeFrameCountOffset, 4);
    out[4] = static_cast<int>(frameCount);
    void* delays = nullptr;
    std::memcpy(&delays, bytes + kSpriteTypeDelaysOffset, sizeof(delays));
    out[5] = delays != nullptr ? 1 : 0;
    std::uint32_t totalPlays = 0;
    std::uint32_t reserved = 0;
    std::memcpy(&totalPlays, bytes + kSpriteTypeTotalPlaysOffset, 4);
    std::memcpy(&reserved, bytes + kSpriteTypeReservedOffset, 4);
    out[6] = static_cast<int>(totalPlays);
    out[7] = static_cast<int>(reserved);
    out[8] = bytes[kSpriteTypeLoadedFlagOffset];
    std::uint32_t rateBits = 0;
    std::memcpy(&rateBits, bytes + kSpriteTypeAnimationRateOffset, 4);
    out[9] = static_cast<int>(rateBits);
    out[10] = bytes[kSpriteTypeLoopingOffset];
    out[11] = bytes[kSpriteTypePlayOnShowOffset];
    if (vtable == static_cast<void*>(&g_fakePlainSpriteVtable[0])) out[12] = 1;
    if (vtable == static_cast<void*>(&g_spriteAnimDefinitionVtable[0])) {
        out[13] = 1;
        auto* slots = static_cast<void**>(vtable);
        out[15] = slots[kSpriteTypeSlotDestroy] ==
                          reinterpret_cast<void*>(&SpriteAnimDefinitionDestroy)
                      ? 1
                      : 0;
        out[16] = slots[kSpriteTypeSlotCreateInstance] ==
                          reinterpret_cast<void*>(&SpriteAnimInstanceFactory)
                      ? 1
                      : 0;
        bool baseOk = true;
        for (std::size_t slot = 0; slot < kSpriteTypeVtableSlots; ++slot) {
            if (slot == kSpriteTypeSlotDestroy || slot == kSpriteTypeSlotCreateInstance)
                continue;
            if (slots[slot] != g_fakeAnimatedSpriteVtable[slot]) baseOk = false;
        }
        out[17] = baseOk ? 1 : 0;
    }
    if (vtable == static_cast<void*>(&g_fakeAnimatedSpriteVtable[0])) out[14] = 1;
    return true;
}

bool SpriteTestTypeName(const char* name, char* out, std::size_t capacity) noexcept {
    if (name == nullptr || out == nullptr || capacity == 0) return false;
    out[0] = '\0';
    void* object = FakeTypeObjectFor(name);
    if (object == nullptr) return false;
    std::string text;
    if (!FakeReadString(static_cast<const unsigned char*>(object) + kSpriteTypeNameOffset,
                        &text))
        return false;
    std::snprintf(out, capacity, "%s", text.c_str());
    return true;
}

bool SpriteTestTypeKey(const char* name, char* out, std::size_t capacity) noexcept {
    if (name == nullptr || out == nullptr || capacity == 0) return false;
    out[0] = '\0';
    void* object = FakeTypeObjectFor(name);
    if (object == nullptr) return false;
    std::string text;
    if (!FakeReadString(static_cast<const unsigned char*>(object) +
                            kSpriteTypeTextureFileOffset,
                        &text))
        return false;
    std::snprintf(out, capacity, "%s", text.c_str());
    return true;
}

bool SpriteTestTypeDelayBits(const char* name, int index, int* out) noexcept {
    if (out == nullptr || index < 0) return false;
    void* object = FakeTypeObjectFor(name);
    if (object == nullptr) return false;
    void* delays = nullptr;
    std::memcpy(&delays, static_cast<const unsigned char*>(object) + kSpriteTypeDelaysOffset,
                sizeof(delays));
    if (delays == nullptr) return false;
    const auto* floats = static_cast<const float*>(delays);
    std::uint32_t bits = 0;
    std::memcpy(&bits, &floats[index], 4);
    *out = static_cast<int>(bits);
    return true;
}

void* SpriteTestTypePointer(const char* name) noexcept { return FakeTypeObjectFor(name); }

int SpriteTestTypeMappedCount(const char* name) noexcept {
    if (name == nullptr) return 0;
    int count = 0;
    for (const SpriteFakeMapEntry& entry : FakeUpload().typeMap) {
        if (entry.name == name) ++count;
    }
    return count;
}

void* SpriteTestRegistrySeedType(const char* name) noexcept {
    if (name == nullptr || name[0] == '\0') return nullptr;
    void* object = std::calloc(1, kSpriteTypeBytes);
    if (object == nullptr) return nullptr;
    FakeUpload().typeMap.push_back(SpriteFakeMapEntry{name, object});
    return object;
}

void* SpriteTestRegistrySeedAnimatedType(const char* name, int playOnShow,
                                         int looping) noexcept {
    if (name == nullptr || name[0] == '\0') return nullptr;
    void* object = std::calloc(1, kSpriteTypeBytes);
    if (object == nullptr) return nullptr;
    FakeRegistryEnsureVtables();
    auto* bytes = static_cast<unsigned char*>(object);
    *reinterpret_cast<void**>(object) = &g_fakeAnimatedSpriteVtable[0];
    *reinterpret_cast<std::int32_t*>(bytes + kSpriteTypeNoOfFramesOffset) = 4;
    bytes[kSpriteTypeLoopingOffset] = looping != 0 ? 1 : 0;
    bytes[kSpriteTypePlayOnShowOffset] = playOnShow != 0 ? 1 : 0;
    FakeUpload().typeMap.push_back(SpriteFakeMapEntry{name, object});
    return object;
}

bool SpriteTestRegistrySimulateModeSwitch(const char* name) noexcept {
    void* object = FakeTypeObjectFor(name);
    if (object == nullptr) return false;
    auto* bytes = static_cast<unsigned char*>(object);
    auto* vtable = *reinterpret_cast<void***>(object);
    if (vtable == nullptr) return false;
    auto release = reinterpret_cast<void (__cdecl*)(void*)>(vtable[kSpriteTypeSlotRelease]);
    auto finalise =
        reinterpret_cast<void (__cdecl*)(void*, void*)>(vtable[kSpriteTypeSlotFinalise]);
    if (release == nullptr || finalise == nullptr) return false;
    bytes[kSpriteTypeLoadedFlagOffset] = 0;
    release(object);
    bytes[kSpriteTypeLoadedFlagOffset] = 1;
    finalise(object, FakeUpload().graphics);
    return true;
}

void* SpriteTestRegistryCreateInstance(const char* name, int flags) noexcept {
    void* object = FakeTypeObjectFor(name);
    if (object == nullptr) return nullptr;
    auto* vtable = *reinterpret_cast<void***>(object);
    if (vtable == nullptr) return nullptr;
    auto create =
        reinterpret_cast<void* (__cdecl*)(void*, int)>(vtable[kSpriteTypeSlotCreateInstance]);
    if (create == nullptr) return nullptr;
    return create(object, flags);
}

bool SpriteTestRegistryDestroyType(const char* name) noexcept {
    if (name == nullptr) return false;
    SpriteUploadFakeState& state = FakeUpload();
    for (std::size_t at = state.typeMap.size(); at > 0; --at) {
        if (state.typeMap[at - 1].name != name) continue;
        void* object = state.typeMap[at - 1].object;
        state.typeMap.erase(state.typeMap.begin() + static_cast<std::ptrdiff_t>(at - 1));
        if (object == nullptr) return true;
        auto* vtable = *reinterpret_cast<void***>(object);
        if (vtable == nullptr || vtable[kSpriteTypeSlotDestroy] == nullptr) return false;
        reinterpret_cast<void (__cdecl*)(void*, int)>(vtable[kSpriteTypeSlotDestroy])(object, 1);
        RemoveSpriteDefinition(object);
        return true;
    }
    return false;
}

void SpriteTestInstanceInfo(void* instance, int* out) noexcept {
    if (out == nullptr) return;
    for (int index = 0; index < 9; ++index) out[index] = 0;
    if (instance == nullptr) return;
    const auto* bytes = static_cast<const unsigned char*>(instance);
    std::int16_t frame = 0;
    std::memcpy(&frame, bytes + kSpriteAnimInstanceFrameOffset, 2);
    out[0] = 1;
    out[1] = frame;
    float accumulator = 0.0f;
    std::memcpy(&accumulator, bytes + kSpriteAnimInstanceAccumulatorOffset, 4);
    out[2] = static_cast<int>(accumulator);
    out[3] = bytes[kSpriteAnimInstancePlayingOffset];
    std::uint32_t plays = 0;
    std::uint32_t reserved = 0;
    std::memcpy(&plays, bytes + kSpriteAnimInstancePlaysDoneOffset, 4);
    std::memcpy(&reserved, bytes + kSpriteAnimInstanceReservedOffset, 4);
    out[4] = static_cast<int>(plays);
    out[5] = static_cast<int>(reserved);
    void* definition = nullptr;
    std::memcpy(&definition, bytes + kSpriteAnimInstanceDefinitionOffset, sizeof(definition));
    out[6] = definition != nullptr ? 1 : 0;
    void* vtable = *reinterpret_cast<void* const*>(instance);
    out[7] = vtable == static_cast<void*>(&g_fakeAnimatedInstanceVtable[0]) ? 1 : 0;
    out[8] = FakeUpload().registryInstanceAllocSize;
}

int SpriteTestGfxHelper(const char* baseName, int* out) noexcept {
    SpriteUploadFakeState& state = FakeUpload();
    const int beforeFind = state.registryFindCalls;
    const int result = SpriteGfxHelperRun(baseName, nullptr, 0, &FakeGfxHelperOriginal);
    if (out != nullptr) {
        for (int index = 0; index < 6; ++index) out[index] = 0;
        out[0] = result;
        out[1] = state.gfxPhysfsProbes;
        out[2] = state.gfxSlotD0Calls;
        out[3] = state.gfxTrampolineCalls;
        out[4] = state.registryFindCalls - beforeFind;
        out[5] = state.gfxMissLogged;
    }
    return result;
}

void __cdecl FakeAnimTickOriginal(void* instance, float delta) {
    SpriteUploadFakeState& state = FakeUpload();
    ++state.animTickTrampolineCalls;
    state.animTickLastInstance = instance;
    state.animTickLastDeltaBits = 0;
    std::memcpy(&state.animTickLastDeltaBits, &delta, 4);
}

void SpriteTestAnimStep(const int* delayBits, int frameCount, int totalPlays, int playOnShow,
                        const int* stateIn, float delta, int* stateOut) noexcept {
    if (stateOut == nullptr) return;
    for (int index = 0; index < 4; ++index) stateOut[index] = 0;
    if (delayBits == nullptr || stateIn == nullptr || frameCount < 0) return;
    std::vector<float> delays(static_cast<std::size_t>(frameCount));
    for (int index = 0; index < frameCount; ++index)
        std::memcpy(&delays[static_cast<std::size_t>(index)], &delayBits[index], 4);
    ck2net::SpriteAnimState state;
    state.frame = stateIn[0];
    state.playing = stateIn[1] != 0;
    std::memcpy(&state.accumulator, &stateIn[2], 4);
    state.playsDone = static_cast<std::uint32_t>(stateIn[3]);
    ck2net::SpriteAnimAdvance(&state, delays.data(), frameCount,
                              static_cast<std::uint32_t>(totalPlays), playOnShow != 0, delta);
    stateOut[0] = state.frame;
    stateOut[1] = state.playing ? 1 : 0;
    std::memcpy(&stateOut[2], &state.accumulator, 4);
    stateOut[3] = static_cast<int>(state.playsDone);
}

int SpriteTestAnimTick(void* instance, float delta) noexcept {
    const int before = FakeUpload().animTickTrampolineCalls;
    SpriteAnimTickRun(instance, delta, &FakeAnimTickOriginal);
    return FakeUpload().animTickTrampolineCalls != before ? 1 : 0;
}

int SpriteTestSpriteFrame(const char* name) noexcept { return SpriteLiveFrame(name); }

int SpriteTestDefinitionCount() noexcept {
    return static_cast<int>(g_spriteDefinitions.size());
}

int SpriteTestIsDefinition(void* definition) noexcept {
    return IsSpriteDefinition(definition) ? 1 : 0;
}

bool SpriteTestReadyTrimDelays(const char* name) noexcept {
    if (name == nullptr || name[0] == '\0') return false;
    std::lock_guard<std::mutex> lock(g_spriteMutex);
    for (FinishedSprite& job : g_spriteReady) {
        if (job.name != name) continue;
        if (job.strip.delays.empty()) return false;
        job.strip.delays.pop_back();
        return true;
    }
    return false;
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

#if defined(CK2NET_TEST_SEAMS)
// The live frame query seam (harness only): sample the current frame of a displayed animated
// sprite on the game thread.
CK2SE_PLUGIN_EXPORT int Ck2NetTest_SpriteFrame(const char* name) {
    return ck2net_internal::SpriteLiveFrame(name);
}
#endif
