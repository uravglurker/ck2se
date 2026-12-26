#include "ck2keybind_core.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdarg>
#include <cstdio>
#include <cstring>

#include <nlohmann/json.hpp>

namespace ck2keybind {
namespace {

std::atomic<LogSink> g_logSink{nullptr};

struct KeyNameEntry {
    const char* name;
    std::uint32_t scancode;
};

const KeyNameEntry kSupportedKeys[] = {
    {"A", 4},     {"B", 5},     {"C", 6},     {"D", 7},     {"E", 8},     {"F", 9},
    {"G", 10},    {"H", 11},    {"I", 12},    {"J", 13},    {"K", 14},    {"L", 15},
    {"M", 16},    {"N", 17},    {"O", 18},    {"P", 19},    {"Q", 20},    {"R", 21},
    {"S", 22},    {"T", 23},    {"U", 24},    {"V", 25},    {"W", 26},    {"X", 27},
    {"Y", 28},    {"Z", 29},    {"1", 30},    {"2", 31},    {"3", 32},    {"4", 33},
    {"5", 34},    {"6", 35},    {"7", 36},    {"8", 37},    {"9", 38},    {"0", 39},
    {"ENTER", 40}, {"ESCAPE", 41}, {"BACKSPACE", 42}, {"TAB", 43}, {"SPACE", 44},
    {"MINUS", 45}, {"EQUALS", 46}, {"LEFT_BRACKET", 47}, {"RIGHT_BRACKET", 48},
    {"BACKSLASH", 49}, {"SEMICOLON", 51}, {"APOSTROPHE", 52}, {"GRAVE", 53},
    {"COMMA", 54}, {"PERIOD", 55}, {"SLASH", 56},
    {"F1", 58},   {"F2", 59},   {"F3", 60},   {"F4", 61},   {"F5", 62},   {"F6", 63},
    {"F7", 64},   {"F8", 65},   {"F9", 66},   {"F10", 67},  {"F11", 68},  {"F12", 69},
    {"INSERT", 73}, {"HOME", 74}, {"PAGE_UP", 75}, {"DEL", 76}, {"END", 77},
    {"PAGE_DOWN", 78}, {"RIGHT", 79}, {"LEFT", 80}, {"DOWN", 81}, {"UP", 82},
    {"KP_ENTER", 88},
};

// Scancodes SDL defines but the chord vocabulary refuses; named so the validation
// error can say which physical key was pressed.
const KeyNameEntry kUnsupportedKeys[] = {
    {"CAPSLOCK", 57}, {"PRINTSCREEN", 70}, {"SCROLLLOCK", 71}, {"PAUSE", 72},
    {"NUMLOCKCLEAR", 83}, {"KP_DIVIDE", 84}, {"KP_MULTIPLY", 85}, {"KP_MINUS", 86},
    {"KP_PLUS", 87}, {"KP_1", 89}, {"KP_2", 90}, {"KP_3", 91}, {"KP_4", 92},
    {"KP_5", 93}, {"KP_6", 94}, {"KP_7", 95}, {"KP_8", 96}, {"KP_9", 97},
    {"KP_0", 98}, {"KP_PERIOD", 99}, {"APPLICATION", 101}, {"POWER", 102},
    {"KP_EQUALS", 103}, {"EXECUTE", 116}, {"HELP", 117}, {"MENU", 118},
    {"SELECT", 119}, {"STOP", 120}, {"AGAIN", 121}, {"UNDO", 122}, {"CUT", 123},
    {"COPY", 124}, {"PASTE", 125}, {"FIND", 126}, {"MUTE", 127}, {"VOLUMEUP", 128},
    {"VOLUMEDOWN", 129}, {"KP_COMMA", 133}, {"KP_EQUALSAS400", 134},
    {"ALTERASE", 153}, {"SYSREQ", 154}, {"CANCEL", 155}, {"CLEAR", 156},
    {"PRIOR", 157}, {"RETURN2", 158}, {"SEPARATOR", 159}, {"OUT", 160},
    {"OPER", 161}, {"CLEARAGAIN", 162}, {"CRSEL", 163}, {"EXSEL", 164},
    {"KP_00", 176}, {"KP_000", 177}, {"THOUSANDSSEPARATOR", 178},
    {"DECIMALSEPARATOR", 179}, {"CURRENCYUNIT", 180}, {"CURRENCYSUBUNIT", 181},
    {"KP_LEFTPAREN", 182}, {"KP_RIGHTPAREN", 183}, {"KP_LEFTBRACE", 184},
    {"KP_RIGHTBRACE", 185}, {"KP_TAB", 186}, {"KP_BACKSPACE", 187}, {"KP_A", 188},
    {"KP_B", 189}, {"KP_C", 190}, {"KP_D", 191}, {"KP_E", 192}, {"KP_F", 193},
    {"KP_XOR", 194}, {"KP_POWER", 195}, {"KP_PERCENT", 196}, {"KP_LESS", 197},
    {"KP_GREATER", 198}, {"KP_AMPERSAND", 199}, {"KP_DBLAMPERSAND", 200},
    {"KP_VERTICALBAR", 201}, {"KP_DBLVERTICALBAR", 202}, {"KP_COLON", 203},
    {"KP_HASH", 204}, {"KP_SPACE", 205}, {"KP_AT", 206}, {"KP_EXCLAM", 207},
    {"KP_MEMSTORE", 208}, {"KP_MEMRECALL", 209}, {"KP_MEMCLEAR", 210},
    {"KP_MEMADD", 211}, {"KP_MEMSUBTRACT", 212}, {"KP_MEMMULTIPLY", 213},
    {"KP_MEMDIVIDE", 214}, {"KP_PLUSMINUS", 215}, {"KP_CLEAR", 216},
    {"KP_CLEARENTRY", 217}, {"KP_BINARY", 218}, {"KP_OCTAL", 219},
    {"KP_DECIMAL", 220}, {"KP_HEXADECIMAL", 221},
};

bool EqualsIgnoreCase(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        const unsigned char ca = static_cast<unsigned char>(a[i]);
        const unsigned char cb = static_cast<unsigned char>(b[i]);
        if (std::tolower(ca) != std::tolower(cb)) return false;
    }
    return true;
}

bool HasLowerAscii(const std::string& text) {
    for (char c : text) {
        if (c >= 'a' && c <= 'z') return true;
    }
    return false;
}

std::string UpperAscii(const std::string& text) {
    std::string out = text;
    for (char& c : out) {
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    }
    return out;
}

bool IsLowerAlnumUnderscore(const std::string& text) {
    for (char c : text) {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
        if (!ok) return false;
    }
    return true;
}

std::string ReservedToggleError(const std::string& toggle) {
    return "reserved: '" + toggle + "' is the menu toggle";
}

KeyChord EscapeChord() {
    KeyChord chord{};
    chord.scancode = 41;
    chord.modifiers = 0;
    return chord;
}

void CopyCString(char* destination, std::size_t capacity, const std::string& source) {
    if (destination == nullptr || capacity == 0) return;
    std::memset(destination, 0, capacity);
    const std::size_t length = std::min(source.size(), capacity - 1);
    if (length > 0) std::memcpy(destination, source.data(), length);
}

}  // namespace

