// Test-only CK2KEYBIND ABI stand-in for the ck2net test host. Not shipped. It implements
// the flat C ABI in memory and exports control functions the harness uses to inspect
// recorded calls and fire native callbacks.
#include "ck2keybind_abi.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace {

bool EnvFlag(const char* name);

struct ActionRecord {
    std::string id;
    uint32_t kind = 0;
    std::string group;
    std::string label;
    std::string defaultChord;
    std::string overrideChord;
    bool hasOverride = false;
    bool divergent = false;
    uint16_t declarationCount = 0;
    std::string property;
    std::string source;

    std::string CurrentChord() const { return hasOverride ? overrideChord : defaultChord; }
};

std::mutex g_mutex;
Ck2KeybindCallbacks g_callbacks{};
bool g_callbacksSet = false;
uint32_t g_availability = EnvFlag("CK2KEYBIND_STANDIN_UNAVAILABLE")
    ? kCk2KeybindAvailability_Unavailable
    : kCk2KeybindAvailability_Available;
std::string g_lastError;
std::string g_toggleChord = "F10";
bool g_menuOpen = false;
std::string g_capturingAction;
std::vector<ActionRecord> g_actions;
std::map<std::string, std::string> g_dormantOverrides;
std::vector<std::string> g_commands;
uint32_t g_injectKeyStatus = kCk2KeybindInject_Ok;
uint32_t g_injectTextStatus = kCk2KeybindInject_Ok;
uint32_t g_injectMouseStatus = kCk2KeybindInject_Ok;

bool EnvFlag(const char* name) {
    const char* text = std::getenv(name);
    return text != nullptr && text[0] != '\0' && std::strcmp(text, "0") != 0;
}

uint32_t ConfiguredVersion() {
    const char* text = std::getenv("CK2KEYBIND_STANDIN_VERSION");
    if (text != nullptr && text[0] != '\0') {
        const int value = std::atoi(text);
        if (value > 0) return static_cast<uint32_t>(value);
    }
    return CK2KEYBIND_ABI_VERSION;
}

uint32_t ConfiguredCallbacksVersion() {
    const char* text = std::getenv("CK2KEYBIND_STANDIN_CALLBACKS_VERSION");
    if (text != nullptr && text[0] != '\0') {
        const int value = std::atoi(text);
        if (value == 1) return 1u;
        if (value == 2) return 2u;
        if (value >= 3) return 3u;
    }
    return CK2KEYBIND_CALLBACKS_VERSION;
}

void CopyCString(char* destination, size_t capacity, const std::string& value) {
    if (destination == nullptr || capacity == 0) return;
    const size_t copy = value.size() < capacity - 1 ? value.size() : capacity - 1;
    std::memcpy(destination, value.data(), copy);
    destination[copy] = '\0';
}

void RecordLocked(const std::string& command) { g_commands.push_back(command); }

bool EqualsIgnoreCase(const std::string& left, const std::string& right) {
    if (left.size() != right.size()) return false;
    for (size_t i = 0; i < left.size(); ++i) {
        char a = left[i];
        char b = right[i];
        if (a >= 'A' && a <= 'Z') a = static_cast<char>(a - 'A' + 'a');
        if (b >= 'A' && b <= 'Z') b = static_cast<char>(b - 'A' + 'a');
        if (a != b) return false;
    }
    return true;
}

bool IsLowerAlnumUnderscore(const std::string& text) {
    if (text.empty()) return false;
    for (char ch : text) {
        const bool lower = ch >= 'a' && ch <= 'z';
        const bool digit = ch >= '0' && ch <= '9';
        if (!lower && !digit && ch != '_') return false;
    }
    return true;
}

struct KeyNameEntry {
    const char* name;
    uint32_t scancode;
};

const KeyNameEntry kKeyNames[] = {
    {"A", 4},   {"B", 5},   {"C", 6},   {"D", 7},   {"E", 8},   {"F", 9},   {"G", 10},
    {"H", 11},  {"I", 12},  {"J", 13},  {"K", 14},  {"L", 15},  {"M", 16},  {"N", 17},
    {"O", 18},  {"P", 19},  {"Q", 20},  {"R", 21},  {"S", 22},  {"T", 23},  {"U", 24},
    {"V", 25},  {"W", 26},  {"X", 27},  {"Y", 28},  {"Z", 29},  {"1", 30},  {"2", 31},
    {"3", 32},  {"4", 33},  {"5", 34},  {"6", 35},  {"7", 36},  {"8", 37},  {"9", 38},
    {"0", 39},  {"ENTER", 40}, {"ESCAPE", 41}, {"BACKSPACE", 42}, {"TAB", 43},
    {"SPACE", 44}, {"MINUS", 45}, {"EQUALS", 46}, {"LEFT_BRACKET", 47},
    {"RIGHT_BRACKET", 48}, {"BACKSLASH", 49}, {"SEMICOLON", 51}, {"APOSTROPHE", 52},
    {"GRAVE", 53}, {"COMMA", 54}, {"PERIOD", 55}, {"SLASH", 56}, {"F1", 58}, {"F2", 59},
    {"F3", 60}, {"F4", 61}, {"F5", 62}, {"F6", 63}, {"F7", 64}, {"F8", 65}, {"F9", 66},
    {"F10", 67}, {"F11", 68}, {"F12", 69}, {"INSERT", 73}, {"HOME", 74}, {"PAGE_UP", 75},
    {"DEL", 76}, {"END", 77}, {"PAGE_DOWN", 78}, {"RIGHT", 79}, {"LEFT", 80}, {"DOWN", 81},
    {"UP", 82}, {"KP_ENTER", 88},
};

