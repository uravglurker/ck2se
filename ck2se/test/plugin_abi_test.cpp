#include "ck2se_plugin_api.h"
#include "log.h"
#include "plugin_loader.h"
#include "user_directory.h"

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <type_traits>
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

std::wstring ModulePath() {
    std::vector<wchar_t> buffer(MAX_PATH);
    for (int attempt = 0; attempt < 8; ++attempt) {
        const DWORD length = GetModuleFileNameW(nullptr, buffer.data(),
                                                static_cast<DWORD>(buffer.size()));
        if (length > 0 && length < buffer.size()) {
            return std::wstring(buffer.data(), length);
        }
        buffer.resize(buffer.size() * 2);
    }
    return std::wstring();
}

std::wstring DirName(const std::wstring& path) {
    const std::size_t slash = path.find_last_of(L"\\/");
    if (slash == std::wstring::npos) return std::wstring();
    return path.substr(0, slash);
}

std::string ReadFile(const std::wstring& path) {
    std::ifstream file(path.c_str(), std::ios::binary);
    if (!file) return std::string();
    std::ostringstream contents;
    contents << file.rdbuf();
    return contents.str();
}

std::wstring NewestCoreLog(const std::wstring& userDirectory) {
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path logs = fs::path(userDirectory) / L"ck2se" / L"logs";
    fs::path best;
    fs::file_time_type bestTime{};
    bool found = false;
    for (const auto& entry : fs::directory_iterator(logs, ec)) {
        if (!entry.is_regular_file(ec)) continue;
        const std::wstring name = entry.path().filename().wstring();
        if (name.rfind(L"CK2SE-", 0) != 0 || name.rfind(L"CK2SE-refused-", 0) == 0) continue;
        const fs::file_time_type time = entry.last_write_time(ec);
        if (!found || time >= bestTime) {
            best = entry.path();
            bestTime = time;
            found = true;
        }
    }
    return found ? best.wstring() : std::wstring();
}

bool WriteText(const std::wstring& path, const std::string& text) {
    std::ofstream file(path.c_str(), std::ios::binary | std::ios::trunc);
    if (!file) return false;
    file.write(text.data(), static_cast<std::streamsize>(text.size()));
    return file.good();
}

PluginHandle HandleFromLog(const std::string& log) {
    const std::string marker = "handle = ";
    const std::size_t at = log.find(marker);
    if (at == std::string::npos) return kPluginHandle_Invalid;
    try {
        return static_cast<PluginHandle>(std::stoul(log.substr(at + marker.size())));
    } catch (...) {
        return kPluginHandle_Invalid;
    }
}

bool Contains(const std::string& text, const char* needle) {
    return text.find(needle) != std::string::npos;
}

std::size_t PositionOf(const std::string& text, const char* needle) {
    return text.find(needle);
}

bool Before(const std::string& text, const char* first, const char* second) {
    const std::size_t firstAt = PositionOf(text, first);
    const std::size_t secondAt = PositionOf(text, second);
    return firstAt != std::string::npos && secondAt != std::string::npos && firstAt < secondAt;
}

static_assert(std::is_standard_layout_v<Ck2seInterface>);
static_assert(std::is_trivially_copyable_v<Ck2seInterface>);
static_assert(sizeof(Ck2seInterface) == 24);
static_assert(offsetof(Ck2seInterface, QueryInterface) == 0x08);
static_assert(offsetof(Ck2seInterface, GetPluginHandle) == 0x10);

static_assert(std::is_standard_layout_v<Ck2seLoggingInterface>);
static_assert(std::is_trivially_copyable_v<Ck2seLoggingInterface>);
static_assert(sizeof(Ck2seLoggingInterface) == 16);
static_assert(offsetof(Ck2seLoggingInterface, interfaceVersion) == 0x00);

static_assert(std::is_standard_layout_v<Ck2seMessagingInterface>);
static_assert(std::is_trivially_copyable_v<Ck2seMessagingInterface>);
static_assert(sizeof(Ck2seMessagingInterface) == 24);
static_assert(offsetof(Ck2seMessagingInterface, interfaceVersion) == 0x00);

static_assert(std::is_standard_layout_v<Ck2seMessage>);
static_assert(std::is_trivially_copyable_v<Ck2seMessage>);
static_assert(sizeof(Ck2seMessage) == 24);

static_assert(std::is_standard_layout_v<Ck2sePluginVersionData>);
static_assert(std::is_trivially_copyable_v<Ck2sePluginVersionData>);
static_assert(sizeof(Ck2sePluginVersionData) == 460);

static_assert(std::is_standard_layout_v<Ck2seConfigInterface>);
static_assert(std::is_trivially_copyable_v<Ck2seConfigInterface>);
static_assert(sizeof(Ck2seConfigInterface) == 40);
static_assert(offsetof(Ck2seConfigInterface, interfaceVersion) == 0x00);
static_assert(offsetof(Ck2seConfigInterface, GetString) == 0x08);
static_assert(offsetof(Ck2seConfigInterface, GetInt) == 0x10);
static_assert(offsetof(Ck2seConfigInterface, GetBool) == 0x18);
static_assert(offsetof(Ck2seConfigInterface, GetSourcePath) == 0x20);

