// Game-free harness for the CK2UI plugin scaffold: plugin exports, load refusal,
// flat ABI table and the fail-closed stub policy (no game, no WebView2 runtime).
#include "ck2se_plugin_api.h"
#include "ck2ui_abi.h"
#include "ck2ui_core.h"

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
    if (!g_log.empty()) g_log += "\n";
    if (level == kLogLevel_Error) g_log += "ERR:";
    g_log += buffer;
}

void FakePresentOriginal(void*) {}

bool FakeInstallById(PluginHandle, std::uint64_t id, void* detour, ck2se::HookHandle* out) {
    if (id != 22318ull || out == nullptr) return false;
    out->target = reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x1000));
    out->detour = detour;
    out->trampoline = reinterpret_cast<void*>(&FakePresentOriginal);
    out->id = id;
    out->token = 1;
    out->reserved = 0;
    return true;
}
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

std::string g_fakeUserDir;

std::uint32_t FakeGetUserDirectory(char* buffer, std::uint32_t capacity) {
    if (g_fakeUserDir.empty() || buffer == nullptr || capacity <= g_fakeUserDir.size()) return 0;
    std::memcpy(buffer, g_fakeUserDir.data(), g_fakeUserDir.size());
    buffer[g_fakeUserDir.size()] = '\0';
    return static_cast<std::uint32_t>(g_fakeUserDir.size());
}

std::uint32_t FakeGetModDirectory(char*, std::uint32_t) { return 0; }
std::uint32_t FakeGetActiveUserDirectory(char*, std::uint32_t) { return 0; }