bool LookupKeyName(const std::string& key, uint32_t* scancode) {
    if (key.empty() || key.size() > 32) return false;
    std::string upper = key;
    for (char& ch : upper) {
        if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 'a' + 'A');
        else if (static_cast<unsigned char>(ch) >= 0x80 || ch < 0x20 || ch > 0x7e) return false;
    }
    for (const KeyNameEntry& entry : kKeyNames) {
        if (upper == entry.name) {
            if (scancode != nullptr) *scancode = entry.scancode;
            return true;
        }
    }
    return false;
}

bool IsKnownKey(const std::string& key) {
    for (const KeyNameEntry& entry : kKeyNames)
        if (key == entry.name) return true;
    return false;
}

// Minimal chord validator matching the canonical grammar and error text the host sees.
bool ValidateChord(const std::string& text, std::string* canonical, std::string* error) {
    if (canonical != nullptr) *canonical = text;
    if (text.empty()) return true;
    if (text.size() > 48) {
        if (error != nullptr) *error = "invalid chord: too long (max 48 bytes)";
        return false;
    }
    std::vector<std::string> parts;
    size_t start = 0;
    while (true) {
        const size_t plus = text.find('+', start);
        if (plus == std::string::npos) {
            parts.push_back(text.substr(start));
            break;
        }
        parts.push_back(text.substr(start, plus - start));
        start = plus + 1;
    }
    if (parts.empty() || parts.back().empty()) {
        if (error != nullptr) *error = "invalid chord: a key is required after the modifiers";
        return false;
    }
    const std::string key = parts.back();
    int lastRank = -1;
    for (size_t i = 0; i + 1 < parts.size(); ++i) {
        const std::string& modifier = parts[i];
        if (modifier.empty()) {
            if (error != nullptr) *error = "invalid chord: a key is required after the modifiers";
            return false;
        }
        if (modifier == "LGUI" || modifier == "RGUI" || modifier == "GUI") {
            if (error != nullptr) *error = "invalid chord: the Windows key cannot be used";
            return false;
        }
        int rank = -1;
        if (modifier == "CTRL") rank = 0;
        else if (modifier == "ALT") rank = 1;
        else if (modifier == "SHIFT") rank = 2;
        if (rank < 0) {
            if (error != nullptr) *error = "invalid chord: unknown modifier '" + modifier + "'";
            return false;
        }
        if (rank == lastRank) {
            if (error != nullptr) *error = "invalid chord: modifier '" + modifier + "' repeated";
            return false;
        }
        if (rank < lastRank) {
            if (error != nullptr) *error = "invalid chord: expected order CTRL+ALT+SHIFT+KEY";
            return false;
        }
        lastRank = rank;
    }
    if (!IsKnownKey(key)) {
        if (error != nullptr) {
            if (key.size() == 1 && key[0] >= 'a' && key[0] <= 'z')
                *error = "invalid chord: unknown key '" + key +
                    "' (key names are uppercase; SHIFT+V is a chord)";
            else
                *error = "invalid chord: unknown key '" + key + "'";
        }
        return false;
    }
    return true;
}

bool RequireAvailableLocked() {
    if (g_availability == kCk2KeybindAvailability_Available) return true;
    g_lastError = "CK2KEYBIND is not available";
    return false;
}

void SeedBuiltinsLocked() {
    g_actions.clear();
    const auto add = [](const char* id, uint32_t kind, const char* group, const char* label,
                        const char* defaultChord, const char* source, const char* property,
                        bool divergent, uint16_t declarations) {
        ActionRecord record;
        record.id = id;
        record.kind = kind;
        record.group = group;
        record.label = label;
        record.defaultChord = defaultChord;
        record.property = property;
        record.source = source;
        record.divergent = divergent;
        record.declarationCount = declarations;
        g_actions.push_back(record);
    };
    add("mapmode_realms.shortcut", kCk2KeybindKind_Gui, "main > minimap > mapmodes",
        "Mapmode realms", "W", "vanilla", "shortcut", false, 2);
    add("close_button.shortcut", kCk2KeybindKind_Gui, "multiple", "Close button", "ESCAPE",
        "vanilla", "shortcut", true, 4);
    add("engine.camera.up", kCk2KeybindKind_EngineHold, "Engine", "Camera up", "", "ck2keybind",
        "", false, 0);
    add("engine.screenshot", kCk2KeybindKind_EngineTap, "Engine", "Screenshot", "F11",
        "ck2keybind", "", false, 0);
}

