#include "init.h"

#include "al_probe.h"
#include "ck2se_hook.h"
#include "host_image.h"
#include "init_signal.h"
#include "log.h"
#include "plugin_loader.h"
#include "registry_gate.h"
#include "save_hook.h"
#include "user_directory.h"

#include <windows.h>

#include <atomic>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#ifndef CK2SE_VERSION_STR
#error "CK2SE_VERSION_STR must be defined by the build (CMakeLists.txt reads VERSION)."
#endif

namespace ck2se {
namespace {

constexpr const char* kCoreVersion = CK2SE_VERSION_STR;

std::atomic<bool> g_enabled{false};
char g_reason[512] = "initialization did not run";

std::wstring DirName(const std::wstring& path) {
    const size_t slash = path.find_last_of(L"\\/");
    if (slash == std::wstring::npos) return std::wstring();
    return path.substr(0, slash);
}

void Disable(const char* reason) {
    std::snprintf(g_reason, sizeof(g_reason), "%s", reason);
    g_enabled.store(false);
    LogWrite(LogLevel::Error, "CK2SE disabled: %s", reason);
}

// One core per PROCESS: the DLL is loaded once, so this flag is the second-Init guard.
std::atomic<bool> g_instanceClaimed{false};

bool ClaimInstance() {
    return !g_instanceClaimed.exchange(true, std::memory_order_acq_rel);
}

bool ReleaseInstance() {
    if (!g_instanceClaimed.exchange(false, std::memory_order_acq_rel)) return false;
    LogWrite(LogLevel::Info,
             "instance guard: released, a later Init in this process is accepted");
    return true;
}

class InstanceClaim {
public:
    explicit InstanceClaim(bool holdsClaim) : holds_(holdsClaim) {}
    ~InstanceClaim() {
        if (holds_) ReleaseInstance();
    }

    InstanceClaim(const InstanceClaim&) = delete;
    InstanceClaim& operator=(const InstanceClaim&) = delete;