void SetLogSink(LogSink sink) { g_logSink.store(sink, std::memory_order_release); }

void Log(std::uint32_t level, const char* format, ...) {
    const LogSink sink = g_logSink.load(std::memory_order_acquire);
    if (sink == nullptr) return;
    char buffer[2048];
    va_list args;
    va_start(args, format);
    const int written = std::vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    if (written < 0) return;
    buffer[sizeof(buffer) - 1] = '\0';
    sink(level, buffer);
}

const char* KeyNameForScancode(std::uint32_t scancode) {
    for (const auto& entry : kSupportedKeys) {
        if (entry.scancode == scancode) return entry.name;
    }
    for (const auto& entry : kUnsupportedKeys) {
        if (entry.scancode == scancode) return entry.name;
    }
    return nullptr;
}

bool ScancodeForKeyName(const std::string& name, std::uint32_t* out) {
    for (const auto& entry : kSupportedKeys) {
        if (name == entry.name) {
            if (out != nullptr) *out = entry.scancode;
            return true;
        }
    }
    return false;
}

std::string FormatChord(const KeyChord& chord) {
    if (chord.IsEmpty()) return std::string();
    if ((chord.modifiers & kModGui) != 0) return std::string();
    const char* keyName = KeyNameForScancode(chord.scancode);
    if (keyName == nullptr) return std::string();
    std::string out;
    if ((chord.modifiers & kModCtrl) != 0) out += "CTRL+";
    if ((chord.modifiers & kModAlt) != 0) out += "ALT+";
    if ((chord.modifiers & kModShift) != 0) out += "SHIFT+";
    out += keyName;
    return out;
}