int FindActionLocked(const std::string& id) {
    for (size_t i = 0; i < g_actions.size(); ++i)
        if (EqualsIgnoreCase(g_actions[i].id, id)) return static_cast<int>(i);
    return -1;
}

void FillActionInfoLocked(const ActionRecord& action, Ck2KeybindActionInfo* out) {
    std::memset(out, 0, sizeof(Ck2KeybindActionInfo));
    out->structSize = sizeof(Ck2KeybindActionInfo);
    out->kind = action.kind;
    CopyCString(out->id, sizeof(out->id), action.id);
    CopyCString(out->group, sizeof(out->group), action.group);
    CopyCString(out->label, sizeof(out->label), action.label);
    CopyCString(out->defaultChord, sizeof(out->defaultChord), action.defaultChord);
    CopyCString(out->currentChord, sizeof(out->currentChord), action.CurrentChord());
    out->isOverride = action.hasOverride ? 1 : 0;
    out->divergent = action.divergent ? 1 : 0;
    out->declarationCount = action.declarationCount;
    CopyCString(out->property, sizeof(out->property), action.property);
    CopyCString(out->source, sizeof(out->source), action.source);
}

uint8_t CK2KEYBIND_CALL ApiSetCallbacks(const Ck2KeybindCallbacks* callbacks) {
    if (callbacks == nullptr) return 0;
    const uint32_t configured = ConfiguredCallbacksVersion();
    if (callbacks->version < 1 || callbacks->version > 3) return 0;
    if (callbacks->version > configured) return 0;
    if (callbacks->version == 1) {
        if (callbacks->structSize < 32) return 0;
    } else if (callbacks->version == 2) {
        if (callbacks->structSize < 40) return 0;
    } else if (callbacks->structSize < sizeof(Ck2KeybindCallbacks)) {
        return 0;
    }
    if (EnvFlag("CK2KEYBIND_STANDIN_REFUSE_CALLBACKS")) {
        std::lock_guard<std::mutex> lock(g_mutex);
        RecordLocked("setcallbacks-refused");
        return 0;
    }
    std::lock_guard<std::mutex> lock(g_mutex);
    g_callbacks = Ck2KeybindCallbacks{};
    g_callbacks.version = callbacks->version;
    g_callbacks.structSize = sizeof(Ck2KeybindCallbacks);
    g_callbacks.user = callbacks->user;
    g_callbacks.toggleRequested = callbacks->toggleRequested;
    g_callbacks.captureCompleted = callbacks->captureCompleted;
    if (callbacks->version >= 2) g_callbacks.actionTriggered = callbacks->actionTriggered;
    if (callbacks->version >= 3) g_callbacks.bindingsChanged = callbacks->bindingsChanged;
    g_callbacksSet = true;
    char summary[64];
    std::snprintf(summary, sizeof(summary), "setcallbacks:%u:%u",
        static_cast<unsigned>(callbacks->version),
        static_cast<unsigned>(callbacks->structSize));
    RecordLocked(summary);
    return 1;
}

uint32_t CK2KEYBIND_CALL ApiAvailability(void) {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_availability;
}

const char* CK2KEYBIND_CALL ApiLastError(void) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_availability != kCk2KeybindAvailability_Available) return "CK2KEYBIND is not available";
    return g_lastError.c_str();
}

uint32_t CK2KEYBIND_CALL ApiActionCount(void) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_availability != kCk2KeybindAvailability_Available) return 0;
    return static_cast<uint32_t>(g_actions.size());
}

uint8_t CK2KEYBIND_CALL ApiActionAt(uint32_t index, Ck2KeybindActionInfo* out) {
    if (out == nullptr) return 0;
    if (out->structSize != sizeof(Ck2KeybindActionInfo)) return 0;
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_availability != kCk2KeybindAvailability_Available) return 0;
    if (index >= g_actions.size()) return 0;
    FillActionInfoLocked(g_actions[index], out);
    return 1;
}

