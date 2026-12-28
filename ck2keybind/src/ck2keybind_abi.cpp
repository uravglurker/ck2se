// Flat C ABI entry points and process-wide runtime state for ck2keybind.dll.
#include "ck2keybind_abi.h"
#include "ck2keybind_hooks.h"
#include "ck2keybind_internal.h"
#include "ck2keybind_store.h"

#include <cstring>
#include <memory>
#include <string>

namespace ck2keybind {
namespace runtime {

namespace {
std::unique_ptr<Core> g_core;
std::wstring g_configPath;
bool g_leaveConfigUntouched = false;
bool g_loggedUntouchedWrite = false;
thread_local std::string g_lastError;
}  // namespace

bool Initialize(const std::wstring& configPath) {
    g_core = std::make_unique<Core>();
    g_lastError.clear();
    return ReloadConfigFromPath(configPath);
}

bool ReloadConfigFromPath(const std::wstring& configPath) {
    if (g_core == nullptr) return false;
    g_configPath = configPath;
    g_leaveConfigUntouched = false;
    g_loggedUntouchedWrite = false;

    std::string contents;
    bool exists = false;
    bool oversize = false;
    std::string readError;
    if (!store::ReadConfigFile(configPath, &contents, &exists, &oversize, &readError)) {
        Log(kLogWarn, "keybinds: could not read config '%s': %s",
            store::Utf8FromWide(configPath).c_str(), readError.c_str());
        exists = false;
    }
    g_core->LoadConfigText(contents, exists, oversize, &g_leaveConfigUntouched);
    g_core->NotifyBindingsChanged();
    return true;
}

bool IsLoaded() { return g_core != nullptr; }

Core* Current() { return g_core.get(); }

bool WriteConfig() {
    if (g_core == nullptr) return false;
    if (g_leaveConfigUntouched) {
        if (!g_loggedUntouchedWrite) {
            g_loggedUntouchedWrite = true;
            Log(kLogWarn,
                "keybinds: config '%s' is from a newer version; not overwriting it",
                store::Utf8FromWide(g_configPath).c_str());
        }
        return false;
    }
    const std::string text = g_core->SerializeConfig();
    std::string error;
    if (!store::WriteConfigFileAtomic(g_configPath, text, &error)) {
        Log(kLogWarn, "keybinds: could not write config '%s': %s",
            store::Utf8FromWide(g_configPath).c_str(), error.c_str());
        return false;
    }
    return true;
}

void SetLastErrorText(const std::string& text) { g_lastError = text; }
void ClearLastError() { g_lastError.clear(); }
const char* LastErrorText() { return g_lastError.c_str(); }

}  // namespace runtime
}  // namespace ck2keybind