std::uint32_t ValidateChord(const KeyChord& chord, std::string* error) {
    if (error != nullptr) error->clear();
    if (chord.IsEmpty()) return kCk2KeybindResult_Ok;
    const std::uint8_t known = kModCtrl | kModAlt | kModShift | kModGui;
    if ((chord.modifiers & static_cast<std::uint8_t>(~known)) != 0) {
        if (error != nullptr) *error = "invalid chord: unknown modifier";
        return kCk2KeybindResult_InvalidChord;
    }
    if ((chord.modifiers & kModGui) != 0) {
        if (error != nullptr) *error = "invalid chord: the Windows key cannot be used";
        return kCk2KeybindResult_InvalidChord;
    }
    if (chord.scancode == 0) {
        if (error != nullptr) *error = "invalid chord: a key is required after the modifiers";
        return kCk2KeybindResult_InvalidChord;
    }
    if (KeyNameForScancode(chord.scancode) == nullptr) {
        if (error != nullptr) *error = "invalid chord: key '<scancode " +
                                       std::to_string(chord.scancode) +
                                       ">' is not supported in a chord";
        return kCk2KeybindResult_InvalidChord;
    }
    std::uint32_t supported = 0;
    if (!ScancodeForKeyName(KeyNameForScancode(chord.scancode), &supported) ||
        supported != chord.scancode) {
        const char* label = KeyNameForScancode(chord.scancode);
        if (error != nullptr) *error = std::string("invalid chord: key '") +
                                       (label != nullptr ? label : "?") +
                                       "' is not supported in a chord";
        return kCk2KeybindResult_InvalidChord;
    }
    return kCk2KeybindResult_Ok;
}

ParseResult ParseChord(const std::string& text) {
    ParseResult result;
    if (text.size() > kMaxChordBytes) {
        result.result = kCk2KeybindResult_InvalidChord;
        result.error = "invalid chord: too long (max 48 bytes)";
        return result;
    }
    if (text.empty()) {
        result.result = kCk2KeybindResult_Ok;
        return result;
    }

    std::vector<std::string> tokens;
    std::size_t start = 0;
    while (true) {
        const std::size_t plus = text.find('+', start);
        if (plus == std::string::npos) {
            tokens.push_back(text.substr(start));
            break;
        }
        tokens.push_back(text.substr(start, plus - start));
        start = plus + 1;
    }

    std::uint8_t modifiers = 0;
    int lastOrder = -1;
    for (std::size_t i = 0; i + 1 < tokens.size(); ++i) {
        const std::string& token = tokens[i];
        int index = -1;
        std::uint8_t bit = 0;
        if (token == "CTRL") {
            index = 0;
            bit = kModCtrl;
        } else if (token == "ALT") {
            index = 1;
            bit = kModAlt;
        } else if (token == "SHIFT") {
            index = 2;
            bit = kModShift;
        } else {
            result.result = kCk2KeybindResult_InvalidChord;
            result.error = "invalid chord: unknown modifier '" + token + "'";
            return result;
        }
        if ((modifiers & bit) != 0) {
            result.result = kCk2KeybindResult_InvalidChord;
            result.error = "invalid chord: modifier '" + token + "' repeated";
            return result;
        }
        if (index < lastOrder) {
            result.result = kCk2KeybindResult_InvalidChord;
            result.error = "invalid chord: expected order CTRL+ALT+SHIFT+KEY";
            return result;
        }
        lastOrder = index;
        modifiers |= bit;
    }

    const std::string& key = tokens.back();
    if (key.empty()) {
        result.result = kCk2KeybindResult_InvalidChord;
        result.error = "invalid chord: a key is required after the modifiers";
        return result;
    }
    std::uint32_t scancode = 0;
    if (!ScancodeForKeyName(key, &scancode)) {
        result.result = kCk2KeybindResult_InvalidChord;
        if (HasLowerAscii(key)) {
            const std::string upper = UpperAscii(key);
            std::uint32_t ignored = 0;
            if (ScancodeForKeyName(upper, &ignored)) {
                result.error = "invalid chord: unknown key '" + key +
                               "' (key names are uppercase; SHIFT+V is a chord)";
                return result;
            }
        }
        result.error = "invalid chord: unknown key '" + key + "'";
        return result;
    }

    result.result = kCk2KeybindResult_Ok;
    result.chord.scancode = scancode;
    result.chord.modifiers = modifiers;
    result.canonical = FormatChord(result.chord);
    return result;
}

Core::Core() {
    actions_.reserve(action_table::kActionCount + kMaxCustomActions);
    for (int i = 0; i < action_table::kActionCount; ++i) {
        const action_table::Action& source = action_table::kActions[i];
        ActionRecord record;
        record.id = source.id;
        record.group = source.group;
        record.label = source.label;
        record.defaultChord = source.defaultChord;
        record.property = source.property;
        record.source = source.source;
        record.kind = static_cast<std::uint32_t>(source.kind);
        record.divergent = source.divergent;
        record.declarationCount = source.declarationCount;
        record.firstDeclaration = source.firstDeclaration;
        record.groupPathCount = source.groupPathCount;
        record.firstGroupPath = source.firstGroupPath;
        actions_.push_back(record);
    }
    const ParseResult toggle = ParseChord(kDefaultToggleChord);
    toggleChord_ = toggle.chord;
    toggleChordText_ = toggle.canonical;
}

int Core::FindAction(const std::string& id) const {
    for (std::size_t i = 0; i < actions_.size(); ++i) {
        if (EqualsIgnoreCase(actions_[i].id, id)) return static_cast<int>(i);
    }
    return -1;
}