uint32_t CK2KEYBIND_CALL ApiSetChord(const char* actionId, const char* chord) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!RequireAvailableLocked()) return kCk2KeybindResult_Unavailable;
    if (actionId == nullptr) {
        g_lastError = "unknown action ''";
        RecordLocked("setchord-notfound:");
        return kCk2KeybindResult_NotFound;
    }
    const int index = FindActionLocked(actionId);
    if (index < 0) {
        g_lastError = std::string("unknown action '") + actionId + "'";
        RecordLocked("setchord-notfound:" + std::string(actionId));
        return kCk2KeybindResult_NotFound;
    }
    if (chord == nullptr) {
        g_lastError = "invalid chord: a key is required after the modifiers";
        RecordLocked("setchord-invalid:" + std::string(actionId));
        return kCk2KeybindResult_InvalidChord;
    }
    std::string canonical;
    std::string error;
    if (!ValidateChord(chord, &canonical, &error)) {
        g_lastError = error;
        RecordLocked("setchord-invalid:" + std::string(actionId));
        return kCk2KeybindResult_InvalidChord;
    }
    if (!canonical.empty() && canonical == g_toggleChord) {
        g_lastError = "reserved: '" + g_toggleChord + "' is the menu toggle";
        RecordLocked("setchord-reserved:" + std::string(actionId));
        return kCk2KeybindResult_Reserved;
    }
    ActionRecord& action = g_actions[static_cast<size_t>(index)];
    if (canonical == action.defaultChord) {
        action.hasOverride = false;
        action.overrideChord.clear();
    } else {
        action.hasOverride = true;
        action.overrideChord = canonical;
    }
    g_lastError.clear();
    RecordLocked("setchord:" + action.id + ":" + canonical);
    return kCk2KeybindResult_Ok;
}

uint32_t CK2KEYBIND_CALL ApiResetChord(const char* actionId) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!RequireAvailableLocked()) return kCk2KeybindResult_Unavailable;
    if (actionId == nullptr) {
        g_lastError = "unknown action ''";
        RecordLocked("resetchord-notfound:");
        return kCk2KeybindResult_NotFound;
    }
    const int index = FindActionLocked(actionId);
    if (index < 0) {
        g_lastError = std::string("unknown action '") + actionId + "'";
        RecordLocked("resetchord-notfound:" + std::string(actionId));
        return kCk2KeybindResult_NotFound;
    }
    ActionRecord& action = g_actions[static_cast<size_t>(index)];
    action.hasOverride = false;
    action.overrideChord.clear();
    g_lastError.clear();
    RecordLocked("resetchord:" + action.id);
    return kCk2KeybindResult_Ok;
}

uint32_t CK2KEYBIND_CALL ApiResetAll(void) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!RequireAvailableLocked()) return kCk2KeybindResult_Unavailable;
    for (ActionRecord& action : g_actions) {
        action.hasOverride = false;
        action.overrideChord.clear();
    }
    g_dormantOverrides.clear();
    g_lastError.clear();
    RecordLocked("resetall");
    return kCk2KeybindResult_Ok;
}

uint8_t CK2KEYBIND_CALL ApiMenuOpen(void) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_availability != kCk2KeybindAvailability_Available) return 0;
    return g_menuOpen ? 1 : 0;
}

uint8_t CK2KEYBIND_CALL ApiSetMenuOpen(uint8_t open) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_availability != kCk2KeybindAvailability_Available) return 0;
    g_menuOpen = open != 0;
    if (!g_menuOpen) g_capturingAction.clear();
    RecordLocked(g_menuOpen ? "menuopen:1" : "menuopen:0");
    return g_menuOpen ? 1 : 0;
}

uint8_t CK2KEYBIND_CALL ApiBeginCapture(const char* actionId) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!RequireAvailableLocked()) return static_cast<uint8_t>(kCk2KeybindResult_Unavailable);
    if (actionId == nullptr) {
        g_lastError = "unknown action ''";
        RecordLocked("begincapture-notfound:");
        return static_cast<uint8_t>(kCk2KeybindResult_NotFound);
    }
    const int index = FindActionLocked(actionId);
    if (index < 0) {
        g_lastError = std::string("unknown action '") + actionId + "'";
        RecordLocked("begincapture-notfound:" + std::string(actionId));
        return static_cast<uint8_t>(kCk2KeybindResult_NotFound);
    }
    if (!g_capturingAction.empty()) {
        g_lastError = "a chord capture is already active";
        RecordLocked("begincapture-busy:" + std::string(actionId));
        return static_cast<uint8_t>(kCk2KeybindResult_CaptureBusy);
    }
    if (!g_menuOpen) {
        g_lastError = "chord capture requires the menu to be open";
        RecordLocked("begincapture-notallowed:" + std::string(actionId));
        return static_cast<uint8_t>(kCk2KeybindResult_NotAllowed);
    }
    g_capturingAction = g_actions[static_cast<size_t>(index)].id;
    g_lastError.clear();
    RecordLocked("begincapture:" + g_capturingAction);
    return static_cast<uint8_t>(kCk2KeybindResult_Ok);
}

void CK2KEYBIND_CALL ApiCancelCapture(void) {
    Ck2KeybindCallbacks callbacks{};
    std::string actionId;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        if (g_capturingAction.empty()) return;
        actionId = g_capturingAction;
        g_capturingAction.clear();
        callbacks = g_callbacksSet ? g_callbacks : Ck2KeybindCallbacks{};
        RecordLocked("cancelcapture:" + actionId);
    }
    if (callbacks.captureCompleted != nullptr) {
        callbacks.captureCompleted(callbacks.user, actionId.c_str(), "",
                                   kCk2KeybindCapture_Cancelled);
    }
}

