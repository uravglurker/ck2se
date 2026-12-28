// Game-free harness for ck2keybind.dll: exports, load refusal, flat ABI table, chord and
// persistence calls through the ABI, callbacks validation and custom action registration.
#include "ck2se_plugin_api.h"
#include "ck2keybind_abi.h"

#include <windows.h>

#include <algorithm>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace {

int g_checks = 0;
int g_failures = 0;

void Check(bool condition, const char* description) {
    ++g_checks;
    if (condition) {
        std::printf("PASS %s\n", description);
    } else {
        ++g_failures;
        std::printf("FAIL %s\n", description);
    }
}

std::string ToUtf8(const std::wstring& wide) {
    if (wide.empty()) return std::string();
    const int size =
        WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (size <= 1) return std::string();
    std::string out(static_cast<std::size_t>(size - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), -1, out.data(), size, nullptr, nullptr);
    return out;
}

std::wstring FromUtf8(const char* text) {
    if (text == nullptr || text[0] == '\0') return std::wstring();
    const int size = MultiByteToWideChar(CP_UTF8, 0, text, -1, nullptr, 0);
    if (size <= 1) return std::wstring();
    std::wstring out(static_cast<std::size_t>(size - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text, -1, out.data(), size);
    return out;
}

std::string ReadFileBytes(const std::wstring& path) {
    std::ifstream file(std::filesystem::path(path), std::ios::binary);
    if (!file) return std::string();
    std::ostringstream stream;
    stream << file.rdbuf();
    return stream.str();
}

std::string g_lastLog;
std::vector<std::string> g_logs;

bool HasLog(const std::string& needle) {
    for (const std::string& line : g_logs) {
        if (line.find(needle) != std::string::npos) return true;
    }
    return false;
}

void ClearLogs() {
    g_lastLog.clear();
    g_logs.clear();
}

enum class Missing {
    None,
    QueryInterface,
    Logging,
    Trampoline,
    AddressLibrary,
};

Missing g_missing = Missing::None;
int g_hookInstalls = 0;
bool g_hookInstallSucceeds = false;
std::vector<std::uint64_t> g_hookIdsRequested;
int g_addressHookInstalls = 0;
void* g_pumpDetour = nullptr;
void* g_presentDetour = nullptr;
void* g_mouseGetterDetour = nullptr;
int g_presentCalls = 0;
int g_mouseGetterCalls = 0;

unsigned long long FakePumpTrampoline(void*, void*, void*) { return 0; }
void FakePresentTrampoline(void*) { ++g_presentCalls; }
int* FakeMouseGetterTrampoline(int* out) {
    ++g_mouseGetterCalls;
    if (out != nullptr) {
        out[0] = 11;
        out[1] = 22;
    }
    return out;
}
int FakeSdlPoll(void*) { return 0; }
std::uint32_t FakeSdlGetMouseState(int* x, int* y) {
    if (x != nullptr) *x = 77;
    if (y != nullptr) *y = 88;
    return 4;
}
const std::uint8_t* FakeSdlKeyboardState(int* count) {
    if (count != nullptr) *count = 512;
    static const std::uint8_t zeros[512] = {};
    return zeros;
}

void FakeLog(PluginHandle plugin, std::uint32_t level, const char* format, ...) {
    (void)plugin;
    char buffer[1024];
    va_list args;
    va_start(args, format);
    const int written = std::vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    if (written < 0) return;
    buffer[sizeof(buffer) - 1] = '\0';
    g_lastLog = buffer;
    if (level == kLogLevel_Error) g_lastLog = std::string("ERR:") + g_lastLog;
    g_logs.push_back(g_lastLog);
}

bool FakeInstallById(PluginHandle, std::uint64_t id, void* detour, ck2se::HookHandle* out) {
    ++g_hookInstalls;
    g_hookIdsRequested.push_back(id);
    if (!g_hookInstallSucceeds || out == nullptr) return false;
    out->target = reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x10000 + id));
    out->detour = detour;
    out->trampoline = id == 24172
        ? reinterpret_cast<void*>(&FakePumpTrampoline)
        : id == 22318
            ? reinterpret_cast<void*>(&FakePresentTrampoline)
            : id == 23031
                ? reinterpret_cast<void*>(&FakeMouseGetterTrampoline)
                : reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x20000 + id));
    if (id == 24172) g_pumpDetour = detour;
    if (id == 22318) g_presentDetour = detour;
    if (id == 23031) g_mouseGetterDetour = detour;
    out->id = id;
    out->token = static_cast<std::uint32_t>(id);
    out->reserved = 0;
    return true;
}
bool FakeUninstall(PluginHandle, const ck2se::HookHandle*) { return true; }
bool FakeInstallByAddress(PluginHandle, void* target, void* detour, ck2se::HookHandle* out) {
    ++g_hookInstalls;
    ++g_addressHookInstalls;
    if (!g_hookInstallSucceeds || out == nullptr) return false;
    out->target = target;
    out->detour = detour;
    const int slot = (g_addressHookInstalls - 1) % 3;
    out->trampoline = slot == 0
        ? reinterpret_cast<void*>(&FakeSdlPoll)
        : slot == 1
            ? reinterpret_cast<void*>(&FakeSdlKeyboardState)
            : reinterpret_cast<void*>(&FakeSdlGetMouseState);
    out->id = 0;
    out->token = static_cast<std::uint32_t>(0x8000 + g_addressHookInstalls);
    out->reserved = 0;
    return true;
}
std::uintptr_t FakeLookupById(std::uint64_t) { return 0; }
PluginHandle FakeGetPluginHandle() { return 7; }

std::string g_baseUserDirUtf8;
std::string g_activeUserDirUtf8;
bool g_userDirectoryV1 = false;
bool g_activeDirectoryUnavailable = false;

std::uint32_t CopyPath(const std::string& text, char* buffer, std::uint32_t capacity) {
    if (buffer == nullptr || capacity == 0) return 0;
    if (text.size() + 1 > capacity) return static_cast<std::uint32_t>(text.size() + 1);
    std::memcpy(buffer, text.c_str(), text.size() + 1);
    return static_cast<std::uint32_t>(text.size());
}

std::uint32_t FakeGetUserDirectory(char* buffer, std::uint32_t capacity) {
    return CopyPath(g_baseUserDirUtf8, buffer, capacity);
}
std::uint32_t FakeGetModDirectory(char* buffer, std::uint32_t capacity) {
    return CopyPath(g_baseUserDirUtf8 + "\\mod", buffer, capacity);
}
std::uint32_t FakeGetActiveUserDirectory(char* buffer, std::uint32_t capacity) {
    if (g_activeDirectoryUnavailable) return 0;
    return CopyPath(g_activeUserDirUtf8, buffer, capacity);
}

