// CK2NET sprite declarations and worker pipeline: validation, the pending queue rolled back
// with a rejected Configure, the content-window handoff to the worker FIFO, mod-root path
// resolution, decode/transform/strip on the worker thread, the completion list drained by
// SpriteTick and HasSprite.
#include "ck2net_internal.h"

#include <d3d9.h>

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

struct SpriteTextureSlotRecord {
    std::string modId;
    std::string name;
    std::string key;
    int index = -1;
    int width = 0;
    int height = 0;
    int frames = 0;
    void* handler = nullptr;
};

std::vector<PendingSprite> g_pendingSprites;  // game thread, rolled back with a Configure
std::vector<PendingSprite> g_workerSprites;   // handed to the worker (game thread view, HasSprite)
std::vector<std::string> g_registeredSprites;
std::vector<SpriteTextureSlotRecord> g_spriteSlots;  // game thread, process lifetime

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
    int (*lookupSlot)(void* handler, const void* name, int* index, int* width, int* height);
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
using SpriteLookupSlotFn = int (__cdecl*)(void*, const void*, unsigned char, unsigned char,
                                          unsigned int, unsigned char);
using SpriteMapFindFn = void* (__cdecl*)(void*, const void*);

struct SpriteUploadEngine {
    int state = 0;  // 0 untried, 1 resolved, 2 refused
    SpriteAllocFn allocate = nullptr;
    SpriteFreeFn freeBlock = nullptr;
    SpriteRegisterSlotFn registerSlot = nullptr;
    SpriteReleaseSlotFn releaseSlot = nullptr;
    SpriteLookupSlotFn lookupSlot = nullptr;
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
    std::uintptr_t lookupSlot = 0;
    std::uintptr_t mapFind = 0;
    if (!ResolveId(kIdSpriteOperatorNew, "the sprite wrapper allocation (operator_new)",
                   allocate) ||
        !ResolveId(kIdSpriteFreeBase, "the sprite wrapper free (_free_base)", freeBlock) ||
        !ResolveId(kIdSpriteTextureRegister, "the texture handler slot registration", registerSlot) ||
        !ResolveId(kIdSpriteTextureRelease, "the texture handler slot release", releaseSlot) ||
        !ResolveId(kIdSpriteTextureLookup, "the texture handler map lookup", lookupSlot) ||
        !ResolveId(kIdSpriteMapFind, "the sprite-type map finder", mapFind)) {
        Log(2, "sprite upload: the engine texture seam did not resolve - sprites cannot be "
               "uploaded");
        return false;
    }
    g_spriteUploadEngine.allocate = reinterpret_cast<SpriteAllocFn>(allocate);
    g_spriteUploadEngine.freeBlock = reinterpret_cast<SpriteFreeFn>(freeBlock);
    g_spriteUploadEngine.registerSlot = reinterpret_cast<SpriteRegisterSlotFn>(registerSlot);
    g_spriteUploadEngine.releaseSlot = reinterpret_cast<SpriteReleaseSlotFn>(releaseSlot);
    g_spriteUploadEngine.lookupSlot = reinterpret_cast<SpriteLookupSlotFn>(lookupSlot);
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

int DefaultSpriteLookupSlot(void* handler, const void* name, int* index, int* width,
                            int* height) {
    if (handler == nullptr || name == nullptr) return 0;
    // FUN_140c97250 is the engine's map-first get-or-load: a hit returns the slot and takes a
    // reference, which is released below once the dimensions are read; a miss never loads.
    const int found = g_spriteUploadEngine.lookupSlot(handler, name, 0, 0, 0, 0);
    if (found < 0 || found >= kSpriteTextureHandlerSlots) return 0;
    if (!DefaultSpriteReadSlot(handler, found, nullptr, width, height)) return 0;
    if (index != nullptr) *index = found;
    g_spriteUploadEngine.releaseSlot(handler, found);
    return 1;
}

void* DefaultSpriteFindSpriteType(void* graphics, const void* name) {
    if (graphics == nullptr) return nullptr;
    return g_spriteUploadEngine.mapFind(
        static_cast<unsigned char*>(graphics) + kSpriteTypeMapOffset, name);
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
    &DefaultSpriteSlotCount, &DefaultSpriteReadSlot, &DefaultSpriteLookupSlot,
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
    (void)name;
    SpriteUploadFakeState& state = FakeUpload();
    return state.mapHasName != 0 ? static_cast<void*>(state.mapToken) : nullptr;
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
    &FakeSpriteSlotCount, &FakeSpriteReadSlot, &FakeSpriteLookupSlot,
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

bool IsNameRegistered(const std::string& name) {
    for (const std::string& registered : g_registeredSprites) {
        if (registered == name) return true;
    }
    return false;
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

    if (IsNameRegistered(name)) {
        Log(1, "sprite '%s' (mod '%s'): the name is already registered - refused, nothing "
               "registered", name.c_str(), mod.c_str());
        return;
    }
    if (backend->findSpriteType != nullptr) {
        std::string lookupName(name);
        if (backend->findSpriteType(context.graphics, &lookupName) != nullptr) {
            Log(1, "sprite '%s' (mod '%s'): the sprite-type map already holds that name - "
                   "refused, nothing registered", name.c_str(), mod.c_str());
            return;
        }
    }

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

    std::vector<std::uint8_t> padded;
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
        const int paddedWidth = NextPowerOfTwoSize(width);
        const int paddedHeight = NextPowerOfTwoSize(height);
        if (paddedWidth <= 0 || paddedHeight <= 0) {
            Log(1, "sprite '%s' (mod '%s'): the %dx%d strip cannot be padded to a power of two - "
                   "refused, nothing registered", name.c_str(), mod.c_str(), width, height);
            return;
        }
        if (paddedWidth != width || paddedHeight != height) {
            const std::size_t paddedBytes = static_cast<std::size_t>(paddedWidth) *
                                            static_cast<std::size_t>(paddedHeight) * 4u;
            padded.assign(paddedBytes, 0);
            const std::size_t rowBytes = static_cast<std::size_t>(width) * 4u;
            for (int y = 0; y < height; ++y) {
                std::memcpy(padded.data() + static_cast<std::size_t>(y) *
                                                static_cast<std::size_t>(paddedWidth) * 4u,
                            strip.rgba.data() + static_cast<std::size_t>(y) * rowBytes, rowBytes);
            }
            Log(0, "sprite '%s' (mod '%s'): strip %dx%d padded to %dx%d for the forced "
                   "power-of-two texture option", name.c_str(), mod.c_str(), width, height,
                paddedWidth, paddedHeight);
            width = paddedWidth;
            height = paddedHeight;
        }
    }

    if (width > context.maxWidth || height > context.maxHeight) {
        Log(1, "sprite '%s' (mod '%s'): strip %dx%d exceeds the device texture limit %dx%d - "
               "refused, nothing registered", name.c_str(), mod.c_str(), width, height,
            context.maxWidth, context.maxHeight);
        return;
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

    SpriteMarkRegistered(name.c_str());
    SpriteTextureSlotRecord record;
    record.modId = mod;
    record.name = name;
    record.key = key;
    record.index = index;
    record.width = storedWidth;
    record.height = storedHeight;
    record.frames = strip.frameCount;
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
    for (const std::string& name : failed) RemoveWorkerSprite(name);
    if (ready.empty()) return;

    static bool deferSaid = false;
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
        if (!deferSaid) {
            deferSaid = true;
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
    deferSaid = false;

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
    StopSpriteWorker();
    g_pendingSprites.clear();
    g_workerSprites.clear();
    g_registeredSprites.clear();
    g_spriteSlots.clear();
#if defined(CK2NET_TEST_SEAMS)
    FakeUpload().slots.clear();
#endif
}

void SpriteClearPending() noexcept {
    StopSpriteWorker();
    g_spriteShutdown.store(false, std::memory_order_release);
    g_pendingSprites.clear();
    g_workerSprites.clear();
    g_registeredSprites.clear();
    g_spriteSlots.clear();
#if defined(CK2NET_TEST_SEAMS)
    FakeUpload().slots.clear();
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
        for (std::size_t name = 0; name < g_registeredSprites.size();) {
            if (g_registeredSprites[name] == g_spriteSlots[at].name) {
                g_registeredSprites.erase(g_registeredSprites.begin() +
                                          static_cast<std::ptrdiff_t>(name));
            } else {
                ++name;
            }
        }
        g_spriteSlots.erase(g_spriteSlots.begin() + static_cast<std::ptrdiff_t>(at));
        break;
    }
}

#if defined(CK2NET_TEST_SEAMS)
void SpriteTestSetGameDir(const char* utf8) noexcept {
    std::snprintf(g_testSpriteGameDir, sizeof(g_testSpriteGameDir), "%s",
                  utf8 != nullptr ? utf8 : "");
}

void SpriteTestUploadReset(int potOption, int maxWidth, int maxHeight) noexcept {
    FakeUploadResetState(FakeUpload(), potOption, maxWidth, maxHeight);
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
    const SpriteUploadBackend* backend = CurrentSpriteUploadBackend();
    if (backend == nullptr || backend->lookupSlot == nullptr) return false;
    for (const SpriteTextureSlotRecord& record : g_spriteSlots) {
        if (record.name != name) continue;
        std::string key = record.key;
        int index = -1;
        int width = 0;
        int height = 0;
        if (!backend->lookupSlot(record.handler, &key, &index, &width, &height)) return false;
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
    for (const SpriteTextureSlotRecord& record : g_spriteSlots) {
        if (record.name != name) continue;
        std::snprintf(out, capacity, "%s", record.key.c_str());
        return true;
    }
    return false;
}

bool SpriteTestReleaseTextureSlot(const char* name) noexcept {
    if (name == nullptr) return false;
    for (std::size_t at = 0; at < g_spriteSlots.size(); ++at) {
        if (g_spriteSlots[at].name != name) continue;
        void* handler = g_spriteSlots[at].handler;
        const int index = g_spriteSlots[at].index;
        SpriteReleaseTextureSlot(handler, index);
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
