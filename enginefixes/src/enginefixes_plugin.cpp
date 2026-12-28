#include "ck2se_plugin_api.h"
#include "enginefixes_config.h"
#include "enginefixes_dpi.h"
#include "enginefixes_edgepan.h"
#include "enginefixes_refresh.h"
#include "enginefixes_window.h"

#include <windows.h>

#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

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
    return base;
}

// High-DPI mode: process per-monitor awareness is set in Load while the game is
// still suspended, and the Graphics constructor hook injects an automatic
// gui_scale for the display DPI without persisting it.
constexpr std::uint64_t kIdGraphicsCtor = 22291ull;    // Graphics constructor
constexpr std::uint64_t kIdSystemSettings = 202274ull;  // system settings pointer slot

// Edge-pan focus gate: the camera update (CK2AL id 11749) gates the cursor
// edge pan on window_active_flag (CK2AL data id 202271), a byte the pump sets
// on SHOWN/MOVED/RESIZED/FOCUS_GAINED/mouse-down and only clears on
// FOCUS_LOST/MINIMIZED. A window created without input focus never gets
// FOCUS_LOST, so the byte stays set and the camera reads the global cursor
// while the game is unfocused.
constexpr std::uint64_t kIdCameraUpdate = 11749ull;       // map camera update + edge pan
constexpr std::uint64_t kIdCameraProjection = 23891ull;   // base camera projection rebuild
constexpr std::uint64_t kIdMouseGetter = 23031ull;        // hardware mouse position getter
constexpr std::uint64_t kIdWindowActiveFlag = 202271ull;  // window_active_flag byte
constexpr std::size_t kCameraGraphics = 0x00;             // camera owns its Graphics*
constexpr std::size_t kCameraBaseCamera = 0x10;           // embedded base camera subobject
constexpr std::size_t kCameraAspect = 0x190;              // base+0x180: projection aspect
constexpr std::size_t kCameraOrtho = 0x1a0;               // base+0x190: ortho mode flag
constexpr std::size_t kCameraEdgeBounds = 0xac4;          // 4 int32: left, top, right, bottom

constexpr std::size_t kSystemSettingsGraphicsSettings = 0x10;
constexpr std::size_t kSettingsWidth = 0x48;
constexpr std::size_t kSettingsHeight = 0x4c;
constexpr std::size_t kSettingsRefreshRate = 0x54;
constexpr std::size_t kSettingsFullScreen = 0x58;
constexpr std::size_t kSettingsBorderless = 0x59;
constexpr std::size_t kSettingsGuiScale = 0x70;
constexpr std::size_t kSettingsGuiScaleMin = 0x74;
constexpr std::size_t kSettingsGuiScaleMax = 0x78;
constexpr std::size_t kSettingsGuiScaleFontThreshold = 0x7c;

// Refresh-rate tracking: GraphicsSettings+0x54 (refreshRate) is consumed by
// Graphics::Init (CK2AL id 22293): fullscreen device creation puts it into
// D3DPRESENT_PARAMETERS.FullScreen_RefreshRateInHz (renderer+0x68) and the
// Options refresh list selects/saves it. Windowed/borderless present with
// Refresh=0 (D3D9 ignores it for windowed swap chains). The DisplayConfig /
// EnumDisplaySettings entry points are resolved dynamically from user32.dll.
using GraphicsCtorFn = void* (*)(void*, std::uintptr_t, void*, void*);
using GetDpiForWindowFn = UINT(WINAPI*)(HWND);
using MonitorFromPointFn = HMONITOR(WINAPI*)(POINT, DWORD);
using MonitorFromWindowFn = HMONITOR(WINAPI*)(HWND, DWORD);
using GetMonitorInfoAFn = BOOL(WINAPI*)(HMONITOR, LPMONITORINFO);
using GetDpiForMonitorFn = HRESULT(WINAPI*)(HMONITOR, int, UINT*, UINT*);
using GetDisplayConfigBufferSizesFn = LONG(WINAPI*)(UINT32, UINT32*, UINT32*);
using QueryDisplayConfigFn = LONG(WINAPI*)(UINT32, UINT32*, DISPLAYCONFIG_PATH_INFO*, UINT32*,
                                           DISPLAYCONFIG_MODE_INFO*,
                                           DISPLAYCONFIG_TOPOLOGY_ID*);
using DisplayConfigGetDeviceInfoFn = LONG(WINAPI*)(DISPLAYCONFIG_DEVICE_INFO_HEADER*);
using EnumDisplaySettingsExWFn = BOOL(WINAPI*)(LPCWSTR, DWORD, DEVMODEW*, DWORD);

std::uintptr_t g_systemSettingsSlot = 0;
ck2se::HookHandle g_gfxCtorHook{};
GraphicsCtorFn g_gfxCtorOriginal = nullptr;
GetDpiForWindowFn g_getDpiForWindow = nullptr;
MonitorFromPointFn g_monitorFromPoint = nullptr;
MonitorFromWindowFn g_monitorFromWindow = nullptr;
GetMonitorInfoAFn g_getMonitorInfoA = nullptr;
GetDpiForMonitorFn g_getDpiForMonitor = nullptr;
GetDisplayConfigBufferSizesFn g_getDisplayConfigBufferSizes = nullptr;
QueryDisplayConfigFn g_queryDisplayConfig = nullptr;
DisplayConfigGetDeviceInfoFn g_displayConfigGetDeviceInfo = nullptr;
EnumDisplaySettingsExWFn g_enumDisplaySettingsExW = nullptr;
std::atomic<int> g_dpiScalePercent{enginefixes::kDpiScalePercentDefault};
bool g_autoScaleArmed = false;
bool g_autoRefreshArmed = false;
int g_appliedRefreshHz = 0;
char g_appliedRefreshDevice[32] = {};
int g_lastKnownRefreshHz = 0;
unsigned long long g_lastRefreshPollMs = 0;

// Resizable windowed window (true render resize): the pump samples the SDL
// client size and the shared frame-ready entry (CK2AL id 22327, called by every
// render path before drawing) applies the settled size: present parameters,
// engine device reset, render/logical sizes, transforms and viewport.
constexpr std::uint64_t kIdEventPump = 24172ull;            // per-frame SDL event pump
constexpr std::uint64_t kIdFrameReady = 22327ull;           // shared frame-ready / device check
constexpr std::uint64_t kIdSdlWindow = 202273ull;           // global SDL_Window* slot
constexpr std::uint64_t kIdReleaseBackbuffer = 22319ull;    // release backbuffer/depth
constexpr std::uint64_t kIdResetDevice = 25029ull;          // IDirect3DDevice9::Reset wrapper
constexpr std::uint64_t kIdRequeryBackbuffer = 22320ull;    // re-query backbuffer/depth
constexpr std::uint64_t kIdReleaseListEntry = 5576ull;      // release one managed list entry
constexpr std::uint64_t kIdRecreateListEntry = 22351ull;    // re-create one managed list entry
constexpr std::uint64_t kIdReleaseVectorEntry = 22350ull;   // release one managed vector entry
constexpr std::uint64_t kIdRecreateVectorEntry = 22352ull;  // re-create one managed vector entry
constexpr std::uint64_t kIdApplyViewport = 22310ull;        // push viewport and render state
constexpr std::uint64_t kIdProjectionMatrix = 7558ull;      // Graphics::Init projection matrix builder
constexpr std::uint64_t kIdGfxSpriteDraw = 24907ull;        // textSpriteType sprite draw (ortho matrix at +0x2b8)
constexpr std::uint64_t kIdSpriteDraw = 23207ull;           // spriteType sprite draw (ortho matrix at +0xec)
constexpr std::uint64_t kIdFrontendBuild = 13092ull;        // frontend enter/build (vtable +0x20, pinned check)
constexpr std::uint64_t kIdFrontendTeardown = 13094ull;     // frontend leave/teardown (vtable +0x28, pinned check)
constexpr std::uint64_t kIdTooltipOverlayFree = 22858ull;   // frees the tooltip overlay singleton
constexpr std::uint64_t kIdIdlerEnter = 12088ull;           // in-game idler enter/build (vtable +0x20)
constexpr std::uint64_t kIdIdlerLeave = 12092ull;           // in-game idler leave/release (vtable +0x28)
// Main-menu Steam promo browser suppression: the store window opener
// (FUN_140C662A0) opens the rtt_view window and the extend_browser_window
// button handler (FUN_14072E4B0) dereferences the controller's rtt_view field
// without a null check, so both are hooked together.
constexpr std::uint64_t kIdStoreWindowOpener = 22693ull;    // store top-level window opener
constexpr std::uint64_t kIdExtendBrowserWindow = 13329ull;  // main-menu extend_browser_window handler

// Frontend rebuild: pinned vtable RVAs in the main module and the frontend
// object fields the engine reads/writes on teardown and build.
constexpr std::uintptr_t kFrontendVtableRva = 0x1064B80;
constexpr std::uintptr_t kIdlerVtableRva = 0x105AA20;
constexpr std::size_t kFrontendBuildSlot = 0x20;
constexpr std::size_t kFrontendTeardownSlot = 0x28;
constexpr std::size_t kFrontendStore = 0x310;
constexpr std::size_t kFrontendApp = 0x368;
constexpr std::size_t kFrontendView = 0x7a0;
constexpr std::size_t kFrontendTooltip = 0x5a8;
constexpr std::size_t kFrontendRoot = 0x1388;
constexpr std::size_t kFrontendLaunchPending = 0x1425;
constexpr std::size_t kFrontendRightClickMenu = 0x3e8;
constexpr std::size_t kFrontendControllers = 0x1408;
constexpr std::size_t kFrontendControllersEnd = 0x1410;
constexpr std::size_t kMainMenuControllerIndex = 0;
constexpr std::size_t kMainMenuControllerRttView = 0x18;
constexpr std::size_t kMenuSettingsControllerEntry = 0x18;  // controller-vector entry 3
constexpr std::size_t kStoreRegistryBegin = 0x90;           // registered element pointers
constexpr std::size_t kStoreRegistryEnd = 0x98;
constexpr std::size_t kWindowElementOffset = 0x28;
constexpr std::size_t kElementFlags = 0x5c;
constexpr std::size_t kElementHideSlot = 0x78;
constexpr std::size_t kWindowKillSlot = 0xb0;
constexpr std::size_t kMaxFrontendControllers = 64;
constexpr std::size_t kMaxStoreRegistryEntries = 32768;
constexpr int kMaxStaleMenuSettingsWindows = 64;
constexpr std::size_t kFrontendWindowContext = 0x5c0;
constexpr std::size_t kFrontendGraphics = 0x5b8;
constexpr std::size_t kWindowContextLogical = 0xd8;
constexpr std::size_t kFrontendLastTickTime = 0x1428;
constexpr std::size_t kFrontendElapsedTime = 0x1430;
constexpr std::size_t kFrontendControllerCount = 8;
constexpr std::size_t kAppViewSwapPending = 0xe0;
constexpr std::size_t kAppMapContext = 0x208;  // persistent map icon context
constexpr std::size_t kWindowDefinition = 0xc8;
constexpr std::size_t kWindowSubwindowsBegin = 0x780;
constexpr std::size_t kWindowSubwindowsEnd = 0x788;
constexpr std::size_t kWindowSubwindowEntrySize = 0x28;
constexpr std::size_t kWindowSubwindowChild = 0x20;
constexpr std::size_t kDefinitionLogical = 0xd8;
constexpr std::size_t kDefinitionFullscreen = 0x370;
constexpr int kMaxFrontendDefinitionNodes = 512;
constexpr int kMaxFrontendDefinitionDepth = 16;
constexpr std::size_t kMaxFrontendSubwindows = 256;

// In-game idler (vtable base+0x105AA20): the HUD builder subobject at
// idler+0x3e0 (vtable base+0x105B468, slot 0 = builder base+0x68A440) creates
// the HUD root and its controllers; leave is a partial release that expects the
// idler to be destroyed next, so an in-place leave/enter must preserve or
// repair the fields listed here.
constexpr std::uintptr_t kIdlerEnterRva = 0x661910;
constexpr std::uintptr_t kIdlerLeaveRva = 0x667DD0;
constexpr std::uintptr_t kIdlerGuiSubobjectVtableRva = 0x105B468;
constexpr std::uintptr_t kIdlerHudBuilderRva = 0x68A440;
constexpr std::size_t kIdlerEnterSlot = 0x20;
constexpr std::size_t kIdlerLeaveSlot = 0x28;
constexpr std::size_t kIdlerView = 0x57d0;
constexpr std::size_t kIdlerRoot = 0x5388;
constexpr std::size_t kIdlerController430 = 0x430;
constexpr std::size_t kIdlerController438 = 0x438;
constexpr std::size_t kIdlerStale6608 = 0x6608;
constexpr std::size_t kIdlerStale6680 = 0x6680;
constexpr std::size_t kIdlerFarObject = 0x2600;
constexpr std::size_t kIdlerControllerVectorBegin = 0x3338;
constexpr std::size_t kIdlerControllerVectorEnd = 0x3340;
constexpr std::size_t kIdlerMenuBanner = 0x6620;
constexpr std::size_t kIdlerSuccessionView = 0x6728;
constexpr std::size_t kIdlerEventWaitCount = 0x16c8;
constexpr std::size_t kIdlerSinglePlayer = 0x328;
constexpr std::size_t kIdlerWindowContext = 0x57e8;  // idler+0xafd: store window context
constexpr std::size_t kIdlerGraphics = 0x57e0;       // idler+0xafc: Graphics pointer
constexpr std::size_t kMaxFontResourceNodes = 4096;
constexpr std::size_t kIdlerLastDateCache = 0x57c8;  // idler+0xaf9: date text cache
constexpr std::size_t kIdlerOutliner = 0x6748;        // outliner controller (idler+0xce9)
constexpr std::size_t kOutlinerWindow = 0x0;
constexpr std::size_t kOutlinerConfigWindow = 0x28;
constexpr std::size_t kIdlerMultiUnitPanel = 0x5400;  // <0xa80> multi_unitpanel window
constexpr std::size_t kIdlerDraggedWindow = 0x59f8;   // <0xb3f> dragged_window
constexpr std::size_t kIdlerDiplomacyIcons = 0x6738;  // <0xce7> diplomacy message icons window
constexpr std::size_t kIdlerWarIcons = 0x53c8;        // <0xa79> war icon box controller
// The war icon box controller (base+0x10D84A0) opens the waricon_box window
// at +0x88; per-tick FUN_140bf4bf0 embeds one waricon window per war in it
// and keeps per-war entries (stride 0x50, vector at +0x98/+0xa0) whose +0x10
// holds the open war overview controller (base+0x10D84B0, window at +0x48).
constexpr std::size_t kWarIconEntryBegin = 0x98;
constexpr std::size_t kWarIconEntryEnd = 0xa0;
constexpr std::size_t kWarIconEntryOverview = 0x10;
constexpr std::size_t kWarIconEntrySize = 0x50;
constexpr std::size_t kMaxWarIconEntries = 64;
constexpr std::size_t kIdlerCombatController = 0x53f8;  // <0xa7f> combat controller
// The unit-panel tick FUN_14066f180 lazily creates the combat controller
// (FUN_1403c1680) at idler+0x53f8; its flank sub-controllers at +0x278/+0x280
// open flank_designer_window top-level windows into flank controller+0x38.
// Leave never kills the old controller or its windows and enter zeroes
// idler+0x53f8, so an open formation menu stays visible at the old layout.
// Kill the open flank_designer_window windows and clear the handles so the next
// open builds fresh ones at the rebuilt layout.
constexpr std::size_t kIdlerAlerts = 0x6708;          // idler+0xce1: alert icon controller
// The alert icon controller (FUN_14013b5e0) is constructed with the idler and
// survives leave/enter; each of its 0x45 entries (stride 0x508) holds one
// alerticon_window at entry+0x28. The window draw objects cache the render
// size from open time, so a persisted window stays at the old layout even
// though the controller's per-frame tick repositions it; the rebuild kills the
// open alerticon windows and resets the active count so the tick reopens the
// active alerts at the new layout.
constexpr std::uintptr_t kIdlerSuccessionViewVtableRva = 0x108D470;
constexpr std::size_t kSuccessionViewGuiWindow = 0x138;
constexpr std::size_t kGuiWindowElementVisible = 0x28 + 0x5d;
constexpr unsigned char kElementVisibleBit = 0x04;
// Topbar resource-row layout state on the idler (FUN_14066b170): the two
// applied-layout bytes and the right-bar extension vector. The constructor
// zeroes them; leave keeps them, so a rebuild would skip the one-time layout
// pass for the newly built topbar elements unless they are reset to the
// constructor state. Also the store's named GUI definition tree (a ternary
// search tree keyed by name at store+0x58) holds the parsed window
// definitions: fullscreen definitions cache the logical screen size at +0xd8
// and are read when any window opens (including dialogs opened after the
// rebuild), so every fullscreen window definition must be refreshed, not only
// the instantiated window tree.
constexpr std::size_t kStoreDefinitionRoot = 0x58;
constexpr std::size_t kWindowDefinitionFullscreen = 0x370;
constexpr std::size_t kWindowDefinitionLogical = 0xd8;
constexpr std::size_t kDefinitionNodeValue = 0x00;
constexpr std::size_t kDefinitionNodeKey = 0x08;
constexpr std::size_t kDefinitionNodeLeft = 0x10;
constexpr std::size_t kDefinitionNodeRight = 0x18;
constexpr std::size_t kDefinitionNodeMid = 0x20;
constexpr int kMaxDefinitionNodes = 65536;
constexpr int kDefinitionStackSize = 4096;
constexpr std::size_t kIdlerTopbarState = 0x6a48;
constexpr std::size_t kIdlerTopbarExtBegin = 0x6a50;
constexpr std::size_t kIdlerTopbarExtEnd = 0x6a58;

constexpr std::size_t kGraphicsRenderer = 0x88;
constexpr std::size_t kGraphicsRenderWidth = 0x1d8;
constexpr std::size_t kGraphicsRenderHeight = 0x1dc;
constexpr std::size_t kGraphicsLogicalWidth = 0x1e0;
constexpr std::size_t kGraphicsLogicalHeight = 0x1e4;
constexpr std::size_t kGraphicsGuiScale = 0x1e8;
constexpr std::size_t kGraphicsFontFlag = 0x26c;
// Render views registered on Graphics: head node at +0x188, count at +0x198.
// A node is {view, prev, next at +0x10, flag}; a view is a 0x418-byte object
// whose first six dwords are its viewport rect and whose camera aspect lives
// at +0x1a0 (base camera only, marked by the view's +0x51 flag).
constexpr std::size_t kGraphicsViewHead = 0x188;
constexpr std::size_t kGraphicsViewCount = 0x198;
constexpr std::size_t kGraphicsViewAspect = 0x1a0;
constexpr std::size_t kGraphicsViewBaseCamera = 0x51;
constexpr std::size_t kViewNodeNext = 0x10;
constexpr std::size_t kMaxResizeViews = 32;
constexpr std::size_t kGraphicsTransform = 0x1ec;  // 32 floats through +0x268
constexpr std::size_t kGraphicsProjection = 0x270;  // 16 floats through +0x2ac
constexpr std::size_t kGraphicsSettings = 0x5c8;
constexpr std::size_t kGraphicsViewportObject = 0x608;
constexpr std::size_t kGraphicsDeviceFlags = 0x638;  // +0 ready, +1 reset-seen
constexpr std::size_t kGraphicsListACount = 0x104;
constexpr std::size_t kGraphicsListAArray = 0x108;
constexpr std::size_t kGraphicsListBCount = 0x65c;
constexpr std::size_t kGraphicsListBArray = 0x660;
constexpr std::size_t kGraphicsVectorBegin = 0x620;
constexpr std::size_t kGraphicsVectorEnd = 0x628;
constexpr std::size_t kRendererDevice = 0x08;
constexpr std::size_t kRendererPresentWidth = 0x30;
constexpr std::size_t kRendererPresentHeight = 0x34;
constexpr std::size_t kRendererWindowed = 0x58;
constexpr std::size_t kRendererViewport = 0x70;  // 6 dwords through +0x84
// A gfx sprite instance (created by CK2AL id 24905) keeps its Graphics at
// +0x268 and caches the 4x4 2D ortho projection built at construction at
// +0x2b8: the first row's x scale is 2/renderWidth and y scale is
// 2/renderHeight.
constexpr std::size_t kGfxSpriteGraphics = 0x268;
constexpr std::size_t kGfxSpriteOrthoX = 0x2b8;
constexpr std::size_t kGfxSpriteOrthoY = 0x2cc;
constexpr std::size_t kSpriteGraphics = 0x50;
constexpr std::size_t kSpriteOrthoX = 0xec;
constexpr std::size_t kSpriteOrthoY = 0x100;
constexpr std::size_t kMaxResizeResources = 1u << 20;

// A freshly opened main menu still finishes its first-frame setup (windows,
// Steam promo browser, preloads) for a few seconds after the frontend becomes
// the active view. Rebuilding the frontend before it settles was observed to
// fail-fast inside the frontend build; a resize waits until the view has been
// active this long (and for at least this many pump frames).
constexpr unsigned long long kMenuSettleMs = 5000ull;
constexpr unsigned long long kMenuSettleFrames = 30ull;

using PumpFn = unsigned long long (*)(void*, void*, void*);
using FrameReadyFn = unsigned long long (*)(void*);
using SdlGetWindowSizeFn = void (*)(void*, int*, int*);
using SdlSetWindowMinimumSizeFn = void (*)(void*, int, int);
using EntryOpFn = void (*)(void*);
using GraphicsOpFn = void (*)(void*);
using ResetDeviceFn = bool (*)(void*, void*, void*, void*);
using ProjectionMatrixFn = float* (*)(float*, float, float, float, float);
using GfxSpriteDrawFn = void (*)(void*, void*, void*, void*, unsigned int);
using SpriteDrawFn = void (*)(void*, void*, void*, void*, unsigned int, unsigned short, void*, int);
using CameraUpdateFn = void (*)(void*, void*, void*, void*, float);
using CameraProjectionFn = void (*)(void*, char, float, float);


std::uintptr_t g_sdlWindowSlot = 0;
SdlGetWindowSizeFn g_getWindowSize = nullptr;
SdlSetWindowMinimumSizeFn g_setWindowMinimumSize = nullptr;
bool g_sdlResolveFailed = false;
bool g_sdlSetMinResolved = false;
void* g_minSizeWindow = nullptr;
void* g_sampledWindow = nullptr;

// Launcher phase scaling: the launcher window is created 1000x600 (not
// resizable) before the game window; the Graphics constructor hook resizes it
// to the DPI-scaled logical size and injects the matching scale into the
// launcher's stack-local GraphicsSettings. The SDL resize entry points are
// resolved from SDL2.dll and a missing one leaves the launcher vanilla.
using SdlSetWindowSizeFn = void (*)(void*, int, int);
using SdlSetWindowPositionFn = void (*)(void*, int, int);
std::uintptr_t g_launcherSdlWindowSlot = 0;
SdlSetWindowSizeFn g_launcherSetWindowSize = nullptr;
SdlSetWindowPositionFn g_launcherSetWindowPosition = nullptr;
SdlGetWindowSizeFn g_launcherGetWindowSize = nullptr;
bool g_launcherSdlResolved = false;
bool g_loggedLauncherUnavailable = false;

ck2se::HookHandle g_pumpHook{};
ck2se::HookHandle g_frameHook{};
ck2se::HookHandle g_gfxSpriteDrawHook{};
ck2se::HookHandle g_spriteDrawHook{};
PumpFn g_pumpOriginal = nullptr;
FrameReadyFn g_frameOriginal = nullptr;
GfxSpriteDrawFn g_gfxSpriteDrawOriginal = nullptr;
SpriteDrawFn g_spriteDrawOriginal = nullptr;

using MouseGetterFn = int* (*)(int*);
ck2se::HookHandle g_cameraHook{};
CameraUpdateFn g_cameraOriginal = nullptr;
CameraProjectionFn g_cameraProjection = nullptr;
ck2se::HookHandle g_mouseGetterHook{};
MouseGetterFn g_mouseGetterOriginal = nullptr;
std::uintptr_t g_windowActiveFlag = 0;
bool g_edgePanFocusArmed = false;
bool g_disableEdgePanningArmed = false;
bool g_edgePanPointerArmed = false;
bool g_loggedEdgePanFault = false;
bool g_resizableWindowArmed = false;

enginefixes::ResizeCoordinator g_resizeCoordinator;
std::string g_appliedMonitor;
bool g_inResize = false;
unsigned long long g_pumpSerial = 0;
unsigned long long g_resizePumpSerial = 0;
bool g_resizeAborted = false;
bool g_loggedDeviceBusy = false;
void* g_lastPumpView = nullptr;
void* g_pendingTopbarResetView = nullptr;
int g_pendingTopbarResetTicks = 0;

bool g_windowRebuild = false;
bool g_rebuildIdsResolved = false;
void* g_pumpViewTracked = nullptr;
unsigned long long g_pumpViewSinceMs = 0;
unsigned long long g_pumpViewFrames = 0;
unsigned long long g_menuSettleMs = kMenuSettleMs;
unsigned long long g_menuSettleFrames = kMenuSettleFrames;
bool g_loggedMenuNotReady = false;
void* g_frontendBuild = nullptr;
void* g_frontendTeardown = nullptr;
void* g_tooltipOverlayFree = nullptr;
void* g_idlerEnter = nullptr;
void* g_idlerLeave = nullptr;
bool g_rebuildDisabled = false;
bool g_loggedInGameDeferred = false;
bool g_loggedBrowserDeferred = false;
bool g_loggedFrontendRebuildSkipped = false;
bool g_loggedUnknownView = false;
bool g_loggedPromoSuppressed = false;

using StoreWindowOpenFn = void* (*)(void*, void*, void*);
using ExtendBrowserWindowFn = void (*)(void*, void*, void*, void*);
ck2se::HookHandle g_promoStoreOpenHook{};
StoreWindowOpenFn g_promoStoreOpenOriginal = nullptr;
ck2se::HookHandle g_promoExtendHook{};
ExtendBrowserWindowFn g_promoExtendOriginal = nullptr;
std::atomic<bool> g_promoSuppressionArmed{false};

enum class RebuildStatus {
    Off,
    Disabled,
    Rebuilt,
    InGameRebuilt,
    InGameDeferred,
    BrowserDeferred,
    Deferred,
    Refused,
    Skipped,
    FailedTeardown,
    FailedBuild,
    FailedCleanup,
};

const char* RebuildStatusName(RebuildStatus status) {
    switch (status) {
        case RebuildStatus::Off: return "off";
        case RebuildStatus::Disabled: return "disabled";
        case RebuildStatus::Rebuilt: return "frontend";
        case RebuildStatus::InGameRebuilt: return "in-game";
        case RebuildStatus::InGameDeferred: return "in-game-deferred";
        case RebuildStatus::BrowserDeferred: return "browser-deferred";
        case RebuildStatus::Deferred: return "deferred";
        case RebuildStatus::Refused: return "refused";
        case RebuildStatus::Skipped: return "skipped";
        case RebuildStatus::FailedTeardown: return "failed-teardown";
        case RebuildStatus::FailedBuild: return "failed-build";
        case RebuildStatus::FailedCleanup: return "failed-cleanup";
        default: return "unknown";
    }
}

struct RebuildOutcome {
    RebuildStatus status = RebuildStatus::Disabled;
    void* rebuiltView = nullptr;
};

struct ResizeEngine {
    EntryOpFn releaseListEntry = nullptr;
    EntryOpFn recreateListEntry = nullptr;
    EntryOpFn releaseVectorEntry = nullptr;
    EntryOpFn recreateVectorEntry = nullptr;
    GraphicsOpFn releaseBackbuffer = nullptr;
    ResetDeviceFn resetDevice = nullptr;
    GraphicsOpFn requeryBackbuffer = nullptr;
    GraphicsOpFn applyViewport = nullptr;
    ProjectionMatrixFn projectionMatrix = nullptr;
};
ResizeEngine g_resizeEngine;

// VirtualQuery-based accessibility check. The core hook guard installs a
// first-chance VEH that intercepts any fault raised inside a detoured call
// before the plugin's own __try/__except runs and aborts the whole detour, so
// plugin SEH does not contain live faults. Validating every plugin-side read
// and write with VirtualQuery first keeps an invalid pointer a clean refusal
// instead of an aborted detour; the exception guards stay for the game-free
// harness and as a fallback.
bool IsMemoryAccessible(const void* address, std::size_t bytes, bool write) {
    if (address == nullptr || bytes == 0) return false;
    const auto begin = reinterpret_cast<std::uintptr_t>(address);
    auto current = begin;
    const std::uintptr_t end = begin + bytes;
    if (end < begin) return false;
    while (current < end) {
        MEMORY_BASIC_INFORMATION info{};
        if (VirtualQuery(reinterpret_cast<const void*>(current), &info, sizeof(info)) == 0) {
            return false;
        }
        if (info.State != MEM_COMMIT || (info.Protect & (PAGE_NOACCESS | PAGE_GUARD)) != 0) {
            return false;
        }
        const DWORD protection = info.Protect & 0xff;
        const bool readable = protection == PAGE_READONLY || protection == PAGE_READWRITE ||
                              protection == PAGE_WRITECOPY || protection == PAGE_EXECUTE_READ ||
                              protection == PAGE_EXECUTE_READWRITE ||
                              protection == PAGE_EXECUTE_WRITECOPY;
        const bool writable = protection == PAGE_READWRITE || protection == PAGE_WRITECOPY ||
                              protection == PAGE_EXECUTE_READWRITE ||
                              protection == PAGE_EXECUTE_WRITECOPY;
        if (write ? !writable : !readable) return false;
        const auto regionBase = reinterpret_cast<std::uintptr_t>(info.BaseAddress);
        const auto regionEnd = regionBase + info.RegionSize;
        if (regionEnd <= current) return false;
        current = regionEnd;
    }
    return true;
}

void* ReadSlotPointer(std::uintptr_t slot) {
    if (slot == 0) return nullptr;
    if (!IsMemoryAccessible(reinterpret_cast<const void*>(slot), sizeof(void*), false)) {
        return nullptr;
    }
    void* value = nullptr;
    __try {
        value = *reinterpret_cast<void* const*>(slot);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        value = nullptr;
    }
    return value;
}

void* ReadGameGraphicsSettings() {
    if (g_systemSettingsSlot == 0) return nullptr;
    // The CK2AL data id resolves to the pointer slot; the slot holds the
    // system-settings object and its GraphicsSettings* lives at object+0x10.
    void* systemSettings = ReadSlotPointer(g_systemSettingsSlot);
    if (systemSettings == nullptr) return nullptr;
    void* value = nullptr;
    __try {
        value = *reinterpret_cast<void* const*>(
            static_cast<const unsigned char*>(systemSettings) +
            kSystemSettingsGraphicsSettings);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        value = nullptr;
    }
    return value;
}

struct GraphicsSettingsSnapshot {
    float user = 1.0f;
    float minScale = 1.0f;
    float maxScale = 3.0f;
    float fontThreshold = 1.01f;
    int renderWidth = 0;
    int renderHeight = 0;
    int refreshRate = 0;
    bool fullscreen = false;
    bool borderless = false;
};