static_assert(std::is_same_v<Ck2sePluginLoadFn, bool (*)(const Ck2seInterface*)>);

volatile int g_targetBias = 1;
int Ck2seTestTargetFunction(int value) { return value + g_targetBias; }
constexpr std::uint64_t kHookFixtureId = 0xA1A1ull;

std::uint8_t g_targetBytesBefore[32];

std::uint64_t Fnv1a(const void* data, std::size_t size) {
    const auto* bytes = static_cast<const std::uint8_t*>(data);
    std::uint64_t hash = 1469598103934665603ull;
    for (std::size_t i = 0; i < size; ++i) {
        hash ^= bytes[i];
        hash *= 1099511628211ull;
    }
    return hash;
}

using TargetIntFn = int (*)(int);

volatile LONG g_locktest_l1_calls = 0;
volatile LONG g_locktest_l2_calls = 0;
constexpr int kLockTestInput = 500;
ck2se::HookHandle g_locktest_l1{};
ck2se::HookHandle g_locktest_l2{};

__declspec(noinline) int LockTestFaultDetour(int value) {
    InterlockedIncrement(&g_locktest_l1_calls);
    if (value == kLockTestInput) {
        volatile int* nowhere = nullptr;
        *nowhere = 1;
    }
    return ck2se::hook_original<TargetIntFn>(g_locktest_l1)(value);
}

__declspec(noinline) int LockTestNextDetour(int value) {
    InterlockedIncrement(&g_locktest_l2_calls);
    return ck2se::hook_original<TargetIntFn>(g_locktest_l2)(value);
}

DWORD WINAPI LockTestWatchdog(void* parameter) {
    auto* done = static_cast<LONG*>(parameter);
    for (int tick = 0; tick < 500; ++tick) {  // 5 s: the fault path takes microseconds
        if (InterlockedCompareExchange(done, 1, 1) != 0) return 0;
        Sleep(10);
    }
    std::printf("FAIL deadlock: the fault report blocked while the faulting thread held the "
                "loader's registry locks\n");
    std::fflush(stdout);
    ExitProcess(1);
    return 1;
}

void RunFaultReportLockTest() {
    std::printf("\n--- fault report: does not take the loader's locks ---\n");
    TargetIntFn target = &Ck2seTestTargetFunction;
    volatile TargetIntFn invoke = target;
    Check(ck2se::hook_install(reinterpret_cast<void*>(target),
                              reinterpret_cast<void*>(&LockTestFaultDetour),
                              &g_locktest_l1) == ck2se::HookResult::Ok,
          "lock test: the faulting listener installs");
    Check(ck2se::hook_install(reinterpret_cast<void*>(target),
                              reinterpret_cast<void*>(&LockTestNextDetour),
                              &g_locktest_l2) == ck2se::HookResult::Ok,
          "lock test: a second listener gives the hop a next listener");

    LONG done = 0;
    HANDLE watchdog =
        CreateThread(nullptr, 0, &LockTestWatchdog, &done, 0, nullptr);
    ck2se::HoldRegistryLocksForTest(true);
    const int result = invoke(kLockTestInput);
    ck2se::HoldRegistryLocksForTest(false);
    InterlockedExchange(&done, 1);
    if (watchdog != nullptr) {
        WaitForSingleObject(watchdog, 2000);
        CloseHandle(watchdog);
    }

    Check(result == kLockTestInput + 1,
          "lock test: the contained fault returns the chain's value");
    Check(g_locktest_l1_calls == 1 && g_locktest_l2_calls == 1,
          "lock test: the faulting listener was skipped and the next one ran");
    Check(ck2se::hook_uninstall(&g_locktest_l1) == ck2se::HookResult::Ok,
          "lock test: the faulting listener uninstalls");
    Check(ck2se::hook_uninstall(&g_locktest_l2) == ck2se::HookResult::Ok,
          "lock test: the second listener uninstalls");
}

}  // namespace

void CheckPluginVersionShape(const std::wstring& path, const char* label,
                             const char* expectedName) {
    HMODULE module = LoadLibraryW(path.c_str());
    char what[512];
    std::snprintf(what, sizeof(what), "%s: LoadLibraryW", label);
    Check(module != nullptr, what);
    if (module == nullptr) {
        std::printf("       (win32 %lu)\n", GetLastError());
        return;
    }

    const auto exportAddress = GetProcAddress(module, "Ck2sePlugin_Version");
    std::snprintf(what, sizeof(what), "%s: exports Ck2sePlugin_Version", label);
    Check(exportAddress != nullptr, what);
    if (exportAddress == nullptr) return;

    MEMORY_BASIC_INFORMATION info{};
    const bool queried = VirtualQuery(exportAddress, &info, sizeof(info)) != 0;
    const bool executable = queried && (info.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ |
                                                        PAGE_EXECUTE_READWRITE |
                                                        PAGE_EXECUTE_WRITECOPY)) != 0;
    std::snprintf(what, sizeof(what),
                  "%s: Ck2sePlugin_Version is data, not a function (a function export is the "
                  "first-run bug)",
                  label);
    Check(queried && !executable, what);

    const auto* data = reinterpret_cast<const Ck2sePluginVersionData*>(exportAddress);
    std::snprintf(what, sizeof(what), "%s: dataVersion is %d", label,
                  static_cast<int>(data->dataVersion));
    Check(data->dataVersion == kCk2sePluginVersionDataVersion, what);
    std::snprintf(what, sizeof(what), "%s: declares this CK2 build", label);
    Check(data->compatibleBuilds[0] == kCk2RuntimeVersion, what);
    std::snprintf(what, sizeof(what), "%s: minimumCk2seVersion is not newer than this core",
                  label);
    Check(data->minimumCk2seVersion <= kCk2seVersion, what);
    if (expectedName != nullptr) {
        std::snprintf(what, sizeof(what), "%s: names itself '%s'", label, expectedName);
        Check(std::strcmp(data->name, expectedName) == 0, what);
    } else {
        std::snprintf(what, sizeof(what), "%s: names itself '%s'", label, data->name);
        Check(data->name[0] != '\0', what);
    }
}