const Ck2seLoggingInterface g_loggingInterface = {
    kInterfaceVersion_Logging,
    &FakeLog,
};
const Ck2seTrampolineInterface g_trampolineInterface = {
    kInterfaceVersion_Trampoline,
    &FakeInstallById,
    &FakeUninstall,
    &FakeInstallByAddress,
};
const Ck2seAddressLibraryInterface g_addressLibraryInterface = {
    kInterfaceVersion_AddressLibrary,
    &FakeLookupById,
};
const Ck2seUserDirectoryInterface g_userDirectoryInterface = {
    kInterfaceVersion_UserDirectory,
    &FakeGetUserDirectory,
    &FakeGetModDirectory,
    &FakeGetActiveUserDirectory,
};
const Ck2seUserDirectoryInterface g_userDirectoryInterfaceV1 = {
    1,
    &FakeGetUserDirectory,
    &FakeGetModDirectory,
    nullptr,
};

void* FakeQueryInterface(std::uint32_t id) {
    if (g_missing == Missing::QueryInterface) return nullptr;
    if (id == kInterface_Logging && g_missing != Missing::Logging) {
        return const_cast<Ck2seLoggingInterface*>(&g_loggingInterface);
    }
    if (id == kInterface_Trampoline && g_missing != Missing::Trampoline) {
        return const_cast<Ck2seTrampolineInterface*>(&g_trampolineInterface);
    }
    if (id == kInterface_AddressLibrary && g_missing != Missing::AddressLibrary) {
        return const_cast<Ck2seAddressLibraryInterface*>(&g_addressLibraryInterface);
    }
    if (id == kInterface_UserDirectory) {
        return const_cast<Ck2seUserDirectoryInterface*>(
            g_userDirectoryV1 ? &g_userDirectoryInterfaceV1 : &g_userDirectoryInterface);
    }
    return nullptr;
}

Ck2seInterface MakeInterface() {
    Ck2seInterface api{};
    api.ck2seVersion = kCk2seVersion;
    api.runtimeVersion = kCk2RuntimeVersion;
    api.QueryInterface = &FakeQueryInterface;
    api.GetPluginHandle = &FakeGetPluginHandle;
    return api;
}

struct CallbackState {
    int toggleCount = 0;
    int captureCount = 0;
    std::string captureAction;
    std::string captureChord;
    std::uint32_t captureResult = 99;
    int bindingsChangedCount = 0;
};

void CK2KEYBIND_CALL OnToggle(void* user) { ++static_cast<CallbackState*>(user)->toggleCount; }

void CK2KEYBIND_CALL OnCapture(void* user, const char* actionId, const char* chord,
                               std::uint32_t result) {
    CallbackState* state = static_cast<CallbackState*>(user);
    ++state->captureCount;
    state->captureAction = actionId != nullptr ? actionId : "";
    state->captureChord = chord != nullptr ? chord : "";
    state->captureResult = result;
}

void CK2KEYBIND_CALL OnAction(void*, const char*) {}

void CK2KEYBIND_CALL OnBindingsChanged(void* user) {
    ++static_cast<CallbackState*>(user)->bindingsChangedCount;
}

struct CallbacksV1 {
    std::uint32_t version;
    std::uint32_t structSize;
    void* user;
    Ck2KeybindToggleRequestedFn toggleRequested;
    Ck2KeybindCaptureCompletedFn captureCompleted;
};
static_assert(sizeof(CallbacksV1) == 32, "callbacks version 1 prefix size");

struct CallbacksV2 {
    std::uint32_t version;
    std::uint32_t structSize;
    void* user;
    Ck2KeybindToggleRequestedFn toggleRequested;
    Ck2KeybindCaptureCompletedFn captureCompleted;
    Ck2KeybindActionTriggeredFn actionTriggered;
};
static_assert(sizeof(CallbacksV2) == 40, "callbacks version 2 prefix size");

using PluginLoadFn = bool (*)(const Ck2seInterface*);