uint8_t CK2KEYBIND_CALL ApiToggleChord(char* buffer, uint32_t capacity) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_availability != kCk2KeybindAvailability_Available || buffer == nullptr || capacity == 0)
        return 0;
    if (g_toggleChord.size() + 1 > capacity) return 0;
    std::memcpy(buffer, g_toggleChord.c_str(), g_toggleChord.size() + 1);
    return 1;
}

uint32_t CK2KEYBIND_CALL ApiRegisterCustomAction(const Ck2KeybindCustomAction* action) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!RequireAvailableLocked()) return kCk2KeybindResult_Unavailable;
    if (action == nullptr || action->structSize < sizeof(Ck2KeybindCustomAction) ||
        action->id == nullptr || action->modId == nullptr || action->label == nullptr ||
        action->defaultChord == nullptr) {
        g_lastError = "invalid custom action struct";
        RecordLocked("register-invalid-struct");
        return kCk2KeybindResult_NotAllowed;
    }
    const std::string id = action->id;
    const std::string modId = action->modId;
    const std::string label = action->label;
    const std::string chord = action->defaultChord;
    const auto refuse = [&](uint32_t code, const std::string& message) {
        g_lastError = message;
        char summary[256];
        std::snprintf(summary, sizeof(summary), "register:%u:%s:%s:%s:%s",
            static_cast<unsigned>(code), id.c_str(), modId.c_str(), label.c_str(),
            chord.c_str());
        RecordLocked(summary);
        return code;
    };
    const bool callbacksReady = g_callbacksSet && g_callbacks.version >= 2 &&
                                g_callbacks.actionTriggered != nullptr;
    if (!callbacksReady) {
        return refuse(kCk2KeybindResult_NotAllowed,
            "custom actions are not allowed without the dispatch callback");
    }
    const int existing = FindActionLocked(id);
    if (existing >= 0) {
        const std::string owner = g_actions[static_cast<size_t>(existing)].source.empty()
            ? "built-in"
            : g_actions[static_cast<size_t>(existing)].source;
        return refuse(kCk2KeybindResult_Duplicate,
            "duplicate action '" + id + "' (first owner '" + owner + "')");
    }
    if (id.empty() || id.size() > 63 || !IsLowerAlnumUnderscore(id)) {
        return refuse(kCk2KeybindResult_NotAllowed,
            "invalid action id (lowercase [a-z0-9_] of 1..63 bytes)");
    }
    if (modId.empty()) {
        return refuse(kCk2KeybindResult_NotAllowed, "invalid action id: a mod id is required");
    }
    const std::string prefix = modId + "_";
    if (id.size() <= prefix.size() || id.compare(0, prefix.size(), prefix) != 0) {
        return refuse(kCk2KeybindResult_NotAllowed, "action id must start with '" + prefix + "'");
    }
    if (label.size() > 95) {
        return refuse(kCk2KeybindResult_NotAllowed, "label is too long (max 95 bytes)");
    }
    if (g_actions.size() >= 4 + 64) {
        return refuse(kCk2KeybindResult_Full, "custom action limit reached (64)");
    }
    std::string canonical;
    std::string error;
    if (!ValidateChord(chord, &canonical, &error)) {
        return refuse(kCk2KeybindResult_InvalidChord, error);
    }
    if (!canonical.empty() && canonical == g_toggleChord) {
        return refuse(kCk2KeybindResult_Reserved, "reserved: '" + g_toggleChord + "' is the menu toggle");
    }
    ActionRecord record;
    record.id = id;
    record.kind = kCk2KeybindKind_Mod;
    record.group = modId;
    record.label = label;
    record.defaultChord = canonical;
    record.property = "custom";
    record.source = modId;
    g_actions.push_back(record);
    const auto dormant = g_dormantOverrides.find(id);
    if (dormant != g_dormantOverrides.end()) {
        g_actions.back().hasOverride = true;
        g_actions.back().overrideChord = dormant->second;
    }
    g_lastError.clear();
    char summary[256];
    std::snprintf(summary, sizeof(summary), "register:0:%s:%s:%s:%s", id.c_str(), modId.c_str(),
        label.c_str(), chord.c_str());
    RecordLocked(summary);
    return kCk2KeybindResult_Ok;
}

