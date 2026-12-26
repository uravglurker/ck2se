#include "ck2se_plugin_api.h"
#include "enginefixes_config.h"

#include <windows.h>

#include <atomic>
#include <cstdio>
#include <string>
#include <utility>

#ifndef ENGINEFIXES_PLUGIN_VERSION
#error "ENGINEFIXES_PLUGIN_VERSION must be defined by the build from the repository VERSION."
#endif

namespace {

constexpr const char* kPluginName = "EngineFixes";
constexpr const char* kPluginAuthor = "CK2SE contributors";

std::atomic<PluginHandle> g_handle{kPluginHandle_Invalid};
std::atomic<const Ck2seLoggingInterface*> g_logging{nullptr};

void ForwardLog(std::uint32_t level, const char* text) {
    const auto* logging = g_logging.load(std::memory_order_acquire);
    if (logging == nullptr || logging->Log == nullptr || text == nullptr) return;
    logging->Log(g_handle.load(std::memory_order_relaxed), level, "%s", text);
}

bool ReadDirectory(const Ck2seUserDirectoryInterface* userDirectory,
                   std::uint32_t (*reader)(char*, std::uint32_t), std::wstring* out) {
    if (userDirectory == nullptr || reader == nullptr) return false;
    char buffer[1024] = {};
    const std::uint32_t length =
        reader(buffer, static_cast<std::uint32_t>(sizeof(buffer)));
    if (length == 0 || length >= sizeof(buffer)) return false;
    buffer[sizeof(buffer) - 1] = '\0';
    std::wstring wide = enginefixes::store::WideFromUtf8(std::string(buffer, length));
    if (wide.empty()) return false;
    *out = std::move(wide);
    return true;
}

std::wstring ResolveFallbackDirectory() {
    wchar_t localAppData[MAX_PATH] = {};
    const DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", localAppData, MAX_PATH);
    std::wstring base;
    if (length > 0 && length < MAX_PATH) {
        base.assign(localAppData, length);
    } else {
        base = L".";
    }
    base += L"\\CK2SE";
    return base;
}

Ck2sePluginVersionData BuildVersionData() {
    Ck2sePluginVersionData data{};
    data.dataVersion = kCk2sePluginVersionDataVersion;
    data.pluginVersion = ENGINEFIXES_PLUGIN_VERSION;
    data.minimumCk2seVersion = kCk2seVersion;
    data.compatibleBuilds[0] = kCk2RuntimeVersion;
    std::snprintf(data.name, sizeof(data.name), "%s", kPluginName);
    std::snprintf(data.author, sizeof(data.author), "%s", kPluginAuthor);
    return data;
}

}  // namespace

// The loader reads this symbol's address as the struct: data, never a function.
CK2SE_PLUGIN_EXPORT Ck2sePluginVersionData Ck2sePlugin_Version = BuildVersionData();

CK2SE_PLUGIN_EXPORT bool Ck2sePlugin_Load(const Ck2seInterface* ck2se) {
    if (ck2se == nullptr || ck2se->QueryInterface == nullptr ||
        ck2se->GetPluginHandle == nullptr) {
        return false;
    }

    try {
        const PluginHandle handle = ck2se->GetPluginHandle();
        const auto* logging =
            static_cast<const Ck2seLoggingInterface*>(ck2se->QueryInterface(kInterface_Logging));
        if (logging == nullptr || logging->interfaceVersion < kInterfaceVersion_Logging ||
            logging->Log == nullptr) {
            return false;
        }
        g_handle.store(handle, std::memory_order_relaxed);
        g_logging.store(logging, std::memory_order_release);
        enginefixes::SetLogSink(&ForwardLog);

        const auto* trampoline =
            static_cast<const Ck2seTrampolineInterface*>(ck2se->QueryInterface(kInterface_Trampoline));
        if (trampoline == nullptr || trampoline->interfaceVersion < kInterfaceVersion_Trampoline ||
            trampoline->InstallByID == nullptr) {
            enginefixes::Log(kLogLevel_Error,
                             "load: the trampoline interface (v%u) is missing - EngineFixes "
                             "refuses to load",
                             kInterfaceVersion_Trampoline);
            return false;
        }

        const auto* addressLibrary = static_cast<const Ck2seAddressLibraryInterface*>(
            ck2se->QueryInterface(kInterface_AddressLibrary));
        if (addressLibrary == nullptr ||
            addressLibrary->interfaceVersion < kInterfaceVersion_AddressLibrary ||
            addressLibrary->LookupByID == nullptr) {
            enginefixes::Log(kLogLevel_Error,
                             "load: the address library interface (v%u) is missing - "
                             "EngineFixes refuses to load",
                             kInterfaceVersion_AddressLibrary);
            return false;
        }

        const auto* userDirectory = static_cast<const Ck2seUserDirectoryInterface*>(
            ck2se->QueryInterface(kInterface_UserDirectory));
        std::wstring baseDirectory;
        const bool haveBase =
            userDirectory != nullptr && userDirectory->interfaceVersion >= 1 &&
                    userDirectory->GetUserDirectory != nullptr &&
                ReadDirectory(userDirectory, userDirectory->GetUserDirectory, &baseDirectory);
        std::wstring chosenDirectory;
        bool haveDirectory = false;
        if (userDirectory != nullptr && userDirectory->interfaceVersion >= 2 &&
            userDirectory->GetActiveUserDirectory != nullptr) {
            std::wstring activeDirectory;
            if (ReadDirectory(userDirectory, userDirectory->GetActiveUserDirectory,
                              &activeDirectory)) {
                chosenDirectory = activeDirectory;
                haveDirectory = true;
            }
        }
        if (!haveDirectory && haveBase) {
            chosenDirectory = baseDirectory;
            haveDirectory = true;
        }
        if (!haveDirectory) {
            chosenDirectory = ResolveFallbackDirectory();
            enginefixes::Log(kLogLevel_Warn,
                             "load: the user directory interface (v%u) did not answer a path; "
                             "using the fallback directory",
                             kInterfaceVersion_UserDirectory);
        }

        const std::wstring configPath = enginefixes::store::ConfigPathForUserDir(chosenDirectory);
        const enginefixes::Config config = enginefixes::LoadConfig(configPath);
        enginefixes::Log(kLogLevel_Info,
                         "load: enginefixes config '%s' (high_dpi=%s, resizable_window=%s)",
                         enginefixes::store::Utf8FromWide(configPath).c_str(),
                         config.highDpi ? "on" : "off",
                         config.resizableWindow ? "on" : "off");
        enginefixes::Log(kLogLevel_Info, "load: enginefixes ready");
        return true;
    } catch (...) {
        return false;
    }
}