namespace {

using namespace ck2keybind;

constexpr const char* kUnavailableError = "CK2KEYBIND is not available";

template <typename T, typename Fn>
T Guard(Fn&& fn, T fallback) {
    try {
        return fn();
    } catch (...) {
        return fallback;
    }
}

bool RequireLoaded() {
    if (runtime::IsLoaded()) return true;
    runtime::SetLastErrorText(kUnavailableError);
    return false;
}

void SetResultError(std::uint32_t result, const std::string& error) {
    if (result == kCk2KeybindResult_Ok) {
        runtime::ClearLastError();
    } else {
        runtime::SetLastErrorText(error);
    }
}

std::uint8_t CK2KEYBIND_CALL ApiSetCallbacks(const Ck2KeybindCallbacks* callbacks) {
    return Guard<std::uint8_t>(
        [&] {
            if (!runtime::IsLoaded()) return static_cast<std::uint8_t>(0);
            return static_cast<std::uint8_t>(
                runtime::Current()->SetCallbacks(callbacks) ? 1 : 0);
        },
        static_cast<std::uint8_t>(0));
}

std::uint32_t CK2KEYBIND_CALL ApiAvailability(void) {
    return runtime::IsLoaded() ? kCk2KeybindAvailability_Available
                               : kCk2KeybindAvailability_Unavailable;
}

const char* CK2KEYBIND_CALL ApiLastError(void) {
    if (!runtime::IsLoaded()) return kUnavailableError;
    return runtime::LastErrorText();
}

std::uint32_t CK2KEYBIND_CALL ApiActionCount(void) {
    return Guard<std::uint32_t>(
        [] {
            if (!runtime::IsLoaded()) return 0u;
            return static_cast<std::uint32_t>(runtime::Current()->ActionCount());
        },
        0u);
}

std::uint8_t CK2KEYBIND_CALL ApiActionAt(std::uint32_t index, Ck2KeybindActionInfo* out) {
    return Guard<std::uint8_t>(
        [&] {
            if (!runtime::IsLoaded() || out == nullptr) return static_cast<std::uint8_t>(0);
            if (out->structSize != sizeof(Ck2KeybindActionInfo)) {
                return static_cast<std::uint8_t>(0);
            }
            const Core* core = runtime::Current();
            if (index >= core->ActionCount()) return static_cast<std::uint8_t>(0);
            core->FillActionInfo(index, out);
            return static_cast<std::uint8_t>(1);
        },
        static_cast<std::uint8_t>(0));
}

std::uint32_t CK2KEYBIND_CALL ApiSetChord(const char* actionId, const char* chord) {
    return Guard<std::uint32_t>(
        [&] {
            if (!RequireLoaded()) return static_cast<std::uint32_t>(kCk2KeybindResult_Unavailable);
            std::string error;
            std::uint32_t result = kCk2KeybindResult_Ok;
            if (actionId == nullptr) {
                error = "unknown action ''";
                result = kCk2KeybindResult_NotFound;
            } else if (chord == nullptr) {
                error = "invalid chord: a key is required after the modifiers";
                result = kCk2KeybindResult_InvalidChord;
            } else {
                result = runtime::Current()->SetChord(actionId, chord, &error);
            }
            if (result == kCk2KeybindResult_Ok) runtime::WriteConfig();
            SetResultError(result, error);
            return result;
        },
        static_cast<std::uint32_t>(kCk2KeybindResult_Unavailable));
}

std::uint32_t CK2KEYBIND_CALL ApiResetChord(const char* actionId) {
    return Guard<std::uint32_t>(
        [&] {
            if (!RequireLoaded()) return static_cast<std::uint32_t>(kCk2KeybindResult_Unavailable);
            std::string error;
            std::uint32_t result = kCk2KeybindResult_Ok;
            if (actionId == nullptr) {
                error = "unknown action ''";
                result = kCk2KeybindResult_NotFound;
            } else {
                result = runtime::Current()->ResetChord(actionId, &error);
            }
            if (result == kCk2KeybindResult_Ok) runtime::WriteConfig();
            SetResultError(result, error);
            return result;
        },
        static_cast<std::uint32_t>(kCk2KeybindResult_Unavailable));
}

std::uint32_t CK2KEYBIND_CALL ApiResetAll(void) {
    return Guard<std::uint32_t>(
        [] {
            if (!RequireLoaded()) return static_cast<std::uint32_t>(kCk2KeybindResult_Unavailable);
            std::string error;
            const std::uint32_t result = runtime::Current()->ResetAll(&error);
            if (result == kCk2KeybindResult_Ok) runtime::WriteConfig();
            SetResultError(result, error);
            return result;
        },
        static_cast<std::uint32_t>(kCk2KeybindResult_Unavailable));
}

std::uint8_t CK2KEYBIND_CALL ApiMenuOpen(void) {
    return Guard<std::uint8_t>(
        [] {
            if (!runtime::IsLoaded()) return static_cast<std::uint8_t>(0);
            return runtime::Current()->MenuOpen();
        },
        static_cast<std::uint8_t>(0));
}

std::uint8_t CK2KEYBIND_CALL ApiSetMenuOpen(std::uint8_t open) {
    return Guard<std::uint8_t>(
        [&] {
            if (!runtime::IsLoaded()) return static_cast<std::uint8_t>(0);
            const std::uint8_t accepted = runtime::Current()->SetMenuOpen(open != 0);
            hooks::OnMenuOpenChanged(open != 0);
            return accepted;
        },
        static_cast<std::uint8_t>(0));
}

std::uint8_t CK2KEYBIND_CALL ApiBeginCapture(const char* actionId) {
    return Guard<std::uint8_t>(
        [&] {
            if (!RequireLoaded()) {
                return static_cast<std::uint8_t>(kCk2KeybindResult_Unavailable);
            }
            std::string error;
            std::uint32_t result = kCk2KeybindResult_Ok;
            if (actionId == nullptr) {
                error = "unknown action ''";
                result = kCk2KeybindResult_NotFound;
            } else {
                result = runtime::Current()->BeginCapture(actionId, &error);
            }
            SetResultError(result, error);
            return static_cast<std::uint8_t>(result);
        },
        static_cast<std::uint8_t>(kCk2KeybindResult_Unavailable));
}

void CK2KEYBIND_CALL ApiCancelCapture(void) {
    try {
        if (!runtime::IsLoaded()) return;
        runtime::Current()->CancelCapture();
    } catch (...) {
    }
}

std::uint8_t CK2KEYBIND_CALL ApiToggleChord(char* buffer, std::uint32_t capacity) {
    return Guard<std::uint8_t>(
        [&] {
            if (!runtime::IsLoaded() || buffer == nullptr || capacity == 0) {
                return static_cast<std::uint8_t>(0);
            }
            const std::string toggle = runtime::Current()->ToggleChordString();
            if (toggle.size() + 1 > capacity) return static_cast<std::uint8_t>(0);
            std::memcpy(buffer, toggle.c_str(), toggle.size() + 1);
            return static_cast<std::uint8_t>(1);
        },
        static_cast<std::uint8_t>(0));
}

std::uint32_t CK2KEYBIND_CALL ApiRegisterCustomAction(
    const Ck2KeybindCustomAction* action) {
    return Guard<std::uint32_t>(
        [&] {
            if (!RequireLoaded()) return static_cast<std::uint32_t>(kCk2KeybindResult_Unavailable);
            if (action == nullptr || action->structSize < sizeof(Ck2KeybindCustomAction)) {
                const std::string message = "invalid custom action struct";
                Log(kLogWarn, "keybind: custom action refused: %s", message.c_str());
                runtime::SetLastErrorText(message);
                return static_cast<std::uint32_t>(kCk2KeybindResult_NotAllowed);
            }
            if (action->id == nullptr || action->modId == nullptr || action->label == nullptr ||
                action->defaultChord == nullptr) {
                const std::string message = "invalid custom action strings";
                Log(kLogWarn, "keybind: custom action refused: %s", message.c_str());
                runtime::SetLastErrorText(message);
                return static_cast<std::uint32_t>(kCk2KeybindResult_NotAllowed);
            }
            std::string error;
            const std::uint32_t result = runtime::Current()->RegisterCustomAction(
                action->id, action->modId, action->label, action->defaultChord, &error);
            SetResultError(result, error);
            return result;
        },
        static_cast<std::uint32_t>(kCk2KeybindResult_Unavailable));
}

std::uint32_t CK2KEYBIND_CALL ApiInjectKey(const char* key, std::uint32_t action,
                                           std::uint32_t modifiers,
                                           Ck2KeybindInjectInfo* info) {
    try {
        if (!RequireLoaded()) return static_cast<std::uint32_t>(kCk2KeybindInject_Unavailable);
        std::string error;
        std::uint32_t result = kCk2KeybindInject_Unavailable;
        if (key == nullptr) {
            error = "unknown key ''";
            result = kCk2KeybindInject_InvalidKey;
        } else {
            result = hooks::SyntheticInjectKey(key, action, modifiers, info, &error);
        }
        if (result == kCk2KeybindInject_Ok) {
            runtime::ClearLastError();
        } else {
            runtime::SetLastErrorText(error);
        }
        return result;
    } catch (...) {
        runtime::SetLastErrorText("synthetic input faulted");
        return static_cast<std::uint32_t>(kCk2KeybindInject_Faulted);
    }
}

std::uint32_t CK2KEYBIND_CALL ApiInjectText(const char* text, Ck2KeybindInjectInfo* info) {
    try {
        if (!RequireLoaded()) return static_cast<std::uint32_t>(kCk2KeybindInject_Unavailable);
        std::string error;
        std::uint32_t result = kCk2KeybindInject_Unavailable;
        if (text == nullptr) {
            error = "text is required";
            result = kCk2KeybindInject_InvalidText;
        } else {
            result = hooks::SyntheticInjectText(text, info, &error);
        }
        if (result == kCk2KeybindInject_Ok) {
            runtime::ClearLastError();
        } else {
            runtime::SetLastErrorText(error);
        }
        return result;
    } catch (...) {
        runtime::SetLastErrorText("synthetic input faulted");
        return static_cast<std::uint32_t>(kCk2KeybindInject_Faulted);
    }
}

std::uint32_t CK2KEYBIND_CALL ApiInjectMouse(std::int32_t x, std::int32_t y,
                                             std::uint32_t action, std::uint32_t button,
                                             std::uint32_t clicks, std::int32_t delta,
                                             Ck2KeybindMouseInfo* info) {
    try {
        if (!RequireLoaded()) return static_cast<std::uint32_t>(kCk2KeybindInject_Unavailable);
        std::string error;
        const std::uint32_t result =
            hooks::SyntheticInjectMouse(x, y, action, button, clicks, delta, info, &error);
        if (result == kCk2KeybindInject_Ok) {
            runtime::ClearLastError();
        } else {
            runtime::SetLastErrorText(error);
        }
        return result;
    } catch (...) {
        runtime::SetLastErrorText("synthetic input faulted");
        return static_cast<std::uint32_t>(kCk2KeybindInject_Faulted);
    }
}

const Ck2KeybindApi& BuildApi() {
    static const Ck2KeybindApi api = [] {
        Ck2KeybindApi table{};
        table.abiVersion = CK2KEYBIND_ABI_VERSION;
        table.structSize = sizeof(Ck2KeybindApi);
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
        return table;
    }();
    return api;
}

}  // namespace

CK2KEYBIND_API std::uint32_t CK2KEYBIND_CALL Ck2keybind_AbiVersion(void) {
    return CK2KEYBIND_ABI_VERSION;
}

CK2KEYBIND_API const Ck2KeybindApi* CK2KEYBIND_CALL Ck2keybind_GetApi(void) {
    return &BuildApi();
}