uint32_t CK2KEYBIND_CALL ApiInjectKey(const char* key, uint32_t action, uint32_t modifiers,
                                      Ck2KeybindInjectInfo* info) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!RequireAvailableLocked()) return kCk2KeybindInject_Unavailable;
    if (info != nullptr && info->structSize != sizeof(Ck2KeybindInjectInfo)) {
        g_lastError = "invalid inject info struct";
        return kCk2KeybindInject_Faulted;
    }
    const std::string keyText = key != nullptr ? key : "";
    uint32_t scancode = 0;
    if (!LookupKeyName(keyText, &scancode)) {
        g_lastError = "unknown key '" + keyText + "'";
        RecordLocked("injectkey-invalid:" + keyText);
        return kCk2KeybindInject_InvalidKey;
    }
    if (action > kCk2KeybindInjectAction_Up) {
        g_lastError = "invalid inject action";
        RecordLocked("injectkey-invalid:" + keyText);
        return kCk2KeybindInject_InvalidKey;
    }
    if ((modifiers & ~(kCk2KeybindInjectMod_Ctrl | kCk2KeybindInjectMod_Alt |
                       kCk2KeybindInjectMod_Shift)) != 0) {
        g_lastError = "unsupported inject modifier bits";
        RecordLocked("injectkey-invalid:" + keyText);
        return kCk2KeybindInject_InvalidKey;
    }
    char summary[256];
    std::snprintf(summary, sizeof(summary), "injectkey:%s:%u:%u", keyText.c_str(),
                  static_cast<unsigned>(action), static_cast<unsigned>(modifiers));
    RecordLocked(summary);
    if (g_injectKeyStatus != kCk2KeybindInject_Ok) {
        g_lastError = "standin inject key code " + std::to_string(g_injectKeyStatus);
        return g_injectKeyStatus;
    }
    if (info != nullptr) {
        const uint32_t structSize = info->structSize;
        std::memset(info, 0, sizeof(Ck2KeybindInjectInfo));
        info->structSize = structSize;
        info->scancode = scancode;
        if (action == kCk2KeybindInjectAction_Up) {
            info->keyupEvents = 1;
        } else {
            info->keydownEvents = 1;
            info->scheduledKeyups = action == kCk2KeybindInjectAction_Tap ? 1 : 0;
        }
    }
    g_lastError.clear();
    return kCk2KeybindInject_Ok;
}

uint32_t CK2KEYBIND_CALL ApiInjectText(const char* text, Ck2KeybindInjectInfo* info) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!RequireAvailableLocked()) return kCk2KeybindInject_Unavailable;
    if (info != nullptr && info->structSize != sizeof(Ck2KeybindInjectInfo)) {
        g_lastError = "invalid inject info struct";
        return kCk2KeybindInject_Faulted;
    }
    const std::string textValue = text != nullptr ? text : "";
    if (textValue.empty()) {
        g_lastError = "text is required";
        RecordLocked("injecttext-invalid:");
        return kCk2KeybindInject_InvalidText;
    }
    if (textValue.size() > 1024) {
        g_lastError = "text is too long (max 1024 bytes)";
        RecordLocked("injecttext-invalid:");
        return kCk2KeybindInject_InvalidText;
    }
    RecordLocked("injecttext:" + textValue);
    if (g_injectTextStatus != kCk2KeybindInject_Ok) {
        g_lastError = "standin inject text code " + std::to_string(g_injectTextStatus);
        return g_injectTextStatus;
    }
    if (info != nullptr) {
        const uint32_t structSize = info->structSize;
        std::memset(info, 0, sizeof(Ck2KeybindInjectInfo));
        info->structSize = structSize;
        uint32_t codepoints = 0;
        for (unsigned char ch : textValue) {
            if ((ch & 0xc0) != 0x80) ++codepoints;
        }
        info->textEvents = codepoints;
    }
    g_lastError.clear();
    return kCk2KeybindInject_Ok;
}

uint32_t CK2KEYBIND_CALL ApiInjectMouse(int32_t x, int32_t y, uint32_t action, uint32_t button,
                                        uint32_t clicks, int32_t delta,
                                        Ck2KeybindMouseInfo* info) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!RequireAvailableLocked()) return kCk2KeybindInject_Unavailable;
    if (info != nullptr && info->structSize != sizeof(Ck2KeybindMouseInfo)) {
        g_lastError = "invalid inject info struct";
        return kCk2KeybindInject_Faulted;
    }
    if (action > kCk2KeybindMouseAction_Wheel) {
        g_lastError = "invalid mouse action";
        RecordLocked("injectmouse-invalid:" + std::to_string(action));
        return kCk2KeybindInject_InvalidPointer;
    }
    if (button > kCk2KeybindMouseButton_Middle) {
        g_lastError = "invalid mouse button";
        RecordLocked("injectmouse-invalid:" + std::to_string(button));
        return kCk2KeybindInject_InvalidPointer;
    }
    if (clicks < 1 || clicks > 8) {
        g_lastError = "clicks must be between 1 and 8";
        RecordLocked("injectmouse-invalid:" + std::to_string(clicks));
        return kCk2KeybindInject_InvalidPointer;
    }
    if (delta < -32 || delta > 32) {
        g_lastError = "wheel delta is out of range (-32..32)";
        RecordLocked("injectmouse-invalid:" + std::to_string(delta));
        return kCk2KeybindInject_InvalidPointer;
    }
    if (action == kCk2KeybindMouseAction_Wheel && delta == 0) {
        g_lastError = "wheel delta is required";
        RecordLocked("injectmouse-invalid:delta0");
        return kCk2KeybindInject_InvalidPointer;
    }
    char summary[160];
    std::snprintf(summary, sizeof(summary), "injectmouse:%d:%d:%u:%u:%u:%d",
                  static_cast<int>(x), static_cast<int>(y), static_cast<unsigned>(action),
                  static_cast<unsigned>(button), static_cast<unsigned>(clicks),
                  static_cast<int>(delta));
    RecordLocked(summary);
    if (g_injectMouseStatus != kCk2KeybindInject_Ok) {
        g_lastError = "standin inject mouse code " + std::to_string(g_injectMouseStatus);
        return g_injectMouseStatus;
    }
    if (info != nullptr) {
        const uint32_t structSize = info->structSize;
        std::memset(info, 0, sizeof(Ck2KeybindMouseInfo));
        info->structSize = structSize;
        info->x = x;
        info->y = y;
        info->renderWidth = 2560;
        info->renderHeight = 1080;
        info->events = 1;
        info->scheduled = action == kCk2KeybindMouseAction_Move
            ? 0u
            : action == kCk2KeybindMouseAction_Click ? 2u * clicks : 1u;
        info->pointerActive = 1;
    }
    g_lastError.clear();
    return kCk2KeybindInject_Ok;
}