std::string Core::CurrentChordString(std::size_t index) const {
    if (index >= actions_.size()) return std::string();
    const ActionRecord& action = actions_[index];
    return action.hasOverride ? action.overrideChordText : action.defaultChord;
}

std::size_t Core::DeclarationCount(std::size_t actionIndex) const {
    if (actionIndex >= actions_.size()) return 0;
    return actions_[actionIndex].declarationCount;
}

const action_table::Declaration& Core::DeclarationAt(std::size_t actionIndex,
                                                      std::size_t declarationIndex) const {
    static const action_table::Declaration kEmpty{"", "", "", "", "", "", "", "", 0, false};
    if (actionIndex >= actions_.size()) return kEmpty;
    const ActionRecord& action = actions_[actionIndex];
    if (declarationIndex >= action.declarationCount) return kEmpty;
    return action_table::kDeclarations[action.firstDeclaration + declarationIndex];
}

std::string Core::EffectiveDeclarationChordString(std::size_t actionIndex,
                                                  std::size_t declarationIndex) const {
    if (actionIndex >= actions_.size()) return std::string();
    const ActionRecord& action = actions_[actionIndex];
    if (action.hasOverride) return action.overrideChordText;
    if (declarationIndex >= action.declarationCount) return std::string();
    const action_table::Declaration& declaration =
        action_table::kDeclarations[action.firstDeclaration + declarationIndex];
    return declaration.chord;
}

std::vector<std::string> Core::GroupPaths(std::size_t actionIndex) const {
    std::vector<std::string> paths;
    if (actionIndex >= actions_.size()) return paths;
    const ActionRecord& action = actions_[actionIndex];
    if (action.kind == kCk2KeybindKind_Mod) {
        paths.push_back(action.group);
        return paths;
    }
    for (std::uint16_t i = 0; i < action.groupPathCount; ++i) {
        paths.push_back(action_table::kGroupPaths[action.firstGroupPath + i].path);
    }
    return paths;
}

std::vector<ConflictGroup> Core::Conflicts() const {
    std::map<std::string, std::vector<std::string>> byChord;
    for (std::size_t i = 0; i < actions_.size(); ++i) {
        const std::string chord = CurrentChordString(i);
        if (chord.empty()) continue;
        byChord[chord].push_back(actions_[i].id);
    }
    std::vector<ConflictGroup> groups;
    for (const auto& entry : byChord) {
        if (entry.second.size() < 2) continue;
        ConflictGroup group;
        group.chord = entry.first;
        group.actionIds = entry.second;
        groups.push_back(group);
    }
    return groups;
}

void Core::FillActionInfo(std::size_t index, Ck2KeybindActionInfo* out) const {
    if (out == nullptr || index >= actions_.size()) return;
    const ActionRecord& action = actions_[index];
    std::memset(out, 0, sizeof(Ck2KeybindActionInfo));
    out->structSize = sizeof(Ck2KeybindActionInfo);
    out->kind = action.kind;
    CopyCString(out->id, sizeof(out->id), action.id);
    CopyCString(out->group, sizeof(out->group), action.group);
    CopyCString(out->label, sizeof(out->label), action.label);
    CopyCString(out->defaultChord, sizeof(out->defaultChord), action.defaultChord);
    CopyCString(out->currentChord, sizeof(out->currentChord), CurrentChordString(index));
    out->isOverride = action.hasOverride ? 1 : 0;
    out->divergent = action.divergent ? 1 : 0;
    out->declarationCount = action.declarationCount;
    CopyCString(out->property, sizeof(out->property), action.property);
    CopyCString(out->source, sizeof(out->source), action.source);
}

void Core::ApplyOverride(std::size_t index, const std::string& canonical) {
    if (index >= actions_.size()) return;
    ActionRecord& action = actions_[index];
    action.hasOverride = true;
    action.overrideChordText = canonical;
    const ParseResult parsed = ParseChord(canonical);
    action.overrideChord = parsed.result == kCk2KeybindResult_Ok ? parsed.chord : KeyChord{};
    overrides_[action.id] = canonical;
}

void Core::ClearOverride(std::size_t index) {
    if (index >= actions_.size()) return;
    ActionRecord& action = actions_[index];
    action.hasOverride = false;
    action.overrideChord = KeyChord{};
    action.overrideChordText.clear();
    overrides_.erase(action.id);
}

