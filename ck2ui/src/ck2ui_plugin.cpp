#include "ck2se_plugin_api.h"
#include "ck2ui_abi.h"

#include <cstdarg>
#include <cstdio>

#ifndef CK2UI_PLUGIN_VERSION
#error "CK2UI_PLUGIN_VERSION must be defined by the build from the repository VERSION."
#endif

namespace {

constexpr const char* kPluginName = "CK2UI";
constexpr const char* kPluginAuthor = "CK2SE contributors";

PluginHandle g_handle = kPluginHandle_Invalid;
const Ck2seLoggingInterface* g_logging = nullptr;
const Ck2seTrampolineInterface* g_trampoline = nullptr;
const Ck2seAddressLibraryInterface* g_addressLibrary = nullptr;

void Log(std::uint32_t level, const char* format, ...) {
    if (g_logging == nullptr || g_logging->Log == nullptr || format == nullptr) return;
    char text[1024];
    va_list args;
    va_start(args, format);
    const int written = std::vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    if (written < 0) return;
    text[sizeof(text) - 1] = '\0';
    g_logging->Log(g_handle, level, "%s", text);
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

    g_handle = ck2se->GetPluginHandle();
    g_logging =
        static_cast<const Ck2seLoggingInterface*>(ck2se->QueryInterface(kInterface_Logging));
    if (g_logging == nullptr || g_logging->interfaceVersion < kInterfaceVersion_Logging ||
        g_logging->Log == nullptr) {
        return false;
    }

    g_trampoline =
        static_cast<const Ck2seTrampolineInterface*>(ck2se->QueryInterface(kInterface_Trampoline));
    if (g_trampoline == nullptr || g_trampoline->interfaceVersion < kInterfaceVersion_Trampoline ||
        g_trampoline->InstallByID == nullptr) {
        Log(kLogLevel_Error,
            "load: the trampoline interface (v%u) is missing - CK2UI refuses to load",
            kInterfaceVersion_Trampoline);
        return false;
    }

    g_addressLibrary = static_cast<const Ck2seAddressLibraryInterface*>(
        ck2se->QueryInterface(kInterface_AddressLibrary));
    if (g_addressLibrary == nullptr ||
        g_addressLibrary->interfaceVersion < kInterfaceVersion_AddressLibrary ||
        g_addressLibrary->LookupByID == nullptr) {
        Log(kLogLevel_Error,
            "load: the address library interface (v%u) is missing - CK2UI refuses to load",
            kInterfaceVersion_AddressLibrary);
        return false;
    }

    // No WebView2 or WinRT call runs here: the browser runtime initializes lazily on
    // the first view that needs it, so the plugin loads without the runtime installed.
    Log(kLogLevel_Info,
        "load: CK2UI ready (plugin %u.%u.%u, ABI %u, browser runtime lazy)",
        VersionMajor(CK2UI_PLUGIN_VERSION), VersionMinor(CK2UI_PLUGIN_VERSION),
        VersionPatch(CK2UI_PLUGIN_VERSION), CK2UI_ABI_VERSION);
    return true;
}
