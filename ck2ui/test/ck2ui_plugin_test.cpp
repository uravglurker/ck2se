// Game-free harness for the CK2UI plugin scaffold: plugin exports, load refusal,
// flat ABI table and the fail-closed stub policy (no game, no WebView2 runtime).
#include "ck2se_plugin_api.h"
#include "ck2ui_abi.h"

#include <windows.h>

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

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
    const int size = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), -1, nullptr, 0, nullptr, nullptr);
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

std::string g_log;

std::string LastLog() {
    return g_log;
}

enum class Missing {
    None,
    QueryInterface,
    Logging,
    Trampoline,
    AddressLibrary,
};

Missing g_missing = Missing::None;

void FakeLog(PluginHandle plugin, std::uint32_t level, const char* format, ...) {
    (void)plugin;
    char buffer[1024];
    va_list args;
    va_start(args, format);
    const int written = std::vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    if (written < 0) return;
    buffer[sizeof(buffer) - 1] = '\0';
    g_log = buffer;
    if (level == kLogLevel_Error) g_log = std::string("ERR:") + g_log;
}

bool FakeInstallById(PluginHandle, std::uint64_t, void*, ck2se::HookHandle*) { return false; }
bool FakeUninstall(PluginHandle, const ck2se::HookHandle*) { return true; }
bool FakeInstallByAddress(PluginHandle, void*, void*, ck2se::HookHandle*) { return false; }
std::uintptr_t FakeLookupById(std::uint64_t) { return 0; }
PluginHandle FakeGetPluginHandle() { return 7; }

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

int g_callbackCalls = 0;

void CK2UI_CALL OnAvailability(void*, uint32_t, const char*) { ++g_callbackCalls; }
void CK2UI_CALL OnClientArea(void*, Ck2UiSize) { ++g_callbackCalls; }
void CK2UI_CALL OnShown(void*, Ck2UiView*, uint64_t) { ++g_callbackCalls; }
void CK2UI_CALL OnReady(void*, Ck2UiView*, uint64_t) { ++g_callbackCalls; }
void CK2UI_CALL OnMessage(void*, Ck2UiView*, uint64_t, const char*, const char*) {
    ++g_callbackCalls;
}
void CK2UI_CALL OnClosed(void*, Ck2UiView*, uint64_t, uint32_t) { ++g_callbackCalls; }
void CK2UI_CALL OnFailed(void*, Ck2UiView*, uint64_t, const char*) { ++g_callbackCalls; }
void CK2UI_CALL OnKeyboard(void*, Ck2UiView*, uint64_t, uint8_t) { ++g_callbackCalls; }
void CK2UI_CALL OnGeometry(void*, Ck2UiView*, uint64_t, Ck2UiRect, uint32_t) {
    ++g_callbackCalls;
}