std::uint32_t Core::SetChord(const std::string& actionId, const std::string& chord,
                             std::string* error) {
    if (error != nullptr) error->clear();
    const int index = FindAction(actionId);
    if (index < 0) {
        if (error != nullptr) *error = "unknown action '" + actionId + "'";
        return kCk2KeybindResult_NotFound;
    }
    const ParseResult parsed = ParseChord(chord);
    if (parsed.result != kCk2KeybindResult_Ok) {
        if (error != nullptr) *error = parsed.error;
        return kCk2KeybindResult_InvalidChord;
    }
    if (!parsed.chord.IsEmpty() && parsed.chord == toggleChord_) {
        if (error != nullptr) *error = ReservedToggleError(toggleChordText_);
        return kCk2KeybindResult_Reserved;
    }
    const std::size_t at = static_cast<std::size_t>(index);
    if (parsed.canonical == actions_[at].defaultChord) {
        ClearOverride(at);
    } else {
        ApplyOverride(at, parsed.canonical);
    }
    return kCk2KeybindResult_Ok;
}

std::uint32_t Core::ResetChord(const std::string& actionId, std::string* error) {
    if (error != nullptr) error->clear();
    const int index = FindAction(actionId);
    if (index < 0) {
        if (error != nullptr) *error = "unknown action '" + actionId + "'";
        return kCk2KeybindResult_NotFound;
    }
    ClearOverride(static_cast<std::size_t>(index));
    return kCk2KeybindResult_Ok;
}

std::uint32_t Core::ResetAll(std::string* error) {
    if (error != nullptr) error->clear();
    overrides_.clear();
    for (ActionRecord& action : actions_) {
        action.hasOverride = false;
        action.overrideChord = KeyChord{};
        action.overrideChordText.clear();
    }
    return kCk2KeybindResult_Ok;
}

std::string Core::SerializeConfig() const {
    nlohmann::json j;
    j["version"] = 1;
    j["toggle"] = toggleChordText_;
    nlohmann::json overrides = nlohmann::json::object();
    for (const auto& entry : overrides_) {
        overrides[entry.first] = entry.second;
    }
    j["overrides"] = overrides;
    return j.dump(2) + "\n";
}

void Core::LoadConfigText(const std::string& text, bool exists, bool oversize,
                          bool* leaveFileUntouched) {
    if (leaveFileUntouched != nullptr) *leaveFileUntouched = false;
    overrides_.clear();
    for (ActionRecord& action : actions_) {
        action.hasOverride = false;
        action.overrideChord = KeyChord{};
        action.overrideChordText.clear();
    }
    const ParseResult defaultToggle = ParseChord(kDefaultToggleChord);
    toggleChord_ = defaultToggle.chord;
    toggleChordText_ = defaultToggle.canonical;
    if (!exists) return;
    if (oversize) {
        Log(kLogWarn, "keybinds: config is larger than 64 KiB; using defaults");
        return;
    }

    std::string body = text;
    if (body.size() >= 3 && static_cast<unsigned char>(body[0]) == 0xEF &&
        static_cast<unsigned char>(body[1]) == 0xBB &&
        static_cast<unsigned char>(body[2]) == 0xBF) {
        body.erase(0, 3);
    }

    const nlohmann::json root = nlohmann::json::parse(body, nullptr, false);
    if (root.is_discarded() || !root.is_object()) {
        Log(kLogWarn, "keybinds: malformed JSON; using defaults");
        return;
    }

    bool versionWarning = false;
    if (root.contains("version")) {
        const nlohmann::json& version = root["version"];
        if (version.is_number_unsigned()) {
            const unsigned long long value = version.get<unsigned long long>();
            if (value > 1) {
                Log(kLogWarn,
                    "keybinds: config version %llu is newer than 1; using defaults and "
                    "leaving the file untouched",
                    value);
                if (leaveFileUntouched != nullptr) *leaveFileUntouched = true;
                return;
            }
            if (value < 1) versionWarning = true;
        } else if (version.is_number_integer()) {
            const long long value = version.get<long long>();
            if (value > 1) {
                Log(kLogWarn,
                    "keybinds: config version %lld is newer than 1; using defaults and "
                    "leaving the file untouched",
                    value);
                if (leaveFileUntouched != nullptr) *leaveFileUntouched = true;
                return;
            }
            if (value < 1) versionWarning = true;
        } else {
            versionWarning = true;
        }
    } else {
        versionWarning = true;
    }
    if (versionWarning) {
        Log(kLogWarn, "keybinds: missing or invalid version; treating as version 1");
    }

    if (root.contains("toggle")) {
        if (root["toggle"].is_string()) {
            const std::string raw = root["toggle"].get<std::string>();
            const ParseResult parsed = ParseChord(raw);
            if (parsed.result == kCk2KeybindResult_Ok && !parsed.chord.IsEmpty()) {
                toggleChord_ = parsed.chord;
                toggleChordText_ = parsed.canonical;
            } else {
                Log(kLogWarn, "keybinds: invalid toggle '%s'; falling back to %s", raw.c_str(),
                    kDefaultToggleChord);
            }
        } else {
            Log(kLogWarn, "keybinds: invalid toggle; falling back to %s", kDefaultToggleChord);
        }
    }

    if (!root.contains("overrides")) return;
    const nlohmann::json& overrides = root["overrides"];
    if (!overrides.is_object()) {
        Log(kLogWarn, "keybinds: overrides is not an object; ignoring");
        return;
    }

    std::vector<std::pair<std::string, std::string>> parsedOverrides;
    for (auto it = overrides.begin(); it != overrides.end(); ++it) {
        const std::string id = it.key();
        if (!it.value().is_string()) {
            Log(kLogWarn, "keybinds: dropping override '%s': value is not a string",
                id.c_str());
            continue;
        }
        const std::string raw = it.value().get<std::string>();
        const ParseResult parsed = ParseChord(raw);
        if (parsed.result != kCk2KeybindResult_Ok) {
            Log(kLogWarn, "keybinds: dropping override '%s': %s", id.c_str(),
                parsed.error.c_str());
            continue;
        }
        if (!parsed.chord.IsEmpty() && parsed.chord == toggleChord_) {
            Log(kLogWarn, "keybinds: dropping override '%s': %s", id.c_str(),
                ReservedToggleError(toggleChordText_).c_str());
            continue;
        }
        parsedOverrides.emplace_back(id, parsed.canonical);
    }

    for (const auto& entry : parsedOverrides) {
        const int index = FindAction(entry.first);
        if (index >= 0) {
            ApplyOverride(static_cast<std::size_t>(index), entry.second);
        } else {
            overrides_[entry.first] = entry.second;
            Log(kLogWarn, "keybinds: keeping override for unregistered action '%s'",
                entry.first.c_str());
        }
    }
}

