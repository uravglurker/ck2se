#include "ck2keybind_input.h"

#include <cstdio>
#include <cstring>

namespace ck2keybind {
namespace {

constexpr std::size_t kElementNameOffset = 0x10;
constexpr std::size_t kElementDefinitionOffset = 0x30;
constexpr std::size_t kMsStringSizeOffset = 0x10;
constexpr std::size_t kMsStringCapacityOffset = 0x18;
constexpr std::size_t kMsSmallStringCapacity = 15;
constexpr std::size_t kMaxElementNameBytes = 255;

bool ReadMsString(const void* stringObject, char* out, std::size_t capacity) {
    if (stringObject == nullptr || out == nullptr || capacity == 0) return false;
    const auto* bytes = static_cast<const std::uint8_t*>(stringObject);
    std::uint64_t size = 0;
    std::uint64_t capacityBytes = 0;
    std::memcpy(&size, bytes + kMsStringSizeOffset, sizeof(size));
    std::memcpy(&capacityBytes, bytes + kMsStringCapacityOffset, sizeof(capacityBytes));
    if (capacityBytes < size || size + 1 > capacity || size > kMaxElementNameBytes) {
        return false;
    }
    const char* data = nullptr;
    if (capacityBytes > kMsSmallStringCapacity) {
        std::memcpy(&data, bytes, sizeof(data));
        if (data == nullptr) return false;
    } else {
        data = reinterpret_cast<const char*>(bytes);
    }
    if (size > 0) std::memcpy(out, data, static_cast<std::size_t>(size));
    out[size] = '\0';
    return size > 0;
}

constexpr std::uint16_t kSdlKmodLShift = 0x0001;
constexpr std::uint16_t kSdlKmodRShift = 0x0002;
constexpr std::uint16_t kSdlKmodLCtrl = 0x0040;
constexpr std::uint16_t kSdlKmodRCtrl = 0x0080;
constexpr std::uint16_t kSdlKmodLAlt = 0x0100;
constexpr std::uint16_t kSdlKmodRAlt = 0x0200;
constexpr std::uint16_t kSdlKmodLGui = 0x0400;
constexpr std::uint16_t kSdlKmodRGui = 0x0800;

constexpr std::uint32_t kScancodeLCtrl = 224;
constexpr std::uint32_t kScancodeRShift = 229;
constexpr std::uint32_t kScancodeLGui = 227;
constexpr std::uint32_t kScancodeRGui = 231;

std::string LowerAscii(const char* text) {
    std::string out;
    if (text == nullptr) return out;
    for (std::size_t i = 0; text[i] != '\0'; ++i) {
        char c = text[i];
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        out.push_back(c);
    }
    return out;
}

std::uint32_t NamedCodeToScancode(std::uint32_t code) {
    switch (code) {
        case 0x08: return 42;  // BACKSPACE
        case 0x09: return 43;  // TAB
        case 0x0d: return 40;  // ENTER
        case 0x1b: return 41;  // ESCAPE
        case 0x20: return 44;  // SPACE
        case 0x7f: return 76;  // DEL
        case 0x49: return 73;  // INSERT
        case 0x4a: return 74;  // HOME
        case 0x4b: return 75;  // PAGE_UP
        case 0x4d: return 77;  // END
        case 0x4e: return 78;  // PAGE_DOWN
        case 0x4f: return 79;  // RIGHT
        case 0x50: return 80;  // LEFT
        case 0x51: return 81;  // DOWN
        case 0x52: return 82;  // UP
        case 0x58: return 88;  // KP_ENTER
        default: break;
    }
    if (code >= 0x3a && code <= 0x45) return 58 + (code - 0x3a);  // F1..F12
    return 0;
}

// US-layout character to base keycode + implicit modifier. The base keycode is
// then resolved through the live layout so non-US keyboards stay correct.
bool MapCharacterToBase(std::uint32_t ch, std::uint32_t* baseKeycode, std::uint8_t* mods) {
    *mods = 0;
    if (ch >= 'a' && ch <= 'z') {
        *baseKeycode = ch;
        return true;
    }
    if (ch >= 'A' && ch <= 'Z') {
        *baseKeycode = ch - 'A' + 'a';
        *mods = kModShift;
        return true;
    }
    if (ch >= '0' && ch <= '9') {
        *baseKeycode = ch;
        return true;
    }
    switch (ch) {
        case ' ': *baseKeycode = ' '; return true;
        case '-': *baseKeycode = '-'; return true;
        case '=': *baseKeycode = '='; return true;
        case '[': *baseKeycode = '['; return true;
        case ']': *baseKeycode = ']'; return true;
        case '\\': *baseKeycode = '\\'; return true;
        case ';': *baseKeycode = ';'; return true;
        case '\'': *baseKeycode = '\''; return true;
        case '`': *baseKeycode = '`'; return true;
        case ',': *baseKeycode = ','; return true;
        case '.': *baseKeycode = '.'; return true;
        case '/': *baseKeycode = '/'; return true;
        case '_': *baseKeycode = '-'; *mods = kModShift; return true;
        case '+': *baseKeycode = '='; *mods = kModShift; return true;
        case '{': *baseKeycode = '['; *mods = kModShift; return true;
        case '}': *baseKeycode = ']'; *mods = kModShift; return true;
        case '|': *baseKeycode = '\\'; *mods = kModShift; return true;
        case ':': *baseKeycode = ';'; *mods = kModShift; return true;
        case '"': *baseKeycode = '\''; *mods = kModShift; return true;
        case '~': *baseKeycode = '`'; *mods = kModShift; return true;
        case '<': *baseKeycode = ','; *mods = kModShift; return true;
        case '>': *baseKeycode = '.'; *mods = kModShift; return true;
        case '?': *baseKeycode = '/'; *mods = kModShift; return true;
        case '!': *baseKeycode = '1'; *mods = kModShift; return true;
        case '@': *baseKeycode = '2'; *mods = kModShift; return true;
        case '#': *baseKeycode = '3'; *mods = kModShift; return true;
        case '$': *baseKeycode = '4'; *mods = kModShift; return true;
        case '%': *baseKeycode = '5'; *mods = kModShift; return true;
        case '^': *baseKeycode = '6'; *mods = kModShift; return true;
        case '&': *baseKeycode = '7'; *mods = kModShift; return true;
        case '*': *baseKeycode = '8'; *mods = kModShift; return true;
        case '(': *baseKeycode = '9'; *mods = kModShift; return true;
        case ')': *baseKeycode = '0'; *mods = kModShift; return true;
        default: return false;
    }
}

constexpr std::size_t kMaxInjectKeyNameBytes = 32;

std::string UpperAsciiText(const std::string& text) {
    std::string out = text;
    for (char& c : out) {
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    }
    return out;
}

struct KeyTextEntry {
    std::uint32_t scancode;
    char plain;
    char shifted;
};

const KeyTextEntry kKeyTextTable[] = {
    {4, 'a', 'A'},   {5, 'b', 'B'},   {6, 'c', 'C'},   {7, 'd', 'D'},   {8, 'e', 'E'},
    {9, 'f', 'F'},   {10, 'g', 'G'},  {11, 'h', 'H'},  {12, 'i', 'I'},  {13, 'j', 'J'},
    {14, 'k', 'K'},  {15, 'l', 'L'},  {16, 'm', 'M'},  {17, 'n', 'N'},  {18, 'o', 'O'},
    {19, 'p', 'P'},  {20, 'q', 'Q'},  {21, 'r', 'R'},  {22, 's', 'S'},  {23, 't', 'T'},
    {24, 'u', 'U'},  {25, 'v', 'V'},  {26, 'w', 'W'},  {27, 'x', 'X'},  {28, 'y', 'Y'},
    {29, 'z', 'Z'},  {30, '1', '!'},  {31, '2', '@'},  {32, '3', '#'},  {33, '4', '$'},
    {34, '5', '%'},  {35, '6', '^'},  {36, '7', '&'},  {37, '8', '*'},  {38, '9', '('},
    {39, '0', ')'},  {44, ' ', ' '},  {45, '-', '_'},  {46, '=', '+'},  {47, '[', '{'},
    {48, ']', '}'},  {49, '\\', '|'}, {51, ';', ':'},  {52, '\'', '"'}, {53, '`', '~'},
    {54, ',', '<'},  {55, '.', '>'},  {56, '/', '?'},
};

bool ComputeRequiredChord(const Core& core, int actionIndex, const KeyDescriptor& descriptor,
                          CharToScancodeFn charMap, KeyChord* out) {
    if (actionIndex < 0 || out == nullptr) return false;
    const ActionRecord& action = core.ActionAt(static_cast<std::size_t>(actionIndex));
    if (action.hasOverride) {
        if (action.overrideChord.IsEmpty()) return false;
        *out = action.overrideChord;
        return true;
    }
    return DescriptorToChord(descriptor, charMap, out);
}

}  // namespace

bool InjectKeyNameToScancode(const std::string& name, std::uint32_t* out) {
    if (out == nullptr || name.empty() || name.size() > kMaxInjectKeyNameBytes) return false;
    for (char c : name) {
        if (static_cast<unsigned char>(c) >= 0x80 || c < 0x20 || c > 0x7e) return false;
    }
    std::uint32_t scancode = 0;
    if (!ScancodeForKeyName(UpperAsciiText(name), &scancode)) return false;
    *out = scancode;
    return true;
}

bool InjectKeyText(std::uint32_t scancode, std::uint8_t modifiers, std::string* out) {
    if (out == nullptr) return false;
    out->clear();
    if ((modifiers & (kModCtrl | kModAlt | kModGui)) != 0) return false;
    for (const KeyTextEntry& entry : kKeyTextTable) {
        if (entry.scancode != scancode) continue;
        out->push_back((modifiers & kModShift) != 0 ? entry.shifted : entry.plain);
        return true;
    }
    return false;
}

std::uint8_t SdlButtonFromOrdinal(std::uint32_t button) {
    switch (button) {
        case 1: return kSdlButtonRight;
        case 2: return kSdlButtonMiddle;
        default: return kSdlButtonLeft;
    }
}

std::uint8_t MouseMaskFromOrdinal(std::uint32_t button) {
    switch (button) {
        case 1: return kMouseMaskRight;
        case 2: return kMouseMaskMiddle;
        default: return kMouseMaskLeft;
    }
}

bool ValidateMouseInject(const MouseInjectRequest& request, std::string* error) {
    auto reject = [&](const char* message) {
        if (error != nullptr) *error = message;
        return false;
    };
    if (request.action > 4) return reject("invalid mouse action");
    if (request.button > 2) return reject("invalid mouse button");
    if (request.clicks < 1 || request.clicks > kMaxMouseClicks)
        return reject("clicks must be between 1 and 8");
    if (request.delta < -kMaxMouseWheelDelta || request.delta > kMaxMouseWheelDelta)
        return reject("wheel delta is out of range (-32..32)");
    if (request.action == 4 && request.delta == 0)
        return reject("wheel delta is required");
    if (error != nullptr) error->clear();
    return true;
}

bool MouseInRenderBounds(std::int32_t x, std::int32_t y, std::int32_t width,
                         std::int32_t height) {
    return width > 0 && height > 0 && x >= 0 && y >= 0 && x < width && y < height;
}

void PlanMouseEvents(const MouseInjectRequest& request, bool pointerActive,
                     std::int32_t previousX, std::int32_t previousY, std::uint8_t heldBefore,
                     MouseEventPlan* out) {
    if (out == nullptr) return;
    out->count = 0;
    out->heldAfter = heldBefore;
    auto push = [&](const MouseEventSpec& spec) {
        if (out->count < kMaxMouseEvents) out->events[out->count++] = spec;
    };

    MouseEventSpec motion;
    motion.type = kSdlMouseMotionEvent;
    motion.x = request.x;
    motion.y = request.y;
    motion.xrel = pointerActive ? request.x - previousX : 0;
    motion.yrel = pointerActive ? request.y - previousY : 0;
    motion.buttonsMask = heldBefore;
    push(motion);

    if (request.action == 0) return;  // Move
    if (request.action == 4) {        // Wheel
        MouseEventSpec wheel;
        wheel.type = kSdlMouseWheelEvent;
        wheel.x = request.x;
        wheel.y = request.y;
        wheel.delta = request.delta;
        push(wheel);
        return;
    }

    const std::uint8_t sdlButton = SdlButtonFromOrdinal(request.button);
    const std::uint8_t mask = MouseMaskFromOrdinal(request.button);
    auto buttonEvent = [&](std::uint32_t type, std::uint8_t state, std::uint8_t clicks) {
        MouseEventSpec spec;
        spec.type = type;
        spec.x = request.x;
        spec.y = request.y;
        spec.sdlButton = sdlButton;
        spec.state = state;
        spec.clicks = clicks;
        push(spec);
    };
    switch (request.action) {
        case 2:  // Down
            out->heldAfter = static_cast<std::uint8_t>(heldBefore | mask);
            buttonEvent(kSdlMouseButtonDownEvent, 1, static_cast<std::uint8_t>(request.clicks));
            break;
        case 3:  // Up
            out->heldAfter = static_cast<std::uint8_t>(heldBefore & ~mask);
            buttonEvent(kSdlMouseButtonUpEvent, 0, static_cast<std::uint8_t>(request.clicks));
            break;
        case 1:  // Click: clicks down/up pairs without an intervening motion, so the pump's
                 // double-click latch turns the second press into its double-click event.
            for (std::uint32_t i = 1; i <= request.clicks; ++i) {
                const auto count = static_cast<std::uint8_t>(i);
                buttonEvent(kSdlMouseButtonDownEvent, 1, count);
                buttonEvent(kSdlMouseButtonUpEvent, 0, count);
            }
            out->heldAfter = static_cast<std::uint8_t>(heldBefore & ~mask);
            break;
        default:
            break;
    }
}

bool SplitUtf8Codepoints(const std::string& text, std::vector<std::string>* out) {
    if (out == nullptr) return false;
    out->clear();
    if (text.empty()) return false;
    std::size_t i = 0;
    const std::size_t size = text.size();
    while (i < size) {
        const auto b0 = static_cast<unsigned char>(text[i]);
        std::size_t length = 0;
        if (b0 == 0) return false;
        if (b0 < 0x80) {
            length = 1;
        } else if (b0 >= 0xc2 && b0 <= 0xdf) {
            length = 2;
        } else if (b0 >= 0xe0 && b0 <= 0xef) {
            length = 3;
        } else if (b0 >= 0xf0 && b0 <= 0xf4) {
            length = 4;
        } else {
            return false;
        }
        if (i + length > size) return false;
        for (std::size_t k = 1; k < length; ++k) {
            const auto b = static_cast<unsigned char>(text[i + k]);
            if (b < 0x80 || b > 0xbf) return false;
        }
        if (length == 3) {
            const auto b1 = static_cast<unsigned char>(text[i + 1]);
            if (b0 == 0xe0 && b1 < 0xa0) return false;
            if (b0 == 0xed && b1 > 0x9f) return false;
        } else if (length == 4) {
            const auto b1 = static_cast<unsigned char>(text[i + 1]);
            if (b0 == 0xf0 && b1 < 0x90) return false;
            if (b0 == 0xf4 && b1 > 0x8f) return false;
        }
        out->push_back(text.substr(i, length));
        i += length;
    }
    return true;
}

bool ReadElementName(const void* control, char* out, std::size_t capacity) {
    if (out == nullptr || capacity == 0) return false;
    out[0] = '\0';
    if (control == nullptr) return false;
    const auto* bytes = static_cast<const std::uint8_t*>(control);
    if (ReadMsString(bytes + kElementNameOffset, out, capacity)) return true;
    std::uint64_t definition = 0;
    std::memcpy(&definition, bytes + kElementDefinitionOffset, sizeof(definition));
    if (definition == 0) return false;
    return ReadMsString(reinterpret_cast<const void*>(definition + kElementNameOffset), out,
                        capacity);
}

std::uint8_t FoldSdlModifiers(std::uint16_t mod) {
    std::uint8_t bits = 0;
    if ((mod & (kSdlKmodLCtrl | kSdlKmodRCtrl)) != 0) bits |= kModCtrl;
    if ((mod & (kSdlKmodLAlt | kSdlKmodRAlt)) != 0) bits |= kModAlt;
    if ((mod & (kSdlKmodLShift | kSdlKmodRShift)) != 0) bits |= kModShift;
    if ((mod & (kSdlKmodLGui | kSdlKmodRGui)) != 0) bits |= kModGui;
    return bits;
}

std::uint8_t FoldStateModifiers(const std::uint8_t* keys) {
    if (keys == nullptr) return 0;
    std::uint8_t bits = 0;
    if (keys[224] != 0 || keys[228] != 0) bits |= kModCtrl;
    if (keys[225] != 0 || keys[229] != 0) bits |= kModShift;
    if (keys[226] != 0 || keys[230] != 0) bits |= kModAlt;
    if (keys[227] != 0 || keys[231] != 0) bits |= kModGui;
    return bits;
}

bool IsModifierScancode(std::uint32_t scancode) {
    return scancode >= kScancodeLCtrl && scancode <= kScancodeRGui;
}

bool DescriptorToChord(const KeyDescriptor& descriptor, CharToScancodeFn charMap,
                       KeyChord* out) {
    if (out == nullptr || descriptor.code == 0) return false;
    if (descriptor.isCharacter != 0) {
        if (descriptor.code < 0 || descriptor.code > 0xff) return false;
        std::uint32_t base = 0;
        std::uint8_t mods = 0;
        if (!MapCharacterToBase(static_cast<std::uint32_t>(descriptor.code), &base, &mods)) {
            return false;
        }
        const std::uint32_t scancode = charMap != nullptr ? charMap(base) : 0;
        if (scancode == 0 || scancode >= kSdlScancodeCount) return false;
        KeyChord chord{scancode, mods};
        std::string error;
        if (chord.IsEmpty() || ValidateChord(chord, &error) != kCk2KeybindResult_Ok) {
            return false;
        }
        *out = chord;
        return true;
    }
    if (descriptor.code < 0) return false;
    const std::uint32_t scancode = NamedCodeToScancode(static_cast<std::uint32_t>(descriptor.code));
    if (scancode == 0) return false;
    KeyChord chord{scancode, 0};
    std::string error;
    if (ValidateChord(chord, &error) != kCk2KeybindResult_Ok) return false;
    *out = chord;
    return true;
}

void GuiNameMap::Build(const Core& core) {
    byName.clear();
    for (std::size_t i = 0; i < core.ActionCount(); ++i) {
        const ActionRecord& action = core.ActionAt(i);
        if (action.kind != kCk2KeybindKind_Gui) continue;
        if (action.property != "shortcut" && action.property != "priority_shortcut") continue;
        const std::string suffix = "." + action.property;
        std::string element = action.id;
        if (element.size() > suffix.size() &&
            element.compare(element.size() - suffix.size(), suffix.size(), suffix) == 0) {
            element.erase(element.size() - suffix.size());
        }
        for (char& c : element) {
            if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        }
        Entry& entry = byName[element];
        if (action.property == "shortcut") {
            entry.shortcut = static_cast<int>(i);
        } else {
            entry.priority = static_cast<int>(i);
        }
    }
}

bool GuiNameMap::Contains(const char* elementName) const {
    if (elementName == nullptr || elementName[0] == '\0') return false;
    return byName.find(LowerAscii(elementName)) != byName.end();
}

int GuiNameMap::Find(const char* elementName, const char* property) const {
    if (elementName == nullptr || elementName[0] == '\0' || property == nullptr) return -1;
    const auto it = byName.find(LowerAscii(elementName));
    if (it == byName.end()) return -1;
    if (std::strcmp(property, "shortcut") == 0) return it->second.shortcut;
    if (std::strcmp(property, "priority_shortcut") == 0) return it->second.priority;
    return -1;
}

MatcherMode DecideMatcherMode(bool carrierActive, bool eventIsKey, bool tableControl,
                              bool menuOpen) {
    if (menuOpen && (carrierActive || eventIsKey)) return MatcherMode::kSuppress;
    if (!carrierActive) {
        return (eventIsKey && tableControl) ? MatcherMode::kSuppress
                                            : MatcherMode::kPassOriginal;
    }
    if (!tableControl) return MatcherMode::kSuppress;
    return MatcherMode::kCarrier;
}

MatcherDecision DecideCarrierMatch(const Core& core, const GuiNameMap& names,
                                   const char* elementName, const KeyDescriptor& plain,
                                   const KeyDescriptor& priority, const KeyChord& pending,
                                   bool priorityPass, bool checkbox, CharToScancodeFn charMap) {
    (void)checkbox;
    MatcherDecision decision;
    if (elementName == nullptr || elementName[0] == '\0' || pending.IsEmpty()) return decision;
    if (!names.Contains(elementName)) return decision;
    const auto tryDescriptor = [&](const KeyDescriptor& descriptor,
                                   const char* property) -> bool {
        if (descriptor.code == 0) return false;
        const int index = names.Find(elementName, property);
        if (index < 0) return false;
        KeyChord required{};
        if (!ComputeRequiredChord(core, index, descriptor, charMap, &required)) return false;
        if (required != pending) return false;
        decision.match = true;
        decision.synthetic = descriptor;
        decision.actionIndex = index;
        return true;
    };
    if (priorityPass) {
        tryDescriptor(priority, "priority_shortcut");
        return decision;
    }
    if (tryDescriptor(plain, "shortcut")) return decision;
    tryDescriptor(priority, "priority_shortcut");
    return decision;
}

bool EngineActionChord(const Core& core, int actionIndex, KeyChord* out) {
    if (actionIndex < 0 || out == nullptr) return false;
    const ActionRecord& action = core.ActionAt(static_cast<std::size_t>(actionIndex));
    if (action.hasOverride) {
        if (action.overrideChord.IsEmpty()) return false;
        *out = action.overrideChord;
        return true;
    }
    if (action.defaultChord.empty()) return false;
    const ParseResult parsed = ParseChord(action.defaultChord);
    if (parsed.result != kCk2KeybindResult_Ok || parsed.chord.IsEmpty()) return false;
    *out = parsed.chord;
    return true;
}

void InputFrontEnd::Reset(Core* core) {
    core_ = core;
    std::memset(consumedKeys_, 0, sizeof(consumedKeys_));
    lastKeyDownScancode_ = 0;
    lastKeyDownClaimed_ = false;
    screenshotTap_ = false;
    mapTap_ = false;
    pendingCarriers_.clear();
    queuedCarrierKeyDowns_ = 0;
    staleCarrierDrops_ = 0;
    activeCarrier_ = false;
    activeCarrierChord_ = KeyChord{};
    for (int d = 0; d < kPanDirections; ++d) {
        panActive_[d] = false;
        panBase_[d] = 0;
    }
    syntheticHolds_.clear();
    counters_ = FrontEndCounters{};
    loggedLines_.clear();
}

void InputFrontEnd::LogOnce(const std::string& line, std::uint32_t level) {
    if (loggedLines_.size() >= 512) return;
    if (!loggedLines_.insert(">" + line).second) return;
    Log(level, "%s", line.c_str());
}

void InputFrontEnd::LogActionLine(const std::string& line, std::uint32_t level) {
    LogOnce(line, level);
}

EventOutcome InputFrontEnd::ProcessEvent(const RawKeyEvent& event) {
    EventOutcome out;
    Core* core = core_;
    if (core == nullptr) return out;

    if (event.kind == RawEventKind::KeyDown) {
        ++counters_.keyDown;
        const std::uint32_t sc = event.scancode;
        // Modifier-only keydowns never compose a chord: a lone modifier during
        // capture stays armed and outside capture they pass through untouched.
        if (IsModifierScancode(sc)) {
            if (core->Capturing() || core->MenuOpen()) {
                out.swallow = true;
                ++counters_.swallowed;
                if (core->MenuOpen()) ++counters_.menuSwallowed;
                if (sc < kSdlScancodeCount) consumedKeys_[sc] = true;
            }
            return out;
        }
        if (sc >= kSdlScancodeCount) return out;
        const KeyChord chord{sc, FoldSdlModifiers(event.mod)};
        const bool wasClaimed = consumedKeys_[sc];
        std::string error;
        const DispatchOutcome dispatched = core->DispatchKeyDown(chord, event.repeat, &error);
        out.primary = dispatched.primary;

        const std::string chordText = FormatChord(chord);
        bool swallow = dispatched.consumed;
        if (!swallow && dispatched.toggleUnconsumed && core->MenuOpen()) swallow = true;
        if (wasClaimed && event.repeat) swallow = true;

        if (swallow) {
            // Arrow scancodes are the engine camera's own pan input. A GUI claim on
            // LEFT/RIGHT (ledger prev/next) still pushes its carrier, but the raw key
            // must keep flowing to the engine and stay visible in the state view.
            const bool arrowPassThrough =
                IsPanArrowScancode(sc) && dispatched.primary == DispatchPrimary::Gui;
            if (!arrowPassThrough) {
                out.swallow = true;
                consumedKeys_[sc] = true;
                ++counters_.swallowed;
                if (dispatched.swallowed) ++counters_.menuSwallowed;
            }
            lastKeyDownScancode_ = sc;
            lastKeyDownClaimed_ = true;
            if (dispatched.captureHandled) {
                ++counters_.capture;
                if (!event.repeat) {
                    Log(kLogInfo, "keybind: capture key '%s' result %u",
                        chordText.empty() ? "?" : chordText.c_str(),
                        dispatched.captureResult);
                }
            }
            if (event.repeat) {
                ++counters_.repeatIgnored;
            } else {
                if (dispatched.toggle && !dispatched.toggleUnconsumed) {
                    ++counters_.toggle;
                    Log(kLogInfo, "keybind: toggle chord '%s' pressed", chordText.c_str());
                }
                ++counters_.claimed;
                if (dispatched.needsCarrier && !dispatched.guiActionIds.empty()) {
                    out.pushCarrier = true;
                    out.carrierChord = chord;
                    ++counters_.gui;
                    ++counters_.carriers;
                    for (const std::string& id : dispatched.guiActionIds) {
                        LogActionLine("keybind: action '" + chordText + "' -> " + id +
                                      " (gui carrier)");
                    }
                }
                for (const std::string& id : dispatched.engineActionIds) {
                    if (id == "engine.screenshot") {
                        screenshotTap_ = true;
                        ++counters_.engineTaps;
                        LogActionLine("keybind: action '" + chordText + "' -> " + id +
                                      " (engine tap)");
                    } else if (id == "engine.map_export") {
                        mapTap_ = true;
                        ++counters_.engineTaps;
                        LogActionLine("keybind: action '" + chordText + "' -> " + id +
                                      " (engine tap)");
                    } else {
                        LogActionLine("keybind: action '" + chordText + "' -> " + id +
                                      " (engine hold)");
                    }
                }
                for (const std::string& id : dispatched.customActionIds) {
                    ++counters_.custom;
                    LogActionLine("keybind: action '" + chordText + "' -> " + id + " (custom)");
                }
            }
        } else {
            lastKeyDownScancode_ = sc;
            lastKeyDownClaimed_ = false;
        }
        return out;
    }

    if (event.kind == RawEventKind::KeyUp) {
        ++counters_.keyUp;
        const std::uint32_t sc = event.scancode;
        bool wasConsumed = false;
        if (sc < kSdlScancodeCount) {
            wasConsumed = consumedKeys_[sc];
            consumedKeys_[sc] = false;
        }
        if (core->MenuOpen() || core->Capturing() || wasConsumed) {
            out.swallow = true;
            ++counters_.swallowed;
            if (core->MenuOpen() && !core->Capturing()) ++counters_.menuSwallowed;
        }
        if (lastKeyDownScancode_ == sc) lastKeyDownClaimed_ = false;
        return out;
    }

    ++counters_.text;
    bool swallow = false;
    if (core->MenuOpen() || core->Capturing()) {
        swallow = true;
        if (event.kind == RawEventKind::TextInput || event.kind == RawEventKind::TextEditing) {
            ++counters_.textSwallowed;
        }
        if (core->MenuOpen()) ++counters_.menuSwallowed;
    } else if (lastKeyDownClaimed_ && lastKeyDownScancode_ < kSdlScancodeCount &&
               consumedKeys_[lastKeyDownScancode_]) {
        swallow = true;
        ++counters_.textSwallowed;
    }
    if (swallow) {
        out.swallow = true;
        ++counters_.swallowed;
    }
    return out;
}

PanPlan InputFrontEnd::PlanPan(const std::uint8_t* realKeys, bool menuOpen) {
    PanPlan plan;
    const std::uint8_t mods = FoldStateModifiers(realKeys);
    for (int d = 0; d < kPanDirections; ++d) {
        bool down = false;
        std::uint32_t base = 0;
        if (core_ != nullptr && !menuOpen && realKeys != nullptr) {
            const int index = core_->FindAction(kPanActionIds[d]);
            KeyChord chord{};
            if (index >= 0 && EngineActionChord(*core_, index, &chord) &&
                chord.scancode < kSdlScancodeCount) {
                base = chord.scancode;
                down = realKeys[chord.scancode] != 0 && mods == chord.modifiers;
            }
        }
        if (base != 0) panBase_[d] = base;
        if (down && !panActive_[d]) {
            panActive_[d] = true;
            plan.events[plan.count++] = PanEvent{true, d};
            ++counters_.panDown;
            LogOnce(std::string("keybind: pan ") + kPanActionIds[d] + " held -> arrow " +
                    std::to_string(kArrowScancode[d]));
        } else if (!down && panActive_[d]) {
            panActive_[d] = false;
            plan.events[plan.count++] = PanEvent{false, d};
            ++counters_.panUp;
            LogOnce(std::string("keybind: pan ") + kPanActionIds[d] + " released -> arrow " +
                    std::to_string(kArrowScancode[d]));
        }
    }
    return plan;
}

void InputFrontEnd::BuildView(const std::uint8_t* realKeys, bool menuOpen,
                              std::uint8_t* outView) const {
    if (outView == nullptr) return;
    if (menuOpen) {
        std::memset(outView, 0, kSdlScancodeCount);
        return;
    }
    if (realKeys != nullptr) {
        std::memcpy(outView, realKeys, kSdlScancodeCount);
    } else {
        std::memset(outView, 0, kSdlScancodeCount);
    }
    for (std::size_t i = 0; i < kSdlScancodeCount; ++i) {
        if (consumedKeys_[i]) outView[i] = 0;
    }
    for (const SyntheticHold& hold : syntheticHolds_) {
        if (hold.scancode >= kSdlScancodeCount) continue;
        // A claimed synthetic key stays hidden exactly like a claimed real key.
        if (!consumedKeys_[hold.scancode]) outView[hold.scancode] = 1;
    }
    const std::uint8_t syntheticMods = SyntheticModifiers();
    if ((syntheticMods & kModCtrl) != 0) outView[224] = 1;
    if ((syntheticMods & kModShift) != 0) outView[225] = 1;
    if ((syntheticMods & kModAlt) != 0) outView[226] = 1;
    if ((syntheticMods & kModGui) != 0) outView[227] = 1;
    for (int d = 0; d < kPanDirections; ++d) {
        if (!panActive_[d]) continue;
        if (panBase_[d] < kSdlScancodeCount) outView[panBase_[d]] = 0;
        outView[kArrowScancode[d]] = 1;
    }
}

void InputFrontEnd::MergeSyntheticState(const std::uint8_t* realKeys,
                                        std::uint8_t* outState) const {
    if (outState == nullptr) return;
    if (realKeys != nullptr) {
        std::memcpy(outState, realKeys, kSdlScancodeCount);
    } else {
        std::memset(outState, 0, kSdlScancodeCount);
    }
    for (const SyntheticHold& hold : syntheticHolds_) {
        if (hold.scancode < kSdlScancodeCount) outState[hold.scancode] = 1;
    }
    const std::uint8_t syntheticMods = SyntheticModifiers();
    if ((syntheticMods & kModCtrl) != 0) outState[224] = 1;
    if ((syntheticMods & kModShift) != 0) outState[225] = 1;
    if ((syntheticMods & kModAlt) != 0) outState[226] = 1;
    if ((syntheticMods & kModGui) != 0) outState[227] = 1;
}

bool InputFrontEnd::SyntheticKeyDown(std::uint32_t scancode, std::uint8_t modifiers, bool tap) {
    if (scancode == 0 || scancode >= kSdlScancodeCount) return false;
    for (SyntheticHold& hold : syntheticHolds_) {
        if (hold.scancode != scancode) continue;
        hold.modifiers = modifiers;
        hold.tap = tap;
        hold.ticksLeft = tap ? kSyntheticTapTicks : 0;
        return true;
    }
    if (syntheticHolds_.size() >= kMaxSyntheticHolds) return false;
    SyntheticHold hold;
    hold.scancode = scancode;
    hold.modifiers = modifiers;
    hold.tap = tap;
    hold.ticksLeft = tap ? kSyntheticTapTicks : 0;
    syntheticHolds_.push_back(hold);
    return true;
}

bool InputFrontEnd::SyntheticKeyUp(std::uint32_t scancode, std::uint8_t* modifiersOut) {
    for (std::size_t i = 0; i < syntheticHolds_.size(); ++i) {
        if (syntheticHolds_[i].scancode != scancode) continue;
        if (modifiersOut != nullptr) *modifiersOut = syntheticHolds_[i].modifiers;
        syntheticHolds_.erase(syntheticHolds_.begin() + static_cast<std::ptrdiff_t>(i));
        return true;
    }
    return false;
}

void InputFrontEnd::AdvanceSyntheticTick(std::vector<SyntheticRelease>* releases) {
    if (releases != nullptr) releases->clear();
    for (std::size_t i = 0; i < syntheticHolds_.size();) {
        SyntheticHold& hold = syntheticHolds_[i];
        if (!hold.tap) {
            ++i;
            continue;
        }
        if (hold.ticksLeft > 1) {
            --hold.ticksLeft;
            ++i;
            continue;
        }
        if (releases != nullptr) {
            SyntheticRelease release;
            release.scancode = hold.scancode;
            release.modifiers = hold.modifiers;
            releases->push_back(release);
        }
        syntheticHolds_.erase(syntheticHolds_.begin() + static_cast<std::ptrdiff_t>(i));
    }
}

bool InputFrontEnd::IsSyntheticHeld(std::uint32_t scancode) const {
    for (const SyntheticHold& hold : syntheticHolds_) {
        if (hold.scancode == scancode) return true;
    }
    return false;
}

bool InputFrontEnd::SyntheticHoldModifiers(std::uint32_t scancode,
                                           std::uint8_t* modifiersOut) const {
    for (const SyntheticHold& hold : syntheticHolds_) {
        if (hold.scancode != scancode) continue;
        if (modifiersOut != nullptr) *modifiersOut = hold.modifiers;
        return true;
    }
    return false;
}

std::uint8_t InputFrontEnd::SyntheticModifiers() const {
    std::uint8_t bits = 0;
    for (const SyntheticHold& hold : syntheticHolds_) bits |= hold.modifiers;
    return bits;
}

void InputFrontEnd::OnMenuOpenChanged(bool open) {
    if (core_ == nullptr) return;
    if (!open) {
        if (core_->Capturing()) core_->CancelCapture();
        return;
    }
    // Chords whose carrier events were already queued must not fire after the
    // menu opens; keep queuedCarrierKeyDowns_ so 22702 still drops those events
    // as stale carrier F12 presses instead of leaking them to non-table controls.
    pendingCarriers_.clear();
    activeCarrier_ = false;
    activeCarrierChord_ = KeyChord{};
}

void InputFrontEnd::QueueCarrier(const KeyChord& chord) { pendingCarriers_.push_back(chord); }

void InputFrontEnd::OnInjectedCarrierPolled() {
    if (queuedCarrierKeyDowns_ < 64) ++queuedCarrierKeyDowns_;
}

CarrierDispatch InputFrontEnd::BeginDispatch(bool looksLikeCarrier) {
    activeCarrier_ = false;
    activeCarrierChord_ = KeyChord{};
    if (!looksLikeCarrier) return CarrierDispatch::kNormal;
    if (queuedCarrierKeyDowns_ > 0) {
        --queuedCarrierKeyDowns_;
        if (pendingCarriers_.empty()) {
            ++counters_.carrierStaleDrops;
            return CarrierDispatch::kCarrierStale;
        }
        activeCarrierChord_ = pendingCarriers_.front();
        pendingCarriers_.pop_front();
        activeCarrier_ = true;
        ++counters_.carrierDispatches;
        return CarrierDispatch::kCarrierWithChord;
    }
    if (staleCarrierDrops_ > 0) {
        --staleCarrierDrops_;
        ++counters_.carrierStaleDrops;
        return CarrierDispatch::kCarrierStale;
    }
    return CarrierDispatch::kNormal;
}

void InputFrontEnd::EndDispatch() {
    activeCarrier_ = false;
    activeCarrierChord_ = KeyChord{};
}

void InputFrontEnd::ExpireStaleCarriers() {
    if (queuedCarrierKeyDowns_ > 0) {
        staleCarrierDrops_ += queuedCarrierKeyDowns_;
        if (staleCarrierDrops_ > 64) staleCarrierDrops_ = 64;
        queuedCarrierKeyDowns_ = 0;
    }
    pendingCarriers_.clear();
    activeCarrier_ = false;
    activeCarrierChord_ = KeyChord{};
}

void InputFrontEnd::DropQueuedCarrierBack() {
    if (!pendingCarriers_.empty()) pendingCarriers_.pop_back();
}

bool InputFrontEnd::IsKeyHidden(std::uint32_t scancode) const {
    return scancode < kSdlScancodeCount && consumedKeys_[scancode];
}

bool InputFrontEnd::PanActive(int direction) const {
    return direction >= 0 && direction < kPanDirections && panActive_[direction];
}

bool InputFrontEnd::ConsumeScreenshotTap() {
    const bool value = screenshotTap_;
    screenshotTap_ = false;
    return value;
}

bool InputFrontEnd::ConsumeMapExportTap() {
    const bool value = mapTap_;
    mapTap_ = false;
    return value;
}

}  // namespace ck2keybind