    void Commit() { holds_ = false; }

private:
    bool holds_;
};

std::wstring SelfPath(HMODULE module) {
    std::wstring path;
    DWORD capacity = MAX_PATH;
    for (int attempt = 0; attempt < 6; ++attempt) {
        std::vector<wchar_t> buffer(capacity);
        const DWORD n = GetModuleFileNameW(module, buffer.data(), capacity);
        if (n > 0 && n < capacity) {
            path.assign(buffer.data(), n);
            break;
        }
        capacity *= 2;
    }
    return path;
}

std::uintptr_t ResolveIdForHook(std::uint64_t id, void* /*context*/) noexcept {
    uintptr_t address = 0;
    return LookupAlAddress(id, address) ? address : 0;
}

std::wstring JoinW(const std::wstring& directory, const wchar_t* leaf) {
    if (directory.empty()) return leaf;
    if (directory.back() == L'\\' || directory.back() == L'/') return directory + leaf;
    return directory + L"\\" + leaf;
}

std::wstring RefusalLogsDirectory(const std::wstring& userDirectory) {
    if (!userDirectory.empty()) {
        return JoinW(JoinW(userDirectory, L"ck2se"), L"logs");
    }
    wchar_t localAppData[MAX_PATH] = {};
    const DWORD localLength = GetEnvironmentVariableW(L"LOCALAPPDATA", localAppData, MAX_PATH);
    if (localLength > 0 && localLength < MAX_PATH) {
        return JoinW(JoinW(std::wstring(localAppData, localLength), L"ck2se"), L"logs");
    }
    wchar_t temp[MAX_PATH] = {};
    const DWORD n = GetTempPathW(MAX_PATH, temp);
    if (n > 0 && n < MAX_PATH) {
        return JoinW(JoinW(std::wstring(temp, n), L"ck2se"), L"logs");
    }
    return std::wstring();
}

void AppendRefusal(const std::wstring& userDirectory, DWORD pid, const char* reason) {
    const std::wstring logsDirectory = RefusalLogsDirectory(userDirectory);
    if (logsDirectory.empty() || !EnsureDirectoryTree(logsDirectory)) return;

    SYSTEMTIME local;
    GetLocalTime(&local);
    wchar_t stamp[32] = {};
    swprintf_s(stamp, L"%04u-%02u-%02u-%02u%02u%02u", local.wYear, local.wMonth, local.wDay,
               local.wHour, local.wMinute, local.wSecond);
    const std::wstring base =
        JoinW(logsDirectory, L"CK2SE-refused") + L"-" + stamp;

    HANDLE file = INVALID_HANDLE_VALUE;
    for (int suffix = 0; suffix < 1000 && file == INVALID_HANDLE_VALUE; ++suffix) {
        std::wstring candidate = base;
        if (suffix > 0) candidate += L"-" + std::to_wstring(suffix);
        candidate += L".log";
        file = CreateFileW(candidate.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE && GetLastError() != ERROR_FILE_EXISTS) return;
    }
    if (file == INVALID_HANDLE_VALUE) return;

    SYSTEMTIME st;
    GetSystemTime(&st);
    char line[700];
    const int n = std::snprintf(line, sizeof(line),
                                "%04u-%02u-%02uT%02u:%02u:%02u.%03uZ pid %lu: refused: %s\r\n",
                                st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond,
                                st.wMilliseconds, static_cast<unsigned long>(pid), reason);
    if (n > 0) {
        const DWORD length =
            static_cast<DWORD>(n < static_cast<int>(sizeof(line)) ? n : sizeof(line) - 1);
        DWORD written = 0;
        WriteFile(file, line, length, &written, nullptr);
    }
    CloseHandle(file);
}

}  // namespace

void InitializeCore() {
    const DWORD pid = GetCurrentProcessId();

    InitSignalScope initSignal(pid);

    StartGameUserDirectoryCapture();
    const UserDirResolution userDirectory = PeekUserDirectory();

    HMODULE self = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                            reinterpret_cast<LPCWSTR>(&CK2SE_Initialize), &self)) {
        Disable("GetModuleHandleExW failed for own module");
        return;
    }

    const std::wstring dllPath = SelfPath(self);
    const std::wstring dllDir = DirName(dllPath);

    if (!ClaimInstance()) {
        const char* reason = "another CK2SE core is already initialized in this process";
        if (g_enabled.load()) {
            AppendRefusal(userDirectory.path, pid,
                          "another CK2SE core is initialized and enabled in this process; "
                          "the live core was left enabled");
            LogWrite(LogLevel::Warn,
                     "instance guard: another Init was refused; the live core stays enabled");
            initSignal.Succeed();  // a live, enabled core means init is ready
            return;
        }
        AppendRefusal(userDirectory.path, pid, reason);
        Disable(reason);
        return;
    }
    InstanceClaim instanceClaim(true);

    if (!LogOpen(userDirectory.path.c_str(), dllPath.c_str())) {
        Disable("no writable log location (user directory, LOCALAPPDATA and TEMP failed)");
        return;
    }

    LogWrite(LogLevel::Info, "CK2SE core %s initializing (pid %lu)", kCoreVersion,
             static_cast<unsigned long>(pid));
    LogWrite(LogLevel::Info, "module base: 0x%llx",
             static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(self)));

    const HostImage host = ReadHostImage();
    if (!host.ok) {
        LogWrite(LogLevel::Error, "cannot read host image: %s", host.error.c_str());
        Disable("host image unreadable, nothing can be verified");
        return;
    }

    LogWrite(LogLevel::Info, "host path: %s", ToUtf8(host.path).c_str());
    LogWrite(LogLevel::Info, "host size: %llu", static_cast<unsigned long long>(host.size));
    LogWrite(LogLevel::Info, "host sha256: %s", host.sha256Hex.c_str());

    if (host.size != kExpectedImageSize || host.sha256Hex != kExpectedSha256) {
        LogWrite(LogLevel::Error,
                 "build mismatch: core expects size %llu sha256 %s", 
                 static_cast<unsigned long long>(kExpectedImageSize), kExpectedSha256);
        LogWrite(LogLevel::Error, "build mismatch: host is    size %llu sha256 %s",
                 static_cast<unsigned long long>(host.size), host.sha256Hex.c_str());
        Disable("host executable is not CK2 3.3.3 as built into this core");
        return;
    }
    LogWrite(LogLevel::Info, "build check: host matches the compiled-in CK2 3.3.3 stamp");

    const uintptr_t moduleBase = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    const AlResult al = ProbeAddressLibrary(host.path, dllPath, moduleBase);
    switch (al.status) {
        case AlStatus::Loaded:
            if (al.gameVersion[0] != kExpectedGameVersion[0] ||
                al.gameVersion[1] != kExpectedGameVersion[1] ||
                al.gameVersion[2] != kExpectedGameVersion[2] ||
                al.gameVersion[3] != kExpectedGameVersion[3]) {
                LogWrite(LogLevel::Error,
                         "address library: game version %u.%u.%u.%u, this core expects "
                         "%u.%u.%u.%u",
                         al.gameVersion[0], al.gameVersion[1], al.gameVersion[2],
                         al.gameVersion[3], kExpectedGameVersion[0], kExpectedGameVersion[1],
                         kExpectedGameVersion[2], kExpectedGameVersion[3]);
                Disable("address library declares a different game version");
                return;
            }
            LogWrite(LogLevel::Info, "address library: %s", ToUtf8(al.path).c_str());
            LogWrite(LogLevel::Info, "address library: loaded, %s", al.detail.c_str());
            LogWrite(LogLevel::Info,
                     "address library: CK2AL re-hashed the host itself and accepted the build "
                     "stamp");
            if (al.fingerprintChecked) {
                if (al.fingerprintMatch) {
                    LogWrite(LogLevel::Info, "PE fingerprint: matches the host (%s)",
                             al.fingerprintLibrary.c_str());
                } else {
                    LogWrite(LogLevel::Warn,
                             "PE fingerprint: library says [%s], host reads [%s] - sha256 "
                             "matched, so one of the two PE readers is inconsistent",
                             al.fingerprintLibrary.c_str(), al.fingerprintHost.c_str());
                }
            } else {
                LogWrite(LogLevel::Warn, "PE fingerprint: not compared - %s",
                         al.fingerprintHost.c_str());
            }
            break;
        case AlStatus::Invalid:
            LogWrite(LogLevel::Error, "address library: %s", ToUtf8(al.path).c_str());
            LogWrite(LogLevel::Error, "address library rejected: %s", al.detail.c_str());
            if (!al.expectedSha256Hex.empty()) {
                LogWrite(LogLevel::Error, "build stamp: library expects size %llu sha256 %s",
                         static_cast<unsigned long long>(al.expectedSize),
                         al.expectedSha256Hex.c_str());
                LogWrite(LogLevel::Error, "build stamp: host is         size %llu sha256 %s",
                         static_cast<unsigned long long>(host.size), host.sha256Hex.c_str());
            }
            Disable("address library does not describe this build");
            return;
        case AlStatus::NotFound:
            LogWrite(LogLevel::Warn, "%s", "address library not found - log-only mode");
            LogWrite(LogLevel::Info, "address library: %s", al.detail.c_str());
            break;
    }

    g_enabled.store(true);
    instanceClaim.Commit();
    LogWrite(LogLevel::Info, "status: enabled");

    if (al.status == AlStatus::Loaded) {
        SetAddressLookup(&LookupAlAddress);
        LogWrite(LogLevel::Info, "address library: id lookup enabled for plugins");
    } else {
        LogWrite(LogLevel::Warn,
                 "address library: no id lookup - plugins that need addresses will refuse");
    }

    if (al.status == AlStatus::Loaded) {
        const HookResult resolver = hook_set_address_resolver(&ResolveIdForHook, nullptr);
        if (resolver == HookResult::Ok) {
            LogWrite(LogLevel::Info, "hook engine: ready, install-by-id enabled");
        } else {
            LogWrite(LogLevel::Error, "hook engine: resolver registration failed: %s",
                     hook_result_text(resolver));
        }
    } else {
        LogWrite(LogLevel::Warn, "hook engine: no address library, install-by-id will refuse");
    }

    SaveHookStart();

    PluginLoadSummary corePlugins;
    std::wstring pluginsDir;
    if (dllDir.empty()) {
        LogWrite(LogLevel::Warn, "plugins: cannot determine the core directory - loading none");
    } else {
        pluginsDir = dllDir + L"\\plugins";
        corePlugins = LoadCorePlugins(pluginsDir.c_str());
    }

    LogWrite(LogLevel::Info,
             "plugins: core phase is done (%zu plugin(s) loaded); the next wait delays only mod "
             "plugin discovery (core hooks, if any, are already installed)",
             corePlugins.loaded);
    LogWrite(LogLevel::Info,
             "init signal: ready after core plugin load (%zu plugin(s)); the launcher resumes "
             "the game now",
             corePlugins.loaded);
    initSignal.Succeed();

    const ULONGLONG waitStart = GetTickCount64();
    const bool published = WaitForGameUserDirectory(3000);
    const ULONGLONG waitedMs = GetTickCount64() - waitStart;
    if (!published) {
        LogWrite(LogLevel::Warn,
                 "user directory: the game did not publish a directory within 3 s (waited %llu "
                 "ms) - capture stopped; resuming the delayed phase (mod plugin discovery)",
                 static_cast<unsigned long long>(waitedMs));
    } else {
        LogWrite(LogLevel::Info,
                 "user directory: published after %llu ms - resuming the delayed phase (mod "
                 "plugin discovery); core hooks were installed before this wait",
                 static_cast<unsigned long long>(waitedMs));
    }
    (void)ResolveUserDirectory();

    const RegistrySignal registry = ReadGameRegistrySignal(nullptr);
    if (RegistrySignalReady(registry)) {
        LogWrite(LogLevel::Info,
                 "registry table: ready - mod plugins load with content registration available");
    } else {
        LogWrite(LogLevel::Info,
                 "registry table: not ready yet (%s) - content registration is deferred to the "
                 "first game tick that finds it ready",
                 RegistrySignalUnmet(registry));
    }

    if (!pluginsDir.empty()) {
        LoadModPlugins(pluginsDir.c_str(), corePlugins);
    }
}

bool IsEnabled() { return g_enabled.load(); }

const char* DisabledReason() { return g_reason; }

}  // namespace ck2se

extern "C" __declspec(dllexport) void CK2SE_Initialize(void) {
    ck2se::InitializeCore();
}

extern "C" __declspec(dllexport) int CK2SE_IsEnabled(void) {
    return ck2se::IsEnabled() ? 1 : 0;
}

#ifdef CK2SE_TEST_INSTANCE_GUARD
extern "C" int CK2SE_TestInstanceGuard(int action) {
    switch (action) {
        case 1:
            return ck2se::ClaimInstance() ? 1 : 0;
        case 2:
            return ck2se::ReleaseInstance() ? 1 : 0;
        case 3:
            std::snprintf(ck2se::g_reason, sizeof(ck2se::g_reason),
                          "live core enabled by the harness");
            ck2se::g_enabled.store(true);
            return 1;
        default:
            return ck2se::g_instanceClaimed.load(std::memory_order_acquire) ? 1 : 0;
    }
}
#endif