const Ck2seUserDirectoryInterface g_userDirectoryInterface = {
    kInterfaceVersion_UserDirectory,
    &FakeGetUserDirectory,
    &FakeGetModDirectory,
    &FakeGetActiveUserDirectory,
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
        return const_cast<Ck2seUserDirectoryInterface*>(&g_userDirectoryInterface);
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

void RunPureCoreChecks() {
    using namespace ck2ui;

    Check(IsLoopbackOrigin("http://127.0.0.1:1066"), "core: accepts a loopback origin");
    Check(!IsLoopbackOrigin("http://127.0.0.1:0"), "core: refuses port zero");
    Check(!IsLoopbackOrigin("http://localhost:1066"), "core: refuses localhost");

    Rect rect{-10, -20, 2000, 100};
    const Rect clamped = ClampRectToClient(rect, Size{1000, 800}, 32, 32, 4096, 4096);
    Check(clamped.x == 0 && clamped.y == 0 && clamped.width == 1000 && clamped.height == 100,
          "core: clamps position and oversize width to the client area");
    const Rect centered = DefaultCenteredRect(Size{1000, 800});
    Check(centered.x == 340 && centered.y == 280 && centered.width == 320 &&
              centered.height == 240,
          "core: default rect is 320x240 centered");
    Check(IsEmpty(DefaultCenteredRect(Size{0, 0})), "core: default rect is empty without a client");

    Check(ScaleToPhysical(1180, 1.5) == 1770 && ScaleToPhysical(760, 2.0) == 1520,
          "core: logical view geometry scales to physical backbuffer pixels");
    Check(ScaleToLogicalSpan(2560, 1.5) == 1706 && ScaleToLogicalSpan(1920, 2.0) == 960,
          "core: the client area scales back to the largest logical span");
    const Rect physical = ScaleRectToPhysical(Rect{100, 50, 1180, 760}, 1.5);
    Check(physical.x == 150 && physical.y == 75 && physical.width == 1770 &&
              physical.height == 1140,
          "core: a view rect scales position and size by the UI scale");
    Check(ScaleRectToPhysical(Rect{0, 0, 320, 240}, 1.0).width == 320 &&
              ScaleToPhysical(1, 0.5) == 1 && ScaleToPhysical(1, 0.0) == 1,
          "core: scale 1 is identity and a positive logical span never rounds to zero");

    const Rect seed{20, 10, 300, 40};
    AnchorSeedState unknownClient = MakeAnchorSeed(
        seed, Size{0, 0}, kAnchorStretch, kAnchorLeftOrTop, 32, 32, 4096, 4096);
    Check(unknownClient.hasSeed && !unknownClient.marginsReady,
          "core: explicit anchors keep the seed until the first client area arrives");
    Check(EnsureAnchorMargins(unknownClient, Size{1000, 800}, kAnchorStretch, kAnchorLeftOrTop,
                              32, 32, 4096, 4096),
          "core: first client area captures anchor margins from the saved seed");
    Check(unknownClient.margins.left == 20 && unknownClient.margins.right == 680 &&
              unknownClient.margins.top == 10 && unknownClient.margins.bottom == 750,
          "core: delayed anchor capture uses the configured explicit rect");
    const Rect delayedLayout = ComputeAnchoredRect(
        seed, Size{1200, 900}, kAnchorStretch, kAnchorLeftOrTop, 32, 32, 4096, 4096,
        unknownClient.margins);
    Check(delayedLayout.x == 20 && delayedLayout.y == 10 && delayedLayout.width == 500 &&
              delayedLayout.height == 40,
          "core: delayed anchor margins relayout on the next client-area change");

    const AnchorMargins margins = CaptureAnchorMargins(
        seed, Size{1000, 800}, kAnchorStretch, kAnchorLeftOrTop, 32, 32, 4096, 4096);
    Check(margins.left == 20 && margins.right == 680 && margins.top == 10 && margins.bottom == 750,
          "core: stretch/top capture margins from the seed rect");
    const Rect stretched = ComputeAnchoredRect(
        seed, Size{1200, 900}, kAnchorStretch, kAnchorLeftOrTop, 32, 32, 4096, 4096, margins);
    Check(stretched.x == 20 && stretched.y == 10 && stretched.width == 500 &&
              stretched.height == 40,
          "core: stretch/top anchor layout follows the wider client");

    const Rect centerSeed{340, 280, 320, 240};
    const AnchorMargins centerMargins = CaptureAnchorMargins(
        centerSeed, Size{1000, 800}, kAnchorCenter, kAnchorCenter, 32, 32, 4096, 4096);
    const Rect recentered = ComputeAnchoredRect(
        centerSeed, Size{1200, 900}, kAnchorCenter, kAnchorCenter, 32, 32, 4096, 4096,
        centerMargins);
    Check(recentered.x == 440 && recentered.y == 330 && recentered.width == 320 &&
              recentered.height == 240,
          "core: center/center anchor recenters on a client-area change");

    const Rect edgeSeed{600, 500, 100, 50};
    const AnchorMargins edgeMargins = CaptureAnchorMargins(
        edgeSeed, Size{1000, 800}, kAnchorRightOrBottom, kAnchorRightOrBottom, 32, 32, 4096,
        4096);
    const Rect edged = ComputeAnchoredRect(
        edgeSeed, Size{1200, 900}, kAnchorRightOrBottom, kAnchorRightOrBottom, 32, 32, 4096,
        4096, edgeMargins);
    Check(edgeMargins.right == 300 && edgeMargins.bottom == 250 && edged.x == 800 &&
              edged.y == 600,
          "core: right/bottom anchor keeps edge margins");

    std::vector<StackEntry> entries = {
        {1, kZModeHardcodedBottom, false, 5, 1, 1},
        {2, kZModeHardcodedBottom, true, 1, 2, 2},
        {3, kZModeAuto, false, 0, 5, 3},
        {4, kZModeAuto, false, 0, 9, 1},
        {5, kZModeAuto, true, 0, 2, 4},
        {6, kZModeHardcodedTop, false, 3, 2, 2},
        {7, kZModeHardcodedTop, false, 3, 5, 5},
        {8, kZModeHardcodedTop, true, 0, 1, 1},
    };
    SortDrawOrder(entries);
    std::uint64_t order[8];
    for (std::size_t i = 0; i < entries.size(); ++i) order[i] = entries[i].id;
    const std::uint64_t expectedOrder[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    bool orderOk = true;
    for (std::size_t i = 0; i < entries.size(); ++i) orderOk = orderOk && order[i] == expectedOrder[i];
    Check(orderOk, "core: stack sorts by band, pinned, z/lastActiveSeq then createSeq");

    // Capture policy transitions used by the WebView2 host: visibility must precede
    // capture, Hide stops capture, and Show (including after hidden resize/navigate)
    // restarts it while an already-running capture is not restarted.
    {
        bool controllerVisible = false;
        bool wantVisible = false;
        bool captureStarted = false;
        bool captureItemReady = true;
        bool failed = false;
        wantVisible = true;
        Check(!ShouldStartCapture(true, controllerVisible, wantVisible, failed, captureItemReady,
                                  captureStarted),
              "core: capture waits for the controller to become visible");
        Check(ShouldShowController(true, controllerVisible, wantVisible, failed),
              "core: visible request shows the controller first");
        controllerVisible = true;
        Check(ShouldStartCapture(true, controllerVisible, wantVisible, failed, captureItemReady,
                                 captureStarted),
              "core: capture starts after the controller is visible");
        captureStarted = true;
        Check(!ShouldStartCapture(true, controllerVisible, wantVisible, failed, captureItemReady,
                                  captureStarted),
              "core: an already-running capture is not restarted");

        wantVisible = false;
        captureStarted = false;
        controllerVisible = false;
        Check(!ShouldStartCapture(true, controllerVisible, wantVisible, failed, captureItemReady,
                                  captureStarted),
              "core: Hide stops capture and hides the controller");

        wantVisible = true;
        Check(ShouldShowController(true, controllerVisible, wantVisible, failed),
              "core: Hide -> Show shows the controller again");
        controllerVisible = true;
        Check(ShouldStartCapture(true, controllerVisible, wantVisible, failed, captureItemReady,
                                 captureStarted),
              "core: Hide -> Show restarts capture at the same viewport size");

        wantVisible = false;
        captureStarted = false;
        controllerVisible = false;
        captureItemReady = false;
        Check(!ShouldStartCapture(true, controllerVisible, wantVisible, failed, captureItemReady,
                                  captureStarted),
              "core: resize while hidden leaves capture stopped");
        captureItemReady = true;
        wantVisible = true;
        controllerVisible = true;
        Check(ShouldStartCapture(true, controllerVisible, wantVisible, failed, captureItemReady,
                                 captureStarted),
              "core: Show after a hidden resize starts capture with the new item");

        wantVisible = false;
        captureStarted = false;
        controllerVisible = false;
        wantVisible = true;
        controllerVisible = true;
        Check(ShouldStartCapture(true, controllerVisible, wantVisible, failed, captureItemReady,
                                 captureStarted),
              "core: Show after hidden navigate/reload starts capture");
        Check(!ShouldStartCapture(true, controllerVisible, wantVisible, true, captureItemReady,
                                  false),
              "core: a failed view never starts capture");
        Check(!ShouldShowController(false, false, true, false),
              "core: an unready controller is not shown");
    }

    {
        std::vector<HitView> hitViews;
        HitView bottom;
        bottom.id = 10;
        bottom.order = {10, kZModeAuto, false, 0, 5, 2};
        bottom.rect = Rect{10, 10, 100, 100};
        bottom.interactive = true;
        HitView passiveTop;
        passiveTop.id = 20;
        passiveTop.order = {20, kZModeAuto, false, 0, 9, 3};
        passiveTop.rect = Rect{10, 10, 100, 100};
        passiveTop.interactive = false;
        HitView top;
        top.id = 30;
        top.order = {30, kZModeAuto, true, 0, 1, 4};
        top.rect = Rect{50, 50, 100, 100};
        top.interactive = true;
        hitViews = {bottom, passiveTop, top};
        Check(RectContains(bottom.rect, 10, 10) && !RectContains(bottom.rect, 110, 10),
              "core: rect hit test is inclusive at the top-left and exclusive at the far edge");
        Check(HitTestTopmost(hitViews, 20, 20) == 10,
              "core: click-through top view is skipped for an interactive view below");
        Check(HitTestTopmost(hitViews, 60, 60) == 30,
              "core: topmost interactive overlay wins hit testing");
        Check(HitTestTopmost(hitViews, 300, 300) == 0,
              "core: pointer outside every view hits nothing");
    }

    Check(KeyboardEligible(true, true, true, true, false, true),
          "core: interactive keyboard view with a live document is eligible");
    Check(!KeyboardEligible(true, true, true, true, true, true),
          "core: click-through views are never keyboard eligible");
    Check(!KeyboardEligible(true, true, true, true, false, false),
          "core: KeyboardCapture=false is never keyboard eligible");
    Check(!KeyboardEligible(true, true, false, true, false, true),
          "core: hidden views are not keyboard eligible");
    Check(!KeyboardEligible(true, true, true, false, false, true),
          "core: views without a document are not keyboard eligible");

    Check(IsValidMessageType("click") && IsValidMessageType("a"),
          "core: message type accepts 1..64 characters");
    Check(!IsValidMessageType("") && !IsValidMessageType(std::string(65, 'a')) &&
              !IsValidMessageType(std::string("a\nb")),
          "core: message type rejects empty, oversize and control characters");
    Check(IsValidJsonText("{\"n\":1}", 65536) && IsValidJsonText("null", 65536),
          "core: message JSON validation accepts values");
    Check(!IsValidJsonText("", 65536) && !IsValidJsonText("{", 65536) &&
              !IsValidJsonText("{}", 1),
          "core: message JSON validation rejects malformed and oversize values");

    Check(IsAllowedTopNavigation("http://127.0.0.1:1066", "hearth",
                                 "http://127.0.0.1:1066/ui/hearth/index.html") &&
              IsAllowedTopNavigation("http://127.0.0.1:1066", "hearth", "about:blank"),
          "core: top navigation allows the owning mod UI root");
    Check(!IsAllowedTopNavigation("http://127.0.0.1:1066", "hearth",
                                  "http://127.0.0.1:1066/ui/other/index.html") &&
              !IsAllowedTopNavigation("http://127.0.0.1:1066", "hearth",
                                      "https://example.com/"),
          "core: top navigation blocks other mods and remote pages");
    Check(IsAllowedFrameNavigation("http://127.0.0.1:1066",
                                   "http://127.0.0.1:1066/ui/other/frame.html") &&
              IsAllowedFrameNavigation("http://127.0.0.1:1066", "data:text/html,x"),
          "core: frames allow local UI paths and inline documents");
    Check(!IsAllowedFrameNavigation("http://127.0.0.1:1066", "https://example.com/x"),
          "core: frames block remote origins by default");
    Check(IsAllowedResourceUrl("http://127.0.0.1:1066",
                               "http://127.0.0.1:1066/game/assets/gfx/x.png") &&
              IsAllowedResourceUrl("http://127.0.0.1:1066", "blob:abc"),
          "core: resources allow the local origin and inline data");
    Check(!IsAllowedResourceUrl("http://127.0.0.1:1066", "https://cdn.example.com/x.js") &&
              !IsAllowedResourceUrl("http://127.0.0.1:1066", "file:///C:/x"),
          "core: resources block remote and file URLs by default");

    Check(PlanPageEvent(false, false, false, false) == PageEventAction::Queue,
          "core: events before the webview exists are queued, not dropped");
    Check(PlanPageEvent(false, true, false, false) == PageEventAction::Queue,
          "core: events before navigation completes are queued");
    Check(PlanPageEvent(false, true, true, false) == PageEventAction::Post,
          "core: events after navigation completes are posted");
    Check(PlanPageEvent(true, true, false, true) == PageEventAction::Post &&
              PlanPageEvent(true, false, false, true) == PageEventAction::Drop &&
              PlanPageEvent(true, true, true, false) == PageEventAction::Drop,
          "core: failed views accept only a best-effort closing notice with a webview");

    {
        std::vector<StackEntry> bump = {
            {1, kZModeAuto, false, 0, 5, 1},
            {2, kZModeAuto, false, 0, 9, 2},
        };
        SortDrawOrder(bump);
        Check(bump[0].id == 1 && bump[1].id == 2,
              "core: auto activation order starts by lastActiveSeq");
        bump[0].lastActiveSeq = 11;
        SortDrawOrder(bump);
        Check(bump[0].id == 2 && bump[1].id == 1,
              "core: an auto bump moves the view above earlier activations");
    }

    SourceResult source = ResolveLocalSource("http://127.0.0.1:1066", "hearth", "index.html");
    Check(source.ok && source.url == "http://127.0.0.1:1066/ui/hearth/index.html",
          "core: builds the local view URL");
    source = ResolveLocalSource("http://127.0.0.1:1066", "hearth", "panel/my page.html");
    Check(source.ok && source.url == "http://127.0.0.1:1066/ui/hearth/panel/my%20page.html",
          "core: percent-encodes spaces in the source path");
    source = ResolveLocalSource("http://127.0.0.1:1066", "hearth",
                                "http://127.0.0.1:1066/ui/hearth/panel/index.html");
    Check(source.ok && source.relative == "panel/index.html" &&
              source.url == "http://127.0.0.1:1066/ui/hearth/panel/index.html",
          "core: accepts an absolute URL under the owning mod root");
    const char* badSources[] = {
        "../secret.html",
        "/absolute.html",
        "panel/../../x.html",
        "a\\b.html",
        "a?x=1",
        "a#frag",
        "C:/x.html",
        "%2e%2e/x.html",
        "",
        "http://127.0.0.1:9999/ui/hearth/index.html",
        "https://example.com/index.html",
        "http://127.0.0.1:1066/ui/other/index.html",
    };
    bool rejectedAll = true;
    for (const char* bad : badSources) {
        if (ResolveLocalSource("http://127.0.0.1:1066", "hearth", bad).ok) rejectedAll = false;
    }
    Check(rejectedAll, "core: refuses traversal, absolute and foreign sources");
    Check(PercentEncodePath("a/b c%D0%9F") == "a/b%20c%D0%9F",
          "core: preserves existing percent escapes while encoding spaces");
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::printf("usage: ck2ui_plugin_test.exe <ck2ui.dll>\n");
        return 2;
    }

    const std::wstring dllPath = FromUtf8(argv[1]);
    if (dllPath.empty()) {
        std::printf("FAIL argument path is valid UTF-8\n");
        return 2;
    }

    static_assert(CK2UI_ABI_VERSION == 1, "this harness checks ABI version 1");
    static_assert(sizeof(Ck2UiApi) == 216, "Ck2UiApi layout");
    static_assert(sizeof(Ck2UiCallbacks) == 96, "Ck2UiCallbacks layout");
    static_assert(sizeof(Ck2UiViewConfig) == 88, "Ck2UiViewConfig layout");

    SetEnvironmentVariableW(L"CK2UI_DISABLE_BROWSER", L"1");
    g_fakeUserDir = "C:\\Fake CK2 User";
    RunPureCoreChecks();

    HMODULE module = LoadLibraryW(dllPath.c_str());
    Check(module != nullptr, "ck2ui.dll loads without the WebView2 runtime");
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
        Check(LastLog().find("C:\\Fake CK2 User\\ck2se\\cache\\webview2") != std::string::npos,
              "Load puts the WebView2 profile under <user dir>\\ck2se\\cache\\webview2");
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