const Ck2KeybindApi& BuildApi() {
    static const Ck2KeybindApi api = [] {
        Ck2KeybindApi table{};
        table.abiVersion = ConfiguredVersion();
        table.structSize = sizeof(Ck2KeybindApi);
        const char* configuredSize = std::getenv("CK2KEYBIND_STANDIN_TABLE_SIZE");
        if (configuredSize != nullptr && configuredSize[0] != '\0') {
            const int size = std::atoi(configuredSize);
            if (size > 0) table.structSize = static_cast<uint32_t>(size);
        }
        table.SetCallbacks = &ApiSetCallbacks;
        table.Availability = &ApiAvailability;
        table.LastError = &ApiLastError;
        table.ActionCount = &ApiActionCount;
        table.ActionAt = &ApiActionAt;
        table.SetChord = &ApiSetChord;
        table.ResetChord = &ApiResetChord;
        table.ResetAll = &ApiResetAll;
        table.MenuOpen = &ApiMenuOpen;
        table.SetMenuOpen = &ApiSetMenuOpen;
        table.BeginCapture = &ApiBeginCapture;
        table.CancelCapture = &ApiCancelCapture;
        table.ToggleChord = &ApiToggleChord;
        table.RegisterCustomAction = &ApiRegisterCustomAction;
        table.InjectKey = &ApiInjectKey;
        table.InjectText = &ApiInjectText;
        table.InjectMouse = &ApiInjectMouse;
        if (EnvFlag("CK2KEYBIND_STANDIN_NULL_ENTRY")) table.ActionAt = nullptr;
        return table;
    }();
    return api;
}

Ck2KeybindCallbacks CopyCallbacksLocked() {
    return g_callbacksSet ? g_callbacks : Ck2KeybindCallbacks{};
}

int CopyString(const std::string& value, char* buffer, int capacity) {
    const int length = static_cast<int>(value.size());
    if (buffer == nullptr || capacity <= length) return length;
    std::memcpy(buffer, value.data(), static_cast<size_t>(length));
    buffer[length] = '\0';
    return length;
}

}  // namespace

CK2KEYBIND_API uint32_t CK2KEYBIND_CALL Ck2keybind_AbiVersion(void) {
    return ConfiguredVersion();
}

#ifndef CK2KEYBIND_STANDIN_NO_GETAPI
CK2KEYBIND_API const Ck2KeybindApi* CK2KEYBIND_CALL Ck2keybind_GetApi(void) {
    if (EnvFlag("CK2KEYBIND_STANDIN_NULL_TABLE")) return nullptr;
    return &BuildApi();
}
#endif

extern "C" __declspec(dllexport) void __cdecl ck2keybind_standin_reset(uint32_t availability) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_availability = availability;
    g_lastError.clear();
    g_toggleChord = "F10";
    g_menuOpen = false;
    g_capturingAction.clear();
    g_callbacks = Ck2KeybindCallbacks{};
    g_callbacksSet = false;
    g_commands.clear();
    g_dormantOverrides.clear();
    g_injectKeyStatus = kCk2KeybindInject_Ok;
    g_injectTextStatus = kCk2KeybindInject_Ok;
    g_injectMouseStatus = kCk2KeybindInject_Ok;
    SeedBuiltinsLocked();
}

extern "C" __declspec(dllexport) void __cdecl ck2keybind_standin_set_inject_mouse_status(
    uint32_t mouseStatus) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_injectMouseStatus = mouseStatus;
}

extern "C" __declspec(dllexport) void __cdecl ck2keybind_standin_set_inject_status(
    uint32_t keyStatus, uint32_t textStatus) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_injectKeyStatus = keyStatus;
    g_injectTextStatus = textStatus;
}

extern "C" __declspec(dllexport) uint32_t __cdecl ck2keybind_standin_availability(void) {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_availability;
}