std::uint32_t FindActionById(const Ck2KeybindApi* api, const char* id) {
    for (std::uint32_t i = 0; i < api->ActionCount(); ++i) {
        Ck2KeybindActionInfo info{};
        info.structSize = sizeof(info);
        if (api->ActionAt(i, &info) && std::strcmp(info.id, id) == 0) return i;
    }
    return 0xFFFFFFFFu;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::printf("usage: ck2keybind_plugin_test.exe <ck2keybind.dll>\n");
        return 2;
    }
    const std::wstring dllPath = FromUtf8(argv[1]);
    if (dllPath.empty()) {
        std::printf("FAIL argument path is valid UTF-8\n");
        return 2;
    }

    static_assert(CK2KEYBIND_ABI_VERSION == 1u, "this harness checks ABI version 1");
    static_assert(CK2KEYBIND_CALLBACKS_VERSION == 3u, "this harness checks callbacks version 3");
    static_assert(sizeof(Ck2KeybindActionInfo) == 520, "Ck2KeybindActionInfo layout");
    static_assert(sizeof(Ck2KeybindCustomAction) == 40, "Ck2KeybindCustomAction layout");
    static_assert(sizeof(Ck2KeybindCallbacks) == 48, "Ck2KeybindCallbacks layout");
    static_assert(sizeof(Ck2KeybindInjectInfo) == 28, "Ck2KeybindInjectInfo layout");
    static_assert(sizeof(Ck2KeybindMouseInfo) == 32, "Ck2KeybindMouseInfo layout");
    static_assert(sizeof(Ck2KeybindApi) == 144, "Ck2KeybindApi layout");
    Check(sizeof(Ck2KeybindActionInfo) == 520 &&
              offsetof(Ck2KeybindActionInfo, source) == 488 &&
              offsetof(Ck2KeybindActionInfo, kind) == 4 &&
              sizeof(Ck2KeybindCustomAction) == 40 &&
              offsetof(Ck2KeybindCustomAction, defaultChord) == 32 &&
              sizeof(Ck2KeybindCallbacks) == 48 &&
              offsetof(Ck2KeybindCallbacks, actionTriggered) == 32 &&
              offsetof(Ck2KeybindCallbacks, bindingsChanged) == 40 &&
              sizeof(Ck2KeybindInjectInfo) == 28 &&
              offsetof(Ck2KeybindInjectInfo, isCharacter) == 24 &&
              sizeof(Ck2KeybindMouseInfo) == 32 &&
              offsetof(Ck2KeybindMouseInfo, x) == 4 &&
              offsetof(Ck2KeybindMouseInfo, renderWidth) == 12 &&
              offsetof(Ck2KeybindMouseInfo, events) == 20 &&
              offsetof(Ck2KeybindMouseInfo, scheduled) == 24 &&
              offsetof(Ck2KeybindMouseInfo, pointerActive) == 28 &&
              sizeof(Ck2KeybindApi) == 144 &&
              offsetof(Ck2KeybindApi, RegisterCustomAction) == 112 &&
              offsetof(Ck2KeybindApi, InjectKey) == 120 &&
              offsetof(Ck2KeybindApi, InjectText) == 128 &&
              offsetof(Ck2KeybindApi, InjectMouse) == 136,
          "abi: pinned sizes and offsets match the header");

    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path root = fs::current_path() / L"ck2keybind_plugin_test_userdir";
    fs::remove_all(root, ec);
    const fs::path baseDir = root / L"user_base";
    const fs::path activeDir = root / L"user_active";
    fs::create_directories(baseDir, ec);
    {
        std::ofstream legacy(baseDir / L"keybind.txt", std::ios::binary);
        legacy << "legacy content\n";
    }
    g_baseUserDirUtf8 = ToUtf8(baseDir.wstring());
    g_activeUserDirUtf8 = ToUtf8(activeDir.wstring());

    HMODULE module = LoadLibraryW(dllPath.c_str());
    Check(module != nullptr, "ck2keybind.dll loads");
    if (module == nullptr) {
        std::printf("       LoadLibraryW failed: win32 %lu\n",
                    static_cast<unsigned long>(GetLastError()));
        return 1;
    }

    const auto* version = reinterpret_cast<const Ck2sePluginVersionData*>(
        GetProcAddress(module, "Ck2sePlugin_Version"));
    Check(version != nullptr, "exports Ck2sePlugin_Version");
    if (version != nullptr) {
        MEMORY_BASIC_INFORMATION info{};
        const bool queried = VirtualQuery(version, &info, sizeof(info)) != 0;
        const bool executable =
            queried &&
            (info.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE |
                             PAGE_EXECUTE_WRITECOPY)) != 0;
        Check(queried && !executable, "Ck2sePlugin_Version is data, not a function");
        Check(version->dataVersion == kCk2sePluginVersionDataVersion,
              "Ck2sePlugin_Version declares dataVersion 1");
        Check(std::strcmp(version->name, "CK2Keybind") == 0,
              "plugin names itself CK2Keybind");
        Check(version->author[0] != '\0', "plugin declares an author");
        Check(version->minimumCk2seVersion <= kCk2seVersion,
              "minimum CK2SE version is not newer than this core");
        Check(version->compatibleBuilds[0] == kCk2RuntimeVersion,
              "plugin declares compatibility with CK2 3.3.3.0");
        Check(version->pluginVersion != 0, "plugin declares its own version");
    }

    const auto abiVersion =
        reinterpret_cast<std::uint32_t(CK2KEYBIND_CALL*)(void)>(
            GetProcAddress(module, "Ck2keybind_AbiVersion"));
    const auto getApi = reinterpret_cast<const Ck2KeybindApi*(CK2KEYBIND_CALL*)(void)>(
        GetProcAddress(module, "Ck2keybind_GetApi"));
    Check(abiVersion != nullptr, "exports Ck2keybind_AbiVersion");
    Check(getApi != nullptr, "exports Ck2keybind_GetApi");
    if (abiVersion == nullptr || getApi == nullptr) return 1;
    Check(abiVersion() == CK2KEYBIND_ABI_VERSION, "Ck2keybind_AbiVersion reports ABI 1");

    const Ck2KeybindApi* api = getApi();
    Check(api != nullptr, "Ck2keybind_GetApi returns a table");
    if (api == nullptr) return 1;
    Check(api->abiVersion == CK2KEYBIND_ABI_VERSION, "table abiVersion is 1");
    Check(api->structSize == sizeof(Ck2KeybindApi), "table structSize matches the header");
    Check(api->SetCallbacks != nullptr && api->Availability != nullptr &&
              api->LastError != nullptr && api->ActionCount != nullptr &&
              api->ActionAt != nullptr && api->SetChord != nullptr &&
              api->ResetChord != nullptr && api->ResetAll != nullptr &&
              api->MenuOpen != nullptr && api->SetMenuOpen != nullptr &&
              api->BeginCapture != nullptr && api->CancelCapture != nullptr &&
              api->ToggleChord != nullptr && api->RegisterCustomAction != nullptr &&
              api->InjectKey != nullptr && api->InjectText != nullptr &&
              api->InjectMouse != nullptr,
          "every flat ABI entry is populated");

    Check(api->Availability() == kCk2KeybindAvailability_Unavailable,
          "before Load the plugin reports Unavailable");
    Check(api->LastError() != nullptr &&
              std::strcmp(api->LastError(), "CK2KEYBIND is not available") == 0,
          "before Load LastError reports the exact unavailable text");
    Check(api->ActionCount() == 0, "before Load ActionCount is zero");
    {
        Ck2KeybindActionInfo info{};
        info.structSize = sizeof(info);
        Check(api->ActionAt(0, &info) == 0, "before Load ActionAt refuses");
        Check(api->SetChord("mapmode_realms.shortcut", "A") ==
                  kCk2KeybindResult_Unavailable,
              "before Load SetChord returns Unavailable");
        Check(api->ResetChord("mapmode_realms.shortcut") ==
                  kCk2KeybindResult_Unavailable,
              "before Load ResetChord returns Unavailable");
        Check(api->ResetAll() == kCk2KeybindResult_Unavailable,
              "before Load ResetAll returns Unavailable");
        Check(api->SetMenuOpen(1) == 0 && api->MenuOpen() == 0,
              "before Load menu calls fail closed");
        char buffer[48] = {};
        Check(api->ToggleChord(buffer, sizeof(buffer)) == 0,
              "before Load ToggleChord fails closed");
        Check(api->BeginCapture("mapmode_realms.shortcut") ==
                  kCk2KeybindResult_Unavailable,
              "before Load BeginCapture returns Unavailable");
        api->CancelCapture();
        Ck2KeybindCustomAction action{};
        action.structSize = sizeof(action);
        action.id = "mod_x";
        action.modId = "mod";
        action.label = "X";
        action.defaultChord = "";
        Check(api->RegisterCustomAction(&action) == kCk2KeybindResult_Unavailable,
              "before Load RegisterCustomAction returns Unavailable");
        Check(api->SetCallbacks(nullptr) == 0, "before Load SetCallbacks refuses");
        Ck2KeybindInjectInfo injectInfo{};
        injectInfo.structSize = sizeof(injectInfo);
        Check(api->InjectKey("F10", kCk2KeybindInjectAction_Tap, 0, &injectInfo) ==
                      kCk2KeybindInject_Unavailable &&
                  std::strcmp(api->LastError(), "CK2KEYBIND is not available") == 0,
              "before Load InjectKey returns Unavailable with the exact error");
        Check(api->InjectKey(nullptr, kCk2KeybindInjectAction_Tap, 0, nullptr) ==
                  kCk2KeybindInject_Unavailable,
              "before Load InjectKey refuses a null key as Unavailable");
        Check(api->InjectText("a", &injectInfo) == kCk2KeybindInject_Unavailable &&
                  std::strcmp(api->LastError(), "CK2KEYBIND is not available") == 0,
              "before Load InjectText returns Unavailable with the exact error");
        Check(api->InjectText("", nullptr) == kCk2KeybindInject_Unavailable,
              "before Load InjectText refuses empty text as Unavailable");
        Ck2KeybindMouseInfo mouseInfo{};
        mouseInfo.structSize = sizeof(mouseInfo);
        Check(api->InjectMouse(1, 2, kCk2KeybindMouseAction_Click, kCk2KeybindMouseButton_Left,
                               1, 0, &mouseInfo) == kCk2KeybindInject_Unavailable &&
                  std::strcmp(api->LastError(), "CK2KEYBIND is not available") == 0,
              "before Load InjectMouse returns Unavailable with the exact error");
    }

    const auto load = reinterpret_cast<PluginLoadFn>(GetProcAddress(module, "Ck2sePlugin_Load"));
    Check(load != nullptr, "exports Ck2sePlugin_Load");
    if (load == nullptr) return 1;

    Check(!load(nullptr), "Load(null) is refused");
    {
        Ck2seInterface apiIn = MakeInterface();
        apiIn.QueryInterface = nullptr;
        Check(!load(&apiIn), "Load refuses an interface table without QueryInterface");
    }
    {
        g_missing = Missing::QueryInterface;
        Ck2seInterface apiIn = MakeInterface();
        Check(!load(&apiIn), "Load fails closed when QueryInterface answers null");
        g_missing = Missing::None;
    }
    {
        g_missing = Missing::Logging;
        Ck2seInterface apiIn = MakeInterface();
        Check(!load(&apiIn), "Load fails closed when Logging is missing");
        g_missing = Missing::None;
    }
    {
        g_missing = Missing::Trampoline;
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(!load(&apiIn), "Load fails closed when Trampoline is missing");
        Check(HasLog("trampoline"), "Load logs the missing Trampoline interface");
        g_missing = Missing::None;
    }
    {
        g_missing = Missing::AddressLibrary;
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(!load(&apiIn), "Load fails closed when AddressLibrary is missing");
        Check(HasLog("address library"), "Load logs the missing AddressLibrary interface");
        g_missing = Missing::None;
    }

    {
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        const bool loadedOk = load(&apiIn);
        Check(loadedOk, "Load succeeds with Logging, Trampoline, AddressLibrary and UserDirectory");
        const auto requested = [&](std::uint64_t id) {
            return std::find(g_hookIdsRequested.begin(), g_hookIdsRequested.end(), id) !=
                   g_hookIdsRequested.end();
        };
        Check(requested(24172) && requested(12049) && requested(24152) && requested(22606) &&
                  requested(22702) && requested(23031) && requested(22318),
              "Load requests the seven CK2AL hook ids");
        Check(HasLog("refusal: hook id 24172") && HasLog("refusal: hook id 24152") &&
                  HasLog("refusal: hook id 22606") && HasLog("refusal: hook id 22702") &&
                  HasLog("refusal: hook id 12049") && HasLog("refusal: hook id 23031") &&
                  HasLog("refusal: hook id 22318"),
              "refused CK2AL hooks log their refusal lines");
        Check(HasLog("armed:") && HasLog("inert"),
              "Load logs an armed summary when hooks are refused");
        Check(HasLog("load: keybind config") && HasLog("user_active"),
              "Load logs the chosen active user directory config path");
        Check(HasLog("legacy keybind.txt") && HasLog("ignored"),
              "Load logs that legacy keybind.txt is ignored");
        Check(HasLog("load: CK2KEYBIND ready") && HasLog("107 action"),
              "Load logs readiness with the action count");
        Check(g_lastLog.find("load: CK2KEYBIND ready") != std::string::npos,
              "the readiness line is the last load log line");
    }
    Check(ReadFileBytes(baseDir / L"keybind.txt") == "legacy content\n",
          "Load never touches legacy keybind.txt");
    Check(!fs::exists(baseDir / L"ck2se"),
          "the config path uses the active directory, not the base directory");

    Check(api->Availability() == kCk2KeybindAvailability_Available,
          "after Load the plugin reports Available");
    Check(api->LastError() != nullptr && api->LastError()[0] == '\0',
          "after Load LastError is empty");
    Check(api->ActionCount() == 107, "after Load ActionCount is 107");
    {
        Ck2KeybindActionInfo info{};
        info.structSize = sizeof(info);
        Check(api->ActionAt(0, &info) == 1 &&
                  std::strcmp(info.id, "AgreeButton.shortcut") == 0 &&
                  info.kind == kCk2KeybindKind_Gui &&
                  std::strcmp(info.group, "multiple") == 0 &&
                  std::strcmp(info.label, "Agree Button") == 0 &&
                  std::strcmp(info.defaultChord, "ENTER") == 0 &&
                  std::strcmp(info.currentChord, "ENTER") == 0 && info.isOverride == 0 &&
                  info.divergent == 1 && info.declarationCount == 18 &&
                  std::strcmp(info.property, "shortcut") == 0 &&
                  std::strcmp(info.source, "vanilla") == 0,
              "ActionAt(0) returns the AgreeButton GUI action");
        Check(api->ActionAt(107, &info) == 0, "ActionAt out of range returns 0");
        info.structSize = sizeof(info) - 1;
        Check(api->ActionAt(0, &info) == 0, "ActionAt refuses a short structSize");
        info.structSize = 0;
        Check(api->ActionAt(0, &info) == 0, "ActionAt refuses a zero structSize");
        Check(api->ActionAt(0, nullptr) == 0, "ActionAt refuses a null output");
    }
    const std::uint32_t screenshotIndex = FindActionById(api, "engine.screenshot");
    Check(screenshotIndex == 105, "engine.screenshot is the fifth engine action");
    {
        Ck2KeybindActionInfo info{};
        info.structSize = sizeof(info);
        Check(api->ActionAt(screenshotIndex, &info) == 1 &&
                  info.kind == kCk2KeybindKind_EngineTap &&
                  std::strcmp(info.group, "Engine") == 0 &&
                  std::strcmp(info.label, "Screenshot") == 0 &&
                  std::strcmp(info.defaultChord, "F11") == 0 &&
                  std::strcmp(info.currentChord, "F11") == 0 && info.isOverride == 0 &&
                  info.divergent == 0 && info.declarationCount == 0 &&
                  info.property[0] == '\0' && std::strcmp(info.source, "ck2keybind") == 0,
              "ActionAt reports the engine Screenshot action");
    }

    {
        Ck2KeybindCustomAction action{};
        action.structSize = sizeof(action);
        action.id = "keybindtest_precallbacks";
        action.modId = "keybindtest";
        action.label = "Pre";
        action.defaultChord = "";
        ClearLogs();
        Check(api->RegisterCustomAction(&action) == kCk2KeybindResult_NotAllowed &&
                  api->ActionCount() == 107 && HasLog("refused"),
              "RegisterCustomAction is NotAllowed before callbacks are installed");
    }

    {
        Ck2KeybindInjectInfo info{};
        info.structSize = sizeof(info);
        Check(api->InjectKey("F10", kCk2KeybindInjectAction_Tap, 0, &info) ==
                      kCk2KeybindInject_Unavailable &&
                  std::strcmp(api->LastError(), "SDL_PushEvent is unavailable") == 0,
              "InjectKey fails closed with Unavailable when SDL_PushEvent is unresolved");
        Check(api->InjectKey("NOPE", kCk2KeybindInjectAction_Tap, 0, nullptr) ==
                      kCk2KeybindInject_InvalidKey &&
                  std::strcmp(api->LastError(), "unknown key 'NOPE'") == 0,
              "InjectKey refuses an unknown key with the exact error");
        Check(api->InjectKey("", kCk2KeybindInjectAction_Tap, 0, nullptr) ==
                      kCk2KeybindInject_InvalidKey &&
                  std::strcmp(api->LastError(), "unknown key ''") == 0,
              "InjectKey refuses an empty key");
        Check(api->InjectKey(nullptr, kCk2KeybindInjectAction_Tap, 0, nullptr) ==
                      kCk2KeybindInject_InvalidKey &&
                  std::strcmp(api->LastError(), "unknown key ''") == 0,
              "InjectKey refuses a null key");
        Check(api->InjectKey("F10", 9, 0, nullptr) == kCk2KeybindInject_InvalidKey &&
                  std::strcmp(api->LastError(), "invalid inject action") == 0,
              "InjectKey refuses an unknown action ordinal");
        Check(api->InjectKey("F10", kCk2KeybindInjectAction_Tap, 0x80, nullptr) ==
                      kCk2KeybindInject_InvalidKey &&
                  std::strcmp(api->LastError(), "unsupported inject modifier bits") == 0,
              "InjectKey refuses unknown modifier bits");
        info.structSize = sizeof(info) - 1;
        Check(api->InjectKey("F10", kCk2KeybindInjectAction_Tap, 0, &info) ==
                      kCk2KeybindInject_Faulted &&
                  std::strcmp(api->LastError(), "invalid inject info struct") == 0,
              "InjectKey refuses a short info struct");
        info.structSize = sizeof(info);
        Check(api->InjectText("a", &info) == kCk2KeybindInject_Unavailable &&
                  std::strcmp(api->LastError(), "SDL_PushEvent is unavailable") == 0,
              "InjectText fails closed with Unavailable when SDL_PushEvent is unresolved");
        Check(api->InjectText("", nullptr) == kCk2KeybindInject_InvalidText &&
                  std::strcmp(api->LastError(), "text is required") == 0,
              "InjectText refuses empty text");
        Check(api->InjectText(nullptr, nullptr) == kCk2KeybindInject_InvalidText &&
                  std::strcmp(api->LastError(), "text is required") == 0,
              "InjectText refuses a null text");
        const std::string longText(1025, 'a');
        Check(api->InjectText(longText.c_str(), nullptr) == kCk2KeybindInject_InvalidText &&
                  std::strcmp(api->LastError(), "text is too long (max 1024 bytes)") == 0,
              "InjectText refuses text over 1024 bytes");
        Check(api->InjectText("a\xc0\xaf", nullptr) == kCk2KeybindInject_InvalidText &&
                  std::strcmp(api->LastError(), "text is not valid UTF-8") == 0,
              "InjectText refuses malformed UTF-8");
        info.structSize = sizeof(info) - 1;
        Check(api->InjectText("a", &info) == kCk2KeybindInject_Faulted &&
                  std::strcmp(api->LastError(), "invalid inject info struct") == 0,
              "InjectText refuses a short info struct");

        Ck2KeybindMouseInfo mouseInfo{};
        mouseInfo.structSize = sizeof(mouseInfo);
        Check(api->InjectMouse(1, 2, kCk2KeybindMouseAction_Click, kCk2KeybindMouseButton_Left,
                               1, 0, nullptr) == kCk2KeybindInject_Unavailable &&
                  std::strcmp(api->LastError(), "the render grid is not known yet") == 0,
              "InjectMouse fails closed with Unavailable before a render frame is sampled");
        Check(api->InjectMouse(1, 2, 9, kCk2KeybindMouseButton_Left, 1, 0, nullptr) ==
                      kCk2KeybindInject_InvalidPointer &&
                  std::strcmp(api->LastError(), "invalid mouse action") == 0,
              "InjectMouse refuses an unknown mouse action");
        Check(api->InjectMouse(1, 2, kCk2KeybindMouseAction_Click, 9, 1, 0, nullptr) ==
                      kCk2KeybindInject_InvalidPointer &&
                  std::strcmp(api->LastError(), "invalid mouse button") == 0,
              "InjectMouse refuses an unknown mouse button");
        Check(api->InjectMouse(1, 2, kCk2KeybindMouseAction_Click,
                               kCk2KeybindMouseButton_Left, 0, 0, nullptr) ==
                      kCk2KeybindInject_InvalidPointer &&
                  std::strcmp(api->LastError(), "clicks must be between 1 and 8") == 0,
              "InjectMouse refuses zero clicks");
        Check(api->InjectMouse(1, 2, kCk2KeybindMouseAction_Click,
                               kCk2KeybindMouseButton_Left, 1, 33, nullptr) ==
                      kCk2KeybindInject_InvalidPointer &&
                  std::strcmp(api->LastError(), "wheel delta is out of range (-32..32)") == 0,
              "InjectMouse refuses an out-of-range wheel delta");
        Check(api->InjectMouse(1, 2, kCk2KeybindMouseAction_Wheel,
                               kCk2KeybindMouseButton_Left, 1, 0, nullptr) ==
                      kCk2KeybindInject_InvalidPointer &&
                  std::strcmp(api->LastError(), "wheel delta is required") == 0,
              "InjectMouse refuses a wheel without a delta");
        mouseInfo.structSize = sizeof(mouseInfo) - 1;
        Check(api->InjectMouse(1, 2, kCk2KeybindMouseAction_Click,
                               kCk2KeybindMouseButton_Left, 1, 0, &mouseInfo) ==
                      kCk2KeybindInject_Faulted &&
                  std::strcmp(api->LastError(), "invalid inject info struct") == 0,
              "InjectMouse refuses a short info struct");
        mouseInfo.structSize = sizeof(mouseInfo);
    }

    const std::wstring configPath =
        activeDir.wstring() + L"\\ck2se\\config\\keybinds.json";
    Check(api->SetChord("mapmode_realms.shortcut", "Y") == kCk2KeybindResult_Ok &&
              api->LastError()[0] == '\0',
          "SetChord accepts a valid override");
    {
        const std::string file = ReadFileBytes(configPath);
        Check(fs::exists(configPath) && file.find("\"version\": 1") != std::string::npos &&
                  file.find("\"toggle\": \"F10\"") != std::string::npos &&
                  file.find("\"mapmode_realms.shortcut\": \"Y\"") != std::string::npos,
              "SetChord writes keybinds.json under the active user dir");
    }
    {
        Ck2KeybindActionInfo info{};
        info.structSize = sizeof(info);
        const std::uint32_t index = FindActionById(api, "mapmode_realms.shortcut");
        Check(api->ActionAt(index, &info) == 1 &&
                  std::strcmp(info.currentChord, "Y") == 0 && info.isOverride == 1 &&
                  std::strcmp(info.defaultChord, "W") == 0,
              "ActionAt reflects the override");
    }
    Check(api->ResetChord("mapmode_realms.shortcut") == kCk2KeybindResult_Ok,
          "ResetChord succeeds");
    {
        Ck2KeybindActionInfo info{};
        info.structSize = sizeof(info);
        const std::uint32_t index = FindActionById(api, "mapmode_realms.shortcut");
        Check(api->ActionAt(index, &info) == 1 &&
                  std::strcmp(info.currentChord, "W") == 0 && info.isOverride == 0,
              "ResetChord returns the action to its default");
        Check(ReadFileBytes(configPath).find("\"overrides\": {}") != std::string::npos,
              "ResetChord writes a clean overrides object");
    }
    Check(api->SetChord("MAPMODE_REALMS.SHORTCUT", "Y") == kCk2KeybindResult_Ok,
          "SetChord looks up action ids case-insensitively");
    {
        Ck2KeybindActionInfo info{};
        info.structSize = sizeof(info);
        Check(api->ActionAt(FindActionById(api, "mapmode_realms.shortcut"), &info) == 1 &&
                  std::strcmp(info.currentChord, "Y") == 0 && info.isOverride == 1,
              "the case-insensitive SetChord stores the canonical action override");
    }
    Check(api->ResetChord("MAPMODE_REALMS.SHORTCUT") == kCk2KeybindResult_Ok &&
              api->ResetAll() == kCk2KeybindResult_Ok,
          "ResetChord and ResetAll accept and succeed");
    {
        Ck2KeybindActionInfo info{};
        info.structSize = sizeof(info);
        Check(api->ActionAt(FindActionById(api, "mapmode_realms.shortcut"), &info) == 1 &&
                  std::strcmp(info.currentChord, "W") == 0 && info.isOverride == 0,
              "ResetAll clears the override");
    }

    Check(api->SetChord("nope", "A") == kCk2KeybindResult_NotFound &&
              api->LastError() != nullptr &&
              std::strcmp(api->LastError(), "unknown action 'nope'") == 0,
          "SetChord refuses an unknown action with the exact text");
    Check(api->ResetChord("nope") == kCk2KeybindResult_NotFound &&
              std::strcmp(api->LastError(), "unknown action 'nope'") == 0,
          "ResetChord refuses an unknown action with the exact text");
    Check(api->SetChord("mapmode_realms.shortcut", "WIN+V") ==
                  kCk2KeybindResult_InvalidChord &&
              std::strcmp(api->LastError(), "invalid chord: unknown modifier 'WIN'") == 0,
          "SetChord reports the exact chord validation error");
    Check(api->SetChord("mapmode_realms.shortcut", "F10") == kCk2KeybindResult_Reserved &&
              std::strcmp(api->LastError(), "reserved: 'F10' is the menu toggle") == 0,
          "SetChord reports the exact reserved toggle error");
    Check(api->SetChord(nullptr, "A") == kCk2KeybindResult_NotFound,
          "SetChord refuses a null action id");
    Check(api->SetChord("mapmode_realms.shortcut", nullptr) ==
              kCk2KeybindResult_InvalidChord,
          "SetChord refuses a null chord");

    {
        char buffer[48] = {};
        Check(api->ToggleChord(buffer, sizeof(buffer)) == 1 &&
                  std::strcmp(buffer, "F10") == 0,
              "ToggleChord copies the default toggle chord");
        char exact[4] = {};
        Check(api->ToggleChord(exact, sizeof(exact)) == 1 &&
                  std::strcmp(exact, "F10") == 0,
              "ToggleChord accepts the exact capacity");
        char shortBuffer[3] = {};
        Check(api->ToggleChord(shortBuffer, sizeof(shortBuffer)) == 0,
              "ToggleChord refuses a short buffer");
        Check(api->ToggleChord(nullptr, 4) == 0, "ToggleChord refuses a null buffer");
    }

    Check(api->MenuOpen() == 0, "MenuOpen starts false");
    Check(api->SetMenuOpen(1) == 1 && api->MenuOpen() == 1,
          "SetMenuOpen(true) returns the accepted state");
    Check(api->SetMenuOpen(0) == 0 && api->MenuOpen() == 0,
          "SetMenuOpen(false) returns the accepted state");

    CallbackState callbackState;
    Ck2KeybindCallbacks callbacks{};
    callbacks.version = CK2KEYBIND_CALLBACKS_VERSION;
    callbacks.structSize = sizeof(callbacks);
    callbacks.user = &callbackState;
    callbacks.toggleRequested = &OnToggle;
    callbacks.captureCompleted = &OnCapture;
    callbacks.actionTriggered = &OnAction;
    callbacks.bindingsChanged = &OnBindingsChanged;
    Check(api->SetCallbacks(&callbacks) == 1, "SetCallbacks accepts callbacks version 3");
    Check(api->SetCallbacks(nullptr) == 0, "SetCallbacks refuses null");
    {
        Ck2KeybindCallbacks invalid = callbacks;
        invalid.version = CK2KEYBIND_CALLBACKS_VERSION + 1;
        Check(api->SetCallbacks(&invalid) == 0, "SetCallbacks refuses an unknown version");
        invalid = callbacks;
        invalid.structSize = sizeof(Ck2KeybindCallbacks) - 1;
        Check(api->SetCallbacks(&invalid) == 0, "SetCallbacks refuses a short v3 struct");
        CallbacksV2 v2{};
        v2.version = 2;
        v2.structSize = sizeof(CallbacksV2);
        v2.user = &callbackState;
        v2.toggleRequested = &OnToggle;
        v2.captureCompleted = &OnCapture;
        v2.actionTriggered = &OnAction;
        Check(api->SetCallbacks(reinterpret_cast<const Ck2KeybindCallbacks*>(&v2)) == 1,
              "SetCallbacks accepts callbacks version 2");
        CallbacksV2 shortV2 = v2;
        shortV2.structSize = sizeof(CallbacksV2) - 1;
        Check(api->SetCallbacks(reinterpret_cast<const Ck2KeybindCallbacks*>(&shortV2)) == 0,
              "SetCallbacks refuses a short v2 struct");
        CallbacksV1 v1{};
        v1.version = 1;
        v1.structSize = sizeof(CallbacksV1);
        v1.user = &callbackState;
        v1.toggleRequested = &OnToggle;
        v1.captureCompleted = &OnCapture;
        Check(api->SetCallbacks(reinterpret_cast<const Ck2KeybindCallbacks*>(&v1)) == 1,
              "SetCallbacks accepts callbacks version 1");
        CallbacksV1 shortV1 = v1;
        shortV1.structSize = sizeof(CallbacksV1) - 1;
        Check(api->SetCallbacks(reinterpret_cast<const Ck2KeybindCallbacks*>(&shortV1)) == 0,
              "SetCallbacks refuses a short v1 struct");
    }

    {
        Ck2KeybindCustomAction action{};
        action.structSize = sizeof(action);
        action.id = "keybindtest_fire";
        action.modId = "keybindtest";
        action.label = "Fire";
        action.defaultChord = "CTRL+ALT+K";
        ClearLogs();
        Check(api->RegisterCustomAction(&action) == kCk2KeybindResult_NotAllowed &&
                  HasLog("refused"),
              "callbacks version 1 refuses RegisterCustomAction NotAllowed");
    }
    Check(api->SetCallbacks(&callbacks) == 1, "SetCallbacks reinstalls callbacks version 3");

    {
        Ck2KeybindCustomAction action{};
        action.structSize = sizeof(action);
        action.id = "keybindtest_fire";
        action.modId = "keybindtest";
        action.label = "Fire";
        action.defaultChord = "CTRL+ALT+K";
        ClearLogs();
        Check(api->RegisterCustomAction(&action) == kCk2KeybindResult_Ok &&
                  api->ActionCount() == 108,
              "RegisterCustomAction accepts a valid mod action");
        Ck2KeybindActionInfo info{};
        info.structSize = sizeof(info);
        Check(api->ActionAt(107, &info) == 1 && info.kind == kCk2KeybindKind_Mod &&
                  std::strcmp(info.id, "keybindtest_fire") == 0 &&
                  std::strcmp(info.group, "keybindtest") == 0 &&
                  std::strcmp(info.label, "Fire") == 0 &&
                  std::strcmp(info.defaultChord, "CTRL+ALT+K") == 0 &&
                  std::strcmp(info.currentChord, "CTRL+ALT+K") == 0 &&
                  info.isOverride == 0 && info.divergent == 0 &&
                  info.declarationCount == 0 &&
                  std::strcmp(info.property, "custom") == 0 &&
                  std::strcmp(info.source, "keybindtest") == 0,
              "ActionAt reports the Mod action kind, source and group");
        ClearLogs();
        Check(api->RegisterCustomAction(&action) == kCk2KeybindResult_Duplicate &&
                  api->ActionCount() == 108 && api->LastError() != nullptr &&
                  std::string(api->LastError()).find("duplicate action 'keybindtest_fire'") !=
                      std::string::npos &&
                  HasLog("duplicate"),
              "a duplicate custom action is refused Duplicate with one log line");
    }
    {
        Ck2KeybindCustomAction action{};
        action.structSize = sizeof(action);
        action.id = "keybindtest_badchord";
        action.modId = "keybindtest";
        action.label = "Bad";
        action.defaultChord = "WIN+K";
        Check(api->RegisterCustomAction(&action) == kCk2KeybindResult_InvalidChord &&
                  api->LastError() != nullptr &&
                  std::strcmp(api->LastError(), "invalid chord: unknown modifier 'WIN'") == 0,
              "RegisterCustomAction reports the exact chord validation error");
        action.id = "keybindtest_reserved";
        action.defaultChord = "F10";
        Check(api->RegisterCustomAction(&action) == kCk2KeybindResult_Reserved &&
                  std::strcmp(api->LastError(), "reserved: 'F10' is the menu toggle") == 0,
              "RegisterCustomAction refuses the reserved toggle chord");
        action.id = "other_fire";
        action.modId = "keybindtest";
        action.defaultChord = "";
        Check(api->RegisterCustomAction(&action) == kCk2KeybindResult_NotAllowed,
              "RegisterCustomAction refuses a wrong mod prefix");
        action.id = "KeybindTest_Upper";
        action.modId = "keybindtest";
        Check(api->RegisterCustomAction(&action) == kCk2KeybindResult_NotAllowed,
              "RegisterCustomAction refuses an upper-case id");
        action.id = nullptr;
        Check(api->RegisterCustomAction(&action) == kCk2KeybindResult_NotAllowed,
              "RegisterCustomAction refuses a null id");
        action.id = "keybindtest_shortstruct";
        action.structSize = sizeof(action) - 1;
        Check(api->RegisterCustomAction(&action) == kCk2KeybindResult_NotAllowed,
              "RegisterCustomAction refuses a short structSize");
        Check(api->RegisterCustomAction(nullptr) == kCk2KeybindResult_NotAllowed,
              "RegisterCustomAction refuses a null struct");
    }
    Check(api->SetChord("keybindtest_fire", "CTRL+ALT+J") == kCk2KeybindResult_Ok,
          "a custom action can be rebound through SetChord");
    Check(ReadFileBytes(configPath).find("\"keybindtest_fire\": \"CTRL+ALT+J\"") !=
              std::string::npos,
          "the custom action override is persisted by id");
    Check(api->ResetChord("keybindtest_fire") == kCk2KeybindResult_Ok,
          "a custom action reset succeeds");
    {
        Ck2KeybindActionInfo info{};
        info.structSize = sizeof(info);
        Check(api->ActionAt(107, &info) == 1 &&
                  std::strcmp(info.currentChord, "CTRL+ALT+K") == 0 && info.isOverride == 0,
              "reset returns the custom action to its registered default");
    }

    Check(api->BeginCapture("mapmode_realms.shortcut") == kCk2KeybindResult_NotAllowed,
          "BeginCapture is refused while the menu is closed");
    api->SetMenuOpen(1);
    Check(api->BeginCapture("nope") == kCk2KeybindResult_NotFound,
          "BeginCapture refuses an unknown action");
    callbackState = CallbackState{};
    Check(api->BeginCapture("mapmode_realms.shortcut") == kCk2KeybindResult_Ok,
          "BeginCapture arms capture while the menu is open");
    Check(api->BeginCapture("mapmode_dynasties.shortcut") == kCk2KeybindResult_CaptureBusy,
          "a second BeginCapture is CaptureBusy");
    api->CancelCapture();
    Check(callbackState.captureCount == 1 &&
              callbackState.captureAction == "mapmode_realms.shortcut" &&
              callbackState.captureChord.empty() &&
              callbackState.captureResult == kCk2KeybindCapture_Cancelled,
          "CancelCapture reports Cancelled with an empty chord");
    callbackState = CallbackState{};
    Check(api->BeginCapture("mapmode_realms.shortcut") == kCk2KeybindResult_Ok,
          "BeginCapture arms capture again");
    Check(api->SetMenuOpen(0) == 0 && api->MenuOpen() == 0 && callbackState.captureCount == 1 &&
              callbackState.captureAction == "mapmode_realms.shortcut" &&
              callbackState.captureChord.empty() &&
              callbackState.captureResult == kCk2KeybindCapture_Cancelled,
          "closing the menu cancels an armed capture");

    Check(api->SetMenuOpen(0) == 0, "the menu closes cleanly");
    {
        const std::string newer =
            "{\"version\": 2, \"toggle\": \"CTRL+X\", "
            "\"overrides\": {\"mapmode_realms.shortcut\": \"Y\"}}\n";
        {
            std::ofstream file(std::filesystem::path(configPath), std::ios::binary);
            file << newer;
        }
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load accepts a version-2 config file");
        Check(HasLog("newer than 1"), "Load logs the newer config version");
        {
            Ck2KeybindActionInfo info{};
            info.structSize = sizeof(info);
            const std::uint32_t index = FindActionById(api, "mapmode_realms.shortcut");
            Check(api->ActionAt(index, &info) == 1 &&
                      std::strcmp(info.currentChord, "W") == 0 && info.isOverride == 0,
                  "a version-2 config loads no overrides");
        }
        Check(api->SetChord("mapmode_realms.shortcut", "Y") == kCk2KeybindResult_Ok,
              "SetChord still applies in memory next to a version-2 file");
        Check(ReadFileBytes(configPath) == newer && HasLog("not overwriting"),
              "a version-2 keybinds.json is left untouched by later edits");
        {
            Ck2KeybindActionInfo info{};
            info.structSize = sizeof(info);
            Check(api->ActionAt(FindActionById(api, "mapmode_realms.shortcut"), &info) == 1 &&
                      std::strcmp(info.currentChord, "Y") == 0 && info.isOverride == 1,
                  "the in-memory change is kept when the config file is not written");
        }
    }
    {
        g_userDirectoryV1 = true;
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load succeeds with a UserDirectory v1 interface");
        g_userDirectoryV1 = false;
        Check(HasLog("load: keybind config") && HasLog("user_base"),
              "a v1 user directory falls back to GetUserDirectory");
        Check(api->SetChord("mapmode_realms.shortcut", "Y") == kCk2KeybindResult_Ok,
              "SetChord works with the v1 fallback path");
        Check(fs::exists(baseDir / L"ck2se" / L"config" / L"keybinds.json"),
              "the v1 fallback writes under the base user directory");
        Check(ReadFileBytes(baseDir / L"keybind.txt") == "legacy content\n",
              "the v1 fallback still leaves legacy keybind.txt alone");
    }
    {
        g_activeDirectoryUnavailable = true;
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load succeeds when GetActiveUserDirectory answers 0");
        g_activeDirectoryUnavailable = false;
        Check(HasLog("load: keybind config") && HasLog("user_base"),
              "an empty active directory falls back to the base user directory");
    }
    {
        g_hookInstallSucceeds = true;
        g_hookIdsRequested.clear();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load succeeds when the trampoline installs hooks");
        bool allSeven = true;
        for (const std::uint64_t id : {24172ull, 12049ull, 24152ull, 22606ull, 22702ull,
                                       23031ull, 22318ull}) {
            if (std::find(g_hookIdsRequested.begin(), g_hookIdsRequested.end(), id) ==
                g_hookIdsRequested.end()) {
                allSeven = false;
            }
        }
        Check(allSeven && HasLog("hooked: event pump (id 24172") &&
                  HasLog("hooked: guiButton shortcut matcher (id 24152") &&
                  HasLog("hooked: checkbox shortcut matcher (id 22606") &&
                  HasLog("hooked: F10/F11 key poll (id 12049") &&
                  HasLog("hooked: GUI key dispatch gate (id 22702") &&
                  HasLog("hooked: mouse position getter (id 23031") &&
                  HasLog("hooked: Present wrapper (id 22318") &&
                  HasLog("armed:") && !HasLog("refusal: hook id"),
              "installed hooks log their hooked lines and the armed summary");
        {
            Check(g_mouseGetterDetour != nullptr && g_presentDetour != nullptr,
                  "the mouse getter and Present detours were captured");
            int out[2] = {};
            const auto getter =
                reinterpret_cast<int* (*)(int*)>(g_mouseGetterDetour);
            const int* result = g_mouseGetterDetour != nullptr ? getter(out) : nullptr;
            Check(result == out && out[0] == 11 && out[1] == 22 && g_mouseGetterCalls == 1,
                  "the mouse getter detour calls its trampoline when no pointer is active");
            struct FakeGraphics {
                unsigned char pad[0x1d8];
                int width;
                int height;
            } graphics{};
            graphics.width = 2560;
            graphics.height = 1080;
            const auto present = reinterpret_cast<void (*)(void*)>(g_presentDetour);
            if (present != nullptr) present(&graphics);
            Check(g_presentCalls == 1, "the Present detour calls its trampoline and samples size");
            Ck2KeybindMouseInfo mouseInfo{};
            mouseInfo.structSize = sizeof(mouseInfo);
            Check(api->InjectMouse(2560, 0, kCk2KeybindMouseAction_Click,
                                   kCk2KeybindMouseButton_Left, 1, 0, &mouseInfo) ==
                          kCk2KeybindInject_OutOfBounds &&
                      std::strcmp(api->LastError(),
                                  "point (2560,0) is outside the render area 2560x1080") == 0,
                  "InjectMouse refuses a coordinate outside the sampled render grid");
            Check(api->InjectMouse(10, 20, kCk2KeybindMouseAction_Click,
                                   kCk2KeybindMouseButton_Left, 1, 0, &mouseInfo) ==
                          kCk2KeybindInject_Unavailable &&
                      std::strcmp(api->LastError(),
                                  "the SDL_GetMouseState hook is unavailable") == 0,
                  "InjectMouse fails closed when the SDL_GetMouseState seam is unresolved");
        }
        g_hookInstallSucceeds = false;
    }
    {
        const fs::path reloadBase = root / L"reload_base";
        const fs::path reloadActive = root / L"reload_active";
        fs::create_directories(reloadBase, ec);
        fs::create_directories(reloadActive / L"ck2se" / L"config", ec);
        {
            std::ofstream file(reloadActive / L"ck2se" / L"config" / L"keybinds.json",
                               std::ios::binary);
            file << "{\"version\": 1, \"toggle\": \"F10\", "
                    "\"overrides\": {\"mapmode_realms.shortcut\": \"Y\"}}\n";
        }
        const std::string savedBase = g_baseUserDirUtf8;
        const std::string savedActive = g_activeUserDirUtf8;
        g_baseUserDirUtf8 = ToUtf8(reloadBase.wstring());
        g_activeUserDirUtf8 = g_baseUserDirUtf8;
        g_pumpDetour = nullptr;
        g_hookInstallSucceeds = true;
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load succeeds before the active user directory changes");
        g_hookInstallSucceeds = false;
        {
            Ck2KeybindActionInfo info{};
            info.structSize = sizeof(info);
            Check(api->ActionAt(FindActionById(api, "mapmode_realms.shortcut"), &info) == 1 &&
                      std::strcmp(info.currentChord, "W") == 0 && info.isOverride == 0,
                  "reload: before the directory change the action reports the default");
        }
        callbackState = CallbackState{};
        Ck2KeybindCallbacks reloadCallbacks{};
        reloadCallbacks.version = CK2KEYBIND_CALLBACKS_VERSION;
        reloadCallbacks.structSize = sizeof(reloadCallbacks);
        reloadCallbacks.user = &callbackState;
        reloadCallbacks.bindingsChanged = &OnBindingsChanged;
        Check(api->SetCallbacks(&reloadCallbacks) == 1,
              "reload: callbacks version 3 accepted before the directory change");
        g_activeUserDirUtf8 = ToUtf8(reloadActive.wstring());
        Check(g_pumpDetour != nullptr, "reload: the pump hook detour was captured");
        if (g_pumpDetour != nullptr) {
            auto pump = reinterpret_cast<unsigned long long (*)(void*, void*, void*)>(
                g_pumpDetour);
            pump(nullptr, nullptr, nullptr);
        }
        Check(HasLog("active user directory changed") && HasLog("reload_active"),
              "reload: the pump tick reloads keybinds.json from the changed active directory");
        Check(callbackState.bindingsChangedCount == 1,
              "reload: bindingsChanged fires once for the config reload");
        {
            Ck2KeybindActionInfo info{};
            info.structSize = sizeof(info);
            Check(api->ActionAt(FindActionById(api, "mapmode_realms.shortcut"), &info) == 1 &&
                      std::strcmp(info.currentChord, "Y") == 0 && info.isOverride == 1,
                  "reload: after the reload the action reflects the active directory override");
        }
        g_baseUserDirUtf8 = savedBase;
        g_activeUserDirUtf8 = savedActive;
    }
    fs::remove_all(root, ec);
    std::printf("%d check(s), %d failure(s)\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
