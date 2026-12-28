#include "ck2se_plugin_api.h"
#include "ck2ui_abi.h"
#include "ck2ui_internal.h"

#include <windows.h>

#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <string>

#ifndef CK2UI_PLUGIN_VERSION
#error "CK2UI_PLUGIN_VERSION must be defined by the build from the repository VERSION."
#endif

namespace {

constexpr const char* kPluginName = "CK2UI";
constexpr const char* kPluginAuthor = "CK2SE contributors";

std::atomic<PluginHandle> g_handle{kPluginHandle_Invalid};
std::atomic<const Ck2seLoggingInterface*> g_logging{nullptr};

void ForwardLog(std::uint32_t level, const char* text) {
    const auto* logging = g_logging.load(std::memory_order_acquire);
    if (logging == nullptr || logging->Log == nullptr || text == nullptr) return;
    logging->Log(g_handle.load(std::memory_order_relaxed), level, "%s", text);
}

std::string Utf8FromWide(const std::wstring& wide) {
    if (wide.empty()) return std::string();
    const int size =
        WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (size <= 1) return std::string();
    std::string out(static_cast<std::size_t>(size - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), -1, out.data(), size, nullptr, nullptr);
    return out;
}

std::wstring ResolveUserDataDirectory(const Ck2seInterface* ck2se) {
    std::wstring base;
    const auto* userDirectory = static_cast<const Ck2seUserDirectoryInterface*>(
        ck2se->QueryInterface(kInterface_UserDirectory));
    if (userDirectory != nullptr && userDirectory->interfaceVersion >= 1 &&
        userDirectory->GetUserDirectory != nullptr) {
        char buffer[1024] = {};
        const std::uint32_t length =
            userDirectory->GetUserDirectory(buffer, static_cast<std::uint32_t>(sizeof(buffer)));
        if (length > 0 && length < sizeof(buffer)) {
            const int count = MultiByteToWideChar(CP_UTF8, 0, buffer, static_cast<int>(length),
                                                  nullptr, 0);
            if (count > 0) {
                base.resize(static_cast<std::size_t>(count));
                MultiByteToWideChar(CP_UTF8, 0, buffer, static_cast<int>(length), base.data(),
                                    count);
            }
        }
    }
    if (base.empty()) {
        wchar_t localAppData[MAX_PATH] = {};
        const DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", localAppData, MAX_PATH);
        if (length > 0 && length < MAX_PATH) {
            base.assign(localAppData, length);
        } else {
            base = L".";
        }
    }
    base += L"\\ck2se\\cache\\webview2";
    return base;
}

Ck2sePluginVersionData BuildVersionData() {
    Ck2sePluginVersionData data{};
    data.dataVersion = kCk2sePluginVersionDataVersion;
    data.pluginVersion = CK2UI_PLUGIN_VERSION;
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
    ck2ui::SetLogSink(&ForwardLog);
    ck2ui::engine::SetUserDataDirectory(ResolveUserDataDirectory(ck2se));
    ck2ui::Log(kLogLevel_Info, "load: WebView2 user data '%s'",
               Utf8FromWide(ck2ui::engine::UserDataDirectory()).c_str());

    const auto* trampoline =
        static_cast<const Ck2seTrampolineInterface*>(ck2se->QueryInterface(kInterface_Trampoline));
    if (trampoline == nullptr || trampoline->interfaceVersion < kInterfaceVersion_Trampoline ||
        trampoline->InstallByID == nullptr) {
        ck2ui::Log(kLogLevel_Error,
                   "load: the trampoline interface (v%u) is missing - CK2UI refuses to load",
                   kInterfaceVersion_Trampoline);
        return false;
    }

    const auto* addressLibrary = static_cast<const Ck2seAddressLibraryInterface*>(
        ck2se->QueryInterface(kInterface_AddressLibrary));
    if (addressLibrary == nullptr ||
        addressLibrary->interfaceVersion < kInterfaceVersion_AddressLibrary ||
        addressLibrary->LookupByID == nullptr) {
        ck2ui::Log(kLogLevel_Error,
                   "load: the address library interface (v%u) is missing - CK2UI refuses to load",
                   kInterfaceVersion_AddressLibrary);
        return false;
    }

    if (!ck2ui::render::InstallPresentHook(handle, trampoline)) {
        ck2ui::Log(kLogLevel_Error, "load: the Present hook (id 22318) was refused");
        return false;
    }
    ck2ui::Log(kLogLevel_Info, "hooks: Present hook installed (id 22318)");
    ck2ui::input::Install(handle, trampoline);

    // No WebView2 or WinRT call runs here: the browser runtime starts when the host
    // supplies its origin and a view first needs it, so the plugin loads without the
    // WebView2 Runtime installed.
    ck2ui::Log(kLogLevel_Info,
               "load: CK2UI ready (plugin %u.%u.%u, ABI %u, browser runtime lazy)",
               VersionMajor(CK2UI_PLUGIN_VERSION), VersionMinor(CK2UI_PLUGIN_VERSION),
               VersionPatch(CK2UI_PLUGIN_VERSION), CK2UI_ABI_VERSION);
    return true;
    } catch (...) {
        return false;
    }
}