bool Core::SetCallbacks(const Ck2KeybindCallbacks* callbacks) {
    if (callbacks == nullptr) return false;
    Ck2KeybindCallbacks copy{};
    const std::size_t v1Size = offsetof(Ck2KeybindCallbacks, actionTriggered);
    const std::size_t v2Size = offsetof(Ck2KeybindCallbacks, bindingsChanged);
    if (callbacks->version == 1) {
        if (callbacks->structSize < v1Size) return false;
        std::memcpy(&copy, callbacks, v1Size);
        copy.version = 1;
        copy.actionTriggered = nullptr;
        copy.bindingsChanged = nullptr;
    } else if (callbacks->version == 2) {
        if (callbacks->structSize < v2Size) return false;
        std::memcpy(&copy, callbacks, v2Size);
        copy.version = 2;
        copy.bindingsChanged = nullptr;
    } else if (callbacks->version == 3) {
        if (callbacks->structSize < sizeof(Ck2KeybindCallbacks)) return false;
        std::memcpy(&copy, callbacks, sizeof(Ck2KeybindCallbacks));
    } else {
        return false;
    }
    callbacks_ = copy;
    toggleNoCallbackLogged_ = false;
    return true;
}

bool Core::CallbacksReadyForCustom() const {
    return callbacks_.version >= 2 &&
           callbacks_.structSize >= offsetof(Ck2KeybindCallbacks, bindingsChanged) &&
           callbacks_.actionTriggered != nullptr;
}

void Core::NotifyBindingsChanged() {
    if (callbacks_.version >= 3 && callbacks_.structSize >= sizeof(Ck2KeybindCallbacks) &&
        callbacks_.bindingsChanged != nullptr) {
        callbacks_.bindingsChanged(callbacks_.user);
    }
}

std::uint8_t Core::SetMenuOpen(bool open) {
    menuOpen_ = open;
    return menuOpen_ ? 1 : 0;
}

std::uint32_t Core::BeginCapture(const std::string& actionId, std::string* error) {
    if (error != nullptr) error->clear();
    const int index = FindAction(actionId);
    if (index < 0) {
        if (error != nullptr) *error = "unknown action '" + actionId + "'";
        return kCk2KeybindResult_NotFound;
    }
    if (Capturing()) {
        if (error != nullptr) *error = "a chord capture is already active";
        return kCk2KeybindResult_CaptureBusy;
    }
    if (!menuOpen_) {
        if (error != nullptr) *error = "chord capture requires the menu to be open";
        return kCk2KeybindResult_NotAllowed;
    }
    capturingActionId_ = actions_[static_cast<std::size_t>(index)].id;
    return kCk2KeybindResult_Ok;
}

void Core::CancelCapture() {
    if (!Capturing()) return;
    const std::string id = capturingActionId_;
    capturingActionId_.clear();
    if (callbacks_.captureCompleted != nullptr) {
        callbacks_.captureCompleted(callbacks_.user, id.c_str(), "",
                                    kCk2KeybindCapture_Cancelled);
    }
}