void CheckFunctionExportIsCaught(const std::wstring& path, const char* label) {
    HMODULE module = LoadLibraryW(path.c_str());
    char what[512];
    std::snprintf(what, sizeof(what), "%s: LoadLibraryW", label);
    Check(module != nullptr, what);
    if (module == nullptr) return;

    const auto exportAddress = GetProcAddress(module, "Ck2sePlugin_Version");
    std::snprintf(what, sizeof(what), "%s: exports Ck2sePlugin_Version", label);
    Check(exportAddress != nullptr, what);
    if (exportAddress == nullptr) return;

    MEMORY_BASIC_INFORMATION info{};
    const bool queried = VirtualQuery(exportAddress, &info, sizeof(info)) != 0;
    const bool executable = queried && (info.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ |
                                                        PAGE_EXECUTE_READWRITE |
                                                        PAGE_EXECUTE_WRITECOPY)) != 0;
    const auto* data = reinterpret_cast<const Ck2sePluginVersionData*>(exportAddress);
    std::snprintf(what, sizeof(what),
                  "%s: a function export is caught (code at the symbol: %s, dataVersion %d)",
                  label, executable ? "yes" : "no", static_cast<int>(data->dataVersion));
    Check(executable || data->dataVersion != kCk2sePluginVersionDataVersion, what);
}