bool ReadGraphicsSettings(void* settings, GraphicsSettingsSnapshot* out) {
    if (settings == nullptr || out == nullptr) return false;
    bool ok = false;
    __try {
        const auto* bytes = static_cast<const unsigned char*>(settings);
        out->user = *reinterpret_cast<const float*>(bytes + kSettingsGuiScale);
        out->minScale = *reinterpret_cast<const float*>(bytes + kSettingsGuiScaleMin);
        out->maxScale = *reinterpret_cast<const float*>(bytes + kSettingsGuiScaleMax);
        out->fontThreshold =
            *reinterpret_cast<const float*>(bytes + kSettingsGuiScaleFontThreshold);
        out->renderWidth = *reinterpret_cast<const int*>(bytes + kSettingsWidth);
        out->renderHeight = *reinterpret_cast<const int*>(bytes + kSettingsHeight);
        out->refreshRate = *reinterpret_cast<const int*>(bytes + kSettingsRefreshRate);
        out->fullscreen = bytes[kSettingsFullScreen] != 0;
        out->borderless = bytes[kSettingsBorderless] != 0;
        ok = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    return ok;
}

bool WriteGuiScale(void* settings, float value) {
    if (settings == nullptr) return false;
    bool ok = false;
    __try {
        *reinterpret_cast<float*>(static_cast<unsigned char*>(settings) + kSettingsGuiScale) =
            value;
        ok = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    return ok;
}

bool ReadSettingsInt(void* settings, std::size_t offset, int* out) {
    if (settings == nullptr || out == nullptr) return false;
    const void* address = static_cast<const unsigned char*>(settings) + offset;
    if (!IsMemoryAccessible(address, sizeof(int), false)) return false;
    int value = 0;
    __try {
        std::memcpy(&value, address, sizeof(value));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    *out = value;
    return true;
}

bool WriteSettingsInt(void* settings, std::size_t offset, int value) {
    if (settings == nullptr) return false;
    void* address = static_cast<unsigned char*>(settings) + offset;
    if (!IsMemoryAccessible(address, sizeof(int), true)) return false;
    __try {
        std::memcpy(address, &value, sizeof(value));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return true;
}

bool ReadSettingsRefreshRate(void* settings, int* out) {
    return ReadSettingsInt(settings, kSettingsRefreshRate, out);
}

bool WriteSettingsRefreshRate(void* settings, int hz) {
    return WriteSettingsInt(settings, kSettingsRefreshRate, hz);
}

void ResolveDpiQueryApis() {
    HMODULE user32 = GetModuleHandleA("user32.dll");
    if (user32 == nullptr) user32 = LoadLibraryA("user32.dll");
    if (user32 != nullptr) {
        g_getDpiForWindow = reinterpret_cast<GetDpiForWindowFn>(
            GetProcAddress(user32, "GetDpiForWindow"));
        g_monitorFromPoint = reinterpret_cast<MonitorFromPointFn>(
            GetProcAddress(user32, "MonitorFromPoint"));
        g_monitorFromWindow = reinterpret_cast<MonitorFromWindowFn>(
            GetProcAddress(user32, "MonitorFromWindow"));
        g_getMonitorInfoA = reinterpret_cast<GetMonitorInfoAFn>(
            GetProcAddress(user32, "GetMonitorInfoA"));
    }
    HMODULE shcore = GetModuleHandleA("shcore.dll");
    if (shcore == nullptr) shcore = LoadLibraryA("shcore.dll");
    if (shcore != nullptr) {
        g_getDpiForMonitor = reinterpret_cast<GetDpiForMonitorFn>(
            GetProcAddress(shcore, "GetDpiForMonitor"));
    }
}

struct DpiQueryResult {
    int dpi = enginefixes::kDefaultDpi;
    const char* source = "default96";
    bool hwndTruncated = false;
};

HWND g_gameHwnd = nullptr;
bool g_highDpiArmed = false;
int g_appliedDpi = 0;
DpiQueryResult g_lastDpiQuery;

// The window's DPI is preferred, then the primary monitor, then 96. Every call
// is SEH-guarded because the handle is engine-owned and cannot be validated
// beforehand.
DpiQueryResult QueryDpiForHwnd(HWND hwnd, bool hwndTruncated) {
    DpiQueryResult out;
    out.hwndTruncated = hwndTruncated;

    int windowDpi = 0;
    if (hwnd != nullptr && g_getDpiForWindow != nullptr) {
        UINT dpi = 0;
        __try {
            dpi = g_getDpiForWindow(hwnd);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            dpi = 0;
        }
        windowDpi = static_cast<int>(dpi);
    }

    int monitorDpi = 0;
    if (g_getDpiForMonitor != nullptr) {
        UINT dpiX = 0;
        UINT dpiY = 0;
        __try {
            HMONITOR monitor = nullptr;
            if (hwnd != nullptr && g_monitorFromWindow != nullptr) {
                monitor = g_monitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
            }
            if (monitor == nullptr && g_monitorFromPoint != nullptr) {
                const POINT origin{0, 0};
                monitor = g_monitorFromPoint(origin, MONITOR_DEFAULTTOPRIMARY);
            }
            if (monitor != nullptr) {
                if (g_getDpiForMonitor(monitor, 0 /* MDT_EFFECTIVE_DPI */, &dpiX, &dpiY) != 0) {
                    dpiX = 0;
                }
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            dpiX = 0;
        }
        monitorDpi = static_cast<int>(dpiX);
    }

    const enginefixes::DpiChoice choice = enginefixes::ChooseDpi(windowDpi, monitorDpi);
    out.dpi = choice.dpi;
    switch (choice.source) {
        case enginefixes::DpiSource::Window:
            out.source = "window";
            break;
        case enginefixes::DpiSource::Monitor:
            out.source = "monitor";
            break;
        case enginefixes::DpiSource::Default:
        default:
            out.source = "default96";
            break;
    }
    return out;
}

// The engine carries the HWND as a 32-bit value in the Graphics constructor.
DpiQueryResult QueryWindowDpi(std::uintptr_t hwndLike) {
    const std::uint32_t low = static_cast<std::uint32_t>(hwndLike);
    const bool truncated = static_cast<std::uintptr_t>(low) != hwndLike;
    return QueryDpiForHwnd(reinterpret_cast<HWND>(static_cast<std::uintptr_t>(low)), truncated);
}

DpiQueryResult SampleGameDpi() {
    if (g_gameHwnd != nullptr) return QueryDpiForHwnd(g_gameHwnd, false);
    return QueryDpiForHwnd(nullptr, false);
}

// Device name of the monitor a window currently occupies (for example
// "\\.\DISPLAY1"), used to detect a window move between monitors even when the
// client size and DPI stay the same and to pick the monitor whose refresh rate
// is read. An unknown monitor leaves the buffer empty; the SEH block stays in a
// plain POD helper so the callers can hold std::string locals.
void QueryMonitorDeviceForHwnd(HWND hwnd, char (&device)[32]) {
    device[0] = '\0';
    if (hwnd == nullptr || g_monitorFromWindow == nullptr || g_getMonitorInfoA == nullptr) {
        return;
    }
    char name[32] = {};
    bool haveName = false;
    __try {
        const HMONITOR monitor = g_monitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
        if (monitor != nullptr) {
            MONITORINFOEXA info{};
            info.cbSize = sizeof(info);
            if (g_getMonitorInfoA(monitor, reinterpret_cast<LPMONITORINFO>(&info))) {
                std::memcpy(name, info.szDevice, sizeof(name));
                name[sizeof(name) - 1] = '\0';
                haveName = true;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        haveName = false;
    }
    if (haveName) std::memcpy(device, name, sizeof(name));
}

void QueryGameMonitorDevice(char (&device)[32]) { QueryMonitorDeviceForHwnd(g_gameHwnd, device); }

// Resolves the refresh-rate query entry points dynamically from user32.dll so
// a missing API is a clean refusal instead of a load-time dependency.
void ResolveRefreshQueryApis() {
    HMODULE user32 = GetModuleHandleA("user32.dll");
    if (user32 == nullptr) user32 = LoadLibraryA("user32.dll");
    if (user32 == nullptr) return;
    g_getDisplayConfigBufferSizes = reinterpret_cast<GetDisplayConfigBufferSizesFn>(
        GetProcAddress(user32, "GetDisplayConfigBufferSizes"));
    g_queryDisplayConfig =
        reinterpret_cast<QueryDisplayConfigFn>(GetProcAddress(user32, "QueryDisplayConfig"));
    g_displayConfigGetDeviceInfo = reinterpret_cast<DisplayConfigGetDeviceInfoFn>(
        GetProcAddress(user32, "DisplayConfigGetDeviceInfo"));
    g_enumDisplaySettingsExW = reinterpret_cast<EnumDisplaySettingsExWFn>(
        GetProcAddress(user32, "EnumDisplaySettingsExW"));
}

constexpr UINT32 kMaxDisplayConfigPaths = 64;
constexpr UINT32 kMaxDisplayConfigModes = 128;

// Plain POD call helpers: __try cannot live in a function that owns C++
// objects with destructors, so the guarded user32 calls are isolated here.
bool CallGetDisplayConfigBufferSizes(UINT32* pathCount, UINT32* modeCount, long* errorOut) {
    bool ok = false;
    long error = 0;
    __try {
        error = g_getDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, pathCount, modeCount);
        ok = error == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
        error = -1;
    }
    if (errorOut != nullptr) *errorOut = error;
    return ok;
}

bool CallQueryDisplayConfig(UINT32* pathCount, DISPLAYCONFIG_PATH_INFO* paths,
                            UINT32* modeCount, DISPLAYCONFIG_MODE_INFO* modes,
                            long* errorOut) {
    bool ok = false;
    long error = 0;
    __try {
        error = g_queryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, pathCount, paths, modeCount, modes,
                                     nullptr);
        ok = error == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
        error = -1;
    }
    if (errorOut != nullptr) *errorOut = error;
    return ok;
}

bool CallGetSourceDeviceName(const LUID& adapterId, UINT32 id, wchar_t (&name)[32],
                             long* errorOut) {
    wchar_t local[32] = {};
    bool ok = false;
    long error = 0;
    __try {
        DISPLAYCONFIG_SOURCE_DEVICE_NAME source{};
        source.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME;
        source.header.size = sizeof(source);
        source.header.adapterId = adapterId;
        source.header.id = id;
        error = g_displayConfigGetDeviceInfo(&source.header);
        ok = error == 0;
        if (ok) {
            for (int i = 0; i < 32; ++i) local[i] = source.viewGdiDeviceName[i];
            local[31] = L'\0';
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
        error = -1;
    }
    if (errorOut != nullptr) *errorOut = error;
    if (ok) {
        for (int i = 0; i < 32; ++i) name[i] = local[i];
    }
    return ok;
}

bool CallEnumDisplaySettingsExW(const wchar_t* deviceName, DWORD modeNum, DEVMODEW* dm,
                                long* errorOut) {
    bool ok = false;
    long error = 0;
    __try {
        SetLastError(0);
        ok = g_enumDisplaySettingsExW(deviceName, modeNum, dm, 0) != FALSE;
        if (!ok) error = static_cast<long>(GetLastError());
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
        error = -1;
    }
    if (errorOut != nullptr) *errorOut = error;
    return ok;
}

struct RefreshReading {
    enginefixes::RefreshSelection selection;
    char refusal[192] = {};
};

bool CallGetEnvironmentVariableA(const char* name, char* buffer, DWORD size, DWORD* lengthOut) {
    DWORD length = 0;
    bool ok = false;
    __try {
        length = GetEnvironmentVariableA(name, buffer, size);
        ok = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        length = 0;
        ok = false;
    }
    if (lengthOut != nullptr) *lengthOut = length;
    return ok;
}

// Test hook: CK2SE_ENGINEFIXES_REFRESH_HZ overrides the detected rate so the
// game-free harness can drive apply, refusal and monitor-change paths without
// depending on the host display. A positive 1..1000 is used as the detected
// rate, any other numeric value (including huge ones) is refused by the range
// check, a negative number simulates an unavailable query; unset or
// non-numeric runs the real query.
struct RefreshOverride {
    bool present = false;
    bool refused = false;
    int hz = 0;
};

RefreshOverride ReadRefreshOverride() {
    RefreshOverride out;
    char text[32] = {};
    DWORD length = 0;
    if (!CallGetEnvironmentVariableA("CK2SE_ENGINEFIXES_REFRESH_HZ", text,
                                     static_cast<DWORD>(sizeof(text)), &length) ||
        length == 0 || length >= sizeof(text)) {
        return out;
    }
    std::size_t i = 0;
    bool negative = false;
    if (text[i] == '-') {
        negative = true;
        ++i;
    }
    if (i >= length) return out;
    long long value = 0;
    bool overflow = false;
    for (; i < length; ++i) {
        if (text[i] < '0' || text[i] > '9') return out;
        if (!overflow) {
            value = value * 10 + (text[i] - '0');
            if (value > 1000000) overflow = true;
        }
    }
    out.present = true;
    if (negative) {
        out.refused = true;
        return out;
    }
    out.hz = overflow ? 1000001 : static_cast<int>(value);
    return out;
}

// Reads the current refresh rate of the monitor with the given GDI device
// name. QueryDisplayConfig's active path rational for the monitor wins (the
// path target refresh, then the target mode's vSync frequency); the integer
// EnumDisplaySettingsEx current mode is the fallback. An empty device name
// reads the primary display through EnumDisplaySettingsEx(nullptr).
RefreshReading QueryMonitorRefreshRate(const char* deviceName) {
    RefreshReading out;
    const RefreshOverride override = ReadRefreshOverride();
    if (override.present) {
        if (override.refused) {
            std::snprintf(out.refusal, sizeof(out.refusal), "refresh rate override refused");
            return out;
        }
        if (!enginefixes::IsValidRefreshRate(override.hz)) {
            std::snprintf(out.refusal, sizeof(out.refusal), "override %d Hz is outside %d..%d",
                          override.hz, enginefixes::kMinValidRefreshRate,
                          enginefixes::kMaxValidRefreshRate);
            return out;
        }
        out.selection.hz = override.hz;
        out.selection.numerator = static_cast<std::uint32_t>(override.hz);
        out.selection.denominator = 1;
        out.selection.source = enginefixes::RefreshSource::Override;
        return out;
    }

    const bool haveDevice = deviceName != nullptr && deviceName[0] != '\0';
    const std::wstring wideDevice =
        haveDevice ? enginefixes::store::WideFromUtf8(deviceName) : std::wstring();
    char pathRefusal[128] = {};
    bool havePathRefusal = false;

    if (haveDevice && !wideDevice.empty() && g_getDisplayConfigBufferSizes != nullptr &&
        g_queryDisplayConfig != nullptr && g_displayConfigGetDeviceInfo != nullptr) {
        UINT32 pathCount = 0;
        UINT32 modeCount = 0;
        long error = 0;
        if (!CallGetDisplayConfigBufferSizes(&pathCount, &modeCount, &error)) {
            std::snprintf(pathRefusal, sizeof(pathRefusal),
                          "GetDisplayConfigBufferSizes failed (win32 %ld)", error);
            havePathRefusal = true;
        } else if (pathCount == 0 || pathCount > kMaxDisplayConfigPaths ||
                   modeCount > kMaxDisplayConfigModes) {
            std::snprintf(pathRefusal, sizeof(pathRefusal),
                          "unexpected display configuration size (%u paths, %u modes)", pathCount,
                          modeCount);
            havePathRefusal = true;
        } else {
            std::vector<DISPLAYCONFIG_PATH_INFO> paths(pathCount);
            std::vector<DISPLAYCONFIG_MODE_INFO> modes(modeCount > 0 ? modeCount : 1);
            UINT32 queryPaths = pathCount;
            UINT32 queryModes = modeCount;
            if (!CallQueryDisplayConfig(&queryPaths, paths.data(), &queryModes, modes.data(),
                                        &error)) {
                std::snprintf(pathRefusal, sizeof(pathRefusal),
                              "QueryDisplayConfig failed (win32 %ld)", error);
                havePathRefusal = true;
            } else {
                bool matched = false;
                for (UINT32 i = 0; i < queryPaths; ++i) {
                    wchar_t sourceName[32] = {};
                    if (!CallGetSourceDeviceName(paths[i].sourceInfo.adapterId,
                                                 paths[i].sourceInfo.id, sourceName, nullptr)) {
                        continue;
                    }
                    if (_wcsicmp(sourceName, wideDevice.c_str()) != 0) continue;
                    matched = true;
                    enginefixes::RefreshCandidate candidates[2];
                    candidates[0].numerator = paths[i].targetInfo.refreshRate.Numerator;
                    candidates[0].denominator = paths[i].targetInfo.refreshRate.Denominator;
                    candidates[0].source = enginefixes::RefreshSource::QueryDisplayConfigPath;
                    candidates[1].source = enginefixes::RefreshSource::QueryDisplayConfigMode;
                    const UINT32 modeIndex = paths[i].targetInfo.modeInfoIdx;
                    if (modeIndex != 0xFFFFFFFFu && modeIndex < queryModes &&
                        modes[modeIndex].infoType == DISPLAYCONFIG_MODE_INFO_TYPE_TARGET) {
                        const DISPLAYCONFIG_VIDEO_SIGNAL_INFO& signal =
                            modes[modeIndex].targetMode.targetVideoSignalInfo;
                        candidates[1].numerator = signal.vSyncFreq.Numerator;
                        candidates[1].denominator = signal.vSyncFreq.Denominator;
                    }
                    const enginefixes::RefreshSelection selection =
                        enginefixes::SelectRefreshRate(candidates, 2);
                    if (selection.valid()) {
                        out.selection = selection;
                        return out;
                    }
                    std::snprintf(pathRefusal, sizeof(pathRefusal),
                                  "active display path has no usable refresh rate");
                    havePathRefusal = true;
                }
                if (!matched) {
                    std::snprintf(pathRefusal, sizeof(pathRefusal),
                                  "no active display path for %s", deviceName);
                    havePathRefusal = true;
                }
            }
        }
    } else if (haveDevice) {
        std::snprintf(pathRefusal, sizeof(pathRefusal), "QueryDisplayConfig unavailable");
        havePathRefusal = true;
    }

    char enumRefusal[128] = {};
    if (g_enumDisplaySettingsExW != nullptr) {
        DEVMODEW dm{};
        dm.dmSize = sizeof(DEVMODEW);
        long error = 0;
        const wchar_t* name = haveDevice && !wideDevice.empty() ? wideDevice.c_str() : nullptr;
        if (CallEnumDisplaySettingsExW(name, ENUM_CURRENT_SETTINGS, &dm, &error)) {
            const int hz = static_cast<int>(dm.dmDisplayFrequency);
            if (enginefixes::IsValidRefreshRate(hz)) {
                out.selection.hz = hz;
                out.selection.numerator = static_cast<std::uint32_t>(hz);
                out.selection.denominator = 1;
                out.selection.source = enginefixes::RefreshSource::EnumDisplay;
                return out;
            }
            std::snprintf(enumRefusal, sizeof(enumRefusal), "EnumDisplaySettingsExW reported %d Hz",
                          hz);
        } else {
            std::snprintf(enumRefusal, sizeof(enumRefusal),
                          "EnumDisplaySettingsExW failed (win32 %ld)", error);
        }
    } else {
        std::snprintf(enumRefusal, sizeof(enumRefusal), "EnumDisplaySettingsExW unavailable");
    }

    if (havePathRefusal) {
        std::snprintf(out.refusal, sizeof(out.refusal), "%s; %s", pathRefusal, enumRefusal);
    } else {
        std::snprintf(out.refusal, sizeof(out.refusal), "%s", enumRefusal);
    }
    return out;
}

// Fullscreen device creation hands settings+0x54 to IDirect3D9::CreateDevice as
// the display mode refresh. The rate is only applied when the monitor lists the
// configured resolution at that rate, so an unsupported combination keeps the
// user value instead of triggering the engine's desktop fallback.
bool IsDisplayModeListed(const char* deviceName, int width, int height, int hz) {
    if (g_enumDisplaySettingsExW == nullptr || width <= 0 || height <= 0 ||
        !enginefixes::IsValidRefreshRate(hz)) {
        return false;
    }
    const std::wstring wide =
        (deviceName != nullptr && deviceName[0] != '\0')
            ? enginefixes::store::WideFromUtf8(deviceName)
            : std::wstring();
    const wchar_t* name = wide.empty() ? nullptr : wide.c_str();
    for (DWORD index = 0; index < 4096; ++index) {
        DEVMODEW dm{};
        dm.dmSize = sizeof(DEVMODEW);
        long error = 0;
        if (!CallEnumDisplaySettingsExW(name, index, &dm, &error)) break;
        if (static_cast<int>(dm.dmPelsWidth) == width &&
            static_cast<int>(dm.dmPelsHeight) == height &&
            static_cast<int>(dm.dmDisplayFrequency) == hz) {
            return true;
        }
    }
    return false;
}

const char* RefreshModeName(bool fullscreen, bool borderless) {
    if (fullscreen) return "fullscreen";
    if (borderless) return "borderless";
    return "windowed";
}

bool SameMonitorDevice(const char* a, const char* b) {
    if (a == nullptr || b == nullptr || a[0] == '\0' || b[0] == '\0') return false;
    return _stricmp(a, b) == 0;
}

void LogRefreshApplied(const char* device, const enginefixes::RefreshSelection& selection,
                       int oldHz, int newHz, const char* mode, const char* trigger) {
    enginefixes::Log(kLogLevel_Info,
                     "refresh: monitor %s detected %d Hz (%u/%u, %s) - settings refreshRate %d -> "
                     "%d (%s, %s)",
                     device != nullptr && device[0] != '\0' ? device : "primary",
                     selection.hz, selection.numerator, selection.denominator,
                     enginefixes::RefreshSourceName(selection.source), oldHz, newHz, mode,
                     trigger);
}

void LogRefreshUnreadable(const char* device, const RefreshReading& reading, int currentHz) {
    const char* label = device != nullptr && device[0] != '\0' ? device : "primary";
    const char* reason = reading.refusal[0] != '\0' ? reading.refusal : "no reading";
    if (g_lastKnownRefreshHz > 0) {
        enginefixes::Log(kLogLevel_Warn,
                         "refresh: could not read the refresh rate of monitor %s (%s) - "
                         "settings refreshRate stays %d (last known %d Hz)",
                         label, reason, currentHz, g_lastKnownRefreshHz);
    } else {
        enginefixes::Log(kLogLevel_Warn,
                         "refresh: could not read the refresh rate of monitor %s (%s) - "
                         "settings refreshRate stays %d",
                         label, reason, currentHz);
    }
}

struct BootRefreshPlan {
    bool armed = false;
    bool active = false;
    bool fullscreen = false;
    bool borderless = false;
    int desiredHz = 0;
    int userHz = 0;
    int configuredWidth = 0;
    int configuredHeight = 0;
    char device[32] = {};
    enginefixes::RefreshSelection selection;
};

// Boot: Graphics::Init reads settings+0x54 inside the constructor, so the
// monitor's rate is written before the trampoline runs (fullscreen device
// creation consumes it). The user value is snapshotted for the log and a
// refusal leaves it untouched. The plan is always marked armed so
// FinishBootRefresh can record what the engine itself resolved after a refusal.
void PrepareBootRefresh(void* settings, HWND hwnd, const GraphicsSettingsSnapshot& snapshot,
                        BootRefreshPlan* plan) {
    if (plan == nullptr || settings == nullptr || !g_autoRefreshArmed) return;
    plan->armed = true;
    plan->fullscreen = snapshot.fullscreen;
    plan->borderless = snapshot.borderless;
    plan->userHz = snapshot.refreshRate;
    plan->configuredWidth = snapshot.renderWidth;
    plan->configuredHeight = snapshot.renderHeight;
    QueryMonitorDeviceForHwnd(hwnd, plan->device);
    const RefreshReading reading = QueryMonitorRefreshRate(plan->device);
    const char* deviceLabel = plan->device[0] != '\0' ? plan->device : "primary";
    bool modeSupported = true;
    if (snapshot.fullscreen && reading.selection.valid()) {
        modeSupported = IsDisplayModeListed(plan->device, snapshot.renderWidth,
                                           snapshot.renderHeight, reading.selection.hz);
    }
    plan->selection = reading.selection;
    const enginefixes::RefreshApplyDecision decision = enginefixes::DecideRefreshApply(
        g_autoRefreshArmed, reading.selection.valid(), snapshot.fullscreen, modeSupported);
    switch (decision) {
        case enginefixes::RefreshApplyDecision::NoReading:
            LogRefreshUnreadable(plan->device, reading, snapshot.refreshRate);
            return;
        case enginefixes::RefreshApplyDecision::UnsupportedFullscreenMode:
            enginefixes::Log(kLogLevel_Warn,
                             "refresh: monitor %s has no %dx%d@%d Hz display mode - settings "
                             "refreshRate stays %d for fullscreen device creation",
                             deviceLabel, snapshot.renderWidth, snapshot.renderHeight,
                             reading.selection.hz, snapshot.refreshRate);
            return;
        case enginefixes::RefreshApplyDecision::ApplyWindowed:
        case enginefixes::RefreshApplyDecision::ApplyFullscreen:
            break;
        case enginefixes::RefreshApplyDecision::Off:
        default:
            return;
    }
    if (!WriteSettingsRefreshRate(settings, reading.selection.hz)) {
        enginefixes::Log(kLogLevel_Warn,
                         "refresh: settings refreshRate is not writable - staying at %d",
                         snapshot.refreshRate);
        return;
    }
    plan->active = true;
    plan->desiredHz = reading.selection.hz;
    plan->selection = reading.selection;
}

// After the constructor Graphics::Init has written the effective refresh into
// settings+0x54: 0 in windowed/borderless (the present leaves Refresh at 0) and
// the resolved fullscreen rate. Windowed/borderless re-apply the monitor rate
// so the game setting keeps it for the Options refresh list and settings.txt;
// fullscreen keeps a valid rate the engine resolved. A boot refusal records the
// value the engine itself resolved so the first pump poll compares against the
// actual setting instead of overwriting it.
void FinishBootRefresh(void* settings, const BootRefreshPlan& plan) {
    if (!plan.armed || settings == nullptr) return;
    int engineValue = 0;
    const bool readOk = ReadSettingsRefreshRate(settings, &engineValue);
    int kept = 0;
    bool applied = false;
    if (plan.active) {
        const enginefixes::RefreshPostInitDecision post =
            enginefixes::DecideRefreshAfterGraphicsInit(plan.fullscreen,
                                                        readOk ? engineValue : 0,
                                                        plan.desiredHz);
        kept = plan.desiredHz;
        bool ok = true;
        if (post.writeDesired) {
            if (!WriteSettingsRefreshRate(settings, plan.desiredHz)) {
                enginefixes::Log(kLogLevel_Warn,
                                 "refresh: could not write settings refreshRate %d after Graphics "
                                 "construction (engine value %d)",
                                 plan.desiredHz, readOk ? engineValue : 0);
                ok = false;
            }
        } else if (post.keepEngineValue) {
            kept = engineValue;
            if (engineValue != plan.desiredHz) {
                enginefixes::Log(kLogLevel_Warn,
                                 "refresh: Graphics init resolved settings refreshRate %d Hz "
                                 "instead of the monitor's %d Hz - keeping %d",
                                 engineValue, plan.desiredHz, engineValue);
            }
        }
        if (ok) {
            applied = true;
        } else {
            kept = readOk && enginefixes::IsValidRefreshRate(engineValue) ? engineValue : 0;
        }
    } else {
        kept = readOk && enginefixes::IsValidRefreshRate(engineValue) ? engineValue : 0;
    }
    g_appliedRefreshHz = kept;
    std::memcpy(g_appliedRefreshDevice, plan.device, sizeof(g_appliedRefreshDevice));
    g_appliedRefreshDevice[sizeof(g_appliedRefreshDevice) - 1] = '\0';
    if (plan.selection.valid()) {
        g_lastKnownRefreshHz = plan.selection.hz;
    } else if (readOk && enginefixes::IsValidRefreshRate(engineValue)) {
        g_lastKnownRefreshHz = engineValue;
    }
    if (applied) {
        LogRefreshApplied(plan.device, plan.selection, plan.userHz, kept,
                          RefreshModeName(plan.fullscreen, plan.borderless), "boot");
    }
}

// Runtime: re-reads the window monitor's rate. Called on every settled resize/
// monitor move (logRefusal true) and from the throttled pump poll (silent).
// Windowed and borderless follow the monitor (the setting feeds the Options
// refresh list and settings.txt). Fullscreen applies the same configured-mode
// check as boot and never overwrites a valid fullscreen value the engine
// resolved (the value in settings+0x54 is the running device mode, including a
// rate the boot mode-list check refused and the engine then resolved itself).
void ApplyAutoRefreshFromWindowMonitor(bool logRefusal) {
    if (!g_autoRefreshArmed || g_gameHwnd == nullptr) return;
    void* settings = ReadGameGraphicsSettings();
    if (settings == nullptr) {
        if (logRefusal) {
            enginefixes::Log(kLogLevel_Warn,
                             "refresh: GraphicsSettings is unavailable - refresh rate not updated");
        }
        return;
    }
    GraphicsSettingsSnapshot snapshot{};
    if (!ReadGraphicsSettings(settings, &snapshot)) {
        if (logRefusal) {
            enginefixes::Log(kLogLevel_Warn,
                             "refresh: settings refreshRate is unreadable - refresh rate not "
                             "updated");
        }
        return;
    }
    char device[32] = {};
    QueryGameMonitorDevice(device);
    if (device[0] == '\0') {
        if (logRefusal) {
            enginefixes::Log(kLogLevel_Warn,
                             "refresh: window monitor device is unknown - refresh rate not updated");
        }
        return;
    }
    const RefreshReading reading = QueryMonitorRefreshRate(device);
    if (!reading.selection.valid()) {
        if (logRefusal) LogRefreshUnreadable(device, reading, snapshot.refreshRate);
        return;
    }
    bool fullscreenModeSupported = true;
    if (snapshot.fullscreen) {
        fullscreenModeSupported = IsDisplayModeListed(device, snapshot.renderWidth,
                                                     snapshot.renderHeight, reading.selection.hz);
    }
    const enginefixes::RefreshRuntimeDecision runtime = enginefixes::DecideRuntimeRefresh(
        reading.selection.valid(), snapshot.fullscreen, fullscreenModeSupported,
        enginefixes::IsValidRefreshRate(snapshot.refreshRate), snapshot.refreshRate,
        reading.selection.hz);
    switch (runtime) {
        case enginefixes::RefreshRuntimeDecision::NoReading:
            if (logRefusal) LogRefreshUnreadable(device, reading, snapshot.refreshRate);
            return;
        case enginefixes::RefreshRuntimeDecision::UnsupportedFullscreenMode:
            if (logRefusal) {
                enginefixes::Log(kLogLevel_Warn,
                                 "refresh: monitor %s has no %dx%d@%d Hz display mode - settings "
                                 "refreshRate stays %d for fullscreen device creation",
                                 device, snapshot.renderWidth, snapshot.renderHeight,
                                 reading.selection.hz, snapshot.refreshRate);
            }
            return;
        case enginefixes::RefreshRuntimeDecision::KeepFullscreenValue:
            return;
        case enginefixes::RefreshRuntimeDecision::Apply:
        default:
            break;
    }
    const bool deviceChanged = !SameMonitorDevice(g_appliedRefreshDevice, device);
    const bool rateChanged = reading.selection.hz != g_appliedRefreshHz ||
                             reading.selection.hz != snapshot.refreshRate;
    if (!deviceChanged && !rateChanged) return;
    if (reading.selection.hz == snapshot.refreshRate &&
        reading.selection.hz == g_appliedRefreshHz) {
        std::memcpy(g_appliedRefreshDevice, device, sizeof(g_appliedRefreshDevice));
        g_appliedRefreshDevice[sizeof(g_appliedRefreshDevice) - 1] = '\0';
        return;
    }
    if (!WriteSettingsRefreshRate(settings, reading.selection.hz)) {
        if (logRefusal) {
            enginefixes::Log(kLogLevel_Warn,
                             "refresh: settings refreshRate is not writable - staying at %d",
                             snapshot.refreshRate);
        }
        return;
    }
    const int oldHz = snapshot.refreshRate;
    g_appliedRefreshHz = reading.selection.hz;
    std::memcpy(g_appliedRefreshDevice, device, sizeof(g_appliedRefreshDevice));
    g_appliedRefreshDevice[sizeof(g_appliedRefreshDevice) - 1] = '\0';
    g_lastKnownRefreshHz = reading.selection.hz;
    LogRefreshApplied(device, reading.selection, oldHz, reading.selection.hz,
                      RefreshModeName(snapshot.fullscreen, snapshot.borderless),
                      deviceChanged ? "monitor move" : "display mode change");
}

void SampleAutoRefreshRate() {
    if (!g_autoRefreshArmed || g_gameHwnd == nullptr) return;
    const unsigned long long now = GetTickCount64();
    if (g_lastRefreshPollMs != 0 && now >= g_lastRefreshPollMs &&
        now - g_lastRefreshPollMs <
            static_cast<unsigned long long>(enginefixes::kRefreshPollMs)) {
        return;
    }
    g_lastRefreshPollMs = now;
    ApplyAutoRefreshFromWindowMonitor(false);
}

void LogGuiScaleApplied(const enginefixes::GuiScaleResult& result,
                        const GraphicsSettingsSnapshot& snapshot, std::uintptr_t hwndLike,
                        const DpiQueryResult& query) {
    char cap[48];
    if (result.capApplied) {
        std::snprintf(cap, sizeof(cap), "cap=%.3f%s", result.logicalCap,
                      result.capHeldAtMin ? "(min)" : "");
    } else {
        std::snprintf(cap, sizeof(cap), "cap=none");
    }
    char hwnd[96];
    std::snprintf(hwnd, sizeof(hwnd), "hwnd=0x%08llx%s dpi_source=%s",
                  static_cast<unsigned long long>(static_cast<std::uint32_t>(hwndLike)),
                  query.hwndTruncated ? ",upper-bits-dropped" : "", query.source);
    enginefixes::Log(
        kLogLevel_Info,
        "dpi: gui_scale user=%.3f dpi=%d percent=%d effective=%.3f render=%dx%d %s%s%s "
        "fonts=%s %s",
        result.user, result.dpi, result.percent, result.scale, result.renderWidth,
        result.renderHeight, cap, result.minClamped ? " min_clamp" : "",
        result.maxClamped ? " max_clamp" : "",
        result.scale >= snapshot.fontThreshold ? "scaled" : "normal", hwnd);
}

bool ResolveLauncherSdlApis() {
    if (g_launcherSdlResolved) {
        return g_launcherSetWindowSize != nullptr && g_launcherSetWindowPosition != nullptr &&
               g_launcherGetWindowSize != nullptr;
    }
    g_launcherSdlResolved = true;
    HMODULE sdl = GetModuleHandleA("SDL2.dll");
    if (sdl == nullptr) sdl = LoadLibraryA("SDL2.dll");
    if (sdl == nullptr) return false;
    g_launcherSetWindowSize = reinterpret_cast<SdlSetWindowSizeFn>(
        GetProcAddress(sdl, "SDL_SetWindowSize"));
    g_launcherSetWindowPosition = reinterpret_cast<SdlSetWindowPositionFn>(
        GetProcAddress(sdl, "SDL_SetWindowPosition"));
    g_launcherGetWindowSize = reinterpret_cast<SdlGetWindowSizeFn>(
        GetProcAddress(sdl, "SDL_GetWindowSize"));
    return g_launcherSetWindowSize != nullptr && g_launcherSetWindowPosition != nullptr &&
           g_launcherGetWindowSize != nullptr;
}

struct LauncherWorkArea {
    int left = 0;
    int top = 0;
    int width = 0;
    int height = 0;
};

// Work area of the launcher window's monitor (PMv2-aware process, so the rect
// is in physical pixels). Falls back to the primary screen size when the
// monitor APIs are unavailable; a zero size is a refusal.
bool QueryLauncherWorkArea(std::uintptr_t hwndLike, LauncherWorkArea* out) {
    if (out == nullptr) return false;
    *out = LauncherWorkArea{};
    bool ok = false;
    if (g_monitorFromWindow != nullptr && g_getMonitorInfoA != nullptr) {
        __try {
            const HWND hwnd = reinterpret_cast<HWND>(static_cast<std::uintptr_t>(
                static_cast<std::uint32_t>(hwndLike)));
            HMONITOR monitor = hwnd != nullptr
                                   ? g_monitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST)
                                   : nullptr;
            if (monitor == nullptr && g_monitorFromPoint != nullptr) {
                const POINT origin{0, 0};
                monitor = g_monitorFromPoint(origin, MONITOR_DEFAULTTOPRIMARY);
            }
            if (monitor != nullptr) {
                MONITORINFO info{};
                info.cbSize = sizeof(info);
                if (g_getMonitorInfoA(monitor, &info)) {
                    const int width = info.rcWork.right - info.rcWork.left;
                    const int height = info.rcWork.bottom - info.rcWork.top;
                    if (width > 0 && height > 0) {
                        out->left = info.rcWork.left;
                        out->top = info.rcWork.top;
                        out->width = width;
                        out->height = height;
                        ok = true;
                    }
                }
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            ok = false;
        }
    }
    if (!ok) {
        const int width = GetSystemMetrics(SM_CXSCREEN);
        const int height = GetSystemMetrics(SM_CYSCREEN);
        if (width > 0 && height > 0) {
            out->left = 0;
            out->top = 0;
            out->width = width;
            out->height = height;
            ok = true;
        }
    }
    return ok;
}

void LogLauncherUnavailable(const char* reason) {
    if (g_loggedLauncherUnavailable) return;
    g_loggedLauncherUnavailable = true;
    enginefixes::Log(kLogLevel_Warn,
                     "dpi: launcher scaling skipped (%s) - the launcher window stays vanilla",
                     reason);
}

// The Graphics constructor also runs for the launcher's stack-local settings.
// With high_dpi and auto_scale on, keep the launcher's logical 1000x600 layout
// and raise the render size and gui_scale by the OS display factor, sizing and
// centering the (non-resizable) launcher window to match within the work area.
// Off, invalid or unavailable inputs call the trampoline with the vanilla
// settings.
void* LauncherGraphicsCtorDetour(const GraphicsCtorFn original, void* self,
                                 std::uintptr_t hwndLike, void* settings, void* param4) {
    if (!g_highDpiArmed || !g_autoScaleArmed) return original(self, hwndLike, settings, param4);

    GraphicsSettingsSnapshot snapshot{};
    if (!ReadGraphicsSettings(settings, &snapshot)) {
        LogLauncherUnavailable("GraphicsSettings is unreadable");
        return original(self, hwndLike, settings, param4);
    }
    const int logicalWidth = snapshot.renderWidth;
    const int logicalHeight = snapshot.renderHeight;
    if (logicalWidth < 64 || logicalHeight < 64 || logicalWidth > 8192 ||
        logicalHeight > 8192) {
        LogLauncherUnavailable("launcher size is out of range");
        return original(self, hwndLike, settings, param4);
    }

    void* sdlWindow =
        g_launcherSdlWindowSlot != 0 ? ReadSlotPointer(g_launcherSdlWindowSlot) : nullptr;
    if (sdlWindow == nullptr) {
        LogLauncherUnavailable("the launcher SDL window is unavailable");
        return original(self, hwndLike, settings, param4);
    }
    if (!ResolveLauncherSdlApis()) {
        LogLauncherUnavailable("SDL_SetWindowSize/SDL_SetWindowPosition/SDL_GetWindowSize "
                               "is unavailable");
        return original(self, hwndLike, settings, param4);
    }
    LauncherWorkArea work{};
    if (!QueryLauncherWorkArea(hwndLike, &work)) {
        LogLauncherUnavailable("the launcher monitor work area is unavailable");
        return original(self, hwndLike, settings, param4);
    }

    const DpiQueryResult dpiQuery = QueryWindowDpi(hwndLike);
    const int percent = g_dpiScalePercent.load(std::memory_order_relaxed);
    const enginefixes::LauncherScaleResult plan = enginefixes::ComputeLauncherScale(
        dpiQuery.dpi, percent, snapshot.maxScale, logicalWidth, logicalHeight, work.width,
        work.height);
    if (!plan.apply) {
        enginefixes::Log(kLogLevel_Info,
                         "dpi: launcher scale is %.3f (dpi=%d percent=%d) - the launcher "
                         "window stays %dx%d",
                         plan.scale, plan.dpi, plan.percent, logicalWidth, logicalHeight);
        return original(self, hwndLike, settings, param4);
    }

    const int posX = work.left + (work.width - plan.physicalWidth) / 2;
    const int posY = work.top + (work.height - plan.physicalHeight) / 2;
    bool resized = false;
    int gotWidth = 0;
    int gotHeight = 0;
    __try {
        g_launcherSetWindowSize(sdlWindow, plan.physicalWidth, plan.physicalHeight);
        g_launcherSetWindowPosition(sdlWindow, posX, posY);
        g_launcherGetWindowSize(sdlWindow, &gotWidth, &gotHeight);
        resized = gotWidth == plan.physicalWidth && gotHeight == plan.physicalHeight;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        resized = false;
    }
    if (!resized) {
        __try {
            g_launcherSetWindowSize(sdlWindow, logicalWidth, logicalHeight);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
        enginefixes::Log(kLogLevel_Warn,
                         "dpi: launcher window resize to %dx%d failed (client %dx%d) - the "
                         "launcher stays vanilla",
                         plan.physicalWidth, plan.physicalHeight, gotWidth, gotHeight);
        return original(self, hwndLike, settings, param4);
    }

    bool wrote = WriteSettingsInt(settings, kSettingsWidth, plan.physicalWidth) &&
                 WriteSettingsInt(settings, kSettingsHeight, plan.physicalHeight) &&
                 WriteGuiScale(settings, plan.scale);
    if (!wrote) {
        WriteSettingsInt(settings, kSettingsWidth, logicalWidth);
        WriteSettingsInt(settings, kSettingsHeight, logicalHeight);
        WriteGuiScale(settings, snapshot.user);
        __try {
            g_launcherSetWindowSize(sdlWindow, logicalWidth, logicalHeight);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
        enginefixes::Log(kLogLevel_Warn,
                         "dpi: launcher GraphicsSettings is not writable - the launcher "
                         "stays vanilla");
        return original(self, hwndLike, settings, param4);
    }

    void* created = original(self, hwndLike, settings, param4);
    // The launcher settings are a stack-local default with no user value to
    // persist, but restore them so nothing reads the scaled fields afterwards.
    WriteSettingsInt(settings, kSettingsWidth, logicalWidth);
    WriteSettingsInt(settings, kSettingsHeight, logicalHeight);
    WriteGuiScale(settings, snapshot.user);
    enginefixes::Log(kLogLevel_Info,
                     "dpi: launcher gui_scale dpi=%d percent=%d effective=%.3f logical=%dx%d "
                     "render=%dx%d work=%dx%d centered=(%d,%d)%s%s",
                     plan.dpi, plan.percent, plan.scale, logicalWidth, logicalHeight,
                     plan.physicalWidth, plan.physicalHeight, work.width, work.height, posX,
                     posY, plan.maxClamped ? " max_clamp" : "",
                     plan.fitClamped ? " fit_clamp" : "");
    return created;
}

void* GraphicsCtorDetour(void* self, std::uintptr_t hwndLike, void* settings, void* param4) {
    const GraphicsCtorFn original = g_gfxCtorOriginal;
    if (original == nullptr) return nullptr;

    // The constructor also runs for the launcher's stack-local settings; only the
    // game's global GraphicsSettings gets the DPI-derived scale and refresh rate.
    // The launcher gets its own scaled window/Graphics path when armed.
    void* gameSettings = ReadGameGraphicsSettings();
    if (settings == nullptr || gameSettings == nullptr) {
        return original(self, hwndLike, settings, param4);
    }
    if (settings != gameSettings) {
        return LauncherGraphicsCtorDetour(original, self, hwndLike, settings, param4);
    }

    const std::uint32_t hwndLow = static_cast<std::uint32_t>(hwndLike);
    if (hwndLow != 0) {
        g_gameHwnd = reinterpret_cast<HWND>(static_cast<std::uintptr_t>(hwndLow));
    }

    const bool applyScale = g_highDpiArmed && g_autoScaleArmed;
    const bool applyRefresh = g_highDpiArmed && g_autoRefreshArmed;

    if (g_highDpiArmed && !g_autoScaleArmed) {
        // high_dpi is on but auto_scale is off: the hook still captures the
        // game window for resize/monitor sampling, but the user gui_scale is
        // left untouched.
        g_appliedDpi = QueryWindowDpi(hwndLike).dpi;
        enginefixes::Log(kLogLevel_Info,
                         "dpi: auto_scale is off - user gui_scale is left untouched; the "
                         "Graphics constructor hook only captures the game window");
    }

    GraphicsSettingsSnapshot snapshot{};
    const bool haveSnapshot = ReadGraphicsSettings(settings, &snapshot);
    if (applyScale && !haveSnapshot) {
        return original(self, hwndLike, settings, param4);
    }
    if (applyRefresh && !haveSnapshot) {
        enginefixes::Log(kLogLevel_Warn,
                         "refresh: GraphicsSettings is unreadable - refresh rate not applied");
    }

    DpiQueryResult scaleQuery{};
    enginefixes::GuiScaleResult scaleResult{};
    bool wroteScale = false;
    if (applyScale) {
        scaleQuery = QueryWindowDpi(hwndLike);
        const int percent = g_dpiScalePercent.load(std::memory_order_relaxed);
        scaleResult = enginefixes::ComputeGuiScale(
            snapshot.user, scaleQuery.dpi, percent, snapshot.minScale, snapshot.maxScale,
            enginefixes::kMinLogicalWidth, enginefixes::kMinLogicalHeight, snapshot.renderWidth,
            snapshot.renderHeight);
        wroteScale = WriteGuiScale(settings, scaleResult.scale);
        if (!wroteScale) {
            return original(self, hwndLike, settings, param4);
        }
        g_appliedDpi = scaleResult.dpi;
    }

    BootRefreshPlan refreshPlan;
    if (applyRefresh && haveSnapshot) {
        PrepareBootRefresh(settings, reinterpret_cast<HWND>(static_cast<std::uintptr_t>(hwndLow)),
                           snapshot, &refreshPlan);
    }

    void* created = original(self, hwndLike, settings, param4);

    // Restore the user gui_scale so the in-game slider and settings.txt keep it
    // and the DPI scale does not compound on the next start.
    if (wroteScale) {
        if (!WriteGuiScale(settings, snapshot.user)) {
            enginefixes::Log(kLogLevel_Warn,
                             "dpi: could not restore the user gui_scale after Graphics "
                             "construction");
        }
        LogGuiScaleApplied(scaleResult, snapshot, hwndLike, scaleQuery);
    }
    if (applyRefresh && haveSnapshot) {
        FinishBootRefresh(settings, refreshPlan);
    }
    return created;
}

void ResetHighDpiState() {
    g_systemSettingsSlot = 0;
    g_gfxCtorHook = ck2se::HookHandle{};
    g_gfxCtorOriginal = nullptr;
    g_getDpiForWindow = nullptr;
    g_monitorFromPoint = nullptr;
    g_monitorFromWindow = nullptr;
    g_getMonitorInfoA = nullptr;
    g_getDpiForMonitor = nullptr;
    g_getDisplayConfigBufferSizes = nullptr;
    g_queryDisplayConfig = nullptr;
    g_displayConfigGetDeviceInfo = nullptr;
    g_enumDisplaySettingsExW = nullptr;
    g_dpiScalePercent.store(enginefixes::kDpiScalePercentDefault, std::memory_order_relaxed);
    g_autoScaleArmed = false;
    g_autoRefreshArmed = false;
    g_appliedRefreshHz = 0;
    g_appliedRefreshDevice[0] = '\0';
    g_lastKnownRefreshHz = 0;
    g_lastRefreshPollMs = 0;
    g_gameHwnd = nullptr;
    g_highDpiArmed = false;
    g_appliedDpi = 0;
    g_lastDpiQuery = DpiQueryResult{};
    g_launcherSdlWindowSlot = 0;
    g_launcherSetWindowSize = nullptr;
    g_launcherSetWindowPosition = nullptr;
    g_launcherGetWindowSize = nullptr;
    g_launcherSdlResolved = false;
    g_loggedLauncherUnavailable = false;
}

constexpr wchar_t kCompatLayersSubKey[] =
    L"Software\\Microsoft\\Windows NT\\CurrentVersion\\AppCompatFlags\\Layers";
constexpr DWORD kMaxCompatLayerEntries = 4096;

std::wstring CurrentProcessImagePath() {
    wchar_t path[4096] = {};
    const DWORD length =
        GetModuleFileNameW(nullptr, path, static_cast<DWORD>(sizeof(path) / sizeof(path[0])));
    if (length == 0 || length >= sizeof(path) / sizeof(path[0])) return std::wstring();
    return std::wstring(path, length);
}

std::string ImageFileBaseName(const std::wstring& imagePath) {
    std::size_t slash = imagePath.find_last_of(L"\\/");
    const std::wstring name =
        slash == std::wstring::npos ? imagePath : imagePath.substr(slash + 1);
    return enginefixes::store::Utf8FromWide(name);
}

// Reads the Layers values for one hive. Read-only: opens the key with KEY_READ
// and never writes it. Bounded entry count and value sizes; oversized entries
// are skipped.
std::vector<enginefixes::CompatLayerEntry> ReadCompatLayerValues(HKEY root) {
    std::vector<enginefixes::CompatLayerEntry> entries;
    HKEY key = nullptr;
    if (RegOpenKeyExW(root, kCompatLayersSubKey, 0, KEY_READ, &key) != ERROR_SUCCESS) {
        return entries;
    }
    for (DWORD index = 0; index < kMaxCompatLayerEntries; ++index) {
        wchar_t name[1024] = {};
        wchar_t data[512] = {};
        DWORD nameLength = static_cast<DWORD>(sizeof(name) / sizeof(name[0]));
        DWORD dataLength = static_cast<DWORD>(sizeof(data));
        DWORD type = 0;
        const LONG result = RegEnumValueW(key, index, name, &nameLength, nullptr, &type,
                                          reinterpret_cast<LPBYTE>(data), &dataLength);
        if (result == ERROR_NO_MORE_ITEMS) break;
        if (result != ERROR_SUCCESS) continue;
        if (type != REG_SZ && type != REG_EXPAND_SZ) continue;
        name[sizeof(name) / sizeof(name[0]) - 1] = L'\0';
        data[sizeof(data) / sizeof(data[0]) - 1] = L'\0';
        enginefixes::CompatLayerEntry entry;
        entry.imagePath = enginefixes::store::Utf8FromWide(std::wstring(name, nameLength));
        entry.flags = enginefixes::store::Utf8FromWide(std::wstring(data));
        entries.push_back(std::move(entry));
    }
    RegCloseKey(key);
    return entries;
}

// Looks for a DPIUNAWARE compatibility override on the running executable in
// HKCU first, then HKLM. Registry value names are compared case-insensitively
// against the full image path.
enginefixes::CompatLayerMatch DetectDpiCompatOverride(const std::wstring& imagePath) {
    enginefixes::CompatLayerMatch match;
    if (imagePath.empty()) return match;
    const std::string exePath = enginefixes::store::Utf8FromWide(imagePath);
    if (exePath.empty()) return match;
    const std::vector<enginefixes::CompatLayerEntry> userEntries =
        ReadCompatLayerValues(HKEY_CURRENT_USER);
    match = enginefixes::FindDpiCompatOverride(exePath, userEntries.data(), userEntries.size());
    if (match.found) {
        match.location =
            "HKCU\\Software\\Microsoft\\Windows NT\\CurrentVersion\\AppCompatFlags\\Layers";
        return match;
    }
    const std::vector<enginefixes::CompatLayerEntry> machineEntries =
        ReadCompatLayerValues(HKEY_LOCAL_MACHINE);
    match = enginefixes::FindDpiCompatOverride(exePath, machineEntries.data(),
                                               machineEntries.size());
    if (match.found) {
        match.location =
            "HKLM\\Software\\Microsoft\\Windows NT\\CurrentVersion\\AppCompatFlags\\Layers";
    }
    return match;
}

// Sets process DPI awareness while the game is still suspended, then verifies
// the actual process/thread awareness instead of trusting a success return. A
// compatibility override ("~ DPIUNAWARE") blocks awareness and is named in the
// warning so the user knows which setting to clear.
void ApplyProcessDpiAwareness() {
    enginefixes::DpiAwarenessApi awarenessApi{};
    enginefixes::DpiAwarenessQueryApi queryApi{};
    HMODULE user32 = GetModuleHandleA("user32.dll");
    if (user32 == nullptr) user32 = LoadLibraryA("user32.dll");
    if (user32 != nullptr) {
        awarenessApi.isProcessDpiAware = reinterpret_cast<bool (*)()>(
            GetProcAddress(user32, "IsProcessDPIAware"));
        awarenessApi.setProcessDpiAwarenessContext =
            reinterpret_cast<bool (*)(std::intptr_t)>(
                GetProcAddress(user32, "SetProcessDpiAwarenessContext"));
        awarenessApi.setProcessDPIAware =
            reinterpret_cast<bool (*)()>(GetProcAddress(user32, "SetProcessDPIAware"));
        queryApi.isProcessDpiAware = awarenessApi.isProcessDpiAware;
        queryApi.getThreadDpiAwarenessContext = reinterpret_cast<void* (*)()>(
            GetProcAddress(user32, "GetThreadDpiAwarenessContext"));
        queryApi.getAwarenessFromDpiAwarenessContext = reinterpret_cast<int (*)(void*)>(
            GetProcAddress(user32, "GetAwarenessFromDpiAwarenessContext"));
        queryApi.areDpiAwarenessContextsEqual = reinterpret_cast<int (*)(void*, void*)>(
            GetProcAddress(user32, "AreDpiAwarenessContextsEqual"));
    }
    HMODULE shcore = GetModuleHandleA("shcore.dll");
    if (shcore == nullptr) shcore = LoadLibraryA("shcore.dll");
    if (shcore != nullptr) {
        awarenessApi.setProcessDpiAwareness =
            reinterpret_cast<long (*)(int)>(GetProcAddress(shcore, "SetProcessDpiAwareness"));
        queryApi.getProcessDpiAwareness =
            reinterpret_cast<long (*)(void*, int*)>(
                GetProcAddress(shcore, "GetProcessDpiAwareness"));
    }
    awarenessApi.getLastError = &GetLastError;

    const enginefixes::DpiAwarenessResult attempt =
        enginefixes::ApplyDpiAwareness(awarenessApi);
    const enginefixes::DpiActualAwareness actual =
        enginefixes::QueryActualDpiAwareness(queryApi);
    enginefixes::CompatLayerMatch compat;
    if (actual.queried && !actual.aware) {
        compat = DetectDpiCompatOverride(CurrentProcessImagePath());
    }

    enginefixes::DpiAwarenessLogInput input;
    input.attempt = attempt;
    input.actual = actual;
    input.compat = compat;
    input.exeName = ImageFileBaseName(CurrentProcessImagePath());
    const enginefixes::DpiAwarenessLog outcome = enginefixes::BuildDpiAwarenessLog(input);
    const std::uint32_t level =
        outcome.level == enginefixes::kDpiLogWarn ? kLogLevel_Warn : kLogLevel_Info;
    enginefixes::Log(level, "%s", outcome.text.c_str());
}

void InstallHighDpiScaleHook(const Ck2seTrampolineInterface* trampoline,
                             const Ck2seAddressLibraryInterface* addressLibrary,
                             int dpiScalePercent, bool autoScale, bool autoRefreshRate) {
    ResetHighDpiState();
    const PluginHandle handle = g_handle.load(std::memory_order_relaxed);

    g_systemSettingsSlot = addressLibrary->LookupByID(kIdSystemSettings);
    if (g_systemSettingsSlot == 0) {
        enginefixes::Log(kLogLevel_Error,
                         "dpi: CK2AL data id %llu (system_settings) is missing - high-DPI "
                         "gui_scale%s stays inert",
                         static_cast<unsigned long long>(kIdSystemSettings),
                         autoRefreshRate ? " and auto_refresh_rate" : "");
        return;
    }
    g_launcherSdlWindowSlot = addressLibrary->LookupByID(kIdSdlWindow);
    if (g_launcherSdlWindowSlot == 0) {
        enginefixes::Log(kLogLevel_Warn,
                         "dpi: CK2AL data id %llu (sdl_window) is missing - the launcher "
                         "window stays vanilla",
                         static_cast<unsigned long long>(kIdSdlWindow));
    }
    ResolveDpiQueryApis();

    if (!trampoline->InstallByID(handle, kIdGraphicsCtor,
                                 reinterpret_cast<void*>(&GraphicsCtorDetour),
                                 &g_gfxCtorHook)) {
        enginefixes::Log(kLogLevel_Error,
                         "dpi: graphics constructor hook (id %llu) was refused - high-DPI "
                         "gui_scale%s stays inert",
                         static_cast<unsigned long long>(kIdGraphicsCtor),
                         autoRefreshRate ? " and auto_refresh_rate" : "");
        return;
    }
    g_gfxCtorOriginal = ck2se::hook_original<GraphicsCtorFn>(g_gfxCtorHook);
    if (g_gfxCtorOriginal == nullptr) {
        if (trampoline->Uninstall != nullptr) trampoline->Uninstall(handle, &g_gfxCtorHook);
        g_gfxCtorHook = ck2se::HookHandle{};
        enginefixes::Log(kLogLevel_Error,
                         "dpi: graphics constructor hook (id %llu) has no trampoline - "
                         "high-DPI gui_scale%s stays inert",
                         static_cast<unsigned long long>(kIdGraphicsCtor),
                         autoRefreshRate ? " and auto_refresh_rate" : "");
        return;
    }
    g_dpiScalePercent.store(dpiScalePercent, std::memory_order_relaxed);
    g_autoScaleArmed = autoScale;
    g_autoRefreshArmed = autoRefreshRate;
    enginefixes::Log(kLogLevel_Info,
                     "hooked: graphics constructor (id %llu) at %p, trampoline %p",
                     static_cast<unsigned long long>(kIdGraphicsCtor), g_gfxCtorHook.target,
                     g_gfxCtorHook.trampoline);
    if (autoScale) {
        enginefixes::Log(kLogLevel_Info,
                         "dpi: armed - auto_scale=on, gui_scale = clamp(user * dpi/96 * "
                         "percent/100, min, max) with a %dx%d logical floor "
                         "(dpi_scale_percent=%d, GetDpiForWindow=%s, GetDpiForMonitor=%s, "
                         "MonitorFromWindow=%s)",
                         enginefixes::kMinLogicalWidth, enginefixes::kMinLogicalHeight,
                         dpiScalePercent, g_getDpiForWindow != nullptr ? "yes" : "no",
                         g_getDpiForMonitor != nullptr ? "yes" : "no",
                         g_monitorFromWindow != nullptr && g_getMonitorInfoA != nullptr
                             ? "yes"
                             : "no");
    } else {
        enginefixes::Log(kLogLevel_Info,
                         "dpi: armed - auto_scale=off, user gui_scale is left untouched "
                         "(dpi_scale_percent=%d, GetDpiForWindow=%s, MonitorFromWindow=%s) - "
                         "the constructor hook only captures the game window for resize and "
                         "monitor tracking",
                         dpiScalePercent, g_getDpiForWindow != nullptr ? "yes" : "no",
                         g_monitorFromWindow != nullptr && g_getMonitorInfoA != nullptr
                             ? "yes"
                             : "no");
    }
    if (autoRefreshRate) {
        ResolveRefreshQueryApis();
        enginefixes::Log(kLogLevel_Info,
                         "refresh: armed - the game refreshRate follows the window monitor's "
                         "current refresh rate on boot and on monitor or display-mode changes "
                         "(auto_refresh_rate=on, QueryDisplayConfig=%s, EnumDisplaySettings=%s)",
                         g_getDisplayConfigBufferSizes != nullptr &&
                                 g_queryDisplayConfig != nullptr &&
                                 g_displayConfigGetDeviceInfo != nullptr
                             ? "yes"
                             : "no",
                         g_enumDisplaySettingsExW != nullptr ? "yes" : "no");
    } else {
        enginefixes::Log(kLogLevel_Info,
                         "refresh: auto_refresh_rate is off - the game refreshRate is left "
                         "untouched");
    }
    g_highDpiArmed = true;
}

bool WriteBytes(void* base, std::size_t offset, const void* source, std::size_t bytes) {
    if (base == nullptr || source == nullptr) return false;
    const void* target = static_cast<const unsigned char*>(base) + offset;
    if (!IsMemoryAccessible(target, bytes, true)) return false;
    __try {
        std::memcpy(static_cast<unsigned char*>(base) + offset, source, bytes);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return true;
}

bool WriteGraphicsInt(void* graphics, std::size_t offset, int value) {
    return WriteBytes(graphics, offset, &value, sizeof(value));
}

bool WriteGraphicsByte(void* graphics, std::size_t offset, unsigned char value) {
    return WriteBytes(graphics, offset, &value, sizeof(value));
}

bool WriteGraphicsWord(void* graphics, std::size_t offset, std::uint16_t value) {
    return WriteBytes(graphics, offset, &value, sizeof(value));
}

bool ReadPresentSize(void* renderer, int* width, int* height) {
    if (renderer == nullptr || width == nullptr || height == nullptr) return false;
    __try {
        const auto* bytes = static_cast<const unsigned char*>(renderer);
        *width = *reinterpret_cast<const int*>(bytes + kRendererPresentWidth);
        *height = *reinterpret_cast<const int*>(bytes + kRendererPresentHeight);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return true;
}

bool WritePresentSize(void* renderer, int width, int height) {
    if (renderer == nullptr) return false;
    __try {
        auto* bytes = static_cast<unsigned char*>(renderer);
        *reinterpret_cast<int*>(bytes + kRendererPresentWidth) = width;
        *reinterpret_cast<int*>(bytes + kRendererPresentHeight) = height;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return true;
}

struct GraphicsResizeState {
    int renderWidth = 0;
    int renderHeight = 0;
    float scale = 1.0f;
    void* renderer = nullptr;
    void* settings = nullptr;
    void* viewportObject = nullptr;
    bool windowed = false;
    bool dpWindowed = false;
};

// Reads the Graphics fields the resize path depends on. Every dereference is
// SEH-guarded; a missing settings pointer or a non-windowed mode reports
// windowed=false so the feature leaves fullscreen and borderless alone.
bool ReadGraphicsResizeState(void* graphics, GraphicsResizeState* out) {
    if (graphics == nullptr || out == nullptr) return false;
    __try {
        const auto* bytes = static_cast<const unsigned char*>(graphics);
        out->renderWidth = *reinterpret_cast<const int*>(bytes + kGraphicsRenderWidth);
        out->renderHeight = *reinterpret_cast<const int*>(bytes + kGraphicsRenderHeight);
        out->scale = *reinterpret_cast<const float*>(bytes + kGraphicsGuiScale);
        out->renderer = *reinterpret_cast<void* const*>(bytes + kGraphicsRenderer);
        out->settings = *reinterpret_cast<void* const*>(bytes + kGraphicsSettings);
        out->viewportObject = *reinterpret_cast<void* const*>(bytes + kGraphicsViewportObject);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    if (out->renderer == nullptr) return false;
    if (out->settings != nullptr) {
        __try {
            const auto* settings = static_cast<const unsigned char*>(out->settings);
            const bool fullscreen =
                *reinterpret_cast<const unsigned char*>(settings + kSettingsFullScreen) != 0;
            const bool borderless =
                *reinterpret_cast<const unsigned char*>(settings + kSettingsBorderless) != 0;
            out->windowed = !fullscreen && !borderless;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            out->windowed = false;
        }
    }
    __try {
        const auto* renderer = static_cast<const unsigned char*>(out->renderer);
        out->dpWindowed = *reinterpret_cast<const int*>(renderer + kRendererWindowed) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        out->dpWindowed = false;
    }
    return true;
}

// IDirect3DDevice9::TestCooperativeLevel is vtable slot 3 (0x18); the engine
// checks it first thing in the frame-ready entry. Returns false when the call
// could not be made.
bool QueryDeviceCooperativeLevel(void* renderer, long* hrOut) {
    if (hrOut != nullptr) *hrOut = 0;
    if (renderer == nullptr) return false;
    void* device = nullptr;
    void* vtable = nullptr;
    __try {
        const auto* bytes = static_cast<const unsigned char*>(renderer);
        device = *reinterpret_cast<void* const*>(bytes + kRendererDevice);
        if (device != nullptr) vtable = *reinterpret_cast<void* const*>(device);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    if (device == nullptr || vtable == nullptr) return false;
    long hr = 0;
    __try {
        const auto* methods = static_cast<std::uintptr_t const*>(vtable);
        const auto test = reinterpret_cast<long (*)(void*)>(methods[3]);
        if (test == nullptr) return false;
        hr = test(device);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    if (hrOut != nullptr) *hrOut = hr;
    return true;
}

bool SafeGraphicsOp(GraphicsOpFn operation, void* graphics) {
    if (operation == nullptr || graphics == nullptr) return false;
    bool ok = false;
    __try {
        operation(graphics);
        ok = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    return ok;
}

bool SafeResetDevice(ResetDeviceFn operation, void* renderer, bool* resetOk) {
    if (resetOk != nullptr) *resetOk = false;
    if (operation == nullptr || renderer == nullptr) return false;
    bool result = false;
    bool called = true;
    __try {
        result = operation(renderer, nullptr, nullptr, nullptr);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        called = false;
    }
    if (resetOk != nullptr) *resetOk = result;
    return called;
}

// Walks one managed-resource hash bucket array the way the engine's device
// reset path does: count at countOffset, bucket heads at arrayOffset, nodes are
// {resource, next}.
bool WalkGraphicsList(void* graphics, std::size_t countOffset, std::size_t arrayOffset,
                      EntryOpFn operation) {
    if (graphics == nullptr || operation == nullptr) return false;
    std::uint32_t count = 0;
    void* array = nullptr;
    __try {
        const auto* bytes = static_cast<const unsigned char*>(graphics);
        count = *reinterpret_cast<const std::uint32_t*>(bytes + countOffset);
        array = *reinterpret_cast<void* const*>(bytes + arrayOffset);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    if (count == 0 || array == nullptr) return true;
    if (count > kMaxResizeResources) return false;
    std::size_t visited = 0;
    for (std::uint32_t bucket = 0; bucket < count; ++bucket) {
        void* node = nullptr;
        __try {
            node = *reinterpret_cast<void* const*>(
                static_cast<unsigned char*>(array) + static_cast<std::size_t>(bucket) * 8);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
        while (node != nullptr) {
            void* resource = nullptr;
            void* next = nullptr;
            __try {
                const auto* nodeBytes = static_cast<const unsigned char*>(node);
                resource = *reinterpret_cast<void* const*>(nodeBytes);
                next = *reinterpret_cast<void* const*>(nodeBytes + 8);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                return false;
            }
            if (resource != nullptr) {
                __try {
                    operation(resource);
                } __except (EXCEPTION_EXECUTE_HANDLER) {
                    return false;
                }
            }
            if (++visited > kMaxResizeResources) return false;
            node = next;
        }
    }
    return true;
}

// Walks the std::vector at Graphics+0x620 (begin/end pointers at +0x620/+0x628).
bool WalkGraphicsVector(void* graphics, EntryOpFn operation) {
    if (graphics == nullptr || operation == nullptr) return false;
    void* begin = nullptr;
    void* end = nullptr;
    __try {
        const auto* bytes = static_cast<const unsigned char*>(graphics);
        begin = *reinterpret_cast<void* const*>(bytes + kGraphicsVectorBegin);
        end = *reinterpret_cast<void* const*>(bytes + kGraphicsVectorEnd);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    if (begin == nullptr || end == nullptr) return true;
    const std::uintptr_t beginAddress = reinterpret_cast<std::uintptr_t>(begin);
    const std::uintptr_t endAddress = reinterpret_cast<std::uintptr_t>(end);
    if (endAddress < beginAddress) return false;
    const std::uintptr_t span = endAddress - beginAddress;
    if ((span % 8) != 0) return false;
    const std::size_t count = static_cast<std::size_t>(span / 8);
    if (count > kMaxResizeResources) return false;
    for (std::size_t index = 0; index < count; ++index) {
        void* entry = nullptr;
        __try {
            entry = *reinterpret_cast<void* const*>(
                static_cast<unsigned char*>(begin) + index * 8);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
        if (entry != nullptr) {
            __try {
                operation(entry);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                return false;
            }
        }
    }
    return true;
}

bool ReleaseGraphicsResources(void* graphics) {
    if (!WalkGraphicsList(graphics, kGraphicsListACount, kGraphicsListAArray,
                          g_resizeEngine.releaseListEntry)) {
        return false;
    }
    if (!WalkGraphicsList(graphics, kGraphicsListBCount, kGraphicsListBArray,
                          g_resizeEngine.releaseListEntry)) {
        return false;
    }
    return WalkGraphicsVector(graphics, g_resizeEngine.releaseVectorEntry);
}

bool RecreateGraphicsResources(void* graphics) {
    if (!WalkGraphicsList(graphics, kGraphicsListACount, kGraphicsListAArray,
                          g_resizeEngine.recreateListEntry)) {
        return false;
    }
    if (!WalkGraphicsList(graphics, kGraphicsListBCount, kGraphicsListBArray,
                          g_resizeEngine.recreateListEntry)) {
        return false;
    }
    return WalkGraphicsVector(graphics, g_resizeEngine.recreateVectorEntry);
}

bool ReadBytes(void* base, std::size_t offset, void* destination, std::size_t bytes) {
    if (base == nullptr || destination == nullptr) return false;
    if (!IsMemoryAccessible(static_cast<const unsigned char*>(base) + offset, bytes, false)) {
        return false;
    }
    __try {
        std::memcpy(destination, static_cast<const unsigned char*>(base) + offset, bytes);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return true;
}

bool ReadGraphicsInt(void* graphics, std::size_t offset, int* value) {
    if (value == nullptr) return false;
    return ReadBytes(graphics, offset, value, sizeof(*value));
}

struct ResizeFailure {
    const char* step = "ok";
    long hr = 0;
    bool deviceReady = false;
    bool layoutCommitted = false;
};

// Rebuilds the Graphics+0x270 projection matrix exactly as Graphics::Init does
// through CK2AL id 7558 with width, height, 0.0f and 1.0f.
bool WriteProjectionMatrix(void* graphics, int width, int height) {
    if (graphics == nullptr || g_resizeEngine.projectionMatrix == nullptr) return false;
    __try {
        g_resizeEngine.projectionMatrix(
            reinterpret_cast<float*>(static_cast<unsigned char*>(graphics) + kGraphicsProjection),
            static_cast<float>(width), static_cast<float>(height), 0.0f, 1.0f);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return true;
}

struct ViewSnapshot {
    void* view = nullptr;
    std::uint32_t words[6] = {};
    float aspect = 1.0f;
    bool baseCamera = false;
};

struct SavedLayout {
    int renderWidth = 0;
    int renderHeight = 0;
    int logicalWidth = 0;
    int logicalHeight = 0;
    int presentWidth = 0;
    int presentHeight = 0;
    bool haveScale = false;
    float scale = 1.0f;
    bool haveFontFlag = false;
    unsigned char fontFlag = 0;
    bool haveTransform = false;
    float transform[32] = {};
    bool haveViewportObject = false;
    std::uint32_t viewportObject[6] = {};
    bool haveRendererViewport = false;
    std::uint32_t rendererViewport[6] = {};
    int viewCount = 0;
    ViewSnapshot views[kMaxResizeViews] = {};
};

// Snapshots every render view registered on Graphics so a failed resize can
// restore them. The engine never resizes these views itself (each screen
// creates its view with the startup render size), so a failed capture leaves
// the resize untouched.
bool CaptureViews(void* graphics, SavedLayout* saved) {
    saved->viewCount = 0;
    if (graphics == nullptr || saved == nullptr) return false;
    std::uint32_t count = 0;
    void* node = nullptr;
    __try {
        const auto* bytes = static_cast<const unsigned char*>(graphics);
        count = *reinterpret_cast<const std::uint32_t*>(bytes + kGraphicsViewCount);
        node = *reinterpret_cast<void* const*>(bytes + kGraphicsViewHead);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    if (count > kMaxResizeViews) return false;
    for (std::uint32_t index = 0; index < count; ++index) {
        if (node == nullptr) return false;
        void* view = nullptr;
        void* next = nullptr;
        ViewSnapshot snapshot;
        __try {
            const auto* nodeBytes = static_cast<const unsigned char*>(node);
            view = *reinterpret_cast<void* const*>(nodeBytes);
            next = *reinterpret_cast<void* const*>(nodeBytes + kViewNodeNext);
            if (view != nullptr) {
                std::memcpy(snapshot.words, view, sizeof(snapshot.words));
                const auto* viewBytes = static_cast<const unsigned char*>(view);
                snapshot.aspect = *reinterpret_cast<const float*>(viewBytes + kGraphicsViewAspect);
                snapshot.baseCamera = viewBytes[kGraphicsViewBaseCamera] != 0;
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
        snapshot.view = view;
        saved->views[index] = snapshot;
        node = next;
    }
    saved->viewCount = static_cast<int>(count);
    return true;
}

void RestoreViews(const SavedLayout& saved) {
    for (int index = 0; index < saved.viewCount; ++index) {
        const ViewSnapshot& snapshot = saved.views[index];
        if (snapshot.view == nullptr) continue;
        WriteBytes(snapshot.view, 0, snapshot.words, sizeof(snapshot.words));
        if (snapshot.baseCamera) {
            WriteBytes(snapshot.view, kGraphicsViewAspect, &snapshot.aspect,
                       sizeof(snapshot.aspect));
        }
    }
}

// Reflows every remaining registered view to the new render size after a
// committed resize or rebuild: its viewport rect is mapped from the old render
// size and its camera aspect follows the new render aspect. The rebuilt view
// is skipped because the frontend build already created it at the new size.
bool ReflowRegisteredViews(void* graphics, void* skipView, int oldWidth, int oldHeight,
                           int newWidth, int newHeight) {
    if (graphics == nullptr) return false;
    const float aspect = enginefixes::ComputeViewAspect(newWidth, newHeight);
    if (!(aspect > 0.0f)) return false;
    std::uint32_t count = 0;
    void* node = nullptr;
    __try {
        const auto* bytes = static_cast<const unsigned char*>(graphics);
        count = *reinterpret_cast<const std::uint32_t*>(bytes + kGraphicsViewCount);
        node = *reinterpret_cast<void* const*>(bytes + kGraphicsViewHead);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    if (count > kMaxResizeViews) return false;
    for (std::uint32_t index = 0; index < count; ++index) {
        if (node == nullptr) return false;
        void* view = nullptr;
        void* next = nullptr;
        ViewSnapshot snapshot;
        __try {
            const auto* nodeBytes = static_cast<const unsigned char*>(node);
            view = *reinterpret_cast<void* const*>(nodeBytes);
            next = *reinterpret_cast<void* const*>(nodeBytes + kViewNodeNext);
            if (view != nullptr && view != skipView) {
                std::memcpy(snapshot.words, view, sizeof(snapshot.words));
                const auto* viewBytes = static_cast<const unsigned char*>(view);
                snapshot.aspect = *reinterpret_cast<const float*>(viewBytes + kGraphicsViewAspect);
                snapshot.baseCamera = viewBytes[kGraphicsViewBaseCamera] != 0;
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
        if (view != nullptr && view != skipView) {
            enginefixes::ViewRect rect;
            rect.height = static_cast<int>(snapshot.words[0]);
            rect.width = static_cast<int>(snapshot.words[1]);
            rect.x = static_cast<int>(snapshot.words[4]);
            rect.y = static_cast<int>(snapshot.words[5]);
            const enginefixes::ViewRect scaled =
                enginefixes::ScaleViewRect(rect, oldWidth, oldHeight, newWidth, newHeight);
            std::uint32_t words[6] = {};
            std::memcpy(words, snapshot.words, sizeof(words));
            words[0] = static_cast<std::uint32_t>(scaled.height);
            words[1] = static_cast<std::uint32_t>(scaled.width);
            words[4] = static_cast<std::uint32_t>(scaled.x);
            words[5] = static_cast<std::uint32_t>(scaled.y);
            if (!WriteBytes(view, 0, words, sizeof(words))) return false;
            if (snapshot.baseCamera &&
                !WriteBytes(view, kGraphicsViewAspect, &aspect, sizeof(aspect))) {
                return false;
            }
        }
        node = next;
    }
    return true;
}

void RestoreGraphicsLayout(void* graphics, const GraphicsResizeState& state,
                           const SavedLayout& saved) {
    RestoreViews(saved);
    WriteGraphicsInt(graphics, kGraphicsRenderWidth, saved.renderWidth);
    WriteGraphicsInt(graphics, kGraphicsRenderHeight, saved.renderHeight);
    WriteGraphicsInt(graphics, kGraphicsLogicalWidth, saved.logicalWidth);
    WriteGraphicsInt(graphics, kGraphicsLogicalHeight, saved.logicalHeight);
    if (saved.haveScale) {
        WriteBytes(graphics, kGraphicsGuiScale, &saved.scale, sizeof(saved.scale));
    }
    if (saved.haveFontFlag) {
        WriteBytes(graphics, kGraphicsFontFlag, &saved.fontFlag, sizeof(saved.fontFlag));
    }
    if (saved.haveTransform) {
        WriteBytes(graphics, kGraphicsTransform, saved.transform, sizeof(saved.transform));
    }
    if (saved.haveViewportObject && state.viewportObject != nullptr) {
        WriteBytes(state.viewportObject, 0, saved.viewportObject, sizeof(saved.viewportObject));
    }
    if (saved.haveRendererViewport) {
        WriteBytes(state.renderer, kRendererViewport, saved.rendererViewport,
                   sizeof(saved.rendererViewport));
    }
    WriteProjectionMatrix(graphics, saved.renderWidth, saved.renderHeight);
    WritePresentSize(state.renderer, saved.presentWidth, saved.presentHeight);
}

bool SafeReadPointer(const void* base, std::size_t offset, void** out) {
    if (out != nullptr) *out = nullptr;
    if (base == nullptr || out == nullptr) return false;
    if (!IsMemoryAccessible(static_cast<const unsigned char*>(base) + offset, sizeof(void*),
                            false)) {
        return false;
    }
    __try {
        *out = *reinterpret_cast<void* const*>(static_cast<const unsigned char*>(base) + offset);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return true;
}

bool SafeReadInt32(const void* base, std::size_t offset, int* out) {
    if (out != nullptr) *out = 0;
    if (base == nullptr || out == nullptr) return false;
    if (!IsMemoryAccessible(static_cast<const unsigned char*>(base) + offset, sizeof(int),
                            false)) {
        return false;
    }
    __try {
        *out = *reinterpret_cast<const int*>(static_cast<const unsigned char*>(base) + offset);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return true;
}

bool SafeWritePointer(void* base, std::size_t offset, void* value) {
    if (base == nullptr) return false;
    if (!IsMemoryAccessible(static_cast<unsigned char*>(base) + offset, sizeof(void*), true)) {
        return false;
    }
    __try {
        *reinterpret_cast<void**>(static_cast<unsigned char*>(base) + offset) = value;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return true;
}

bool SafeReadByte(const void* base, std::size_t offset, unsigned char* out) {
    if (out != nullptr) *out = 0;
    if (base == nullptr || out == nullptr) return false;
    if (!IsMemoryAccessible(static_cast<const unsigned char*>(base) + offset, 1, false)) {
        return false;
    }
    __try {
        *out = *reinterpret_cast<const unsigned char*>(
            static_cast<const unsigned char*>(base) + offset);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return true;
}

bool SafeZeroBytes(void* address, std::size_t bytes) {
    if (address == nullptr || bytes == 0) return false;
    if (!IsMemoryAccessible(address, bytes, true)) return false;
    bool ok = false;
    __try {
        std::memset(address, 0, bytes);
        ok = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    return ok;
}

bool SafeCallVtable(void* object, std::size_t slotOffset, void* argument) {
    if (object == nullptr) return false;
    if (!IsMemoryAccessible(object, sizeof(void*), false)) return false;
    void* vtable = nullptr;
    void* slot = nullptr;
    __try {
        vtable = *reinterpret_cast<void* const*>(object);
        if (vtable != nullptr &&
            IsMemoryAccessible(static_cast<unsigned char*>(vtable) + slotOffset,
                               sizeof(void*), false)) {
            slot = *reinterpret_cast<void* const*>(
                static_cast<unsigned char*>(vtable) + slotOffset);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    if (slot == nullptr) return false;
    bool ok = false;
    __try {
        reinterpret_cast<void (*)(void*)>(slot)(argument);
        ok = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    return ok;
}

struct CallFault {
    bool faulted = false;
    unsigned long code = 0;
    void* instruction = nullptr;
    unsigned long long accessAddress = 0;
};

CallFault g_lastCallFault;

LONG CaptureCallFault(EXCEPTION_POINTERS* info) {
    g_lastCallFault = CallFault{};
    g_lastCallFault.faulted = true;
    if (info != nullptr && info->ExceptionRecord != nullptr) {
        g_lastCallFault.code = info->ExceptionRecord->ExceptionCode;
        g_lastCallFault.instruction = info->ExceptionRecord->ExceptionAddress;
        if (info->ExceptionRecord->NumberParameters >= 2) {
            g_lastCallFault.accessAddress = info->ExceptionRecord->ExceptionInformation[1];
        }
    }
    return EXCEPTION_EXECUTE_HANDLER;
}

// Calls one vtable slot through a pinned object and records the faulting
// instruction/address when the call raises. Used by the in-game HUD rebuild so
// a fault inside the engine routine is reported with the exact location.
bool SafeCallVtableFault(void* object, std::size_t slotOffset, void* argument,
                         CallFault* fault) {
    if (fault != nullptr) *fault = CallFault{};
    void* vtable = nullptr;
    void* slot = nullptr;
    if (!SafeReadPointer(object, 0, &vtable) || vtable == nullptr) return false;
    if (!SafeReadPointer(vtable, slotOffset, &slot) || slot == nullptr) return false;
    if (fault != nullptr) fault->faulted = false;
    bool ok = false;
    __try {
        reinterpret_cast<void (*)(void*)>(slot)(argument);
        ok = true;
    } __except (CaptureCallFault(GetExceptionInformation())) {
        if (fault != nullptr) *fault = g_lastCallFault;
        ok = false;
    }
    return ok;
}

bool SafeCallNoArg(void* function) {
    if (function == nullptr) return false;
    bool ok = false;
    __try {
        reinterpret_cast<void (*)()>(function)();
        ok = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    return ok;
}

// Hides the window's embedded element (the hide-only half of the window
// teardown, used when a freshly reopened window must start hidden).
bool HideWindowElement(void* window) {
    if (window == nullptr) return false;
    void* element = static_cast<unsigned char*>(window) + kWindowElementOffset;
    return SafeCallVtable(element, kElementHideSlot, element);
}

// Hides the window's embedded element and kills the window (the same pair the
// frontend teardown uses on its root window). SEH-guarded; false when a call
// could not be made.
bool HideAndKillWindow(void* window) {
    if (window == nullptr) return true;
    if (!HideWindowElement(window)) return false;
    return SafeCallVtable(window, kWindowKillSlot, window);
}

// MSVC std::string layout the engine store openers and window child lookups
// take by pointer: inline buffer (16 bytes), size at +0x10, capacity at +0x18.
// The opener reads the inline buffer when capacity < 16; every window name used
// here fits the inline buffer.
struct EngineString {
    char buffer[16];
    std::uint64_t size;
    std::uint64_t capacity;
};
static_assert(sizeof(EngineString) == 32, "EngineString must match the MSVC string layout");

bool BuildEngineString(EngineString* out, const char* text) {
    if (out == nullptr || text == nullptr) return false;
    std::memset(out, 0, sizeof(*out));
    const std::size_t length = std::strlen(text);
    if (length > 15) return false;
    std::memcpy(out->buffer, text, length);
    out->buffer[length] = '\0';
    out->size = length;
    out->capacity = 15;
    return true;
}

// Calls a two-argument virtual method (this + one explicit argument), the
// shape of the store window openers with no context, the window child lookups
// and the button delegate bind. SEH-guarded.
bool SafeCallVtableMethod(void* object, std::size_t slotOffset, void* argument,
                          void** resultOut) {
    if (resultOut != nullptr) *resultOut = nullptr;
    void* vtable = nullptr;
    void* slot = nullptr;
    if (!SafeReadPointer(object, 0, &vtable) || vtable == nullptr) return false;
    if (!SafeReadPointer(vtable, slotOffset, &slot) || slot == nullptr) return false;
    void* result = nullptr;
    bool ok = false;
    __try {
        result = reinterpret_cast<void* (*)(void*, void*)>(slot)(object, argument);
        ok = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    if (ok && resultOut != nullptr) *resultOut = result;
    return ok;
}

// Calls a three-argument virtual method (this + two explicit arguments), the
// shape of the context store opener. SEH-guarded.
bool SafeCallVtableMethod2(void* object, std::size_t slotOffset, void* argument1,
                           void* argument2, void** resultOut) {
    if (resultOut != nullptr) *resultOut = nullptr;
    void* vtable = nullptr;
    void* slot = nullptr;
    if (!SafeReadPointer(object, 0, &vtable) || vtable == nullptr) return false;
    if (!SafeReadPointer(vtable, slotOffset, &slot) || slot == nullptr) return false;
    void* result = nullptr;
    bool ok = false;
    __try {
        result = reinterpret_cast<void* (*)(void*, void*, void*)>(slot)(object, argument1,
                                                                        argument2);
        ok = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    if (ok && resultOut != nullptr) *resultOut = result;
    return ok;
}

enum class WindowElementCheck { Ok, Unreadable, Mismatch };

// Validates that a window pointer addresses a window whose embedded element
// carries the pinned windowType element vtable.
WindowElementCheck CheckWindowElement(void* window, std::uintptr_t imageBase) {
    if (window == nullptr) return WindowElementCheck::Unreadable;
    void* elementVtable = nullptr;
    if (!SafeReadPointer(static_cast<unsigned char*>(window) + kWindowElementOffset, 0,
                         &elementVtable)) {
        return WindowElementCheck::Unreadable;
    }
    if (!enginefixes::IsWindowElementVtable(imageBase,
                                            reinterpret_cast<std::uintptr_t>(elementVtable))) {
        return WindowElementCheck::Mismatch;
    }
    return WindowElementCheck::Ok;
}

bool OpenStoreWindow(void* store, std::size_t slotOffset, const char* name, void* context,
                     bool hasContext, void** outWindow) {
    if (outWindow != nullptr) *outWindow = nullptr;
    if (store == nullptr || outWindow == nullptr) return false;
    EngineString nameString{};
    if (!BuildEngineString(&nameString, name)) return false;
    if (hasContext) {
        return SafeCallVtableMethod2(store, slotOffset, &nameString, context, outWindow);
    }
    return SafeCallVtableMethod(store, slotOffset, &nameString, outWindow);
}

bool LookupWindowChild(void* window, std::size_t slotOffset, const char* name, void** outChild) {
    if (outChild != nullptr) *outChild = nullptr;
    if (window == nullptr || outChild == nullptr) return false;
    EngineString nameString{};
    if (!BuildEngineString(&nameString, name)) return false;
    return SafeCallVtableMethod(window, slotOffset, &nameString, outChild);
}

bool BindButtonDelegate(void* child, void* delegate) {
    if (child == nullptr) return false;
    void* subobject = static_cast<unsigned char*>(child) + enginefixes::kButtonDelegateOffset;
    return SafeCallVtableMethod(subobject, enginefixes::kButtonDelegateBindSlot, delegate,
                               nullptr);
}

// Fullscreen window definitions cache the logical screen size at +0xd8; child
// windows built from them read that cache instead of Graphics+0x1e0. Walk the
// old frontend window tree (each window's +0x780 subwindow vector) and refresh
// every fullscreen definition before the rebuild creates new windows.
struct DefinitionWalk {
    void* visited[kMaxFrontendDefinitionNodes] = {};
    int visitedCount = 0;
};

void UpdateDefinitionTree(void* window, int depth, int logicalWidth, int logicalHeight,
                                  DefinitionWalk* walk) {
    if (window == nullptr || depth > kMaxFrontendDefinitionDepth ||
        walk->visitedCount >= kMaxFrontendDefinitionNodes) {
        return;
    }
    for (int i = 0; i < walk->visitedCount; ++i) {
        if (walk->visited[i] == window) return;
    }
    walk->visited[walk->visitedCount++] = window;

    void* definition = nullptr;
    if (SafeReadPointer(window, kWindowDefinition, &definition) && definition != nullptr) {
        unsigned char fullscreen = 0;
        if (SafeReadByte(definition, kDefinitionFullscreen, &fullscreen) && fullscreen != 0) {
            const int logicalPair[2] = {logicalWidth, logicalHeight};
            WriteBytes(definition, kDefinitionLogical, logicalPair, sizeof(logicalPair));
        }
    }

    void* begin = nullptr;
    void* end = nullptr;
    if (!SafeReadPointer(window, kWindowSubwindowsBegin, &begin) ||
        !SafeReadPointer(window, kWindowSubwindowsEnd, &end) || begin == nullptr ||
        end == nullptr) {
        return;
    }
    const std::uintptr_t beginAddress = reinterpret_cast<std::uintptr_t>(begin);
    const std::uintptr_t endAddress = reinterpret_cast<std::uintptr_t>(end);
    if (endAddress < beginAddress) return;
    const std::uintptr_t span = endAddress - beginAddress;
    if ((span % kWindowSubwindowEntrySize) != 0) return;
    const std::size_t count = static_cast<std::size_t>(span / kWindowSubwindowEntrySize);
    if (count > kMaxFrontendSubwindows) return;
    for (std::size_t i = 0; i < count; ++i) {
        void* child = nullptr;
        const unsigned char* entry =
            static_cast<const unsigned char*>(begin) + i * kWindowSubwindowEntrySize;
        if (SafeReadPointer(entry, kWindowSubwindowChild, &child) && child != nullptr) {
            UpdateDefinitionTree(child, depth + 1, logicalWidth, logicalHeight, walk);
        }
    }
}

// Walks the store's named GUI definition tree (ternary search tree, one node
// per key character: value at +0x00, key char at +0x08, children at
// +0x10/+0x18/+0x20) and refreshes the cached logical size of every fullscreen
// window definition. Returns false when the tree is missing, unreadable or
// larger than the bound (fail closed).
bool UpdateDefinitionMap(void* store, std::uintptr_t windowDefinitionVtable, int logicalWidth,
                         int logicalHeight) {
    if (store == nullptr || windowDefinitionVtable == 0) return false;
    std::uintptr_t stack[kDefinitionStackSize];
    int top = 0;
    void* root = nullptr;
    if (!SafeReadPointer(store, kStoreDefinitionRoot, &root) || root == nullptr) return false;
    const auto rootAddress = reinterpret_cast<std::uintptr_t>(root);
    if (rootAddress < 0x10000) return false;
    stack[top++] = rootAddress;
    int visited = 0;
    const int logicalPair[2] = {logicalWidth, logicalHeight};
    while (top > 0) {
        const std::uintptr_t node = stack[--top];
        if (node < 0x10000) continue;
        if (++visited > kMaxDefinitionNodes) return false;
        void* value = nullptr;
        unsigned char key = 0;
        void* left = nullptr;
        void* right = nullptr;
        void* mid = nullptr;
        const void* nodeBase = reinterpret_cast<const void*>(node);
        if (!SafeReadPointer(nodeBase, kDefinitionNodeValue, &value) ||
            !SafeReadByte(nodeBase, kDefinitionNodeKey, &key) ||
            !SafeReadPointer(nodeBase, kDefinitionNodeLeft, &left) ||
            !SafeReadPointer(nodeBase, kDefinitionNodeRight, &right) ||
            !SafeReadPointer(nodeBase, kDefinitionNodeMid, &mid)) {
            return false;
        }
        if (value != nullptr) {
            void* vtable = nullptr;
            if (!SafeReadPointer(value, 0, &vtable)) return false;
            if (vtable == reinterpret_cast<void*>(windowDefinitionVtable)) {
                unsigned char fullscreen = 0;
                if (!SafeReadByte(value, kWindowDefinitionFullscreen, &fullscreen)) return false;
                if (fullscreen != 0 &&
                    !WriteBytes(value, kWindowDefinitionLogical, logicalPair,
                                sizeof(logicalPair))) {
                    return false;
                }
            }
        }
        if (top > kDefinitionStackSize - 3) return false;
        if (left != nullptr) stack[top++] = reinterpret_cast<std::uintptr_t>(left);
        if (right != nullptr) stack[top++] = reinterpret_cast<std::uintptr_t>(right);
        if (mid != nullptr) stack[top++] = reinterpret_cast<std::uintptr_t>(mid);
    }
    return true;
}

// Refreshes the cached logical screen size of every loaded bitmapfont object
// (see enginefixes_window.h). The font objects are shared by every text
// element and live in the Graphics+0x620 resource-node vector; their node sits
// at object+0x38 and carries the pinned node vtable. Entries whose node or
// object vtable is not a bitmapfont are skipped (the same vector holds other
// resources such as render views). Returns false when the vector is unreadable,
// exceeds the bound or a matching font cache cannot be written (fail closed).
bool RefreshFontLogicalCaches(void* graphics, std::uintptr_t imageBase, int logicalWidth,
                              int logicalHeight) {
    if (graphics == nullptr || imageBase == 0) return false;
    void* begin = nullptr;
    void* end = nullptr;
    if (!SafeReadPointer(graphics, kGraphicsVectorBegin, &begin) ||
        !SafeReadPointer(graphics, kGraphicsVectorEnd, &end)) {
        return false;
    }
    if (begin == nullptr) return end == nullptr;
    if (end == nullptr) return false;
    const std::uintptr_t beginAddress = reinterpret_cast<std::uintptr_t>(begin);
    const std::uintptr_t endAddress = reinterpret_cast<std::uintptr_t>(end);
    if (endAddress < beginAddress) return false;
    const std::uintptr_t span = endAddress - beginAddress;
    if ((span % sizeof(void*)) != 0) return false;
    const std::size_t count = static_cast<std::size_t>(span / sizeof(void*));
    if (count > kMaxFontResourceNodes) return false;
    const std::uint64_t packed =
        enginefixes::PackFontLogicalCache(logicalWidth, logicalHeight);
    int refreshed = 0;
    for (std::size_t index = 0; index < count; ++index) {
        void* entry = nullptr;
        if (!SafeReadPointer(begin, index * sizeof(void*), &entry)) return false;
        if (entry == nullptr) continue;
        void* nodeVtable = nullptr;
        if (!SafeReadPointer(entry, 0, &nodeVtable)) return false;
        if (!enginefixes::IsFontResourceNodeVtable(
                imageBase, reinterpret_cast<std::uintptr_t>(nodeVtable))) {
            continue;
        }
        if (reinterpret_cast<std::uintptr_t>(entry) <=
            enginefixes::kFontResourceNodeOffset) {
            return false;
        }
        void* object = static_cast<unsigned char*>(entry) -
                       enginefixes::kFontResourceNodeOffset;
        void* objectVtable = nullptr;
        if (!SafeReadPointer(object, 0, &objectVtable)) return false;
        if (!enginefixes::IsFontRendererVtable(imageBase,
                                               reinterpret_cast<std::uintptr_t>(objectVtable))) {
            continue;
        }
        if (!WriteBytes(object, enginefixes::kFontLogicalCacheOffset, &packed,
                        sizeof(packed))) {
            return false;
        }
        ++refreshed;
    }
    if (refreshed > 0) {
        enginefixes::Log(kLogLevel_Info,
                         "window: font layout caches refreshed (%d) logical %dx%d", refreshed,
                         logicalWidth, logicalHeight);
    }
    return true;
}

bool VerifyPinnedFrontendVtable(std::uintptr_t imageBase, void* expectedBuild,
                                void* expectedTeardown) {
    if (imageBase == 0 || expectedBuild == nullptr || expectedTeardown == nullptr) return false;
    void* buildEntry = nullptr;
    void* teardownEntry = nullptr;
    __try {
        const auto* vtable = reinterpret_cast<const unsigned char*>(
            imageBase + kFrontendVtableRva);
        buildEntry = *reinterpret_cast<void* const*>(vtable + kFrontendBuildSlot);
        teardownEntry = *reinterpret_cast<void* const*>(vtable + kFrontendTeardownSlot);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return buildEntry == expectedBuild && teardownEntry == expectedTeardown;
}

// Tracks whether the vanilla main-menu Steam promo browser is open: the
// main-menu controller (controller vector entry 0) opens a top-level rtt_view
// window at +0x18. Rebuilding the frontend while it is open recreates the
// Steam HTML browser and its paint callback can fire against an unbound
// destination (observed AV at CK2game.exe+0xd53c49 inside SteamAPI_RunCallbacks
// via the HTML surface paint callback), so the rebuild is deferred while the
// browser window exists. Returns false when the controller vector or the
// controller's rtt_view field cannot be read (fail closed).
bool MainMenuBrowserState(void* view, bool* browserOpen) {
    if (view == nullptr || browserOpen == nullptr) return false;
    *browserOpen = false;
    void* begin = nullptr;
    void* end = nullptr;
    if (!SafeReadPointer(view, kFrontendControllers, &begin) ||
        !SafeReadPointer(view, kFrontendControllersEnd, &end)) {
        return false;
    }
    if (begin == nullptr) return end == nullptr;
    if (end == nullptr) return false;
    const std::uintptr_t beginAddress = reinterpret_cast<std::uintptr_t>(begin);
    const std::uintptr_t endAddress = reinterpret_cast<std::uintptr_t>(end);
    if (endAddress < beginAddress) return false;
    const std::uintptr_t span = endAddress - beginAddress;
    if ((span % sizeof(void*)) != 0) return false;
    const std::size_t count = static_cast<std::size_t>(span / sizeof(void*));
    if (count == 0) return true;
    if (count > kMaxFrontendControllers) return false;
    void* mainMenu = nullptr;
    if (!SafeReadPointer(begin, kMainMenuControllerIndex * sizeof(void*), &mainMenu)) return false;
    if (mainMenu == nullptr) return true;
    void* rttView = nullptr;
    if (!SafeReadPointer(mainMenu, kMainMenuControllerRttView, &rttView)) return false;
    *browserOpen = rttView != nullptr;
    return true;
}

// Reads an MSVC std::string (inline buffer under 16 bytes, heap pointer above)
// holding a window definition name and compares it to the promo window name.
// Unreadable or non-promo names answer false so the unmodified opener runs
// (the existing browser guard still defers a rebuild while rtt_view exists).
bool IsPromoWindowNameArgument(const void* name) {
    if (name == nullptr || !IsMemoryAccessible(name, 32, false)) return false;
    std::uint64_t size = 0;
    std::uint64_t capacity = 0;
    __try {
        const auto* bytes = static_cast<const unsigned char*>(name);
        std::memcpy(&size, bytes + 16, sizeof(size));
        std::memcpy(&capacity, bytes + 24, sizeof(capacity));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    if (size != enginefixes::kPromoWindowNameLength) return false;
    const char* text = static_cast<const char*>(name);
    if (capacity >= 16) {
        void* heap = nullptr;
        if (!SafeReadPointer(name, 0, &heap) || heap == nullptr) return false;
        text = static_cast<const char*>(heap);
    }
    if (!IsMemoryAccessible(text, enginefixes::kPromoWindowNameLength, false)) return false;
    bool matches = false;
    __try {
        matches = enginefixes::IsPromoWindowName(text, enginefixes::kPromoWindowNameLength);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return matches;
}

// The store window opener hook: when the main-menu controller asks for the
// rtt_view window the vanilla controller opens the Steam HTML promo browser
// (an asynchronous Steam HTML surface through the menu browser element). The
// plugin returns no window so neither the browser nor its Steam callbacks are
// ever created; every other window definition goes straight to the trampoline.
void* StoreWindowOpenDetour(void* store, void* name, void* context) {
    const StoreWindowOpenFn original = g_promoStoreOpenOriginal;
    if (g_promoSuppressionArmed.load(std::memory_order_acquire) &&
        IsPromoWindowNameArgument(name)) {
        if (!g_loggedPromoSuppressed) {
            g_loggedPromoSuppressed = true;
            enginefixes::Log(kLogLevel_Info,
                             "window: main-menu Steam promo browser (rtt_view) suppressed");
        }
        return nullptr;
    }
    return original != nullptr ? original(store, name, context) : nullptr;
}

// The main-menu controller's extend_browser_window button handler dereferences
// the controller's rtt_view field without a null check. With the promo window
// suppressed that field is null, so the handler is skipped; when a browser is
// present the trampoline runs untouched.
void ExtendBrowserWindowDetour(void* controller, void* a, void* b, void* c) {
    const ExtendBrowserWindowFn original = g_promoExtendOriginal;
    if (original == nullptr || controller == nullptr) return;
    void* rttView = nullptr;
    if (!SafeReadPointer(controller, kMainMenuControllerRttView, &rttView) ||
        rttView == nullptr) {
        return;
    }
    original(controller, a, b, c);
}

void ResetPromoSuppressionState() {
    g_promoStoreOpenHook = ck2se::HookHandle{};
    g_promoExtendHook = ck2se::HookHandle{};
    g_promoStoreOpenOriginal = nullptr;
    g_promoExtendOriginal = nullptr;
    g_promoSuppressionArmed.store(false, std::memory_order_release);
    g_loggedPromoSuppressed = false;
}

// Installs the promo browser suppression on the store opener and the
// extend_browser_window handler. Both hooks are required: a missing id, refused
// hook or missing trampoline logs one refusal line and leaves the vanilla promo
// browser in place, where the existing main-menu browser guard keeps deferring
// a frontend rebuild (fail-safe).
void InstallMenuPromoSuppression(const Ck2seTrampolineInterface* trampoline) {
    ResetPromoSuppressionState();
    if (trampoline == nullptr) return;
    const PluginHandle handle = g_handle.load(std::memory_order_relaxed);
    if (!trampoline->InstallByID(handle, kIdStoreWindowOpener,
                                 reinterpret_cast<void*>(&StoreWindowOpenDetour),
                                 &g_promoStoreOpenHook)) {
        enginefixes::Log(kLogLevel_Error,
                         "window: main-menu promo suppression hook (id %llu, store window "
                         "opener) was refused - the Steam promo browser stays and the frontend "
                         "rebuild defers while it is open",
                         static_cast<unsigned long long>(kIdStoreWindowOpener));
        ResetPromoSuppressionState();
        return;
    }
    g_promoStoreOpenOriginal = ck2se::hook_original<StoreWindowOpenFn>(g_promoStoreOpenHook);
    if (g_promoStoreOpenOriginal == nullptr) {
        if (trampoline->Uninstall != nullptr) trampoline->Uninstall(handle, &g_promoStoreOpenHook);
        enginefixes::Log(kLogLevel_Error,
                         "window: main-menu promo suppression hook (id %llu, store window "
                         "opener) has no trampoline - the Steam promo browser stays and the "
                         "frontend rebuild defers while it is open",
                         static_cast<unsigned long long>(kIdStoreWindowOpener));
        ResetPromoSuppressionState();
        return;
    }
    if (!trampoline->InstallByID(handle, kIdExtendBrowserWindow,
                                 reinterpret_cast<void*>(&ExtendBrowserWindowDetour),
                                 &g_promoExtendHook)) {
        if (trampoline->Uninstall != nullptr) trampoline->Uninstall(handle, &g_promoStoreOpenHook);
        enginefixes::Log(kLogLevel_Error,
                         "window: main-menu promo suppression hook (id %llu, extend_browser_window "
                         "handler) was refused - the Steam promo browser stays and the frontend "
                         "rebuild defers while it is open",
                         static_cast<unsigned long long>(kIdExtendBrowserWindow));
        ResetPromoSuppressionState();
        return;
    }
    g_promoExtendOriginal = ck2se::hook_original<ExtendBrowserWindowFn>(g_promoExtendHook);
    if (g_promoExtendOriginal == nullptr) {
        if (trampoline->Uninstall != nullptr) {
            trampoline->Uninstall(handle, &g_promoStoreOpenHook);
            trampoline->Uninstall(handle, &g_promoExtendHook);
        }
        enginefixes::Log(kLogLevel_Error,
                         "window: main-menu promo suppression hook (id %llu, extend_browser_window "
                         "handler) has no trampoline - the Steam promo browser stays and the "
                         "frontend rebuild defers while it is open",
                         static_cast<unsigned long long>(kIdExtendBrowserWindow));
        ResetPromoSuppressionState();
        return;
    }
    g_promoSuppressionArmed.store(true, std::memory_order_release);
    enginefixes::Log(kLogLevel_Info, "hooked: store window opener (id %llu) at %p, trampoline %p",
                     static_cast<unsigned long long>(kIdStoreWindowOpener),
                     g_promoStoreOpenHook.target, g_promoStoreOpenHook.trampoline);
    enginefixes::Log(kLogLevel_Info,
                     "hooked: extend_browser_window handler (id %llu) at %p, trampoline %p",
                     static_cast<unsigned long long>(kIdExtendBrowserWindow),
                     g_promoExtendHook.target, g_promoExtendHook.trampoline);
    enginefixes::Log(kLogLevel_Info,
                     "window: main-menu Steam promo browser (rtt_view) suppression armed - the "
                     "promo browser is never created and resizes rebuild the menu");
}

// Hides and kills rightClickMenu (frontend[0x7d]); the frontend teardown does
// not destroy it. The Steam promo rtt_view is suppressed or guarded and the
// stale menu_settings windows are cleaned after the build.
bool CleanupFrontendTopLevelWindows(void* view) {
    void* rightClickMenu = nullptr;
    if (!SafeReadPointer(view, kFrontendRightClickMenu, &rightClickMenu)) return false;
    if (rightClickMenu != nullptr) {
        if (!HideAndKillWindow(rightClickMenu) ||
            !SafeWritePointer(view, kFrontendRightClickMenu, nullptr)) {
            return false;
        }
    }
    return true;
}

// Kills the menu_settings (Options) top-level windows that the frontend build
// leaves behind. Every build constructs the menu_settings controller twice and
// overwrites controller-vector entry 3, so the first controller and the
// hidden menu_settings window it opened in its constructor are orphaned in the
// store registry while the teardown only destroys the controller still in the
// vector (one stale window per build, including the startup build). The live
// window comes from the rebuilt vector entry 3; the store registry vector is
// walked bounded and validated, and every registered window element that
// carries the same shared menu_settings definition, is not the live window and
// is not already dying is hidden and killed (the manager walk frees it).
// Returns false when the live controller/window, its definition or the
// registry is unreadable or a kill fails (fail closed).
bool CleanupStaleMenuSettingsWindowsForLive(void* liveWindow, void* store,
                                            std::uintptr_t imageBase, int* closedOut) {
    if (closedOut != nullptr) *closedOut = 0;
    if (liveWindow == nullptr || store == nullptr || imageBase == 0) return false;
    void* liveElementVtable = nullptr;
    if (!SafeReadPointer(static_cast<unsigned char*>(liveWindow) + kWindowElementOffset, 0,
                         &liveElementVtable) ||
        !enginefixes::IsWindowElementVtable(imageBase,
                                            reinterpret_cast<std::uintptr_t>(liveElementVtable))) {
        return false;
    }
    void* liveDefinition = nullptr;
    if (!SafeReadPointer(liveWindow, kWindowDefinition, &liveDefinition) ||
        liveDefinition == nullptr) {
        return false;
    }
    void* definitionVtable = nullptr;
    if (!SafeReadPointer(liveDefinition, 0, &definitionVtable) ||
        !enginefixes::IsWindowDefinitionVtable(imageBase,
                                               reinterpret_cast<std::uintptr_t>(definitionVtable))) {
        return false;
    }

    void* begin = nullptr;
    void* end = nullptr;
    if (!SafeReadPointer(store, kStoreRegistryBegin, &begin) ||
        !SafeReadPointer(store, kStoreRegistryEnd, &end)) {
        return false;
    }
    if (begin == nullptr) return end == nullptr;
    if (end == nullptr) return false;
    const auto beginAddress = reinterpret_cast<std::uintptr_t>(begin);
    const auto endAddress = reinterpret_cast<std::uintptr_t>(end);
    if (endAddress < beginAddress) return false;
    const std::uintptr_t span = endAddress - beginAddress;
    if ((span % sizeof(void*)) != 0) return false;
    const std::size_t count = static_cast<std::size_t>(span / sizeof(void*));
    if (count > kMaxStoreRegistryEntries) return false;

    void* stale[kMaxStaleMenuSettingsWindows] = {};
    int staleCount = 0;
    for (std::size_t i = 0; i < count; ++i) {
        void* element = nullptr;
        if (!SafeReadPointer(begin, i * sizeof(void*), &element)) return false;
        if (element == nullptr) continue;
        void* elementVtable = nullptr;
        if (!SafeReadPointer(element, 0, &elementVtable)) return false;
        if (!enginefixes::IsWindowElementVtable(imageBase,
                                                reinterpret_cast<std::uintptr_t>(elementVtable))) {
            continue;
        }
        const auto elementAddress = reinterpret_cast<std::uintptr_t>(element);
        if (elementAddress <= kWindowElementOffset) return false;
        void* window = reinterpret_cast<void*>(elementAddress - kWindowElementOffset);
        if (window == liveWindow) continue;
        unsigned char flags = 0;
        if (!SafeReadByte(element, kElementFlags, &flags)) return false;
        if (enginefixes::IsDyingElementFlag(flags)) continue;
        void* definition = nullptr;
        if (!SafeReadPointer(window, kWindowDefinition, &definition)) return false;
        if (definition != liveDefinition) continue;
        bool duplicate = false;
        for (int j = 0; j < staleCount; ++j) {
            if (stale[j] == window) duplicate = true;
        }
        if (duplicate) continue;
        if (staleCount >= kMaxStaleMenuSettingsWindows) return false;
        stale[staleCount++] = window;
    }
    int closed = 0;
    for (int i = 0; i < staleCount; ++i) {
        if (!HideAndKillWindow(stale[i])) return false;
        ++closed;
    }
    if (closedOut != nullptr) *closedOut = closed;
    return true;
}

bool CleanupStaleMenuSettingsWindows(void* view, void* store, std::uintptr_t imageBase,
                                     int* closedOut) {
    if (closedOut != nullptr) *closedOut = 0;
    if (view == nullptr || store == nullptr || imageBase == 0) return false;
    void* controllers = nullptr;
    if (!SafeReadPointer(view, kFrontendControllers, &controllers) || controllers == nullptr) {
        return false;
    }
    void* entry = nullptr;
    if (!SafeReadPointer(controllers, kMenuSettingsControllerEntry, &entry) || entry == nullptr) {
        return false;
    }
    const void* controller = enginefixes::MenuSettingsControllerBase(entry);
    if (controller == nullptr) return false;
    void* liveWindow = nullptr;
    if (!SafeReadPointer(controller, enginefixes::kMenuSettingsWindowOffset, &liveWindow) ||
        liveWindow == nullptr) {
        return false;
    }
    return CleanupStaleMenuSettingsWindowsForLive(liveWindow, store, imageBase, closedOut);
}

enum class WindowDefinitionCheck { Ok, Unreadable, Mismatch };

// Validates that a window's embedded element is the pinned windowType class
// and that its definition (window+0xc8) carries the pinned definition vtable.
WindowDefinitionCheck CheckWindowDefinition(void* window, std::uintptr_t imageBase,
                                            void** definitionOut) {
    if (definitionOut != nullptr) *definitionOut = nullptr;
    if (window == nullptr) return WindowDefinitionCheck::Unreadable;
    void* elementVtable = nullptr;
    if (!SafeReadPointer(static_cast<unsigned char*>(window) + kWindowElementOffset, 0,
                         &elementVtable)) {
        return WindowDefinitionCheck::Unreadable;
    }
    if (!enginefixes::IsRetiredWindowElementVtable(
            imageBase, reinterpret_cast<std::uintptr_t>(elementVtable))) {
        return WindowDefinitionCheck::Mismatch;
    }
    void* definition = nullptr;
    if (!SafeReadPointer(window, kWindowDefinition, &definition)) {
        return WindowDefinitionCheck::Unreadable;
    }
    if (definition == nullptr) return WindowDefinitionCheck::Mismatch;
    void* definitionVtable = nullptr;
    if (!SafeReadPointer(definition, 0, &definitionVtable)) {
        return WindowDefinitionCheck::Unreadable;
    }
    if (!enginefixes::IsRetiredWindowClass(imageBase,
                                           reinterpret_cast<std::uintptr_t>(elementVtable),
                                           reinterpret_cast<std::uintptr_t>(definitionVtable))) {
        return WindowDefinitionCheck::Mismatch;
    }
    if (definitionOut != nullptr) *definitionOut = definition;
    return WindowDefinitionCheck::Ok;
}

bool ReadStoreRegistrySpan(void* store, void** beginOut, void** endOut,
                           std::size_t* countOut) {
    if (beginOut != nullptr) *beginOut = nullptr;
    if (endOut != nullptr) *endOut = nullptr;
    if (countOut != nullptr) *countOut = 0;
    if (store == nullptr || beginOut == nullptr || endOut == nullptr || countOut == nullptr) {
        return false;
    }
    void* begin = nullptr;
    void* end = nullptr;
    if (!SafeReadPointer(store, kStoreRegistryBegin, &begin) ||
        !SafeReadPointer(store, kStoreRegistryEnd, &end)) {
        return false;
    }
    if (begin == nullptr) return end == nullptr;
    if (end == nullptr) return false;
    const auto beginAddress = reinterpret_cast<std::uintptr_t>(begin);
    const auto endAddress = reinterpret_cast<std::uintptr_t>(end);
    if (endAddress < beginAddress) return false;
    const std::uintptr_t span = endAddress - beginAddress;
    if ((span % sizeof(void*)) != 0) return false;
    const std::size_t count = static_cast<std::size_t>(span / sizeof(void*));
    if (count > kMaxStoreRegistryEntries) return false;
    *beginOut = begin;
    *endOut = end;
    *countOut = count;
    return true;
}

bool WindowPointerListed(void* const* windows, int count, void* window) {
    if (windows == nullptr || window == nullptr) return false;
    for (int i = 0; i < count; ++i) {
        if (windows[i] == window) return true;
    }
    return false;
}

// Records the alive registered window pointers that survive teardown (old
// generation). Dying entries are skipped; the manager walk frees them.
bool SnapshotRegistryWindows(void* store, std::uintptr_t imageBase, void** outWindows,
                             int maxWindows, int* countOut) {
    if (countOut != nullptr) *countOut = 0;
    if (store == nullptr || imageBase == 0 || outWindows == nullptr || maxWindows < 0 ||
        countOut == nullptr) {
        return false;
    }
    void* begin = nullptr;
    void* end = nullptr;
    std::size_t count = 0;
    if (!ReadStoreRegistrySpan(store, &begin, &end, &count)) return false;
    if (begin == nullptr) return true;
    int windows = 0;
    for (std::size_t i = 0; i < count; ++i) {
        void* element = nullptr;
        if (!SafeReadPointer(begin, i * sizeof(void*), &element)) return false;
        if (element == nullptr) continue;
        void* elementVtable = nullptr;
        if (!SafeReadPointer(element, 0, &elementVtable)) return false;
        if (!enginefixes::IsRetiredWindowElementVtable(
                imageBase, reinterpret_cast<std::uintptr_t>(elementVtable))) {
            continue;
        }
        unsigned char flags = 0;
        if (!SafeReadByte(element, kElementFlags, &flags)) return false;
        if (enginefixes::IsDyingElementFlag(flags)) continue;
        const auto elementAddress = reinterpret_cast<std::uintptr_t>(element);
        if (elementAddress <= kWindowElementOffset) return false;
        void* window = reinterpret_cast<void*>(elementAddress - kWindowElementOffset);
        if (WindowPointerListed(outWindows, windows, window)) continue;
        if (windows >= maxWindows) return false;
        outWindows[windows++] = window;
    }
    *countOut = windows;
    return true;
}

// Marks candidates that are reachable as a subwindow of another candidate; the
// engine window kill walks +0x780 and kills its subwindows recursively, so
// only the outermost old-generation windows may be killed directly.
bool MarkCandidateDescendants(void* root, void* const* candidates, int candidateCount,
                              bool* nonRoot) {
    if (root == nullptr || candidates == nullptr || candidateCount < 0 || nonRoot == nullptr) {
        return false;
    }
    const std::size_t maxNodes = enginefixes::kMaxRetiredWindowTreeNodes;
    void* stack[enginefixes::kMaxRetiredWindowTreeNodes] = {};
    void* visited[enginefixes::kMaxRetiredWindowTreeNodes] = {};
    int top = 0;
    int visitedCount = 0;
    stack[top++] = root;
    while (top > 0) {
        void* window = stack[--top];
        bool seen = false;
        for (int i = 0; i < visitedCount; ++i) {
            if (visited[i] == window) {
                seen = true;
                break;
            }
        }
        if (seen) continue;
        if (static_cast<std::size_t>(visitedCount) >= maxNodes) return false;
        visited[visitedCount++] = window;
        void* begin = nullptr;
        void* end = nullptr;
        if (!SafeReadPointer(window, kWindowSubwindowsBegin, &begin) ||
            !SafeReadPointer(window, kWindowSubwindowsEnd, &end)) {
            return false;
        }
        if (begin == nullptr) {
            if (end != nullptr) return false;
            continue;
        }
        if (end == nullptr) return false;
        const auto beginAddress = reinterpret_cast<std::uintptr_t>(begin);
        const auto endAddress = reinterpret_cast<std::uintptr_t>(end);
        if (endAddress < beginAddress) return false;
        const std::uintptr_t span = endAddress - beginAddress;
        if ((span % kWindowSubwindowEntrySize) != 0) return false;
        const std::size_t childCount = static_cast<std::size_t>(span / kWindowSubwindowEntrySize);
        if (!enginefixes::IsValidRetiredWindowTreeCount(childCount)) return false;
        for (std::size_t i = 0; i < childCount; ++i) {
            void* child = nullptr;
            if (!SafeReadPointer(begin,
                                 i * kWindowSubwindowEntrySize + kWindowSubwindowChild,
                                 &child)) {
                return false;
            }
            if (child == nullptr) continue;
            for (int c = 0; c < candidateCount; ++c) {
                if (candidates[c] == child) nonRoot[c] = true;
            }
            if (static_cast<std::size_t>(top) >= maxNodes) return false;
            stack[top++] = child;
        }
    }
    return true;
}

// Retires old-generation windows that were reopened fresh during the rebuild:
// an old window is killed only when it was alive before leave, is still alive
// and registered after enter, and its shared definition pointer matches a
// fresh alive window registered after leave. Returns false when the registry,
// a definition or a subwindow vector is unreadable or a kill fails.
bool RetireOldGenerationWindows(void* store, std::uintptr_t imageBase,
                                void* const* oldWindows, int oldCount, int* retiredOut) {
    if (retiredOut != nullptr) *retiredOut = 0;
    if (store == nullptr || imageBase == 0 || oldCount < 0 ||
        (oldCount > 0 && oldWindows == nullptr)) {
        return false;
    }
    void* begin = nullptr;
    void* end = nullptr;
    std::size_t count = 0;
    if (!ReadStoreRegistrySpan(store, &begin, &end, &count)) return false;
    if (begin == nullptr) return true;
    const int maxWindows = static_cast<int>(enginefixes::kMaxRetiredWindows);

    void* freshDefinitions[enginefixes::kMaxRetiredWindows] = {};
    int freshDefinitionCount = 0;
    for (std::size_t i = 0; i < count; ++i) {
        void* element = nullptr;
        if (!SafeReadPointer(begin, i * sizeof(void*), &element)) return false;
        if (element == nullptr) continue;
        void* elementVtable = nullptr;
        if (!SafeReadPointer(element, 0, &elementVtable)) return false;
        if (!enginefixes::IsRetiredWindowElementVtable(
                imageBase, reinterpret_cast<std::uintptr_t>(elementVtable))) {
            continue;
        }
        const auto elementAddress = reinterpret_cast<std::uintptr_t>(element);
        if (elementAddress <= kWindowElementOffset) return false;
        void* window = reinterpret_cast<void*>(elementAddress - kWindowElementOffset);
        if (WindowPointerListed(oldWindows, oldCount, window)) continue;
        unsigned char flags = 0;
        if (!SafeReadByte(element, kElementFlags, &flags)) return false;
        if (enginefixes::IsDyingElementFlag(flags)) continue;
        void* definition = nullptr;
        const WindowDefinitionCheck check = CheckWindowDefinition(window, imageBase, &definition);
        if (check == WindowDefinitionCheck::Unreadable) return false;
        if (check != WindowDefinitionCheck::Ok) continue;
        if (WindowPointerListed(freshDefinitions, freshDefinitionCount, definition)) continue;
        if (freshDefinitionCount >= maxWindows) return false;
        freshDefinitions[freshDefinitionCount++] = definition;
    }
    if (freshDefinitionCount == 0) return true;

    void* candidates[enginefixes::kMaxRetiredWindows] = {};
    int candidateCount = 0;
    for (std::size_t i = 0; i < count; ++i) {
        void* element = nullptr;
        if (!SafeReadPointer(begin, i * sizeof(void*), &element)) return false;
        if (element == nullptr) continue;
        void* elementVtable = nullptr;
        if (!SafeReadPointer(element, 0, &elementVtable)) return false;
        if (!enginefixes::IsRetiredWindowElementVtable(
                imageBase, reinterpret_cast<std::uintptr_t>(elementVtable))) {
            continue;
        }
        const auto elementAddress = reinterpret_cast<std::uintptr_t>(element);
        if (elementAddress <= kWindowElementOffset) return false;
        void* window = reinterpret_cast<void*>(elementAddress - kWindowElementOffset);
        if (!WindowPointerListed(oldWindows, oldCount, window)) continue;
        unsigned char flags = 0;
        if (!SafeReadByte(element, kElementFlags, &flags)) return false;
        if (enginefixes::IsDyingElementFlag(flags)) continue;
        if (WindowPointerListed(candidates, candidateCount, window)) continue;
        void* definition = nullptr;
        const WindowDefinitionCheck check = CheckWindowDefinition(window, imageBase, &definition);
        if (check == WindowDefinitionCheck::Unreadable) return false;
        if (check != WindowDefinitionCheck::Ok) continue;
        if (!WindowPointerListed(freshDefinitions, freshDefinitionCount, definition)) continue;
        if (candidateCount >= maxWindows) return false;
        candidates[candidateCount++] = window;
    }
    if (candidateCount == 0) return true;

    bool nonRoot[enginefixes::kMaxRetiredWindows] = {};
    for (int i = 0; i < candidateCount; ++i) {
        if (!MarkCandidateDescendants(candidates[i], candidates, candidateCount, nonRoot)) {
            return false;
        }
    }
    int retired = 0;
    for (int i = 0; i < candidateCount; ++i) {
        if (nonRoot[i]) continue;
        if (!HideAndKillWindow(candidates[i])) return false;
        ++retired;
    }
    if (retiredOut != nullptr) *retiredOut = retired;
    return true;
}

// Verifies the pinned in-game idler vtable slots (+0x20 enter, +0x28 leave)
// and the HUD builder subobject vtable before any live HUD rebuild call.
bool VerifyPinnedIdlerVtable(std::uintptr_t imageBase) {
    if (imageBase == 0 || g_idlerEnter == nullptr || g_idlerLeave == nullptr) return false;
    if (g_idlerEnter != reinterpret_cast<void*>(imageBase + kIdlerEnterRva) ||
        g_idlerLeave != reinterpret_cast<void*>(imageBase + kIdlerLeaveRva)) {
        return false;
    }
    void* enterSlot = nullptr;
    void* leaveSlot = nullptr;
    __try {
        const auto* vtable = reinterpret_cast<const unsigned char*>(imageBase + kIdlerVtableRva);
        enterSlot = *reinterpret_cast<void* const*>(vtable + kIdlerEnterSlot);
        leaveSlot = *reinterpret_cast<void* const*>(vtable + kIdlerLeaveSlot);
        const auto* subobjectVtable =
            reinterpret_cast<const unsigned char*>(imageBase + kIdlerGuiSubobjectVtableRva);
        void* builder = *reinterpret_cast<void* const*>(subobjectVtable);
        if (builder != reinterpret_cast<void*>(imageBase + kIdlerHudBuilderRva)) return false;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return enterSlot == g_idlerEnter && leaveSlot == g_idlerLeave;
}

// The succession dialog view at idler+0x6728 is allocated for the session but
// only listed when drawn; read its guiWindow visible bit (window element +0x5d
// bit 0x04). Returns false when the view's shape is unreadable (fail closed).
bool SuccessionDialogVisible(void* view, std::uintptr_t imageBase, bool* visible) {
    if (visible != nullptr) *visible = false;
    if (view == nullptr) return true;
    void* vtable = nullptr;
    if (!SafeReadPointer(view, 0, &vtable) || vtable == nullptr) return false;
    if (vtable != reinterpret_cast<void*>(imageBase + kIdlerSuccessionViewVtableRva)) {
        return true;
    }
    void* guiWindow = nullptr;
    if (!SafeReadPointer(view, kSuccessionViewGuiWindow, &guiWindow) || guiWindow == nullptr) {
        return true;
    }
    unsigned char flags = 0;
    if (!SafeReadByte(guiWindow, kGuiWindowElementVisible, &flags)) return false;
    if (visible != nullptr) *visible = (flags & kElementVisibleBit) != 0;
    return true;
}

// In-game HUD rebuild while the world/session stays alive: the game's HUD
// builder (FUN_14068a440, idler HUD subobject slot 0) is created with the
// idler constructor, and leave frees constructor-owned objects (the menu banner
// handle at idler+0x6620 and the far object at idler+0x2600) that enter reads
// again. Those two fields are temporarily hidden from leave and restored
// afterwards; the controller vector is emptied after leave (its entries were
// freed) so enter's builder does not free them twice; the killed root pointer
// and freed controller slots are zeroed before enter. Event windows and the
// succession dialog gate the rebuild (fail closed).
RebuildOutcome RebuildInGame(void* view, const enginefixes::ResizeLayout& layout) {
    RebuildOutcome outcome;
    if (!g_windowRebuild) {
        outcome.status = RebuildStatus::Off;
        return outcome;
    }
    if (!g_rebuildIdsResolved || g_idlerEnter == nullptr || g_idlerLeave == nullptr ||
        g_rebuildDisabled) {
        outcome.status = RebuildStatus::Disabled;
        return outcome;
    }
    const std::uintptr_t imageBase =
        reinterpret_cast<std::uintptr_t>(GetModuleHandleA(nullptr));
    if (!VerifyPinnedIdlerVtable(imageBase)) {
        enginefixes::Log(kLogLevel_Error,
                         "window: in-game HUD rebuild refused - idler vtable mismatch");
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::Refused;
        return outcome;
    }
    void* store = nullptr;
    void* app = nullptr;
    void* mapView = nullptr;
    void* root = nullptr;
    if (!SafeReadPointer(view, kFrontendStore, &store) || store == nullptr ||
        !SafeReadPointer(view, kFrontendApp, &app) || app == nullptr ||
        !SafeReadPointer(view, kIdlerView, &mapView) || mapView == nullptr ||
        !SafeReadPointer(view, kIdlerRoot, &root) || root == nullptr) {
        enginefixes::Log(kLogLevel_Error,
                         "window: in-game HUD rebuild refused - precondition mismatch "
                         "(store, app, map view or root is null)");
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::Refused;
        return outcome;
    }
    unsigned char singlePlayer = 1;
    int eventWaitCount = 0;
    void* successionView = nullptr;
    if (!SafeReadByte(view, kIdlerSinglePlayer, &singlePlayer) ||
        !SafeReadInt32(view, kIdlerEventWaitCount, &eventWaitCount) ||
        !SafeReadPointer(view, kIdlerSuccessionView, &successionView)) {
        enginefixes::Log(kLogLevel_Error,
                         "window: in-game HUD rebuild refused - HUD state is unreadable");
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::Refused;
        return outcome;
    }
    if (singlePlayer != 0) {
        enginefixes::Log(kLogLevel_Info,
                         "window: in-game HUD rebuild deferred - multiplayer session");
        outcome.status = RebuildStatus::InGameDeferred;
        return outcome;
    }
    bool successionVisible = false;
    if (!SuccessionDialogVisible(successionView, imageBase, &successionVisible)) {
        enginefixes::Log(kLogLevel_Error,
                         "window: in-game HUD rebuild refused - succession dialog state is "
                         "unreadable");
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::Refused;
        return outcome;
    }
    if (eventWaitCount != 0 || successionVisible) {
        enginefixes::Log(kLogLevel_Info,
                         "window: in-game HUD rebuild deferred - event window or dialog is open");
        outcome.status = RebuildStatus::Deferred;
        return outcome;
    }

    // The fullscreen window definitions cache the logical screen size at +0xd8;
    // the HUD builder reads it when it reopens the HUD windows and again
    // whenever a dialog (Laws, event window, ...) is opened after the rebuild.
    // Refresh the embedded window context, the instantiated tree and then
    // every fullscreen window definition in the store's named definition tree.
    void* rootDefinition = nullptr;
    void* definitionVtable = nullptr;
    const std::uintptr_t windowDefinitionVtable = imageBase + enginefixes::kWindowDefinitionVtableRva;
    if (!SafeReadPointer(root, kWindowDefinition, &rootDefinition) || rootDefinition == nullptr ||
        !SafeReadPointer(rootDefinition, 0, &definitionVtable) ||
        definitionVtable != reinterpret_cast<void*>(windowDefinitionVtable)) {
        enginefixes::Log(kLogLevel_Error,
                         "window: in-game HUD rebuild refused - window definition layout "
                         "mismatch");
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::Refused;
        return outcome;
    }
    void* graphics = nullptr;
    if (!SafeReadPointer(view, kIdlerGraphics, &graphics) || graphics == nullptr) {
        enginefixes::Log(kLogLevel_Error,
                         "window: in-game HUD rebuild refused - Graphics pointer is null");
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::Refused;
        return outcome;
    }
    const int logicalPair[2] = {layout.logicalWidth, layout.logicalHeight};
    if (!WriteBytes(view, kIdlerWindowContext + kWindowContextLogical, logicalPair,
                    sizeof(logicalPair))) {
        enginefixes::Log(kLogLevel_Error,
                         "window: in-game HUD rebuild failed at teardown - logical layout "
                         "cache is unwritable");
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::FailedTeardown;
        return outcome;
    }
    if (!RefreshFontLogicalCaches(graphics, imageBase, layout.logicalWidth,
                                  layout.logicalHeight)) {
        enginefixes::Log(kLogLevel_Error,
                         "window: in-game HUD rebuild refused - font layout cache is "
                         "unreadable");
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::Refused;
        return outcome;
    }
    DefinitionWalk definitionWalk;
    UpdateDefinitionTree(root, 0, layout.logicalWidth, layout.logicalHeight, &definitionWalk);
    if (!UpdateDefinitionMap(store, windowDefinitionVtable, layout.logicalWidth,
                             layout.logicalHeight)) {
        enginefixes::Log(kLogLevel_Error,
                         "window: in-game HUD rebuild refused - window definition map is "
                         "unreadable");
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::Refused;
        return outcome;
    }

    // Leave frees the outliner controller without killing its top-level
    // windows, and enter replaces the multi-unit panel, dragged window and
    // diplomacy-icon window pointers without killing the old windows. Kill
    // those old copies before leave recreates them so a resize does not leave
    // duplicate or stale-layout windows behind. The controller windows are
    // read while their owner is still alive.
    void* outliner = nullptr;
    if (!SafeReadPointer(view, kIdlerOutliner, &outliner)) {
        enginefixes::Log(kLogLevel_Error,
                         "window: in-game HUD rebuild refused - outliner state is unreadable");
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::Refused;
        return outcome;
    }
    if (outliner != nullptr) {
        void* outlinerWindow = nullptr;
        void* outlinerConfig = nullptr;
        if (!SafeReadPointer(outliner, kOutlinerWindow, &outlinerWindow) ||
            !SafeReadPointer(outliner, kOutlinerConfigWindow, &outlinerConfig)) {
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild refused - outliner windows are "
                             "unreadable");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::Refused;
            return outcome;
        }
        if (!HideAndKillWindow(outlinerWindow) || !HideAndKillWindow(outlinerConfig)) {
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild failed at teardown - outliner "
                             "window could not be closed");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::FailedTeardown;
            return outcome;
        }
    }
    const std::size_t ownedWindowOffsets[] = {kIdlerMultiUnitPanel, kIdlerDraggedWindow,
                                               kIdlerDiplomacyIcons};
    for (const std::size_t offset : ownedWindowOffsets) {
        void* window = nullptr;
        if (!SafeReadPointer(view, offset, &window)) {
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild refused - owned window state is "
                             "unreadable");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::Refused;
            return outcome;
        }
        if (window != nullptr && !HideAndKillWindow(window)) {
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild failed at teardown - HUD window "
                             "could not be closed");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::FailedTeardown;
            return outcome;
        }
    }

    // The war icon box controller opens the waricon_box window in its
    // constructor and the per-tick refresh embeds one waricon window per war
    // (the green warscore text) in that box, plus an open war overview window
    // per entry when the player opened it. Leave does not destroy the
    // controller or kill its windows and enter overwrites the controller
    // pointer, so without this cleanup every rebuild leaves the old war score
    // label behind at the old logical layout and an open war overview window
    // at the old layout. Kill the open war overview windows first, then the
    // box window (which owns the embedded waricon handles; the engine's own
    // controller destructor frees the overviews and kills the same box
    // window), and clear the idler field so the per-tick refresh stays off the
    // stale controller.
    void* warIcons = nullptr;
    if (!SafeReadPointer(view, kIdlerWarIcons, &warIcons)) {
        enginefixes::Log(kLogLevel_Error,
                         "window: in-game HUD rebuild refused - war icon state is unreadable");
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::Refused;
        return outcome;
    }
    if (warIcons != nullptr) {
        void* warVtable = nullptr;
        if (!SafeReadPointer(warIcons, 0, &warVtable)) {
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild refused - war icon state is unreadable");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::Refused;
            return outcome;
        }
        if (!enginefixes::IsWarIconBoxVtable(imageBase,
                                             reinterpret_cast<std::uintptr_t>(warVtable))) {
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild refused - war icon controller layout "
                             "mismatch");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::Refused;
            return outcome;
        }
        void* entriesBegin = nullptr;
        void* entriesEnd = nullptr;
        if (!SafeReadPointer(warIcons, kWarIconEntryBegin, &entriesBegin) ||
            !SafeReadPointer(warIcons, kWarIconEntryEnd, &entriesEnd) ||
            (entriesBegin == nullptr && entriesEnd != nullptr)) {
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild refused - war icon entries are "
                             "unreadable");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::Refused;
            return outcome;
        }
        if (entriesBegin != nullptr) {
            if (entriesEnd == nullptr) {
                enginefixes::Log(kLogLevel_Error,
                                 "window: in-game HUD rebuild refused - war icon entries are "
                                 "unreadable");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::Refused;
                return outcome;
            }
            const auto beginAddress = reinterpret_cast<std::uintptr_t>(entriesBegin);
            const auto endAddress = reinterpret_cast<std::uintptr_t>(entriesEnd);
            const std::uintptr_t span = endAddress >= beginAddress ? endAddress - beginAddress : 0;
            if (endAddress < beginAddress || (span % kWarIconEntrySize) != 0 ||
                span / kWarIconEntrySize > kMaxWarIconEntries) {
                enginefixes::Log(kLogLevel_Error,
                                 "window: in-game HUD rebuild refused - war icon entries are "
                                 "unreadable");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::Refused;
                return outcome;
            }
            const std::size_t entryCount = static_cast<std::size_t>(span / kWarIconEntrySize);
            for (std::size_t i = 0; i < entryCount; ++i) {
                void* overview = nullptr;
                if (!SafeReadPointer(entriesBegin, i * kWarIconEntrySize + kWarIconEntryOverview,
                                     &overview)) {
                    enginefixes::Log(kLogLevel_Error,
                                     "window: in-game HUD rebuild refused - war icon entries are "
                                     "unreadable");
                    g_rebuildDisabled = true;
                    outcome.status = RebuildStatus::Refused;
                    return outcome;
                }
                if (overview == nullptr) continue;
                void* overviewVtable = nullptr;
                if (!SafeReadPointer(overview, 0, &overviewVtable)) {
                    enginefixes::Log(kLogLevel_Error,
                                     "window: in-game HUD rebuild refused - war overview "
                                     "controller state is unreadable");
                    g_rebuildDisabled = true;
                    outcome.status = RebuildStatus::Refused;
                    return outcome;
                }
                if (!enginefixes::IsWarOverviewVtable(
                        imageBase, reinterpret_cast<std::uintptr_t>(overviewVtable))) {
                    enginefixes::Log(kLogLevel_Error,
                                     "window: in-game HUD rebuild refused - war overview "
                                     "controller layout mismatch");
                    g_rebuildDisabled = true;
                    outcome.status = RebuildStatus::Refused;
                    return outcome;
                }
                void* overviewWindow = nullptr;
                if (!SafeReadPointer(overview, enginefixes::kWarOverviewWindowOffset,
                                     &overviewWindow)) {
                    enginefixes::Log(kLogLevel_Error,
                                     "window: in-game HUD rebuild refused - war overview "
                                     "controller state is unreadable");
                    g_rebuildDisabled = true;
                    outcome.status = RebuildStatus::Refused;
                    return outcome;
                }
                if (overviewWindow != nullptr && !HideAndKillWindow(overviewWindow)) {
                    enginefixes::Log(kLogLevel_Error,
                                     "window: in-game HUD rebuild failed at teardown - war "
                                     "overview window could not be closed");
                    g_rebuildDisabled = true;
                    outcome.status = RebuildStatus::FailedTeardown;
                    return outcome;
                }
            }
        }
        void* warBoxWindow = nullptr;
        if (!SafeReadPointer(warIcons, enginefixes::kWarIconBoxWindowOffset, &warBoxWindow)) {
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild refused - war icon state is unreadable");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::Refused;
            return outcome;
        }
        if (warBoxWindow != nullptr && !HideAndKillWindow(warBoxWindow)) {
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild failed at teardown - war icon window "
                             "could not be closed");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::FailedTeardown;
            return outcome;
        }
        if (!SafeWritePointer(view, kIdlerWarIcons, nullptr)) {
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild failed at teardown - war icon state "
                             "could not be cleared");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::FailedTeardown;
            return outcome;
        }
    }

    // The alert icon controller at idler+0x6708 is constructed with the idler
    // and survives leave/enter; its open alerticon_window entries keep draw
    // objects built at the old render/logical size, so their per-frame tick
    // leaves them at the pre-resize anchor. Hide and kill the open alerticon
    // windows, validate each window's element class, clear the entry pointers
    // and reset the active count so the next tick reopens the active alerts
    // with windows built at the rebuilt layout.
    void* alerts = nullptr;
    if (!SafeReadPointer(view, kIdlerAlerts, &alerts)) {
        enginefixes::Log(kLogLevel_Error,
                         "window: in-game HUD rebuild refused - alert icon state is unreadable");
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::Refused;
        return outcome;
    }
    if (alerts != nullptr) {
        int alertCount = 0;
        int alertStep = 0;
        if (!SafeReadInt32(alerts, enginefixes::kAlertControllerCountOffset, &alertCount) ||
            !SafeReadInt32(alerts, enginefixes::kAlertControllerStepOffset, &alertStep)) {
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild refused - alert icon state is unreadable");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::Refused;
            return outcome;
        }
        if (!enginefixes::IsValidAlertCount(alertCount) || alertStep <= 0) {
            enginefixes::Log(
                kLogLevel_Error,
                "window: in-game HUD rebuild refused - alert icon controller layout mismatch");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::Refused;
            return outcome;
        }
        for (std::size_t i = 0; i < enginefixes::kAlertEntryCount; ++i) {
            const std::size_t windowOffset = enginefixes::AlertEntryWindowOffset(i);
            void* alertWindow = nullptr;
            if (!SafeReadPointer(alerts, windowOffset, &alertWindow)) {
                enginefixes::Log(
                    kLogLevel_Error,
                    "window: in-game HUD rebuild refused - alert icon state is unreadable");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::Refused;
                return outcome;
            }
            if (alertWindow == nullptr) continue;
            void* elementVtable = nullptr;
            if (!SafeReadPointer(static_cast<unsigned char*>(alertWindow) + kWindowElementOffset,
                                 0, &elementVtable)) {
                enginefixes::Log(
                    kLogLevel_Error,
                    "window: in-game HUD rebuild refused - alert icon state is unreadable");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::Refused;
                return outcome;
            }
            if (!enginefixes::IsWindowElementVtable(
                    imageBase, reinterpret_cast<std::uintptr_t>(elementVtable))) {
                enginefixes::Log(
                    kLogLevel_Error,
                    "window: in-game HUD rebuild refused - alert icon window layout mismatch");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::Refused;
                return outcome;
            }
            if (!HideAndKillWindow(alertWindow)) {
                enginefixes::Log(
                    kLogLevel_Error,
                    "window: in-game HUD rebuild failed at teardown - alert icon window could "
                    "not be closed");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::FailedTeardown;
                return outcome;
            }
            if (!SafeWritePointer(alerts, windowOffset, nullptr)) {
                enginefixes::Log(
                    kLogLevel_Error,
                    "window: in-game HUD rebuild failed at teardown - alert icon state could not "
                    "be cleared");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::FailedTeardown;
                return outcome;
            }
        }
        const int noAlerts = 0;
        if (!WriteBytes(alerts, enginefixes::kAlertControllerCountOffset, &noAlerts,
                        sizeof(noAlerts))) {
            enginefixes::Log(
                kLogLevel_Error,
                "window: in-game HUD rebuild failed at teardown - alert icon state could not be "
                "cleared");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::FailedTeardown;
            return outcome;
        }
    }

    // The map icon renderer (FUN_14093f070) opens map icon windows lazily
    // through the store opener and keeps one handle in each of the nine
    // category cells of DAT_140ff3550: the six unit_mapicon cells at
    // element+0x438, +0x440, +0x450, +0x458, +0x460 and +0x498, the
    // combat_mapicon cell +0x448 (FUN_1409499c0), the combat_incoming_icon
    // cell +0x4a8 and the trade_center_icon cell +0x4b0 (both via
    // FUN_140945420). Those windows survive leave/enter; each window draw
    // object (window+0x870) caches the render size at +0x148/+0x14a from open
    // time, so the per-frame position update adds the live render half size
    // but the draw subtracts the old one. Hide and kill the open map icon
    // windows and clear their element cells so the next render reopens them
    // with draw objects built at the new size.
    void* mapContext = nullptr;
    if (!SafeReadPointer(app, kAppMapContext, &mapContext)) {
        enginefixes::Log(kLogLevel_Error,
                         "window: in-game HUD rebuild refused - map icon state is unreadable");
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::Refused;
        return outcome;
    }
    if (mapContext != nullptr) {
        void* mapVtable = nullptr;
        if (!SafeReadPointer(mapContext, 0, &mapVtable)) {
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild refused - map icon state is unreadable");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::Refused;
            return outcome;
        }
        if (!enginefixes::IsMapIconContextVtable(
                imageBase, reinterpret_cast<std::uintptr_t>(mapVtable))) {
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild refused - map icon context layout "
                             "mismatch");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::Refused;
            return outcome;
        }
        void* elementsBegin = nullptr;
        void* elementsEnd = nullptr;
        if (!SafeReadPointer(mapContext, enginefixes::kMapIconContextVectorBegin, &elementsBegin) ||
            !SafeReadPointer(mapContext, enginefixes::kMapIconContextVectorEnd, &elementsEnd) ||
            (elementsBegin == nullptr) != (elementsEnd == nullptr)) {
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild refused - map icon state is unreadable");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::Refused;
            return outcome;
        }
        if (elementsBegin != nullptr) {
            const auto beginAddress = reinterpret_cast<std::uintptr_t>(elementsBegin);
            const auto endAddress = reinterpret_cast<std::uintptr_t>(elementsEnd);
            const std::uintptr_t span = endAddress >= beginAddress ? endAddress - beginAddress : 0;
            if (endAddress < beginAddress || (span % sizeof(void*)) != 0 ||
                span / sizeof(void*) > enginefixes::kMaxMapIconElements) {
                enginefixes::Log(kLogLevel_Error,
                                 "window: in-game HUD rebuild refused - map icon state is "
                                 "unreadable");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::Refused;
                return outcome;
            }
            const std::size_t elementCount = static_cast<std::size_t>(span / sizeof(void*));
            for (std::size_t i = 0; i < elementCount; ++i) {
                void* mapElement = nullptr;
                if (!SafeReadPointer(elementsBegin, i * sizeof(void*), &mapElement)) {
                    enginefixes::Log(
                        kLogLevel_Error,
                        "window: in-game HUD rebuild refused - map icon state is unreadable");
                    g_rebuildDisabled = true;
                    outcome.status = RebuildStatus::Refused;
                    return outcome;
                }
                if (mapElement == nullptr) continue;
                for (std::size_t cell = 0; cell < enginefixes::kMapIconCellCount; ++cell) {
                    const std::size_t cellOffset = enginefixes::MapIconCellOffset(cell);
                    void* counterWindow = nullptr;
                    if (!SafeReadPointer(mapElement, cellOffset, &counterWindow)) {
                        enginefixes::Log(
                            kLogLevel_Error,
                            "window: in-game HUD rebuild refused - map icon state is unreadable");
                        g_rebuildDisabled = true;
                        outcome.status = RebuildStatus::Refused;
                        return outcome;
                    }
                    if (counterWindow == nullptr) continue;
                    void* elementVtable = nullptr;
                    if (!SafeReadPointer(
                            static_cast<unsigned char*>(counterWindow) + kWindowElementOffset, 0,
                            &elementVtable)) {
                        enginefixes::Log(
                            kLogLevel_Error,
                            "window: in-game HUD rebuild refused - map icon state is unreadable");
                        g_rebuildDisabled = true;
                        outcome.status = RebuildStatus::Refused;
                        return outcome;
                    }
                    if (!enginefixes::IsWindowElementVtable(
                            imageBase, reinterpret_cast<std::uintptr_t>(elementVtable))) {
                        enginefixes::Log(
                            kLogLevel_Error,
                            "window: in-game HUD rebuild refused - map icon window layout "
                            "mismatch");
                        g_rebuildDisabled = true;
                        outcome.status = RebuildStatus::Refused;
                        return outcome;
                    }
                    if (!HideAndKillWindow(counterWindow)) {
                        enginefixes::Log(
                            kLogLevel_Error,
                            "window: in-game HUD rebuild failed at teardown - map icon window "
                            "could not be closed");
                        g_rebuildDisabled = true;
                        outcome.status = RebuildStatus::FailedTeardown;
                        return outcome;
                    }
                    if (!SafeWritePointer(mapElement, cellOffset, nullptr)) {
                        enginefixes::Log(
                            kLogLevel_Error,
                            "window: in-game HUD rebuild failed at teardown - map icon state "
                            "could not be cleared");
                        g_rebuildDisabled = true;
                        outcome.status = RebuildStatus::FailedTeardown;
                        return outcome;
                    }
                }
            }
        }
    }

    // The unit-panel tick lazily creates the combat controller at idler+0x53f8
    // and its two flank sub-controllers (+0x278/+0x280); each flank controller
    // opens a top-level flank_designer_window into flank controller+0x38. Leave
    // never kills the old controller or its windows and enter zeroes
    // idler+0x53f8, so an open formation menu survives the resize with draw
    // objects that cached the old render/logical size. Validate the
    // controllers, hide and kill each open flank_designer_window, and clear the
    // window and sub-controller handles so the next open builds a fresh window
    // at the rebuilt layout.
    void* combatController = nullptr;
    if (!SafeReadPointer(view, kIdlerCombatController, &combatController)) {
        enginefixes::Log(kLogLevel_Error,
                         "window: in-game HUD rebuild refused - combat controller state is "
                         "unreadable");
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::Refused;
        return outcome;
    }
    if (combatController != nullptr) {
        void* combatVtable = nullptr;
        if (!SafeReadPointer(combatController, 0, &combatVtable)) {
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild refused - combat controller state is "
                             "unreadable");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::Refused;
            return outcome;
        }
        if (!enginefixes::IsCombatControllerVtable(
                imageBase, reinterpret_cast<std::uintptr_t>(combatVtable))) {
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild refused - combat controller layout "
                             "mismatch");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::Refused;
            return outcome;
        }
        for (std::size_t i = 0; i < enginefixes::kCombatFlankCount; ++i) {
            const std::size_t flankOffset = enginefixes::CombatFlankOffset(i);
            void* flankController = nullptr;
            if (!SafeReadPointer(combatController, flankOffset, &flankController)) {
                enginefixes::Log(
                    kLogLevel_Error,
                    "window: in-game HUD rebuild refused - flank controller state is unreadable");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::Refused;
                return outcome;
            }
            if (flankController != nullptr) {
                void* flankVtable = nullptr;
                if (!SafeReadPointer(flankController, 0, &flankVtable)) {
                    enginefixes::Log(
                        kLogLevel_Error,
                        "window: in-game HUD rebuild refused - flank controller state is "
                        "unreadable");
                    g_rebuildDisabled = true;
                    outcome.status = RebuildStatus::Refused;
                    return outcome;
                }
                if (!enginefixes::IsFlankControllerVtable(
                        imageBase, reinterpret_cast<std::uintptr_t>(flankVtable))) {
                    enginefixes::Log(kLogLevel_Error,
                                     "window: in-game HUD rebuild refused - flank controller "
                                     "layout mismatch");
                    g_rebuildDisabled = true;
                    outcome.status = RebuildStatus::Refused;
                    return outcome;
                }
                void* flankWindow = nullptr;
                if (!SafeReadPointer(flankController, enginefixes::kFlankWindowOffset,
                                     &flankWindow)) {
                    enginefixes::Log(
                        kLogLevel_Error,
                        "window: in-game HUD rebuild refused - flank designer window state is "
                        "unreadable");
                    g_rebuildDisabled = true;
                    outcome.status = RebuildStatus::Refused;
                    return outcome;
                }
                if (flankWindow != nullptr) {
                    void* elementVtable = nullptr;
                    if (!SafeReadPointer(
                            static_cast<unsigned char*>(flankWindow) + kWindowElementOffset, 0,
                            &elementVtable)) {
                        enginefixes::Log(
                            kLogLevel_Error,
                            "window: in-game HUD rebuild refused - flank designer window state "
                            "is unreadable");
                        g_rebuildDisabled = true;
                        outcome.status = RebuildStatus::Refused;
                        return outcome;
                    }
                    if (!enginefixes::IsWindowElementVtable(
                            imageBase, reinterpret_cast<std::uintptr_t>(elementVtable))) {
                        enginefixes::Log(kLogLevel_Error,
                                         "window: in-game HUD rebuild refused - flank designer "
                                         "window layout mismatch");
                        g_rebuildDisabled = true;
                        outcome.status = RebuildStatus::Refused;
                        return outcome;
                    }
                    if (!HideAndKillWindow(flankWindow)) {
                        enginefixes::Log(
                            kLogLevel_Error,
                            "window: in-game HUD rebuild failed at teardown - flank designer "
                            "window could not be closed");
                        g_rebuildDisabled = true;
                        outcome.status = RebuildStatus::FailedTeardown;
                        return outcome;
                    }
                    if (!SafeWritePointer(flankController, enginefixes::kFlankWindowOffset,
                                          nullptr)) {
                        enginefixes::Log(
                            kLogLevel_Error,
                            "window: in-game HUD rebuild failed at teardown - flank controller "
                            "state could not be cleared");
                        g_rebuildDisabled = true;
                        outcome.status = RebuildStatus::FailedTeardown;
                        return outcome;
                    }
                }
            }
            if (!SafeWritePointer(combatController, flankOffset, nullptr)) {
                enginefixes::Log(kLogLevel_Error,
                                 "window: in-game HUD rebuild failed at teardown - flank "
                                 "controller state could not be cleared");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::FailedTeardown;
                return outcome;
            }
        }
    }

    // Persistent windows opened once by the idler constructor cache the
    // render/logical size at open time and survive leave/enter. Kill and reopen
    // each through the store opener with the same context and child bindings
    // the constructor uses, and keep the owner handle valid (per-frame code
    // dereferences it without a null check).
    void* rightClickMenu = nullptr;
    if (!SafeReadPointer(view, enginefixes::kIdlerRightClickMenu, &rightClickMenu)) {
        enginefixes::Log(kLogLevel_Error,
                         "window: in-game HUD rebuild refused - right-click menu state is "
                         "unreadable");
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::Refused;
        return outcome;
    }
    if (rightClickMenu != nullptr) {
        const WindowElementCheck check = CheckWindowElement(rightClickMenu, imageBase);
        if (check != WindowElementCheck::Ok) {
            enginefixes::Log(kLogLevel_Error,
                             check == WindowElementCheck::Unreadable
                                 ? "window: in-game HUD rebuild refused - right-click menu "
                                   "window state is unreadable"
                                 : "window: in-game HUD rebuild refused - right-click menu "
                                   "window layout mismatch");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::Refused;
            return outcome;
        }
        void* replacement = nullptr;
        if (!OpenStoreWindow(store, enginefixes::kStoreNamedWindowOpenSlot, "rightClickMenu",
                             nullptr, false, &replacement) ||
            replacement == nullptr) {
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild refused - right-click menu could not "
                             "be reopened");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::Refused;
            return outcome;
        }
        const WindowElementCheck replacementCheck = CheckWindowElement(replacement, imageBase);
        if (replacementCheck != WindowElementCheck::Ok) {
            enginefixes::Log(kLogLevel_Error,
                             replacementCheck == WindowElementCheck::Unreadable
                                 ? "window: in-game HUD rebuild refused - reopened right-click "
                                   "menu window state is unreadable"
                                 : "window: in-game HUD rebuild refused - reopened right-click "
                                   "menu window layout mismatch");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::Refused;
            return outcome;
        }
        if (!HideWindowElement(replacement)) {
            HideAndKillWindow(replacement);
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild refused - reopened right-click menu "
                             "could not be hidden");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::Refused;
            return outcome;
        }
        if (!HideAndKillWindow(rightClickMenu)) {
            HideAndKillWindow(replacement);
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild failed at teardown - right-click menu "
                             "window could not be closed");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::FailedTeardown;
            return outcome;
        }
        if (!SafeWritePointer(view, enginefixes::kIdlerRightClickMenu, replacement)) {
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild failed at teardown - right-click menu "
                             "state could not be cleared");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::FailedTeardown;
            return outcome;
        }
    }

    void* browserWindow = nullptr;
    if (!SafeReadPointer(view, enginefixes::kIdlerBrowserWindow, &browserWindow)) {
        enginefixes::Log(kLogLevel_Error,
                         "window: in-game HUD rebuild refused - browser window state is "
                         "unreadable");
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::Refused;
        return outcome;
    }
    if (browserWindow != nullptr) {
        const WindowElementCheck check = CheckWindowElement(browserWindow, imageBase);
        if (check != WindowElementCheck::Ok) {
            enginefixes::Log(kLogLevel_Error,
                             check == WindowElementCheck::Unreadable
                                 ? "window: in-game HUD rebuild refused - browser window state "
                                   "is unreadable"
                                 : "window: in-game HUD rebuild refused - browser window layout "
                                   "mismatch");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::Refused;
            return outcome;
        }
        void* replacement = nullptr;
        void* windowContext = static_cast<unsigned char*>(view) + kIdlerWindowContext;
        if (!OpenStoreWindow(store, enginefixes::kStoreContextWindowOpenSlot, "browser_window",
                             windowContext, true, &replacement) ||
            replacement == nullptr) {
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild refused - browser window could not be "
                             "reopened");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::Refused;
            return outcome;
        }
        const WindowElementCheck replacementCheck = CheckWindowElement(replacement, imageBase);
        if (replacementCheck != WindowElementCheck::Ok) {
            enginefixes::Log(kLogLevel_Error,
                             replacementCheck == WindowElementCheck::Unreadable
                                 ? "window: in-game HUD rebuild refused - reopened browser window "
                                   "state is unreadable"
                                 : "window: in-game HUD rebuild refused - reopened browser window "
                                   "layout mismatch");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::Refused;
            return outcome;
        }
        bool browserBound = true;
        for (std::size_t i = 0; i < enginefixes::kBrowserDelegateCount; ++i) {
            void* child = nullptr;
            if (!LookupWindowChild(replacement, enginefixes::kWindowChildByNameSlot,
                                   enginefixes::kBrowserDelegateNames[i], &child) ||
                child == nullptr ||
                !BindButtonDelegate(child, static_cast<unsigned char*>(view) +
                                             enginefixes::kBrowserDelegateOffsets[i])) {
                browserBound = false;
                break;
            }
        }
        if (!browserBound) {
            HideAndKillWindow(replacement);
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild refused - browser window buttons could "
                             "not be rebound");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::Refused;
            return outcome;
        }
        if (!HideAndKillWindow(browserWindow)) {
            HideAndKillWindow(replacement);
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild failed at teardown - browser window "
                             "could not be closed");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::FailedTeardown;
            return outcome;
        }
        if (!SafeWritePointer(view, enginefixes::kIdlerBrowserWindow, replacement)) {
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild failed at teardown - browser window "
                             "state could not be cleared");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::FailedTeardown;
            return outcome;
        }
    }

    void* gotoBox = nullptr;
    if (!SafeReadPointer(view, enginefixes::kIdlerGotoBoxController, &gotoBox)) {
        enginefixes::Log(kLogLevel_Error,
                         "window: in-game HUD rebuild refused - goto box controller state is "
                         "unreadable");
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::Refused;
        return outcome;
    }
    if (gotoBox != nullptr) {
        void* gotoVtable = nullptr;
        if (!SafeReadPointer(gotoBox, 0, &gotoVtable)) {
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild refused - goto box controller state is "
                             "unreadable");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::Refused;
            return outcome;
        }
        if (!enginefixes::IsGotoBoxControllerVtable(
                imageBase, reinterpret_cast<std::uintptr_t>(gotoVtable))) {
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild refused - goto box controller layout "
                             "mismatch");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::Refused;
            return outcome;
        }
        void* gotoWindow = nullptr;
        if (!SafeReadPointer(gotoBox, enginefixes::kGotoBoxWindowOffset, &gotoWindow)) {
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild refused - goto box window state is "
                             "unreadable");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::Refused;
            return outcome;
        }
        if (gotoWindow != nullptr) {
            const WindowElementCheck check = CheckWindowElement(gotoWindow, imageBase);
            if (check != WindowElementCheck::Ok) {
                enginefixes::Log(kLogLevel_Error,
                                 check == WindowElementCheck::Unreadable
                                     ? "window: in-game HUD rebuild refused - goto box window "
                                       "state is unreadable"
                                     : "window: in-game HUD rebuild refused - goto box window "
                                       "layout mismatch");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::Refused;
                return outcome;
            }
            void* replacement = nullptr;
            void* windowContext = static_cast<unsigned char*>(view) + kIdlerWindowContext;
            if (!OpenStoreWindow(store, enginefixes::kStoreContextWindowOpenSlot, "goto_box",
                                 windowContext, true, &replacement) ||
                replacement == nullptr) {
                enginefixes::Log(kLogLevel_Error,
                                 "window: in-game HUD rebuild refused - goto box window could not "
                                 "be reopened");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::Refused;
                return outcome;
            }
            const WindowElementCheck replacementCheck =
                CheckWindowElement(replacement, imageBase);
            if (replacementCheck != WindowElementCheck::Ok) {
                enginefixes::Log(kLogLevel_Error,
                                 replacementCheck == WindowElementCheck::Unreadable
                                     ? "window: in-game HUD rebuild refused - reopened goto box "
                                       "window state is unreadable"
                                     : "window: in-game HUD rebuild refused - reopened goto box "
                                       "window layout mismatch");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::Refused;
                return outcome;
            }
            bool gotoBound = true;
            for (std::size_t i = 0; i < enginefixes::kGotoBoxDelegateCount; ++i) {
                void* child = nullptr;
                if (!LookupWindowChild(replacement, enginefixes::kGotoBoxDelegateSlots[i],
                                       enginefixes::kGotoBoxDelegateNames[i], &child) ||
                    child == nullptr ||
                    !BindButtonDelegate(child, static_cast<unsigned char*>(gotoBox) +
                                                 enginefixes::kGotoBoxDelegateOffsets[i])) {
                    gotoBound = false;
                    break;
                }
            }
            if (!gotoBound) {
                HideAndKillWindow(replacement);
                enginefixes::Log(kLogLevel_Error,
                                 "window: in-game HUD rebuild refused - goto box buttons could "
                                 "not be rebound");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::Refused;
                return outcome;
            }
            void* provinces = nullptr;
            if (!LookupWindowChild(replacement, enginefixes::kWindowChildListSlot, "provinces",
                                   &provinces) ||
                provinces == nullptr) {
                HideAndKillWindow(replacement);
                enginefixes::Log(kLogLevel_Error,
                                 "window: in-game HUD rebuild refused - goto box provinces "
                                 "element is missing");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::Refused;
                return outcome;
            }
            const unsigned char provincesEnabled = 1;
            if (!WriteBytes(provinces, enginefixes::kGotoBoxProvincesFlagsOffset,
                            &provincesEnabled, sizeof(provincesEnabled))) {
                HideAndKillWindow(replacement);
                enginefixes::Log(kLogLevel_Error,
                                 "window: in-game HUD rebuild refused - goto box provinces state "
                                 "is unreadable");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::Refused;
                return outcome;
            }
            void* provincesSubobject = nullptr;
            if (!SafeReadPointer(provinces, enginefixes::kGotoBoxProvincesSubobject,
                                 &provincesSubobject)) {
                HideAndKillWindow(replacement);
                enginefixes::Log(kLogLevel_Error,
                                 "window: in-game HUD rebuild refused - goto box provinces state "
                                 "is unreadable");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::Refused;
                return outcome;
            }
            if (provincesSubobject != nullptr &&
                !SafeCallVtable(provincesSubobject, 0x70, provincesSubobject)) {
                HideAndKillWindow(replacement);
                enginefixes::Log(kLogLevel_Error,
                                 "window: in-game HUD rebuild refused - goto box provinces could "
                                 "not be refreshed");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::Refused;
                return outcome;
            }
            if (!HideWindowElement(replacement)) {
                HideAndKillWindow(replacement);
                enginefixes::Log(kLogLevel_Error,
                                 "window: in-game HUD rebuild refused - reopened goto box window "
                                 "could not be hidden");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::Refused;
                return outcome;
            }
            if (!HideAndKillWindow(gotoWindow)) {
                HideAndKillWindow(replacement);
                enginefixes::Log(kLogLevel_Error,
                                 "window: in-game HUD rebuild failed at teardown - goto box window "
                                 "could not be closed");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::FailedTeardown;
                return outcome;
            }
            if (!SafeWritePointer(gotoBox, enginefixes::kGotoBoxWindowOffset, replacement)) {
                enginefixes::Log(kLogLevel_Error,
                                 "window: in-game HUD rebuild failed at teardown - goto box window "
                                 "state could not be cleared");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::FailedTeardown;
                return outcome;
            }
        }
    }

    void* ledgerController = nullptr;
    if (!SafeReadPointer(view, enginefixes::kIdlerLedgerController, &ledgerController)) {
        enginefixes::Log(kLogLevel_Error,
                         "window: in-game HUD rebuild refused - ledger controller state is "
                         "unreadable");
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::Refused;
        return outcome;
    }
    if (ledgerController != nullptr) {
        void* ledgerVtable = nullptr;
        if (!SafeReadPointer(ledgerController, 0, &ledgerVtable)) {
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild refused - ledger controller state is "
                             "unreadable");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::Refused;
            return outcome;
        }
        if (!enginefixes::IsLedgerControllerVtable(
                imageBase, reinterpret_cast<std::uintptr_t>(ledgerVtable))) {
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild refused - ledger controller layout "
                             "mismatch");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::Refused;
            return outcome;
        }
        void* ledgerWindow = nullptr;
        if (!SafeReadPointer(ledgerController, enginefixes::kLedgerWindowOffset, &ledgerWindow)) {
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild refused - ledger window state is "
                             "unreadable");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::Refused;
            return outcome;
        }
        if (ledgerWindow != nullptr) {
            const WindowElementCheck check = CheckWindowElement(ledgerWindow, imageBase);
            if (check != WindowElementCheck::Ok) {
                enginefixes::Log(kLogLevel_Error,
                                 check == WindowElementCheck::Unreadable
                                     ? "window: in-game HUD rebuild refused - ledger window state "
                                       "is unreadable"
                                     : "window: in-game HUD rebuild refused - ledger window layout "
                                       "mismatch");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::Refused;
                return outcome;
            }
            void* replacement = nullptr;
            void* windowContext = static_cast<unsigned char*>(view) + kIdlerWindowContext;
            if (!OpenStoreWindow(store, enginefixes::kStoreContextWindowOpenSlot, "ledger",
                                 windowContext, true, &replacement) ||
                replacement == nullptr) {
                enginefixes::Log(kLogLevel_Error,
                                 "window: in-game HUD rebuild refused - ledger window could not be "
                                 "reopened");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::Refused;
                return outcome;
            }
            const WindowElementCheck replacementCheck =
                CheckWindowElement(replacement, imageBase);
            if (replacementCheck != WindowElementCheck::Ok) {
                enginefixes::Log(kLogLevel_Error,
                                 replacementCheck == WindowElementCheck::Unreadable
                                     ? "window: in-game HUD rebuild refused - reopened ledger "
                                       "window state is unreadable"
                                     : "window: in-game HUD rebuild refused - reopened ledger "
                                       "window layout mismatch");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::Refused;
                return outcome;
            }
            bool ledgerBound = true;
            for (std::size_t i = 0; i < enginefixes::kLedgerDelegateCount; ++i) {
                void* child = nullptr;
                if (!LookupWindowChild(replacement, enginefixes::kWindowChildByNameSlot,
                                       enginefixes::kLedgerDelegateNames[i], &child) ||
                    child == nullptr ||
                    !BindButtonDelegate(child, static_cast<unsigned char*>(ledgerController) +
                                                 enginefixes::kLedgerDelegateOffsets[i])) {
                    ledgerBound = false;
                    break;
                }
            }
            if (!ledgerBound) {
                HideAndKillWindow(replacement);
                enginefixes::Log(kLogLevel_Error,
                                 "window: in-game HUD rebuild refused - ledger buttons could not "
                                 "be rebound");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::Refused;
                return outcome;
            }
            if (!HideWindowElement(replacement)) {
                HideAndKillWindow(replacement);
                enginefixes::Log(kLogLevel_Error,
                                 "window: in-game HUD rebuild refused - reopened ledger window "
                                 "could not be hidden");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::Refused;
                return outcome;
            }
            const unsigned char ledgerReady = 1;
            if (!WriteBytes(ledgerController, enginefixes::kLedgerReadyOffset, &ledgerReady,
                            sizeof(ledgerReady))) {
                HideAndKillWindow(replacement);
                enginefixes::Log(kLogLevel_Error,
                                 "window: in-game HUD rebuild refused - ledger state is "
                                 "unreadable");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::Refused;
                return outcome;
            }
            if (!HideAndKillWindow(ledgerWindow)) {
                HideAndKillWindow(replacement);
                enginefixes::Log(kLogLevel_Error,
                                 "window: in-game HUD rebuild failed at teardown - ledger window "
                                 "could not be closed");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::FailedTeardown;
                return outcome;
            }
            if (!SafeWritePointer(ledgerController, enginefixes::kLedgerWindowOffset, replacement)) {
                enginefixes::Log(kLogLevel_Error,
                                 "window: in-game HUD rebuild failed at teardown - ledger window "
                                 "state could not be cleared");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::FailedTeardown;
                return outcome;
            }
        }
    }

    // Idler enter creates fresh unit-panel and reorg controllers at
    // idler+0x53f0 / +0x53e8 without destroying the old controllers or their
    // top-level windows (single_unitpanel/navy_window, reorg_window/
    // navy_window_reorg and every subunit_entry window owned by the unit-panel
    // entry lists). Hide and kill those old-generation windows before leave and
    // clear the handles so enter builds fresh controllers and windows at the
    // rebuilt layout.
    void* unitPanelController = nullptr;
    if (!SafeReadPointer(view, enginefixes::kIdlerUnitPanelController, &unitPanelController)) {
        enginefixes::Log(kLogLevel_Error,
                         "window: in-game HUD rebuild refused - unit-panel controller state is "
                         "unreadable");
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::Refused;
        return outcome;
    }
    if (unitPanelController != nullptr) {
        void* unitPanelVtable = nullptr;
        if (!SafeReadPointer(unitPanelController, 0, &unitPanelVtable)) {
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild refused - unit-panel controller state "
                             "is unreadable");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::Refused;
            return outcome;
        }
        if (!enginefixes::IsUnitPanelControllerVtable(
                imageBase, reinterpret_cast<std::uintptr_t>(unitPanelVtable))) {
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild refused - unit-panel controller layout "
                             "mismatch");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::Refused;
            return outcome;
        }
        void* unitPanelWindow = nullptr;
        if (!SafeReadPointer(unitPanelController, enginefixes::kUnitPanelWindowOffset,
                             &unitPanelWindow)) {
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild refused - unit-panel window state is "
                             "unreadable");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::Refused;
            return outcome;
        }
        if (unitPanelWindow != nullptr) {
            const WindowElementCheck check = CheckWindowElement(unitPanelWindow, imageBase);
            if (check != WindowElementCheck::Ok) {
                enginefixes::Log(kLogLevel_Error,
                                 check == WindowElementCheck::Unreadable
                                     ? "window: in-game HUD rebuild refused - unit-panel window "
                                       "state is unreadable"
                                     : "window: in-game HUD rebuild refused - unit-panel window "
                                       "layout mismatch");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::Refused;
                return outcome;
            }
            if (!HideAndKillWindow(unitPanelWindow)) {
                enginefixes::Log(kLogLevel_Error,
                                 "window: in-game HUD rebuild failed at teardown - unit-panel "
                                 "window could not be closed");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::FailedTeardown;
                return outcome;
            }
            if (!SafeWritePointer(unitPanelController, enginefixes::kUnitPanelWindowOffset,
                                  nullptr)) {
                enginefixes::Log(kLogLevel_Error,
                                 "window: in-game HUD rebuild failed at teardown - unit-panel "
                                 "window state could not be cleared");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::FailedTeardown;
                return outcome;
            }
        }
        for (std::size_t list = 0; list < enginefixes::kUnitPanelEntryListCount; ++list) {
            const std::size_t countOffset = enginefixes::UnitPanelEntryListCountOffset(list);
            int entryCount = 0;
            if (!SafeReadInt32(unitPanelController, countOffset, &entryCount) ||
                !enginefixes::IsValidUnitPanelEntryCount(entryCount)) {
                enginefixes::Log(kLogLevel_Error,
                                 "window: in-game HUD rebuild refused - unit-panel entry list "
                                 "layout mismatch");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::Refused;
                return outcome;
            }
            void* node = nullptr;
            if (!SafeReadPointer(unitPanelController, enginefixes::UnitPanelEntryListHead(list),
                                 &node)) {
                enginefixes::Log(kLogLevel_Error,
                                 "window: in-game HUD rebuild refused - unit-panel entry list "
                                 "state is unreadable");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::Refused;
                return outcome;
            }
            for (int i = 0; i < entryCount; ++i) {
                if (node == nullptr) {
                    enginefixes::Log(kLogLevel_Error,
                                     "window: in-game HUD rebuild refused - unit-panel entry list "
                                     "layout mismatch");
                    g_rebuildDisabled = true;
                    outcome.status = RebuildStatus::Refused;
                    return outcome;
                }
                void* entry = nullptr;
                void* next = nullptr;
                if (!SafeReadPointer(node, 0, &entry) ||
                    !SafeReadPointer(node, enginefixes::kUnitPanelEntryNodeNext, &next)) {
                    enginefixes::Log(kLogLevel_Error,
                                     "window: in-game HUD rebuild refused - unit-panel entry list "
                                     "state is unreadable");
                    g_rebuildDisabled = true;
                    outcome.status = RebuildStatus::Refused;
                    return outcome;
                }
                if (entry == nullptr) {
                    enginefixes::Log(kLogLevel_Error,
                                     "window: in-game HUD rebuild refused - unit-panel entry list "
                                     "layout mismatch");
                    g_rebuildDisabled = true;
                    outcome.status = RebuildStatus::Refused;
                    return outcome;
                }
                void* entryVtable = nullptr;
                if (!SafeReadPointer(entry, 0, &entryVtable)) {
                    enginefixes::Log(kLogLevel_Error,
                                     "window: in-game HUD rebuild refused - subunit entry state is "
                                     "unreadable");
                    g_rebuildDisabled = true;
                    outcome.status = RebuildStatus::Refused;
                    return outcome;
                }
                if (!enginefixes::IsSubunitEntryVtable(
                        imageBase, reinterpret_cast<std::uintptr_t>(entryVtable))) {
                    enginefixes::Log(kLogLevel_Error,
                                     "window: in-game HUD rebuild refused - subunit entry layout "
                                     "mismatch");
                    g_rebuildDisabled = true;
                    outcome.status = RebuildStatus::Refused;
                    return outcome;
                }
                void* entryWindow = nullptr;
                if (!SafeReadPointer(entry, enginefixes::kSubunitEntryWindowOffset,
                                     &entryWindow)) {
                    enginefixes::Log(kLogLevel_Error,
                                     "window: in-game HUD rebuild refused - subunit entry window "
                                     "state is unreadable");
                    g_rebuildDisabled = true;
                    outcome.status = RebuildStatus::Refused;
                    return outcome;
                }
                if (entryWindow != nullptr) {
                    const WindowElementCheck check =
                        CheckWindowElement(entryWindow, imageBase);
                    if (check != WindowElementCheck::Ok) {
                        enginefixes::Log(kLogLevel_Error,
                                         check == WindowElementCheck::Unreadable
                                             ? "window: in-game HUD rebuild refused - subunit entry "
                                               "window state is unreadable"
                                             : "window: in-game HUD rebuild refused - subunit entry "
                                               "window layout mismatch");
                        g_rebuildDisabled = true;
                        outcome.status = RebuildStatus::Refused;
                        return outcome;
                    }
                    if (!HideAndKillWindow(entryWindow)) {
                        enginefixes::Log(kLogLevel_Error,
                                         "window: in-game HUD rebuild failed at teardown - subunit "
                                         "entry window could not be closed");
                        g_rebuildDisabled = true;
                        outcome.status = RebuildStatus::FailedTeardown;
                        return outcome;
                    }
                    if (!SafeWritePointer(entry, enginefixes::kSubunitEntryWindowOffset,
                                          nullptr)) {
                        enginefixes::Log(kLogLevel_Error,
                                         "window: in-game HUD rebuild failed at teardown - subunit "
                                         "entry window state could not be cleared");
                        g_rebuildDisabled = true;
                        outcome.status = RebuildStatus::FailedTeardown;
                        return outcome;
                    }
                }
                node = next;
            }
            if (node != nullptr) {
                enginefixes::Log(kLogLevel_Error,
                                 "window: in-game HUD rebuild refused - unit-panel entry list "
                                 "layout mismatch");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::Refused;
                return outcome;
            }
        }
        if (!SafeWritePointer(view, enginefixes::kIdlerUnitPanelController, nullptr)) {
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild failed at teardown - unit-panel "
                             "controller state could not be cleared");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::FailedTeardown;
            return outcome;
        }
    }

    void* reorgController = nullptr;
    if (!SafeReadPointer(view, enginefixes::kIdlerReorgController, &reorgController)) {
        enginefixes::Log(kLogLevel_Error,
                         "window: in-game HUD rebuild refused - reorg controller state is "
                         "unreadable");
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::Refused;
        return outcome;
    }
    if (reorgController != nullptr) {
        void* reorgVtable = nullptr;
        if (!SafeReadPointer(reorgController, 0, &reorgVtable)) {
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild refused - reorg controller state is "
                             "unreadable");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::Refused;
            return outcome;
        }
        if (!enginefixes::IsReorgControllerVtable(
                imageBase, reinterpret_cast<std::uintptr_t>(reorgVtable))) {
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild refused - reorg controller layout "
                             "mismatch");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::Refused;
            return outcome;
        }
        void* reorgWindow = nullptr;
        if (!SafeReadPointer(reorgController, enginefixes::kReorgWindowOffset, &reorgWindow)) {
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild refused - reorg window state is "
                             "unreadable");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::Refused;
            return outcome;
        }
        if (reorgWindow != nullptr) {
            const WindowElementCheck check = CheckWindowElement(reorgWindow, imageBase);
            if (check != WindowElementCheck::Ok) {
                enginefixes::Log(kLogLevel_Error,
                                 check == WindowElementCheck::Unreadable
                                     ? "window: in-game HUD rebuild refused - reorg window state "
                                       "is unreadable"
                                     : "window: in-game HUD rebuild refused - reorg window layout "
                                       "mismatch");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::Refused;
                return outcome;
            }
            if (!HideAndKillWindow(reorgWindow)) {
                enginefixes::Log(kLogLevel_Error,
                                 "window: in-game HUD rebuild failed at teardown - reorg window "
                                 "could not be closed");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::FailedTeardown;
                return outcome;
            }
            if (!SafeWritePointer(reorgController, enginefixes::kReorgWindowOffset, nullptr)) {
                enginefixes::Log(kLogLevel_Error,
                                 "window: in-game HUD rebuild failed at teardown - reorg window "
                                 "state could not be cleared");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::FailedTeardown;
                return outcome;
            }
        }
        if (!SafeWritePointer(view, enginefixes::kIdlerReorgController, nullptr)) {
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild failed at teardown - reorg controller "
                             "state could not be cleared");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::FailedTeardown;
            return outcome;
        }
    }

    // The in-game Options (menu_settings) controller at idler+0x6710 opens its
    // window at controller+0x990, which leave destroys and enter recreates.
    // Hide the live window before leave so the destructor's kill cannot leave a
    // visible ghost, and kill stale same-definition menu_settings windows from
    // earlier frontend builds in the store registry.
    void* menuSettingsController = nullptr;
    if (!SafeReadPointer(view, enginefixes::kIdlerMenuSettingsController,
                         &menuSettingsController)) {
        enginefixes::Log(kLogLevel_Error,
                         "window: in-game HUD rebuild refused - menu settings controller state "
                         "is unreadable");
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::Refused;
        return outcome;
    }
    if (menuSettingsController != nullptr) {
        void* menuSettingsVtable = nullptr;
        if (!SafeReadPointer(menuSettingsController, 0, &menuSettingsVtable)) {
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild refused - menu settings controller state "
                             "is unreadable");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::Refused;
            return outcome;
        }
        if (!enginefixes::IsInGameMenuSettingsControllerVtable(
                imageBase, reinterpret_cast<std::uintptr_t>(menuSettingsVtable))) {
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild refused - menu settings controller "
                             "layout mismatch");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::Refused;
            return outcome;
        }
        void* menuSettingsWindow = nullptr;
        if (!SafeReadPointer(menuSettingsController, enginefixes::kMenuSettingsWindowOffset,
                             &menuSettingsWindow)) {
            enginefixes::Log(kLogLevel_Error,
                             "window: in-game HUD rebuild refused - menu settings window state is "
                             "unreadable");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::Refused;
            return outcome;
        }
        if (menuSettingsWindow != nullptr) {
            const WindowElementCheck check = CheckWindowElement(menuSettingsWindow, imageBase);
            if (check != WindowElementCheck::Ok) {
                enginefixes::Log(kLogLevel_Error,
                                 check == WindowElementCheck::Unreadable
                                     ? "window: in-game HUD rebuild refused - menu settings window "
                                       "state is unreadable"
                                     : "window: in-game HUD rebuild refused - menu settings window "
                                       "layout mismatch");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::Refused;
                return outcome;
            }
            if (!HideWindowElement(menuSettingsWindow)) {
                enginefixes::Log(kLogLevel_Error,
                                 "window: in-game HUD rebuild failed at teardown - menu settings "
                                 "window could not be hidden");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::FailedTeardown;
                return outcome;
            }
            int staleMenuSettingsClosed = 0;
            if (!CleanupStaleMenuSettingsWindowsForLive(
                    menuSettingsWindow, store, imageBase, &staleMenuSettingsClosed)) {
                enginefixes::Log(kLogLevel_Error,
                                 "window: in-game HUD rebuild failed at teardown - stale menu "
                                 "settings window state is unreadable or could not be closed");
                g_rebuildDisabled = true;
                outcome.status = RebuildStatus::FailedTeardown;
                return outcome;
            }
            if (staleMenuSettingsClosed > 0) {
                enginefixes::Log(kLogLevel_Info,
                                 "window: in-game HUD rebuild closed %d stale menu_settings "
                                 "window(s)",
                                 staleMenuSettingsClosed);
            }
        }
    }

    // Record the alive old-generation windows that survive the explicit
    // teardown cleanups; enter re-creates the enter-owned controllers and
    // opens fresh same-definition windows, and the post-enter pass retires the
    // old copies so they do not accumulate in the store registry per resize.
    void* oldGenerationWindows[enginefixes::kMaxRetiredWindows] = {};
    int oldGenerationWindowCount = 0;
    if (!SnapshotRegistryWindows(store, imageBase, oldGenerationWindows,
                                 static_cast<int>(enginefixes::kMaxRetiredWindows),
                                 &oldGenerationWindowCount)) {
        enginefixes::Log(kLogLevel_Error,
                         "window: in-game HUD rebuild refused - store registry state is "
                         "unreadable");
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::Refused;
        return outcome;
    }

    void* menuBanner = nullptr;
    void* farObject = nullptr;
    void* controllersBegin = nullptr;
    if (!SafeReadPointer(view, kIdlerMenuBanner, &menuBanner) ||
        !SafeReadPointer(view, kIdlerFarObject, &farObject) ||
        !SafeReadPointer(view, kIdlerControllerVectorBegin, &controllersBegin)) {
        enginefixes::Log(kLogLevel_Error,
                         "window: in-game HUD rebuild refused - idler fields unreadable");
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::Refused;
        return outcome;
    }
    if (!SafeWritePointer(view, kIdlerMenuBanner, nullptr) ||
        !SafeWritePointer(view, kIdlerFarObject, nullptr)) {
        enginefixes::Log(kLogLevel_Error,
                         "window: in-game HUD rebuild refused - could not prepare leave state");
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::Refused;
        return outcome;
    }
    CallFault leaveFault;
    const bool left = SafeCallVtableFault(view, kIdlerLeaveSlot, view, &leaveFault);
    if (menuBanner != nullptr) SafeWritePointer(view, kIdlerMenuBanner, menuBanner);
    if (farObject != nullptr) SafeWritePointer(view, kIdlerFarObject, farObject);
    if (!left) {
        enginefixes::Log(kLogLevel_Error,
                         "window: in-game HUD rebuild failed at leave (fault 0x%08lX at "
                         "+0x%llX, access 0x%llX)",
                         leaveFault.code,
                         static_cast<unsigned long long>(
                             reinterpret_cast<std::uintptr_t>(leaveFault.instruction) -
                             imageBase),
                         leaveFault.accessAddress);
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::FailedTeardown;
        return outcome;
    }

    // Leave freed the controller-vector entries but not the vector pointers;
    // empty it so the enter builder does not free them a second time. Leave
    // killed the root window and freed two controller slots but left their
    // pointers; zero them so the enter builder opens a fresh root instead of
    // killing a dead window.
    SafeWritePointer(view, kIdlerControllerVectorEnd, controllersBegin);
    SafeWritePointer(view, kIdlerRoot, nullptr);
    SafeWritePointer(view, kIdlerController430, nullptr);
    SafeWritePointer(view, kIdlerController438, nullptr);
    SafeWritePointer(view, kIdlerStale6608, nullptr);
    SafeWritePointer(view, kIdlerStale6680, nullptr);

    CallFault enterFault;
    const bool entered = SafeCallVtableFault(view, kIdlerEnterSlot, view, &enterFault);
    if (!entered) {
        enginefixes::Log(kLogLevel_Error,
                         "window: in-game HUD rebuild failed at enter (fault 0x%08lX at "
                         "+0x%llX, access 0x%llX)",
                         enterFault.code,
                         static_cast<unsigned long long>(
                             reinterpret_cast<std::uintptr_t>(enterFault.instruction) -
                             imageBase),
                         enterFault.accessAddress);
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::FailedBuild;
        return outcome;
    }
    void* rebuiltMapView = nullptr;
    void* rebuiltRoot = nullptr;
    if (!SafeReadPointer(view, kIdlerView, &rebuiltMapView) || rebuiltMapView == nullptr ||
        !SafeReadPointer(view, kIdlerRoot, &rebuiltRoot) || rebuiltRoot == nullptr) {
        enginefixes::Log(kLogLevel_Error,
                         "window: in-game HUD rebuild failed at build - map view or HUD root "
                         "is null");
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::FailedBuild;
        return outcome;
    }
    int retiredOldWindows = 0;
    if (!RetireOldGenerationWindows(store, imageBase, oldGenerationWindows,
                                    oldGenerationWindowCount, &retiredOldWindows)) {
        enginefixes::Log(kLogLevel_Error,
                         "window: in-game HUD rebuild failed at cleanup - old-generation window "
                         "state is unreadable or could not be closed");
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::FailedCleanup;
        return outcome;
    }
    if (retiredOldWindows > 0) {
        enginefixes::Log(kLogLevel_Info,
                         "window: in-game HUD rebuild closed %d stale old-generation window(s)",
                         retiredOldWindows);
    }
    // The rebuilt topbar elements need the per-tick topbar layout
    // (FUN_14066b170) to run its repositioning pass once; schedule the state
    // reset for a later pump tick so the pass sees settled element positions.
    g_pendingTopbarResetView = view;
    g_pendingTopbarResetTicks = 2;
    // The top-bar date text only refreshes when its cached day changes; reset
    // the cache so the rebuilt element gets the current date on the next tick.
    const int noCachedDate = 0;
    WriteBytes(view, kIdlerLastDateCache, &noCachedDate, sizeof(noCachedDate));
    outcome.status = RebuildStatus::InGameRebuilt;
    outcome.rebuiltView = rebuiltMapView;
    return outcome;
}

// Rebuilds the main-menu frontend in place at the new logical size
// (teardown -> clear controller vector -> build). With the promo browser
// suppression armed rtt_view is never created and this path runs on the
// default Steam menu. The main-menu browser guard stays as the fail-safe for a
// promo browser that exists anyway (suppression refused, or opened by another
// path): the committed Graphics resize is kept without rebuilding, because an
// in-place frontend rebuild while the Steam HTML browser exists was observed to
// fault in its paint callback. Any failure or refused precondition disables
// rebuilding for the session; no retry loop.
RebuildOutcome RebuildFrontend(const enginefixes::ResizeLayout& layout) {
    RebuildOutcome outcome;
    if (!g_windowRebuild) {
        outcome.status = RebuildStatus::Off;
        return outcome;
    }
    if (!g_rebuildIdsResolved || g_rebuildDisabled) {
        outcome.status = RebuildStatus::Disabled;
        return outcome;
    }
    void* view = g_lastPumpView;
    if (view == nullptr) {
        if (!g_loggedFrontendRebuildSkipped) {
            g_loggedFrontendRebuildSkipped = true;
            enginefixes::Log(kLogLevel_Info,
                             "window: ui rebuild skipped - no active view was sampled");
        }
        outcome.status = RebuildStatus::Skipped;
        return outcome;
    }
    void* vtable = nullptr;
    if (!SafeReadPointer(view, 0, &vtable) || vtable == nullptr) {
        if (!g_loggedFrontendRebuildSkipped) {
            g_loggedFrontendRebuildSkipped = true;
            enginefixes::Log(kLogLevel_Info,
                             "window: ui rebuild skipped - the active view has no vtable");
        }
        outcome.status = RebuildStatus::Skipped;
        return outcome;
    }
    const std::uintptr_t imageBase =
        reinterpret_cast<std::uintptr_t>(GetModuleHandleA(nullptr));
    if (imageBase == 0) {
        if (!g_loggedFrontendRebuildSkipped) {
            g_loggedFrontendRebuildSkipped = true;
            enginefixes::Log(kLogLevel_Warn,
                             "window: ui rebuild skipped - the main module base is unavailable");
        }
        outcome.status = RebuildStatus::Skipped;
        return outcome;
    }
    if (vtable == reinterpret_cast<void*>(imageBase + kIdlerVtableRva)) {
        return RebuildInGame(view, layout);
    }
    if (vtable != reinterpret_cast<void*>(imageBase + kFrontendVtableRva)) {
        if (!g_loggedUnknownView) {
            g_loggedUnknownView = true;
            enginefixes::Log(kLogLevel_Info,
                             "window: ui rebuild skipped - the active view is not the frontend");
        }
        outcome.status = RebuildStatus::Skipped;
        return outcome;
    }
    if (!VerifyPinnedFrontendVtable(imageBase, g_frontendBuild, g_frontendTeardown)) {
        enginefixes::Log(kLogLevel_Error,
                         "window: ui rebuild refused - frontend vtable mismatch");
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::Refused;
        return outcome;
    }

    void* store = nullptr;
    void* app = nullptr;
    void* graphics = nullptr;
    if (!SafeReadPointer(view, kFrontendStore, &store) || store == nullptr ||
        !SafeReadPointer(view, kFrontendApp, &app) || app == nullptr ||
        !SafeReadPointer(view, kFrontendGraphics, &graphics) || graphics == nullptr) {
        enginefixes::Log(kLogLevel_Error,
                         "window: ui rebuild refused - frontend precondition mismatch "
                         "(store, app or graphics is null)");
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::Refused;
        return outcome;
    }
    unsigned char launchPending = 0;
    unsigned char swapPending = 0;
    if (!SafeReadByte(view, kFrontendLaunchPending, &launchPending) ||
        !SafeReadByte(app, kAppViewSwapPending, &swapPending)) {
        enginefixes::Log(kLogLevel_Error,
                         "window: ui rebuild refused - frontend launch state is unreadable");
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::Refused;
        return outcome;
    }
    if (launchPending != 0 || swapPending != 0) {
        enginefixes::Log(kLogLevel_Info,
                         "window: ui rebuild deferred - pending launch or view swap");
        outcome.status = RebuildStatus::Deferred;
        return outcome;
    }
    void* tooltip = nullptr;
    void* root = nullptr;
    if (!SafeReadPointer(view, kFrontendTooltip, &tooltip) || tooltip == nullptr ||
        !SafeReadPointer(view, kFrontendRoot, &root) || root == nullptr) {
        enginefixes::Log(kLogLevel_Error,
                         "window: ui rebuild refused - frontend precondition mismatch "
                         "(tooltip/root is null)");
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::Refused;
        return outcome;
    }
    bool browserOpen = false;
    if (!MainMenuBrowserState(view, &browserOpen)) {
        enginefixes::Log(kLogLevel_Error,
                         "window: ui rebuild refused - main-menu browser state is unreadable");
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::Refused;
        return outcome;
    }
    if (browserOpen) {
        outcome.status = RebuildStatus::BrowserDeferred;
        return outcome;
    }

    // The per-view window context caches the logical size subwindows are laid
    // out with; fullscreen window definitions cache it at +0xd8 in the store's
    // definition objects, which outlive the frontend.
    if (!RefreshFontLogicalCaches(graphics, imageBase, layout.logicalWidth,
                                  layout.logicalHeight)) {
        enginefixes::Log(kLogLevel_Error,
                         "window: ui rebuild refused - font layout cache is unreadable");
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::Refused;
        return outcome;
    }
    void* windowContext = static_cast<unsigned char*>(view) + kFrontendWindowContext;
    const int logicalPair[2] = {layout.logicalWidth, layout.logicalHeight};
    if (!WriteBytes(windowContext, kWindowContextLogical, logicalPair, sizeof(logicalPair))) {
        enginefixes::Log(kLogLevel_Error, "window: ui rebuild failed at teardown");
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::FailedTeardown;
        return outcome;
    }
    DefinitionWalk walk;
    UpdateDefinitionTree(root, 0, layout.logicalWidth, layout.logicalHeight, &walk);
    // The store's named definition tree holds the definitions of every screen,
    // including the in-game HUD windows that are opened later when a save loads.
    // Child windows inherit the parent definition's cached logical size (def+0xd8),
    // so refresh the shared tree here too or a load after a menu resize builds the
    // HUD at the startup logical size.
    const std::uintptr_t windowDefinitionVtable = imageBase + enginefixes::kWindowDefinitionVtableRva;
    if (!UpdateDefinitionMap(store, windowDefinitionVtable, layout.logicalWidth,
                             layout.logicalHeight)) {
        enginefixes::Log(kLogLevel_Error,
                         "window: ui rebuild refused - window definition map is unreadable");
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::Refused;
        return outcome;
    }

    if (!CleanupFrontendTopLevelWindows(view)) {
        enginefixes::Log(kLogLevel_Error, "window: ui rebuild failed at teardown");
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::FailedTeardown;
        return outcome;
    }

    if (!SafeCallVtable(view, kFrontendTeardownSlot, view)) {
        enginefixes::Log(kLogLevel_Error, "window: ui rebuild failed at teardown");
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::FailedTeardown;
        return outcome;
    }

    void* controllers = nullptr;
    if (SafeReadPointer(view, kFrontendControllers, &controllers) && controllers != nullptr) {
        if (!SafeZeroBytes(controllers, kFrontendControllerCount * sizeof(void*))) {
            enginefixes::Log(kLogLevel_Error, "window: ui rebuild failed at build");
            g_rebuildDisabled = true;
            outcome.status = RebuildStatus::FailedBuild;
            return outcome;
        }
    }

    if (!SafeCallVtable(view, kFrontendBuildSlot, view)) {
        enginefixes::Log(kLogLevel_Error, "window: ui rebuild failed at build");
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::FailedBuild;
        return outcome;
    }
    if (g_tooltipOverlayFree != nullptr && !SafeCallNoArg(g_tooltipOverlayFree)) {
        enginefixes::Log(kLogLevel_Warn, "window: ui rebuild tooltip overlay cleanup failed");
    }

    int staleMenuSettingsClosed = 0;
    if (!CleanupStaleMenuSettingsWindows(view, store, imageBase, &staleMenuSettingsClosed)) {
        enginefixes::Log(kLogLevel_Error,
                         "window: ui rebuild failed at cleanup - stale menu_settings window "
                         "state is unreadable or could not be closed");
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::FailedCleanup;
        return outcome;
    }
    enginefixes::Log(kLogLevel_Info,
                     "window: ui rebuild closed %d stale menu_settings window(s)",
                     staleMenuSettingsClosed);

    void* rebuiltView = nullptr;
    void* rebuiltRoot = nullptr;
    if (!SafeReadPointer(view, kFrontendView, &rebuiltView) || rebuiltView == nullptr ||
        !SafeReadPointer(view, kFrontendRoot, &rebuiltRoot) || rebuiltRoot == nullptr) {
        enginefixes::Log(kLogLevel_Error, "window: ui rebuild failed at build");
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::FailedBuild;
        return outcome;
    }
    // The build replaces the frontend timer singleton; the old last-tick
    // timestamp would make the next tick's delta negative and stall the menu
    // entrance animations until the accumulated time catches up.
    const float zeroTime = 0.0f;
    if (!WriteBytes(view, kFrontendLastTickTime, &zeroTime, sizeof(zeroTime)) ||
        !WriteBytes(view, kFrontendElapsedTime, &zeroTime, sizeof(zeroTime))) {
        enginefixes::Log(kLogLevel_Error, "window: ui rebuild failed at build");
        g_rebuildDisabled = true;
        outcome.status = RebuildStatus::FailedBuild;
        return outcome;
    }
    outcome.status = RebuildStatus::Rebuilt;
    outcome.rebuiltView = rebuiltView;
    return outcome;
}

// Applies the new render size with the engine's reset sequence: publish the
// render/logical/scale/font/transform/viewport fields and present size, release
// managed resources and backbuffer/depth, Reset, re-query backbuffer/depth,
// re-create resources (so they pick up the new size), push the viewport and set
// the device flags to 0x101. After commit the frontend is rebuilt if it is the
// active view and the remaining registered views are reflowed. A failure before
// Reset takes effect restores the old present size and Graphics fields; if the
// device is still usable the old resources are rebuilt, otherwise the ready flag
// is cleared so the engine's own device-lost path recovers. A failure after
// Reset succeeded keeps the committed new layout and reports the step.
bool ApplyResize(void* graphics, const GraphicsResizeState& state,
                 const enginefixes::ResizeLayout& layout, float scale, int fontFlag,
                 RebuildOutcome* rebuild, ResizeFailure* failure) {
    SavedLayout saved;
    saved.renderWidth = state.renderWidth;
    saved.renderHeight = state.renderHeight;
    saved.logicalWidth = state.renderWidth;
    saved.logicalHeight = state.renderHeight;
    ReadGraphicsInt(graphics, kGraphicsLogicalWidth, &saved.logicalWidth);
    ReadGraphicsInt(graphics, kGraphicsLogicalHeight, &saved.logicalHeight);
    saved.presentWidth = state.renderWidth;
    saved.presentHeight = state.renderHeight;
    ReadPresentSize(state.renderer, &saved.presentWidth, &saved.presentHeight);
    saved.haveTransform =
        ReadBytes(graphics, kGraphicsTransform, saved.transform, sizeof(saved.transform));
    saved.haveScale = ReadBytes(graphics, kGraphicsGuiScale, &saved.scale, sizeof(saved.scale));
    saved.haveFontFlag =
        ReadBytes(graphics, kGraphicsFontFlag, &saved.fontFlag, sizeof(saved.fontFlag));
    if (state.viewportObject != nullptr) {
        saved.haveViewportObject = ReadBytes(state.viewportObject, 0, saved.viewportObject,
                                             sizeof(saved.viewportObject));
    }
    saved.haveRendererViewport =
        ReadBytes(state.renderer, kRendererViewport, saved.rendererViewport,
                  sizeof(saved.rendererViewport));
    if (!CaptureViews(graphics, &saved)) {
        failure->step = "capture views";
        failure->deviceReady = true;
        return false;
    }

    const bool wroteSizes =
        WriteGraphicsInt(graphics, kGraphicsRenderWidth, layout.renderWidth) &&
        WriteGraphicsInt(graphics, kGraphicsRenderHeight, layout.renderHeight) &&
        WriteGraphicsInt(graphics, kGraphicsLogicalWidth, layout.logicalWidth) &&
        WriteGraphicsInt(graphics, kGraphicsLogicalHeight, layout.logicalHeight);
    bool wroteScale = true;
    if (scale != state.scale) {
        wroteScale = WriteBytes(graphics, kGraphicsGuiScale, &scale, sizeof(scale));
    }
    bool wroteFont = true;
    if (fontFlag >= 0) {
        const unsigned char flag = fontFlag != 0 ? 1 : 0;
        wroteFont = WriteBytes(graphics, kGraphicsFontFlag, &flag, sizeof(flag));
    }
    const enginefixes::TransformBlock transform =
        enginefixes::BuildTransformBlock(layout, scale);
    const bool wroteTransform =
        WriteBytes(graphics, kGraphicsTransform, transform.values, sizeof(transform.values));
    const enginefixes::ViewportFields viewport =
        enginefixes::BuildViewportFields(layout.renderWidth, layout.renderHeight);
    bool wroteViewport = true;
    if (state.viewportObject != nullptr) {
        wroteViewport =
            WriteBytes(state.viewportObject, 0, viewport.object, sizeof(viewport.object));
    }
    wroteViewport =
        wroteViewport && WriteBytes(state.renderer, kRendererViewport, viewport.renderer,
                                    sizeof(viewport.renderer));
    const bool wroteProjection = WriteProjectionMatrix(graphics, layout.renderWidth, layout.renderHeight);
    const bool wrotePresent =
        WritePresentSize(state.renderer, layout.renderWidth, layout.renderHeight);
    if (!wroteSizes || !wroteScale || !wroteFont || !wroteTransform || !wroteViewport ||
        !wroteProjection || !wrotePresent) {
        failure->step = !wroteSizes          ? "write render sizes"
                        : (!wroteScale || !wroteFont) ? "write gui scale"
                        : !wroteTransform    ? "write transforms"
                        : !wroteViewport     ? "write viewport"
                        : !wroteProjection   ? "write projection"
                                             : "write present parameters";
        failure->deviceReady = true;
        RestoreGraphicsLayout(graphics, state, saved);
        return false;
    }

    if (!ReleaseGraphicsResources(graphics) ||
        !SafeGraphicsOp(g_resizeEngine.releaseBackbuffer, graphics)) {
        failure->step = "release resources";
        long hr = 0;
        const bool deviceUsable =
            QueryDeviceCooperativeLevel(state.renderer, &hr) && hr == 0;
        failure->hr = hr;
        failure->deviceReady = deviceUsable;
        RestoreGraphicsLayout(graphics, state, saved);
        if (failure->deviceReady) {
            SafeGraphicsOp(g_resizeEngine.requeryBackbuffer, graphics);
            RecreateGraphicsResources(graphics);
        } else {
            WriteGraphicsByte(graphics, kGraphicsDeviceFlags, 0);
        }
        return false;
    }

    bool resetOk = false;
    const bool called = SafeResetDevice(g_resizeEngine.resetDevice, state.renderer, &resetOk);
    if (!called || !resetOk) {
        failure->step = called ? "device reset" : "device reset call";
        long hr = 0;
        const bool deviceUsable =
            QueryDeviceCooperativeLevel(state.renderer, &hr) && hr == 0;
        failure->hr = hr;
        failure->deviceReady = deviceUsable;
        RestoreGraphicsLayout(graphics, state, saved);
        if (failure->deviceReady) {
            SafeGraphicsOp(g_resizeEngine.requeryBackbuffer, graphics);
            RecreateGraphicsResources(graphics);
        } else {
            WriteGraphicsByte(graphics, kGraphicsDeviceFlags, 0);
        }
        return false;
    }

    // The device now has a backbuffer at the new size. The Graphics fields were
    // published first so the re-created managed resources see the new size.
    failure->layoutCommitted = true;
    SafeGraphicsOp(g_resizeEngine.requeryBackbuffer, graphics);
    const bool recreated = RecreateGraphicsResources(graphics);
    const bool appliedViewport = SafeGraphicsOp(g_resizeEngine.applyViewport, graphics);
    const bool wroteFlags = WriteGraphicsWord(graphics, kGraphicsDeviceFlags, 0x0101);
    if (!recreated || !appliedViewport || !wroteFlags) {
        failure->step = !recreated        ? "recreate resources"
                        : !appliedViewport ? "apply viewport"
                                           : "write device flags";
        failure->deviceReady = true;
        return false;
    }
    const RebuildOutcome outcome = RebuildFrontend(layout);
    if (rebuild != nullptr) *rebuild = outcome;
    if (outcome.status == RebuildStatus::FailedTeardown ||
        outcome.status == RebuildStatus::FailedBuild) {
        failure->step = outcome.status == RebuildStatus::FailedTeardown ? "rebuild teardown"
                                                                        : "rebuild build";
        failure->deviceReady = true;
        return true;
    }
    if (!ReflowRegisteredViews(graphics, outcome.rebuiltView, state.renderWidth,
                               state.renderHeight, layout.renderWidth, layout.renderHeight)) {
        failure->step = "update views";
        failure->deviceReady = true;
        return false;
    }
    return true;
}

void ResolveSdlGetWindowSize() {
    HMODULE sdl = GetModuleHandleA("SDL2.dll");
    if (sdl == nullptr) sdl = LoadLibraryA("SDL2.dll");
    if (sdl != nullptr) {
        g_getWindowSize =
            reinterpret_cast<SdlGetWindowSizeFn>(GetProcAddress(sdl, "SDL_GetWindowSize"));
    }
    if (g_getWindowSize == nullptr) {
        g_sdlResolveFailed = true;
        enginefixes::Log(kLogLevel_Error,
                         "window: SDL_GetWindowSize is unavailable - resize tracking stays inert");
    }
}

// Keeps the OS window at or above the render floor so the backbuffer never has
// to be larger than the client area. Called only once a windowed game frame is
// observed, so the launcher window is untouched.
void EnsureMinimumWindowSize() {
    void* window = ReadSlotPointer(g_sdlWindowSlot);
    if (window == nullptr || window == g_minSizeWindow) return;
    if (g_setWindowMinimumSize == nullptr && !g_sdlSetMinResolved) {
        g_sdlSetMinResolved = true;
        HMODULE sdl = GetModuleHandleA("SDL2.dll");
        if (sdl == nullptr) sdl = LoadLibraryA("SDL2.dll");
        if (sdl != nullptr) {
            g_setWindowMinimumSize = reinterpret_cast<SdlSetWindowMinimumSizeFn>(
                GetProcAddress(sdl, "SDL_SetWindowMinimumSize"));
        }
    }
    g_minSizeWindow = window;
    if (g_setWindowMinimumSize == nullptr) return;
    __try {
        g_setWindowMinimumSize(window, enginefixes::kMinRenderWidth,
                               enginefixes::kMinRenderHeight);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

void SampleClientSize() {
    if (g_getWindowSize == nullptr && !g_sdlResolveFailed) ResolveSdlGetWindowSize();
    if (g_getWindowSize == nullptr) return;

    void* window = ReadSlotPointer(g_sdlWindowSlot);
    if (window == nullptr) return;
    if (window != g_sampledWindow) {
        // A different SDL window (launcher to game): never apply the previous
        // window's size to the new one.
        g_sampledWindow = window;
        g_resizeCoordinator.Reset();
    }

    int width = 0;
    int height = 0;
    __try {
        g_getWindowSize(window, &width, &height);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return;
    }
    if (width <= 0 || height <= 0) return;
    const DpiQueryResult dpiQuery = SampleGameDpi();
    g_lastDpiQuery = dpiQuery;
    char monitor[32] = {};
    QueryGameMonitorDevice(monitor);
    g_resizeCoordinator.Observe(width, height, enginefixes::kMinRenderWidth,
                                enginefixes::kMinRenderHeight,
                                g_highDpiArmed ? dpiQuery.dpi : 0,
                                monitor[0] != '\0' ? monitor : nullptr);
}

// Re-reads the live SDL window, client size and DPI at the frame-ready seam so
// a pending target sampled from a different window or an old size/DPI is never
// applied. The in-process launcher owns a 1000x600 SDL window before the game
// app exists; its samples must not be applied to the game's Graphics after the
// real window replaces it. Returns true only when the pending sample still
// belongs to the current window, client size and DPI.
bool ValidatePendingSample() {
    if (g_getWindowSize == nullptr && !g_sdlResolveFailed) ResolveSdlGetWindowSize();
    if (g_getWindowSize == nullptr) return false;
    void* window = ReadSlotPointer(g_sdlWindowSlot);
    if (window == nullptr) return false;

    const bool sameWindow = window == g_sampledWindow;
    int width = 0;
    int height = 0;
    __try {
        g_getWindowSize(window, &width, &height);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    const DpiQueryResult dpiQuery = SampleGameDpi();
    g_lastDpiQuery = dpiQuery;
    if (!sameWindow) g_sampledWindow = window;
    char monitor[32] = {};
    QueryGameMonitorDevice(monitor);
    return g_resizeCoordinator.Revalidate(sameWindow, width, height,
                                          enginefixes::kMinRenderWidth,
                                          enginefixes::kMinRenderHeight,
                                          g_highDpiArmed ? dpiQuery.dpi : 0,
                                          monitor[0] != '\0' ? monitor : nullptr);
}

void LogRebuildOutcome(const RebuildOutcome& outcome, const enginefixes::ResizeLayout& layout,
                       float scale, int dpi) {
    if (outcome.status == RebuildStatus::InGameRebuilt) {
        enginefixes::Log(kLogLevel_Info,
                         "window: in-game HUD rebuilt at the new logical size");
    }
    if (outcome.status == RebuildStatus::InGameDeferred && !g_loggedInGameDeferred) {
        g_loggedInGameDeferred = true;
        enginefixes::Log(kLogLevel_Info,
                         "window: in-game HUD rebuild deferred; Graphics resized only");
    }
    if (outcome.status == RebuildStatus::BrowserDeferred && !g_loggedBrowserDeferred) {
        g_loggedBrowserDeferred = true;
        enginefixes::Log(kLogLevel_Info,
                         "window: main-menu UI rebuild deferred - Steam browser window is open; "
                         "Graphics resized only");
    }
    enginefixes::Log(kLogLevel_Info,
                     "window: ui rebuild %s render %dx%d logical %dx%d scale %.3f dpi %d "
                     "client %dx%d",
                     RebuildStatusName(outcome.status), layout.renderWidth, layout.renderHeight,
                     layout.logicalWidth, layout.logicalHeight, static_cast<double>(scale), dpi,
                     g_resizeCoordinator.observedClientWidth,
                     g_resizeCoordinator.observedClientHeight);
}

bool ActiveViewIsFrontend() {
    if (g_lastPumpView == nullptr) return false;
    void* vtable = nullptr;
    if (!SafeReadPointer(g_lastPumpView, 0, &vtable) || vtable == nullptr) return false;
    const std::uintptr_t imageBase =
        reinterpret_cast<std::uintptr_t>(GetModuleHandleA(nullptr));
    if (imageBase == 0) return false;
    return vtable == reinterpret_cast<void*>(imageBase + kFrontendVtableRva);
}

bool FrontendMenuSettled() {
    if (g_lastPumpView == nullptr || g_lastPumpView != g_pumpViewTracked) return false;
    if (g_pumpViewSinceMs == 0) return false;
    const unsigned long long now = GetTickCount64();
    if (now < g_pumpViewSinceMs) return false;
    return now - g_pumpViewSinceMs >= g_menuSettleMs &&
           g_pumpViewFrames >= g_menuSettleFrames;
}

void MaybeApplyPendingResize(void* graphics) {
    if (graphics == nullptr) return;
    if (!ValidatePendingSample()) return;
    if (!g_resizeCoordinator.Ready(enginefixes::kResizeStableSamples)) return;

    GraphicsResizeState state;
    if (!ReadGraphicsResizeState(graphics, &state)) return;
    if (state.renderWidth <= 0 || state.renderHeight <= 0) return;

    const int targetWidth = g_resizeCoordinator.targetWidth;
    const int targetHeight = g_resizeCoordinator.targetHeight;
    const int trackedDpi = g_resizeCoordinator.targetDpi;
    const std::string targetMonitor = g_resizeCoordinator.targetMonitor;
    const std::string appliedMonitorBefore = g_appliedMonitor;
    const bool monitorChanged =
        enginefixes::IsMonitorChange(g_appliedMonitor, targetMonitor);
    const int logDpi = trackedDpi > 0
                           ? trackedDpi
                           : (g_lastDpiQuery.dpi > 0 ? g_lastDpiQuery.dpi
                                                     : enginefixes::kDefaultDpi);

    // auto_refresh_rate follows the window monitor on every settled resize or
    // monitor move, before the mode check so borderless moves update the
    // setting too; ApplyAutoRefresh only writes and logs on an actual change.
    if (g_highDpiArmed && g_autoRefreshArmed) ApplyAutoRefreshFromWindowMonitor(true);

    if (!state.windowed || !state.dpWindowed) {
        // Fullscreen and borderless (and any foreign Graphics object) stay
        // untouched; remember the target so it does not fire later.
        if (!targetMonitor.empty()) g_appliedMonitor = targetMonitor;
        g_resizeCoordinator.MarkApplied(targetWidth, targetHeight, trackedDpi, targetMonitor);
        return;
    }

    EnsureMinimumWindowSize();

    bool dpiChanged = false;
    if (g_highDpiArmed && trackedDpi > 0) {
        if (g_appliedDpi <= 0) {
            g_appliedDpi = trackedDpi;
        } else if (trackedDpi != g_appliedDpi) {
            dpiChanged = true;
        }
    }

    if (targetWidth == state.renderWidth && targetHeight == state.renderHeight && !dpiChanged &&
        !monitorChanged) {
        if (!targetMonitor.empty()) g_appliedMonitor = targetMonitor;
        g_resizeCoordinator.MarkApplied(targetWidth, targetHeight, trackedDpi, targetMonitor);
        return;
    }

    long hr = 0;
    if (!QueryDeviceCooperativeLevel(state.renderer, &hr) || hr != 0) {
        if (!g_loggedDeviceBusy) {
            g_loggedDeviceBusy = true;
            enginefixes::Log(kLogLevel_Warn,
                             "window: resize to %dx%d waits for the device "
                             "(TestCooperativeLevel hr=0x%08lX)",
                             targetWidth, targetHeight, static_cast<unsigned long>(hr));
        }
        return;
    }
    g_loggedDeviceBusy = false;

    if (g_windowRebuild && g_rebuildIdsResolved && !g_rebuildDisabled &&
        ActiveViewIsFrontend() && !FrontendMenuSettled()) {
        if (!g_loggedMenuNotReady) {
            g_loggedMenuNotReady = true;
            enginefixes::Log(kLogLevel_Info,
                             "window: resize to %dx%d waits for the main menu to finish "
                             "opening",
                             targetWidth, targetHeight);
        }
        return;
    }

    float effectiveScale = state.scale;
    int fontFlag = -1;
    if (g_highDpiArmed && g_autoScaleArmed && trackedDpi > 0) {
        // auto_scale: re-derive the effective scale from the current monitor's
        // OS scaling on every committed resize settlement, not only when the
        // sampled DPI changed.
        void* settings = ReadGameGraphicsSettings();
        GraphicsSettingsSnapshot snapshot{};
        if (settings != nullptr && ReadGraphicsSettings(settings, &snapshot)) {
            const enginefixes::GuiScaleResult result = enginefixes::ComputeGuiScale(
                snapshot.user, trackedDpi, g_dpiScalePercent.load(std::memory_order_relaxed),
                snapshot.minScale, snapshot.maxScale, enginefixes::kMinLogicalWidth,
                enginefixes::kMinLogicalHeight, targetWidth, targetHeight);
            if (std::isfinite(result.scale) && result.scale > 0.0f) {
                effectiveScale = result.scale;
                fontFlag = result.scale >= snapshot.fontThreshold ? 1 : 0;
                LogGuiScaleApplied(result, snapshot,
                                   reinterpret_cast<std::uintptr_t>(g_gameHwnd),
                                   g_lastDpiQuery);
            } else {
                enginefixes::Log(kLogLevel_Warn,
                                 "window: dpi gui_scale recompute is unusable; keeping %.3f",
                                 static_cast<double>(state.scale));
            }
        } else {
            enginefixes::Log(kLogLevel_Warn,
                             "window: dpi gui_scale recompute skipped - GraphicsSettings "
                             "unavailable");
        }
    }

    const enginefixes::ResizeLayout layout =
        enginefixes::ComputeResizeLayout(targetWidth, targetHeight, effectiveScale);
    if (!layout.valid) {
        enginefixes::Log(kLogLevel_Error,
                         "window: resize to %dx%d skipped - Graphics gui_scale %.3f is unusable",
                         targetWidth, targetHeight, static_cast<double>(effectiveScale));
        g_resizeCoordinator.MarkFailed(targetWidth, targetHeight, trackedDpi, targetMonitor);
        return;
    }

    ResizeFailure failure;
    RebuildOutcome rebuild;
    if (ApplyResize(graphics, state, layout, effectiveScale, fontFlag, &rebuild, &failure)) {
        if (g_highDpiArmed && trackedDpi > 0) g_appliedDpi = trackedDpi;
        if (!targetMonitor.empty()) g_appliedMonitor = targetMonitor;
        g_resizeCoordinator.MarkApplied(targetWidth, targetHeight, trackedDpi, targetMonitor);
        g_loggedMenuNotReady = false;
        if (monitorChanged) {
            enginefixes::Log(kLogLevel_Info,
                             "window: monitor moved %s -> %s (scale %.3f, dpi %d) - refreshing "
                             "the UI",
                             appliedMonitorBefore.c_str(), targetMonitor.c_str(),
                             static_cast<double>(effectiveScale), logDpi);
        }
        enginefixes::Log(kLogLevel_Info,
                         "window: resized to %dx%d (logical %dx%d, scale %.3f, dpi %d, "
                         "client %dx%d)",
                         layout.renderWidth, layout.renderHeight, layout.logicalWidth,
                         layout.logicalHeight, static_cast<double>(effectiveScale), logDpi,
                         g_resizeCoordinator.observedClientWidth,
                         g_resizeCoordinator.observedClientHeight);
        LogRebuildOutcome(rebuild, layout, effectiveScale, logDpi);
    } else {
        g_resizeCoordinator.MarkFailed(targetWidth, targetHeight, trackedDpi, targetMonitor);
        if (failure.layoutCommitted) {
            if (g_highDpiArmed && trackedDpi > 0) g_appliedDpi = trackedDpi;
            enginefixes::Log(kLogLevel_Warn,
                             "window: resize to %dx%d committed but %s failed "
                             "(TestCooperativeLevel hr=0x%08lX, dpi %d, client %dx%d) - "
                             "keeping %dx%d",
                             targetWidth, targetHeight, failure.step,
                             static_cast<unsigned long>(failure.hr), logDpi,
                             g_resizeCoordinator.observedClientWidth,
                             g_resizeCoordinator.observedClientHeight, targetWidth,
                             targetHeight);
            if (rebuild.status != RebuildStatus::Disabled) {
                LogRebuildOutcome(rebuild, layout, effectiveScale, logDpi);
            }
        } else {
            enginefixes::Log(kLogLevel_Warn,
                             "window: resize to %dx%d failed at %s (TestCooperativeLevel "
                             "hr=0x%08lX, dpi %d, client %dx%d) - keeping %dx%d",
                             targetWidth, targetHeight, failure.step,
                             static_cast<unsigned long>(failure.hr), logDpi,
                             g_resizeCoordinator.observedClientWidth,
                             g_resizeCoordinator.observedClientHeight, state.renderWidth,
                             state.renderHeight);
        }
    }
}

// A gfx sprite object caches its 2D ortho matrix at construction (row x scale
// 2/renderWidth at +0x2b8, y scale 2/renderHeight at +0x2cc) from the render
// size of the Graphics it belongs to (Graphics* at +0x268). A render resize
// changes that size without rebuilding existing sprites, so refreshing the two
// scales from the sprite's live Graphics before it draws keeps the 2D layer on
// the current render grid.
void RefreshGfxSpriteProjection(void* sprite) {
    if (sprite == nullptr) return;
    __try {
        const auto* bytes = static_cast<const unsigned char*>(sprite);
        void* graphics = *reinterpret_cast<void* const*>(bytes + kGfxSpriteGraphics);
        if (graphics == nullptr) return;
        const auto* graphicsBytes = static_cast<const unsigned char*>(graphics);
        const int width = *reinterpret_cast<const int*>(graphicsBytes + kGraphicsRenderWidth);
        const int height = *reinterpret_cast<const int*>(graphicsBytes + kGraphicsRenderHeight);
        if (width <= 0 || height <= 0) return;
        auto* writable = static_cast<unsigned char*>(sprite);
        *reinterpret_cast<float*>(writable + kGfxSpriteOrthoX) =
            2.0f / static_cast<float>(width);
        *reinterpret_cast<float*>(writable + kGfxSpriteOrthoY) =
            2.0f / static_cast<float>(height);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

void RefreshPlainSpriteProjection(void* sprite) {
    if (sprite == nullptr) return;
    __try {
        const auto* bytes = static_cast<const unsigned char*>(sprite);
        void* graphics = *reinterpret_cast<void* const*>(bytes + kSpriteGraphics);
        if (graphics == nullptr) return;
        const auto* graphicsBytes = static_cast<const unsigned char*>(graphics);
        const int width = *reinterpret_cast<const int*>(graphicsBytes + kGraphicsRenderWidth);
        const int height = *reinterpret_cast<const int*>(graphicsBytes + kGraphicsRenderHeight);
        if (width <= 0 || height <= 0) return;
        auto* writable = static_cast<unsigned char*>(sprite);
        *reinterpret_cast<float*>(writable + kSpriteOrthoX) =
            2.0f / static_cast<float>(width);
        *reinterpret_cast<float*>(writable + kSpriteOrthoY) =
            2.0f / static_cast<float>(height);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

void SpriteDrawDetour(void* sprite, void* a2, void* a3, void* a4, unsigned int a5,
                      unsigned short a6, void* a7, int a8) {
    RefreshPlainSpriteProjection(sprite);
    const SpriteDrawFn original = g_spriteDrawOriginal;
    if (original != nullptr) original(sprite, a2, a3, a4, a5, a6, a7, a8);
}

void GfxSpriteDrawDetour(void* sprite, void* a2, void* a3, void* a4, unsigned int a5) {
    RefreshGfxSpriteProjection(sprite);
    const GfxSpriteDrawFn original = g_gfxSpriteDrawOriginal;
    if (original != nullptr) original(sprite, a2, a3, a4, a5);
}

// Resets the top-bar resource-row layout state to the constructor values so
// the per-tick layout pass re-applies once to the rebuilt top-bar elements.
// Run a couple of pump ticks after enter, once the rebuilt elements have been
// laid out for a frame; resetting inside enter makes the layout pass read
// unsettled element positions and leaves the resource icons off their columns.
bool ResetTopbarLayoutState(void* idler) {
    if (idler == nullptr) return false;
    const unsigned char zeroTopbarFlags[2] = {0, 0};
    if (!WriteBytes(idler, kIdlerTopbarState, zeroTopbarFlags, sizeof(zeroTopbarFlags))) {
        return false;
    }
    void* extBegin = nullptr;
    if (!SafeReadPointer(idler, kIdlerTopbarExtBegin, &extBegin)) return false;
    return SafeWritePointer(idler, kIdlerTopbarExtEnd, extBegin);
}

unsigned long long PumpDetour(void* view, void* mouseState, void* other) {
    ++g_pumpSerial;
    if (g_pendingTopbarResetView != nullptr) {
        if (g_pendingTopbarResetView != view) {
            g_pendingTopbarResetView = nullptr;
            g_pendingTopbarResetTicks = 0;
        } else if (--g_pendingTopbarResetTicks <= 0) {
            if (!ResetTopbarLayoutState(view)) {
                enginefixes::Log(kLogLevel_Warn,
                                 "window: topbar layout reset failed after the in-game HUD "
                                 "rebuild");
            }
            g_pendingTopbarResetView = nullptr;
        }
    }
    g_lastPumpView = view;
    if (view != g_pumpViewTracked) {
        g_pumpViewTracked = view;
        g_pumpViewSinceMs = GetTickCount64();
        g_pumpViewFrames = 0;
        g_loggedMenuNotReady = false;
    } else if (g_pumpViewFrames < 0xFFFFFFFFull) {
        ++g_pumpViewFrames;
    }
    const PumpFn original = g_pumpOriginal;
    const unsigned long long result =
        original != nullptr ? original(view, mouseState, other) : 0ull;
    SampleClientSize();
    SampleAutoRefreshRate();
    return result;
}

unsigned long long FrameReadyDetour(void* graphics) {
    const FrameReadyFn original = g_frameOriginal;
    if (original == nullptr) return 0ull;
    // A fault raised inside a detour is caught by the core hook guard's
    // first-chance VEH, which abandons the whole detour before the plugin's
    // __try/__except runs. The in-progress flag therefore stays set; seeing it
    // on a later pump tick means the previous attempt did not complete.
    // Reentrant calls within the same pump tick are skipped instead.
    if (g_inResize) {
        if (g_pumpSerial == g_resizePumpSerial) return original(graphics);
        g_inResize = false;
        if (!g_resizeAborted) {
            g_resizeAborted = true;
            g_rebuildDisabled = true;
            enginefixes::Log(kLogLevel_Error,
                             "window: previous resize attempt did not complete (a fault "
                             "aborted its detour inside the core hook guard) - resizing and "
                             "UI rebuild are disabled for this session");
        }
        return original(graphics);
    }
    if (!g_resizeAborted) {
        g_resizePumpSerial = g_pumpSerial;
        g_inResize = true;
        MaybeApplyPendingResize(graphics);
        g_inResize = false;
    }
    return original(graphics);
}

void ResetWindowState() {
    g_sdlWindowSlot = 0;
    g_getWindowSize = nullptr;
    g_setWindowMinimumSize = nullptr;
    g_sdlResolveFailed = false;
    g_sdlSetMinResolved = false;
    g_minSizeWindow = nullptr;
    g_sampledWindow = nullptr;
    g_pumpHook = ck2se::HookHandle{};
    g_frameHook = ck2se::HookHandle{};
    g_gfxSpriteDrawHook = ck2se::HookHandle{};
    g_spriteDrawHook = ck2se::HookHandle{};
    g_pumpOriginal = nullptr;
    g_frameOriginal = nullptr;
    g_gfxSpriteDrawOriginal = nullptr;
    g_spriteDrawOriginal = nullptr;
    g_resizableWindowArmed = false;
    g_resizeCoordinator.Reset();
    g_appliedMonitor.clear();
    g_inResize = false;
    g_pumpSerial = 0;
    g_resizePumpSerial = 0;
    g_resizeAborted = false;
    g_loggedDeviceBusy = false;
    g_pendingTopbarResetView = nullptr;
    g_pendingTopbarResetTicks = 0;
    g_resizeEngine = ResizeEngine{};
    g_lastPumpView = nullptr;
    g_windowRebuild = false;
    g_rebuildIdsResolved = false;
    g_pumpViewTracked = nullptr;
    g_pumpViewSinceMs = 0;
    g_pumpViewFrames = 0;
    g_menuSettleMs = kMenuSettleMs;
    g_menuSettleFrames = kMenuSettleFrames;
    g_loggedMenuNotReady = false;
    g_frontendBuild = nullptr;
    g_frontendTeardown = nullptr;
    g_tooltipOverlayFree = nullptr;
    g_idlerEnter = nullptr;
    g_idlerLeave = nullptr;
    ResetPromoSuppressionState();
    g_rebuildDisabled = false;
    g_loggedInGameDeferred = false;
    g_loggedBrowserDeferred = false;
    g_loggedFrontendRebuildSkipped = false;
    g_loggedUnknownView = false;
}

template <typename T>
bool ResolveTypedFunction(const Ck2seAddressLibraryInterface* addressLibrary, std::uint64_t id,
                          const char* role, T* out) {
    void* address = reinterpret_cast<void*>(addressLibrary->LookupByID(id));
    if (address == nullptr) {
        enginefixes::Log(kLogLevel_Error,
                         "window: CK2AL id %llu (%s) is missing - resizable window stays inert",
                         static_cast<unsigned long long>(id), role);
        return false;
    }
    *out = reinterpret_cast<T>(address);
    return true;
}

void InstallResizableWindow(const Ck2seTrampolineInterface* trampoline,
                            const Ck2seAddressLibraryInterface* addressLibrary,
                            bool windowRebuild) {
    ResetWindowState();
    const PluginHandle handle = g_handle.load(std::memory_order_relaxed);
    g_windowRebuild = windowRebuild;
    // Optional override for game-free tests (0 disables the settle wait).
    char settleEnv[32] = {};
    const DWORD settleLength = GetEnvironmentVariableA(
        "CK2SE_ENGINEFIXES_MENU_SETTLE_MS", settleEnv, static_cast<DWORD>(sizeof(settleEnv)));
    if (settleLength > 0 && settleLength < sizeof(settleEnv)) {
        unsigned long value = 0;
        bool valid = true;
        for (DWORD i = 0; i < settleLength; ++i) {
            if (settleEnv[i] < '0' || settleEnv[i] > '9' || value > 60000ul) {
                valid = false;
                break;
            }
            value = value * 10ul + static_cast<unsigned long>(settleEnv[i] - '0');
        }
        if (valid && value <= 60000ul) {
            g_menuSettleMs = value;
            if (value == 0) g_menuSettleFrames = 0;
        }
    }

    g_sdlWindowSlot = addressLibrary->LookupByID(kIdSdlWindow);
    if (g_sdlWindowSlot == 0) {
        enginefixes::Log(kLogLevel_Error,
                         "window: CK2AL data id %llu (sdl_window) is missing - resizable window "
                         "stays inert",
                         static_cast<unsigned long long>(kIdSdlWindow));
        ResetWindowState();
        return;
    }
    if (!ResolveTypedFunction(addressLibrary, kIdReleaseListEntry, "release_list_entry",
                              &g_resizeEngine.releaseListEntry) ||
        !ResolveTypedFunction(addressLibrary, kIdRecreateListEntry, "recreate_list_entry",
                              &g_resizeEngine.recreateListEntry) ||
        !ResolveTypedFunction(addressLibrary, kIdReleaseVectorEntry, "release_vector_entry",
                              &g_resizeEngine.releaseVectorEntry) ||
        !ResolveTypedFunction(addressLibrary, kIdRecreateVectorEntry, "recreate_vector_entry",
                              &g_resizeEngine.recreateVectorEntry) ||
        !ResolveTypedFunction(addressLibrary, kIdReleaseBackbuffer, "release_backbuffer",
                              &g_resizeEngine.releaseBackbuffer) ||
        !ResolveTypedFunction(addressLibrary, kIdResetDevice, "reset_device",
                              &g_resizeEngine.resetDevice) ||
        !ResolveTypedFunction(addressLibrary, kIdRequeryBackbuffer, "requery_backbuffer",
                              &g_resizeEngine.requeryBackbuffer) ||
        !ResolveTypedFunction(addressLibrary, kIdApplyViewport, "apply_viewport",
                              &g_resizeEngine.applyViewport) ||
        !ResolveTypedFunction(addressLibrary, kIdProjectionMatrix, "projection_matrix",
                              &g_resizeEngine.projectionMatrix)) {
        ResetWindowState();
        return;
    }

    if (windowRebuild) {
        struct RebuildId {
            std::uint64_t id;
            const char* role;
            void** slot;
            void* value;
        };
        RebuildId ids[] = {
            {kIdFrontendBuild, "frontend_build", &g_frontendBuild,
             reinterpret_cast<void*>(addressLibrary->LookupByID(kIdFrontendBuild))},
            {kIdFrontendTeardown, "frontend_teardown", &g_frontendTeardown,
             reinterpret_cast<void*>(addressLibrary->LookupByID(kIdFrontendTeardown))},
            {kIdTooltipOverlayFree, "tooltip_overlay_free", &g_tooltipOverlayFree,
             reinterpret_cast<void*>(addressLibrary->LookupByID(kIdTooltipOverlayFree))},
        };
        const RebuildId* missing = nullptr;
        for (const RebuildId& entry : ids) {
            if (entry.value == nullptr) {
                missing = &entry;
                break;
            }
        }
        if (missing == nullptr) {
            for (const RebuildId& entry : ids) *entry.slot = entry.value;
            g_rebuildIdsResolved = true;
        } else {
            enginefixes::Log(kLogLevel_Error,
                             "window: CK2AL id %llu (%s) is missing - ui rebuild disabled",
                             static_cast<unsigned long long>(missing->id), missing->role);
        }
        g_idlerEnter = reinterpret_cast<void*>(addressLibrary->LookupByID(kIdIdlerEnter));
        g_idlerLeave = reinterpret_cast<void*>(addressLibrary->LookupByID(kIdIdlerLeave));
        if (g_idlerEnter == nullptr || g_idlerLeave == nullptr) {
            enginefixes::Log(kLogLevel_Error,
                             "window: CK2AL id %llu/%llu (idler enter/leave) is missing - "
                             "in-game HUD rebuild disabled",
                             static_cast<unsigned long long>(kIdIdlerEnter),
                             static_cast<unsigned long long>(kIdIdlerLeave));
        }
    } else {
        enginefixes::Log(kLogLevel_Info,
                         "window: frontend rebuild is off - resize keeps the current UI");
    }

    if (!trampoline->InstallByID(handle, kIdEventPump, reinterpret_cast<void*>(&PumpDetour),
                                 &g_pumpHook)) {
        enginefixes::Log(kLogLevel_Error,
                         "window: event pump hook (id %llu) was refused - resizable window "
                         "stays inert",
                         static_cast<unsigned long long>(kIdEventPump));
        ResetWindowState();
        return;
    }
    g_pumpOriginal = ck2se::hook_original<PumpFn>(g_pumpHook);
    if (g_pumpOriginal == nullptr) {
        if (trampoline->Uninstall != nullptr) trampoline->Uninstall(handle, &g_pumpHook);
        g_pumpHook = ck2se::HookHandle{};
        enginefixes::Log(kLogLevel_Error,
                         "window: event pump hook (id %llu) has no trampoline - resizable "
                         "window stays inert",
                         static_cast<unsigned long long>(kIdEventPump));
        ResetWindowState();
        return;
    }

    if (!trampoline->InstallByID(handle, kIdFrameReady,
                                 reinterpret_cast<void*>(&FrameReadyDetour), &g_frameHook)) {
        if (trampoline->Uninstall != nullptr) trampoline->Uninstall(handle, &g_pumpHook);
        enginefixes::Log(kLogLevel_Error,
                         "window: frame-ready hook (id %llu) was refused - resizable window "
                         "stays inert",
                         static_cast<unsigned long long>(kIdFrameReady));
        ResetWindowState();
        return;
    }
    g_frameOriginal = ck2se::hook_original<FrameReadyFn>(g_frameHook);
    if (g_frameOriginal == nullptr) {
        if (trampoline->Uninstall != nullptr) {
            trampoline->Uninstall(handle, &g_frameHook);
            trampoline->Uninstall(handle, &g_pumpHook);
        }
        g_frameHook = ck2se::HookHandle{};
        g_pumpHook = ck2se::HookHandle{};
        g_pumpOriginal = nullptr;
        enginefixes::Log(kLogLevel_Error,
                         "window: frame-ready hook (id %llu) has no trampoline - resizable "
                         "window stays inert",
                         static_cast<unsigned long long>(kIdFrameReady));
        ResetWindowState();
        return;
    }

    if (!trampoline->InstallByID(handle, kIdGfxSpriteDraw,
                                 reinterpret_cast<void*>(&GfxSpriteDrawDetour),
                                 &g_gfxSpriteDrawHook)) {
        if (trampoline->Uninstall != nullptr) {
            trampoline->Uninstall(handle, &g_frameHook);
            trampoline->Uninstall(handle, &g_pumpHook);
        }
        g_frameHook = ck2se::HookHandle{};
        g_pumpHook = ck2se::HookHandle{};
        g_frameOriginal = nullptr;
        g_pumpOriginal = nullptr;
        enginefixes::Log(kLogLevel_Error,
                         "window: gfx sprite draw hook (id %llu) was refused - resizable "
                         "window stays inert",
                         static_cast<unsigned long long>(kIdGfxSpriteDraw));
        ResetWindowState();
        return;
    }
    g_gfxSpriteDrawOriginal = ck2se::hook_original<GfxSpriteDrawFn>(g_gfxSpriteDrawHook);
    if (g_gfxSpriteDrawOriginal == nullptr) {
        if (trampoline->Uninstall != nullptr) {
            trampoline->Uninstall(handle, &g_frameHook);
            trampoline->Uninstall(handle, &g_pumpHook);
            trampoline->Uninstall(handle, &g_gfxSpriteDrawHook);
        }
        g_frameHook = ck2se::HookHandle{};
        g_pumpHook = ck2se::HookHandle{};
        g_gfxSpriteDrawHook = ck2se::HookHandle{};
        g_frameOriginal = nullptr;
        g_pumpOriginal = nullptr;
        enginefixes::Log(kLogLevel_Error,
                         "window: gfx sprite draw hook (id %llu) has no trampoline - resizable "
                         "window stays inert",
                         static_cast<unsigned long long>(kIdGfxSpriteDraw));
        ResetWindowState();
        return;
    }

    if (!trampoline->InstallByID(handle, kIdSpriteDraw,
                                 reinterpret_cast<void*>(&SpriteDrawDetour), &g_spriteDrawHook)) {
        if (trampoline->Uninstall != nullptr) {
            trampoline->Uninstall(handle, &g_frameHook);
            trampoline->Uninstall(handle, &g_pumpHook);
            trampoline->Uninstall(handle, &g_gfxSpriteDrawHook);
        }
        g_frameHook = ck2se::HookHandle{};
        g_pumpHook = ck2se::HookHandle{};
        g_gfxSpriteDrawHook = ck2se::HookHandle{};
        g_frameOriginal = nullptr;
        g_pumpOriginal = nullptr;
        g_gfxSpriteDrawOriginal = nullptr;
        enginefixes::Log(kLogLevel_Error,
                         "window: sprite draw hook (id %llu) was refused - resizable "
                         "window stays inert",
                         static_cast<unsigned long long>(kIdSpriteDraw));
        ResetWindowState();
        return;
    }
    g_spriteDrawOriginal = ck2se::hook_original<SpriteDrawFn>(g_spriteDrawHook);
    if (g_spriteDrawOriginal == nullptr) {
        if (trampoline->Uninstall != nullptr) {
            trampoline->Uninstall(handle, &g_frameHook);
            trampoline->Uninstall(handle, &g_pumpHook);
            trampoline->Uninstall(handle, &g_gfxSpriteDrawHook);
            trampoline->Uninstall(handle, &g_spriteDrawHook);
        }
        g_frameHook = ck2se::HookHandle{};
        g_pumpHook = ck2se::HookHandle{};
        g_gfxSpriteDrawHook = ck2se::HookHandle{};
        g_spriteDrawHook = ck2se::HookHandle{};
        g_frameOriginal = nullptr;
        g_pumpOriginal = nullptr;
        g_gfxSpriteDrawOriginal = nullptr;
        enginefixes::Log(kLogLevel_Error,
                         "window: sprite draw hook (id %llu) has no trampoline - resizable "
                         "window stays inert",
                         static_cast<unsigned long long>(kIdSpriteDraw));
        ResetWindowState();
        return;
    }

    enginefixes::Log(kLogLevel_Info, "hooked: event pump (id %llu) at %p, trampoline %p",
                     static_cast<unsigned long long>(kIdEventPump), g_pumpHook.target,
                     g_pumpHook.trampoline);
    enginefixes::Log(kLogLevel_Info, "hooked: frame ready (id %llu) at %p, trampoline %p",
                     static_cast<unsigned long long>(kIdFrameReady), g_frameHook.target,
                     g_frameHook.trampoline);
    enginefixes::Log(kLogLevel_Info, "hooked: gfx sprite draw (id %llu) at %p, trampoline %p",
                     static_cast<unsigned long long>(kIdGfxSpriteDraw),
                     g_gfxSpriteDrawHook.target, g_gfxSpriteDrawHook.trampoline);
    enginefixes::Log(kLogLevel_Info, "hooked: sprite draw (id %llu) at %p, trampoline %p",
                     static_cast<unsigned long long>(kIdSpriteDraw), g_spriteDrawHook.target,
                     g_spriteDrawHook.trampoline);
    g_resizableWindowArmed = true;
    if (windowRebuild) InstallMenuPromoSuppression(trampoline);
    const char* rebuildState =
        !g_windowRebuild ? "off" : (g_rebuildIdsResolved ? "on" : "unavailable");
    enginefixes::Log(kLogLevel_Info,
                     "window: armed - windowed client resizes re-render at the new size "
                     "(minimum %dx%d, settled over %d pump samples; fullscreen and borderless "
                     "untouched; frontend rebuild %s)",
                     enginefixes::kMinRenderWidth, enginefixes::kMinRenderHeight,
                     enginefixes::kResizeStableSamples, rebuildState);
}

bool ReadWindowActiveFlag(unsigned char* out) {
    if (g_windowActiveFlag == 0 || out == nullptr) return false;
    bool ok = false;
    __try {
        *out = *reinterpret_cast<const unsigned char*>(g_windowActiveFlag);
        ok = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    return ok;
}

bool WriteWindowActiveFlag(unsigned char value) {
    if (g_windowActiveFlag == 0) return false;
    bool ok = false;
    __try {
        *reinterpret_cast<unsigned char*>(g_windowActiveFlag) = value;
        ok = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    return ok;
}

void LogEdgePanFaultOnce(const char* what) {
    if (g_loggedEdgePanFault) return;
    g_loggedEdgePanFault = true;
    enginefixes::Log(kLogLevel_Warn,
                     "edge_pan: window_active_flag %s - skipping the focus gate", what);
}

std::uint32_t ForegroundProcessId() {
    const HWND foreground = GetForegroundWindow();
    if (foreground == nullptr) return 0;
    DWORD processId = 0;
    if (GetWindowThreadProcessId(foreground, &processId) == 0) return 0;
    return static_cast<std::uint32_t>(processId);
}

bool GameWindowFocused() {
    return enginefixes::IsGameForeground(
        ForegroundProcessId(), static_cast<std::uint32_t>(GetCurrentProcessId()));
}

// The engine snapshots the camera's edge-pan rect once at view construction
// (FUN_140620170 from Graphics+0x1d8/+0x1dc). Re-sync it from the live render
// size before each camera update so resizes, UI rebuilds and new views all use
// the current bounds. Every failure leaves the engine fields untouched.
bool SyncCameraEdgeBounds(void* camera) {
    if (camera == nullptr) return false;
    const auto* cameraBytes = static_cast<const unsigned char*>(camera);
    if (!IsMemoryAccessible(cameraBytes, kCameraGraphics + sizeof(void*), false)) return false;
    void* graphics = nullptr;
    __try {
        graphics = *reinterpret_cast<void* const*>(cameraBytes + kCameraGraphics);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    if (graphics == nullptr) return false;
    const auto* graphicsBytes = static_cast<const unsigned char*>(graphics);
    if (!IsMemoryAccessible(graphicsBytes + kGraphicsRenderWidth, 8, false)) return false;
    int width = 0;
    int height = 0;
    __try {
        width = *reinterpret_cast<const int*>(graphicsBytes + kGraphicsRenderWidth);
        height = *reinterpret_cast<const int*>(graphicsBytes + kGraphicsRenderHeight);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    enginefixes::EdgeBounds bounds;
    if (!enginefixes::ComputeEdgeBounds(width, height, &bounds)) return false;
    auto* boundsBytes = const_cast<unsigned char*>(cameraBytes) + kCameraEdgeBounds;
    if (!IsMemoryAccessible(boundsBytes, sizeof(bounds), true)) return false;
    bool written = false;
    __try {
        std::memcpy(boundsBytes, &bounds, sizeof(bounds));
        written = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        written = false;
    }
    return written;
}

// The engine initialises a camera controller's base camera aspect once at
// construction (FUN_140620170 from Graphics+0x1d8/+0x1dc) and never refreshes
// it; each frame the controller camera is copied into the live view camera
// (FUN_140cd8fc0), so a resize leaves the map projection on the startup aspect
// even after the view is recreated at the new size. Before each camera update,
// align the controller base camera aspect with the Graphics render size and
// rebuild its projection matrix through the CK2AL projection builder. Every
// failure leaves the camera fields untouched.
bool SyncCameraAspect(void* camera) {
    if (camera == nullptr) return false;
    auto* bytes = static_cast<unsigned char*>(camera);
    if (!IsMemoryAccessible(bytes, kCameraGraphics + sizeof(void*), false)) return false;
    void* graphics = nullptr;
    __try {
        graphics = *reinterpret_cast<void* const*>(bytes + kCameraGraphics);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    if (graphics == nullptr) return false;
    const auto* graphicsBytes = static_cast<const unsigned char*>(graphics);
    if (!IsMemoryAccessible(graphicsBytes + kGraphicsRenderWidth, 8, false)) return false;
    int width = 0;
    int height = 0;
    __try {
        width = *reinterpret_cast<const int*>(graphicsBytes + kGraphicsRenderWidth);
        height = *reinterpret_cast<const int*>(graphicsBytes + kGraphicsRenderHeight);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    if (!IsMemoryAccessible(bytes + kCameraAspect, sizeof(float), true) ||
        !IsMemoryAccessible(bytes + kCameraOrtho, 1, false)) {
        return false;
    }
    float current = 0.0f;
    unsigned char ortho = 0;
    __try {
        current = *reinterpret_cast<const float*>(bytes + kCameraAspect);
        ortho = bytes[kCameraOrtho];
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    const enginefixes::CameraAspectUpdate update =
        enginefixes::ComputeCameraAspectUpdate(width, height, current);
    if (!update.valid) return false;
    if (!update.changed) return true;
    if (ortho != 0) return false;
    __try {
        *reinterpret_cast<float*>(bytes + kCameraAspect) = update.aspect;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    if (g_cameraProjection == nullptr) return true;
    void* baseCamera = bytes + kCameraBaseCamera;
    bool rebuilt = false;
    __try {
        g_cameraProjection(baseCamera, 0, 0.0f, 0.0f);
        rebuilt = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        rebuilt = false;
    }
    if (!rebuilt) {
        __try {
            *reinterpret_cast<float*>(bytes + kCameraAspect) = current;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
        return false;
    }
    enginefixes::Log(kLogLevel_Info, "window: camera aspect synced to render %dx%d (%.6f)",
                     width, height, static_cast<double>(update.aspect));
    return true;
}

// The engine's windowed mouse getter subtracts GetWindowRect(GetActiveWindow)
// with hard-coded decoration offsets; a maximized window's rect starts off
// screen, so the left screen edge never reaches the camera's left threshold.
// Map the hardware cursor through ScreenToClient on the game window while the
// engine's active-window cursor branch applies, falling back to the original
// getter on any failure. The synthetic CK2KEYBIND pointer hook sits upstream
// and bypasses this detour, so injected client coordinates stay untouched.
int* MouseGetterDetour(int* out) {
    const MouseGetterFn original = g_mouseGetterOriginal;
    if (out == nullptr) return original != nullptr ? original(out) : out;
    if (original == nullptr) return out;
    if (!g_edgePanPointerArmed) return original(out);
    unsigned char activeFlag = 0;
    if (!ReadWindowActiveFlag(&activeFlag) || activeFlag == 0) return original(out);
    HWND hwnd = g_gameHwnd != nullptr ? g_gameHwnd : GetActiveWindow();
    if (hwnd == nullptr) return original(out);
    POINT cursor{};
    if (!GetCursorPos(&cursor)) return original(out);
    const bool mapped = ScreenToClient(hwnd, &cursor) != FALSE;
    if (!enginefixes::ShouldUseClientPointer(true, true, true, mapped)) return original(out);
    if (!IsMemoryAccessible(out, 2 * sizeof(int), true)) return original(out);
    __try {
        out[0] = cursor.x;
        out[1] = cursor.y;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return original(out);
    }
    return out;
}

// The camera update reads keyboard arrow pan inside the window_active_flag
// branch together with the cursor edge pan (camera update 0x140620520 converts
// both inputs only while the flag is set). Clearing the flag to gate the cursor
// edge pan also kills keyboard pan while unfocused, so instead keep the flag set
// for the call (raising a clear flag) and widen the camera's edge rect for the
// call: the engine's edge tests can never fire, its keyboard pan still runs.
// disable_edge_panning=true applies the same edge-rect suppression in every
// window state, focused or unfocused, and fails closed when the flag byte is
// unreadable (the edge rect is still suppressed for the call).
// The bounds sync runs on every camera update, focused or not.
void CameraUpdateDetour(void* camera, void* keyboard, void* mouse, void* events, float delta) {
    const CameraUpdateFn original = g_cameraOriginal;
    if (original == nullptr) return;
    const bool boundsSynced = SyncCameraEdgeBounds(camera);
    SyncCameraAspect(camera);
    if (!g_edgePanFocusArmed && !g_disableEdgePanningArmed) {
        original(camera, keyboard, mouse, events, delta);
        return;
    }
    unsigned char activeFlag = 0;
    const bool flagReadable = ReadWindowActiveFlag(&activeFlag);
    if (!flagReadable) {
        LogEdgePanFaultOnce("is unreadable");
        if (!g_disableEdgePanningArmed) {
            original(camera, keyboard, mouse, events, delta);
            return;
        }
    }
    enginefixes::EdgePanGateDecision gate{};
    if (flagReadable) {
        gate = enginefixes::DecideEdgePanGate(g_edgePanFocusArmed, GameWindowFocused(),
                                              activeFlag != 0, g_disableEdgePanningArmed);
    } else {
        // disable_edge_panning with an unreadable flag: suppress the edge rect
        // without touching the flag state (fail-closed on cursor edge pan).
        gate.suppressEdges = true;
    }
    if (!gate.suppressEdges) {
        original(camera, keyboard, mouse, events, delta);
        return;
    }
    if (!boundsSynced) {
        // No writable camera edge rect: fall back to clearing the stale flag so
        // the gate still suppresses cursor edge pan.
        if (!flagReadable || activeFlag == 0) {
            original(camera, keyboard, mouse, events, delta);
            return;
        }
        if (!WriteWindowActiveFlag(0)) {
            LogEdgePanFaultOnce("is not writable");
            original(camera, keyboard, mouse, events, delta);
            return;
        }
        __try {
            original(camera, keyboard, mouse, events, delta);
        } __finally {
            WriteWindowActiveFlag(activeFlag);
        }
        return;
    }

    auto* boundsBytes = static_cast<unsigned char*>(camera) + kCameraEdgeBounds;
    enginefixes::EdgeBounds savedBounds{};
    bool haveBounds = false;
    __try {
        std::memcpy(&savedBounds, boundsBytes, sizeof(savedBounds));
        const enginefixes::EdgeBounds suppressed = enginefixes::SuppressedEdgeBounds();
        std::memcpy(boundsBytes, &suppressed, sizeof(suppressed));
        haveBounds = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        haveBounds = false;
    }
    if (!haveBounds) {
        original(camera, keyboard, mouse, events, delta);
        return;
    }
    bool flagRaised = false;
    if (gate.setActiveFlag) {
        if (!WriteWindowActiveFlag(1)) {
            LogEdgePanFaultOnce("is not writable");
            __try {
                std::memcpy(boundsBytes, &savedBounds, sizeof(savedBounds));
            } __except (EXCEPTION_EXECUTE_HANDLER) {
            }
            original(camera, keyboard, mouse, events, delta);
            return;
        }
        flagRaised = true;
    }
    __try {
        original(camera, keyboard, mouse, events, delta);
    } __finally {
        __try {
            std::memcpy(boundsBytes, &savedBounds, sizeof(savedBounds));
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
        if (flagRaised && gate.restoreActiveFlag) WriteWindowActiveFlag(activeFlag);
    }
}

void ResetEdgePanState() {
    g_cameraHook = ck2se::HookHandle{};
    g_cameraOriginal = nullptr;
    g_cameraProjection = nullptr;
    g_mouseGetterHook = ck2se::HookHandle{};
    g_mouseGetterOriginal = nullptr;
    g_windowActiveFlag = 0;
    g_edgePanFocusArmed = false;
    g_disableEdgePanningArmed = false;
    g_edgePanPointerArmed = false;
    g_loggedEdgePanFault = false;
}

void InstallEdgePanSupport(const Ck2seTrampolineInterface* trampoline,
                           const Ck2seAddressLibraryInterface* addressLibrary,
                           bool edgePanFocus, bool disableEdgePanning,
                           bool windowResizeActive) {
    ResetEdgePanState();
    const PluginHandle handle = g_handle.load(std::memory_order_relaxed);
    g_cameraProjection = reinterpret_cast<CameraProjectionFn>(
        addressLibrary->LookupByID(kIdCameraProjection));
    if (g_cameraProjection == nullptr) {
        enginefixes::Log(kLogLevel_Warn,
                         "edge_pan: CK2AL id %llu (camera_projection) is missing - camera "
                         "aspect stays synced without a projection rebuild",
                         static_cast<unsigned long long>(kIdCameraProjection));
    }
    g_windowActiveFlag = addressLibrary->LookupByID(kIdWindowActiveFlag);
    if (g_windowActiveFlag == 0) {
        enginefixes::Log(kLogLevel_Error,
                         "edge_pan: CK2AL data id %llu (window_active_flag) is missing - "
                         "edge-pan support stays inert",
                         static_cast<unsigned long long>(kIdWindowActiveFlag));
        return;
    }
    if (!trampoline->InstallByID(handle, kIdCameraUpdate,
                                 reinterpret_cast<void*>(&CameraUpdateDetour), &g_cameraHook)) {
        enginefixes::Log(kLogLevel_Error,
                         "edge_pan: camera update hook (id %llu) was refused - edge-pan support "
                         "stays inert",
                         static_cast<unsigned long long>(kIdCameraUpdate));
        ResetEdgePanState();
        return;
    }
    g_cameraOriginal = ck2se::hook_original<CameraUpdateFn>(g_cameraHook);
    if (g_cameraOriginal == nullptr) {
        if (trampoline->Uninstall != nullptr) trampoline->Uninstall(handle, &g_cameraHook);
        enginefixes::Log(kLogLevel_Error,
                         "edge_pan: camera update hook (id %llu) has no trampoline - edge-pan "
                         "support stays inert",
                         static_cast<unsigned long long>(kIdCameraUpdate));
        ResetEdgePanState();
        return;
    }
    g_edgePanFocusArmed = edgePanFocus;
    g_disableEdgePanningArmed = disableEdgePanning;
    enginefixes::Log(kLogLevel_Info, "hooked: camera update (id %llu) at %p, trampoline %p",
                     static_cast<unsigned long long>(kIdCameraUpdate), g_cameraHook.target,
                     g_cameraHook.trampoline);
    if (windowResizeActive) {
        if (!trampoline->InstallByID(handle, kIdMouseGetter,
                                     reinterpret_cast<void*>(&MouseGetterDetour),
                                     &g_mouseGetterHook)) {
            enginefixes::Log(kLogLevel_Warn,
                             "edge_pan: mouse getter hook (id %llu) was refused - pointer mapping "
                             "stays vanilla",
                             static_cast<unsigned long long>(kIdMouseGetter));
        } else {
            g_mouseGetterOriginal = ck2se::hook_original<MouseGetterFn>(g_mouseGetterHook);
            if (g_mouseGetterOriginal == nullptr) {
                if (trampoline->Uninstall != nullptr) {
                    trampoline->Uninstall(handle, &g_mouseGetterHook);
                }
                g_mouseGetterHook = ck2se::HookHandle{};
                enginefixes::Log(kLogLevel_Warn,
                                 "edge_pan: mouse getter hook (id %llu) has no trampoline - "
                                 "pointer mapping stays vanilla",
                                 static_cast<unsigned long long>(kIdMouseGetter));
            } else {
                g_edgePanPointerArmed = true;
                enginefixes::Log(kLogLevel_Info,
                                 "hooked: mouse getter (id %llu) at %p, trampoline %p",
                                 static_cast<unsigned long long>(kIdMouseGetter),
                                 g_mouseGetterHook.target, g_mouseGetterHook.trampoline);
            }
        }
    }
    if (g_disableEdgePanningArmed) {
        enginefixes::Log(kLogLevel_Info,
                         "edge_pan: armed - disable_edge_panning=on, cursor edge pan is "
                         "disabled in every window state (edge_pan_focus=%s), keyboard pan "
                         "stays active",
                         g_edgePanFocusArmed ? "on" : "off");
    } else if (g_edgePanFocusArmed) {
        enginefixes::Log(kLogLevel_Info,
                         "edge_pan: armed - cursor edge pan is gated while the game window is "
                         "not the foreground window");
    } else {
        enginefixes::Log(kLogLevel_Info,
                         "edge_pan: edge_pan_focus is off - focus gating disabled; edge-pan "
                         "bounds and pointer mapping stay active with resizable_window");
    }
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
                         "load: enginefixes config '%s' (high_dpi=%s, auto_scale=%s, "
                         "auto_refresh_rate=%s, dpi_scale_percent=%d, resizable_window=%s, "
                         "window_rebuild=%s, edge_pan_focus=%s, disable_edge_panning=%s)",
                         enginefixes::store::Utf8FromWide(configPath).c_str(),
                         config.highDpi ? "on" : "off", config.autoScale ? "on" : "off",
                         config.autoRefreshRate ? "on" : "off", config.dpiScalePercent,
                         config.resizableWindow ? "on" : "off",
                         config.windowRebuild ? "on" : "off",
                         config.edgePanFocus ? "on" : "off",
                         config.disableEdgePanning ? "on" : "off");
        if (config.highDpi) {
            ApplyProcessDpiAwareness();
            InstallHighDpiScaleHook(trampoline, addressLibrary, config.dpiScalePercent,
                                    config.autoScale, config.autoRefreshRate);
        } else {
            ResetHighDpiState();
            if (config.autoScale) {
                enginefixes::Log(kLogLevel_Info,
                                 "dpi: high_dpi is off - no DPI awareness call and no gui_scale "
                                 "hook (auto_scale=on is inactive without high_dpi)");
            } else {
                enginefixes::Log(kLogLevel_Info,
                                 "dpi: high_dpi is off - no DPI awareness call and no gui_scale "
                                 "hook (auto_scale=off)");
            }
            if (config.autoRefreshRate) {
                enginefixes::Log(kLogLevel_Info,
                                 "refresh: high_dpi is off - no Graphics constructor hook, "
                                 "auto_refresh_rate=on is inactive without high_dpi");
            } else {
                enginefixes::Log(kLogLevel_Info,
                                 "refresh: auto_refresh_rate is off - the game refreshRate is "
                                 "left untouched");
            }
        }
        if (config.resizableWindow) {
            InstallResizableWindow(trampoline, addressLibrary, config.windowRebuild);
        } else {
            ResetWindowState();
            enginefixes::Log(kLogLevel_Info,
                             "window: resizable_window is off - no resize hooks installed");
        }
        const bool windowResizeActive = config.resizableWindow && g_resizableWindowArmed;
        if (windowResizeActive || config.edgePanFocus || config.disableEdgePanning) {
            InstallEdgePanSupport(trampoline, addressLibrary, config.edgePanFocus,
                                  config.disableEdgePanning, windowResizeActive);
        } else {
            ResetEdgePanState();
            enginefixes::Log(kLogLevel_Info,
                             "edge_pan: edge_pan_focus is off - no edge-pan hook installed");
        }
        enginefixes::Log(kLogLevel_Info, "load: enginefixes ready");
        return true;
    } catch (...) {
        return false;
    }
}