std::uint32_t Core::CaptureChord(const KeyChord& chord, std::string* error, bool* finished) {
    if (error != nullptr) error->clear();
    if (finished != nullptr) *finished = false;
    if (!Capturing()) return kCk2KeybindResult_NotAllowed;
    const std::string id = capturingActionId_;
    if (chord == EscapeChord()) {
        capturingActionId_.clear();
        if (callbacks_.captureCompleted != nullptr) {
            callbacks_.captureCompleted(callbacks_.user, id.c_str(), "",
                                        kCk2KeybindCapture_Cancelled);
        }
        if (finished != nullptr) *finished = true;
        return kCk2KeybindResult_Ok;
    }
    std::string reason;
    std::uint32_t result = kCk2KeybindResult_InvalidChord;
    if (chord.IsEmpty()) {
        reason = "invalid chord: a key is required after the modifiers";
    } else {
        result = ValidateChord(chord, &reason);
        if (result == kCk2KeybindResult_Ok && chord == toggleChord_) {
            result = kCk2KeybindResult_Reserved;
            reason = ReservedToggleError(toggleChordText_);
        }
    }
    if (result != kCk2KeybindResult_Ok) {
        if (error != nullptr) *error = reason;
        capturingActionId_.clear();
        if (callbacks_.captureCompleted != nullptr) {
            callbacks_.captureCompleted(callbacks_.user, id.c_str(), "",
                                        kCk2KeybindCapture_Invalid);
        }
        if (finished != nullptr) *finished = true;
        return result;
    }
    const std::string canonical = FormatChord(chord);
    capturingActionId_.clear();
    if (callbacks_.captureCompleted != nullptr) {
        callbacks_.captureCompleted(callbacks_.user, id.c_str(), canonical.c_str(),
                                    kCk2KeybindCapture_Chosen);
    }
    if (finished != nullptr) *finished = true;
    return kCk2KeybindResult_Ok;
}

bool Core::ActionMatchesChord(std::size_t index, const KeyChord& chord) const {
    if (index >= actions_.size() || chord.IsEmpty()) return false;
    const ActionRecord& action = actions_[index];
    if (action.hasOverride) {
        return !action.overrideChord.IsEmpty() && action.overrideChord == chord;
    }
    if (action.kind == kCk2KeybindKind_Gui) {
        for (std::uint16_t i = 0; i < action.declarationCount; ++i) {
            const action_table::Declaration& declaration =
                action_table::kDeclarations[action.firstDeclaration + i];
            if (declaration.chord == nullptr || declaration.chord[0] == '\0') continue;
            const ParseResult parsed = ParseChord(declaration.chord);
            if (parsed.result == kCk2KeybindResult_Ok && parsed.chord == chord) return true;
        }
        return false;
    }
    if (action.defaultChord.empty()) return false;
    const ParseResult parsed = ParseChord(action.defaultChord);
    return parsed.result == kCk2KeybindResult_Ok && parsed.chord == chord;
}

DispatchOutcome Core::DispatchKeyDown(const KeyChord& chord, bool repeat, std::string* error) {
    DispatchOutcome out;
    if (error != nullptr) error->clear();
    if (chord.IsEmpty()) return out;

    if (Capturing()) {
        out.primary = DispatchPrimary::Capture;
        out.captureHandled = true;
        out.swallowed = true;
        out.consumed = true;
        if (repeat) {
            out.repeatIgnored = true;
            return out;
        }
        bool finished = false;
        const std::uint32_t result = CaptureChord(chord, error, &finished);
        if (result == kCk2KeybindResult_Ok) {
            out.captureResult = chord == EscapeChord() ? kCk2KeybindCapture_Cancelled
                                                       : kCk2KeybindCapture_Chosen;
        } else {
            out.captureResult = kCk2KeybindCapture_Invalid;
        }
        return out;
    }

    if (chord == toggleChord_) {
        out.primary = DispatchPrimary::Toggle;
        if (callbacks_.toggleRequested == nullptr) {
            out.toggleUnconsumed = true;
            if (!toggleNoCallbackLogged_) {
                Log(kLogWarn,
                    "keybind: toggle chord '%s' pressed with no toggle callback; passing "
                    "through",
                    toggleChordText_.c_str());
                toggleNoCallbackLogged_ = true;
            }
            return out;
        }
        out.toggle = true;
        out.consumed = true;
        if (repeat) {
            out.repeatIgnored = true;
            return out;
        }
        callbacks_.toggleRequested(callbacks_.user);
        return out;
    }

    if (menuOpen_) {
        out.primary = DispatchPrimary::MenuSwallowed;
        out.swallowed = true;
        out.consumed = true;
        if (repeat) out.repeatIgnored = true;
        return out;
    }

    for (std::size_t i = 0; i < actions_.size(); ++i) {
        if (!ActionMatchesChord(i, chord)) continue;
        const ActionRecord& action = actions_[i];
        if (action.kind == kCk2KeybindKind_Gui) {
            out.guiActionIds.push_back(action.id);
        } else if (action.kind == kCk2KeybindKind_Mod) {
            out.customActionIds.push_back(action.id);
        } else {
            out.engineActionIds.push_back(action.id);
        }
    }

    if (!out.engineActionIds.empty()) {
        out.primary = DispatchPrimary::Engine;
    } else if (!out.customActionIds.empty()) {
        out.primary = DispatchPrimary::Custom;
    } else if (!out.guiActionIds.empty()) {
        out.primary = DispatchPrimary::Gui;
    }

    if (repeat) {
        if (!out.engineActionIds.empty() || !out.customActionIds.empty() ||
            !out.guiActionIds.empty()) {
            out.repeatIgnored = true;
            out.consumed = true;
        }
        return out;
    }

    if (!out.engineActionIds.empty() || !out.customActionIds.empty() ||
        !out.guiActionIds.empty()) {
        out.consumed = true;
    }
    if (!out.guiActionIds.empty()) out.needsCarrier = true;
    for (const std::string& id : out.customActionIds) {
        if (callbacks_.actionTriggered != nullptr) {
            callbacks_.actionTriggered(callbacks_.user, id.c_str());
        }
    }
    return out;
}