using AbiVersionFn = uint32_t(CK2UI_CALL*)(void);
using GetApiFn = const Ck2UiApi*(CK2UI_CALL*)(void);
using PluginLoadFn = bool (*)(const Ck2seInterface*);

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::printf("usage: ck2ui_plugin_test.exe <CK2UI.dll>\n");
        return 2;
    }

    const std::wstring dllPath = FromUtf8(argv[1]);
    if (dllPath.empty()) {
        std::printf("FAIL argument path is valid UTF-8\n");
        return 2;
    }

    static_assert(CK2UI_ABI_VERSION == 1, "this harness checks ABI version 1");
    static_assert(sizeof(Ck2UiApi) == 216, "Ck2UiApi layout");
    static_assert(sizeof(Ck2UiCallbacks) == 88, "Ck2UiCallbacks layout");
    static_assert(sizeof(Ck2UiViewConfig) == 88, "Ck2UiViewConfig layout");

    HMODULE module = LoadLibraryW(dllPath.c_str());
    Check(module != nullptr, "CK2UI.dll loads without the WebView2 runtime");
    if (module == nullptr) {
        std::printf("       LoadLibraryW failed: win32 %lu\n",
                    static_cast<unsigned long>(GetLastError()));
        return 1;
    }
    Check(GetModuleHandleW(L"WebView2Loader.dll") == nullptr,
          "loading the plugin does not load WebView2Loader.dll");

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
        Check(std::strcmp(version->name, "CK2UI") == 0, "plugin names itself CK2UI");
        Check(version->author[0] != '\0', "plugin declares an author");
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
        Ck2seInterface api = MakeInterface();
        api.QueryInterface = nullptr;
        Check(!load(&api), "Load refuses an interface table without QueryInterface");
    }
    {
        g_missing = Missing::QueryInterface;
        g_log.clear();
        Ck2seInterface api = MakeInterface();
        Check(!load(&api), "Load fails closed when QueryInterface answers null");
        g_missing = Missing::None;
    }
    {
        g_missing = Missing::Logging;
        g_log.clear();
        Ck2seInterface api = MakeInterface();
        Check(!load(&api), "Load fails closed when the Logging interface is missing");
        g_missing = Missing::None;
    }
    {
        g_missing = Missing::Trampoline;
        g_log.clear();
        Ck2seInterface api = MakeInterface();
        Check(!load(&api), "Load fails closed when the Trampoline interface is missing");
        Check(LastLog().find("trampoline") != std::string::npos,
              "Load logs the missing Trampoline interface");
        g_missing = Missing::None;
    }
    {
        g_missing = Missing::AddressLibrary;
        g_log.clear();
        Ck2seInterface api = MakeInterface();
        Check(!load(&api), "Load fails closed when the AddressLibrary interface is missing");
        Check(LastLog().find("address library") != std::string::npos,
              "Load logs the missing AddressLibrary interface");
        g_missing = Missing::None;
    }
    {
        g_log.clear();
        Ck2seInterface api = MakeInterface();
        Check(load(&api), "Load succeeds with Logging, Trampoline and AddressLibrary present");
        Check(LastLog().find("load: CK2UI ready") != std::string::npos,
              "Load logs readiness");
        Check(GetModuleHandleW(L"WebView2Loader.dll") == nullptr,
              "Load does not initialize or load WebView2");
    }

    const auto abiVersion =
        reinterpret_cast<AbiVersionFn>(GetProcAddress(module, "Ck2ui_AbiVersion"));
    const auto getApi = reinterpret_cast<GetApiFn>(GetProcAddress(module, "Ck2ui_GetApi"));
    Check(abiVersion != nullptr, "exports Ck2ui_AbiVersion");
    Check(getApi != nullptr, "exports Ck2ui_GetApi");
    if (abiVersion == nullptr || getApi == nullptr) return 1;
    Check(abiVersion() == CK2UI_ABI_VERSION, "Ck2ui_AbiVersion reports ABI 1");

    const Ck2UiApi* api = getApi();
    Check(api != nullptr, "Ck2ui_GetApi returns a table");
    if (api == nullptr) return 1;
    Check(api->abiVersion == CK2UI_ABI_VERSION, "table abiVersion is 1");
    Check(api->structSize == sizeof(Ck2UiApi), "table structSize matches the header");
    Check(api->SetCallbacks != nullptr && api->Availability != nullptr &&
              api->LastError != nullptr && api->Phase != nullptr &&
              api->DevToolsEnabled != nullptr && api->ClientArea != nullptr &&
              api->ViewCreate != nullptr && api->ViewConfigure != nullptr &&
              api->ViewDestroy != nullptr && api->ViewShow != nullptr &&
              api->ViewHide != nullptr && api->ViewClose != nullptr &&
              api->ViewReload != nullptr && api->ViewNavigate != nullptr &&
              api->ViewSetRect != nullptr && api->ViewMoveTo != nullptr &&
              api->ViewResize != nullptr && api->ViewSetAnchors != nullptr &&
              api->ViewFocus != nullptr && api->ViewReleaseKeyboard != nullptr &&
              api->ViewSend != nullptr && api->ViewSetAudioEnabled != nullptr &&
              api->ViewOpenDevTools != nullptr && api->AllowRemoteOrigin != nullptr &&
              api->SetAudio != nullptr && api->SetOrigin != nullptr,
          "every flat ABI entry is populated");
    Check(api->SetOrigin("http://127.0.0.1:1066") == 1,
          "SetOrigin accepts the loopback listener origin");
    Check(api->SetOrigin("http://127.0.0.1:65535") == 1,
          "SetOrigin accepts the highest port");
    Check(api->SetOrigin("http://127.0.0.1:0") == 0,
          "SetOrigin refuses port zero");
    Check(api->SetOrigin("http://127.0.0.1:65536") == 0,
          "SetOrigin refuses a port above 65535");
    Check(api->SetOrigin("http://127.0.0.1") == 0,
          "SetOrigin refuses an origin without a port");
    Check(api->SetOrigin("http://127.0.0.1:1066/ui") == 0,
          "SetOrigin refuses an origin with a path");
    Check(api->SetOrigin("http://localhost:1066") == 0,
          "SetOrigin refuses a non-IP loopback name");
    Check(api->SetOrigin("https://127.0.0.1:1066") == 0,
          "SetOrigin refuses a non-http scheme");
    Check(api->SetOrigin(nullptr) == 0, "SetOrigin refuses null");

    Check(api->Availability() == kCk2UiAvailability_Unavailable,
          "stub backend reports Unavailable");
    Check(api->LastError() != nullptr && api->LastError()[0] != '\0',
          "stub backend reports a non-empty LastError");
    Check(api->Phase() == kCk2UiGamePhase_Unknown, "stub backend reports phase Unknown");
    Check(api->DevToolsEnabled() == 0, "stub backend keeps devtools disabled");
    {
        const Ck2UiSize area = api->ClientArea();
        Check(area.width == 0 && area.height == 0, "stub backend reports an empty ClientArea");
    }

    Ck2UiCallbacks callbacks{};
    callbacks.version = CK2UI_CALLBACKS_VERSION;
    callbacks.structSize = sizeof(Ck2UiCallbacks);
    callbacks.user = &g_callbackCalls;
    callbacks.availabilityChanged = &OnAvailability;
    callbacks.clientAreaChanged = &OnClientArea;
    callbacks.viewShown = &OnShown;
    callbacks.viewReady = &OnReady;
    callbacks.viewMessage = &OnMessage;
    callbacks.viewClosed = &OnClosed;
    callbacks.viewFailed = &OnFailed;
    callbacks.viewKeyboardChanged = &OnKeyboard;
    callbacks.viewGeometryChanged = &OnGeometry;
    Check(api->SetCallbacks(&callbacks) == 1, "SetCallbacks accepts a current callback struct");
    Check(api->SetCallbacks(nullptr) == 0, "SetCallbacks refuses null");
    {
        Ck2UiCallbacks invalid = callbacks;
        invalid.version = CK2UI_CALLBACKS_VERSION + 1;
        Check(api->SetCallbacks(&invalid) == 0, "SetCallbacks refuses an unknown version");
        invalid = callbacks;
        invalid.structSize = sizeof(Ck2UiCallbacks) - 1;
        Check(api->SetCallbacks(&invalid) == 0, "SetCallbacks refuses a short struct");
    }

    Ck2UiView* view = reinterpret_cast<Ck2UiView*>(static_cast<std::uintptr_t>(0x1234));
    Check(api->ViewCreate("mod", "view", &view) == 0,
          "ViewCreate fails closed while unavailable");
    Check(view == nullptr, "ViewCreate clears the out handle on refusal");
    Check(api->ViewCreate("mod", "view", nullptr) == 0, "ViewCreate refuses a null out handle");

    Ck2UiViewConfig config{};
    config.structSize = sizeof(Ck2UiViewConfig);
    config.source = "index.html";
    config.rect = Ck2UiRect{10, 20, 320, 240};
    config.minWidth = 32;
    config.minHeight = 32;
    config.maxWidth = 4096;
    config.maxHeight = 4096;
    config.opacity = 1.0;
    config.zMode = kCk2UiZMode_Auto;
    config.horizontalAnchor = kCk2UiHorizontalAnchor_None;
    config.verticalAnchor = kCk2UiVerticalAnchor_None;
    config.keyboardCapture = 1;
    config.audioEnabled = 1;
    config.hasRect = 1;

    Check(api->ViewConfigure(nullptr, &config) == 0, "ViewConfigure refuses a null view");
    Check(api->ViewConfigure(nullptr, nullptr) == 0, "ViewConfigure refuses null config");
    Check(api->ViewShow(nullptr) == 0, "ViewShow fails closed");
    Check(api->ViewHide(nullptr) == 0, "ViewHide fails closed");
    Check(api->ViewClose(nullptr) == 0, "ViewClose fails closed");
    Check(api->ViewReload(nullptr) == 0, "ViewReload fails closed");
    Check(api->ViewNavigate(nullptr, "index.html") == 0, "ViewNavigate fails closed");
    Check(api->ViewSetRect(nullptr, Ck2UiRect{0, 0, 100, 100}) == 0,
          "ViewSetRect fails closed");
    Check(api->ViewMoveTo(nullptr, 1, 2) == 0, "ViewMoveTo fails closed");
    Check(api->ViewResize(nullptr, 100, 100) == 0, "ViewResize fails closed");
    Check(api->ViewSetAnchors(nullptr, kCk2UiHorizontalAnchor_Stretch,
                              kCk2UiVerticalAnchor_Top) == 0,
          "ViewSetAnchors fails closed");
    Check(api->ViewFocus(nullptr) == 0, "ViewFocus fails closed");
    Check(api->ViewReleaseKeyboard(nullptr) == 0, "ViewReleaseKeyboard fails closed");
    Check(api->ViewSend(nullptr, "ping", "null") == 0, "ViewSend fails closed");
    Check(api->ViewSetAudioEnabled(nullptr, 1) == 0, "ViewSetAudioEnabled fails closed");
    Check(api->ViewOpenDevTools(nullptr) == 0, "ViewOpenDevTools fails closed");
    api->ViewDestroy(nullptr);
    Check(api->AllowRemoteOrigin("mod", "https://example.com") == 0,
          "AllowRemoteOrigin fails closed");
    Check(api->SetAudio("mod", 1, 0.5) == 0, "SetAudio fails closed");
    Check(g_callbackCalls == 0, "the unavailable stub fires no callbacks");

    std::printf("%d check(s), %d failure(s)\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
