// Game-free harness for enginefixes.dll: version data export, load refusals, ABI shape
// and load against a fake CK2SE interface host with config and log checks.
#include "ck2se_plugin_api.h"

#include <windows.h>

#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <utility>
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

struct LogEntry {
    std::uint32_t level = 0;
    std::string text;
};

std::vector<LogEntry> g_logs;
std::string g_lastLog;

bool HasLog(const std::string& needle) {
    for (const LogEntry& entry : g_logs) {
        if (entry.text.find(needle) != std::string::npos) return true;
    }
    return false;
}

int CountLevelLogs(std::uint32_t level) {
    int count = 0;
    for (const LogEntry& entry : g_logs) {
        if (entry.level == level) ++count;
    }
    return count;
}

void ClearLogs() {
    g_lastLog.clear();
    g_logs.clear();
}

void FakeLog(PluginHandle plugin, std::uint32_t level, const char* format, ...) {
    (void)plugin;
    char buffer[2048];
    va_list args;
    va_start(args, format);
    const int written = std::vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    if (written < 0) return;
    buffer[sizeof(buffer) - 1] = '\0';
    g_lastLog = buffer;
    g_logs.push_back(LogEntry{level, g_lastLog});
}

int g_installByIdCalls = 0;
int g_installByAddressCalls = 0;
int g_uninstallCalls = 0;
int g_lookupByIdCalls = 0;
std::vector<std::uint64_t> g_installedIds;
std::vector<std::uint64_t> g_lookupIds;
bool g_installByIdSucceeds = true;
std::uint64_t g_refusedInstallId = 0;
std::uint64_t g_nullTrampolineId = 0;
std::uint64_t g_deniedDataId = 0;
std::uint32_t g_hookToken = 0;
alignas(8) std::uintptr_t g_fakeDataSlot = 0;

constexpr std::uint64_t kIdEventPump = 24172ull;
constexpr std::uint64_t kIdMouseGetter = 23031ull;
constexpr std::uint64_t kIdSdlWindow = 202273ull;
constexpr std::uint64_t kIdGraphics = 202272ull;

void ResetFeatureFakes() {
    g_installByIdCalls = 0;
    g_installByAddressCalls = 0;
    g_uninstallCalls = 0;
    g_lookupByIdCalls = 0;
    g_installedIds.clear();
    g_lookupIds.clear();
    g_installByIdSucceeds = true;
    g_refusedInstallId = 0;
    g_nullTrampolineId = 0;
    g_deniedDataId = 0;
    g_hookToken = 0;
}