std::string Core::FirstOwner(const std::string& id) const {
    const int index = FindAction(id);
    if (index < 0) return "unknown";
    const std::string& source = actions_[static_cast<std::size_t>(index)].source;
    return source.empty() ? "built-in" : source;
}

std::uint32_t Core::RegisterCustomAction(const std::string& id, const std::string& modId,
                                         const std::string& label,
                                         const std::string& defaultChord, std::string* error) {
    if (error != nullptr) error->clear();
    const auto refuse = [&](std::uint32_t code, const std::string& reason,
                            const std::string& message) {
        if (error != nullptr) *error = message;
        Log(kLogWarn, "keybind: custom action '%s' refused for mod '%s': %s", id.c_str(),
            modId.c_str(), reason.c_str());
        return code;
    };

    if (!CallbacksReadyForCustom()) {
        return refuse(kCk2KeybindResult_NotAllowed,
                      "custom actions require callbacks version 2 with actionTriggered",
                      "custom actions are not allowed without the dispatch callback");
    }

    const int existing = FindAction(id);
    if (existing >= 0) {
        const std::string owner = FirstOwner(id);
        return refuse(kCk2KeybindResult_Duplicate, "duplicate (first owner '" + owner + "')",
                      "duplicate action '" + id + "' (first owner '" + owner + "')");
    }

    if (id.empty() || id.size() > kMaxActionIdBytes || !IsLowerAlnumUnderscore(id)) {
        return refuse(kCk2KeybindResult_NotAllowed,
                      "action id must be lowercase [a-z0-9_] of 1..63 bytes",
                      "invalid action id (lowercase [a-z0-9_] of 1..63 bytes)");
    }
    if (modId.empty()) {
        return refuse(kCk2KeybindResult_NotAllowed, "missing mod id",
                      "invalid action id: a mod id is required");
    }
    const std::string prefix = modId + "_";
    if (id.size() <= prefix.size() || id.compare(0, prefix.size(), prefix) != 0) {
        return refuse(kCk2KeybindResult_NotAllowed,
                      "action id must start with '" + prefix + "' and name the action",
                      "action id must start with '" + prefix + "'");
    }
    if (label.size() > kMaxLabelBytes) {
        return refuse(kCk2KeybindResult_NotAllowed, "label is too long (max 95 bytes)",
                      "label is too long (max 95 bytes)");
    }

    const std::size_t customCount = actions_.size() - action_table::kActionCount;
    if (customCount >= kMaxCustomActions) {
        return refuse(kCk2KeybindResult_Full, "custom action limit reached (64)",
                      "custom action limit reached (64)");
    }

    const ParseResult parsed = ParseChord(defaultChord);
    if (parsed.result != kCk2KeybindResult_Ok) {
        return refuse(kCk2KeybindResult_InvalidChord, parsed.error, parsed.error);
    }
    if (!parsed.chord.IsEmpty() && parsed.chord == toggleChord_) {
        const std::string message = ReservedToggleError(toggleChordText_);
        return refuse(kCk2KeybindResult_Reserved, message, message);
    }

    ActionRecord record;
    record.id = id;
    record.group = modId;
    record.label = label;
    record.defaultChord = parsed.canonical;
    record.property = "custom";
    record.source = modId;
    record.kind = kCk2KeybindKind_Mod;
    record.divergent = false;
    record.declarationCount = 0;
    record.firstDeclaration = 0;
    record.groupPathCount = 1;
    record.firstGroupPath = 0;
    actions_.push_back(record);

    const std::size_t index = actions_.size() - 1;
    const auto dormant = overrides_.find(id);
    if (dormant != overrides_.end()) {
        ApplyOverride(index, dormant->second);
    }
    return kCk2KeybindResult_Ok;
}

}  // namespace ck2keybind