extern "C" __declspec(dllexport) void __cdecl ck2keybind_standin_set_availability(uint32_t availability) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_availability = availability;
}

extern "C" __declspec(dllexport) int __cdecl ck2keybind_standin_command_count(void) {
    std::lock_guard<std::mutex> lock(g_mutex);
    return static_cast<int>(g_commands.size());
}

extern "C" __declspec(dllexport) int __cdecl ck2keybind_standin_command(int index, char* buffer,
                                                                         int capacity) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (index < 0 || static_cast<size_t>(index) >= g_commands.size()) return -1;
    return CopyString(g_commands[static_cast<size_t>(index)], buffer, capacity);
}

extern "C" __declspec(dllexport) int __cdecl ck2keybind_standin_action_count(void) {
    std::lock_guard<std::mutex> lock(g_mutex);
    return static_cast<int>(g_actions.size());
}

extern "C" __declspec(dllexport) int __cdecl ck2keybind_standin_find_action(const char* id) {
    if (id == nullptr) return -1;
    std::lock_guard<std::mutex> lock(g_mutex);
    return FindActionLocked(id);
}

extern "C" __declspec(dllexport) int __cdecl ck2keybind_standin_action_chord(int index, char* buffer,
                                                                             int capacity) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (index < 0 || static_cast<size_t>(index) >= g_actions.size()) return -1;
    return CopyString(g_actions[static_cast<size_t>(index)].CurrentChord(), buffer, capacity);
}

extern "C" __declspec(dllexport) int __cdecl ck2keybind_standin_action_override(int index) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (index < 0 || static_cast<size_t>(index) >= g_actions.size()) return -1;
    return g_actions[static_cast<size_t>(index)].hasOverride ? 1 : 0;
}

extern "C" __declspec(dllexport) uint32_t __cdecl ck2keybind_standin_callbacks_version(void) {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_callbacksSet ? g_callbacks.version : 0u;
}

extern "C" __declspec(dllexport) int __cdecl ck2keybind_standin_menu_open(void) {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_menuOpen ? 1 : 0;
}

extern "C" __declspec(dllexport) void __cdecl ck2keybind_standin_add_dormant_override(
    const char* id, const char* chord) {
    if (id == nullptr || chord == nullptr) return;
    std::lock_guard<std::mutex> lock(g_mutex);
    g_dormantOverrides[id] = chord;
}

extern "C" __declspec(dllexport) void __cdecl ck2keybind_standin_fire_toggle(void) {
    Ck2KeybindCallbacks callbacks{};
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        callbacks = CopyCallbacksLocked();
        RecordLocked("fire:toggle");
    }
    if (callbacks.toggleRequested != nullptr) callbacks.toggleRequested(callbacks.user);
}

extern "C" __declspec(dllexport) void __cdecl ck2keybind_standin_fire_capture_completed(
    const char* actionId, const char* chord, uint32_t result) {
    Ck2KeybindCallbacks callbacks{};
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_capturingAction.clear();
        callbacks = CopyCallbacksLocked();
        RecordLocked(std::string("fire:capture:") + (actionId != nullptr ? actionId : "") + ":" +
                     (chord != nullptr ? chord : ""));
    }
    if (callbacks.captureCompleted != nullptr) {
        callbacks.captureCompleted(callbacks.user, actionId != nullptr ? actionId : "",
                                   chord != nullptr ? chord : "", result);
    }
}

extern "C" __declspec(dllexport) void __cdecl ck2keybind_standin_fire_action_triggered(
    const char* actionId) {
    Ck2KeybindCallbacks callbacks{};
    const std::string id = actionId != nullptr ? actionId : "";
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        callbacks = CopyCallbacksLocked();
        RecordLocked("fire:action:" + id);
    }
    if (callbacks.actionTriggered != nullptr)
        callbacks.actionTriggered(callbacks.user, id.c_str());
}

// Simulates a native config reload (for example the active-user-directory reload): swaps the
// action's override without going through SetChord and fires bindingsChanged on the game thread.
extern "C" __declspec(dllexport) void __cdecl ck2keybind_standin_reload_override(
    const char* id, const char* chord) {
    Ck2KeybindCallbacks callbacks{};
    std::string actionId;
    std::string chordText = chord != nullptr ? chord : "";
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        if (id == nullptr) return;
        const int index = FindActionLocked(id);
        if (index < 0) return;
        ActionRecord& action = g_actions[static_cast<size_t>(index)];
        if (chordText.empty()) {
            action.hasOverride = false;
            action.overrideChord.clear();
        } else {
            action.hasOverride = true;
            action.overrideChord = chordText;
        }
        actionId = action.id;
        callbacks = CopyCallbacksLocked();
        RecordLocked("reload:" + actionId + ":" + chordText);
    }
    if (callbacks.version >= 3 && callbacks.bindingsChanged != nullptr)
        callbacks.bindingsChanged(callbacks.user);
}
