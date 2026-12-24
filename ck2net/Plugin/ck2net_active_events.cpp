// Active displayed event state (GET /game/events/active, POST /game/events/choice): live event
// window enumeration from the GUI manager list, rendered text/option extraction, the plugin-owned
// token table and the engine click-path replay for selection.
#include "ck2net_active_events.h"

#include <windows.h>

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace ck2net {

namespace {

// ---- engine layout ---------------------------------------------------------------------
constexpr std::size_t kWindowTypeOffset = 0x08;          // int: 2 = event window
constexpr std::size_t kWindowGuiWindowOffset = 0x48;     // gui windowType object
constexpr std::size_t kWindowGuiManagerOffset = 0x50;    // gui manager
constexpr std::size_t kWindowEventOffset = 0x58;         // CEvent*
constexpr std::size_t kWindowContextOffset = 0x60;       // embedded evaluation context (0x108)
constexpr std::size_t kWindowReadyOffset = 0x168;        // click-allowed byte
constexpr std::size_t kWindowOptionHeadOffset = 0x710;   // option button node list head
constexpr std::size_t kWindowSerialOffset = 0x760;       // int instance serial
constexpr std::size_t kWindowVariantOffset = 0x7b0;      // int window variant
constexpr std::size_t kIdlerSuccessionViewOffset = 0x6728;  // idler+0xce5*8: succession dialog view
constexpr std::size_t kSuccessionViewGuiWindowOffset = 0x138;  // gui window owned by the view
constexpr std::size_t kGuiWindowElementOffset = 0x28;    // embedded windowType element sub-object
constexpr std::size_t kElementVisibleFlagsOffset = 0x5d; // byte: bit 0x04 = visible
constexpr std::size_t kGuiWindowVisibleOffset = kGuiWindowElementOffset + kElementVisibleFlagsOffset;
constexpr unsigned char kElementVisibleBit = 0x04;
constexpr std::size_t kGuiButtonFlagsOffset = 0x5d;      // byte: bit 0x04 = visible
constexpr std::size_t kGuiButtonHiddenOffset = 0x88;     // byte: hidden-by-code flag (slot 0x288/0x290)
constexpr std::size_t kGuiButtonTextObjectOffset = 0xe0; // button text object (null when none)
constexpr std::size_t kGuiButtonTextStringOffset = 0x108; // std::string rendered button text
constexpr std::size_t kGuiButtonElementsOffsetA = 0x470; // vector<guiButtonType*> (finder slot 0x78)
constexpr std::size_t kGuiButtonNamesOffsetA = 0x488;    // vector<std::string> names
constexpr std::size_t kGuiButtonElementsOffsetB = 0x4a0; // second button vector pair (finder slot 0x78)
constexpr std::size_t kGuiButtonNamesOffsetB = 0x4b8;
constexpr std::size_t kSuccessionProceedVtableSlot = 3;  // 0x14108D470 slot 3 = FUN_140A30380
constexpr std::size_t kWindowEventVtable = 0x0;
constexpr std::size_t kWindowContextVtableCheckOffset = kWindowContextOffset;
constexpr std::size_t kOptionNodeElementOffset = 0x00;
constexpr std::size_t kOptionNodeNextOffset = 0x10;
constexpr std::size_t kOptionNodeDeadOffset = 0x18;
constexpr std::size_t kGuiManagerWindowHeadOffset = 0x330;
constexpr std::size_t kGuiManagerWindowNodeNextOffset = 0x10;
constexpr std::size_t kGuiManagerWindowNodeDeadOffset = 0x18;
constexpr std::size_t kWorldGuiManagerOffset = 0x370;
constexpr std::size_t kContextScopeOffset = 0x48;        // receiver/scope character pointer
constexpr std::size_t kContextProvinceMarkerOffset = 0x10;
constexpr std::size_t kContextProvinceIdOffset = 0x14;
constexpr std::size_t kEventKindOffset = 0x1f8;
constexpr std::size_t kEventScriptIdStringOffset = 0x280;
constexpr std::size_t kEventNumericIdOffset = 0x2a0;
constexpr std::size_t kEventTypeOffset = 0x10;
constexpr std::size_t kEventIdOffset = 0x14;
constexpr std::size_t kEventOptionBeginOffset = 0x150;  // vector<CEventOption*> begin
constexpr std::size_t kEventOptionEndOffset = 0x158;    // vector<CEventOption*> end
constexpr std::size_t kContextScratchC8Offset = 0xc8;   // FUN_1406D0D70 scratch: old + index
constexpr std::size_t kContextScratchCcOffset = 0xcc;
constexpr std::size_t kContextScratchD0Offset = 0xd0;
constexpr std::size_t kContextScratchD5Offset = 0xd5;
constexpr std::size_t kCharacterIdOffset = 0x14;
constexpr std::size_t kCharacterNameOffset = 0x38;
constexpr std::size_t kCharacterValidityOffset = 0x1e9;
constexpr unsigned char kCharacterValidBit = 2;
constexpr std::size_t kWorldPlayerOffset = 0x3f0;
constexpr std::size_t kIdlerSinglePlayerOffset = 0x328;   // byte: 0 in single player (0x14075DED0#L154-L158)
constexpr std::size_t kIdlerEventWaitCountOffset = 0x16c8;  // int: waiting event-window count
constexpr std::size_t kElementNameOffset = 0x10;     // std::string instance name
constexpr std::size_t kElementTextOffset = 0x130;    // std::string rendered text
constexpr std::size_t kGuiTextElementsOffset = 0x500;  // vector<element*> (begin/end/cap)
constexpr std::size_t kGuiTextNamesOffset = 0x518;     // vector<std::string> (begin/end/cap)
constexpr std::size_t kMsStringSizeOffset = 0x10;
constexpr std::size_t kMsStringCapacityOffset = 0x18;
constexpr std::size_t kMsStringSmallCapacity = 0x0f;
constexpr std::size_t kCommandSize = 0x1a0;
constexpr std::size_t kGuiManagerSessionSlot = 0xe0 / sizeof(void*);  // vtable byte 0xe0
constexpr std::size_t kMaxWindowWalk = 4096;
constexpr std::size_t kMaxOptionWalk = 16;
constexpr std::size_t kMaxGuiTextWalk = 1024;
constexpr int kTokenTableCapacity = 64;
constexpr std::size_t kTokenTextCapacity = 32;
constexpr int kHostEventNameCapacity = 512;

template <typename T>
bool ReadAt(const void* base, std::size_t offset, T& out) noexcept {
    if (base == nullptr) return false;
    __try {
        std::memcpy(&out, static_cast<const unsigned char*>(base) + offset, sizeof(T));
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool ReadBytesAt(const void* base, std::size_t offset, void* out, std::size_t length) noexcept {
    if (base == nullptr || out == nullptr || length == 0) return false;
    __try {
        std::memcpy(out, static_cast<const unsigned char*>(base) + offset, length);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool ReadPointerAt(const void* base, std::size_t offset, void*& out) noexcept {
    out = nullptr;
    return ReadAt(base, offset, out);
}

bool WriteByteAt(void* base, std::size_t offset, unsigned char value) noexcept {
    if (base == nullptr) return false;
    __try {
        *reinterpret_cast<volatile unsigned char*>(static_cast<unsigned char*>(base) + offset) =
            value;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

template <typename T>
bool WriteAt(void* base, std::size_t offset, T value) noexcept {
    if (base == nullptr) return false;
    __try {
        std::memcpy(static_cast<unsigned char*>(base) + offset, &value, sizeof(T));
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// FUN_140CDE510, applied by FUN_140CE8D30 to the queried element name before comparing it with
// the stored names: ASCII lowercase and 0xDE -> 0xFE.
std::string NormalizeElementName(const char* name) {
    std::string normalized = name != nullptr ? name : "";
    for (char& c : normalized) {
        const unsigned char byte = static_cast<unsigned char>(c);
        if (byte == 0xDE) {
            c = static_cast<char>(0xFE);
        } else if (byte >= 'A' && byte <= 'Z') {
            c = static_cast<char>(byte + ('a' - 'A'));
        }
    }
    return normalized;
}

bool DecodeCp1252(const char* raw, std::size_t length, std::string& out) {
    out.clear();
    if (length == 0) return true;
    if (length > kActiveEventStringMax) length = kActiveEventStringMax;
    wchar_t wide[kActiveEventStringMax + 1];
    const int wideLength = MultiByteToWideChar(1252, 0, raw, static_cast<int>(length), wide,
                                               static_cast<int>(sizeof(wide) / sizeof(wide[0])));
    if (wideLength <= 0) return false;
    const int bytes = WideCharToMultiByte(CP_UTF8, 0, wide, wideLength, nullptr, 0, nullptr, nullptr);
    if (bytes <= 0) return true;
    out.resize(static_cast<std::size_t>(bytes));
    WideCharToMultiByte(CP_UTF8, 0, wide, wideLength, out.data(), bytes, nullptr, nullptr);
    return true;
}

// Reads one MSVC std::string at base+offset as Windows-1252 bytes into utf8. Empty string reads
// as "" and succeeds; a fault, impossible size/capacity or missing heap pointer fails closed.
bool ReadMsString(const void* base, std::size_t offset, std::string& out) {
    out.clear();
    if (base == nullptr) return false;
    std::uint64_t size = 0;
    std::uint64_t capacity = 0;
    if (!ReadAt(base, offset + kMsStringSizeOffset, size) ||
        !ReadAt(base, offset + kMsStringCapacityOffset, capacity)) {
        return false;
    }
    if (size > 0x100000u || capacity > 0x100000u || size > capacity) return false;
    std::size_t length = static_cast<std::size_t>(size);
    if (length > kActiveEventStringMax) length = kActiveEventStringMax;
    char raw[kActiveEventStringMax + 1] = {};
    const bool heap = capacity > kMsStringSmallCapacity;
    if (heap) {
        void* data = nullptr;
        if (!ReadPointerAt(base, offset, data)) return false;
        if (data == nullptr) return size == 0;
        if (length > 0 && !ReadBytesAt(data, 0, raw, length)) return false;
    } else if (length > 0) {
        if (!ReadBytesAt(base, offset, raw, length)) return false;
    }
    std::size_t used = 0;
    while (used < length && raw[used] != '\0') ++used;
    return DecodeCp1252(raw, used, out);
}

bool IsTooltipWhitespace(char c) noexcept {
    // The exact set FUN_140D5CDA0 trims (DAT_1410f22dc = "\n\t\r ").
    return c == '\n' || c == '\t' || c == '\r' || c == ' ';
}

// Builds one option tooltip through the engine's own hover body FUN_1406C7520(event, out,
// context, rawIndex) -> FUN_1406D0D70. FUN_1406D0D70 reads context+0xd0, writes old + index into
// context+0xc8/+0xcc and clears context+0xd5, so all four scratch fields are saved and restored
// around the call. Returns false (tooltip omitted) when the builder is unresolved, the raw index
// is outside the event's option vector, or the call faults/destroys with a fault; *faulted marks
// an engine fault so the caller can log it once.
bool BuildOptionTooltip(const ActiveEventRuntime* runtime, void* event, void* context, int rawIndex,
                        std::string& out, bool& faulted) noexcept {
    out.clear();
    faulted = false;
    if (runtime == nullptr || runtime->eventOptionTooltip == nullptr ||
        runtime->destroyEngineString == nullptr || event == nullptr || context == nullptr) {
        return false;
    }
    void* optionsBegin = nullptr;
    void* optionsEnd = nullptr;
    if (!ReadPointerAt(event, kEventOptionBeginOffset, optionsBegin) ||
        !ReadPointerAt(event, kEventOptionEndOffset, optionsEnd) || optionsBegin == nullptr ||
        optionsEnd == nullptr) {
        return false;
    }
    const std::uintptr_t beginAddress = reinterpret_cast<std::uintptr_t>(optionsBegin);
    const std::uintptr_t endAddress = reinterpret_cast<std::uintptr_t>(optionsEnd);
    if (endAddress < beginAddress || (endAddress - beginAddress) % sizeof(void*) != 0) return false;
    const std::size_t optionCount =
        static_cast<std::size_t>((endAddress - beginAddress) / sizeof(void*));
    if (rawIndex < 0 || static_cast<std::size_t>(rawIndex) >= optionCount) return false;

    int savedC8 = 0;
    int savedCc = 0;
    int savedD0 = 0;
    unsigned char savedD5 = 0;
    if (!ReadAt(context, kContextScratchC8Offset, savedC8) ||
        !ReadAt(context, kContextScratchCcOffset, savedCc) ||
        !ReadAt(context, kContextScratchD0Offset, savedD0) ||
        !ReadAt(context, kContextScratchD5Offset, savedD5)) {
        return false;
    }

    alignas(8) unsigned char storage[0x20] = {};
    bool callFaulted = false;
    __try {
        runtime->eventOptionTooltip(event, storage, context, rawIndex);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        callFaulted = true;
    }
    // Restore even after a fault: the four scratch fields are the only ones FUN_1406D0D70 writes.
    WriteAt(context, kContextScratchC8Offset, savedC8);
    WriteAt(context, kContextScratchCcOffset, savedCc);
    WriteAt(context, kContextScratchD0Offset, savedD0);
    WriteAt(context, kContextScratchD5Offset, savedD5);
    if (callFaulted) {
        faulted = true;
        return false;
    }

    std::uint64_t size = 0;
    std::uint64_t capacity = 0;
    std::memcpy(&size, storage + kMsStringSizeOffset, sizeof(size));
    std::memcpy(&capacity, storage + kMsStringCapacityOffset, sizeof(capacity));
    const bool plausible = size <= 0x100000u && capacity <= 0x100000u && size <= capacity;
    std::size_t length = plausible ? static_cast<std::size_t>(size) : 0;
    if (length > kActiveEventStringMax) length = kActiveEventStringMax;
    char raw[kActiveEventStringMax + 1] = {};
    bool readable = plausible;
    if (plausible) {
        if (capacity > kMsStringSmallCapacity) {
            void* data = nullptr;
            std::memcpy(&data, storage, sizeof(data));
            if (data == nullptr) {
                readable = size == 0;
            } else if (length > 0) {
                readable = ReadBytesAt(data, 0, raw, length);
            }
        } else if (length > 0) {
            std::memcpy(raw, storage, length);
        }
    }
    bool destroyFaulted = false;
    if (plausible) {
        __try {
            runtime->destroyEngineString(storage);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            destroyFaulted = true;
        }
    }
    if (destroyFaulted) {
        faulted = true;
        return false;
    }
    if (!readable) return false;
    std::size_t used = 0;
    while (used < length && raw[used] != '\0') ++used;
    // The GUI's post-callback FUN_140D5CD20 trims leading/trailing "\n\t\r ".
    std::size_t first = 0;
    std::size_t last = used;
    while (first < last && IsTooltipWhitespace(raw[first])) ++first;
    while (last > first && IsTooltipWhitespace(raw[last - 1])) --last;
    return DecodeCp1252(raw + first, last - first, out);
}

struct ActiveRuntimeState {
    ActiveEventRuntime runtime{};
    bool installed = false;
};

ActiveRuntimeState g_runtimeState;

const ActiveEventRuntime* Runtime() noexcept {
    return g_runtimeState.installed ? &g_runtimeState.runtime : nullptr;
}

void LogLine(const ActiveEventRuntime* runtime, int level, const char* format, ...) noexcept {
    if (runtime == nullptr || runtime->log == nullptr) return;
    char text[512];
    va_list arguments;
    va_start(arguments, format);
    const int written = std::vsnprintf(text, sizeof(text) - 1, format, arguments);
    va_end(arguments);
    if (written < 0) return;
    text[sizeof(text) - 1] = '\0';
    runtime->log(level, text);
}

struct TokenEntry {
    bool used = false;
    bool consumed = false;
    std::uint64_t generation = 0;
    void* world = nullptr;
    void* idler = nullptr;
    void* window = nullptr;
    void* event = nullptr;
    int serial = 0;
    char token[kTokenTextCapacity] = {};
};

TokenEntry g_tokens[kTokenTableCapacity];
std::uint64_t g_generation = 0;
std::uint64_t g_nextTokenSequence = 0;
void* g_lastWorld = nullptr;
void* g_lastIdler = nullptr;
bool g_hadSession = false;

void ClearTokens() noexcept {
    for (TokenEntry& entry : g_tokens) entry = TokenEntry{};
}

// A new session (world/idler pointer change or leaving inGame) invalidates every old token.
void UpdateSessionGeneration(int phase, void* world, void* idler) noexcept {
    if (phase != 3) {
        if (g_hadSession) {
            ClearTokens();
            g_generation += 1;
            g_hadSession = false;
            g_lastWorld = nullptr;
            g_lastIdler = nullptr;
        }
        return;
    }
    if (!g_hadSession || world != g_lastWorld || idler != g_lastIdler) {
        ClearTokens();
        g_generation += 1;
        g_hadSession = true;
        g_lastWorld = world;
        g_lastIdler = idler;
    }
}

TokenEntry* FindTokenByText(const char* text) noexcept {
    if (text == nullptr || text[0] == '\0') return nullptr;
    for (TokenEntry& entry : g_tokens) {
        if (!entry.used || entry.consumed) continue;
        if (std::strncmp(entry.token, text, sizeof(entry.token)) == 0) return &entry;
    }
    return nullptr;
}

TokenEntry* FindTokenEntry(void* world, void* idler, void* window, void* event,
                           int serial) noexcept {
    for (TokenEntry& entry : g_tokens) {
        if (!entry.used) continue;
        if (entry.generation == g_generation && entry.world == world && entry.idler == idler &&
            entry.window == window && entry.event == event && entry.serial == serial) {
            return &entry;
        }
    }
    return nullptr;
}

TokenEntry* CreateToken(void* world, void* idler, void* window, void* event, int serial,
                        const ActiveEventRuntime* runtime) {
    for (TokenEntry& entry : g_tokens) {
        if (entry.used) continue;
        entry = TokenEntry{};
        entry.used = true;
        entry.generation = g_generation;
        entry.world = world;
        entry.idler = idler;
        entry.window = window;
        entry.event = event;
        entry.serial = serial;
        g_nextTokenSequence += 1;
        std::snprintf(entry.token, sizeof(entry.token), "e%llx-%llx",
                      static_cast<unsigned long long>(g_generation),
                      static_cast<unsigned long long>(g_nextTokenSequence));
        return &entry;
    }
    LogLine(runtime, 1, "active events: the token table is full (%d entries) - refusing to reuse "
                        "a token",
            kTokenTableCapacity);
    return nullptr;
}

struct ScannedOption {
    int rawIndex = 0;
    std::string text;
    bool hasTooltip = false;
    std::string tooltip;
};

// The engine action that answers a default-button window (no scripted option buttons).
enum DefaultAction {
    kDefaultNone = 0,
    kDefaultMessageOk = 1,         // Message_Ok click delegate FUN_1406F3D70(window)
    kDefaultSuccessionProceed = 2, // succession view vtable slot 3 FUN_140A30380(view)
};

struct ScannedEvent {
    void* window = nullptr;
    void* event = nullptr;
    void* guiWindow = nullptr;
    int serial = 0;
    int windowVariant = -1;
    int eventId = -1;
    int kind = -1;
    bool hasEventName = false;
    std::string eventName;
    bool hasCharacter = false;
    int characterId = -1;
    std::string characterName;
    bool hasProvince = false;
    int provinceId = -1;
    std::string title;
    std::string description;
    DefaultAction defaultAction = kDefaultNone;
    ScannedOption options[kActiveEventMaxOptions];
    int optionCount = 0;
    char token[kTokenTextCapacity] = {};
};

bool ReadVectorRange(const void* base, std::size_t offset, const void*& begin,
                     const void*& end) noexcept {
    begin = nullptr;
    end = nullptr;
    void* rawBegin = nullptr;
    void* rawEnd = nullptr;
    if (!ReadPointerAt(base, offset, rawBegin) || !ReadPointerAt(base, offset + 8, rawEnd))
        return false;
    if (rawBegin == nullptr) rawBegin = rawEnd;
    if (rawBegin == nullptr || rawEnd == nullptr) return false;
    if (reinterpret_cast<std::uintptr_t>(rawEnd) < reinterpret_cast<std::uintptr_t>(rawBegin))
        return false;
    begin = rawBegin;
    end = rawEnd;
    return true;
}

// Finds an instantTextBox element by its element name (or, when expectedInstanceName is given, by
// its instance name) through the gui window's own instantText element/name vectors (0x500/0x518,
// the vectors FUN_140ce8d30 scans for "Title"/"Description"/"EventOptionText<n>").
void* FindInstantText(void* guiWindow, const char* elementName, const char* instanceName,
                      const ActiveEventRuntime* runtime) {
    if (guiWindow == nullptr || runtime == nullptr || runtime->instantTextBoxVtable == nullptr)
        return nullptr;
    const void* elements = nullptr;
    const void* elementsEnd = nullptr;
    const void* names = nullptr;
    const void* namesEnd = nullptr;
    if (!ReadVectorRange(guiWindow, kGuiTextElementsOffset, elements, elementsEnd)) return nullptr;
    if (!ReadVectorRange(guiWindow, kGuiTextNamesOffset, names, namesEnd)) return nullptr;
    const std::size_t elementBytes = static_cast<std::size_t>(
        reinterpret_cast<std::uintptr_t>(elementsEnd) - reinterpret_cast<std::uintptr_t>(elements));
    const std::size_t nameBytes = static_cast<std::size_t>(
        reinterpret_cast<std::uintptr_t>(namesEnd) - reinterpret_cast<std::uintptr_t>(names));
    std::size_t count = elementBytes / sizeof(void*);
    const std::size_t nameCount = nameBytes / 0x20;
    if (nameCount < count) count = nameCount;
    if (count > kMaxGuiTextWalk) count = kMaxGuiTextWalk;
    const std::string wantedName = NormalizeElementName(elementName);
    for (std::size_t index = 0; index < count; ++index) {
        void* element = nullptr;
        if (!ReadPointerAt(elements, index * sizeof(void*), element) || element == nullptr) continue;
        void* vtable = nullptr;
        if (!ReadPointerAt(element, 0, vtable) || vtable != runtime->instantTextBoxVtable) continue;
        if (elementName != nullptr) {
            std::string name;
            if (!ReadMsString(names, index * 0x20, name)) continue;
            if (name != wantedName) continue;
            return element;
        }
        if (instanceName != nullptr) {
            std::string name;
            if (!ReadMsString(element, kElementNameOffset, name)) continue;
            if (name != instanceName) continue;
            return element;
        }
    }
    return nullptr;
}

// Finds a guiButtonType child by its element name through the gui window's button element/name
// vectors (finder slot 0x78 = FUN_140CE3C80 scans the +0x470/+0x488 and +0x4a0/+0x4b8 pairs).
void* FindGuiButton(void* guiWindow, const char* elementName,
                    const ActiveEventRuntime* runtime) {
    if (guiWindow == nullptr || elementName == nullptr || runtime == nullptr ||
        runtime->guiButtonVtable == nullptr) {
        return nullptr;
    }
    const std::string wantedName = NormalizeElementName(elementName);
    const std::size_t elementsOffsets[2] = {kGuiButtonElementsOffsetA, kGuiButtonElementsOffsetB};
    const std::size_t namesOffsets[2] = {kGuiButtonNamesOffsetA, kGuiButtonNamesOffsetB};
    for (int bucket = 0; bucket < 2; ++bucket) {
        const void* elements = nullptr;
        const void* elementsEnd = nullptr;
        const void* names = nullptr;
        const void* namesEnd = nullptr;
        if (!ReadVectorRange(guiWindow, elementsOffsets[bucket], elements, elementsEnd))
            continue;
        if (!ReadVectorRange(guiWindow, namesOffsets[bucket], names, namesEnd)) continue;
        const std::size_t elementBytes = static_cast<std::size_t>(
            reinterpret_cast<std::uintptr_t>(elementsEnd) -
            reinterpret_cast<std::uintptr_t>(elements));
        const std::size_t nameBytes = static_cast<std::size_t>(
            reinterpret_cast<std::uintptr_t>(namesEnd) - reinterpret_cast<std::uintptr_t>(names));
        std::size_t count = elementBytes / sizeof(void*);
        const std::size_t nameCount = nameBytes / 0x20;
        if (nameCount < count) count = nameCount;
        if (count > kMaxGuiTextWalk) count = kMaxGuiTextWalk;
        for (std::size_t index = 0; index < count; ++index) {
            void* element = nullptr;
            if (!ReadPointerAt(elements, index * sizeof(void*), element) || element == nullptr)
                continue;
            void* vtable = nullptr;
            if (!ReadPointerAt(element, 0, vtable) || vtable != runtime->guiButtonVtable) continue;
            std::string name;
            if (!ReadMsString(names, index * 0x20, name)) continue;
            if (name != wantedName) continue;
            return element;
        }
    }
    return nullptr;
}

bool IsGuiButtonDrawn(void* button) noexcept {
    if (button == nullptr) return false;
    unsigned char flags = 0;
    if (!ReadAt(button, kGuiButtonFlagsOffset, flags) ||
        (flags & kElementVisibleBit) == 0) {
        return false;
    }
    unsigned char hidden = 0;
    if (!ReadAt(button, kGuiButtonHiddenOffset, hidden) || hidden != 0) return false;
    return true;
}

// The drawn label of a successful guiButtonType: the button text object at button+0xe0 holds the
// rendered MSVC string at +0x108 (set by FUN_140CC5DF0); button+0x108 keeps the same copy.
std::string ReadGuiButtonLabel(void* button, const char* fallback) {
    if (button != nullptr) {
        std::string text;
        void* textObject = nullptr;
        if (ReadPointerAt(button, kGuiButtonTextObjectOffset, textObject) &&
            textObject != nullptr) {
            if (ReadMsString(textObject, kGuiButtonTextStringOffset, text) && !text.empty())
                return text;
        }
        if (ReadMsString(button, kGuiButtonTextStringOffset, text) && !text.empty()) return text;
    }
    return fallback != nullptr ? std::string(fallback) : std::string();
}

bool ParseRawOptionIndex(const std::string& instanceName, int& outRaw) noexcept {
    outRaw = 0;
    const std::size_t underscore = instanceName.find('_');
    if (underscore == std::string::npos || underscore + 1 >= instanceName.size()) return false;
    std::size_t position = underscore + 1;
    bool negative = false;
    if (instanceName[position] == '-') {
        negative = true;
        ++position;
    }
    if (position >= instanceName.size()) return false;
    long long value = 0;
    bool digits = false;
    while (position < instanceName.size()) {
        const char c = instanceName[position];
        if (c < '0' || c > '9') break;
        digits = true;
        value = value * 10 + (c - '0');
        if (value > 1000000) return false;
        ++position;
    }
    if (!digits) return false;
    outRaw = static_cast<int>(negative ? -value : value);
    return outRaw >= 0;
}

bool ValidateWindow(void* window, void* expectedGuiManager, const ActiveEventRuntime* runtime) {
    if (window == nullptr || runtime == nullptr) return false;
    if (runtime->eventWindowVtable == nullptr || runtime->instantTextBoxVtable == nullptr ||
        runtime->guiWindowVtable == nullptr || runtime->guiButtonVtable == nullptr ||
        runtime->contextVtable == nullptr) {
        return false;
    }
    void* vtable = nullptr;
    if (!ReadPointerAt(window, kWindowEventVtable, vtable) ||
        vtable != runtime->eventWindowVtable)
        return false;
    int type = 0;
    if (!ReadAt(window, kWindowTypeOffset, type) || type != 2) return false;
    void* guiManager = nullptr;
    if (!ReadPointerAt(window, kWindowGuiManagerOffset, guiManager) || guiManager == nullptr)
        return false;
    if (expectedGuiManager != nullptr && guiManager != expectedGuiManager) return false;
    void* event = nullptr;
    if (!ReadPointerAt(window, kWindowEventOffset, event) || event == nullptr) return false;
    void* contextVtable = nullptr;
    if (!ReadPointerAt(window, kWindowContextVtableCheckOffset, contextVtable) ||
        contextVtable != runtime->contextVtable) {
        return false;
    }
    void* guiWindow = nullptr;
    if (!ReadPointerAt(window, kWindowGuiWindowOffset, guiWindow) || guiWindow == nullptr)
        return false;
    void* guiWindowVtable = nullptr;
    if (!ReadPointerAt(guiWindow, 0, guiWindowVtable) ||
        guiWindowVtable != runtime->guiWindowVtable)
        return false;
    unsigned char ready = 0;
    if (!ReadAt(window, kWindowReadyOffset, ready) || ready == 0) return false;
    return true;
}

bool ExtractOptions(void* window, void* guiWindow, void* event, bool includeTooltips,
                    const ActiveEventRuntime* runtime, ScannedEvent& out) {
    out.optionCount = 0;
    void* node = nullptr;
    if (!ReadPointerAt(window, kWindowOptionHeadOffset, node)) return false;
    const bool tooltipBuilderReady =
        includeTooltips && runtime != nullptr && runtime->eventOptionTooltip != nullptr &&
        runtime->destroyEngineString != nullptr;
    bool tooltipFaultLogged = false;
    std::size_t walked = 0;
    while (node != nullptr && walked < kMaxOptionWalk) {
        ++walked;
        // The builder's live nodes carry dead = 0; the engine walkers ignore this byte, so this
        // walk does too and follows next regardless.
        void* button = nullptr;
        if (ReadPointerAt(node, kOptionNodeElementOffset, button) && button != nullptr) {
            void* vtable = nullptr;
            if (ReadPointerAt(button, 0, vtable) && vtable == runtime->guiButtonVtable) {
                std::string instanceName;
                int rawIndex = 0;
                if (ReadMsString(button, kElementNameOffset, instanceName) &&
                    ParseRawOptionIndex(instanceName, rawIndex) &&
                    out.optionCount < kActiveEventMaxOptions) {
                    void* textElement = FindInstantText(guiWindow, nullptr, instanceName.c_str(),
                                                        runtime);
                    if (textElement == nullptr) {
                        char wanted[32];
                        std::snprintf(wanted, sizeof(wanted), "EventOptionText%d",
                                      out.optionCount + 1);
                        textElement = FindInstantText(guiWindow, wanted, nullptr, runtime);
                    }
                    std::string text;
                    if (textElement != nullptr) ReadMsString(textElement, kElementTextOffset, text);
                    ScannedOption& option = out.options[out.optionCount];
                    option.rawIndex = rawIndex;
                    option.text = text;
                    option.hasTooltip = false;
                    option.tooltip.clear();
                    if (tooltipBuilderReady && rawIndex >= 0) {
                        bool faulted = false;
                        std::string tooltip;
                        const bool built = BuildOptionTooltip(
                            runtime, event,
                            static_cast<unsigned char*>(window) + kWindowContextOffset, rawIndex,
                            tooltip, faulted);
                        if (built) {
                            option.hasTooltip = true;
                            option.tooltip = std::move(tooltip);
                        } else if (faulted && !tooltipFaultLogged) {
                            tooltipFaultLogged = true;
                            LogLine(runtime, 1, "active events: the option tooltip builder faulted "
                                                "- the tooltip is omitted");
                        }
                    }
                    out.optionCount += 1;
                }
            }
        }
        void* next = nullptr;
        if (!ReadPointerAt(node, kOptionNodeNextOffset, next)) break;
        if (next == node) break;
        node = next;
    }
    return true;
}

bool ExtractEvent(void* window, void* guiManager, bool includeTooltips,
                  const ActiveEventRuntime* runtime, ScannedEvent& out) {
    if (!ValidateWindow(window, guiManager, runtime)) return false;
    out.window = window;
    if (!ReadPointerAt(window, kWindowEventOffset, out.event) || out.event == nullptr) return false;
    if (!ReadPointerAt(window, kWindowGuiWindowOffset, out.guiWindow)) return false;
    if (!ReadAt(window, kWindowSerialOffset, out.serial)) return false;

    int variant = -1;
    if (ReadAt(window, kWindowVariantOffset, variant)) out.windowVariant = variant;

    const unsigned char* event = static_cast<const unsigned char*>(out.event);
    int kind = -1;
    if (ReadAt(event, kEventKindOffset, kind) && kind >= 0 && kind <= 7) out.kind = kind;
    std::string scriptId;
    if (ReadMsString(event, kEventScriptIdStringOffset, scriptId) && !scriptId.empty()) {
        out.hasEventName = true;
        out.eventName = scriptId;
    }
    int numericId = 0;
    if (ReadAt(event, kEventNumericIdOffset, numericId) && numericId > 0) {
        out.eventId = numericId;
    }
    // A host-built event object never went through the script loader, so +0x280/+0x2a0 stay
    // empty/0; its registered name and id live in the plugin's event table. Engine fields win.
    if ((!out.hasEventName || out.eventId <= 0) && runtime->hostEventIdentity != nullptr) {
        char hostName[kHostEventNameCapacity] = {};
        int hostId = 0;
        if (runtime->hostEventIdentity(out.event, hostName, kHostEventNameCapacity, &hostId)) {
            hostName[kHostEventNameCapacity - 1] = '\0';
            if (!out.hasEventName && hostName[0] != '\0') {
                out.hasEventName = true;
                out.eventName = hostName;
            }
            if (out.eventId <= 0 && hostId > 0) out.eventId = hostId;
        }
    }

    const unsigned char* context =
        static_cast<const unsigned char*>(window) + kWindowContextOffset;
    void* character = nullptr;
    if (ReadPointerAt(context, kContextScopeOffset, character) && character != nullptr) {
        unsigned char flags = 0;
        int characterId = 0;
        if (ReadAt(character, kCharacterValidityOffset, flags) &&
            (flags & kCharacterValidBit) != 0 &&
            ReadAt(character, kCharacterIdOffset, characterId) && characterId > 0) {
            std::string name;
            if (ReadMsString(character, kCharacterNameOffset, name)) {
                out.hasCharacter = true;
                out.characterId = characterId;
                out.characterName = name;
            }
        }
    }
    int marker = 0;
    int rawProvince = 0;
    if (ReadAt(context, kContextProvinceMarkerOffset, marker) && marker == 1 &&
        ReadAt(context, kContextProvinceIdOffset, rawProvince)) {
        const int provinceId = rawProvince & 0xffff;
        if (provinceId != 0) {
            out.hasProvince = true;
            out.provinceId = provinceId;
        }
    }

    std::string titleMain;
    void* titleElement = FindInstantText(out.guiWindow, "Title", nullptr, runtime);
    if (titleElement != nullptr) ReadMsString(titleElement, kElementTextOffset, titleMain);
    std::string decorative;
    void* decorativeElement = FindInstantText(out.guiWindow, "decorative_letter", nullptr, runtime);
    if (decorativeElement != nullptr)
        ReadMsString(decorativeElement, kElementTextOffset, decorative);
    // decorative_letter = title substring(0,1) and Title = substring(1,n) are disjoint by
    // construction (0x1406EAA00#L1480/#L1504/#L1514), so always concatenate them: a title whose
    // first two characters are equal must keep both.
    out.title = decorative + titleMain;

    std::string descriptionMain;
    void* descriptionElement = FindInstantText(out.guiWindow, "Description", nullptr, runtime);
    if (descriptionElement != nullptr)
        ReadMsString(descriptionElement, kElementTextOffset, descriptionMain);
    std::string firstPart;
    void* firstPartElement =
        FindInstantText(out.guiWindow, "Description_firstpart", nullptr, runtime);
    if (firstPartElement != nullptr)
        ReadMsString(firstPartElement, kElementTextOffset, firstPart);
    if (!firstPart.empty() &&
        (descriptionMain.empty() ||
         descriptionMain.compare(0, firstPart.size(), firstPart) != 0)) {
        out.description = firstPart + descriptionMain;
    } else {
        out.description = descriptionMain;
    }

    ExtractOptions(window, out.guiWindow, out.event, includeTooltips, runtime, out);
    // A zero-option event window that draws a default acknowledgement button (the message-system
    // windows show Message_Ok: 0x1408AD450#L959-L979) exposes that drawn button as display option
    // 0. Plain zero-option event windows keep Message_Ok hidden (0x1406EAA00#L2541-L2553) and have
    // no drawn button, so they keep options:[].
    if (out.optionCount == 0) {
        void* okButton = FindGuiButton(out.guiWindow, "Message_Ok", runtime);
        if (okButton != nullptr && IsGuiButtonDrawn(okButton)) {
            ScannedOption& option = out.options[0];
            option.rawIndex = -1;
            option.text = ReadGuiButtonLabel(okButton, "OK");
            out.optionCount = 1;
            out.defaultAction = kDefaultMessageOk;
        }
    }
    return true;
}

bool ValidateSuccessionView(void* view, const ActiveEventRuntime* runtime, void*& outGuiWindow) noexcept {
    outGuiWindow = nullptr;
    if (view == nullptr || runtime == nullptr || runtime->successionViewVtable == nullptr ||
        runtime->guiWindowVtable == nullptr) {
        return false;
    }
    void* vtable = nullptr;
    if (!ReadPointerAt(view, 0, vtable) || vtable != runtime->successionViewVtable) return false;
    void* guiWindow = nullptr;
    if (!ReadPointerAt(view, kSuccessionViewGuiWindowOffset, guiWindow) || guiWindow == nullptr)
        return false;
    if (!ReadPointerAt(guiWindow, 0, vtable) || vtable != runtime->guiWindowVtable) return false;
    outGuiWindow = guiWindow;
    return true;
}

bool IsGuiWindowDrawn(void* guiWindow) noexcept {
    unsigned char flags = 0;
    return ReadAt(guiWindow, kGuiWindowVisibleOffset, flags) &&
           (flags & kElementVisibleBit) != 0;
}

// The succession dialog (succession.gui window "succession") is not an event window: it is the
// view object at idler+0x6728 built by 0x140A2F080 / filled+shown by 0x140A2F7F0 (which increments
// idler+0x16c8 at #L367-L369) and closed by the proceed_button ("So be it") click thunk
// 0x14028C35C -> view vtable slot 3 = 0x140A30380 (decrements the counter and hides the window).
// While visible it is a default-button window awaiting the player, so list it after the events.
bool AppendSuccessionDialog(void* idler, const ActiveEventRuntime* runtime,
                            std::vector<ScannedEvent>& out, bool& truncated) {
    if (idler == nullptr || runtime == nullptr || runtime->successionViewVtable == nullptr)
        return true;
    void* view = nullptr;
    if (!ReadPointerAt(idler, kIdlerSuccessionViewOffset, view) || view == nullptr) return true;
    void* guiWindow = nullptr;
    if (!ValidateSuccessionView(view, runtime, guiWindow)) return true;
    if (!IsGuiWindowDrawn(guiWindow)) return true;
    void* proceed = FindGuiButton(guiWindow, "proceed_button", runtime);
    if (proceed == nullptr || !IsGuiButtonDrawn(proceed)) return true;
    if (out.size() >= static_cast<std::size_t>(kActiveEventMaxEvents)) {
        truncated = true;
        return true;
    }
    ScannedEvent entry;
    entry.window = view;
    entry.event = nullptr;
    entry.guiWindow = guiWindow;
    entry.serial = 0;
    entry.windowVariant = -1;
    entry.eventId = -1;
    entry.kind = -1;
    entry.defaultAction = kDefaultSuccessionProceed;
    void* header = FindInstantText(guiWindow, "header_label", nullptr, runtime);
    if (header != nullptr) ReadMsString(header, kElementTextOffset, entry.title);
    void* body = FindInstantText(guiWindow, "dead_desc_text", nullptr, runtime);
    if (body != nullptr) ReadMsString(body, kElementTextOffset, entry.description);
    entry.options[0].rawIndex = -1;
    entry.options[0].text = ReadGuiButtonLabel(proceed, "So be it");
    entry.optionCount = 1;
    out.push_back(std::move(entry));
    return true;
}

// Scans the GUI manager's window list (gui_mgr+0x330) in display/list order and extracts every
// live event window waiting for an option. Returns false when the list cells could not be read
// (engine unavailable); null gui manager or empty list is an empty result.
bool ScanWindows(void* world, void* idler, bool includeTooltips,
                 const ActiveEventRuntime* runtime, std::vector<ScannedEvent>& out,
                 bool& truncated) {
    out.clear();
    truncated = false;
    if (world == nullptr || runtime == nullptr || runtime->eventWindowVtable == nullptr)
        return false;
    void* guiManager = nullptr;
    if (!ReadPointerAt(world, kWorldGuiManagerOffset, guiManager)) return false;
    // A null gui manager means no event-window list yet, but the Succession dialog view lives on
    // the idler (idler+0x6728) and can still be drawn; scan it before returning.
    if (guiManager != nullptr) {
        void* node = nullptr;
        if (!ReadPointerAt(guiManager, kGuiManagerWindowHeadOffset, node)) return false;
        std::size_t walked = 0;
        while (node != nullptr && walked < kMaxWindowWalk) {
            ++walked;
            void* window = nullptr;
            if (!ReadPointerAt(node, 0, window)) return false;
            if (window != nullptr) {
                unsigned char dead = 0;
                if (!ReadAt(node, kGuiManagerWindowNodeDeadOffset, dead) || dead == 0) {
                    int type = 0;
                    if (ReadAt(window, kWindowTypeOffset, type) && type == 2) {
                        ScannedEvent event;
                        if (ExtractEvent(window, guiManager, includeTooltips, runtime, event)) {
                            if (out.size() < static_cast<std::size_t>(kActiveEventMaxEvents)) {
                                out.push_back(std::move(event));
                            } else {
                                truncated = true;
                            }
                        }
                    }
                }
            }
            void* next = nullptr;
            if (!ReadPointerAt(node, kGuiManagerWindowNodeNextOffset, next)) return false;
            if (next == node) break;
            node = next;
        }
    }
    return AppendSuccessionDialog(idler, runtime, out, truncated);
}

bool AppendBytes(void* buffer, int capacity, int& offset, const void* data, int length) noexcept {
    if (length <= 0) return true;
    if (offset < 0 || capacity < 0 || length > capacity - offset) return false;
    std::memcpy(static_cast<unsigned char*>(buffer) + offset, data, static_cast<std::size_t>(length));
    offset += length;
    return true;
}

bool AppendString(void* buffer, int capacity, int& offset, const std::string& text, int& outOffset,
                  bool present) noexcept {
    if (!present) {
        outOffset = -1;
        return true;
    }
    outOffset = offset;
    if (!AppendBytes(buffer, capacity, offset, text.c_str(), static_cast<int>(text.size() + 1)))
        return false;
    return true;
}

int StringBytes(const std::string& text) noexcept {
    return static_cast<int>(text.size() + 1);
}

unsigned char CallSelectionEngine(const ActiveEventRuntime* runtime, void* window, void* event,
                                  int rawIndex, int serial) noexcept {
    if (runtime == nullptr || window == nullptr || event == nullptr) return kActiveChoiceEngine;
    bool ok = false;
    bool handedOff = false;
    __try {
        void* command = runtime->allocate(kCommandSize);
        if (command != nullptr) {
            void* context = static_cast<unsigned char*>(window) + kWindowContextOffset;
            runtime->createCommand(command, event, context, rawIndex, serial);
            void* guiManager = nullptr;
            if (ReadPointerAt(window, kWindowGuiManagerOffset, guiManager) && guiManager != nullptr) {
                void* rawVtable = nullptr;
                if (ReadPointerAt(guiManager, 0, rawVtable) && rawVtable != nullptr) {
                    void** vtable = static_cast<void**>(rawVtable);
                    using SessionFn = void* (__cdecl*)(void*);
                    const SessionFn sessionFn =
                        reinterpret_cast<SessionFn>(vtable[kGuiManagerSessionSlot]);
                    if (sessionFn != nullptr) {
                        void* session = sessionFn(guiManager);
                        if (session != nullptr) {
                            // FUN_140C3AE70#L10-L22 silently destroys the command (vtable slot
                            // 0, delete flag 1) when the session gate refuses; the command's
                            // slots 12/18 (0x1410620F0 = 0x1400AF480) always answer 0, so the
                            // refusal is exactly: session+0x5d == 0 && (session+0x392 == 0 ||
                            // session+0x3f0 != 0). Pre-check the gate so a refused command is
                            // destroyed here and reported 503 instead of a false 200.
                            unsigned char s5d = 0;
                            unsigned char s392 = 0;
                            unsigned char s3f0 = 0;
                            if (ReadAt(session, 0x5d, s5d) && ReadAt(session, 0x392, s392) &&
                                ReadAt(session, 0x3f0, s3f0) &&
                                !(s5d == 0 && (s392 == 0 || s3f0 != 0))) {
                                runtime->enqueueCommand(session, command);
                                handedOff = true;
                                // FUN_1406F3B80#L27/#L44: after handing the command off, the click
                                // callback clears the window's ready byte. The next GUI-manager
                                // tick (FUN_14063C580#L39, called from the idler tick
                                // FUN_1406507E0#L575) invokes the event-window tick FUN_1406F37A0,
                                // which returns window+0x168 (0x1406F37A0#L132); a zero return puts
                                // the window on the removal list (FUN_14063C580#L40-L50), unlinks
                                // it from gui_mgr+0x330 (#L117-L145) and destroys it (#L234).
                                ok = WriteByteAt(window, kWindowReadyOffset, 0);
                            }
                        }
                    }
                }
            }
            if (!ok && !handedOff) {
                // Refused before hand-off: destroy the freshly built command through its own
                // vtable slot 0 (delete flag 1), as FUN_140c3ae70 does on refusal.
                void** commandVtable = *reinterpret_cast<void***>(command);
                if (commandVtable != nullptr && commandVtable[0] != nullptr) {
                    using CmdDestroyFn = void (__cdecl*)(void*, int);
                    reinterpret_cast<CmdDestroyFn>(commandVtable[0])(command, 1);
                }
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    return ok ? kActiveChoiceSelected : kActiveChoiceEngine;
}

// Replays the drawn default button of a message-style zero-option event window: Message_Ok is
// wired by the builder (0x1406EAA00#L2541-L2553) to the delegate callback FUN_1406F3D70, which
// clears the ready byte window+0x168 (0x1406F3D70#L223-L224) and, for window variants 1..6,
// enqueues the same creation command a real click would (0x1406F3D70 cases 1..6).
unsigned char CallMessageOkEngine(const ActiveEventRuntime* runtime, void* window) noexcept {
    if (runtime == nullptr || runtime->messageOkClick == nullptr || window == nullptr)
        return kActiveChoiceEngine;
    bool ok = false;
    __try {
        runtime->messageOkClick(window);
        // The callback clears window+0x168 itself; the click tail's closing step is idempotent.
        WriteByteAt(window, kWindowReadyOffset, 0);
        ok = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    return ok ? kActiveChoiceSelected : kActiveChoiceEngine;
}

// Replays the Succession dialog's "So be it" proceed_button click (thunk 0x14028C35C jumps the
// view vtable slot 3 = 0x140A30380): hides the window and decrements idler+0x16c8 when visible.
unsigned char CallSuccessionProceedEngine(const ActiveEventRuntime* runtime, void* view) noexcept {
    if (runtime == nullptr || view == nullptr) return kActiveChoiceEngine;
    bool ok = false;
    __try {
        void* rawVtable = nullptr;
        void* proceed = nullptr;
        if (ReadPointerAt(view, 0, rawVtable) && rawVtable != nullptr &&
            ReadPointerAt(rawVtable, kSuccessionProceedVtableSlot * sizeof(void*), proceed) &&
            proceed != nullptr) {
            using ProceedFn = void(__cdecl*)(void*);
            reinterpret_cast<ProceedFn>(proceed)(view);
            ok = true;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    return ok ? kActiveChoiceSelected : kActiveChoiceEngine;
}

int PhaseFromRuntime(const ActiveEventRuntime* runtime, void*& world, void*& idler) noexcept {
    world = nullptr;
    idler = nullptr;
    if (runtime == nullptr || runtime->sessionPointers == nullptr) return 0;
    const int phase = runtime->sessionPointers(&world, &idler);
    if (phase != 3) return phase;
    if (world == nullptr || idler == nullptr) return 0;
    return 3;
}

}  // namespace

void SetActiveEventRuntime(const ActiveEventRuntime* runtime) noexcept {
    if (runtime == nullptr) {
        g_runtimeState = ActiveRuntimeState{};
        return;
    }
    g_runtimeState.runtime = *runtime;
    g_runtimeState.installed = runtime->version == kActiveEventRuntimeVersion;
}

void ResetActiveEventState() noexcept {
    ClearTokens();
    g_generation = 0;
    g_lastWorld = nullptr;
    g_lastIdler = nullptr;
    g_hadSession = false;
}

// The engine stops time for waiting event windows without setting the pause byte: the event
// window builder 0x1406EAA00#L2711 increments idler+0x16c8 through idler vtable slot +0x248
// (0x140639840 inc dword [rcx+0x16c8]) and the window destructor 0x1406F0080#L17 decrements it
// through slot +0x250 (0x140639850 dec). The idler tick 0x1406507E0#L1266-L1269 sets its stop flag
// when idler+0x328 == 0, idler+0x16c8 > 0 and the active player is valid, and #L1358-L1359 skips
// the time-advance call FUN_140786C70 under that flag.
int ActiveEventWaitState() noexcept {
    const ActiveEventRuntime* runtime = Runtime();
    if (runtime == nullptr) return -1;
    void* world = nullptr;
    void* idler = nullptr;
    if (PhaseFromRuntime(runtime, world, idler) != 3) return -1;
    int waiting = 0;
    if (!ReadAt(idler, kIdlerEventWaitCountOffset, waiting)) return -1;
    if (waiting <= 0) return 0;
    unsigned char multiplayer = 0;
    if (!ReadAt(idler, kIdlerSinglePlayerOffset, multiplayer)) return -1;
    if (multiplayer != 0) return 0;
    void* player = nullptr;
    if (!ReadPointerAt(world, kWorldPlayerOffset, player)) return -1;
    if (player == nullptr) return 0;
    unsigned char flags = 0;
    if (!ReadAt(player, kCharacterValidityOffset, flags)) return -1;
    if ((flags & kCharacterValidBit) == 0) return 0;
    return 1;
}

namespace {

unsigned char __cdecl ReadActiveEventsCore(bool includeTooltips, void* outBuffer, int outCapacity,
                                           int* outWrittenBytes, int* outEventCount) noexcept {
    if (outWrittenBytes != nullptr) *outWrittenBytes = 0;
    if (outEventCount != nullptr) *outEventCount = 0;
    const ActiveEventRuntime* runtime = Runtime();
    if (runtime == nullptr) return kActiveEventsUnavailable;
    void* world = nullptr;
    void* idler = nullptr;
    const int phase = PhaseFromRuntime(runtime, world, idler);
    if (phase == 1) return kActiveEventsLauncher;
    if (phase == 2) return kActiveEventsMainMenu;
    if (phase != 3) return kActiveEventsPhaseUnknown;
    if (runtime->eventWindowVtable == nullptr || runtime->instantTextBoxVtable == nullptr ||
        runtime->guiWindowVtable == nullptr || runtime->guiButtonVtable == nullptr ||
        runtime->contextVtable == nullptr) {
        return kActiveEventsUnavailable;
    }
    UpdateSessionGeneration(phase, world, idler);

    std::vector<ScannedEvent> events;
    bool truncated = false;
    if (!ScanWindows(world, idler, includeTooltips, runtime, events, truncated))
        return kActiveEventsUnavailable;
    if (truncated) {
        LogLine(runtime, 1, "active events: more than %d displayed event windows - refusing the "
                            "read",
                kActiveEventMaxEvents);
        return kActiveEventsUnavailable;
    }

    // Prune tokens whose window is no longer in the live list.
    for (TokenEntry& entry : g_tokens) {
        if (!entry.used) continue;
        if (entry.generation != g_generation || entry.world != world || entry.idler != idler) {
            entry = TokenEntry{};
            continue;
        }
        bool found = false;
        for (const ScannedEvent& event : events) {
            if (event.window == entry.window && event.event == entry.event &&
                event.serial == entry.serial) {
                found = true;
                break;
            }
        }
        if (!found) entry = TokenEntry{};
    }

    // A window whose token was already consumed (answered, waiting for the engine to close it)
    // is not listed again and never gets a second token; once the window disappears its consumed
    // entry is pruned above.
    std::vector<ScannedEvent> listed;
    listed.reserve(events.size());
    for (ScannedEvent& event : events) {
        TokenEntry* existing = FindTokenEntry(world, idler, event.window, event.event,
                                              event.serial);
        if (existing != nullptr && existing->consumed) continue;
        TokenEntry* token = existing != nullptr
                                ? existing
                                : CreateToken(world, idler, event.window, event.event,
                                              event.serial, runtime);
        if (token == nullptr) return kActiveEventsUnavailable;
        std::snprintf(event.token, sizeof(event.token), "%s", token->token);
        listed.push_back(std::move(event));
    }
    events.swap(listed);

    const int count = static_cast<int>(events.size());
    int required = static_cast<int>(sizeof(ActiveEventsHeader)) +
                   count * static_cast<int>(sizeof(ActiveEventRecord));
    for (const ScannedEvent& event : events) {
        required += StringBytes(event.token) + StringBytes(event.title) +
                    StringBytes(event.description);
        if (event.hasEventName) required += StringBytes(event.eventName);
        if (event.hasCharacter) required += StringBytes(event.characterName);
        for (int index = 0; index < event.optionCount; ++index) {
            required += StringBytes(event.options[index].text);
            if (event.options[index].hasTooltip) {
                required += StringBytes(event.options[index].tooltip);
            }
        }
    }
    if (outWrittenBytes != nullptr) *outWrittenBytes = required;
    if (outEventCount != nullptr) *outEventCount = count;
    if (outBuffer == nullptr || outCapacity < required) {
        return kActiveEventsBufferTooSmall;
    }

    int offset = 0;
    ActiveEventsHeader header{};
    header.version = includeTooltips ? kActiveEventsTooltipsBufferVersion
                                     : kActiveEventsBufferVersion;
    header.recordSize = static_cast<int>(sizeof(ActiveEventRecord));
    header.eventCount = count;
    header.reserved = 0;
    if (!AppendBytes(outBuffer, outCapacity, offset, &header, sizeof(header))) {
        return kActiveEventsUnavailable;
    }
    // Reserve the record block first; strings follow it.
    const int recordsStart = offset;
    const int recordsBytes = count * static_cast<int>(sizeof(ActiveEventRecord));
    offset += recordsBytes;
    if (offset > outCapacity) return kActiveEventsUnavailable;

    for (int eventIndex = 0; eventIndex < count; ++eventIndex) {
        const ScannedEvent& event = events[eventIndex];
        ActiveEventRecord record{};
        record.eventNameOffset = -1;
        record.eventId = event.eventId > 0 ? event.eventId : -1;
        record.kind = event.kind >= 0 && event.kind <= 7 ? event.kind : -1;
        record.windowVariant = event.windowVariant;
        record.characterId = -1;
        record.characterNameOffset = -1;
        record.provinceId = -1;
        record.optionCount = event.optionCount;
        record.reserved = 0;
        int stringOffset = offset;
        if (!AppendString(outBuffer, outCapacity, stringOffset, std::string(event.token),
                          record.tokenOffset, true))
            return kActiveEventsUnavailable;
        if (!AppendString(outBuffer, outCapacity, stringOffset, event.eventName,
                          record.eventNameOffset, event.hasEventName))
            return kActiveEventsUnavailable;
        if (!AppendString(outBuffer, outCapacity, stringOffset, event.characterName,
                          record.characterNameOffset, event.hasCharacter))
            return kActiveEventsUnavailable;
        if (event.hasCharacter) record.characterId = event.characterId;
        if (event.hasProvince) record.provinceId = event.provinceId;
        if (!AppendString(outBuffer, outCapacity, stringOffset, event.title, record.titleOffset,
                          true))
            return kActiveEventsUnavailable;
        if (!AppendString(outBuffer, outCapacity, stringOffset, event.description,
                          record.descriptionOffset, true))
            return kActiveEventsUnavailable;
        for (int optionIndex = 0; optionIndex < event.optionCount; ++optionIndex) {
            ActiveEventOptionRecord& option = record.options[optionIndex];
            option.displayIndex = optionIndex;
            option.rawIndex = event.options[optionIndex].rawIndex;
            option.tooltipOffset = includeTooltips ? -1 : 0;
            if (!AppendString(outBuffer, outCapacity, stringOffset,
                              event.options[optionIndex].text, option.textOffset, true))
                return kActiveEventsUnavailable;
            if (includeTooltips && event.options[optionIndex].hasTooltip &&
                !AppendString(outBuffer, outCapacity, stringOffset,
                              event.options[optionIndex].tooltip, option.tooltipOffset, true))
                return kActiveEventsUnavailable;
        }
        offset = stringOffset;
        std::memcpy(static_cast<unsigned char*>(outBuffer) + recordsStart +
                        eventIndex * static_cast<int>(sizeof(ActiveEventRecord)),
                    &record, sizeof(record));
    }
    if (outWrittenBytes != nullptr) *outWrittenBytes = offset;
    return kActiveEventsOk;
}

}  // namespace

unsigned char __cdecl ReadActiveEvents(void* outBuffer, int outCapacity, int* outWrittenBytes,
                                       int* outEventCount) noexcept {
    return ReadActiveEventsCore(false, outBuffer, outCapacity, outWrittenBytes, outEventCount);
}

unsigned char __cdecl ReadActiveEventsWithTooltips(void* outBuffer, int outCapacity,
                                                   int* outWrittenBytes,
                                                   int* outEventCount) noexcept {
    return ReadActiveEventsCore(true, outBuffer, outCapacity, outWrittenBytes, outEventCount);
}

unsigned char __cdecl SelectActiveEventOption(const char* tokenUtf8,
                                              int displayOptionIndex) noexcept {
    const ActiveEventRuntime* runtime = Runtime();
    if (runtime == nullptr) return kActiveChoiceEngine;
    void* world = nullptr;
    void* idler = nullptr;
    const int phase = PhaseFromRuntime(runtime, world, idler);
    if (phase == 1) return kActiveChoiceLauncher;
    if (phase == 2) return kActiveChoiceMainMenu;
    if (phase != 3) return kActiveChoicePhaseUnknown;
    UpdateSessionGeneration(phase, world, idler);

    char tokenText[kTokenTextCapacity] = {};
    if (tokenUtf8 == nullptr || tokenUtf8[0] == '\0') {
        LogLine(runtime, 1, "active event choice: empty event id - 404");
        return kActiveChoiceStale;
    }
    std::snprintf(tokenText, sizeof(tokenText), "%s", tokenUtf8);
    TokenEntry* entry = FindTokenByText(tokenText);
    if (entry == nullptr || entry->generation != g_generation || entry->world != world ||
        entry->idler != idler) {
        LogLine(runtime, 1, "active event choice: unknown or stale event id '%s' - 404", tokenText);
        return kActiveChoiceStale;
    }

    std::vector<ScannedEvent> events;
    bool truncated = false;
    if (!ScanWindows(world, idler, false, runtime, events, truncated)) {
        LogLine(runtime, 1, "active event choice: the live window list could not be read - 503");
        return kActiveChoiceEngine;
    }
    const ScannedEvent* live = nullptr;
    for (const ScannedEvent& event : events) {
        if (event.window == entry->window && event.event == entry->event &&
            event.serial == entry->serial) {
            live = &event;
            break;
        }
    }
    if (live == nullptr) {
        *entry = TokenEntry{};
        LogLine(runtime, 1, "active event choice: event id '%s' is no longer live - 404", tokenText);
        return kActiveChoiceStale;
    }
    if (displayOptionIndex < 0 || displayOptionIndex >= live->optionCount) {
        LogLine(runtime, 1, "active event choice: option %d is out of range for event id '%s' "
                            "(%d option(s)) - 400",
                displayOptionIndex, tokenText, live->optionCount);
        return kActiveChoiceOutOfRange;
    }
    if (live->defaultAction != kDefaultNone) {
        // A drawn default acknowledgement button (no scripted option buttons): replay that
        // button's engine callback instead of the scripted-option click path.
        void* window = live->window;
        if (live->defaultAction == kDefaultMessageOk) {
            if (runtime->messageOkClick == nullptr) {
                LogLine(runtime, 1, "active event choice: the default-button path is unavailable "
                                    "- 503");
                return kActiveChoiceEngine;
            }
            if (!ValidateWindow(window, nullptr, runtime)) {
                *entry = TokenEntry{};
                LogLine(runtime, 1,
                        "active event choice: event id '%s' disappeared before selection - 404",
                        tokenText);
                return kActiveChoiceStale;
            }
            void* okButton = FindGuiButton(live->guiWindow, "Message_Ok", runtime);
            if (okButton == nullptr || !IsGuiButtonDrawn(okButton)) {
                *entry = TokenEntry{};
                LogLine(runtime, 1,
                        "active event choice: event id '%s' disappeared before selection - 404",
                        tokenText);
                return kActiveChoiceStale;
            }
        } else {
            void* guiWindow = nullptr;
            void* proceed = nullptr;
            if (!ValidateSuccessionView(window, runtime, guiWindow) ||
                !IsGuiWindowDrawn(guiWindow)) {
                *entry = TokenEntry{};
                LogLine(runtime, 1,
                        "active event choice: event id '%s' disappeared before selection - 404",
                        tokenText);
                return kActiveChoiceStale;
            }
            proceed = FindGuiButton(guiWindow, "proceed_button", runtime);
            if (proceed == nullptr || !IsGuiButtonDrawn(proceed)) {
                *entry = TokenEntry{};
                LogLine(runtime, 1,
                        "active event choice: event id '%s' disappeared before selection - 404",
                        tokenText);
                return kActiveChoiceStale;
            }
            void* rawVtable = nullptr;
            void* proceedFn = nullptr;
            if (!ReadPointerAt(window, 0, rawVtable) || rawVtable == nullptr ||
                !ReadPointerAt(rawVtable, kSuccessionProceedVtableSlot * sizeof(void*), proceedFn) ||
                proceedFn == nullptr) {
                LogLine(runtime, 1, "active event choice: the default-button path is unavailable "
                                    "- 503");
                return kActiveChoiceEngine;
            }
        }
        entry->consumed = true;
        const bool messageOk = live->defaultAction == kDefaultMessageOk;
        const unsigned char status = messageOk ? CallMessageOkEngine(runtime, window)
                                               : CallSuccessionProceedEngine(runtime, window);
        if (status != kActiveChoiceSelected) {
            LogLine(runtime, 1, "active event choice: engine refused or faulted the default "
                                "button (option 0) of event id '%s' - 503",
                    tokenText);
            return status;
        }
        if (!messageOk) {
            // The succession view is persistent and reused by the next showing. The proceed
            // action hid the window, so release the token entry entirely: a later showing gets a
            // fresh token even if no GET ran while the window was hidden.
            void* guiWindow = nullptr;
            if (ValidateSuccessionView(window, runtime, guiWindow) &&
                !IsGuiWindowDrawn(guiWindow)) {
                *entry = TokenEntry{};
            }
        }
        LogLine(runtime, 0, "active event choice: selected default button option 0 (%s) of event "
                            "id '%s'",
                messageOk ? "message ok" : "succession proceed", tokenText);
        return kActiveChoiceSelected;
    }

    const int rawIndex = live->options[displayOptionIndex].rawIndex;

    if (runtime->allocate == nullptr || runtime->createCommand == nullptr ||
        runtime->enqueueCommand == nullptr) {
        LogLine(runtime, 1, "active event choice: the engine selection path is unavailable - 503");
        return kActiveChoiceEngine;
    }

    // Revalidate once more immediately before the engine call and consume the token: a duplicate
    // or later POST with the same id can never select anything.
    void* window = live->window;
    void* event = live->event;
    const int serial = live->serial;
    if (!ValidateWindow(window, nullptr, runtime)) {
        *entry = TokenEntry{};
        LogLine(runtime, 1, "active event choice: event id '%s' disappeared before selection - 404",
                tokenText);
        return kActiveChoiceStale;
    }
    // Consume the token but keep its identity until the window disappears, so a GET before the
    // engine closes the window cannot mint a second token for the same displayed event.
    entry->consumed = true;

    const unsigned char status =
        CallSelectionEngine(runtime, window, event, rawIndex, serial);
    if (status != kActiveChoiceSelected) {
        LogLine(runtime, 1, "active event choice: engine refused or faulted selecting option %d "
                            "(raw %d) of event id '%s' - 503",
                displayOptionIndex, rawIndex, tokenText);
        return status;
    }
    LogLine(runtime, 0, "active event choice: selected option %d (raw %d) of event id '%s'",
            displayOptionIndex, rawIndex, tokenText);
    return kActiveChoiceSelected;
}

}  // namespace ck2net