int main(int argc, char** argv) {
    const std::wstring modulePath = ModulePath();
    if (modulePath.empty()) {
        std::printf("FAIL cannot determine harness path\n");
        return 2;
    }
    const std::wstring directory = DirName(modulePath);
    const std::wstring pluginDirectory = directory + L"\\plugins";
    const std::wstring noModDirectory = directory + L"\\no-such-mod-directory";

    std::printf("plugin directory: %ls\n", pluginDirectory.c_str());
    std::fflush(stdout);

    SetEnvironmentVariableW(L"CK2SE_MOD_DIR", noModDirectory.c_str());
    SetEnvironmentVariableW(L"CK2SE_MODS", nullptr);

    const std::wstring logUserDirectory = directory + L"\\plugin_abi_loguser";
    if (!ck2se::LogOpen(logUserDirectory.c_str(), nullptr)) {
        std::printf("FAIL could not open the core log under %ls\n", logUserDirectory.c_str());
        return 2;
    }

    const std::wstring fakeUser = directory + L"\\userdir";
    const std::wstring fakeUserPlugins = fakeUser + L"\\ck2se\\config\\plugins";
    std::error_code directoryError;
    std::filesystem::create_directories(fakeUserPlugins, directoryError);
    const bool wroteBeside =
        WriteText(pluginDirectory + L"\\zconfig.json",
                  "{\"example\":{\"model\":\"beside-dll\",\"max_tokens\":7,\"stream\":false},"
                  "\"models\":[{\"name\":\"beside-zero\"}]}\n");
    const bool wroteOverride =
        WriteText(fakeUserPlugins + L"\\zconfig.json",
                  "{\"example\":{\"model\":\"from-user-dir\",\"max_tokens\":4242,\"stream\":true},"
                  "\"models\":[{\"name\":\"override-zero\"}]}\n");
    const bool wroteUserDirFile = WriteText(directory + L"\\userdir.txt", "userdir\n");
    Check(wroteBeside && wroteOverride && wroteUserDirFile,
          "config fixtures: both JSON files and userdir.txt were written");
    ck2se::SetUserDirectoryTestGameDirectory(directory);

    ck2se::hook_set_address_resolver(
        +[](std::uint64_t id, void*) noexcept -> std::uintptr_t {
            if (id != kHookFixtureId) return 0;
            return reinterpret_cast<std::uintptr_t>(&Ck2seTestTargetFunction);
        },
        nullptr);

    std::printf("\n--- address library interface ---\n");
    {
        const Ck2seInterface& host = ck2se::HostInterfaceForPlugins();
        auto* al = static_cast<const Ck2seAddressLibraryInterface*>(
            host.QueryInterface(kInterface_AddressLibrary));
        Check(al != nullptr, "AddressLibrary interface is answered by QueryInterface");
        Check(al != nullptr && al->interfaceVersion == kInterfaceVersion_AddressLibrary,
              "AddressLibrary declares its version");
        Check(al == nullptr || al->LookupByID(202254ull) == 0,
              "no resolver installed: lookup answers 0, not a guess");

        bool sawKnown = false;
        ck2se::SetAddressLookup(+[](std::uint64_t id, std::uintptr_t& address) {
            if (id != 202254ull) return false;
            address = 0x141768810ull;
            return true;
        });
        Check(al != nullptr && al->LookupByID(202254ull) == 0x141768810ull,
              "with a resolver: a known id resolves");
        sawKnown = al != nullptr && al->LookupByID(1ull) == 0;
        Check(sawKnown, "with a resolver: an unknown id still answers 0");
        ck2se::SetAddressLookup(nullptr);
        Check(al == nullptr || al->LookupByID(202254ull) == 0,
              "removing the resolver restores the fail-closed answer");
    }

    std::printf("\n--- user directory interface ---\n");
    {
        const Ck2seInterface& host = ck2se::HostInterfaceForPlugins();
        auto* paths = static_cast<const Ck2seUserDirectoryInterface*>(
            host.QueryInterface(kInterface_UserDirectory));
        Check(paths != nullptr, "UserDirectory interface is answered by QueryInterface");
        Check(paths != nullptr && paths->interfaceVersion == kInterfaceVersion_UserDirectory,
              "UserDirectory declares its version");
        char user[1024] = {};
        const std::uint32_t userBytes =
            paths == nullptr ? 0 : paths->GetUserDirectory(user, sizeof(user));
        Check(userBytes > 0 && userBytes < sizeof(user),
              "GetUserDirectory writes a path and returns its byte length");
        char mod[1024] = {};
        const std::uint32_t modBytes =
            paths == nullptr ? 0 : paths->GetModDirectory(mod, sizeof(mod));
        Check(modBytes > 0 && modBytes < sizeof(mod) &&
                  std::string(mod).find("no-such-mod-directory") != std::string::npos,
              "GetModDirectory follows CK2SE_MOD_DIR");
        char tiny[2] = {'x', 'x'};
        const std::uint32_t needed =
            paths == nullptr ? 0 : paths->GetUserDirectory(tiny, sizeof(tiny));
        Check(needed > sizeof(tiny), "a short buffer returns the required size, not a truncated path");
        Check(tiny[0] == 'x' && tiny[1] == 'x', "a short buffer is not written");
        Check(paths != nullptr && paths->interfaceVersion >= 2 &&
                  paths->GetActiveUserDirectory != nullptr,
              "GetActiveUserDirectory is appended in UserDirectory v2");
        char active[1024] = {};
        const std::uint32_t activeBytes =
            paths == nullptr || paths->GetActiveUserDirectory == nullptr
                ? 1
                : paths->GetActiveUserDirectory(active, sizeof(active));
        Check(activeBytes == 0,
              "with no live engine user directory published GetActiveUserDirectory answers 0");
    }

    SetEnvironmentVariableW(L"CK2SE_MODS", nullptr);
    SetEnvironmentVariableW(L"CK2SE_MOD_DIR", noModDirectory.c_str());
    ck2se::ResetUserDirectoryForTests();
    ck2se::SetUserDirectoryTestGameDirectory(directory);
    Check(!ck2se::ResolveUserDirectory().path.empty(),
          "user directory: resolved again for the plugin phases");

    ck2se::SetAddressLookup(+[](std::uint64_t id, std::uintptr_t& address) {
        if (id != kHookFixtureId) return false;
        address = reinterpret_cast<std::uintptr_t>(&Ck2seTestTargetFunction);
        return true;
    });
    std::memcpy(g_targetBytesBefore,
                reinterpret_cast<const void*>(&Ck2seTestTargetFunction),
                sizeof(g_targetBytesBefore));
    const std::uint64_t targetHashBefore =
        Fnv1a(reinterpret_cast<const void*>(&Ck2seTestTargetFunction),
              sizeof(g_targetBytesBefore));

    const ck2se::PluginLoadSummary summary = ck2se::LoadAllPlugins(pluginDirectory.c_str());

    RunFaultReportLockTest();

    const std::wstring coreLogPath = NewestCoreLog(logUserDirectory);
    const std::string coreLog = ReadFile(coreLogPath);
    const std::string fixtureLog = ReadFile(pluginDirectory + L"\\abi_fixture.log");
    const std::string hookLog = ReadFile(pluginDirectory + L"\\hook_plugin.log");
    const std::string zconfigLog = ReadFile(pluginDirectory + L"\\zconfig.log");
    const std::string shareALog = ReadFile(pluginDirectory + L"\\share_a.log");
    const std::string shareBLog = ReadFile(pluginDirectory + L"\\share_b.log");
    const std::string shareCLog = ReadFile(pluginDirectory + L"\\share_cfail.log");

    ck2se::SetAddressLookup(nullptr);

    std::printf("\n--- config interface ---\n");
    {
        const Ck2seInterface& host = ck2se::HostInterfaceForPlugins();
        auto* config =
            static_cast<const Ck2seConfigInterface*>(host.QueryInterface(kInterface_Config));
        Check(config != nullptr, "Config interface is answered by QueryInterface");
        Check(config != nullptr && config->interfaceVersion == kInterfaceVersion_Config,
              "Config declares its version");

        const PluginHandle configHandle = HandleFromLog(zconfigLog);
        Check(configHandle != kPluginHandle_Invalid,
              "config fixture reported its plugin handle");

        char model[256] = {};
        Check(config != nullptr &&
                  config->GetString(configHandle, "example.model", model, sizeof(model)) &&
                  std::string(model) == "from-user-dir",
              "GetString reads the user-directory override, not the file beside the DLL");
        std::int64_t maxTokens = 0;
        Check(config != nullptr &&
                  config->GetInt(configHandle, "example.max_tokens", &maxTokens) &&
                  maxTokens == 4242,
              "GetInt reads a number from the same tree");
        bool stream = false;
        Check(config != nullptr && config->GetBool(configHandle, "example.stream", &stream) && stream,
              "GetBool reads a boolean from the same tree");
        char arrayValue[64] = {};
        Check(config != nullptr &&
                  config->GetString(configHandle, "models[0].name", arrayValue,
                                    sizeof(arrayValue)) &&
                  std::string(arrayValue) == "override-zero",
              "GetString follows an array index");
        char objectValue[16] = {};
        Check(config == nullptr ||
                  !config->GetString(configHandle, "example", objectValue, sizeof(objectValue)),
              "a key that names an object is a miss");
        char unknown[16] = {};
        Check(config == nullptr ||
                  !config->GetString(configHandle, "example.none", unknown, sizeof(unknown)),
              "an unknown key answers false");
        char tiny[2] = {'x', 'x'};
        Check(config != nullptr &&
                  !config->GetString(configHandle, "example.model", tiny, sizeof(tiny)),
              "a short buffer answers false");
        Check(tiny[0] == 'x' && tiny[1] == 'x', "a short buffer is not written");
        char source[1024] = {};
        const std::uint32_t sourceBytes =
            config == nullptr ? 0 : config->GetSourcePath(configHandle, source, sizeof(source));
        Check(sourceBytes > 0 && std::string(source).find("userdir") != std::string::npos,
              "GetSourcePath names the override file actually used");
        char tinySource[2] = {'x', 'x'};
        const std::uint32_t neededSource =
            config == nullptr ? 0
                              : config->GetSourcePath(configHandle, tinySource, sizeof(tinySource));
        Check(neededSource > sizeof(tinySource),
              "GetSourcePath reports the required size for a short buffer");
        Check(tinySource[0] == 'x' && tinySource[1] == 'x',
              "GetSourcePath does not write a short buffer");
        Check(config == nullptr || !config->GetString(kPluginHandle_Invalid, "example.model", model,
                                                      sizeof(model)),
              "an unknown plugin handle misses");
    }

    std::printf("\n--- config fixture (its own log) ---\n");
    Check(!zconfigLog.empty(), "zconfig.log exists and is not empty");
    Check(Contains(zconfigLog, "example.model = from-user-dir"),
          "fixture: the user-directory override won over the file beside the DLL");
    Check(Contains(zconfigLog, "example.max_tokens = 4242"), "fixture: GetInt saw the override number");
    Check(Contains(zconfigLog, "example.stream = true"), "fixture: GetBool saw the override boolean");
    Check(Contains(zconfigLog, "models[0].name = override-zero"),
          "fixture: an array index resolved");
    Check(Contains(zconfigLog, "short buffer = refused untouched=yes"),
          "fixture: a short buffer was refused and left alone");
    Check(Contains(zconfigLog, "source = ") && Contains(zconfigLog, "userdir"),
          "fixture: GetSourcePath names the file that was read");
    Check(Contains(zconfigLog, "result: PASS"), "fixture: every config check passed");

    std::printf("\n--- counts ---\n");
    Check(summary.candidates == 16, "16 plugin files were seen");
    Check(summary.loaded == 5,
          "exactly 5 plugins loaded (fixture, hook, config and both sharing fixtures)");
    Check(summary.rejected == 11, "exactly 11 plugins were rejected");
    Check(Contains(coreLog, "plugin 'ConfigPlugin': config: ") &&
              Contains(coreLog, "zconfig.json"),
          "core: the config file choice is logged with its full path");
    Check(Contains(coreLog, "plugin 'AbiFixture': config: zabi_fixture.json is absent"),
          "core: a missing config is one line and not a load failure");
    Check(Contains(coreLog, "does not exist - no mod plugins"),
          "mod discovery is off: the mod directory does not exist and is only one info line");
    Check(Before(coreLog, "plugin 'ShareA': Load returned true",
                 "plugin 'ShareB': Load returned true"),
          "sharing fixtures loaded in the order the assertions rely on (A before B)");

    std::printf("\n--- hook fixture (its own log) ---\n");
    Check(!hookLog.empty(), "hook_plugin.log exists and is not empty");
    Check(Contains(hookLog, "install ok: "), "hook fixture: InstallByID succeeded");
    Check(Contains(hookLog, "detour: target(42) = 430"), "hook fixture: the detour runs");
    Check(Contains(hookLog, "detour: trampoline(42) = 43"),
          "hook fixture: the trampoline runs the original body");
    Check(Contains(hookLog, "forgery: uninstall with a foreign handle refused"),
          "hook fixture: a foreign handle cannot uninstall");
    Check(Contains(hookLog, "uninstall ok"), "hook fixture: the owner uninstalled");
    Check(Contains(hookLog, "after uninstall: target(42) = 43"),
          "hook fixture: the original bytes are back");
    Check(Contains(hookLog, "stale handle: refused"), "hook fixture: a stale handle is refused");
    Check(Contains(hookLog, "install by address: ok"),
          "hook fixture: InstallByAddress works on a raw address");
    Check(Contains(hookLog, "by address: target(42) = 430"),
          "hook fixture: the by-address detour runs");
    Check(Contains(hookLog, "by address: uninstall ok"),
          "hook fixture: the by-address hook is removed");
    Check(Contains(hookLog, "by address: after uninstall target(42) = 43"),
          "hook fixture: the by-address hook restored the original bytes");
    Check(Contains(hookLog, "result: PASS"), "hook fixture: all hook checks passed");

    std::printf("\n--- sharing fixtures (their own logs) ---\n");
    Check(!shareALog.empty(), "share_a.log exists and is not empty");
    Check(!shareBLog.empty(), "share_b.log exists and is not empty");
    Check(!shareCLog.empty(), "share_cfail.log exists and is not empty");

    Check(Contains(shareALog, "install ok: "), "sharing: A patched the target");
    Check(Contains(shareALog, "target(42) = 43 (want 43)"),
          "sharing: A alone returns the original value");
    Check(Contains(shareBLog, "target(42) = 43 (want 43)"),
          "sharing: with B joined the call still returns the original value");
    Check(Contains(shareALog, "detour: value=42 chain_returned=43") &&
              Contains(shareBLog, "detour: value=42 chain_returned=43"),
          "sharing: both listeners received the same call and saw the original's value");
    Check(Contains(shareBLog, "trampoline(42) = 43 (want 43)"),
          "sharing: B's own trampoline runs the original");
    Check(Contains(shareBLog, "after fault: target(77) = 78 (want 78)"),
          "sharing: the chain continued after the first listener faulted");
    Check(Contains(coreLog, "plugin 'ShareA': detour at 0x") &&
              Contains(coreLog, "faulted: access violation (0xc0000005)") &&
              Contains(coreLog, "call skipped, chain continued"),
          "fault line: the core names ShareA and says the call was skipped");
    Check(Contains(coreLog, "zshare-a.dll+0x") &&
              Contains(coreLog, "in another module") &&
              Contains(coreLog, "writing 0x"),
          "fault line: names the plugin module, the offset and the access, not the hop target");
    Check(Contains(coreLog, "hook: detour at 0x") &&
              Contains(coreLog, "call skipped, chain continued"),
          "fault report: written while the faulting thread held both loader locks");
    Check(Contains(shareBLog, "install by address: ok"),
          "sharing: B joined the already-hooked target by raw address");
    Check(Contains(shareBLog, "id 0 (by address)"),
          "sharing: the by-address handle carries id 0");
    Check(Contains(coreLog, "plugin 'ShareB': hook at 0x") &&
              Contains(coreLog, "installed (by address)"),
          "sharing: the core recorded B's listener as installed by address");
    Check(Contains(shareBLog, "uninstall ok"), "sharing: B uninstalled its listener");
    Check(Contains(shareBLog, "after uninstall: target(53) = 54 (want 54)"),
          "sharing: the target still works after one listener leaves");
    Check(Contains(shareALog, "detour: value=53 chain_returned=54"),
          "sharing: the remaining listener kept firing after B left");
    Check(Contains(shareALog, "postload: target(84) = 85 (want 85)"),
          "sharing: A still fires after the rejected plugin was released");
    Check(Contains(shareALog, "postload: uninstall ok"),
          "sharing: A removed the last listener");
    Check(Contains(shareALog, "postload: after uninstall target(84) = 85 (want 85)"),
          "sharing: the target behaves as before after the last uninstall");
    Check(Contains(shareALog, "postload: result: PASS"),
          "sharing: A's post-load checks passed");

    Check(Contains(shareCLog, "install ok: "),
          "sharing: the rejected fixture did install a listener first");
    Check(Contains(shareCLog, "returning false on purpose"),
          "sharing: the rejected fixture refused to load");
    Check(Contains(coreLog, "plugin 'ShareCFail': hook id 41377 removed because the plugin "
                            "did not load"),
          "sharing: the rejected plugin's listener was released");

    Check(std::memcmp(g_targetBytesBefore,
                      reinterpret_cast<const void*>(&Ck2seTestTargetFunction),
                      sizeof(g_targetBytesBefore)) == 0,
          "sharing: the target is byte-identical to the pre-patch copy");
    Check(Fnv1a(reinterpret_cast<const void*>(&Ck2seTestTargetFunction),
                sizeof(g_targetBytesBefore)) == targetHashBefore,
          "sharing: the target's hash matches the pre-patch copy");
    Check(Ck2seTestTargetFunction(42) == 43,
          "sharing: the target answers with its original behaviour at the end");

    std::printf("\n--- ABI fixture (its own log) ---\n");
    Check(!fixtureLog.empty(), "abi_fixture.log exists and is not empty");
    Check(Contains(fixtureLog, "load: entered"), "fixture: Load was entered");
    Check(Contains(fixtureLog, "load: GetPluginHandle = ") &&
              !Contains(fixtureLog, "load: GetPluginHandle = 4294967295"),
          "fixture: received a valid plugin handle");
    Check(Contains(fixtureLog,
                   "interfaces trampoline=present script=null unknown=null"),
          "fixture: the Trampoline interface is present, the reserved ones are null");
    Check(Contains(fixtureLog, "load: RegisterListener = true"),
          "fixture: registered for CK2SE messages");
    Check(Contains(fixtureLog, "load: returning true"), "fixture: Load returned true");
    Check(Contains(fixtureLog, "PostLoad received"), "fixture: received PostLoad");
    Check(Contains(fixtureLog, "PostPostLoad received"), "fixture: received PostPostLoad");
    Check(Contains(fixtureLog, "dispatch: self register = true"),
          "fixture: registered for its own sender name");
    Check(Contains(fixtureLog, "dispatch: user message sent = true"),
          "fixture: plugin-initiated Dispatch was accepted");
    Check(Contains(fixtureLog, "user message received"),
          "fixture: the dispatched user message reached its listener");
    Check(Contains(fixtureLog, "dispatch: reserved message refused = yes"),
          "fixture: Dispatch refuses the extender's reserved message ids");
    Check(Contains(fixtureLog, "dispatch: forged sender refused = yes"),
          "fixture: Dispatch refuses a plugin that sends as another handle");
    Check(Contains(fixtureLog, "message: context handles match: yes"),
          "fixture: GetPluginHandle inside a callback names the same plugin");

    std::printf("\n--- core log: loading and isolation ---\n");
    Check(!coreLog.empty() && coreLogPath.find(L"ck2se\\logs\\CK2SE-") != std::wstring::npos,
          "the core log is a dated file under the user directory's ck2se\\logs");
    Check(Contains(coreLog, "plugins: 16 candidate(s)"), "core: saw 16 candidates");
    Check(Contains(coreLog, "plugin 'AbiFixture': Load returned true"),
          "core: fixture Load returned true");
    Check(Contains(coreLog, "plugins: 5 loaded, 11 rejected"),
          "core: summary is 5 loaded / 11 rejected");
    Check(Contains(coreLog, "plugin 'AbiFixture': abi fixture is alive"),
          "core: fixture reached the Logging interface");
    Check(Contains(coreLog, "plugin 'AbiFixture': abi fixture received message 1"),
          "core: fixture reached the Logging interface from a callback");
    Check(!Contains(coreLog, "plugin 'AbiFixture': rejected"),
          "core: the fixture was never rejected");

    std::printf("\n--- core log: specific rejection reasons ---\n");
    Check(Contains(coreLog, "plugin 'broken-missingload': rejected - missing export "
                            "Ck2sePlugin_Load"),
          "rejected: missing Ck2sePlugin_Load export");
    Check(Contains(coreLog, "plugin 'broken-missingversion': rejected - missing export "
                            "Ck2sePlugin_Version"),
          "rejected: missing Ck2sePlugin_Version export");
    Check(Contains(coreLog,
                   "plugin 'BrokenBadBuild': rejected - compatible CK2 builds [3.3.2.0] do not "
                   "include this build 3.3.3.0"),
          "rejected: different CK2 build, both versions named");
    char coreVersion[32];
    std::snprintf(coreVersion, sizeof(coreVersion), "%u.%u.%u.%u", VersionMajor(kCk2seVersion),
                  VersionMinor(kCk2seVersion), VersionPatch(kCk2seVersion),
                  VersionBuild(kCk2seVersion));
    std::string newerExtender = "plugin 'BrokenNewExtender': rejected - requires CK2SE 9.0.0.0, "
                                "this core is ";
    newerExtender += coreVersion;
    Check(Contains(coreLog, newerExtender.c_str()),
          "rejected: needs a newer extender, both versions named");
    Check(Contains(coreLog,
                   "plugin 'broken-newdataversion': rejected - version data version 2 is not "
                   "supported by this core"),
          "rejected: newer Ck2sePluginVersionData");
    Check(Contains(coreLog,
                   "plugin 'BrokenNoBuilds': rejected - declares no compatible CK2 builds "
                   "(this build is 3.3.3.0)"),
          "rejected: a plugin that declares no compatible CK2 build");
    Check(Contains(coreLog,
                   "plugin 'broken-notadll': rejected - LoadLibraryExW failed (win32 193)"),
          "rejected: a file with a .dll name but no PE image");
    Check(Contains(coreLog, "plugin 'BrokenLoadFalse': rejected - Load returned false"),
          "rejected: Load returned false");
    Check(Contains(coreLog, "plugin 'BrokenThrow': rejected - Load threw a C++ exception"),
          "rejected: Load threw");
    Check(Contains(coreLog, "plugin 'BrokenCrash': rejected - Load raised exception 0x"),
          "rejected: Load faulted");
    Check(Contains(coreLog, "c0000005"), "the fault is identified as an access violation");

    std::printf("\n--- core log: ordering ---\n");
    Check(Before(coreLog, ": rejected -", "plugin 'AbiFixture': Load returned true"),
          "isolation: a rejection was logged before the fixture loaded, and the fixture still loaded");
    Check(Before(coreLog, "plugin 'BrokenThrow': rejected - Load threw a C++ exception",
                 "plugin 'AbiFixture': Load returned true"),
          "isolation: the fixture still loaded after every broken neighbour was rejected");
    Check(Before(coreLog, "plugin 'AbiFixture': Load returned true",
                 "messaging: PostLoad delivered to 2 listener(s)"),
          "PostLoad is dispatched only after every Load has returned");
    Check(Contains(coreLog, "messaging: PostPostLoad delivered to 2 listener(s)"),
          "PostPostLoad delivered to the fixture");

    std::printf("\n--- hook fault line: says what actually happens ---\n");
    char faultLine[256];
    ck2se::HookFaultDetails fault{};
    fault.target = reinterpret_cast<void*>(0x140001000ull);
    fault.instruction = reinterpret_cast<void*>(0x140012348ull);
    fault.accessed = nullptr;
    fault.moduleOffset = 0x12348;
    fault.exceptionCode = 0xC0000005ul;
    fault.access = ck2se::HookFaultAccess::Write;
    fault.site = ck2se::HookFaultSite::HostModule;
    std::snprintf(fault.module, sizeof(fault.module), "%s", "CK2game.exe");

    ck2se::FormatHookFaultMessage(faultLine, sizeof(faultLine), fault, true);
    std::printf("contained: %s\n", faultLine);
    Check(Contains(faultLine, "faulted: access violation") &&
              Contains(faultLine, "call skipped, chain continued") &&
              !Contains(faultLine, "cannot continue"),
          "fault line: a contained fault says it was skipped and the chain continued");
    Check(Contains(faultLine, "writing 0x0 at CK2game.exe+0x12348") &&
              Contains(faultLine, "not the hooked target") &&
              !Contains(faultLine, "0x140012348"),
          "fault line: names the faulting instruction, its module and offset, and the access");

    fault.exceptionCode = 0xE06D7363ul;
    fault.access = ck2se::HookFaultAccess::Unknown;
    ck2se::FormatHookFaultMessage(faultLine, sizeof(faultLine), fault, false);
    std::printf("declined:  %s\n", faultLine);
    Check(Contains(faultLine, "faulted: C++ exception (noncontinuable)") &&
              Contains(faultLine, "the call cannot continue") &&
              !Contains(faultLine, "process") &&
              !Contains(faultLine, "call skipped") &&
              !Contains(faultLine, "chain continued"),
          "fault line: a native C++ throw ends the call, not the process");
    Check(Contains(faultLine, "at CK2game.exe+0x12348"),
          "fault line: the declined path names the faulting instruction too");

    fault.exceptionCode = 0xDEADBEEFul;
    ck2se::FormatHookFaultMessage(faultLine, sizeof(faultLine), fault, true);
    Check(Contains(faultLine, "exception 0xdeadbeef") &&
              Contains(faultLine, "call skipped, chain continued"),
          "fault line: an unknown exception code is printed as a number");

    std::printf("\n--- the version export: data, not code ---\n");
    CheckPluginVersionShape(pluginDirectory + L"\\zabi_fixture.dll", "zabi_fixture.dll", "AbiFixture");
    CheckPluginVersionShape(directory + L"\\abi\\ck2net.dll", "ck2net.dll", "CK2NET");
    CheckPluginVersionShape(directory + L"\\abi\\ck2ui.dll", "ck2ui.dll", "CK2UI");
    CheckPluginVersionShape(directory + L"\\abi\\enginefixes.dll", "enginefixes.dll",
                            "EngineFixes");
    CheckPluginVersionShape(directory + L"\\abi\\ck2keybind.dll", "ck2keybind.dll", "CK2Keybind");
    CheckFunctionExportIsCaught(directory + L"\\abi\\BrokenFunctionVersion.dll",
                                "BrokenFunctionVersion.dll");

    for (int index = 1; index < argc; ++index) {
        wchar_t wide[MAX_PATH * 4] = {};
        if (MultiByteToWideChar(CP_UTF8, 0, argv[index], -1, wide,
                                static_cast<int>(sizeof(wide) / sizeof(wide[0]))) <= 0) {
            Check(false, "a command-line plugin path is valid UTF-8");
            continue;
        }
        CheckPluginVersionShape(wide, argv[index], nullptr);
    }

    std::printf("\n%d/%d checks passed\n", g_checks - g_failures, g_checks);
    std::printf("core log:   %ls\n", coreLogPath.c_str());
    std::printf("fixture log: %ls\n", (pluginDirectory + L"\\abi_fixture.log").c_str());

    if (g_failures == 0) return 0;

    std::printf("\n--- core log ---\n%s\n", coreLog.c_str());
    std::printf("\n--- abi_fixture.log ---\n%s\n", fixtureLog.c_str());
    return 1;
}