bool FakeInstallById(PluginHandle, std::uint64_t id, void* detour, ck2se::HookHandle* out) {
    ++g_installByIdCalls;
    g_installedIds.push_back(id);
    if (!g_installByIdSucceeds || id == g_refusedInstallId) return false;
    if (out != nullptr) {
        out->target = reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x10000ull + id));
        out->detour = detour;
        out->trampoline =
            id == g_nullTrampolineId
                ? nullptr
                : reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x20000ull + id));
        out->id = id;
        out->token = ++g_hookToken;
        out->reserved = 0;
    }
    return true;
}
bool FakeUninstall(PluginHandle, const ck2se::HookHandle*) {
    ++g_uninstallCalls;
    return true;
}
bool FakeInstallByAddress(PluginHandle, void*, void*, ck2se::HookHandle*) {
    ++g_installByAddressCalls;
    return false;
}
std::uintptr_t FakeLookupById(std::uint64_t id) {
    ++g_lookupByIdCalls;
    g_lookupIds.push_back(id);
    if (id == kIdSdlWindow || id == kIdGraphics) {
        if (id == g_deniedDataId) return 0;
        return reinterpret_cast<std::uintptr_t>(&g_fakeDataSlot);
    }
    return 0;
}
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
const Ck2seTrampolineInterface g_trampolineInterfaceV1 = {
    1,
    &FakeInstallById,
    &FakeUninstall,
    nullptr,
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

enum class Missing {
    None,
    QueryInterface,
    Logging,
    Trampoline,
    AddressLibrary,
    UserDirectory,
};

Missing g_missing = Missing::None;
bool g_trampolineV1 = false;

void* FakeQueryInterface(std::uint32_t id) {
    if (g_missing == Missing::QueryInterface) return nullptr;
    if (id == kInterface_Logging && g_missing != Missing::Logging) {
        return const_cast<Ck2seLoggingInterface*>(&g_loggingInterface);
    }
    if (id == kInterface_Trampoline && g_missing != Missing::Trampoline) {
        return const_cast<Ck2seTrampolineInterface*>(
            g_trampolineV1 ? &g_trampolineInterfaceV1 : &g_trampolineInterface);
    }
    if (id == kInterface_AddressLibrary && g_missing != Missing::AddressLibrary) {
        return const_cast<Ck2seAddressLibraryInterface*>(&g_addressLibraryInterface);
    }
    if (id == kInterface_UserDirectory && g_missing != Missing::UserDirectory) {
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

void WriteFileText(const std::filesystem::path& path, const std::string& text) {
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file.write(text.data(), static_cast<std::streamsize>(text.size()));
}

using PluginLoadFn = bool (*)(const Ck2seInterface*);

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::printf("usage: enginefixes_plugin_test.exe <enginefixes.dll>\n");
        return 2;
    }
    const std::wstring dllPath = FromUtf8(argv[1]);
    if (dllPath.empty()) {
        std::printf("FAIL argument path is valid UTF-8\n");
        return 2;
    }

    Check(sizeof(Ck2sePluginVersionData) == 460 &&
              offsetof(Ck2sePluginVersionData, name) == 0x04C &&
              offsetof(Ck2sePluginVersionData, author) == 0x14C &&
              sizeof(Ck2seInterface) == 24 &&
              offsetof(Ck2seInterface, QueryInterface) == 0x08 &&
              offsetof(Ck2seInterface, GetPluginHandle) == 0x10 &&
              sizeof(Ck2seLoggingInterface) == 16 &&
              sizeof(Ck2seTrampolineInterface) == 32 &&
              offsetof(Ck2seTrampolineInterface, InstallByAddress) == 0x18 &&
              sizeof(Ck2seAddressLibraryInterface) == 16 &&
              sizeof(Ck2seUserDirectoryInterface) == 32 &&
              offsetof(Ck2seUserDirectoryInterface, GetActiveUserDirectory) == 0x18,
          "abi: pinned sizes and offsets match the header");

    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path root = fs::current_path() / L"enginefixes_plugin_test_userdir";
    fs::remove_all(root, ec);
    const fs::path baseDir = root / L"user_base";
    const fs::path activeDir = root / L"user_active";
    fs::create_directories(baseDir / L"ck2options", ec);
    fs::create_directories(activeDir / L"ck2options", ec);
    const fs::path activeConfig = activeDir / L"ck2options" / L"enginefixes.json";
    const fs::path baseConfig = baseDir / L"ck2options" / L"enginefixes.json";
    WriteFileText(activeConfig, "{\"version\": 1, \"high_dpi\": false, \"resizable_window\": true}\n");
    WriteFileText(baseConfig, "{\"version\": 1, \"high_dpi\": true, \"resizable_window\": false}\n");
    g_baseUserDirUtf8 = ToUtf8(baseDir.wstring());
    g_activeUserDirUtf8 = ToUtf8(activeDir.wstring());

    HMODULE module = LoadLibraryW(dllPath.c_str());
    Check(module != nullptr, "enginefixes.dll loads");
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
        Check(std::strcmp(version->name, "EngineFixes") == 0,
              "plugin names itself EngineFixes");
        Check(std::strcmp(version->author, "CK2SE contributors") == 0,
              "plugin declares the CK2SE contributors author");
        Check(version->minimumCk2seVersion <= kCk2seVersion,
              "minimum CK2SE version is not newer than this core");
        Check(version->compatibleBuilds[0] == kCk2RuntimeVersion,
              "plugin declares compatibility with CK2 3.3.3.0");
        Check(version->pluginVersion != 0, "plugin declares its own version");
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
        Ck2seInterface apiIn = MakeInterface();
        apiIn.GetPluginHandle = nullptr;
        Check(!load(&apiIn), "Load refuses an interface table without GetPluginHandle");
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
        g_trampolineV1 = true;
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(!load(&apiIn), "Load refuses a trampoline older than v2");
        Check(HasLog("trampoline"), "Load logs the refused Trampoline version");
        g_trampolineV1 = false;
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
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        const bool loadedOk = load(&apiIn);
        Check(loadedOk, "Load succeeds with Logging, Trampoline v2 and AddressLibrary");
        Check(g_installByIdCalls == 2 &&
                  g_installedIds.size() == 2 && g_installedIds[0] == kIdEventPump &&
                  g_installedIds[1] == kIdMouseGetter,
              "resizable_window=on installs the event pump and mouse getter hooks by CK2AL id");
        Check(g_installByAddressCalls == 0, "the resize feature installs no by-address hooks");
        Check(g_lookupByIdCalls == 2 && g_lookupIds.size() == 2 &&
                  g_lookupIds[0] == kIdSdlWindow && g_lookupIds[1] == kIdGraphics,
              "resizable_window=on resolves the sdl_window and graphics data ids");
        Check(HasLog("load: enginefixes config") &&
                  HasLog(ToUtf8(activeDir.wstring()) + "\\ck2options\\enginefixes.json"),
              "Load logs the active user directory config path");
        Check(HasLog("high_dpi=off") && HasLog("resizable_window=on") &&
                  HasLog("window_mouse_remap=on"),
              "Load logs each feature's effective state from the config");
        Check(HasLog("hooked: event pump") && HasLog("hooked: mouse getter") &&
                  HasLog("window: armed"),
              "Load logs both hooks and the armed line for the resizable window");
        Check(CountLevelLogs(kLogLevel_Warn) == 0 && CountLevelLogs(kLogLevel_Error) == 0,
              "a valid config with both hooks logs no warnings or errors");
        Check(HasLog("load: enginefixes ready") &&
                  g_lastLog == "load: enginefixes ready",
              "Load logs readiness as its last line");
    }

    {
        WriteFileText(activeConfig,
                      "{\"version\": 1, \"high_dpi\": false, \"resizable_window\": true, "
                      "\"window_mouse_remap\": false}\n");
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load succeeds with window_mouse_remap=false");
        Check(g_installByIdCalls == 1 && g_installedIds.size() == 1 &&
                  g_installedIds[0] == kIdEventPump,
              "window_mouse_remap=false installs only the event pump hook");
        Check(g_lookupByIdCalls == 1 && g_lookupIds.size() == 1 &&
                  g_lookupIds[0] == kIdSdlWindow,
              "window_mouse_remap=false does not resolve the graphics data id");
        Check(HasLog("window_mouse_remap=off") && HasLog("hooked: event pump") &&
                  !HasLog("hooked: mouse getter") && HasLog("window: armed"),
              "window_mouse_remap=false logs the pump hook and skips the mouse getter");
        Check(CountLevelLogs(kLogLevel_Warn) == 0 && CountLevelLogs(kLogLevel_Error) == 0,
              "window_mouse_remap=false logs no warnings or errors");
    }

    {
        WriteFileText(activeConfig,
                      "{\"version\": 1, \"high_dpi\": false, \"resizable_window\": false}\n");
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load succeeds with resizable_window=false");
        Check(g_installByIdCalls == 0 && g_lookupByIdCalls == 0 && g_uninstallCalls == 0,
              "resizable_window=false requests no hooks and no address lookups");
        Check(HasLog("resizable_window=off") && HasLog("no resize hooks"),
              "resizable_window=false logs that no resize hooks are installed");
        Check(CountLevelLogs(kLogLevel_Warn) == 0 && CountLevelLogs(kLogLevel_Error) == 0,
              "resizable_window=false logs no warnings or errors");
    }

    WriteFileText(activeConfig, "{\"version\": 1, \"high_dpi\": false, \"resizable_window\": true}\n");
    {
        ResetFeatureFakes();
        g_installByIdSucceeds = false;
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load still succeeds when the event pump hook is refused");
        Check(g_installByIdCalls == 1 && g_installedIds.size() == 1 &&
                  g_installedIds[0] == kIdEventPump,
              "a refused pump hook stops the feature without requesting the mouse hook");
        Check(g_uninstallCalls == 0, "nothing is uninstalled when the first hook is refused");
        Check(CountLevelLogs(kLogLevel_Error) == 1 && HasLog("event pump") &&
                  HasLog("refused"),
              "a refused pump hook logs one refusal line naming the hook");
        Check(!HasLog("hooked:") && !HasLog("window: armed"),
              "a refused pump hook leaves the resizable window inert");
        Check(g_lastLog == "load: enginefixes ready",
              "the readiness line is last after a refused pump hook");
    }

    {
        ResetFeatureFakes();
        g_deniedDataId = kIdSdlWindow;
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load still succeeds when the sdl_window data id is missing");
        Check(g_lookupByIdCalls == 1 && g_installByIdCalls == 0,
              "a missing sdl_window id stops the feature before any hook request");
        Check(CountLevelLogs(kLogLevel_Error) == 1 && HasLog("sdl_window") &&
                  HasLog("inert"),
              "a missing sdl_window id logs one refusal line naming the id");
        Check(!HasLog("hooked:") && !HasLog("window: armed"),
              "a missing sdl_window id leaves the resizable window inert");
    }

    {
        ResetFeatureFakes();
        g_deniedDataId = kIdGraphics;
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load still succeeds when the graphics data id is missing");
        Check(g_lookupByIdCalls == 2 && g_installByIdCalls == 0,
              "a missing graphics id stops the mouse remap before any hook request");
        Check(CountLevelLogs(kLogLevel_Error) == 1 && HasLog("graphics") && HasLog("inert"),
              "a missing graphics id logs one refusal line naming the id");
        Check(!HasLog("hooked:") && !HasLog("window: armed"),
              "a missing graphics id leaves the resizable window inert");
    }

    {
        ResetFeatureFakes();
        g_refusedInstallId = kIdMouseGetter;
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load still succeeds when the mouse getter hook is refused");
        Check(g_installByIdCalls == 2 && g_installedIds.size() == 2 &&
                  g_installedIds[1] == kIdMouseGetter && g_uninstallCalls == 1,
              "a refused mouse hook rolls back the pump hook");
        Check(CountLevelLogs(kLogLevel_Error) == 1 && HasLog("mouse getter") &&
                  HasLog("refused"),
              "a refused mouse hook logs one refusal line naming the hook");
        Check(!HasLog("hooked:") && !HasLog("window: armed"),
              "a refused mouse hook leaves the resizable window inert");
        Check(g_lastLog == "load: enginefixes ready",
              "the readiness line is last after a refused mouse hook");
    }

    {
        ResetFeatureFakes();
        g_nullTrampolineId = kIdEventPump;
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load still succeeds when the event pump hook has no trampoline");
        Check(g_installByIdCalls == 1 && g_uninstallCalls == 1,
              "a pump hook without a trampoline is uninstalled before the mouse hook is requested");
        Check(CountLevelLogs(kLogLevel_Error) == 1 && HasLog("event pump") &&
                  HasLog("no trampoline"),
              "a pump hook without a trampoline logs one refusal line naming the hook");
        Check(!HasLog("hooked:") && !HasLog("window: armed"),
              "a pump hook without a trampoline leaves the resizable window inert");
        Check(g_lastLog == "load: enginefixes ready",
              "the readiness line is last after a pump hook without a trampoline");
    }

    {
        ResetFeatureFakes();
        g_nullTrampolineId = kIdMouseGetter;
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load still succeeds when the mouse getter hook has no trampoline");
        Check(g_installByIdCalls == 2 && g_uninstallCalls == 2,
              "a mouse hook without a trampoline rolls back both hooks");
        Check(CountLevelLogs(kLogLevel_Error) == 1 && HasLog("mouse getter") &&
                  HasLog("no trampoline"),
              "a mouse hook without a trampoline logs one refusal line naming the hook");
        Check(!HasLog("hooked:") && !HasLog("window: armed"),
              "a mouse hook without a trampoline leaves the resizable window inert");
        Check(g_lastLog == "load: enginefixes ready",
              "the readiness line is last after a mouse hook without a trampoline");
    }

    {
        fs::remove(activeConfig, ec);
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load succeeds when the config file is missing");
        Check(HasLog("load: enginefixes config") && HasLog("high_dpi=on") &&
                  HasLog("resizable_window=on") && HasLog("window_mouse_remap=on") &&
                  CountLevelLogs(kLogLevel_Warn) == 0 && CountLevelLogs(kLogLevel_Error) == 0,
              "a missing config uses defaults silently");
        Check(g_installByIdCalls == 2,
              "the default config enables the resizable window hooks");
        Check(g_lastLog == "load: enginefixes ready",
              "the readiness line is last after a missing config");
    }

    {
        WriteFileText(activeConfig, "{not json");
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load succeeds with malformed config JSON");
        Check(HasLog("malformed JSON") && CountLevelLogs(kLogLevel_Warn) == 1 &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "a malformed config logs one warning naming the reason");
        Check(HasLog("high_dpi=on") && HasLog("resizable_window=on") &&
                  HasLog("window_mouse_remap=on") && g_installByIdCalls == 2,
              "a malformed config falls back to all defaults");
        Check(g_lastLog == "load: enginefixes ready",
              "the readiness line is last after a malformed config");
    }
    WriteFileText(activeConfig, "{\"version\": 1, \"high_dpi\": false, \"resizable_window\": true}\n");

    {
        ResetFeatureFakes();
        g_userDirectoryV1 = true;
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load succeeds with a v1 UserDirectory interface");
        Check(HasLog(ToUtf8(baseDir.wstring())) && HasLog("resizable_window=off") &&
                  CountLevelLogs(kLogLevel_Warn) == 0 &&
                  g_installByIdCalls == 0 && g_lookupByIdCalls == 0,
              "a v1 UserDirectory uses the base user directory config path");
        g_userDirectoryV1 = false;
    }
    {
        ResetFeatureFakes();
        g_activeDirectoryUnavailable = true;
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load succeeds when the active user directory is unavailable");
        Check(HasLog(ToUtf8(baseDir.wstring())) && HasLog("resizable_window=off") &&
                  g_installByIdCalls == 0,
              "an empty active directory falls back to the base user directory");
        g_activeDirectoryUnavailable = false;
    }
    {
        ResetFeatureFakes();
        g_missing = Missing::UserDirectory;
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load succeeds when UserDirectory is missing");
        Check(CountLevelLogs(kLogLevel_Warn) == 1 &&
                  HasLog("user directory") && HasLog("fallback"),
              "a missing UserDirectory logs a warning and uses the fallback directory");
        wchar_t localAppData[MAX_PATH] = {};
        const DWORD localAppDataLength =
            GetEnvironmentVariableW(L"LOCALAPPDATA", localAppData, MAX_PATH);
        const std::wstring fallbackDir =
            (localAppDataLength > 0 && localAppDataLength < MAX_PATH)
                ? std::wstring(localAppData, localAppDataLength) + L"\\CK2SE"
                : L".\\CK2SE";
        Check(HasLog("load: enginefixes config") &&
                  HasLog(ToUtf8(fallbackDir) + "\\ck2options\\enginefixes.json"),
              "the fallback config path lives under LOCALAPPDATA\\CK2SE");
        Check(g_lastLog == "load: enginefixes ready",
              "the readiness line is last after the fallback");
        g_missing = Missing::None;
    }

    fs::remove_all(root, ec);
    std::printf("%d check(s), %d failure(s)\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
