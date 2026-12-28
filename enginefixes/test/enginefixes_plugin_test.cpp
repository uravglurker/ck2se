// Game-free harness for enginefixes.dll: version data export, load refusals, ABI shape
// and load against a fake CK2SE interface host with config and log checks.
#include "ck2se_plugin_api.h"
#include "enginefixes_dpi.h"

#include <windows.h>
#include <tlhelp32.h>

#include <algorithm>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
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

int CountLogContaining(const std::string& needle) {
    int count = 0;
    for (const LogEntry& entry : g_logs) {
        if (entry.text.find(needle) != std::string::npos) ++count;
    }
    return count;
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
alignas(8) std::uintptr_t g_fakeSettingsSlotWords[4] = {};
alignas(8) unsigned char g_fakeActiveFlagStorage[8] = {};
bool g_badActiveFlagAddress = false;
bool g_useFakeSettingsSlot = false;

void* g_capturedGraphicsCtorDetour = nullptr;
int g_gfxTrampolineCalls = 0;
void* g_gfxTrampolineSelf = nullptr;
std::uintptr_t g_gfxTrampolineHwnd = 0;
void* g_gfxTrampolineSettings = nullptr;
float g_gfxTrampolineScale = 0.0f;
int g_gfxTrampolineWidth = 0;
int g_gfxTrampolineHeight = 0;
int g_gfxTrampolineRefreshBefore = 0;
int g_gfxTrampolinePostInitRefresh = -1;

void* FakeGraphicsCtorTrampoline(void* self, std::uintptr_t hwndLike, void* settings,
                                 void* param4) {
    (void)param4;
    ++g_gfxTrampolineCalls;
    g_gfxTrampolineSelf = self;
    g_gfxTrampolineHwnd = hwndLike;
    g_gfxTrampolineSettings = settings;
    g_gfxTrampolineScale = 0.0f;
    g_gfxTrampolineWidth = 0;
    g_gfxTrampolineHeight = 0;
    g_gfxTrampolineRefreshBefore = 0;
    if (settings != nullptr) {
        std::memcpy(&g_gfxTrampolineScale,
                    static_cast<const unsigned char*>(settings) + 0x70, sizeof(float));
        std::memcpy(&g_gfxTrampolineWidth,
                    static_cast<const unsigned char*>(settings) + 0x48, sizeof(int));
        std::memcpy(&g_gfxTrampolineHeight,
                    static_cast<const unsigned char*>(settings) + 0x4c, sizeof(int));
        std::memcpy(&g_gfxTrampolineRefreshBefore,
                    static_cast<const unsigned char*>(settings) + 0x54, sizeof(int));
        if (g_gfxTrampolinePostInitRefresh >= 0) {
            std::memcpy(static_cast<unsigned char*>(settings) + 0x54,
                        &g_gfxTrampolinePostInitRefresh, sizeof(int));
        }
    }
    return self;
}

void SetRefreshEnv(const char* value) {
    _putenv_s("CK2SE_ENGINEFIXES_REFRESH_HZ", value != nullptr ? value : "");
}

constexpr std::uint64_t kIdEventPump = 24172ull;
constexpr std::uint64_t kIdFrameReady = 22327ull;
constexpr std::uint64_t kIdGfxSpriteDraw = 24907ull;
constexpr std::uint64_t kIdSpriteDraw = 23207ull;
constexpr std::uint64_t kIdGraphicsCtor = 22291ull;
constexpr std::uint64_t kIdSdlWindow = 202273ull;
constexpr std::uint64_t kIdSystemSettings = 202274ull;
constexpr std::uint64_t kIdCameraUpdate = 11749ull;
constexpr std::uint64_t kIdCameraProjection = 23891ull;
constexpr std::uint64_t kIdMouseGetter = 23031ull;
constexpr std::uint64_t kIdWindowActiveFlag = 202271ull;
constexpr std::uint64_t kIdResetEngineId = 25029ull;
constexpr std::uint64_t kIdFrontendBuild = 13092ull;
constexpr std::uint64_t kIdFrontendTeardown = 13094ull;
constexpr std::uint64_t kIdTooltipOverlayFree = 22858ull;
constexpr std::uint64_t kIdStoreCloseAll = 22679ull;
constexpr std::uint64_t kIdStoreWindowOpener = 22693ull;
constexpr std::uint64_t kIdExtendBrowserWindow = 13329ull;
constexpr std::uint64_t kResizeEngineIds[] = {5576ull,  22351ull, 22350ull, 22352ull,
                                              22319ull, 25029ull, 22320ull, 22310ull,
                                              7558ull};
constexpr int kResizeEngineIdCount =
    static_cast<int>(sizeof(kResizeEngineIds) / sizeof(kResizeEngineIds[0]));
constexpr std::uint64_t kRebuildIds[] = {13092ull, 13094ull, 22858ull};
constexpr int kRebuildIdCount =
    static_cast<int>(sizeof(kRebuildIds) / sizeof(kRebuildIds[0]));
constexpr std::uint64_t kIdlerIds[] = {12088ull, 12092ull};
constexpr int kIdlerIdCount = static_cast<int>(sizeof(kIdlerIds) / sizeof(kIdlerIds[0]));

constexpr std::uintptr_t kFrontendVtableRva = 0x1064B80;
constexpr std::uintptr_t kWindowDefinitionVtableRva = 0x10E0750;
constexpr std::uintptr_t kWindowElementVtableRva = 0x10E7D80;
constexpr std::uintptr_t kSpecialWindowDefinitionVtableRva = 0x1059DC0;
constexpr std::uintptr_t kSpecialWindowElementVtableRva = 0x10599D0;
constexpr std::uintptr_t kWarIconBoxVtableRva = 0x10D84A0;
constexpr std::size_t kWarIconBoxWindowOffset = 0x88;
constexpr std::uintptr_t kWarOverviewVtableRva = 0x10D84B0;
constexpr std::size_t kWarOverviewWindowOffset = 0x48;
constexpr std::size_t kWarIconEntryBegin = 0x98;
constexpr std::size_t kWarIconEntryEnd = 0xa0;
constexpr std::size_t kWarIconEntryOverview = 0x10;
constexpr std::size_t kIdlerCombatController = 0x53f8;
constexpr std::uintptr_t kCombatControllerVtableRva = 0x1022068;
constexpr std::uintptr_t kFlankControllerVtableRva = 0x10D69C8;
constexpr std::size_t kCombatFlankLeftOffset = 0x278;
constexpr std::size_t kCombatFlankRightOffset = 0x280;
constexpr std::size_t kFlankWindowOffset = 0x38;
constexpr std::size_t kIdlerAlerts = 0x6708;
constexpr std::size_t kAlertControllerCountOffset = 0x04;
constexpr std::size_t kAlertControllerStepOffset = 0x08;
constexpr std::size_t kAlertEntryFirstWindow = 0x28;
constexpr std::size_t kAlertEntryStride = 0x508;
constexpr std::size_t kAlertEntryCount = 0x45;
constexpr std::size_t kAppMapContext = 0x208;
constexpr std::uintptr_t kMapIconContextVtableRva = 0x105A0C0;
constexpr std::size_t kMapIconVectorBegin = 0x258;
constexpr std::size_t kMapIconVectorEnd = 0x260;
constexpr std::size_t kMapIconCellOffsets[] = {0x438, 0x440, 0x448, 0x450, 0x458,
                                               0x460, 0x498, 0x4a8, 0x4b0};
constexpr int kMapIconFirstElementCells = 5;
constexpr int kMapIconCellCount =
    static_cast<int>(sizeof(kMapIconCellOffsets) / sizeof(kMapIconCellOffsets[0]));

struct FakeResizeHarness;
FakeResizeHarness* g_activeResizeHarness = nullptr;

void* g_capturedFrameDetour = nullptr;
void* g_capturedPumpDetour = nullptr;
int g_frameTrampolineCalls = 0;
void* g_frameTrampolineGraphics = nullptr;

unsigned long long FakeFrameReadyTrampoline(void* graphics) {
    ++g_frameTrampolineCalls;
    g_frameTrampolineGraphics = graphics;
    return 0x77ull;
}

unsigned long long FakePumpTrampoline(void* view, void* mouse, void* other) {
    (void)view;
    (void)mouse;
    (void)other;
    return 0ull;
}

void* g_capturedStoreOpenDetour = nullptr;
int g_storeOpenTrampolineCalls = 0;
void* g_storeOpenTrampolineStore = nullptr;
void* g_storeOpenTrampolineName = nullptr;
void* g_storeOpenTrampolineContext = nullptr;
void* g_storeOpenTrampolineResult = reinterpret_cast<void*>(0x5555);
void* FakeStoreOpenTrampoline(void* store, void* name, void* context) {
    ++g_storeOpenTrampolineCalls;
    g_storeOpenTrampolineStore = store;
    g_storeOpenTrampolineName = name;
    g_storeOpenTrampolineContext = context;
    return g_storeOpenTrampolineResult;
}

// Fake engine string (MSVC std::string layout) reader for the store openers and
// window child lookups the in-game rebuild calls during persistent window
// reopen.
void ReadFakeEngineString(void* name, char* out, std::size_t outSize) {
    if (out == nullptr || outSize == 0) return;
    out[0] = '\0';
    if (name == nullptr) return;
    const auto* bytes = static_cast<const unsigned char*>(name);
    std::uint64_t size = 0;
    std::uint64_t capacity = 0;
    std::memcpy(&size, bytes + 16, sizeof(size));
    std::memcpy(&capacity, bytes + 24, sizeof(capacity));
    const char* text = static_cast<const char*>(name);
    if (capacity >= 16) {
        void* heap = nullptr;
        std::memcpy(&heap, bytes, sizeof(heap));
        if (heap == nullptr) return;
        text = static_cast<const char*>(heap);
    }
    std::size_t length = static_cast<std::size_t>(size);
    if (length >= outSize) length = outSize - 1;
    std::memcpy(out, text, length);
    out[length] = '\0';
}

char g_lastStoreOpenName[32] = {};
void* g_storeOpenStore = nullptr;
void* g_storeOpenContext = nullptr;
int g_storeNamedOpenCalls = 0;
int g_storeContextOpenCalls = 0;
bool g_storeNamedOpenRaises = false;
bool g_storeContextOpenRaises = false;
void* g_storeNamedOpenResult = nullptr;
void* g_storeContextOpenResult = nullptr;

void* FakeStoreNamedOpen(void* store, void* name) {
    ++g_storeNamedOpenCalls;
    g_storeOpenStore = store;
    g_storeOpenContext = nullptr;
    ReadFakeEngineString(name, g_lastStoreOpenName, sizeof(g_lastStoreOpenName));
    if (g_storeNamedOpenRaises) RaiseException(0xC0000005u, 0, 0, nullptr);
    return g_storeNamedOpenResult;
}

void* FakeStoreContextOpen(void* store, void* name, void* context) {
    ++g_storeContextOpenCalls;
    g_storeOpenStore = store;
    g_storeOpenContext = context;
    ReadFakeEngineString(name, g_lastStoreOpenName, sizeof(g_lastStoreOpenName));
    if (g_storeContextOpenRaises) RaiseException(0xC0000005u, 0, 0, nullptr);
    return g_storeContextOpenResult;
}

struct FakeChildEntry {
    void* window = nullptr;
    int slot = 0;
    char name[32] = {};
    void* child = nullptr;
};
FakeChildEntry g_fakeChildren[24] = {};
int g_fakeChildCount = 0;
int g_fakeChildLookups = 0;

void AddFakeChild(void* window, int slot, const char* name, void* child) {
    if (g_fakeChildCount >= 24 || name == nullptr) return;
    FakeChildEntry& entry = g_fakeChildren[g_fakeChildCount++];
    entry.window = window;
    entry.slot = slot;
    entry.name[0] = '\0';
    const std::size_t length = std::strlen(name);
    const std::size_t copy = length < sizeof(entry.name) - 1 ? length : sizeof(entry.name) - 1;
    std::memcpy(entry.name, name, copy);
    entry.name[copy] = '\0';
    entry.child = child;
}

void* FakeWindowChildLookup(void* window, int slot, void* name) {
    ++g_fakeChildLookups;
    char text[32] = {};
    ReadFakeEngineString(name, text, sizeof(text));
    for (int i = 0; i < g_fakeChildCount; ++i) {
        const FakeChildEntry& entry = g_fakeChildren[i];
        if (entry.window == window && entry.slot == slot &&
            std::strcmp(entry.name, text) == 0) {
            return entry.child;
        }
    }
    return nullptr;
}

void* FakeWindowLookupByName(void* window, void* name) {
    return FakeWindowChildLookup(window, 0, name);
}

void* FakeWindowLookupByKey(void* window, void* name) {
    return FakeWindowChildLookup(window, 1, name);
}

void* FakeWindowLookupByList(void* window, void* name) {
    return FakeWindowChildLookup(window, 2, name);
}

alignas(8) void* g_fakeButtonDelegateVtable[32] = {};
int g_bindCalls = 0;
void* g_boundControls[16] = {};
void* g_boundDelegates[16] = {};
int g_buttonBindRaises = 0;

void FakeButtonBindDelegate(void* self, void* delegate) {
    ++g_bindCalls;
    if (g_bindCalls <= 16) {
        g_boundControls[g_bindCalls - 1] = self;
        g_boundDelegates[g_bindCalls - 1] = delegate;
    }
    if (g_buttonBindRaises != 0) RaiseException(0xC0000005u, 0, 0, nullptr);
}

alignas(8) void* g_fakeProvincesVtable[32] = {};
alignas(8) unsigned char g_fakeProvincesSubobject[8] = {};
int g_provincesRefreshes = 0;

void FakeProvincesRefresh(void*) { ++g_provincesRefreshes; }

void ResetPersistentWindowFakes() {
    g_lastStoreOpenName[0] = '\0';
    g_storeOpenStore = nullptr;
    g_storeOpenContext = nullptr;
    g_storeNamedOpenCalls = 0;
    g_storeContextOpenCalls = 0;
    g_storeNamedOpenRaises = false;
    g_storeContextOpenRaises = false;
    g_storeNamedOpenResult = nullptr;
    g_storeContextOpenResult = nullptr;
    g_fakeChildCount = 0;
    g_fakeChildLookups = 0;
    std::memset(g_fakeChildren, 0, sizeof(g_fakeChildren));
    g_bindCalls = 0;
    g_boundControls[0] = g_boundControls[1] = nullptr;
    std::memset(g_boundControls, 0, sizeof(g_boundControls));
    std::memset(g_boundDelegates, 0, sizeof(g_boundDelegates));
    g_buttonBindRaises = 0;
    g_provincesRefreshes = 0;
    std::memset(g_fakeProvincesSubobject, 0, sizeof(g_fakeProvincesSubobject));
    void* provincesVtable = g_fakeProvincesVtable;
    std::memcpy(g_fakeProvincesSubobject, &provincesVtable, sizeof(provincesVtable));
}

void* g_capturedExtendBrowserDetour = nullptr;
int g_extendBrowserTrampolineCalls = 0;
void* g_extendBrowserTrampolineController = nullptr;
void FakeExtendBrowserTrampoline(void* controller, void* a, void* b, void* c) {
    (void)a;
    (void)b;
    (void)c;
    ++g_extendBrowserTrampolineCalls;
    g_extendBrowserTrampolineController = controller;
}

void* g_capturedCameraDetour = nullptr;
int g_cameraTrampolineCalls = 0;
void* g_cameraTrampolineCamera = nullptr;
float g_cameraTrampolineDelta = 0.0f;
unsigned char g_cameraTrampolineFlag = 0xFF;
unsigned char* g_cameraFlagAddress = nullptr;
bool g_cameraCaptureBounds = false;
int g_cameraTrampolineBounds[4] = {0, 0, 0, 0};
int g_cameraProjectionCalls = 0;
void* g_cameraProjectionCamera = nullptr;
int g_cameraProjectionOrtho = -1;
bool g_cameraProjectionRaises = false;

void FakeCameraProjectionOp(void* camera, char ortho, float, float) {
    ++g_cameraProjectionCalls;
    g_cameraProjectionCamera = camera;
    g_cameraProjectionOrtho = static_cast<int>(ortho);
    if (g_cameraProjectionRaises) RaiseException(0xC0000005u, 0, 0, nullptr);
}

void FakeCameraUpdateTrampoline(void* camera, void* keyboard, void* mouse, void* events,
                                float delta) {
    (void)keyboard;
    (void)mouse;
    (void)events;
    ++g_cameraTrampolineCalls;
    g_cameraTrampolineCamera = camera;
    g_cameraTrampolineDelta = delta;
    g_cameraTrampolineFlag =
        g_cameraFlagAddress != nullptr ? *g_cameraFlagAddress : 0xFF;
    if (g_cameraCaptureBounds && camera != nullptr) {
        std::memcpy(g_cameraTrampolineBounds,
                    static_cast<const unsigned char*>(camera) + 0xac4, sizeof(int) * 4);
    }
}

void* g_capturedMouseGetterDetour = nullptr;
int g_mouseGetterTrampolineCalls = 0;
int g_mouseGetterTrampolineX = 0;
int g_mouseGetterTrampolineY = 0;
int* FakeMouseGetterTrampoline(int* out) {
    ++g_mouseGetterTrampolineCalls;
    if (out != nullptr) {
        out[0] = 77;
        out[1] = 88;
        g_mouseGetterTrampolineX = out[0];
        g_mouseGetterTrampolineY = out[1];
    }
    return out;
}

void FakeGraphicsOp(void*) {}
bool FakeResetDeviceOp(void*, void*, void*, void*) { return true; }
float* FakeProjectionMatrixOp(float* out, float, float, float, float) {
    if (out != nullptr) out[0] = 1.0f;
    return out;
}

int g_teardownCalls = 0;
int g_buildCalls = 0;
int g_tooltipFreeCalls = 0;
int g_closeAllCalls = 0;
int g_hideCalls = 0;
int g_killCalls = 0;
int g_callSequence[32] = {};
int g_callSequenceCount = 0;
void* g_lastHiddenElement = nullptr;
void* g_lastKilledWindow = nullptr;
void* g_killedWindows[48] = {};
int g_killedWindowCount = 0;
void* g_hiddenElements[48] = {};
int g_hiddenElementCount = 0;
bool g_teardownRaises = false;
bool g_buildRaises = false;
bool g_closeAllRaises = false;
bool g_hideRaises = false;
bool g_killRaises = false;
bool g_fakeBuildSkipsMenuSettings = false;
alignas(8) unsigned char g_fakeNewView[8] = {};
alignas(8) unsigned char g_fakeNewRoot[8] = {};
alignas(8) unsigned char g_fakeNewTooltip[8] = {};

void RecordCall(int kind) {
    if (g_callSequenceCount < 32) g_callSequence[g_callSequenceCount++] = kind;
}

void FakeTooltipOverlayFreeOp() {
    ++g_tooltipFreeCalls;
    RecordCall(5);
}

void FakeStoreCloseAllOp(void* store) {
    (void)store;
    ++g_closeAllCalls;
    RecordCall(2);
    if (g_closeAllRaises) RaiseException(0xC0000005u, 0, 0, nullptr);
}

void OnFakeFrontendTeardown(void* view);
void OnFakeFrontendBuild(void* view);

void FakeFrontendTeardownOp(void* view) {
    ++g_teardownCalls;
    RecordCall(3);
    if (g_teardownRaises) RaiseException(0xC0000005u, 0, 0, nullptr);
    if (view != nullptr) {
        OnFakeFrontendTeardown(view);
        *reinterpret_cast<void**>(static_cast<unsigned char*>(view) + 0x7a0) = nullptr;
        *reinterpret_cast<void**>(static_cast<unsigned char*>(view) + 0x1388) = nullptr;
        *reinterpret_cast<void**>(static_cast<unsigned char*>(view) + 0x5a8) = nullptr;
    }
}

void FakeFrontendBuildOp(void* view) {
    ++g_buildCalls;
    RecordCall(4);
    if (g_buildRaises) RaiseException(0xC0000005u, 0, 0, nullptr);
    if (view != nullptr) {
        *reinterpret_cast<void**>(static_cast<unsigned char*>(view) + 0x7a0) = g_fakeNewView;
        *reinterpret_cast<void**>(static_cast<unsigned char*>(view) + 0x1388) = g_fakeNewRoot;
        *reinterpret_cast<void**>(static_cast<unsigned char*>(view) + 0x5a8) = g_fakeNewTooltip;
        OnFakeFrontendBuild(view);
    }
}

void FakeHideElementOp(void* element) {
    ++g_hideCalls;
    g_lastHiddenElement = element;
    if (g_hiddenElementCount < 48) g_hiddenElements[g_hiddenElementCount++] = element;
    RecordCall(0);
    if (g_hideRaises) RaiseException(0xC0000005u, 0, 0, nullptr);
}

void FakeKillWindowOp(void* window) {
    ++g_killCalls;
    g_lastKilledWindow = window;
    if (g_killedWindowCount < 48) g_killedWindows[g_killedWindowCount++] = window;
    RecordCall(1);
    // The engine window kill marks the embedded element dying (window+0x84).
    if (window != nullptr) static_cast<unsigned char*>(window)[0x84] |= 0x80;
    if (g_killRaises) RaiseException(0xC0000005u, 0, 0, nullptr);
}

int g_idlerEnterCalls = 0;
int g_idlerLeaveCalls = 0;
bool g_idlerLeaveRaises = false;
bool g_idlerEnterRaises = false;
void* g_idlerNewRoot = nullptr;
void* g_idlerNewMapView = nullptr;
void (*g_fakeIdlerEnterExtra)(void* idler) = nullptr;
void* g_leaveSawMenuBanner = reinterpret_cast<void*>(1);
void* g_leaveSawFarObject = reinterpret_cast<void*>(1);
void* g_enterSawRoot = reinterpret_cast<void*>(1);
void* g_enterSawControllersEnd = reinterpret_cast<void*>(1);
void* g_enterSawTopbarState = reinterpret_cast<void*>(1);
void* g_enterSawDateCache = reinterpret_cast<void*>(1);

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
    g_useFakeSettingsSlot = false;
    g_fakeDataSlot = 0;
    g_badActiveFlagAddress = false;
    std::memset(g_fakeSettingsSlotWords, 0, sizeof(g_fakeSettingsSlotWords));
    g_capturedGraphicsCtorDetour = nullptr;
    g_gfxTrampolineCalls = 0;
    g_gfxTrampolineSelf = nullptr;
    g_gfxTrampolineHwnd = 0;
    g_gfxTrampolineSettings = nullptr;
    g_gfxTrampolineScale = 0.0f;
    g_gfxTrampolineWidth = 0;
    g_gfxTrampolineHeight = 0;
    g_gfxTrampolineRefreshBefore = 0;
    g_gfxTrampolinePostInitRefresh = -1;
    g_capturedFrameDetour = nullptr;
    g_capturedPumpDetour = nullptr;
    g_frameTrampolineCalls = 0;
    g_frameTrampolineGraphics = nullptr;
    g_capturedStoreOpenDetour = nullptr;
    g_storeOpenTrampolineCalls = 0;
    g_storeOpenTrampolineStore = nullptr;
    g_storeOpenTrampolineName = nullptr;
    g_storeOpenTrampolineContext = nullptr;
    g_storeOpenTrampolineResult = reinterpret_cast<void*>(0x5555);
    g_capturedExtendBrowserDetour = nullptr;
    g_extendBrowserTrampolineCalls = 0;
    g_extendBrowserTrampolineController = nullptr;
    g_capturedCameraDetour = nullptr;
    g_cameraTrampolineCalls = 0;
    g_cameraTrampolineCamera = nullptr;
    g_cameraTrampolineDelta = 0.0f;
    g_cameraTrampolineFlag = 0xFF;
    g_cameraCaptureBounds = false;
    g_cameraTrampolineBounds[0] = g_cameraTrampolineBounds[1] = 0;
    g_cameraTrampolineBounds[2] = g_cameraTrampolineBounds[3] = 0;
    g_cameraProjectionCalls = 0;
    g_cameraProjectionCamera = nullptr;
    g_cameraProjectionOrtho = -1;
    g_cameraProjectionRaises = false;
    g_cameraFlagAddress = &g_fakeActiveFlagStorage[0];
    std::memset(g_fakeActiveFlagStorage, 0, sizeof(g_fakeActiveFlagStorage));
    g_capturedMouseGetterDetour = nullptr;
    g_mouseGetterTrampolineCalls = 0;
    g_mouseGetterTrampolineX = 0;
    g_mouseGetterTrampolineY = 0;
    g_teardownCalls = 0;
    g_buildCalls = 0;
    g_tooltipFreeCalls = 0;
    g_closeAllCalls = 0;
    g_hideCalls = 0;
    g_killCalls = 0;
    g_callSequenceCount = 0;
    std::memset(g_callSequence, 0, sizeof(g_callSequence));
    g_lastHiddenElement = nullptr;
    g_lastKilledWindow = nullptr;
    g_killedWindowCount = 0;
    g_hiddenElementCount = 0;
    std::memset(g_killedWindows, 0, sizeof(g_killedWindows));
    std::memset(g_hiddenElements, 0, sizeof(g_hiddenElements));
    g_teardownRaises = false;
    g_buildRaises = false;
    g_closeAllRaises = false;
    g_hideRaises = false;
    g_killRaises = false;
    g_fakeBuildSkipsMenuSettings = false;
    g_activeResizeHarness = nullptr;
    g_idlerEnterCalls = 0;
    g_idlerLeaveCalls = 0;
    g_idlerLeaveRaises = false;
    g_idlerEnterRaises = false;
    g_idlerNewRoot = nullptr;
    g_idlerNewMapView = nullptr;
    g_fakeIdlerEnterExtra = nullptr;
    g_leaveSawMenuBanner = reinterpret_cast<void*>(1);
    g_leaveSawFarObject = reinterpret_cast<void*>(1);
    g_enterSawRoot = reinterpret_cast<void*>(1);
    g_enterSawControllersEnd = reinterpret_cast<void*>(1);
    g_enterSawTopbarState = reinterpret_cast<void*>(1);
    g_enterSawDateCache = reinterpret_cast<void*>(1);
    ResetPersistentWindowFakes();
}

std::uintptr_t g_mainModuleBase = 0;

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
                : (id == kIdGraphicsCtor
                       ? reinterpret_cast<void*>(&FakeGraphicsCtorTrampoline)
                       : (id == kIdFrameReady
                              ? reinterpret_cast<void*>(&FakeFrameReadyTrampoline)
                              : (id == kIdEventPump
                                     ? reinterpret_cast<void*>(&FakePumpTrampoline)
                                     : (id == kIdCameraUpdate
                                            ? reinterpret_cast<void*>(
                                                  &FakeCameraUpdateTrampoline)
                                            : (id == kIdMouseGetter
                                                   ? reinterpret_cast<void*>(
                                                         &FakeMouseGetterTrampoline)
                                                   : (id == kIdStoreWindowOpener
                                                          ? reinterpret_cast<void*>(
                                                                &FakeStoreOpenTrampoline)
                                                          : (id == kIdExtendBrowserWindow
                                                                 ? reinterpret_cast<void*>(
                                                                       &FakeExtendBrowserTrampoline)
                                                                 : reinterpret_cast<void*>(
                                                                       static_cast<std::uintptr_t>(
                                                                           0x20000ull + id)))))))));
        out->id = id;
        out->token = ++g_hookToken;
        out->reserved = 0;
    }
    if (id == kIdGraphicsCtor) g_capturedGraphicsCtorDetour = detour;
    if (id == kIdFrameReady) g_capturedFrameDetour = detour;
    if (id == kIdEventPump) g_capturedPumpDetour = detour;
    if (id == kIdCameraUpdate) g_capturedCameraDetour = detour;
    if (id == kIdMouseGetter) g_capturedMouseGetterDetour = detour;
    if (id == kIdStoreWindowOpener) g_capturedStoreOpenDetour = detour;
    if (id == kIdExtendBrowserWindow) g_capturedExtendBrowserDetour = detour;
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
    if (id == g_deniedDataId) return 0;
    if (id == kIdSdlWindow) return reinterpret_cast<std::uintptr_t>(&g_fakeDataSlot);
    if (id == kIdWindowActiveFlag) {
        return g_badActiveFlagAddress
                   ? static_cast<std::uintptr_t>(0x10)
                   : reinterpret_cast<std::uintptr_t>(&g_fakeActiveFlagStorage[0]);
    }
    if (id == kIdSystemSettings) {
        return g_useFakeSettingsSlot
                   ? reinterpret_cast<std::uintptr_t>(&g_fakeSettingsSlotWords[0])
                   : reinterpret_cast<std::uintptr_t>(&g_fakeDataSlot);
    }
    if (id == kIdFrontendBuild) {
        return reinterpret_cast<std::uintptr_t>(&FakeFrontendBuildOp);
    }
    if (id == kIdFrontendTeardown) {
        return reinterpret_cast<std::uintptr_t>(&FakeFrontendTeardownOp);
    }
    if (id == kIdTooltipOverlayFree) {
        return reinterpret_cast<std::uintptr_t>(&FakeTooltipOverlayFreeOp);
    }
    if (id == kIdStoreCloseAll) {
        return reinterpret_cast<std::uintptr_t>(&FakeStoreCloseAllOp);
    }
    if (id == 25029ull) {
        return reinterpret_cast<std::uintptr_t>(&FakeResetDeviceOp);
    }
    if (id == kIdlerIds[0]) return g_mainModuleBase + 0x661910;
    if (id == kIdlerIds[1]) return g_mainModuleBase + 0x667DD0;
    if (id == 7558ull) {
        return reinterpret_cast<std::uintptr_t>(&FakeProjectionMatrixOp);
    }
    if (id == kIdCameraProjection) {
        return reinterpret_cast<std::uintptr_t>(&FakeCameraProjectionOp);
    }
    for (int i = 0; i < kResizeEngineIdCount; ++i) {
        if (id == kResizeEngineIds[i]) {
            return reinterpret_cast<std::uintptr_t>(&FakeGraphicsOp);
        }
    }
    return 0;
}
PluginHandle FakeGetPluginHandle() { return 7; }

using FakeSdlSetSizeFn = void (*)(int, int);
using FakeSdlGetMinimumSizeFn = void (*)(int*, int*);
using FakeSdlGetPositionFn = void (*)(int*, int*);
using FakeSdlGetCountersFn = void (*)(int*, int*);
using FakeSdlResetCountersFn = void (*)();
FakeSdlSetSizeFn g_fakeSdlSetSize = nullptr;
FakeSdlGetMinimumSizeFn g_fakeSdlGetMinimumSize = nullptr;
FakeSdlGetMinimumSizeFn g_fakeSdlGetSize = nullptr;
FakeSdlGetPositionFn g_fakeSdlGetPosition = nullptr;
FakeSdlGetCountersFn g_fakeSdlGetCounters = nullptr;
FakeSdlResetCountersFn g_fakeSdlResetCounters = nullptr;

void PutPtr(void* base, std::size_t offset, void* value) {
    std::memcpy(static_cast<unsigned char*>(base) + offset, &value, sizeof(value));
}
void PutInt(void* base, std::size_t offset, int value) {
    std::memcpy(static_cast<unsigned char*>(base) + offset, &value, sizeof(value));
}
void PutFloat(void* base, std::size_t offset, float value) {
    std::memcpy(static_cast<unsigned char*>(base) + offset, &value, sizeof(value));
}
void PutByte(void* base, std::size_t offset, unsigned char value) {
    static_cast<unsigned char*>(base)[offset] = value;
}
int GetInt(const void* base, std::size_t offset) {
    int value = 0;
    std::memcpy(&value, static_cast<const unsigned char*>(base) + offset, sizeof(value));
    return value;
}
float GetFloat(const void* base, std::size_t offset) {
    float value = 0.0f;
    std::memcpy(&value, static_cast<const unsigned char*>(base) + offset, sizeof(value));
    return value;
}
void* GetPtr(const void* base, std::size_t offset) {
    void* value = nullptr;
    std::memcpy(&value, static_cast<const unsigned char*>(base) + offset, sizeof(value));
    return value;
}
unsigned char GetByte(const void* base, std::size_t offset) {
    return static_cast<const unsigned char*>(base)[offset];
}

void FakeIdlerLeaveOp(void* idler) {
    ++g_idlerLeaveCalls;
    RecordCall(6);
    if (idler != nullptr) {
        g_leaveSawMenuBanner = GetPtr(idler, 0x6620);
        g_leaveSawFarObject = GetPtr(idler, 0x2600);
    }
    if (g_idlerLeaveRaises) RaiseException(0xC0000005u, 0, 0, nullptr);
    if (idler != nullptr) {
        // The engine's leave kills the HUD root and releases the view; the
        // rebuild must clear the dead pointers before the enter call.
        PutPtr(idler, 0x5388, nullptr);
        PutPtr(idler, 0x57d0, nullptr);
    }
}

void FakeIdlerEnterOp(void* idler) {
    ++g_idlerEnterCalls;
    RecordCall(7);
    if (idler != nullptr) {
        g_enterSawRoot = GetPtr(idler, 0x5388);
        g_enterSawControllersEnd = GetPtr(idler, 0x3340);
        g_enterSawTopbarState = reinterpret_cast<void*>(static_cast<std::uintptr_t>(
            GetByte(idler, 0x6a48) | (GetByte(idler, 0x6a49) << 8)));
        g_enterSawDateCache = reinterpret_cast<void*>(static_cast<std::uintptr_t>(
            GetInt(idler, 0x57c8)));
    }
    if (g_idlerEnterRaises) RaiseException(0xC0000005u, 0, 0, nullptr);
    if (idler != nullptr) {
        PutPtr(idler, 0x57d0, g_idlerNewMapView);
        PutPtr(idler, 0x5388, g_idlerNewRoot);
        // The engine's enter clears the lazily created combat controller slot.
        PutPtr(idler, kIdlerCombatController, nullptr);
        if (g_fakeIdlerEnterExtra != nullptr) g_fakeIdlerEnterExtra(idler);
    }
}

long FakeTestCooperativeLevel(void*) { return 0; }
alignas(8) void* g_deviceVtable[8] = {};
alignas(8) void* g_fakeStoreVtable[32] = {};
alignas(8) void* g_fakeWindowVtable[32] = {};
alignas(8) void* g_fakeElementVtable[32] = {};
void* g_fakeVtableMapping = nullptr;
void* g_fakeIdlerVtableMapping = nullptr;
void* g_fakeIdlerCodeMapping = nullptr;
void* g_fakeWindowElementVtableMapping = nullptr;

bool WritePointerAt(std::uintptr_t address, void* value) {
    bool ok = false;
    __try {
        *reinterpret_cast<void**>(address) = value;
        ok = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    return ok;
}

bool SetFakeFrontendVtable(void* build, void* teardown) {
    if (g_mainModuleBase == 0) return false;
    const std::uintptr_t vtable = g_mainModuleBase + kFrontendVtableRva;
    return WritePointerAt(vtable + 0x20, build) && WritePointerAt(vtable + 0x28, teardown);
}

void InitFakeEngineVtables() {
    g_deviceVtable[3] = reinterpret_cast<void*>(&FakeTestCooperativeLevel);
    g_fakeStoreVtable[0x50 / sizeof(void*)] = reinterpret_cast<void*>(&FakeStoreNamedOpen);
    g_fakeStoreVtable[0x58 / sizeof(void*)] = reinterpret_cast<void*>(&FakeStoreContextOpen);
    g_fakeWindowVtable[0x78 / sizeof(void*)] = reinterpret_cast<void*>(&FakeWindowLookupByName);
    g_fakeWindowVtable[0x90 / sizeof(void*)] = reinterpret_cast<void*>(&FakeWindowLookupByKey);
    g_fakeWindowVtable[0x110 / sizeof(void*)] = reinterpret_cast<void*>(&FakeWindowLookupByList);
    g_fakeWindowVtable[0xb0 / sizeof(void*)] = reinterpret_cast<void*>(&FakeKillWindowOp);
    g_fakeElementVtable[0x78 / sizeof(void*)] = reinterpret_cast<void*>(&FakeHideElementOp);
    g_fakeButtonDelegateVtable[0x08 / sizeof(void*)] =
        reinterpret_cast<void*>(&FakeButtonBindDelegate);
    g_fakeProvincesVtable[0x70 / sizeof(void*)] =
        reinterpret_cast<void*>(&FakeProvincesRefresh);
    PutPtr(g_fakeProvincesSubobject, 0, g_fakeProvincesVtable);
    g_mainModuleBase = reinterpret_cast<std::uintptr_t>(GetModuleHandleA(nullptr));
    if (g_mainModuleBase != 0) {
        const std::uintptr_t vtable = g_mainModuleBase + kFrontendVtableRva;
        const std::uintptr_t allocationBase = vtable & ~static_cast<std::uintptr_t>(0xFFFF);
        g_fakeVtableMapping =
            VirtualAlloc(reinterpret_cast<void*>(allocationBase), 0x10000,
                         MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    }
    SetFakeFrontendVtable(reinterpret_cast<void*>(&FakeFrontendBuildOp),
                          reinterpret_cast<void*>(&FakeFrontendTeardownOp));
    if (g_mainModuleBase != 0) {
        const std::uintptr_t idlerVtable = g_mainModuleBase + 0x105AA20;
        const std::uintptr_t subobjectVtable = g_mainModuleBase + 0x105B468;
        const std::uintptr_t allocationBase = idlerVtable & ~static_cast<std::uintptr_t>(0xFFFF);
        g_fakeIdlerVtableMapping =
            VirtualAlloc(reinterpret_cast<void*>(allocationBase), 0x10000,
                         MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        const std::uintptr_t enterAddress = g_mainModuleBase + 0x661910;
        const std::uintptr_t leaveAddress = g_mainModuleBase + 0x667DD0;
        const std::uintptr_t codeBase = enterAddress & ~static_cast<std::uintptr_t>(0xFFFF);
        g_fakeIdlerCodeMapping = VirtualAlloc(reinterpret_cast<void*>(codeBase), 0x10000,
                                              MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
        if (g_fakeIdlerVtableMapping != nullptr && g_fakeIdlerCodeMapping != nullptr) {
            const auto writeStub = [](std::uintptr_t at, void* target) {
                unsigned char stub[12] = {0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0};
                std::memcpy(stub + 2, &target, sizeof(target));
                std::memcpy(reinterpret_cast<void*>(at), stub, sizeof(stub));
                FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(at),
                                      sizeof(stub));
            };
            writeStub(enterAddress, reinterpret_cast<void*>(&FakeIdlerEnterOp));
            writeStub(leaveAddress, reinterpret_cast<void*>(&FakeIdlerLeaveOp));
            WritePointerAt(idlerVtable + 0x20, reinterpret_cast<void*>(enterAddress));
            WritePointerAt(idlerVtable + 0x28, reinterpret_cast<void*>(leaveAddress));
            WritePointerAt(subobjectVtable,
                           reinterpret_cast<void*>(g_mainModuleBase + 0x68A440));
        }
        const std::uintptr_t elementVtable = g_mainModuleBase + kWindowElementVtableRva;
        const std::uintptr_t elementAllocationBase =
            elementVtable & ~static_cast<std::uintptr_t>(0xFFFF);
        g_fakeWindowElementVtableMapping =
            VirtualAlloc(reinterpret_cast<void*>(elementAllocationBase), 0x10000,
                         MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        if (g_fakeWindowElementVtableMapping != nullptr) {
            WritePointerAt(elementVtable + 0x78, reinterpret_cast<void*>(&FakeHideElementOp));
        }
        if (g_fakeIdlerVtableMapping != nullptr) {
            WritePointerAt(g_mainModuleBase + kSpecialWindowElementVtableRva + 0x78,
                           reinterpret_cast<void*>(&FakeHideElementOp));
        }
    }
}

void SetupFakeWindow(void* window, std::size_t bytes) {
    std::memset(window, 0, bytes);
    PutPtr(window, 0, g_fakeWindowVtable);
    PutPtr(window, 0x28, g_fakeElementVtable);
}

// Store-side definition map entries outside the harness structs: a fullscreen
// in-game HUD definition that is not in the old frontend window tree and its
// ternary-search-tree node.
alignas(8) unsigned char g_fakeHudDefinition[0x380] = {};
alignas(8) unsigned char g_fakeDefinitionMapNodes[2 * 0x28] = {};
// War icon box controller and its waricon_box window.
alignas(8) unsigned char g_fakeWarIconController[0x100] = {};
alignas(8) unsigned char g_fakeWarIconBox[0x100] = {};
alignas(8) unsigned char g_fakeWarIconEntries[0x50] = {};
alignas(8) unsigned char g_fakeWarOverviewController[0x80] = {};
alignas(8) unsigned char g_fakeWarOverviewWindow[0x100] = {};
// Alert icon controller (idler+0x6708) with its open alerticon windows.
alignas(8) unsigned char g_fakeAlertController[0x16108] = {};
alignas(8) unsigned char g_fakeAlertWindow0[0x100] = {};
alignas(8) unsigned char g_fakeAlertWindow1[0x100] = {};
alignas(8) unsigned char g_fakeAlertWindow2[0x100] = {};
// Combat controller (idler+0x53f8): its two flank controllers and their open
// flank_designer_window windows.
alignas(8) unsigned char g_fakeCombatController[0x308] = {};
alignas(8) unsigned char g_fakeFlankControllerLeft[0x3b0] = {};
alignas(8) unsigned char g_fakeFlankControllerRight[0x3b0] = {};
alignas(8) unsigned char g_fakeFlankWindowLeft[0x100] = {};
alignas(8) unsigned char g_fakeFlankWindowRight[0x100] = {};

// Each harness is tens of KB, so every case keeps its instance in static
// storage; a stack frame of these would consume most of the 1 MB thread stack.
struct FakeResizeHarness {
    alignas(8) unsigned char graphics[0x700] = {};
    alignas(8) unsigned char renderer[0x100] = {};
    alignas(8) unsigned char settings[0x80] = {};
    alignas(8) unsigned char viewportObject[0x20] = {};
    alignas(8) unsigned char device[0x10] = {};
    alignas(8) unsigned char frontendView[0x1500] = {};
    alignas(8) unsigned char app[0x1000] = {};
    alignas(8) unsigned char store[0x100] = {};
    alignas(8) unsigned char tooltip[8] = {};
    alignas(8) unsigned char rootWindow[0x800] = {};
    alignas(8) unsigned char rightClickMenu[0x100] = {};
    alignas(8) unsigned char rttView[0x100] = {};
    alignas(8) unsigned char mainMenuController[0x40] = {};
    alignas(8) unsigned char definition[0x400] = {};
    alignas(8) unsigned char menuSettingsDefinition[0x100] = {};
    alignas(8) unsigned char menuSettingsController[0xa00] = {};
    alignas(8) unsigned char menuSettingsWindow[0x900] = {};
    alignas(8) unsigned char newMenuSettingsController[0xa00] = {};
    alignas(8) unsigned char newMenuSettingsLiveWindow[0x900] = {};
    alignas(8) unsigned char newMenuSettingsOrphanWindow[0x900] = {};
    alignas(8) void* registry[16] = {};
    alignas(8) unsigned char fontObject[0x80] = {};
    alignas(8) unsigned char baseFontObject[0x80] = {};
    alignas(8) unsigned char otherResourceNode[8] = {};
    alignas(8) void* graphicsVector[3] = {};
    alignas(8) void* controllers[8] = {};
    alignas(8) unsigned char fakeSdlWindow[8] = {};
};

constexpr std::size_t kMenuSettingsControllerSubobject = 0xcc8;

void SetupFakeMenuSettingsWindow(void* window, void* definition) {
    SetupFakeWindow(window, 0x900);
    PutPtr(window, 0x28,
           reinterpret_cast<void*>(g_mainModuleBase + kWindowElementVtableRva));
    PutPtr(window, 0xc8, definition);
}

void SetupFakeAlertWindow(void* window, std::size_t bytes) {
    SetupFakeWindow(window, bytes);
    PutPtr(window, 0x28,
           reinterpret_cast<void*>(g_mainModuleBase + kWindowElementVtableRva));
}

void SetupFakeFlankWindow(void* window, std::size_t bytes) {
    SetupFakeWindow(window, bytes);
    PutPtr(window, 0x28,
           reinterpret_cast<void*>(g_mainModuleBase + kWindowElementVtableRva));
}

// Populates the lazily created combat controller with its flank sub-controllers
// and open flank_designer_window windows (count 1 = left only, 2 = both).
void PopulateFakeCombat(int count) {
    std::memset(g_fakeCombatController, 0, sizeof(g_fakeCombatController));
    std::memset(g_fakeFlankControllerLeft, 0, sizeof(g_fakeFlankControllerLeft));
    std::memset(g_fakeFlankControllerRight, 0, sizeof(g_fakeFlankControllerRight));
    PutPtr(g_fakeCombatController, 0,
           reinterpret_cast<void*>(g_mainModuleBase + kCombatControllerVtableRva));
    PutPtr(g_fakeFlankControllerLeft, 0,
           reinterpret_cast<void*>(g_mainModuleBase + kFlankControllerVtableRva));
    PutPtr(g_fakeFlankControllerRight, 0,
           reinterpret_cast<void*>(g_mainModuleBase + kFlankControllerVtableRva));
    SetupFakeFlankWindow(g_fakeFlankWindowLeft, sizeof(g_fakeFlankWindowLeft));
    SetupFakeFlankWindow(g_fakeFlankWindowRight, sizeof(g_fakeFlankWindowRight));
    if (count >= 1) {
        PutPtr(g_fakeCombatController, kCombatFlankLeftOffset, g_fakeFlankControllerLeft);
        PutPtr(g_fakeFlankControllerLeft, kFlankWindowOffset, g_fakeFlankWindowLeft);
    }
    if (count >= 2) {
        PutPtr(g_fakeCombatController, kCombatFlankRightOffset, g_fakeFlankControllerRight);
        PutPtr(g_fakeFlankControllerRight, kFlankWindowOffset, g_fakeFlankWindowRight);
    }
}

void SetupFakeValidatedWindow(void* window, std::size_t bytes) {
    SetupFakeWindow(window, bytes);
    PutPtr(window, 0x28,
           reinterpret_cast<void*>(g_mainModuleBase + kWindowElementVtableRva));
}

void SetupFakeButton(void* button, std::size_t bytes) {
    std::memset(button, 0, bytes);
    PutPtr(button, 0x60, g_fakeButtonDelegateVtable);
}

constexpr std::size_t kIdlerRightClickMenu = 0x67b0;
constexpr std::size_t kIdlerBrowserWindow = 0x53b8;
constexpr std::size_t kIdlerGotoBox = 0x6758;
constexpr std::size_t kIdlerLedger = 0x6978;
constexpr std::size_t kIdlerUnitPanel = 0x53f0;
constexpr std::size_t kIdlerReorg = 0x53e8;
constexpr std::uintptr_t kGotoBoxControllerVtableRva = 0x106B488;
constexpr std::uintptr_t kLedgerControllerVtableRva = 0x106FE78;
constexpr std::uintptr_t kUnitPanelControllerVtableRva = 0x10D6C28;
constexpr std::uintptr_t kReorgControllerVtableRva = 0x10D6C98;
constexpr std::uintptr_t kSubunitEntryVtableRva = 0x10D69D8;
constexpr std::size_t kGotoBoxWindowOffset = 0x140;
constexpr std::size_t kLedgerWindowOffset = 0x40;
constexpr std::size_t kUnitPanelWindowOffset = 0x38;
constexpr std::size_t kReorgWindowOffset = 0x30;
constexpr std::size_t kSubunitEntryWindowOffset = 0x38;
constexpr std::size_t kIdlerMenuSettingsController = 0x6710;
constexpr std::uintptr_t kInGameMenuSettingsControllerVtableRva = 0x1066168;

alignas(8) unsigned char g_fakeOldRightClickMenu[0x100] = {};
alignas(8) unsigned char g_fakeNewRightClickMenuA[0x100] = {};
alignas(8) unsigned char g_fakeNewRightClickMenuB[0x100] = {};
alignas(8) unsigned char g_fakeOldBrowserWindow[0x100] = {};
alignas(8) unsigned char g_fakeNewBrowserWindowA[0x100] = {};
alignas(8) unsigned char g_fakeNewBrowserWindowB[0x100] = {};
alignas(8) unsigned char g_fakeBrowserButtonsA[4][0x80] = {};
alignas(8) unsigned char g_fakeBrowserButtonsB[4][0x80] = {};
alignas(8) unsigned char g_fakeOldGotoWindow[0x100] = {};
alignas(8) unsigned char g_fakeNewGotoWindowA[0x100] = {};
alignas(8) unsigned char g_fakeNewGotoWindowB[0x100] = {};
alignas(8) unsigned char g_fakeGotoButtonsA[3][0x80] = {};
alignas(8) unsigned char g_fakeGotoButtonsB[3][0x80] = {};
alignas(8) unsigned char g_fakeGotoProvincesA[0x200] = {};
alignas(8) unsigned char g_fakeGotoProvincesB[0x200] = {};
alignas(8) unsigned char g_fakeGotoController[0x160] = {};
alignas(8) unsigned char g_fakeOldLedgerWindow[0x100] = {};
alignas(8) unsigned char g_fakeLedgerController[0x2a0] = {};
alignas(8) unsigned char g_fakeNewLedgerWindowA[0x100] = {};
alignas(8) unsigned char g_fakeNewLedgerWindowB[0x100] = {};
alignas(8) unsigned char g_fakeLedgerButtonsA[3][0x80] = {};
alignas(8) unsigned char g_fakeLedgerButtonsB[3][0x80] = {};
alignas(8) unsigned char g_fakeUnitPanelController[0x560] = {};
alignas(8) unsigned char g_fakeUnitPanelWindow[0x100] = {};
alignas(8) unsigned char g_fakeReorgController[0x100] = {};
alignas(8) unsigned char g_fakeReorgWindow[0x100] = {};
alignas(8) unsigned char g_fakeSubunitEntries[6][0x80] = {};
alignas(8) unsigned char g_fakeSubunitWindows[6][0x100] = {};
alignas(8) unsigned char g_fakeSubunitNodes[6][0x20] = {};
alignas(8) unsigned char g_fakeOldMenuSettings[0x100] = {};
alignas(8) unsigned char g_fakeNewMenuSettings[0x100] = {};
alignas(8) unsigned char g_fakeStaleMenuSettings[0x100] = {};
alignas(8) unsigned char g_fakeStaleMenuSettingsB[0x100] = {};
alignas(8) unsigned char g_fakeMenuSettingsController[0xa00] = {};
alignas(8) unsigned char g_fakeMenuSettingsDefinition[0x20] = {};
alignas(8) void* g_fakeMenuSettingsRegistry[4] = {};
alignas(8) unsigned char g_fakeOldGenDefinitionA[0x20] = {};
alignas(8) unsigned char g_fakeOldGenDefinitionB[0x20] = {};
alignas(8) unsigned char g_fakeOldGenDefinitionC[0x20] = {};
alignas(8) unsigned char g_fakeOldGenDefinitionU[0x20] = {};
alignas(8) unsigned char g_fakeOldGenSpecialDefinition[0x20] = {};
alignas(8) unsigned char g_fakeOldGenBadDefinition[0x20] = {};
alignas(8) unsigned char g_fakeOldGenRoot[0x800] = {};
alignas(8) unsigned char g_fakeOldGenChild[0x100] = {};
alignas(8) unsigned char g_fakeOldGenStandalone[0x100] = {};
alignas(8) unsigned char g_fakeOldGenSpecial[0x100] = {};
alignas(8) unsigned char g_fakeOldGenFreshSpecial[0x100] = {};
alignas(8) unsigned char g_fakeOldGenUnrelated[0x100] = {};
alignas(8) unsigned char g_fakeOldGenDying[0x100] = {};
alignas(8) unsigned char g_fakeOldGenBadDefWindow[0x100] = {};
alignas(8) unsigned char g_fakeOldGenFreshRoot[0x100] = {};
alignas(8) unsigned char g_fakeOldGenFreshChild[0x100] = {};
alignas(8) unsigned char g_fakeOldGenFreshStandalone[0x100] = {};
alignas(8) unsigned char g_fakeOldGenRoundTripOld[2][0x100] = {};
alignas(8) unsigned char g_fakeOldGenRoundTripGen1[2][0x100] = {};
alignas(8) unsigned char g_fakeOldGenRoundTripGen2[2][0x100] = {};
alignas(8) unsigned char g_fakeOldGenTreeLink[0x28] = {};
alignas(8) unsigned char g_fakeOldGenBadTreeLink[0x28] = {};
alignas(8) unsigned char g_fakeOldGenNonWindow[0x40] = {};
alignas(8) void* g_fakeOldGenRegistry[32] = {};
alignas(8) void* g_fakeOldGenFreshList[8] = {};
int g_fakeOldGenFreshCount = 0;
int g_fakeOldGenRegistryCount = 0;

void SetupFakeMenuSettingsWindowWithDefinition(void* window, void* definition) {
    SetupFakeValidatedWindow(window, 0x100);
    PutPtr(window, 0xc8, definition);
}

void SetupFakeMenuSettingsDefinition() {
    std::memset(g_fakeMenuSettingsDefinition, 0, sizeof(g_fakeMenuSettingsDefinition));
    PutPtr(g_fakeMenuSettingsDefinition, 0,
           reinterpret_cast<void*>(g_mainModuleBase + kWindowDefinitionVtableRva));
}

void SetupFakeOldGenDefinition(unsigned char* definition, std::uintptr_t vtableRva) {
    std::memset(definition, 0, 0x20);
    PutPtr(definition, 0, reinterpret_cast<void*>(g_mainModuleBase + vtableRva));
}

void SetupFakeOldGenWindow(unsigned char* window, std::size_t bytes, void* definition) {
    SetupFakeValidatedWindow(window, bytes);
    PutPtr(window, 0xc8, definition);
    PutPtr(window, 0x780, nullptr);
    PutPtr(window, 0x788, nullptr);
}

void SetupFakeOldGenSpecialWindow(unsigned char* window, std::size_t bytes,
                                  void* definition) {
    SetupFakeOldGenWindow(window, bytes, definition);
    PutPtr(window, 0x28,
           reinterpret_cast<void*>(g_mainModuleBase + kSpecialWindowElementVtableRva));
}

void SetStoreRegistry(void* store, void** entries, int count);

void FakeOldGenAppendFreshOnEnter(void* idler) {
    if (idler == nullptr) return;
    void* store = GetPtr(idler, 0x310);
    if (store == nullptr) return;
    for (int i = 0; i < g_fakeOldGenFreshCount; ++i) {
        if (g_fakeOldGenRegistryCount >= 32) break;
        g_fakeOldGenRegistry[g_fakeOldGenRegistryCount++] =
            static_cast<unsigned char*>(g_fakeOldGenFreshList[i]) + 0x28;
    }
    SetStoreRegistry(store, g_fakeOldGenRegistry, g_fakeOldGenRegistryCount);
}

void SetupFakeMenuSettingsController(void* window) {
    std::memset(g_fakeMenuSettingsController, 0, sizeof(g_fakeMenuSettingsController));
    PutPtr(g_fakeMenuSettingsController, 0,
           reinterpret_cast<void*>(g_mainModuleBase +
                                   kInGameMenuSettingsControllerVtableRva));
    PutPtr(g_fakeMenuSettingsController, 0x990, window);
}

void RegisterBrowserChildren(void* window, unsigned char buttons[4][0x80]) {
    static const char* names[4] = {"back", "forward", "reload", "close"};
    for (int i = 0; i < 4; ++i) {
        SetupFakeButton(buttons[i], 0x80);
        AddFakeChild(window, 0, names[i], buttons[i]);
    }
}

void RegisterGotoChildren(void* window, unsigned char buttons[3][0x80], void* provinces) {
    static const char* names[3] = {"goto", "cancel", "goto_edit"};
    static const int slots[3] = {0, 0, 1};
    for (int i = 0; i < 3; ++i) {
        SetupFakeButton(buttons[i], 0x80);
        AddFakeChild(window, slots[i], names[i], buttons[i]);
    }
    std::memset(provinces, 0, 0x200);
    PutPtr(provinces, 0x168, g_fakeProvincesSubobject);
    AddFakeChild(window, 2, "provinces", provinces);
}

void RegisterLedgerChildren(void* window, unsigned char buttons[3][0x80]) {
    static const char* names[3] = {"prev", "next", "close"};
    for (int i = 0; i < 3; ++i) {
        SetupFakeButton(buttons[i], 0x80);
        AddFakeChild(window, 0, names[i], buttons[i]);
    }
}

// Populates the old unit-panel controller with its top-level window and three
// entry lists of the given size (2 entries per list fills the 6-entry pool).
void PopulateFakeUnitPanel(int entriesPerList) {
    std::memset(g_fakeUnitPanelController, 0, sizeof(g_fakeUnitPanelController));
    std::memset(g_fakeUnitPanelWindow, 0, sizeof(g_fakeUnitPanelWindow));
    std::memset(g_fakeSubunitEntries, 0, sizeof(g_fakeSubunitEntries));
    std::memset(g_fakeSubunitWindows, 0, sizeof(g_fakeSubunitWindows));
    std::memset(g_fakeSubunitNodes, 0, sizeof(g_fakeSubunitNodes));
    PutPtr(g_fakeUnitPanelController, 0,
           reinterpret_cast<void*>(g_mainModuleBase + kUnitPanelControllerVtableRva));
    SetupFakeValidatedWindow(g_fakeUnitPanelWindow, sizeof(g_fakeUnitPanelWindow));
    PutPtr(g_fakeUnitPanelController, kUnitPanelWindowOffset, g_fakeUnitPanelWindow);
    const std::size_t heads[3] = {0x48, 0x78, 0x60};
    const std::size_t counts[3] = {0x58, 0x88, 0x70};
    int index = 0;
    for (int list = 0; list < 3; ++list) {
        PutInt(g_fakeUnitPanelController, counts[list], entriesPerList);
        PutPtr(g_fakeUnitPanelController, heads[list],
               entriesPerList > 0 ? g_fakeSubunitNodes[index] : nullptr);
        for (int i = 0; i < entriesPerList; ++i) {
            unsigned char* node = g_fakeSubunitNodes[index];
            unsigned char* entry = g_fakeSubunitEntries[index];
            unsigned char* window = g_fakeSubunitWindows[index];
            PutPtr(node, 0, entry);
            PutPtr(node, 0x10,
                   (i + 1 < entriesPerList) ? g_fakeSubunitNodes[index + 1] : nullptr);
            PutPtr(entry, 0,
                   reinterpret_cast<void*>(g_mainModuleBase + kSubunitEntryVtableRva));
            SetupFakeValidatedWindow(window, sizeof(g_fakeSubunitWindows[index]));
            PutPtr(entry, kSubunitEntryWindowOffset, window);
            ++index;
        }
    }
}

void PopulateFakeReorg() {
    std::memset(g_fakeReorgController, 0, sizeof(g_fakeReorgController));
    std::memset(g_fakeReorgWindow, 0, sizeof(g_fakeReorgWindow));
    PutPtr(g_fakeReorgController, 0,
           reinterpret_cast<void*>(g_mainModuleBase + kReorgControllerVtableRva));
    SetupFakeValidatedWindow(g_fakeReorgWindow, sizeof(g_fakeReorgWindow));
    PutPtr(g_fakeReorgController, kReorgWindowOffset, g_fakeReorgWindow);
}

void PopulateFakeAlerts(int count) {
    std::memset(g_fakeAlertController, 0, sizeof(g_fakeAlertController));
    PutInt(g_fakeAlertController, 0x00, 552);
    PutInt(g_fakeAlertController, kAlertControllerCountOffset, count);
    PutInt(g_fakeAlertController, kAlertControllerStepOffset, 54);
    PutInt(g_fakeAlertController, 0x0c, 31);
    void* windows[3] = {g_fakeAlertWindow0, g_fakeAlertWindow1, g_fakeAlertWindow2};
    for (int i = 0; i < 3; ++i) {
        SetupFakeAlertWindow(windows[i], 0x100);
        if (i < count) {
            PutPtr(g_fakeAlertController,
                   kAlertEntryFirstWindow + static_cast<std::size_t>(i) * kAlertEntryStride,
                   windows[i]);
        }
    }
}

void SetStoreRegistry(void* store, void** entries, int count) {
    PutPtr(store, 0x90, entries);
    PutPtr(store, 0x98, entries + count);
}

int CompactFakeRegistry(void** entries, int count) {
    int out = 0;
    for (int i = 0; i < count; ++i) {
        void* element = entries[i];
        if (element == nullptr) continue;
        const unsigned char flags = static_cast<const unsigned char*>(element)[0x5c];
        if (flags >= 0x80) continue;
        entries[out++] = element;
    }
    return out;
}

void OnFakeFrontendTeardown(void* view) {
    void* controllers = GetPtr(view, 0x1408);
    if (controllers == nullptr) return;
    void* entry = GetPtr(controllers, 0x18);
    if (entry == nullptr) return;
    const auto entryAddress = reinterpret_cast<std::uintptr_t>(entry);
    if (entryAddress <= kMenuSettingsControllerSubobject) return;
    const void* controller =
        reinterpret_cast<const void*>(entryAddress - kMenuSettingsControllerSubobject);
    void* window = GetPtr(controller, 0x990);
    if (window != nullptr) {
        // The controller destructor kills its menu_settings window.
        static_cast<unsigned char*>(window)[0x84] |= 0x80;
    }
}

void OnFakeFrontendBuild(void* view) {
    FakeResizeHarness* h = g_activeResizeHarness;
    if (h == nullptr) return;
    void* store = GetPtr(view, 0x310);
    if (store == nullptr) return;
    auto* entries = static_cast<void**>(GetPtr(store, 0x90));
    auto* end = static_cast<void**>(GetPtr(store, 0x98));
    if (entries == nullptr || end == nullptr || end < entries) return;
    int count = static_cast<int>(end - entries);
    if (count > 16) count = 16;
    count = CompactFakeRegistry(entries, count);
    if (!g_fakeBuildSkipsMenuSettings) {
        void* controllers = GetPtr(view, 0x1408);
        if (controllers != nullptr && count + 2 <= 16) {
            PutPtr(controllers, 0x18, h->newMenuSettingsController + kMenuSettingsControllerSubobject);
            PutPtr(h->newMenuSettingsController, 0x990, h->newMenuSettingsLiveWindow);
            SetupFakeMenuSettingsWindow(h->newMenuSettingsLiveWindow, h->menuSettingsDefinition);
            SetupFakeMenuSettingsWindow(h->newMenuSettingsOrphanWindow, h->menuSettingsDefinition);
            entries[count++] = h->newMenuSettingsOrphanWindow + 0x28;
            entries[count++] = h->newMenuSettingsLiveWindow + 0x28;
        }
    }
    SetStoreRegistry(store, entries, count);
}

void SetupFakeFonts(void* graphics, unsigned char* fontObject,
                    unsigned char* baseFontObject, unsigned char* otherResourceNode,
                    void** vector, int initialLogicalWidth, int initialLogicalHeight) {
    PutPtr(fontObject, 0,
           reinterpret_cast<void*>(g_mainModuleBase + 0x10597A8));
    PutPtr(fontObject, 0x38,
           reinterpret_cast<void*>(g_mainModuleBase + 0x1059880));
    PutInt(fontObject, 0x48, initialLogicalWidth);
    PutInt(fontObject, 0x4c, initialLogicalHeight);
    PutPtr(baseFontObject, 0,
           reinterpret_cast<void*>(g_mainModuleBase + 0x10E6288));
    PutPtr(baseFontObject, 0x38,
           reinterpret_cast<void*>(g_mainModuleBase + 0x1059880));
    PutInt(baseFontObject, 0x48, initialLogicalWidth);
    PutInt(baseFontObject, 0x4c, initialLogicalHeight);
    PutPtr(otherResourceNode, 0, reinterpret_cast<void*>(g_mainModuleBase + 0x105AA20));
    vector[0] = fontObject + 0x38;
    vector[1] = baseFontObject + 0x38;
    vector[2] = otherResourceNode;
    PutPtr(graphics, 0x620, vector);
    PutPtr(graphics, 0x628, &vector[3]);
}

void SetupFakeResizeHarness(FakeResizeHarness* h, int renderWidth, int renderHeight) {
    std::memset(h, 0, sizeof(*h));
    PutPtr(h->device, 0, g_deviceVtable);
    PutPtr(h->renderer, 0x08, h->device);
    PutInt(h->renderer, 0x30, renderWidth);
    PutInt(h->renderer, 0x34, renderHeight);
    PutInt(h->renderer, 0x58, 1);
    PutByte(h->settings, 0x58, 0);
    PutByte(h->settings, 0x59, 0);
    PutFloat(h->settings, 0x70, 1.0f);
    PutFloat(h->settings, 0x74, 1.0f);
    PutFloat(h->settings, 0x78, 3.0f);
    PutFloat(h->settings, 0x7c, 1.01f);
    PutInt(h->settings, 0x48, 3840);
    PutInt(h->settings, 0x4c, 2160);
    PutPtr(h->graphics, 0x88, h->renderer);
    PutInt(h->graphics, 0x1d8, renderWidth);
    PutInt(h->graphics, 0x1dc, renderHeight);
    PutInt(h->graphics, 0x1e0, renderWidth);
    PutInt(h->graphics, 0x1e4, renderHeight);
    PutFloat(h->graphics, 0x1e8, 1.0f);
    PutByte(h->graphics, 0x26c, 0);
    PutPtr(h->graphics, 0x5c8, h->settings);
    PutPtr(h->graphics, 0x608, h->viewportObject);
    PutPtr(h->graphics, 0x188, nullptr);
    PutInt(h->graphics, 0x198, 0);
    PutPtr(h->frontendView, 0,
           reinterpret_cast<void*>(g_mainModuleBase + kFrontendVtableRva));
    PutPtr(h->frontendView, 0x310, h->store);
    PutPtr(h->frontendView, 0x368, h->app);
    PutPtr(h->frontendView, 0x5b8, h->graphics);
    SetupFakeFonts(h->graphics, h->fontObject, h->baseFontObject, h->otherResourceNode,
                   h->graphicsVector, renderWidth, renderHeight);
    PutInt(h->frontendView, 0x5c0 + 0xd8, renderWidth);
    PutInt(h->frontendView, 0x5c0 + 0xdc, renderHeight);
    PutPtr(h->frontendView, 0x5a8, h->tooltip);
    PutPtr(h->frontendView, 0x1388, h->rootWindow);
    PutPtr(h->rootWindow, 0xc8, h->definition);
    PutPtr(h->rootWindow, 0x780, nullptr);
    PutPtr(h->rootWindow, 0x788, nullptr);
    PutByte(h->definition, 0x370, 1);
    PutInt(h->definition, 0xd8, renderWidth);
    PutInt(h->definition, 0xdc, renderHeight);
    // The store's named definition map holds definitions that are not in the
    // old frontend window tree, notably the in-game HUD root definition. Its
    // cached size is stale (a startup-sized logical pair) and must be refreshed
    // by the frontend rebuild so a later load builds the HUD at the new size.
    std::memset(g_fakeHudDefinition, 0, sizeof(g_fakeHudDefinition));
    std::memset(g_fakeDefinitionMapNodes, 0, sizeof(g_fakeDefinitionMapNodes));
    PutPtr(g_fakeHudDefinition, 0,
           reinterpret_cast<void*>(g_mainModuleBase + kWindowDefinitionVtableRva));
    PutByte(g_fakeHudDefinition, 0x370, 1);
    PutInt(g_fakeHudDefinition, 0xd8, 1024);
    PutInt(g_fakeHudDefinition, 0xdc, 768);
    PutPtr(g_fakeDefinitionMapNodes, 0, h->definition);
    PutByte(g_fakeDefinitionMapNodes, 8, 'm');
    PutPtr(g_fakeDefinitionMapNodes, 0x20, g_fakeDefinitionMapNodes + 0x28);
    PutPtr(g_fakeDefinitionMapNodes + 0x28, 0, g_fakeHudDefinition);
    PutByte(g_fakeDefinitionMapNodes + 0x28, 8, 'h');
    PutPtr(h->store, 0x58, g_fakeDefinitionMapNodes);
    PutByte(h->frontendView, 0x1425, 0);
    PutFloat(h->frontendView, 0x1428, 12.0f);
    PutFloat(h->frontendView, 0x1430, 34.0f);
    PutPtr(h->frontendView, 0x3e8, h->rightClickMenu);
    SetupFakeWindow(h->rightClickMenu, sizeof(h->rightClickMenu));
    SetupFakeWindow(h->rttView, sizeof(h->rttView));
    PutPtr(h->frontendView, 0x1408, h->controllers);
    PutPtr(h->frontendView, 0x1410, reinterpret_cast<void*>(&h->controllers[8]));
    for (int i = 0; i < 8; ++i) {
        h->controllers[i] = reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x1000 + i * 8));
    }
    h->controllers[0] = h->mainMenuController;
    PutPtr(h->menuSettingsDefinition, 0,
           reinterpret_cast<void*>(g_mainModuleBase + kWindowDefinitionVtableRva));
    h->controllers[3] = h->menuSettingsController + kMenuSettingsControllerSubobject;
    PutPtr(h->menuSettingsController, 0x990, h->menuSettingsWindow);
    SetupFakeMenuSettingsWindow(h->menuSettingsWindow, h->menuSettingsDefinition);
    SetupFakeMenuSettingsWindow(h->newMenuSettingsLiveWindow, h->menuSettingsDefinition);
    SetupFakeMenuSettingsWindow(h->newMenuSettingsOrphanWindow, h->menuSettingsDefinition);
    h->registry[0] = h->menuSettingsWindow + 0x28;
    SetStoreRegistry(h->store, h->registry, 1);
    g_activeResizeHarness = h;
    PutByte(h->app, 0xe0, 0);
    g_fakeDataSlot = reinterpret_cast<std::uintptr_t>(h->fakeSdlWindow);
    if (g_fakeSdlSetSize != nullptr) g_fakeSdlSetSize(renderWidth, renderHeight);
}

void RunPumpOnce(void* view) {
    if (g_capturedPumpDetour == nullptr) return;
    using PumpDetourFn = unsigned long long (*)(void*, void*, void*);
    reinterpret_cast<PumpDetourFn>(g_capturedPumpDetour)(view, nullptr, nullptr);
}

void RunFrameReadyOnce(void* graphics) {
    if (g_capturedFrameDetour == nullptr) return;
    using FrameDetourFn = unsigned long long (*)(void*);
    reinterpret_cast<FrameDetourFn>(g_capturedFrameDetour)(graphics);
}

void ResizeTo(FakeResizeHarness& h, int width, int height) {
    if (g_fakeSdlSetSize != nullptr) g_fakeSdlSetSize(width, height);
    RunPumpOnce(h.frontendView);
    RunPumpOnce(h.frontendView);
    RunFrameReadyOnce(h.graphics);
}

struct FakeInGameHarness {
    alignas(8) unsigned char graphics[0x700] = {};
    alignas(8) unsigned char renderer[0x100] = {};
    alignas(8) unsigned char settings[0x80] = {};
    alignas(8) unsigned char viewportObject[0x20] = {};
    alignas(8) unsigned char device[0x10] = {};
    alignas(8) unsigned char idler[0x6c00] = {};
    alignas(8) unsigned char app[0x1000] = {};
    alignas(8) unsigned char store[0x100] = {};
    alignas(8) unsigned char mapView[0x80] = {};
    alignas(8) unsigned char newMapView[0x80] = {};
    alignas(8) unsigned char mapContext[0x280] = {};
    alignas(8) unsigned char mapElements[2][0x4c0] = {};
    alignas(8) void* mapElementPointers[2] = {};
    alignas(8) unsigned char mapIconWindow0[0x100] = {};
    alignas(8) unsigned char mapIconWindow1[0x100] = {};
    alignas(8) unsigned char mapIconWindow2[0x100] = {};
    alignas(8) unsigned char mapIconWindow3[0x100] = {};
    alignas(8) unsigned char mapIconWindow4[0x100] = {};
    alignas(8) unsigned char mapIconWindow5[0x100] = {};
    alignas(8) unsigned char mapIconWindow6[0x100] = {};
    alignas(8) unsigned char mapIconWindow7[0x100] = {};
    alignas(8) unsigned char mapIconWindow8[0x100] = {};
    alignas(8) unsigned char rootWindow[0x800] = {};
    alignas(8) unsigned char newRootWindow[0x800] = {};
    alignas(8) unsigned char definition[0x400] = {};
    alignas(8) unsigned char defMain[0x400] = {};
    alignas(8) unsigned char defLaws[0x400] = {};
    alignas(8) unsigned char defOther[0x400] = {};
    alignas(8) unsigned char defNodes[3 * 0x28] = {};
    alignas(8) unsigned char outlinerWindow[0x100] = {};
    alignas(8) unsigned char outlinerConfig[0x100] = {};
    alignas(8) unsigned char multiUnit[0x100] = {};
    alignas(8) unsigned char dragged[0x100] = {};
    alignas(8) unsigned char diploIcons[0x100] = {};
    alignas(8) unsigned char outlinerController[0x100] = {};
    alignas(8) unsigned char menuBanner[0x20] = {};
    alignas(8) unsigned char farObject[0x20] = {};
    alignas(8) unsigned char successionView[0x40] = {};
    alignas(8) unsigned char successionWindow[0x100] = {};
    alignas(8) unsigned char fontObject[0x80] = {};
    alignas(8) unsigned char baseFontObject[0x80] = {};
    alignas(8) unsigned char otherResourceNode[8] = {};
    alignas(8) void* graphicsVector[3] = {};
    alignas(8) void* controllers[8] = {};
    alignas(8) void* extensions[4] = {};
    alignas(8) unsigned char fakeSdlWindow[8] = {};
};

void SetupFakeInGameHarness(FakeInGameHarness* h, int renderWidth, int renderHeight,
                            int logicalWidth, int logicalHeight) {
    std::memset(h, 0, sizeof(*h));
    PutPtr(h->device, 0, g_deviceVtable);
    PutPtr(h->renderer, 0x08, h->device);
    PutInt(h->renderer, 0x30, renderWidth);
    PutInt(h->renderer, 0x34, renderHeight);
    PutInt(h->renderer, 0x58, 1);
    PutByte(h->settings, 0x58, 0);
    PutByte(h->settings, 0x59, 0);
    PutFloat(h->settings, 0x70, 1.0f);
    PutFloat(h->settings, 0x74, 1.0f);
    PutFloat(h->settings, 0x78, 3.0f);
    PutFloat(h->settings, 0x7c, 1.01f);
    PutInt(h->settings, 0x48, 3840);
    PutInt(h->settings, 0x4c, 2160);
    PutPtr(h->graphics, 0x88, h->renderer);
    PutInt(h->graphics, 0x1d8, renderWidth);
    PutInt(h->graphics, 0x1dc, renderHeight);
    PutInt(h->graphics, 0x1e0, logicalWidth);
    PutInt(h->graphics, 0x1e4, logicalHeight);
    PutFloat(h->graphics, 0x1e8, 1.0f);
    PutByte(h->graphics, 0x26c, 0);
    PutPtr(h->graphics, 0x5c8, h->settings);
    PutPtr(h->graphics, 0x608, h->viewportObject);
    PutPtr(h->graphics, 0x188, nullptr);
    PutInt(h->graphics, 0x198, 0);

    const std::uintptr_t windowDefinitionVtable = g_mainModuleBase + 0x10E0750;
    auto initDefinition = [&](unsigned char* def, std::uintptr_t vtable, unsigned char fullscreen) {
        std::memset(def, 0, 0x400);
        PutPtr(def, 0, reinterpret_cast<void*>(vtable));
        PutByte(def, 0x370, fullscreen);
        PutByte(def, 0x371, 0);
        PutInt(def, 0xd8, 1280);
        PutInt(def, 0xdc, 720);
    };
    initDefinition(h->definition, windowDefinitionVtable, 1);
    PutInt(h->definition, 0xd8, logicalWidth);
    PutInt(h->definition, 0xdc, logicalHeight);
    initDefinition(h->defMain, windowDefinitionVtable, 1);
    initDefinition(h->defLaws, windowDefinitionVtable, 1);
    initDefinition(h->defOther, 0x123450, 1);
    PutPtr(h->defNodes, 0, h->defMain);
    PutByte(h->defNodes, 8, 'm');
    PutPtr(h->defNodes, 0x10, h->defNodes + 2 * 0x28);
    PutPtr(h->defNodes, 0x18, nullptr);
    PutPtr(h->defNodes, 0x20, h->defNodes + 1 * 0x28);
    PutPtr(h->defNodes + 1 * 0x28, 0, h->defLaws);
    PutByte(h->defNodes + 1 * 0x28, 8, 'a');
    PutPtr(h->defNodes + 2 * 0x28, 0, h->defOther);
    PutByte(h->defNodes + 2 * 0x28, 8, 'b');
    PutPtr(h->store, 0, g_fakeStoreVtable);
    PutPtr(h->store, 0x58, h->defNodes);

    PutPtr(h->idler, 0, reinterpret_cast<void*>(g_mainModuleBase + 0x105AA20));
    PutPtr(h->idler, 0x310, h->store);
    PutPtr(h->idler, 0x368, h->app);
    PutPtr(h->mapContext, 0,
           reinterpret_cast<void*>(g_mainModuleBase + kMapIconContextVtableRva));
    h->mapElementPointers[0] = h->mapElements[0];
    h->mapElementPointers[1] = h->mapElements[1];
    PutPtr(h->mapContext, kMapIconVectorBegin, h->mapElementPointers);
    PutPtr(h->mapContext, kMapIconVectorEnd, &h->mapElementPointers[2]);
    PutPtr(h->app, kAppMapContext, h->mapContext);
    SetupFakeFonts(h->graphics, h->fontObject, h->baseFontObject, h->otherResourceNode,
                   h->graphicsVector, logicalWidth, logicalHeight);
    PutPtr(h->idler, 0x57e0, h->graphics);
    PutPtr(h->idler, 0x57d0, h->mapView);
    PutPtr(h->idler, 0x5388, h->rootWindow);
    PutPtr(h->rootWindow, 0xc8, h->definition);
    PutPtr(h->rootWindow, 0x780, nullptr);
    PutPtr(h->rootWindow, 0x788, nullptr);
    PutByte(h->idler, 0x328, 0);
    PutInt(h->idler, 0x16c8, 0);
    PutPtr(h->idler, 0x6728, nullptr);
    PutPtr(h->idler, 0x6748, h->outlinerController);
    PutPtr(h->outlinerController, 0, h->outlinerWindow);
    PutPtr(h->outlinerController, 0x28, h->outlinerConfig);
    SetupFakeWindow(h->outlinerWindow, sizeof(h->outlinerWindow));
    SetupFakeWindow(h->outlinerConfig, sizeof(h->outlinerConfig));
    SetupFakeWindow(h->multiUnit, sizeof(h->multiUnit));
    SetupFakeWindow(h->dragged, sizeof(h->dragged));
    SetupFakeWindow(h->diploIcons, sizeof(h->diploIcons));
    std::memset(g_fakeWarIconController, 0, sizeof(g_fakeWarIconController));
    std::memset(g_fakeWarIconBox, 0, sizeof(g_fakeWarIconBox));
    std::memset(g_fakeWarIconEntries, 0, sizeof(g_fakeWarIconEntries));
    std::memset(g_fakeWarOverviewController, 0, sizeof(g_fakeWarOverviewController));
    std::memset(g_fakeWarOverviewWindow, 0, sizeof(g_fakeWarOverviewWindow));
    SetupFakeWindow(g_fakeWarIconBox, sizeof(g_fakeWarIconBox));
    SetupFakeWindow(g_fakeWarOverviewWindow, sizeof(g_fakeWarOverviewWindow));
    PutPtr(g_fakeWarIconController, 0,
           reinterpret_cast<void*>(g_mainModuleBase + kWarIconBoxVtableRva));
    PutPtr(g_fakeWarIconController, kWarIconBoxWindowOffset, g_fakeWarIconBox);
    PutPtr(g_fakeWarIconController, kWarIconEntryBegin, nullptr);
    PutPtr(g_fakeWarIconController, kWarIconEntryEnd, nullptr);
    PutPtr(g_fakeWarOverviewController, 0,
           reinterpret_cast<void*>(g_mainModuleBase + kWarOverviewVtableRva));
    PutPtr(g_fakeWarOverviewController, kWarOverviewWindowOffset, g_fakeWarOverviewWindow);
    PutPtr(h->idler, 0x5400, h->multiUnit);
    PutPtr(h->idler, 0x59f8, h->dragged);
    PutPtr(h->idler, 0x6738, h->diploIcons);
    PutPtr(h->idler, 0x53c8, g_fakeWarIconController);
    PopulateFakeAlerts(3);
    PutPtr(h->idler, kIdlerAlerts, g_fakeAlertController);
    // Trap at the old wrong longlong index (byte offset 0xce1 must never be
    // read as the alert controller pointer).
    PutPtr(h->idler, 0xce1, reinterpret_cast<void*>(0x10));
    // Trap at the old wrong longlong index (byte offset 0xa79 must never be
    // read as the war icon controller pointer).
    PutPtr(h->idler, 0xa79, reinterpret_cast<void*>(0x10));
    // Traps at the old wrong longlong indices (byte offsets 0xa80 / 0xb3f /
    // 0xce7 must never be read as window pointers).
    PutPtr(h->idler, 0xa80, reinterpret_cast<void*>(0x10));
    PutPtr(h->idler, 0xb3f, reinterpret_cast<void*>(0x10));
    PutPtr(h->idler, 0xce7, reinterpret_cast<void*>(0x10));
    PutPtr(h->idler, 0x6620, h->menuBanner);
    PutPtr(h->idler, 0x2600, h->farObject);
    PutPtr(h->idler, 0x3338, h->controllers);
    PutPtr(h->idler, 0x3340, &h->controllers[8]);
    for (int i = 0; i < 8; ++i) {
        h->controllers[i] = reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x1000 + i * 8));
    }
    PutInt(h->idler, 0x57c8, 0x1234);
    PutByte(h->idler, 0x6a48, 1);
    PutByte(h->idler, 0x6a49, 1);
    h->extensions[0] = reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x200));
    h->extensions[1] = reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x300));
    PutPtr(h->idler, 0x6a50, h->extensions);
    PutPtr(h->idler, 0x6a58, &h->extensions[2]);
    PutPtr(h->idler, 0x6a60, &h->extensions[4]);
    g_idlerNewRoot = h->newRootWindow;
    g_idlerNewMapView = h->newMapView;
    g_fakeDataSlot = reinterpret_cast<std::uintptr_t>(h->fakeSdlWindow);
    if (g_fakeSdlSetSize != nullptr) g_fakeSdlSetSize(renderWidth, renderHeight);
}

void ResizeInGameTo(FakeInGameHarness& h, int width, int height) {
    if (g_fakeSdlSetSize != nullptr) g_fakeSdlSetSize(width, height);
    RunPumpOnce(h.idler);
    RunPumpOnce(h.idler);
    RunFrameReadyOnce(h.graphics);
}

void IsolatePersistentWindowCleanup(FakeInGameHarness& h) {
    PutPtr(h.idler, 0x6748, nullptr);
    PutPtr(h.idler, 0x5400, nullptr);
    PutPtr(h.idler, 0x59f8, nullptr);
    PutPtr(h.idler, 0x6738, nullptr);
    PutPtr(h.idler, 0x53c8, nullptr);
    PutPtr(h.idler, kIdlerAlerts, nullptr);
    PutPtr(h.idler, kIdlerCombatController, nullptr);
    PutPtr(h.app, kAppMapContext, nullptr);
    PutPtr(h.idler, kIdlerRightClickMenu, nullptr);
    PutPtr(h.idler, kIdlerBrowserWindow, nullptr);
    PutPtr(h.idler, kIdlerGotoBox, nullptr);
    PutPtr(h.idler, kIdlerLedger, nullptr);
    PutPtr(h.idler, kIdlerUnitPanel, nullptr);
    PutPtr(h.idler, kIdlerReorg, nullptr);
    PutPtr(h.idler, kIdlerMenuSettingsController, nullptr);
}

void PopulateFakeMapIcons(FakeInGameHarness& h) {
    std::memset(h.mapElements, 0, sizeof(h.mapElements));
    void* windows[9] = {h.mapIconWindow0, h.mapIconWindow1, h.mapIconWindow2,
                        h.mapIconWindow3, h.mapIconWindow4, h.mapIconWindow5,
                        h.mapIconWindow6, h.mapIconWindow7, h.mapIconWindow8};
    for (int i = 0; i < kMapIconCellCount; ++i) {
        SetupFakeWindow(windows[i], sizeof(h.mapIconWindow0));
        PutPtr(windows[i], 0x28,
               reinterpret_cast<void*>(g_mainModuleBase + kWindowElementVtableRva));
    }
    for (int i = 0; i < kMapIconFirstElementCells; ++i) {
        PutPtr(h.mapElements[0], kMapIconCellOffsets[i], windows[i]);
    }
    for (int i = kMapIconFirstElementCells; i < kMapIconCellCount; ++i) {
        PutPtr(h.mapElements[1], kMapIconCellOffsets[i], windows[i]);
    }
}

using GetThreadDpiAwarenessContextFn = void* (*)();
using GetAwarenessFromDpiAwarenessContextFn = int (*)(void*);
using AreDpiAwarenessContextsEqualFn = int (*)(void*, void*);

GetThreadDpiAwarenessContextFn g_getThreadDpiAwarenessContext = nullptr;
GetAwarenessFromDpiAwarenessContextFn g_getDpiAwareness = nullptr;
AreDpiAwarenessContextsEqualFn g_areDpiContextsEqual = nullptr;

void ResolveTestDpiApis() {
    HMODULE user32 = GetModuleHandleA("user32.dll");
    if (user32 == nullptr) user32 = LoadLibraryA("user32.dll");
    if (user32 == nullptr) return;
    g_getThreadDpiAwarenessContext = reinterpret_cast<GetThreadDpiAwarenessContextFn>(
        GetProcAddress(user32, "GetThreadDpiAwarenessContext"));
    g_getDpiAwareness = reinterpret_cast<GetAwarenessFromDpiAwarenessContextFn>(
        GetProcAddress(user32, "GetAwarenessFromDpiAwarenessContext"));
    g_areDpiContextsEqual = reinterpret_cast<AreDpiAwarenessContextsEqualFn>(
        GetProcAddress(user32, "AreDpiAwarenessContextsEqual"));
}

bool TestProcessIsUnaware() {
    if (g_getThreadDpiAwarenessContext == nullptr || g_getDpiAwareness == nullptr) return false;
    void* context = g_getThreadDpiAwarenessContext();
    return context != nullptr && g_getDpiAwareness(context) == 0;
}

bool TestProcessIsPmv2() {
    if (g_getThreadDpiAwarenessContext == nullptr || g_getDpiAwareness == nullptr ||
        g_areDpiContextsEqual == nullptr) {
        return false;
    }
    void* context = g_getThreadDpiAwarenessContext();
    const void* perMonitorV2 = reinterpret_cast<const void*>(static_cast<std::intptr_t>(-4));
    return context != nullptr && g_getDpiAwareness(context) == 2 &&
           g_areDpiContextsEqual(context, const_cast<void*>(perMonitorV2)) != 0;
}

using GetDpiForWindowFn = UINT(WINAPI*)(HWND);
using MonitorFromPointFn = HMONITOR(WINAPI*)(POINT, DWORD);
using GetDpiForMonitorFn = HRESULT(WINAPI*)(HMONITOR, int, UINT*, UINT*);

// Mirrors the plugin's DPI selection (window, then primary monitor, then 96).
int QueryTestDpi(HWND hwnd) {
    HMODULE user32 = GetModuleHandleA("user32.dll");
    if (user32 == nullptr) user32 = LoadLibraryA("user32.dll");
    HMODULE shcore = GetModuleHandleA("shcore.dll");
    if (shcore == nullptr) shcore = LoadLibraryA("shcore.dll");
    int windowDpi = 0;
    if (user32 != nullptr && hwnd != nullptr) {
        const auto getDpiForWindow = reinterpret_cast<GetDpiForWindowFn>(
            GetProcAddress(user32, "GetDpiForWindow"));
        if (getDpiForWindow != nullptr) windowDpi = static_cast<int>(getDpiForWindow(hwnd));
        if (windowDpi >= 48 && windowDpi <= 960) return windowDpi;
    }
    int monitorDpi = 0;
    if (user32 != nullptr && shcore != nullptr) {
        const auto monitorFromPoint = reinterpret_cast<MonitorFromPointFn>(
            GetProcAddress(user32, "MonitorFromPoint"));
        const auto getDpiForMonitor = reinterpret_cast<GetDpiForMonitorFn>(
            GetProcAddress(shcore, "GetDpiForMonitor"));
        if (monitorFromPoint != nullptr && getDpiForMonitor != nullptr) {
            const POINT origin{0, 0};
            const HMONITOR monitor = monitorFromPoint(origin, 1);
            if (monitor != nullptr) {
                UINT dpiX = 0;
                UINT dpiY = 0;
                if (getDpiForMonitor(monitor, 0, &dpiX, &dpiY) == 0) {
                    monitorDpi = static_cast<int>(dpiX);
                }
            }
        }
    }
    if (monitorDpi >= 48 && monitorDpi <= 960) return monitorDpi;
    return 96;
}

void QueryTestWorkArea(HWND hwnd, int* left, int* top, int* width, int* height) {
    if (left != nullptr) *left = 0;
    if (top != nullptr) *top = 0;
    if (width != nullptr) *width = 0;
    if (height != nullptr) *height = 0;
    HMONITOR monitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    if (monitor == nullptr) monitor = MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
    if (monitor == nullptr) return;
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    if (!GetMonitorInfoA(monitor, &info)) return;
    if (left != nullptr) *left = info.rcWork.left;
    if (top != nullptr) *top = info.rcWork.top;
    if (width != nullptr) *width = info.rcWork.right - info.rcWork.left;
    if (height != nullptr) *height = info.rcWork.bottom - info.rcWork.top;
}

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

std::string ReadFileText(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}

std::vector<std::wstring> ListFiles(const std::filesystem::path& root) {
    std::vector<std::wstring> files;
    std::error_code ec;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(root, ec)) {
        if (ec) break;
        if (entry.is_regular_file(ec)) files.push_back(entry.path().wstring());
    }
    std::sort(files.begin(), files.end());
    return files;
}

std::uint32_t ProcessThreadCount() {
    const DWORD pid = GetCurrentProcessId();
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snapshot == INVALID_HANDLE_VALUE) return 0;
    THREADENTRY32 entry{};
    entry.dwSize = sizeof(entry);
    std::uint32_t count = 0;
    if (Thread32First(snapshot, &entry)) {
        do {
            if (entry.th32OwnerProcessID == pid) ++count;
        } while (Thread32Next(snapshot, &entry));
    }
    CloseHandle(snapshot);
    return count;
}

using PluginLoadFn = bool (*)(const Ck2seInterface*);

void RefreshFullscreenPollTests(PluginLoadFn load, const std::filesystem::path& activeConfig) {
    {
        // auto_refresh_rate fullscreen + resizable_window=true: a boot
        // fullscreen refusal (configured mode not listed at the monitor
        // rate) keeps the user value and the engine resolves its own rate;
        // the first pump poll and the settle path must keep that engine
        // value (mode-list gate + recorded applied state), never writing the
        // refused monitor rate back.
        WriteFileText(activeConfig,
                      "{\"version\": 1, \"high_dpi\": true, \"auto_scale\": false, "
                      "\"auto_refresh_rate\": true, \"resizable_window\": true, "
                      "\"window_rebuild\": false, \"edge_pan_focus\": false}\n");
        ResetFeatureFakes();
        ClearLogs();
        g_useFakeSettingsSlot = true;
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "refresh fullscreen poll refusal: Load succeeds");
        static FakeResizeHarness h;
        SetupFakeResizeHarness(&h, 2560, 1080);
        PutByte(h.settings, 0x58, 1);
        PutInt(h.settings, 0x48, 1111);
        PutInt(h.settings, 0x4c, 222);
        PutInt(h.settings, 0x54, 75);
        alignas(8) unsigned char systemSettings[0x20] = {};
        PutPtr(systemSettings, 0x10, h.settings);
        g_fakeSettingsSlotWords[0] = reinterpret_cast<std::uintptr_t>(systemSettings);
        SetRefreshEnv("144");
        const HWND desktop = GetDesktopWindow();
        using DetourFn = void* (*)(void*, std::uintptr_t, void*, void*);
        const auto detour = reinterpret_cast<DetourFn>(g_capturedGraphicsCtorDetour);
        if (detour != nullptr) {
            int dummySelf = 0;
            g_gfxTrampolineCalls = 0;
            g_gfxTrampolineRefreshBefore = 0;
            g_gfxTrampolinePostInitRefresh = 120;  // engine resolves its own rate
            ClearLogs();
            detour(&dummySelf, reinterpret_cast<std::uintptr_t>(desktop), h.settings,
                   nullptr);
            g_gfxTrampolinePostInitRefresh = -1;
            Check(g_gfxTrampolineCalls == 1 && g_gfxTrampolineRefreshBefore == 75 &&
                      GetInt(h.settings, 0x54) == 120 &&
                      HasLog("has no 1111x222@144 Hz display mode") &&
                      HasLog("settings refreshRate stays 75 for fullscreen device "
                             "creation") &&
                      CountLevelLogs(kLogLevel_Warn) == 1,
                  "refresh fullscreen poll refusal: the boot refusal keeps the user value "
                  "and the engine resolves its own rate");
            ClearLogs();
            RunPumpOnce(h.frontendView);
            Check(GetInt(h.settings, 0x54) == 120 && !HasLog("refresh:") &&
                      CountLevelLogs(kLogLevel_Warn) == 0,
                  "refresh fullscreen poll refusal: the first pump poll is a no-op and "
                  "keeps the engine-resolved value");
            ResizeTo(h, 3440, 1385);
            Check(GetInt(h.settings, 0x54) == 120 && !HasLog("detected 144") &&
                      HasLog("settings refreshRate stays 120 for fullscreen device "
                             "creation"),
                  "refresh fullscreen poll refusal: the settled fullscreen poll refuses "
                  "the unlisted rate and keeps the engine-resolved value");
        }
        g_useFakeSettingsSlot = false;
        SetRefreshEnv("");
    }

    {
        // auto_refresh_rate fullscreen + resizable_window=true: an
        // engine-resolved fullscreen rate (different from the monitor
        // reading) is kept by boot and survives the first pump poll and the
        // settle path.
        WriteFileText(activeConfig,
                      "{\"version\": 1, \"high_dpi\": true, \"auto_scale\": false, "
                      "\"auto_refresh_rate\": true, \"resizable_window\": true, "
                      "\"window_rebuild\": false, \"edge_pan_focus\": false}\n");
        ResetFeatureFakes();
        ClearLogs();
        g_useFakeSettingsSlot = true;
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "refresh fullscreen keep poll: Load succeeds");
        DEVMODEW currentMode{};
        currentMode.dmSize = sizeof(currentMode);
        const bool haveCurrentMode =
            EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &currentMode) != FALSE &&
            currentMode.dmPelsWidth >= 1024 && currentMode.dmPelsHeight >= 720 &&
            currentMode.dmDisplayFrequency >= 1 && currentMode.dmDisplayFrequency <= 1000;
        if (haveCurrentMode) {
            static FakeResizeHarness h;
            SetupFakeResizeHarness(&h, 2560, 1080);
            PutByte(h.settings, 0x58, 1);
            PutInt(h.settings, 0x48, static_cast<int>(currentMode.dmPelsWidth));
            PutInt(h.settings, 0x4c, static_cast<int>(currentMode.dmPelsHeight));
            PutInt(h.settings, 0x54, 75);
            alignas(8) unsigned char systemSettings[0x20] = {};
            PutPtr(systemSettings, 0x10, h.settings);
            g_fakeSettingsSlotWords[0] = reinterpret_cast<std::uintptr_t>(systemSettings);
            const int modeHz = static_cast<int>(currentMode.dmDisplayFrequency);
            char hzText[32] = {};
            std::snprintf(hzText, sizeof(hzText), "%d", modeHz);
            SetRefreshEnv(hzText);
            const int resolved = modeHz == 120 ? 100 : 120;
            const HWND desktop = GetDesktopWindow();
            using DetourFn = void* (*)(void*, std::uintptr_t, void*, void*);
            const auto detour = reinterpret_cast<DetourFn>(g_capturedGraphicsCtorDetour);
            if (detour != nullptr) {
                int dummySelf = 0;
                g_gfxTrampolineCalls = 0;
                g_gfxTrampolineRefreshBefore = 0;
                g_gfxTrampolinePostInitRefresh = resolved;
                ClearLogs();
                detour(&dummySelf, reinterpret_cast<std::uintptr_t>(desktop), h.settings,
                       nullptr);
                g_gfxTrampolinePostInitRefresh = -1;
                Check(g_gfxTrampolineCalls == 1 && g_gfxTrampolineRefreshBefore == modeHz &&
                          GetInt(h.settings, 0x54) == resolved &&
                          HasLog("Graphics init resolved settings refreshRate") &&
                          HasLog("(fullscreen, boot)") &&
                          CountLevelLogs(kLogLevel_Warn) == 1,
                      "refresh fullscreen keep poll: boot keeps the engine-resolved rate "
                      "and logs the mismatch");
                ClearLogs();
                RunPumpOnce(h.frontendView);
                Check(GetInt(h.settings, 0x54) == resolved && !HasLog("refresh:") &&
                          CountLevelLogs(kLogLevel_Warn) == 0,
                      "refresh fullscreen keep poll: the first pump poll keeps the "
                      "engine-resolved rate");
                ResizeTo(h, 3440, 1385);
                Check(GetInt(h.settings, 0x54) == resolved && !HasLog("refresh:") &&
                          CountLevelLogs(kLogLevel_Warn) == 0,
                      "refresh fullscreen keep poll: the settled fullscreen poll keeps the "
                      "engine-resolved rate");
            }
        }
        g_useFakeSettingsSlot = false;
        SetRefreshEnv("");
    }
}

// War icon box cleanup scenarios, sharing one static harness off the test
// thread stack.
void RunWarIconCleanupTests(PluginLoadFn load) {
    static FakeInGameHarness h;
    {
        // A null war icon controller skips the war icon cleanup.
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "in-game war icons: Load succeeds for the null controller test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        PutPtr(h.idler, 0x53c8, nullptr);
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 1 &&
                  g_idlerEnterCalls == 1 && g_hideCalls == 8 && g_killCalls == 8 &&
                  HasLog("window: in-game HUD rebuilt at the new logical size") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "in-game war icons: a null war icon controller skips the waricon_box kill and "
              "rebuilds normally");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "in-game war icons: Load succeeds for the unreadable state test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        PutPtr(h.idler, 0x53c8, reinterpret_cast<void*>(0x10));
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                  g_idlerEnterCalls == 0 && g_hideCalls == 5 && g_killCalls == 5 &&
                  HasLog("window: in-game HUD rebuild refused - war icon state is unreadable") &&
                  HasLog("window: ui rebuild refused render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "in-game war icons: an unreadable war icon state refuses the HUD rebuild before "
              "leave");
        ClearLogs();
        ResizeInGameTo(h, 3200, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3200 &&
                  HasLog("window: ui rebuild disabled render 3200x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "in-game war icons: the rebuild stays disabled without retrying");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "in-game war icons: Load succeeds for the vtable test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        PutPtr(g_fakeWarIconController, 0, reinterpret_cast<void*>(0x10));
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                  g_idlerEnterCalls == 0 && g_hideCalls == 5 && g_killCalls == 5 &&
                  HasLog("window: in-game HUD rebuild refused - war icon controller layout "
                         "mismatch") &&
                  HasLog("window: ui rebuild refused render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "in-game war icons: a war icon controller vtable mismatch refuses the HUD rebuild "
              "before leave");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "in-game war icons: Load succeeds for the kill failure test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        PutPtr(g_fakeWarIconBox, 0x28, reinterpret_cast<void*>(0x10));
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                  g_idlerEnterCalls == 0 && g_hideCalls == 5 && g_killCalls == 5 &&
                  GetPtr(h.idler, 0x53c8) == g_fakeWarIconController &&
                  HasLog("window: in-game HUD rebuild failed at teardown - war icon window "
                         "could not be closed") &&
                  HasLog("window: ui rebuild failed-teardown render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "in-game war icons: a waricon_box window that cannot be closed fails the teardown "
              "before leave and keeps the controller pointer");
        ClearLogs();
        ResizeInGameTo(h, 3200, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3200 && g_idlerLeaveCalls == 0 &&
                  HasLog("window: ui rebuild disabled render 3200x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "in-game war icons: the rebuild stays disabled after a war icon kill failure "
              "without retrying");
    }
    {
        // An open war overview window (entry+0x10 controller, window at +0x48)
        // is killed before the box window and before leave.
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "in-game war overview: Load succeeds for the open overview test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        PutPtr(g_fakeWarIconEntries, kWarIconEntryOverview, g_fakeWarOverviewController);
        PutPtr(g_fakeWarIconController, kWarIconEntryBegin, g_fakeWarIconEntries);
        PutPtr(g_fakeWarIconController, kWarIconEntryEnd, g_fakeWarIconEntries + 0x50);
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 1 &&
                  g_idlerEnterCalls == 1 && g_hideCalls == 10 && g_killCalls == 10 &&
                  g_killedWindows[5] == g_fakeWarOverviewWindow &&
                  g_hiddenElements[5] == g_fakeWarOverviewWindow + 0x28 &&
                  g_killedWindows[6] == g_fakeWarIconBox &&
                  GetPtr(h.idler, 0x53c8) == nullptr &&
                  HasLog("window: in-game HUD rebuilt at the new logical size") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "in-game war overview: the open waroverview window is hidden and killed before "
              "the waricon_box window and leave");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "in-game war overview: Load succeeds for the entries refusal test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        PutPtr(g_fakeWarIconController, kWarIconEntryBegin, reinterpret_cast<void*>(0x10));
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                  g_idlerEnterCalls == 0 && g_hideCalls == 5 && g_killCalls == 5 &&
                  HasLog("window: in-game HUD rebuild refused - war icon entries are "
                         "unreadable") &&
                  HasLog("window: ui rebuild refused render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "in-game war overview: an unreadable war icon entry vector refuses the HUD "
              "rebuild before leave");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "in-game war overview: Load succeeds for the vtable refusal test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        PutPtr(g_fakeWarIconEntries, kWarIconEntryOverview, g_fakeWarOverviewController);
        PutPtr(g_fakeWarIconController, kWarIconEntryBegin, g_fakeWarIconEntries);
        PutPtr(g_fakeWarIconController, kWarIconEntryEnd, g_fakeWarIconEntries + 0x50);
        PutPtr(g_fakeWarOverviewController, 0, reinterpret_cast<void*>(0x10));
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                  g_idlerEnterCalls == 0 && g_hideCalls == 5 && g_killCalls == 5 &&
                  HasLog("window: in-game HUD rebuild refused - war overview controller layout "
                         "mismatch") &&
                  HasLog("window: ui rebuild refused render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "in-game war overview: a war overview controller vtable mismatch refuses the HUD "
              "rebuild before leave");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "in-game war overview: Load succeeds for the kill failure test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        PutPtr(g_fakeWarIconEntries, kWarIconEntryOverview, g_fakeWarOverviewController);
        PutPtr(g_fakeWarIconController, kWarIconEntryBegin, g_fakeWarIconEntries);
        PutPtr(g_fakeWarIconController, kWarIconEntryEnd, g_fakeWarIconEntries + 0x50);
        PutPtr(g_fakeWarOverviewWindow, 0x28, reinterpret_cast<void*>(0x10));
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                  g_idlerEnterCalls == 0 && g_hideCalls == 5 && g_killCalls == 5 &&
                  GetPtr(h.idler, 0x53c8) == g_fakeWarIconController &&
                  HasLog("window: in-game HUD rebuild failed at teardown - war overview window "
                         "could not be closed") &&
                  HasLog("window: ui rebuild failed-teardown render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "in-game war overview: a waroverview window that cannot be closed fails the "
              "teardown before leave and keeps the controller pointer");
    }
}

// Alert icon cleanup scenarios, sharing one static harness off the test
// thread stack.
void RunAlertCleanupTests(PluginLoadFn load) {
    static FakeInGameHarness h;
    {
        // Badge relocation across aspect changes: 21:9 -> 4:3 kills the stale
        // alerticon windows and resets the controller so the alert tick reopens
        // them at the new top-bar anchor; 4:3 -> 21:9 behaves the same.
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "alert badges: Load succeeds for the aspect round-trip test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        ClearLogs();
        ResizeInGameTo(h, 1024, 768);
        Check(GetInt(h.graphics, 0x1d8) == 1024 && GetInt(h.graphics, 0x1dc) == 768 &&
                  GetInt(h.graphics, 0x1e0) == 1024 && GetInt(h.graphics, 0x1e4) == 768 &&
                  g_idlerLeaveCalls == 1 && g_idlerEnterCalls == 1 && g_hideCalls == 9 &&
                  g_killCalls == 9 && g_killedWindows[6] == g_fakeAlertWindow0 &&
                  g_hiddenElements[6] == g_fakeAlertWindow0 + 0x28 &&
                  g_killedWindows[7] == g_fakeAlertWindow1 &&
                  g_killedWindows[8] == g_fakeAlertWindow2 &&
                  g_lastKilledWindow == g_fakeAlertWindow2 &&
                  GetInt(g_fakeAlertController, kAlertControllerCountOffset) == 0 &&
                  GetPtr(g_fakeAlertController, kAlertEntryFirstWindow) == nullptr &&
                  GetPtr(g_fakeAlertController,
                         kAlertEntryFirstWindow + kAlertEntryStride) == nullptr &&
                  GetPtr(g_fakeAlertController,
                         kAlertEntryFirstWindow + 2 * kAlertEntryStride) == nullptr &&
                  HasLog("window: resized to 1024x768 (logical 1024x768") &&
                  HasLog("window: in-game HUD rebuilt at the new logical size") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "alert badges 21:9 -> 4:3: the open alerticon windows are hidden and killed and "
              "the alert controller count is cleared so the tick reopens them at the new "
              "layout");
        // The alert tick reopens the active badges at the 4:3 layout, then the
        // window returns to 21:9 and the fresh windows are torn down again.
        PopulateFakeAlerts(3);
        PutPtr(h.idler, 0x53c8, g_fakeWarIconController);
        PutPtr(h.idler, 0x5388, h.rootWindow);
        PutPtr(h.idler, 0x57d0, h.mapView);
        ClearLogs();
        ResizeInGameTo(h, 2560, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 2560 && GetInt(h.graphics, 0x1dc) == 1080 &&
                  GetInt(h.graphics, 0x1e0) == 2560 && GetInt(h.graphics, 0x1e4) == 1080 &&
                  g_idlerLeaveCalls == 2 && g_idlerEnterCalls == 2 && g_hideCalls == 18 &&
                  g_killCalls == 18 && g_killedWindows[15] == g_fakeAlertWindow0 &&
                  g_killedWindows[16] == g_fakeAlertWindow1 &&
                  g_killedWindows[17] == g_fakeAlertWindow2 &&
                  GetInt(g_fakeAlertController, kAlertControllerCountOffset) == 0 &&
                  GetPtr(g_fakeAlertController, kAlertEntryFirstWindow) == nullptr &&
                  HasLog("window: resized to 2560x1080 (logical 2560x1080") &&
                  HasLog("window: in-game HUD rebuilt at the new logical size") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "alert badges 4:3 -> 21:9: the reopened alerticon windows are torn down again "
              "and the controller count is cleared for the new layout");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "alert badges: Load succeeds for the null controller test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        PopulateFakeAlerts(3);
        PutPtr(h.idler, kIdlerAlerts, nullptr);
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 1 &&
                  g_idlerEnterCalls == 1 && g_hideCalls == 6 && g_killCalls == 6 &&
                  GetInt(g_fakeAlertController, kAlertControllerCountOffset) == 3 &&
                  HasLog("window: in-game HUD rebuilt at the new logical size") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "alert badges: a null alert controller skips the alert cleanup and rebuilds "
              "normally");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "alert badges: Load succeeds for the unreadable state test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        PutPtr(h.idler, kIdlerAlerts, reinterpret_cast<void*>(0x10));
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                  g_idlerEnterCalls == 0 && g_hideCalls == 6 && g_killCalls == 6 &&
                  HasLog("window: in-game HUD rebuild refused - alert icon state is "
                         "unreadable") &&
                  HasLog("window: ui rebuild refused render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "alert badges: an unreadable alert controller refuses the HUD rebuild before "
              "leave");
        ClearLogs();
        ResizeInGameTo(h, 3200, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3200 &&
                  HasLog("window: ui rebuild disabled render 3200x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "alert badges: the rebuild stays disabled without retrying");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "alert badges: Load succeeds for the layout refusal test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        PutInt(g_fakeAlertController, kAlertControllerStepOffset, 0);
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                  g_idlerEnterCalls == 0 && g_hideCalls == 6 && g_killCalls == 6 &&
                  GetInt(g_fakeAlertController, kAlertControllerCountOffset) == 3 &&
                  HasLog("window: in-game HUD rebuild refused - alert icon controller layout "
                         "mismatch") &&
                  HasLog("window: ui rebuild refused render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "alert badges: an alert controller step of zero refuses the HUD rebuild before "
              "leave");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "alert badges: Load succeeds for the invalid count test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        PutInt(g_fakeAlertController, kAlertControllerCountOffset,
               static_cast<int>(kAlertEntryCount) + 1);
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                  g_idlerEnterCalls == 0 && g_hideCalls == 6 && g_killCalls == 6 &&
                  HasLog("window: in-game HUD rebuild refused - alert icon controller layout "
                         "mismatch") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "alert badges: an alert count above the entry table refuses the HUD rebuild "
              "before leave");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "alert badges: Load succeeds for the window vtable test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        PutPtr(g_fakeAlertWindow0, 0x28, reinterpret_cast<void*>(0x10));
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                  g_idlerEnterCalls == 0 && g_hideCalls == 6 && g_killCalls == 6 &&
                  GetInt(g_fakeAlertController, kAlertControllerCountOffset) == 3 &&
                  HasLog("window: in-game HUD rebuild refused - alert icon window layout "
                         "mismatch") &&
                  HasLog("window: ui rebuild refused render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "alert badges: an alerticon window whose element class is not the pinned window "
              "element refuses the HUD rebuild before leave");
    }
    {
        // Only the alert windows are present so the first kill failure is the
        // alert one.
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "alert badges: Load succeeds for the kill failure test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        PutPtr(h.idler, 0x6748, nullptr);
        PutPtr(h.idler, 0x5400, nullptr);
        PutPtr(h.idler, 0x59f8, nullptr);
        PutPtr(h.idler, 0x6738, nullptr);
        PutPtr(h.idler, 0x53c8, nullptr);
        g_killRaises = true;
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                  g_idlerEnterCalls == 0 && g_hideCalls == 1 && GetInt(g_fakeAlertController,
                                                                        kAlertControllerCountOffset) ==
                                                                        3 &&
                  HasLog("window: in-game HUD rebuild failed at teardown - alert icon window "
                         "could not be closed") &&
                  HasLog("window: ui rebuild failed-teardown render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "alert badges: an alerticon window that cannot be closed fails the teardown "
              "before leave and keeps the controller state");
        ClearLogs();
        ResizeInGameTo(h, 3200, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3200 && g_idlerLeaveCalls == 0 &&
                  HasLog("window: ui rebuild disabled render 3200x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "alert badges: the rebuild stays disabled after an alert kill failure without "
              "retrying");
    }
}

// Map icon (unit counter, combat, incoming, trade center) cleanup scenarios,
// sharing one static harness off the test thread stack.
void RunMapIconCleanupTests(PluginLoadFn load) {
    static FakeInGameHarness h;
    auto cell = [&](int i) -> void* {
        if (i < kMapIconFirstElementCells) {
            return GetPtr(h.mapElements[0], kMapIconCellOffsets[i]);
        }
        return GetPtr(h.mapElements[1], kMapIconCellOffsets[i]);
    };
    auto checkAllCellsCleared = [&]() {
        for (int i = 0; i < kMapIconCellCount; ++i) {
            if (cell(i) != nullptr) return false;
        }
        return true;
    };
    {
        // Map icon windows across aspect changes: 21:9 -> 4:3 hides and kills
        // the persisted map icon windows and clears their element cells so the
        // map icon renderer reopens them at the new render size; 4:3 -> 21:9
        // does the same for the reopened windows.
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "map icons: Load succeeds for the aspect round-trip test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        PopulateFakeMapIcons(h);
        ClearLogs();
        ResizeInGameTo(h, 1024, 768);
        void* expected[9] = {h.mapIconWindow0, h.mapIconWindow1, h.mapIconWindow2,
                             h.mapIconWindow3, h.mapIconWindow4, h.mapIconWindow5,
                             h.mapIconWindow6, h.mapIconWindow7, h.mapIconWindow8};
        bool killedInOrder = true;
        bool hiddenInOrder = true;
        for (int i = 0; i < kMapIconCellCount; ++i) {
            if (g_killedWindows[9 + i] != expected[i]) killedInOrder = false;
            if (g_hiddenElements[9 + i] !=
                static_cast<void*>(static_cast<unsigned char*>(expected[i]) + 0x28)) {
                hiddenInOrder = false;
            }
        }
        Check(GetInt(h.graphics, 0x1d8) == 1024 && GetInt(h.graphics, 0x1dc) == 768 &&
                  GetInt(h.graphics, 0x1e0) == 1024 && GetInt(h.graphics, 0x1e4) == 768 &&
                  g_idlerLeaveCalls == 1 && g_idlerEnterCalls == 1 && g_hideCalls == 18 &&
                  g_killCalls == 18 && killedInOrder && hiddenInOrder &&
                  g_lastKilledWindow == h.mapIconWindow8 && checkAllCellsCleared() &&
                  HasLog("window: resized to 1024x768 (logical 1024x768") &&
                  HasLog("window: in-game HUD rebuilt at the new logical size") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "map icons 21:9 -> 4:3: the nine open map icon windows (unit, combat, incoming and "
              "trade center) are hidden and killed and their element cells are cleared so the "
              "map icon renderer reopens them at the new render size");
        // The renderer reopens the icons at the 4:3 layout, then the window
        // returns to 21:9 and the fresh windows are torn down again.
        PopulateFakeAlerts(3);
        PopulateFakeMapIcons(h);
        PutPtr(h.idler, 0x53c8, g_fakeWarIconController);
        PutPtr(h.idler, 0x5388, h.rootWindow);
        PutPtr(h.idler, 0x57d0, h.mapView);
        ClearLogs();
        ResizeInGameTo(h, 2560, 1080);
        bool killedBack = true;
        for (int i = 0; i < kMapIconCellCount; ++i) {
            if (g_killedWindows[27 + i] != expected[i]) killedBack = false;
        }
        Check(GetInt(h.graphics, 0x1d8) == 2560 && GetInt(h.graphics, 0x1dc) == 1080 &&
                  GetInt(h.graphics, 0x1e0) == 2560 && GetInt(h.graphics, 0x1e4) == 1080 &&
                  g_idlerLeaveCalls == 2 && g_idlerEnterCalls == 2 && g_hideCalls == 36 &&
                  g_killCalls == 36 && killedBack && g_lastKilledWindow == h.mapIconWindow8 &&
                  checkAllCellsCleared() &&
                  HasLog("window: resized to 2560x1080 (logical 2560x1080") &&
                  HasLog("window: in-game HUD rebuilt at the new logical size") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "map icons 4:3 -> 21:9: the reopened map icon windows are torn down again and "
              "their cells cleared for the new render size");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "army badges: Load succeeds for the null context test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        PopulateFakeMapIcons(h);
        PutPtr(h.app, kAppMapContext, nullptr);
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 1 &&
                  g_idlerEnterCalls == 1 && g_hideCalls == 9 && g_killCalls == 9 &&
                  GetPtr(h.mapElements[0], kMapIconCellOffsets[0]) == h.mapIconWindow0 &&
                  HasLog("window: in-game HUD rebuilt at the new logical size") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "army badges: a null map icon context skips the map icon cleanup and rebuilds "
              "normally");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "army badges: Load succeeds for the unreadable context test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        PutPtr(h.app, kAppMapContext, reinterpret_cast<void*>(0x10));
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                  g_idlerEnterCalls == 0 && g_hideCalls == 9 && g_killCalls == 9 &&
                  HasLog("window: in-game HUD rebuild refused - map icon state is unreadable") &&
                  HasLog("window: ui rebuild refused render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "army badges: an unreadable map icon context refuses the HUD rebuild before "
              "leave");
        ClearLogs();
        ResizeInGameTo(h, 3200, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3200 &&
                  HasLog("window: ui rebuild disabled render 3200x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "army badges: the rebuild stays disabled without retrying");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "army badges: Load succeeds for the context vtable test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        PutPtr(h.mapContext, 0, reinterpret_cast<void*>(0x10));
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                  g_idlerEnterCalls == 0 && g_hideCalls == 9 && g_killCalls == 9 &&
                  HasLog("window: in-game HUD rebuild refused - map icon context layout "
                         "mismatch") &&
                  HasLog("window: ui rebuild refused render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "army badges: a map icon context with another vtable refuses the HUD rebuild "
              "before leave");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "army badges: Load succeeds for the malformed vector test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        PopulateFakeMapIcons(h);
        const std::uintptr_t bogusEnd =
            reinterpret_cast<std::uintptr_t>(h.mapElementPointers) + 16385ull * sizeof(void*);
        PutPtr(h.mapContext, kMapIconVectorEnd, reinterpret_cast<void*>(bogusEnd));
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                  g_idlerEnterCalls == 0 && g_hideCalls == 9 && g_killCalls == 9 &&
                  GetPtr(h.mapElements[0], kMapIconCellOffsets[0]) == h.mapIconWindow0 &&
                  HasLog("window: in-game HUD rebuild refused - map icon state is unreadable") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "army badges: a map icon element vector above the bound refuses the HUD rebuild "
              "before leave");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "army badges: Load succeeds for the window vtable test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        PopulateFakeMapIcons(h);
        PutPtr(h.mapIconWindow0, 0x28, reinterpret_cast<void*>(0x10));
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                  g_idlerEnterCalls == 0 && g_hideCalls == 9 && g_killCalls == 9 &&
                  GetPtr(h.mapElements[0], kMapIconCellOffsets[0]) == h.mapIconWindow0 &&
                  HasLog("window: in-game HUD rebuild refused - map icon window layout "
                         "mismatch") &&
                  HasLog("window: ui rebuild refused render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "army badges: a unit_mapicon window whose element class is not the pinned window "
              "element refuses the HUD rebuild before leave");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "map icons: Load succeeds for the incoming window vtable test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        PopulateFakeMapIcons(h);
        PutPtr(h.mapIconWindow7, 0x28, reinterpret_cast<void*>(0x10));
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                  g_idlerEnterCalls == 0 && g_hideCalls == 16 && g_killCalls == 16 &&
                  cell(7) == h.mapIconWindow7 && cell(6) == nullptr &&
                  HasLog("window: in-game HUD rebuild refused - map icon window layout "
                         "mismatch") &&
                  HasLog("window: ui rebuild refused render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "map icons: a combat_incoming_icon window whose element class is not the pinned "
              "window element refuses the HUD rebuild before leave");
    }
    {
        // Only the map icon windows are present so the first kill failure is
        // the unit_mapicon one.
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "army badges: Load succeeds for the kill failure test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        PutPtr(h.idler, 0x6748, nullptr);
        PutPtr(h.idler, 0x5400, nullptr);
        PutPtr(h.idler, 0x59f8, nullptr);
        PutPtr(h.idler, 0x6738, nullptr);
        PutPtr(h.idler, 0x53c8, nullptr);
        PutPtr(h.idler, kIdlerAlerts, nullptr);
        PopulateFakeMapIcons(h);
        g_killRaises = true;
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                  g_idlerEnterCalls == 0 && g_hideCalls == 1 &&
                  GetPtr(h.mapElements[0], kMapIconCellOffsets[0]) == h.mapIconWindow0 &&
                  HasLog("window: in-game HUD rebuild failed at teardown - map icon window "
                         "could not be closed") &&
                  HasLog("window: ui rebuild failed-teardown render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "army badges: a unit_mapicon window that cannot be closed fails the teardown "
              "before leave and keeps the element cell");
        ClearLogs();
        ResizeInGameTo(h, 3200, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3200 && g_idlerLeaveCalls == 0 &&
                  HasLog("window: ui rebuild disabled render 3200x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "army badges: the rebuild stays disabled after a map icon kill failure without "
              "retrying");
    }
    {
        // Only the trade_center_icon cell is populated so the first map window
        // kill is the trade center one.
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "map icons: Load succeeds for the trade center kill failure test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        PutPtr(h.idler, 0x6748, nullptr);
        PutPtr(h.idler, 0x5400, nullptr);
        PutPtr(h.idler, 0x59f8, nullptr);
        PutPtr(h.idler, 0x6738, nullptr);
        PutPtr(h.idler, 0x53c8, nullptr);
        PutPtr(h.idler, kIdlerAlerts, nullptr);
        PopulateFakeMapIcons(h);
        std::memset(h.mapElements, 0, sizeof(h.mapElements));
        PutPtr(h.mapElements[1], kMapIconCellOffsets[8], h.mapIconWindow8);
        g_killRaises = true;
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                  g_idlerEnterCalls == 0 && g_hideCalls == 1 && cell(8) == h.mapIconWindow8 &&
                  HasLog("window: in-game HUD rebuild failed at teardown - map icon window "
                         "could not be closed") &&
                  HasLog("window: ui rebuild failed-teardown render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "map icons: a trade_center_icon window that cannot be closed fails the teardown "
              "before leave and keeps the element cell");
    }
}

// Army formation (flank_designer_window) cleanup scenarios, sharing one static
// harness off the test thread stack.
void RunFlankDesignerCleanupTests(PluginLoadFn load) {
    static FakeInGameHarness h;
    {
        // Formation menu across aspect changes: 21:9 -> 4:3 kills the stale
        // flank_designer_window windows and clears the handles so the next open
        // builds them at the new layout; 4:3 -> 21:9 behaves the same.
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "flank designer: Load succeeds for the aspect round-trip test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        PopulateFakeCombat(2);
        PutPtr(h.idler, kIdlerCombatController, g_fakeCombatController);
        ClearLogs();
        ResizeInGameTo(h, 1024, 768);
        Check(GetInt(h.graphics, 0x1d8) == 1024 && GetInt(h.graphics, 0x1dc) == 768 &&
                  GetInt(h.graphics, 0x1e0) == 1024 && GetInt(h.graphics, 0x1e4) == 768 &&
                  g_idlerLeaveCalls == 1 && g_idlerEnterCalls == 1 && g_hideCalls == 11 &&
                  g_killCalls == 11 && g_killedWindows[9] == g_fakeFlankWindowLeft &&
                  g_hiddenElements[9] ==
                      static_cast<void*>(static_cast<unsigned char*>(g_fakeFlankWindowLeft) +
                                         0x28) &&
                  g_killedWindows[10] == g_fakeFlankWindowRight &&
                  g_hiddenElements[10] ==
                      static_cast<void*>(static_cast<unsigned char*>(g_fakeFlankWindowRight) +
                                         0x28) &&
                  g_lastKilledWindow == g_fakeFlankWindowRight &&
                  GetPtr(g_fakeFlankControllerLeft, kFlankWindowOffset) == nullptr &&
                  GetPtr(g_fakeFlankControllerRight, kFlankWindowOffset) == nullptr &&
                  GetPtr(g_fakeCombatController, kCombatFlankLeftOffset) == nullptr &&
                  GetPtr(g_fakeCombatController, kCombatFlankRightOffset) == nullptr &&
                  GetPtr(h.idler, kIdlerCombatController) == nullptr &&
                  HasLog("window: resized to 1024x768 (logical 1024x768") &&
                  HasLog("window: in-game HUD rebuilt at the new logical size") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "flank designer 21:9 -> 4:3: the open flank_designer_window windows are hidden "
              "and killed and the controller handles are cleared so the next open builds them "
              "at the new layout");
        // The next unit-panel tick creates a fresh combat controller and opens
        // the formation menu at the 4:3 layout; the window returns to 21:9 and
        // the fresh windows are torn down again.
        PopulateFakeCombat(2);
        PutPtr(h.idler, kIdlerCombatController, g_fakeCombatController);
        PopulateFakeAlerts(3);
        PutPtr(h.idler, kIdlerAlerts, g_fakeAlertController);
        PutPtr(h.idler, 0x53c8, g_fakeWarIconController);
        PutPtr(h.idler, 0x5388, h.rootWindow);
        PutPtr(h.idler, 0x57d0, h.mapView);
        ClearLogs();
        ResizeInGameTo(h, 2560, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 2560 && GetInt(h.graphics, 0x1dc) == 1080 &&
                  GetInt(h.graphics, 0x1e0) == 2560 && GetInt(h.graphics, 0x1e4) == 1080 &&
                  g_idlerLeaveCalls == 2 && g_idlerEnterCalls == 2 && g_hideCalls == 22 &&
                  g_killCalls == 22 && g_killedWindows[20] == g_fakeFlankWindowLeft &&
                  g_killedWindows[21] == g_fakeFlankWindowRight &&
                  g_lastKilledWindow == g_fakeFlankWindowRight &&
                  GetPtr(g_fakeFlankControllerLeft, kFlankWindowOffset) == nullptr &&
                  GetPtr(g_fakeFlankControllerRight, kFlankWindowOffset) == nullptr &&
                  GetPtr(g_fakeCombatController, kCombatFlankLeftOffset) == nullptr &&
                  GetPtr(g_fakeCombatController, kCombatFlankRightOffset) == nullptr &&
                  HasLog("window: resized to 2560x1080 (logical 2560x1080") &&
                  HasLog("window: in-game HUD rebuilt at the new logical size") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "flank designer 4:3 -> 21:9: the reopened flank_designer_window windows are torn "
              "down again and the handles cleared for the new layout");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "flank designer: Load succeeds for the null controller test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        PopulateFakeCombat(2);
        PutPtr(h.idler, kIdlerCombatController, nullptr);
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 1 &&
                  g_idlerEnterCalls == 1 && g_hideCalls == 9 && g_killCalls == 9 &&
                  GetPtr(g_fakeFlankControllerLeft, kFlankWindowOffset) ==
                      g_fakeFlankWindowLeft &&
                  GetPtr(g_fakeFlankControllerRight, kFlankWindowOffset) ==
                      g_fakeFlankWindowRight &&
                  HasLog("window: in-game HUD rebuilt at the new logical size") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "flank designer: a null combat controller skips the formation cleanup and "
              "rebuilds normally");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "flank designer: Load succeeds for the right flank only test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        PopulateFakeCombat(2);
        PutPtr(g_fakeCombatController, kCombatFlankLeftOffset, nullptr);
        PutPtr(h.idler, kIdlerCombatController, g_fakeCombatController);
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 1 &&
                  g_idlerEnterCalls == 1 && g_hideCalls == 10 && g_killCalls == 10 &&
                  g_killedWindows[9] == g_fakeFlankWindowRight &&
                  g_lastKilledWindow == g_fakeFlankWindowRight &&
                  GetPtr(g_fakeFlankControllerLeft, kFlankWindowOffset) ==
                      g_fakeFlankWindowLeft &&
                  GetPtr(g_fakeFlankControllerRight, kFlankWindowOffset) == nullptr &&
                  GetPtr(g_fakeCombatController, kCombatFlankRightOffset) == nullptr &&
                  HasLog("window: in-game HUD rebuilt at the new logical size") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "flank designer: a null left flank controller is skipped and only the right "
              "flank_designer_window is hidden and killed");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "flank designer: Load succeeds for the unreadable state test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        PutPtr(h.idler, kIdlerCombatController, reinterpret_cast<void*>(0x10));
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                  g_idlerEnterCalls == 0 && g_hideCalls == 9 && g_killCalls == 9 &&
                  HasLog("window: in-game HUD rebuild refused - combat controller state is "
                         "unreadable") &&
                  HasLog("window: ui rebuild refused render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "flank designer: an unreadable combat controller refuses the HUD rebuild before "
              "leave");
        ClearLogs();
        ResizeInGameTo(h, 3200, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3200 &&
                  HasLog("window: ui rebuild disabled render 3200x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "flank designer: the rebuild stays disabled without retrying");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "flank designer: Load succeeds for the vtable refusal test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        PopulateFakeCombat(2);
        PutPtr(h.idler, kIdlerCombatController, g_fakeCombatController);
        PutPtr(g_fakeCombatController, 0, reinterpret_cast<void*>(0x10));
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                  g_idlerEnterCalls == 0 && g_hideCalls == 9 && g_killCalls == 9 &&
                  GetPtr(g_fakeFlankControllerLeft, kFlankWindowOffset) ==
                      g_fakeFlankWindowLeft &&
                  HasLog("window: in-game HUD rebuild refused - combat controller layout "
                         "mismatch") &&
                  HasLog("window: ui rebuild refused render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "flank designer: a combat controller vtable mismatch refuses the HUD rebuild "
              "before leave");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "flank designer: Load succeeds for the flank refusal test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        PopulateFakeCombat(2);
        PutPtr(h.idler, kIdlerCombatController, g_fakeCombatController);
        PutPtr(g_fakeCombatController, kCombatFlankLeftOffset, reinterpret_cast<void*>(0x10));
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                  g_idlerEnterCalls == 0 && g_hideCalls == 9 && g_killCalls == 9 &&
                  GetPtr(g_fakeFlankControllerRight, kFlankWindowOffset) ==
                      g_fakeFlankWindowRight &&
                  HasLog("window: in-game HUD rebuild refused - flank controller state is "
                         "unreadable") &&
                  HasLog("window: ui rebuild refused render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "flank designer: an unreadable flank sub-controller refuses the HUD rebuild "
              "before leave");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "flank designer: Load succeeds for the flank vtable test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        PopulateFakeCombat(2);
        PutPtr(h.idler, kIdlerCombatController, g_fakeCombatController);
        PutPtr(g_fakeFlankControllerLeft, 0, reinterpret_cast<void*>(0x10));
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                  g_idlerEnterCalls == 0 && g_hideCalls == 9 && g_killCalls == 9 &&
                  GetPtr(g_fakeFlankControllerLeft, kFlankWindowOffset) ==
                      g_fakeFlankWindowLeft &&
                  HasLog("window: in-game HUD rebuild refused - flank controller layout "
                         "mismatch") &&
                  HasLog("window: ui rebuild refused render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "flank designer: a flank controller vtable mismatch refuses the HUD rebuild "
              "before leave");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "flank designer: Load succeeds for the window vtable test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        PopulateFakeCombat(2);
        PutPtr(h.idler, kIdlerCombatController, g_fakeCombatController);
        PutPtr(g_fakeFlankWindowRight, 0x28, reinterpret_cast<void*>(0x10));
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                  g_idlerEnterCalls == 0 && g_hideCalls == 10 && g_killCalls == 10 &&
                  g_killedWindows[9] == g_fakeFlankWindowLeft &&
                  GetPtr(g_fakeFlankControllerLeft, kFlankWindowOffset) == nullptr &&
                  GetPtr(g_fakeFlankControllerRight, kFlankWindowOffset) ==
                      g_fakeFlankWindowRight &&
                  HasLog("window: in-game HUD rebuild refused - flank designer window layout "
                         "mismatch") &&
                  HasLog("window: ui rebuild refused render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "flank designer: a flank_designer_window whose element class is not the pinned "
              "window element refuses the HUD rebuild before leave");
    }
    {
        // Only the flank windows are present so the first kill failure is the
        // flank designer one.
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "flank designer: Load succeeds for the kill failure test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        PutPtr(h.idler, 0x6748, nullptr);
        PutPtr(h.idler, 0x5400, nullptr);
        PutPtr(h.idler, 0x59f8, nullptr);
        PutPtr(h.idler, 0x6738, nullptr);
        PutPtr(h.idler, 0x53c8, nullptr);
        PutPtr(h.idler, kIdlerAlerts, nullptr);
        PopulateFakeCombat(2);
        PutPtr(h.idler, kIdlerCombatController, g_fakeCombatController);
        g_killRaises = true;
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                  g_idlerEnterCalls == 0 && g_hideCalls == 1 && g_killCalls == 1 &&
                  GetPtr(g_fakeFlankControllerLeft, kFlankWindowOffset) ==
                      g_fakeFlankWindowLeft &&
                  GetPtr(g_fakeCombatController, kCombatFlankLeftOffset) ==
                      g_fakeFlankControllerLeft &&
                  GetPtr(g_fakeFlankControllerRight, kFlankWindowOffset) ==
                      g_fakeFlankWindowRight &&
                  HasLog("window: in-game HUD rebuild failed at teardown - flank designer "
                         "window could not be closed") &&
                  HasLog("window: ui rebuild failed-teardown render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "flank designer: a flank_designer_window that cannot be closed fails the teardown "
              "before leave and keeps the controller handles");
        ClearLogs();
        ResizeInGameTo(h, 3200, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3200 && g_idlerLeaveCalls == 0 &&
                  HasLog("window: ui rebuild disabled render 3200x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "flank designer: the rebuild stays disabled after a flank kill failure without "
              "retrying");
    }
}

void RunRightClickMenuCleanupTests(PluginLoadFn load) {
    static FakeInGameHarness h;
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "right-click menu: Load succeeds for the aspect round-trip test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        IsolatePersistentWindowCleanup(h);
        SetupFakeValidatedWindow(g_fakeOldRightClickMenu, sizeof(g_fakeOldRightClickMenu));
        PutPtr(h.idler, kIdlerRightClickMenu, g_fakeOldRightClickMenu);
        SetupFakeValidatedWindow(g_fakeNewRightClickMenuA, sizeof(g_fakeNewRightClickMenuA));
        g_storeNamedOpenResult = g_fakeNewRightClickMenuA;
        ClearLogs();
        ResizeInGameTo(h, 1024, 768);
        Check(GetInt(h.graphics, 0x1d8) == 1024 && GetInt(h.graphics, 0x1dc) == 768 &&
                  g_idlerLeaveCalls == 1 && g_idlerEnterCalls == 1 &&
                  g_storeNamedOpenCalls == 1 && g_storeContextOpenCalls == 0 &&
                  g_storeOpenStore == h.store &&
                  std::strcmp(g_lastStoreOpenName, "rightClickMenu") == 0 &&
                  g_hideCalls == 2 && g_killCalls == 1 &&
                  g_hiddenElements[0] == g_fakeNewRightClickMenuA + 0x28 &&
                  g_hiddenElements[1] == g_fakeOldRightClickMenu + 0x28 &&
                  g_killedWindows[0] == g_fakeOldRightClickMenu &&
                  GetPtr(h.idler, kIdlerRightClickMenu) == g_fakeNewRightClickMenuA &&
                  HasLog("window: in-game HUD rebuilt at the new logical size") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "right-click menu 21:9 -> 4:3: the stale in-game rightClickMenu is hidden, killed "
              "and replaced by a freshly opened hidden copy");
        SetupFakeValidatedWindow(g_fakeNewRightClickMenuB, sizeof(g_fakeNewRightClickMenuB));
        g_storeNamedOpenResult = g_fakeNewRightClickMenuB;
        PutPtr(h.idler, 0x5388, h.rootWindow);
        PutPtr(h.idler, 0x57d0, h.mapView);
        ClearLogs();
        ResizeInGameTo(h, 2560, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 2560 && GetInt(h.graphics, 0x1dc) == 1080 &&
                  g_idlerLeaveCalls == 2 && g_idlerEnterCalls == 2 &&
                  g_storeNamedOpenCalls == 2 && g_storeContextOpenCalls == 0 &&
                  g_hideCalls == 4 && g_killCalls == 2 &&
                  g_hiddenElements[2] == g_fakeNewRightClickMenuB + 0x28 &&
                  g_hiddenElements[3] == g_fakeNewRightClickMenuA + 0x28 &&
                  g_killedWindows[1] == g_fakeNewRightClickMenuA &&
                  GetPtr(h.idler, kIdlerRightClickMenu) == g_fakeNewRightClickMenuB &&
                  HasLog("window: in-game HUD rebuilt at the new logical size") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "right-click menu 4:3 -> 21:9: the reopened in-game rightClickMenu is replaced "
              "again at the new layout");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "right-click menu: Load succeeds for the null owner test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        IsolatePersistentWindowCleanup(h);
        SetupFakeValidatedWindow(g_fakeNewRightClickMenuA, sizeof(g_fakeNewRightClickMenuA));
        g_storeNamedOpenResult = g_fakeNewRightClickMenuA;
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_storeNamedOpenCalls == 0 &&
                  g_hideCalls == 0 && g_killCalls == 0 &&
                  GetPtr(h.idler, kIdlerRightClickMenu) == nullptr &&
                  HasLog("window: in-game HUD rebuilt at the new logical size") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "right-click menu: a null in-game handle skips the reopen and rebuilds normally");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "right-click menu: Load succeeds for the layout refusal test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        IsolatePersistentWindowCleanup(h);
        SetupFakeValidatedWindow(g_fakeOldRightClickMenu, sizeof(g_fakeOldRightClickMenu));
        PutPtr(g_fakeOldRightClickMenu, 0x28, reinterpret_cast<void*>(0x10));
        PutPtr(h.idler, kIdlerRightClickMenu, g_fakeOldRightClickMenu);
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                  g_idlerEnterCalls == 0 && g_storeNamedOpenCalls == 0 && g_hideCalls == 0 &&
                  g_killCalls == 0 &&
                  GetPtr(h.idler, kIdlerRightClickMenu) == g_fakeOldRightClickMenu &&
                  HasLog("window: in-game HUD rebuild refused - right-click menu window layout "
                         "mismatch") &&
                  HasLog("window: ui rebuild refused render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "right-click menu: an in-game rightClickMenu whose element class is not the pinned "
              "window element refuses the HUD rebuild before leave");
        ClearLogs();
        ResizeInGameTo(h, 3200, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3200 &&
                  HasLog("window: ui rebuild disabled render 3200x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "right-click menu: the rebuild stays disabled after the refusal without retrying");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "right-click menu: Load succeeds for the reopen failure test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        IsolatePersistentWindowCleanup(h);
        SetupFakeValidatedWindow(g_fakeOldRightClickMenu, sizeof(g_fakeOldRightClickMenu));
        PutPtr(h.idler, kIdlerRightClickMenu, g_fakeOldRightClickMenu);
        SetupFakeValidatedWindow(g_fakeNewRightClickMenuA, sizeof(g_fakeNewRightClickMenuA));
        g_storeNamedOpenResult = g_fakeNewRightClickMenuA;
        g_storeNamedOpenRaises = true;
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                  g_idlerEnterCalls == 0 && g_storeNamedOpenCalls == 1 && g_hideCalls == 0 &&
                  g_killCalls == 0 &&
                  GetPtr(h.idler, kIdlerRightClickMenu) == g_fakeOldRightClickMenu &&
                  HasLog("window: in-game HUD rebuild refused - right-click menu could not be "
                         "reopened") &&
                  HasLog("window: ui rebuild refused render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "right-click menu: a faulting store opener refuses the rebuild and keeps the old "
              "window");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "right-click menu: Load succeeds for the kill failure test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        IsolatePersistentWindowCleanup(h);
        SetupFakeValidatedWindow(g_fakeOldRightClickMenu, sizeof(g_fakeOldRightClickMenu));
        PutPtr(h.idler, kIdlerRightClickMenu, g_fakeOldRightClickMenu);
        SetupFakeValidatedWindow(g_fakeNewRightClickMenuA, sizeof(g_fakeNewRightClickMenuA));
        g_storeNamedOpenResult = g_fakeNewRightClickMenuA;
        g_killRaises = true;
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                  g_idlerEnterCalls == 0 && g_hideCalls == 3 && g_killCalls == 2 &&
                  GetPtr(h.idler, kIdlerRightClickMenu) == g_fakeOldRightClickMenu &&
                  HasLog("window: in-game HUD rebuild failed at teardown - right-click menu "
                         "window could not be closed") &&
                  HasLog("window: ui rebuild failed-teardown render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "right-click menu: a rightClickMenu that cannot be closed fails the teardown before "
              "leave and keeps the old handle");
    }
}

void RunBrowserWindowCleanupTests(PluginLoadFn load) {
    static FakeInGameHarness h;
    static const std::size_t delegateOffsets[4] = {0x1448, 0x14e8, 0x1588, 0x1628};
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "browser window: Load succeeds for the aspect round-trip test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        IsolatePersistentWindowCleanup(h);
        SetupFakeValidatedWindow(g_fakeOldBrowserWindow, sizeof(g_fakeOldBrowserWindow));
        PutPtr(h.idler, kIdlerBrowserWindow, g_fakeOldBrowserWindow);
        SetupFakeValidatedWindow(g_fakeNewBrowserWindowA, sizeof(g_fakeNewBrowserWindowA));
        RegisterBrowserChildren(g_fakeNewBrowserWindowA, g_fakeBrowserButtonsA);
        g_storeContextOpenResult = g_fakeNewBrowserWindowA;
        ClearLogs();
        ResizeInGameTo(h, 1024, 768);
        Check(GetInt(h.graphics, 0x1d8) == 1024 && GetInt(h.graphics, 0x1dc) == 768 &&
                  g_idlerLeaveCalls == 1 && g_idlerEnterCalls == 1 &&
                  g_storeNamedOpenCalls == 0 && g_storeContextOpenCalls == 1 &&
                  g_storeOpenStore == h.store &&
                  g_storeOpenContext == static_cast<unsigned char*>(h.idler) + 0x57e8 &&
                  std::strcmp(g_lastStoreOpenName, "browser_window") == 0 && g_bindCalls == 4 &&
                  g_boundControls[0] == g_fakeBrowserButtonsA[0] + 0x60 &&
                  g_boundControls[1] == g_fakeBrowserButtonsA[1] + 0x60 &&
                  g_boundControls[2] == g_fakeBrowserButtonsA[2] + 0x60 &&
                  g_boundControls[3] == g_fakeBrowserButtonsA[3] + 0x60 &&
                  g_boundDelegates[0] == static_cast<unsigned char*>(h.idler) + delegateOffsets[0] &&
                  g_boundDelegates[1] == static_cast<unsigned char*>(h.idler) + delegateOffsets[1] &&
                  g_boundDelegates[2] == static_cast<unsigned char*>(h.idler) + delegateOffsets[2] &&
                  g_boundDelegates[3] == static_cast<unsigned char*>(h.idler) + delegateOffsets[3] &&
                  g_hideCalls == 1 && g_killCalls == 1 &&
                  g_killedWindows[0] == g_fakeOldBrowserWindow &&
                  GetPtr(h.idler, kIdlerBrowserWindow) == g_fakeNewBrowserWindowA &&
                  HasLog("window: in-game HUD rebuilt at the new logical size") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "browser window 21:9 -> 4:3: browser_window is reopened with the idler context, its "
              "back/forward/reload/close buttons are rebound and the old window is killed");
        SetupFakeValidatedWindow(g_fakeNewBrowserWindowB, sizeof(g_fakeNewBrowserWindowB));
        RegisterBrowserChildren(g_fakeNewBrowserWindowB, g_fakeBrowserButtonsB);
        g_storeContextOpenResult = g_fakeNewBrowserWindowB;
        PutPtr(h.idler, 0x5388, h.rootWindow);
        PutPtr(h.idler, 0x57d0, h.mapView);
        ClearLogs();
        ResizeInGameTo(h, 2560, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 2560 && GetInt(h.graphics, 0x1dc) == 1080 &&
                  g_idlerLeaveCalls == 2 && g_idlerEnterCalls == 2 &&
                  g_storeContextOpenCalls == 2 && g_bindCalls == 8 &&
                  g_boundControls[4] == g_fakeBrowserButtonsB[0] + 0x60 &&
                  g_boundDelegates[4] == static_cast<unsigned char*>(h.idler) + delegateOffsets[0] &&
                  g_boundDelegates[7] == static_cast<unsigned char*>(h.idler) + delegateOffsets[3] &&
                  g_hideCalls == 2 && g_killCalls == 2 &&
                  g_killedWindows[1] == g_fakeNewBrowserWindowA &&
                  GetPtr(h.idler, kIdlerBrowserWindow) == g_fakeNewBrowserWindowB &&
                  HasLog("window: in-game HUD rebuilt at the new logical size") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "browser window 4:3 -> 21:9: the reopened browser_window is reopened and rebound "
              "again at the new layout");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "browser window: Load succeeds for the missing child test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        IsolatePersistentWindowCleanup(h);
        SetupFakeValidatedWindow(g_fakeOldBrowserWindow, sizeof(g_fakeOldBrowserWindow));
        PutPtr(h.idler, kIdlerBrowserWindow, g_fakeOldBrowserWindow);
        SetupFakeValidatedWindow(g_fakeNewBrowserWindowA, sizeof(g_fakeNewBrowserWindowA));
        SetupFakeButton(g_fakeBrowserButtonsA[0], 0x80);
        SetupFakeButton(g_fakeBrowserButtonsA[1], 0x80);
        SetupFakeButton(g_fakeBrowserButtonsA[2], 0x80);
        AddFakeChild(g_fakeNewBrowserWindowA, 0, "back", g_fakeBrowserButtonsA[0]);
        AddFakeChild(g_fakeNewBrowserWindowA, 0, "forward", g_fakeBrowserButtonsA[1]);
        AddFakeChild(g_fakeNewBrowserWindowA, 0, "reload", g_fakeBrowserButtonsA[2]);
        g_storeContextOpenResult = g_fakeNewBrowserWindowA;
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                  g_idlerEnterCalls == 0 && g_storeContextOpenCalls == 1 && g_bindCalls == 3 &&
                  g_hideCalls == 1 && g_killCalls == 1 &&
                  g_killedWindows[0] == g_fakeNewBrowserWindowA &&
                  GetPtr(h.idler, kIdlerBrowserWindow) == g_fakeOldBrowserWindow &&
                  HasLog("window: in-game HUD rebuild refused - browser window buttons could not "
                         "be rebound") &&
                  HasLog("window: ui rebuild refused render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "browser window: a browser_window missing the close button is closed again and "
              "refuses the rebuild before leave");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "browser window: Load succeeds for the old layout refusal test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        IsolatePersistentWindowCleanup(h);
        SetupFakeValidatedWindow(g_fakeOldBrowserWindow, sizeof(g_fakeOldBrowserWindow));
        PutPtr(g_fakeOldBrowserWindow, 0x28, reinterpret_cast<void*>(0x10));
        PutPtr(h.idler, kIdlerBrowserWindow, g_fakeOldBrowserWindow);
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                  g_storeContextOpenCalls == 0 && g_hideCalls == 0 && g_killCalls == 0 &&
                  GetPtr(h.idler, kIdlerBrowserWindow) == g_fakeOldBrowserWindow &&
                  HasLog("window: in-game HUD rebuild refused - browser window layout mismatch") &&
                  HasLog("window: ui rebuild refused render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "browser window: an old browser_window with the wrong element class refuses the "
              "rebuild before leave");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "browser window: Load succeeds for the kill failure test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        IsolatePersistentWindowCleanup(h);
        SetupFakeValidatedWindow(g_fakeOldBrowserWindow, sizeof(g_fakeOldBrowserWindow));
        PutPtr(h.idler, kIdlerBrowserWindow, g_fakeOldBrowserWindow);
        SetupFakeValidatedWindow(g_fakeNewBrowserWindowA, sizeof(g_fakeNewBrowserWindowA));
        RegisterBrowserChildren(g_fakeNewBrowserWindowA, g_fakeBrowserButtonsA);
        g_storeContextOpenResult = g_fakeNewBrowserWindowA;
        g_killRaises = true;
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                  g_idlerEnterCalls == 0 && g_bindCalls == 4 && g_hideCalls == 2 &&
                  g_killCalls == 2 &&
                  GetPtr(h.idler, kIdlerBrowserWindow) == g_fakeOldBrowserWindow &&
                  HasLog("window: in-game HUD rebuild failed at teardown - browser window could "
                         "not be closed") &&
                  HasLog("window: ui rebuild failed-teardown render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "browser window: a browser_window that cannot be closed fails the teardown before "
              "leave and keeps the old handle");
    }
}

void RunGotoBoxCleanupTests(PluginLoadFn load) {
    static FakeInGameHarness h;
    static const std::size_t delegateOffsets[3] = {0x10, 0x68, 0xc0};
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "goto box: Load succeeds for the aspect round-trip test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        IsolatePersistentWindowCleanup(h);
        std::memset(g_fakeGotoController, 0, sizeof(g_fakeGotoController));
        PutPtr(g_fakeGotoController, 0,
               reinterpret_cast<void*>(g_mainModuleBase + kGotoBoxControllerVtableRva));
        SetupFakeValidatedWindow(g_fakeOldGotoWindow, sizeof(g_fakeOldGotoWindow));
        PutPtr(g_fakeGotoController, kGotoBoxWindowOffset, g_fakeOldGotoWindow);
        PutPtr(h.idler, kIdlerGotoBox, g_fakeGotoController);
        SetupFakeValidatedWindow(g_fakeNewGotoWindowA, sizeof(g_fakeNewGotoWindowA));
        RegisterGotoChildren(g_fakeNewGotoWindowA, g_fakeGotoButtonsA, g_fakeGotoProvincesA);
        g_storeContextOpenResult = g_fakeNewGotoWindowA;
        ClearLogs();
        ResizeInGameTo(h, 1024, 768);
        Check(GetInt(h.graphics, 0x1d8) == 1024 && GetInt(h.graphics, 0x1dc) == 768 &&
                  g_idlerLeaveCalls == 1 && g_idlerEnterCalls == 1 &&
                  g_storeNamedOpenCalls == 0 && g_storeContextOpenCalls == 1 &&
                  g_storeOpenStore == h.store &&
                  g_storeOpenContext == static_cast<unsigned char*>(h.idler) + 0x57e8 &&
                  std::strcmp(g_lastStoreOpenName, "goto_box") == 0 && g_bindCalls == 3 &&
                  g_boundControls[0] == g_fakeGotoButtonsA[0] + 0x60 &&
                  g_boundControls[1] == g_fakeGotoButtonsA[1] + 0x60 &&
                  g_boundControls[2] == g_fakeGotoButtonsA[2] + 0x60 &&
                  g_boundDelegates[0] ==
                      static_cast<unsigned char*>(g_fakeGotoController) + delegateOffsets[0] &&
                  g_boundDelegates[1] ==
                      static_cast<unsigned char*>(g_fakeGotoController) + delegateOffsets[1] &&
                  g_boundDelegates[2] ==
                      static_cast<unsigned char*>(g_fakeGotoController) + delegateOffsets[2] &&
                  g_provincesRefreshes == 1 && g_fakeGotoProvincesA[0x1e9] == 1 &&
                  GetPtr(g_fakeGotoProvincesA, 0x168) != nullptr && g_hideCalls == 2 &&
                  g_killCalls == 1 && g_hiddenElements[0] == g_fakeNewGotoWindowA + 0x28 &&
                  g_killedWindows[0] == g_fakeOldGotoWindow &&
                  GetPtr(g_fakeGotoController, kGotoBoxWindowOffset) == g_fakeNewGotoWindowA &&
                  GetPtr(h.idler, kIdlerGotoBox) == g_fakeGotoController &&
                  HasLog("window: in-game HUD rebuilt at the new logical size") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "goto box 21:9 -> 4:3: goto_box is reopened with its context, goto/cancel/goto_edit "
              "delegates and provinces state rebuilt, and the old hidden window is killed");
        SetupFakeValidatedWindow(g_fakeNewGotoWindowB, sizeof(g_fakeNewGotoWindowB));
        RegisterGotoChildren(g_fakeNewGotoWindowB, g_fakeGotoButtonsB, g_fakeGotoProvincesB);
        g_storeContextOpenResult = g_fakeNewGotoWindowB;
        PutPtr(h.idler, 0x5388, h.rootWindow);
        PutPtr(h.idler, 0x57d0, h.mapView);
        ClearLogs();
        ResizeInGameTo(h, 2560, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 2560 && GetInt(h.graphics, 0x1dc) == 1080 &&
                  g_idlerLeaveCalls == 2 && g_idlerEnterCalls == 2 &&
                  g_storeContextOpenCalls == 2 && g_bindCalls == 6 &&
                  g_boundDelegates[3] ==
                      static_cast<unsigned char*>(g_fakeGotoController) + delegateOffsets[0] &&
                  g_boundDelegates[5] ==
                      static_cast<unsigned char*>(g_fakeGotoController) + delegateOffsets[2] &&
                  g_provincesRefreshes == 2 && g_fakeGotoProvincesB[0x1e9] == 1 &&
                  g_hideCalls == 4 && g_killCalls == 2 &&
                  g_killedWindows[1] == g_fakeNewGotoWindowA &&
                  GetPtr(g_fakeGotoController, kGotoBoxWindowOffset) == g_fakeNewGotoWindowB &&
                  HasLog("window: in-game HUD rebuilt at the new logical size") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "goto box 4:3 -> 21:9: the reopened goto_box is reopened and rebound again at the "
              "new layout");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "goto box: Load succeeds for the controller vtable refusal test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        IsolatePersistentWindowCleanup(h);
        std::memset(g_fakeGotoController, 0, sizeof(g_fakeGotoController));
        PutPtr(g_fakeGotoController, 0, reinterpret_cast<void*>(0x10));
        SetupFakeValidatedWindow(g_fakeOldGotoWindow, sizeof(g_fakeOldGotoWindow));
        PutPtr(g_fakeGotoController, kGotoBoxWindowOffset, g_fakeOldGotoWindow);
        PutPtr(h.idler, kIdlerGotoBox, g_fakeGotoController);
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                  g_storeContextOpenCalls == 0 && g_hideCalls == 0 && g_killCalls == 0 &&
                  HasLog("window: in-game HUD rebuild refused - goto box controller layout "
                         "mismatch") &&
                  HasLog("window: ui rebuild refused render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "goto box: a goto_box controller vtable mismatch refuses the HUD rebuild before "
              "leave");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "goto box: Load succeeds for the missing provinces test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        IsolatePersistentWindowCleanup(h);
        std::memset(g_fakeGotoController, 0, sizeof(g_fakeGotoController));
        PutPtr(g_fakeGotoController, 0,
               reinterpret_cast<void*>(g_mainModuleBase + kGotoBoxControllerVtableRva));
        SetupFakeValidatedWindow(g_fakeOldGotoWindow, sizeof(g_fakeOldGotoWindow));
        PutPtr(g_fakeGotoController, kGotoBoxWindowOffset, g_fakeOldGotoWindow);
        PutPtr(h.idler, kIdlerGotoBox, g_fakeGotoController);
        SetupFakeValidatedWindow(g_fakeNewGotoWindowA, sizeof(g_fakeNewGotoWindowA));
        SetupFakeButton(g_fakeGotoButtonsA[0], 0x80);
        SetupFakeButton(g_fakeGotoButtonsA[1], 0x80);
        SetupFakeButton(g_fakeGotoButtonsA[2], 0x80);
        AddFakeChild(g_fakeNewGotoWindowA, 0, "goto", g_fakeGotoButtonsA[0]);
        AddFakeChild(g_fakeNewGotoWindowA, 0, "cancel", g_fakeGotoButtonsA[1]);
        AddFakeChild(g_fakeNewGotoWindowA, 1, "goto_edit", g_fakeGotoButtonsA[2]);
        g_storeContextOpenResult = g_fakeNewGotoWindowA;
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                  g_storeContextOpenCalls == 1 && g_bindCalls == 3 && g_hideCalls == 1 &&
                  g_killCalls == 1 && g_killedWindows[0] == g_fakeNewGotoWindowA &&
                  GetPtr(g_fakeGotoController, kGotoBoxWindowOffset) == g_fakeOldGotoWindow &&
                  HasLog("window: in-game HUD rebuild refused - goto box provinces element is "
                         "missing") &&
                  HasLog("window: ui rebuild refused render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "goto box: a reopened goto_box missing the provinces element is closed again and "
              "refuses the rebuild before leave");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "goto box: Load succeeds for the kill failure test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        IsolatePersistentWindowCleanup(h);
        std::memset(g_fakeGotoController, 0, sizeof(g_fakeGotoController));
        PutPtr(g_fakeGotoController, 0,
               reinterpret_cast<void*>(g_mainModuleBase + kGotoBoxControllerVtableRva));
        SetupFakeValidatedWindow(g_fakeOldGotoWindow, sizeof(g_fakeOldGotoWindow));
        PutPtr(g_fakeGotoController, kGotoBoxWindowOffset, g_fakeOldGotoWindow);
        PutPtr(h.idler, kIdlerGotoBox, g_fakeGotoController);
        SetupFakeValidatedWindow(g_fakeNewGotoWindowA, sizeof(g_fakeNewGotoWindowA));
        RegisterGotoChildren(g_fakeNewGotoWindowA, g_fakeGotoButtonsA, g_fakeGotoProvincesA);
        g_storeContextOpenResult = g_fakeNewGotoWindowA;
        g_killRaises = true;
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                  g_bindCalls == 3 && g_provincesRefreshes == 1 && g_hideCalls == 3 &&
                  g_killCalls == 2 &&
                  GetPtr(g_fakeGotoController, kGotoBoxWindowOffset) == g_fakeOldGotoWindow &&
                  HasLog("window: in-game HUD rebuild failed at teardown - goto box window could "
                         "not be closed") &&
                  HasLog("window: ui rebuild failed-teardown render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "goto box: a goto_box window that cannot be closed fails the teardown before leave "
              "and keeps the old window handle");
    }
}

void RunLedgerCleanupTests(PluginLoadFn load) {
    static FakeInGameHarness h;
    static const std::size_t delegateOffsets[3] = {0x120, 0x178, 0x1d0};
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "ledger: Load succeeds for the aspect round-trip test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        IsolatePersistentWindowCleanup(h);
        std::memset(g_fakeLedgerController, 0, sizeof(g_fakeLedgerController));
        PutPtr(g_fakeLedgerController, 0,
               reinterpret_cast<void*>(g_mainModuleBase + kLedgerControllerVtableRva));
        SetupFakeValidatedWindow(g_fakeOldLedgerWindow, sizeof(g_fakeOldLedgerWindow));
        PutPtr(g_fakeLedgerController, kLedgerWindowOffset, g_fakeOldLedgerWindow);
        PutPtr(h.idler, kIdlerLedger, g_fakeLedgerController);
        SetupFakeValidatedWindow(g_fakeNewLedgerWindowA, sizeof(g_fakeNewLedgerWindowA));
        RegisterLedgerChildren(g_fakeNewLedgerWindowA, g_fakeLedgerButtonsA);
        g_storeContextOpenResult = g_fakeNewLedgerWindowA;
        ClearLogs();
        ResizeInGameTo(h, 1024, 768);
        Check(GetInt(h.graphics, 0x1d8) == 1024 && GetInt(h.graphics, 0x1dc) == 768 &&
                  g_idlerLeaveCalls == 1 && g_idlerEnterCalls == 1 &&
                  g_storeNamedOpenCalls == 0 && g_storeContextOpenCalls == 1 &&
                  g_storeOpenStore == h.store &&
                  g_storeOpenContext == static_cast<unsigned char*>(h.idler) + 0x57e8 &&
                  std::strcmp(g_lastStoreOpenName, "ledger") == 0 && g_bindCalls == 3 &&
                  g_boundControls[0] == g_fakeLedgerButtonsA[0] + 0x60 &&
                  g_boundControls[1] == g_fakeLedgerButtonsA[1] + 0x60 &&
                  g_boundControls[2] == g_fakeLedgerButtonsA[2] + 0x60 &&
                  g_boundDelegates[0] ==
                      static_cast<unsigned char*>(g_fakeLedgerController) + delegateOffsets[0] &&
                  g_boundDelegates[1] ==
                      static_cast<unsigned char*>(g_fakeLedgerController) + delegateOffsets[1] &&
                  g_boundDelegates[2] ==
                      static_cast<unsigned char*>(g_fakeLedgerController) + delegateOffsets[2] &&
                  g_fakeLedgerController[0x51] == 1 && g_hideCalls == 2 && g_killCalls == 1 &&
                  g_hiddenElements[0] == g_fakeNewLedgerWindowA + 0x28 &&
                  g_killedWindows[0] == g_fakeOldLedgerWindow &&
                  GetPtr(g_fakeLedgerController, kLedgerWindowOffset) == g_fakeNewLedgerWindowA &&
                  HasLog("window: in-game HUD rebuilt at the new logical size") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "ledger 21:9 -> 4:3: ledger is reopened with the idler context, prev/next/close "
              "rebound and the old hidden window killed while keeping the controller handle valid");
        SetupFakeValidatedWindow(g_fakeNewLedgerWindowB, sizeof(g_fakeNewLedgerWindowB));
        RegisterLedgerChildren(g_fakeNewLedgerWindowB, g_fakeLedgerButtonsB);
        g_storeContextOpenResult = g_fakeNewLedgerWindowB;
        PutPtr(h.idler, 0x5388, h.rootWindow);
        PutPtr(h.idler, 0x57d0, h.mapView);
        ClearLogs();
        ResizeInGameTo(h, 2560, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 2560 && GetInt(h.graphics, 0x1dc) == 1080 &&
                  g_idlerLeaveCalls == 2 && g_idlerEnterCalls == 2 &&
                  g_storeContextOpenCalls == 2 && g_bindCalls == 6 &&
                  g_boundDelegates[3] ==
                      static_cast<unsigned char*>(g_fakeLedgerController) + delegateOffsets[0] &&
                  g_boundDelegates[5] ==
                      static_cast<unsigned char*>(g_fakeLedgerController) + delegateOffsets[2] &&
                  g_hideCalls == 4 && g_killCalls == 2 &&
                  g_killedWindows[1] == g_fakeNewLedgerWindowA &&
                  GetPtr(g_fakeLedgerController, kLedgerWindowOffset) == g_fakeNewLedgerWindowB &&
                  HasLog("window: in-game HUD rebuilt at the new logical size") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "ledger 4:3 -> 21:9: the reopened ledger is reopened and rebound again at the new "
              "layout");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "ledger: Load succeeds for the missing child test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        IsolatePersistentWindowCleanup(h);
        std::memset(g_fakeLedgerController, 0, sizeof(g_fakeLedgerController));
        PutPtr(g_fakeLedgerController, 0,
               reinterpret_cast<void*>(g_mainModuleBase + kLedgerControllerVtableRva));
        SetupFakeValidatedWindow(g_fakeOldLedgerWindow, sizeof(g_fakeOldLedgerWindow));
        PutPtr(g_fakeLedgerController, kLedgerWindowOffset, g_fakeOldLedgerWindow);
        PutPtr(h.idler, kIdlerLedger, g_fakeLedgerController);
        SetupFakeValidatedWindow(g_fakeNewLedgerWindowA, sizeof(g_fakeNewLedgerWindowA));
        SetupFakeButton(g_fakeLedgerButtonsA[0], 0x80);
        SetupFakeButton(g_fakeLedgerButtonsA[1], 0x80);
        AddFakeChild(g_fakeNewLedgerWindowA, 0, "prev", g_fakeLedgerButtonsA[0]);
        AddFakeChild(g_fakeNewLedgerWindowA, 0, "next", g_fakeLedgerButtonsA[1]);
        g_storeContextOpenResult = g_fakeNewLedgerWindowA;
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                  g_storeContextOpenCalls == 1 && g_bindCalls == 2 && g_hideCalls == 1 &&
                  g_killCalls == 1 && g_killedWindows[0] == g_fakeNewLedgerWindowA &&
                  GetPtr(g_fakeLedgerController, kLedgerWindowOffset) == g_fakeOldLedgerWindow &&
                  HasLog("window: in-game HUD rebuild refused - ledger buttons could not be "
                         "rebound") &&
                  HasLog("window: ui rebuild refused render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "ledger: a reopened ledger missing the close button is closed again and refuses "
              "the rebuild before leave");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "ledger: Load succeeds for the controller vtable refusal test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        IsolatePersistentWindowCleanup(h);
        std::memset(g_fakeLedgerController, 0, sizeof(g_fakeLedgerController));
        PutPtr(g_fakeLedgerController, 0, reinterpret_cast<void*>(0x10));
        SetupFakeValidatedWindow(g_fakeOldLedgerWindow, sizeof(g_fakeOldLedgerWindow));
        PutPtr(g_fakeLedgerController, kLedgerWindowOffset, g_fakeOldLedgerWindow);
        PutPtr(h.idler, kIdlerLedger, g_fakeLedgerController);
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                  g_storeContextOpenCalls == 0 && g_hideCalls == 0 && g_killCalls == 0 &&
                  HasLog("window: in-game HUD rebuild refused - ledger controller layout "
                         "mismatch") &&
                  HasLog("window: ui rebuild refused render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "ledger: a ledger controller vtable mismatch refuses the HUD rebuild before leave");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "ledger: Load succeeds for the kill failure test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        IsolatePersistentWindowCleanup(h);
        std::memset(g_fakeLedgerController, 0, sizeof(g_fakeLedgerController));
        PutPtr(g_fakeLedgerController, 0,
               reinterpret_cast<void*>(g_mainModuleBase + kLedgerControllerVtableRva));
        SetupFakeValidatedWindow(g_fakeOldLedgerWindow, sizeof(g_fakeOldLedgerWindow));
        PutPtr(g_fakeLedgerController, kLedgerWindowOffset, g_fakeOldLedgerWindow);
        PutPtr(h.idler, kIdlerLedger, g_fakeLedgerController);
        SetupFakeValidatedWindow(g_fakeNewLedgerWindowA, sizeof(g_fakeNewLedgerWindowA));
        RegisterLedgerChildren(g_fakeNewLedgerWindowA, g_fakeLedgerButtonsA);
        g_storeContextOpenResult = g_fakeNewLedgerWindowA;
        g_killRaises = true;
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                  g_bindCalls == 3 && g_hideCalls == 3 && g_killCalls == 2 &&
                  GetPtr(g_fakeLedgerController, kLedgerWindowOffset) == g_fakeOldLedgerWindow &&
                  HasLog("window: in-game HUD rebuild failed at teardown - ledger window could "
                         "not be closed") &&
                  HasLog("window: ui rebuild failed-teardown render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "ledger: a ledger window that cannot be closed fails the teardown before leave and "
              "keeps the old window handle");
    }
}

void RunUnitPanelReorgCleanupTests(PluginLoadFn load) {
    static FakeInGameHarness h;
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "unit-panel/reorg: Load succeeds for the aspect round-trip test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        IsolatePersistentWindowCleanup(h);
        PopulateFakeUnitPanel(2);
        PutPtr(h.idler, kIdlerUnitPanel, g_fakeUnitPanelController);
        PopulateFakeReorg();
        PutPtr(h.idler, kIdlerReorg, g_fakeReorgController);
        ClearLogs();
        ResizeInGameTo(h, 1024, 768);
        Check(GetInt(h.graphics, 0x1d8) == 1024 && GetInt(h.graphics, 0x1dc) == 768 &&
                  g_idlerLeaveCalls == 1 && g_idlerEnterCalls == 1 && g_hideCalls == 8 &&
                  g_killCalls == 8 &&
                  g_killedWindows[0] == g_fakeUnitPanelWindow &&
                  g_killedWindows[1] == g_fakeSubunitWindows[0] &&
                  g_killedWindows[2] == g_fakeSubunitWindows[1] &&
                  g_killedWindows[3] == g_fakeSubunitWindows[2] &&
                  g_killedWindows[4] == g_fakeSubunitWindows[3] &&
                  g_killedWindows[5] == g_fakeSubunitWindows[4] &&
                  g_killedWindows[6] == g_fakeSubunitWindows[5] &&
                  g_killedWindows[7] == g_fakeReorgWindow &&
                  GetPtr(g_fakeUnitPanelController, kUnitPanelWindowOffset) == nullptr &&
                  GetPtr(g_fakeSubunitEntries[0], kSubunitEntryWindowOffset) == nullptr &&
                  GetPtr(g_fakeSubunitEntries[5], kSubunitEntryWindowOffset) == nullptr &&
                  GetPtr(g_fakeReorgController, kReorgWindowOffset) == nullptr &&
                  GetPtr(h.idler, kIdlerUnitPanel) == nullptr &&
                  GetPtr(h.idler, kIdlerReorg) == nullptr &&
                  HasLog("window: in-game HUD rebuilt at the new logical size") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "unit-panel/reorg 21:9 -> 4:3: the old generation's unitpanel/navy window, six "
              "subunit_entry windows and reorg_window are hidden and killed before leave and "
              "all handles cleared");
        PopulateFakeUnitPanel(1);
        PutPtr(h.idler, kIdlerUnitPanel, g_fakeUnitPanelController);
        PopulateFakeReorg();
        PutPtr(h.idler, kIdlerReorg, g_fakeReorgController);
        PutPtr(h.idler, 0x5388, h.rootWindow);
        PutPtr(h.idler, 0x57d0, h.mapView);
        ClearLogs();
        ResizeInGameTo(h, 2560, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 2560 && GetInt(h.graphics, 0x1dc) == 1080 &&
                  g_idlerLeaveCalls == 2 && g_idlerEnterCalls == 2 && g_hideCalls == 13 &&
                  g_killCalls == 13 &&
                  g_killedWindows[8] == g_fakeUnitPanelWindow &&
                  g_killedWindows[9] == g_fakeSubunitWindows[0] &&
                  g_killedWindows[10] == g_fakeSubunitWindows[1] &&
                  g_killedWindows[11] == g_fakeSubunitWindows[2] &&
                  g_killedWindows[12] == g_fakeReorgWindow &&
                  GetPtr(h.idler, kIdlerUnitPanel) == nullptr &&
                  GetPtr(h.idler, kIdlerReorg) == nullptr &&
                  HasLog("window: in-game HUD rebuilt at the new logical size") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "unit-panel/reorg 4:3 -> 21:9: the next generation's controller windows are torn "
              "down again and the controller handles cleared");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "unit-panel/reorg: Load succeeds for the null controllers test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        IsolatePersistentWindowCleanup(h);
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_hideCalls == 0 && g_killCalls == 0 &&
                  HasLog("window: in-game HUD rebuilt at the new logical size") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "unit-panel/reorg: null controller handles skip the cleanup and rebuild normally");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "unit-panel/reorg: Load succeeds for the unit-panel vtable test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        IsolatePersistentWindowCleanup(h);
        PopulateFakeUnitPanel(1);
        PutPtr(g_fakeUnitPanelController, 0, reinterpret_cast<void*>(0x10));
        PutPtr(h.idler, kIdlerUnitPanel, g_fakeUnitPanelController);
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                  g_hideCalls == 0 && g_killCalls == 0 &&
                  HasLog("window: in-game HUD rebuild refused - unit-panel controller layout "
                         "mismatch") &&
                  HasLog("window: ui rebuild refused render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "unit-panel/reorg: a unit-panel controller vtable mismatch refuses the HUD rebuild "
              "before leave");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "unit-panel/reorg: Load succeeds for the subunit entry test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        IsolatePersistentWindowCleanup(h);
        PopulateFakeUnitPanel(1);
        PutPtr(g_fakeSubunitEntries[1], 0, reinterpret_cast<void*>(0x10));
        PutPtr(h.idler, kIdlerUnitPanel, g_fakeUnitPanelController);
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 && g_hideCalls == 2 &&
                  g_killCalls == 2 && g_killedWindows[0] == g_fakeUnitPanelWindow &&
                  g_killedWindows[1] == g_fakeSubunitWindows[0] &&
                  GetPtr(g_fakeUnitPanelController, kUnitPanelWindowOffset) == nullptr &&
                  GetPtr(h.idler, kIdlerUnitPanel) == g_fakeUnitPanelController &&
                  HasLog("window: in-game HUD rebuild refused - subunit entry layout mismatch") &&
                  HasLog("window: ui rebuild refused render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "unit-panel/reorg: a subunit entry vtable mismatch refuses the rebuild before leave "
              "after the already-processed windows were killed");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "unit-panel/reorg: Load succeeds for the entry list layout test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        IsolatePersistentWindowCleanup(h);
        PopulateFakeUnitPanel(1);
        PutInt(g_fakeUnitPanelController, 0x58, 2);
        PutPtr(h.idler, kIdlerUnitPanel, g_fakeUnitPanelController);
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 && g_hideCalls == 2 &&
                  g_killCalls == 2 && g_killedWindows[0] == g_fakeUnitPanelWindow &&
                  g_killedWindows[1] == g_fakeSubunitWindows[0] &&
                  HasLog("window: in-game HUD rebuild refused - unit-panel entry list layout "
                         "mismatch") &&
                  HasLog("window: ui rebuild refused render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "unit-panel/reorg: an entry list count that disagrees with the linked nodes "
              "refuses the rebuild before leave after the processed windows were killed");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "unit-panel/reorg: Load succeeds for the reorg vtable test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        IsolatePersistentWindowCleanup(h);
        PopulateFakeReorg();
        PutPtr(g_fakeReorgController, 0, reinterpret_cast<void*>(0x10));
        PutPtr(h.idler, kIdlerReorg, g_fakeReorgController);
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                  g_hideCalls == 0 && g_killCalls == 0 &&
                  HasLog("window: in-game HUD rebuild refused - reorg controller layout "
                         "mismatch") &&
                  HasLog("window: ui rebuild refused render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "unit-panel/reorg: a reorg controller vtable mismatch refuses the HUD rebuild "
              "before leave");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "unit-panel/reorg: Load succeeds for the kill failure test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        IsolatePersistentWindowCleanup(h);
        PopulateFakeUnitPanel(1);
        PutPtr(h.idler, kIdlerUnitPanel, g_fakeUnitPanelController);
        g_killRaises = true;
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 && g_hideCalls == 1 &&
                  g_killCalls == 1 &&
                  GetPtr(g_fakeUnitPanelController, kUnitPanelWindowOffset) ==
                      g_fakeUnitPanelWindow &&
                  GetPtr(h.idler, kIdlerUnitPanel) == g_fakeUnitPanelController &&
                  HasLog("window: in-game HUD rebuild failed at teardown - unit-panel window "
                         "could not be closed") &&
                  HasLog("window: ui rebuild failed-teardown render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "unit-panel/reorg: a unit-panel window that cannot be closed fails the teardown "
              "before leave and keeps the controller handle");
    }
}

void RunMenuSettingsCleanupTests(PluginLoadFn load) {
    static FakeInGameHarness h;
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "menu settings: Load succeeds for the aspect round-trip test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        IsolatePersistentWindowCleanup(h);
        SetupFakeMenuSettingsDefinition();
        SetupFakeMenuSettingsWindowWithDefinition(g_fakeOldMenuSettings,
                                                  g_fakeMenuSettingsDefinition);
        SetupFakeMenuSettingsWindowWithDefinition(g_fakeStaleMenuSettings,
                                                  g_fakeMenuSettingsDefinition);
        SetupFakeMenuSettingsController(g_fakeOldMenuSettings);
        PutPtr(h.idler, kIdlerMenuSettingsController, g_fakeMenuSettingsController);
        g_fakeMenuSettingsRegistry[0] = g_fakeOldMenuSettings + 0x28;
        g_fakeMenuSettingsRegistry[1] = g_fakeStaleMenuSettings + 0x28;
        SetStoreRegistry(h.store, g_fakeMenuSettingsRegistry, 2);
        ClearLogs();
        ResizeInGameTo(h, 1024, 768);
        Check(GetInt(h.graphics, 0x1d8) == 1024 && GetInt(h.graphics, 0x1dc) == 768 &&
                  g_idlerLeaveCalls == 1 && g_idlerEnterCalls == 1 && g_hideCalls == 2 &&
                  g_killCalls == 1 &&
                  g_hiddenElements[0] == g_fakeOldMenuSettings + 0x28 &&
                  g_hiddenElements[1] == g_fakeStaleMenuSettings + 0x28 &&
                  g_killedWindows[0] == g_fakeStaleMenuSettings &&
                  GetPtr(g_fakeMenuSettingsController, 0x990) == g_fakeOldMenuSettings &&
                  GetPtr(h.idler, kIdlerMenuSettingsController) ==
                      g_fakeMenuSettingsController &&
                  HasLog("window: in-game HUD rebuild closed 1 stale menu_settings window(s)") &&
                  HasLog("window: in-game HUD rebuilt at the new logical size") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "menu settings 21:9 -> 4:3: the live in-game Options window is hidden before leave "
              "and the stale same-definition menu_settings window in the store registry is "
              "hidden and killed");
        SetupFakeMenuSettingsDefinition();
        SetupFakeMenuSettingsWindowWithDefinition(g_fakeNewMenuSettings,
                                                  g_fakeMenuSettingsDefinition);
        SetupFakeMenuSettingsWindowWithDefinition(g_fakeStaleMenuSettingsB,
                                                  g_fakeMenuSettingsDefinition);
        SetupFakeMenuSettingsController(g_fakeNewMenuSettings);
        PutPtr(h.idler, kIdlerMenuSettingsController, g_fakeMenuSettingsController);
        g_fakeMenuSettingsRegistry[0] = g_fakeNewMenuSettings + 0x28;
        g_fakeMenuSettingsRegistry[1] = g_fakeStaleMenuSettingsB + 0x28;
        SetStoreRegistry(h.store, g_fakeMenuSettingsRegistry, 2);
        PutPtr(h.idler, 0x5388, h.rootWindow);
        PutPtr(h.idler, 0x57d0, h.mapView);
        ClearLogs();
        ResizeInGameTo(h, 2560, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 2560 && GetInt(h.graphics, 0x1dc) == 1080 &&
                  g_idlerLeaveCalls == 2 && g_idlerEnterCalls == 2 && g_hideCalls == 4 &&
                  g_killCalls == 2 &&
                  g_hiddenElements[2] == g_fakeNewMenuSettings + 0x28 &&
                  g_hiddenElements[3] == g_fakeStaleMenuSettingsB + 0x28 &&
                  g_killedWindows[1] == g_fakeStaleMenuSettingsB &&
                  HasLog("window: in-game HUD rebuild closed 1 stale menu_settings window(s)") &&
                  HasLog("window: in-game HUD rebuilt at the new logical size") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "menu settings 4:3 -> 21:9: the newly entered Options window is hidden and the new "
              "stale registry copy killed again");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "menu settings: Load succeeds for the null controller test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        IsolatePersistentWindowCleanup(h);
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_hideCalls == 0 && g_killCalls == 0 &&
                  HasLog("window: in-game HUD rebuilt at the new logical size") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "menu settings: a null in-game Options controller skips the cleanup");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "menu settings: Load succeeds for the controller vtable test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        IsolatePersistentWindowCleanup(h);
        SetupFakeMenuSettingsDefinition();
        SetupFakeMenuSettingsWindowWithDefinition(g_fakeOldMenuSettings,
                                                  g_fakeMenuSettingsDefinition);
        SetupFakeMenuSettingsController(g_fakeOldMenuSettings);
        PutPtr(g_fakeMenuSettingsController, 0, reinterpret_cast<void*>(0x10));
        PutPtr(h.idler, kIdlerMenuSettingsController, g_fakeMenuSettingsController);
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 && g_hideCalls == 0 &&
                  g_killCalls == 0 &&
                  HasLog("window: in-game HUD rebuild refused - menu settings controller layout "
                         "mismatch") &&
                  HasLog("window: ui rebuild refused render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "menu settings: an in-game Options controller vtable mismatch refuses the rebuild "
              "before leave");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "menu settings: Load succeeds for the window mismatch test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        IsolatePersistentWindowCleanup(h);
        SetupFakeMenuSettingsDefinition();
        SetupFakeMenuSettingsWindowWithDefinition(g_fakeOldMenuSettings,
                                                  g_fakeMenuSettingsDefinition);
        PutPtr(g_fakeOldMenuSettings, 0x28, reinterpret_cast<void*>(0x10));
        SetupFakeMenuSettingsController(g_fakeOldMenuSettings);
        PutPtr(h.idler, kIdlerMenuSettingsController, g_fakeMenuSettingsController);
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 && g_hideCalls == 0 &&
                  g_killCalls == 0 &&
                  HasLog("window: in-game HUD rebuild refused - menu settings window layout "
                         "mismatch") &&
                  HasLog("window: ui rebuild refused render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "menu settings: an Options window with the wrong element class refuses the rebuild "
              "before leave");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "menu settings: Load succeeds for the hide failure test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        IsolatePersistentWindowCleanup(h);
        SetupFakeMenuSettingsDefinition();
        SetupFakeMenuSettingsWindowWithDefinition(g_fakeOldMenuSettings,
                                                  g_fakeMenuSettingsDefinition);
        SetupFakeMenuSettingsController(g_fakeOldMenuSettings);
        PutPtr(h.idler, kIdlerMenuSettingsController, g_fakeMenuSettingsController);
        SetStoreRegistry(h.store, g_fakeMenuSettingsRegistry, 0);
        g_hideRaises = true;
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 && g_hideCalls == 1 &&
                  g_killCalls == 0 &&
                  GetPtr(g_fakeMenuSettingsController, 0x990) == g_fakeOldMenuSettings &&
                  HasLog("window: in-game HUD rebuild failed at teardown - menu settings window "
                         "could not be hidden") &&
                  HasLog("window: ui rebuild failed-teardown render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "menu settings: an Options window that cannot be hidden fails the teardown before "
              "leave and keeps the live window");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "menu settings: Load succeeds for the stale kill failure test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        IsolatePersistentWindowCleanup(h);
        SetupFakeMenuSettingsDefinition();
        SetupFakeMenuSettingsWindowWithDefinition(g_fakeOldMenuSettings,
                                                  g_fakeMenuSettingsDefinition);
        SetupFakeMenuSettingsWindowWithDefinition(g_fakeStaleMenuSettings,
                                                  g_fakeMenuSettingsDefinition);
        SetupFakeMenuSettingsController(g_fakeOldMenuSettings);
        PutPtr(h.idler, kIdlerMenuSettingsController, g_fakeMenuSettingsController);
        g_fakeMenuSettingsRegistry[0] = g_fakeOldMenuSettings + 0x28;
        g_fakeMenuSettingsRegistry[1] = g_fakeStaleMenuSettings + 0x28;
        SetStoreRegistry(h.store, g_fakeMenuSettingsRegistry, 2);
        g_killRaises = true;
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 && g_hideCalls == 2 &&
                  g_killCalls == 1 &&
                  GetPtr(g_fakeMenuSettingsController, 0x990) == g_fakeOldMenuSettings &&
                  HasLog("window: in-game HUD rebuild failed at teardown - stale menu settings "
                         "window state is unreadable or could not be closed") &&
                  HasLog("window: ui rebuild failed-teardown render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "menu settings: a stale menu_settings window that cannot be closed fails the "
              "teardown before leave");
    }
}

void RunOldGenerationWindowCleanupTests(PluginLoadFn load) {
    static FakeInGameHarness h;
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "old-generation cleanup: Load succeeds for the retire test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        IsolatePersistentWindowCleanup(h);

        SetupFakeOldGenDefinition(g_fakeOldGenDefinitionA, kWindowDefinitionVtableRva);
        SetupFakeOldGenDefinition(g_fakeOldGenDefinitionB, kWindowDefinitionVtableRva);
        SetupFakeOldGenDefinition(g_fakeOldGenDefinitionC, kWindowDefinitionVtableRva);
        SetupFakeOldGenDefinition(g_fakeOldGenDefinitionU, kWindowDefinitionVtableRva);
        SetupFakeOldGenDefinition(g_fakeOldGenSpecialDefinition,
                                  kSpecialWindowDefinitionVtableRva);
        SetupFakeOldGenDefinition(g_fakeOldGenBadDefinition, 0x10);
        SetupFakeOldGenWindow(g_fakeOldGenRoot, sizeof(g_fakeOldGenRoot),
                              g_fakeOldGenDefinitionA);
        SetupFakeOldGenSpecialWindow(g_fakeOldGenSpecial, sizeof(g_fakeOldGenSpecial),
                                     g_fakeOldGenSpecialDefinition);
        SetupFakeOldGenSpecialWindow(g_fakeOldGenFreshSpecial,
                                     sizeof(g_fakeOldGenFreshSpecial),
                                     g_fakeOldGenSpecialDefinition);
        SetupFakeOldGenWindow(g_fakeOldGenChild, sizeof(g_fakeOldGenChild),
                              g_fakeOldGenDefinitionB);
        SetupFakeOldGenWindow(g_fakeOldGenStandalone, sizeof(g_fakeOldGenStandalone),
                              g_fakeOldGenDefinitionC);
        SetupFakeOldGenWindow(g_fakeOldGenUnrelated, sizeof(g_fakeOldGenUnrelated),
                              g_fakeOldGenDefinitionU);
        SetupFakeOldGenWindow(g_fakeOldGenDying, sizeof(g_fakeOldGenDying),
                              g_fakeOldGenDefinitionA);
        PutByte(g_fakeOldGenDying, 0x84, 0x80);
        SetupFakeOldGenWindow(g_fakeOldGenBadDefWindow, sizeof(g_fakeOldGenBadDefWindow),
                              g_fakeOldGenBadDefinition);
        SetupFakeOldGenWindow(g_fakeOldGenFreshRoot, sizeof(g_fakeOldGenFreshRoot),
                              g_fakeOldGenDefinitionA);
        SetupFakeOldGenWindow(g_fakeOldGenFreshChild, sizeof(g_fakeOldGenFreshChild),
                              g_fakeOldGenDefinitionB);
        SetupFakeOldGenWindow(g_fakeOldGenFreshStandalone, sizeof(g_fakeOldGenFreshStandalone),
                              g_fakeOldGenDefinitionC);
        std::memset(g_fakeOldGenTreeLink, 0, sizeof(g_fakeOldGenTreeLink));
        PutPtr(g_fakeOldGenTreeLink, 0x20, g_fakeOldGenChild);
        PutPtr(g_fakeOldGenRoot, 0x780, g_fakeOldGenTreeLink);
        PutPtr(g_fakeOldGenRoot, 0x788,
               g_fakeOldGenTreeLink + sizeof(g_fakeOldGenTreeLink));
        std::memset(g_fakeOldGenNonWindow, 0, sizeof(g_fakeOldGenNonWindow));
        PutPtr(g_fakeOldGenNonWindow, 0,
               reinterpret_cast<void*>(g_mainModuleBase + 0x105AA20));

        std::memset(g_fakeOldGenRegistry, 0, sizeof(g_fakeOldGenRegistry));
        std::memset(g_fakeOldGenFreshList, 0, sizeof(g_fakeOldGenFreshList));
        int n = 0;
        g_fakeOldGenRegistry[n++] = g_fakeOldGenRoot + 0x28;
        g_fakeOldGenRegistry[n++] = g_fakeOldGenChild + 0x28;
        g_fakeOldGenRegistry[n++] = g_fakeOldGenStandalone + 0x28;
        g_fakeOldGenRegistry[n++] = g_fakeOldGenSpecial + 0x28;
        g_fakeOldGenRegistry[n++] = g_fakeOldGenUnrelated + 0x28;
        g_fakeOldGenRegistry[n++] = g_fakeOldGenDying + 0x28;
        g_fakeOldGenRegistry[n++] = g_fakeOldGenBadDefWindow + 0x28;
        g_fakeOldGenRegistry[n++] = g_fakeOldGenNonWindow;
        g_fakeOldGenRegistry[n++] = nullptr;
        g_fakeOldGenRegistryCount = n;
        SetStoreRegistry(h.store, g_fakeOldGenRegistry, n);
        g_fakeOldGenFreshList[0] = g_fakeOldGenFreshRoot;
        g_fakeOldGenFreshList[1] = g_fakeOldGenFreshChild;
        g_fakeOldGenFreshList[2] = g_fakeOldGenFreshStandalone;
        g_fakeOldGenFreshList[3] = g_fakeOldGenFreshSpecial;
        g_fakeOldGenFreshCount = 4;
        g_fakeIdlerEnterExtra = FakeOldGenAppendFreshOnEnter;
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 1 &&
                  g_idlerEnterCalls == 1 && g_hideCalls == 3 && g_killCalls == 3 &&
                  g_killedWindows[0] == g_fakeOldGenRoot &&
                  g_killedWindows[1] == g_fakeOldGenStandalone &&
                  g_killedWindows[2] == g_fakeOldGenSpecial &&
                  g_hiddenElements[0] == g_fakeOldGenRoot + 0x28 &&
                  g_hiddenElements[1] == g_fakeOldGenStandalone + 0x28 &&
                  g_hiddenElements[2] == g_fakeOldGenSpecial + 0x28 &&
                  GetByte(g_fakeOldGenRoot, 0x84) == 0x80 &&
                  GetByte(g_fakeOldGenStandalone, 0x84) == 0x80 &&
                  GetByte(g_fakeOldGenSpecial, 0x84) == 0x80 &&
                  GetByte(g_fakeOldGenChild, 0x84) == 0x00 &&
                  GetByte(g_fakeOldGenUnrelated, 0x84) == 0x00 &&
                  GetByte(g_fakeOldGenDying, 0x84) == 0x80 &&
                  GetByte(g_fakeOldGenBadDefWindow, 0x84) == 0x00 &&
                  GetByte(g_fakeOldGenFreshRoot, 0x84) == 0x00 &&
                  GetByte(g_fakeOldGenFreshSpecial, 0x84) == 0x00 &&
                  HasLog("window: in-game HUD rebuild closed 3 stale old-generation window(s)") &&
                  HasLog("window: in-game HUD rebuilt at the new logical size") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "old-generation cleanup: old enter-owned windows with a fresh same-definition "
              "copy (including the special full-screen window class) are retired, subwindow "
              "descendants are not killed twice, and unrelated, dying, mismatched-definition "
              "and non-window registry entries are left alone");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "old-generation cleanup: Load succeeds for the round-trip test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        IsolatePersistentWindowCleanup(h);

        SetupFakeOldGenDefinition(g_fakeOldGenDefinitionA, kWindowDefinitionVtableRva);
        SetupFakeOldGenDefinition(g_fakeOldGenDefinitionB, kWindowDefinitionVtableRva);
        for (int i = 0; i < 2; ++i) {
            void* def = i == 0 ? g_fakeOldGenDefinitionA : g_fakeOldGenDefinitionB;
            SetupFakeOldGenWindow(g_fakeOldGenRoundTripOld[i], 0x100, def);
            SetupFakeOldGenWindow(g_fakeOldGenRoundTripGen1[i], 0x100, def);
            SetupFakeOldGenWindow(g_fakeOldGenRoundTripGen2[i], 0x100, def);
        }
        std::memset(g_fakeOldGenRegistry, 0, sizeof(g_fakeOldGenRegistry));
        std::memset(g_fakeOldGenFreshList, 0, sizeof(g_fakeOldGenFreshList));
        g_fakeOldGenRegistry[0] = g_fakeOldGenRoundTripOld[0] + 0x28;
        g_fakeOldGenRegistry[1] = g_fakeOldGenRoundTripOld[1] + 0x28;
        g_fakeOldGenRegistryCount = 2;
        SetStoreRegistry(h.store, g_fakeOldGenRegistry, g_fakeOldGenRegistryCount);
        g_fakeOldGenFreshList[0] = g_fakeOldGenRoundTripGen1[0];
        g_fakeOldGenFreshList[1] = g_fakeOldGenRoundTripGen1[1];
        g_fakeOldGenFreshCount = 2;
        g_fakeIdlerEnterExtra = FakeOldGenAppendFreshOnEnter;
        ClearLogs();
        ResizeInGameTo(h, 1024, 768);
        Check(GetInt(h.graphics, 0x1d8) == 1024 && g_idlerLeaveCalls == 1 &&
                  g_idlerEnterCalls == 1 && g_killCalls == 2 &&
                  g_killedWindows[0] == g_fakeOldGenRoundTripOld[0] &&
                  g_killedWindows[1] == g_fakeOldGenRoundTripOld[1] &&
                  GetByte(g_fakeOldGenRoundTripGen1[0], 0x84) == 0x00 &&
                  GetByte(g_fakeOldGenRoundTripGen1[1], 0x84) == 0x00 &&
                  HasLog("window: in-game HUD rebuild closed 2 stale old-generation window(s)") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "old-generation cleanup 21:9 -> 4:3: the old generation is retired and the fresh "
              "windows stay alive");
        g_fakeOldGenFreshList[0] = g_fakeOldGenRoundTripGen2[0];
        g_fakeOldGenFreshList[1] = g_fakeOldGenRoundTripGen2[1];
        PutPtr(h.idler, 0x5388, h.rootWindow);
        PutPtr(h.idler, 0x57d0, h.mapView);
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 2 &&
                  g_idlerEnterCalls == 2 && g_killCalls == 4 &&
                  g_killedWindows[2] == g_fakeOldGenRoundTripGen1[0] &&
                  g_killedWindows[3] == g_fakeOldGenRoundTripGen1[1] &&
                  GetByte(g_fakeOldGenRoundTripGen1[0], 0x84) == 0x80 &&
                  GetByte(g_fakeOldGenRoundTripGen1[1], 0x84) == 0x80 &&
                  GetByte(g_fakeOldGenRoundTripGen2[0], 0x84) == 0x00 &&
                  GetByte(g_fakeOldGenRoundTripGen2[1], 0x84) == 0x00 &&
                  HasLog("window: in-game HUD rebuild closed 2 stale old-generation window(s)") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "old-generation cleanup 4:3 -> 21:9: the previous fresh generation becomes old "
              "and is retired while the new generation stays alive");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "old-generation cleanup: Load succeeds for the registry refusal test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        IsolatePersistentWindowCleanup(h);
        PutPtr(h.store, 0x98, reinterpret_cast<void*>(0x10));
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                  g_idlerEnterCalls == 0 && g_hideCalls == 0 && g_killCalls == 0 &&
                  HasLog("window: in-game HUD rebuild refused - store registry state is "
                         "unreadable") &&
                  HasLog("window: ui rebuild refused render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "old-generation cleanup refusal: an unreadable registry refuses the in-game "
              "rebuild before leave");
        ClearLogs();
        ResizeInGameTo(h, 1600, 900);
        Check(GetInt(h.graphics, 0x1d8) == 1600 && g_idlerLeaveCalls == 0 &&
                  g_idlerEnterCalls == 0 &&
                  HasLog("window: ui rebuild disabled render 1600x900") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "old-generation cleanup refusal: the disabled rebuild is not retried");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "old-generation cleanup: Load succeeds for the bad tree test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        IsolatePersistentWindowCleanup(h);
        SetupFakeOldGenDefinition(g_fakeOldGenDefinitionA, kWindowDefinitionVtableRva);
        SetupFakeOldGenWindow(g_fakeOldGenRoot, sizeof(g_fakeOldGenRoot),
                              g_fakeOldGenDefinitionA);
        SetupFakeOldGenWindow(g_fakeOldGenFreshRoot, sizeof(g_fakeOldGenFreshRoot),
                              g_fakeOldGenDefinitionA);
        PutPtr(g_fakeOldGenRoot, 0x780, g_fakeOldGenBadTreeLink);
        PutPtr(g_fakeOldGenRoot, 0x788,
               g_fakeOldGenBadTreeLink + 0x10);
        std::memset(g_fakeOldGenRegistry, 0, sizeof(g_fakeOldGenRegistry));
        std::memset(g_fakeOldGenFreshList, 0, sizeof(g_fakeOldGenFreshList));
        g_fakeOldGenRegistry[0] = g_fakeOldGenRoot + 0x28;
        g_fakeOldGenRegistryCount = 1;
        SetStoreRegistry(h.store, g_fakeOldGenRegistry, 1);
        g_fakeOldGenFreshList[0] = g_fakeOldGenFreshRoot;
        g_fakeOldGenFreshCount = 1;
        g_fakeIdlerEnterExtra = FakeOldGenAppendFreshOnEnter;
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 1 &&
                  g_idlerEnterCalls == 1 && g_hideCalls == 0 && g_killCalls == 0 &&
                  GetByte(g_fakeOldGenRoot, 0x84) == 0x00 &&
                  HasLog("window: in-game HUD rebuild failed at cleanup - old-generation window "
                         "state is unreadable or could not be closed") &&
                  HasLog("window: ui rebuild failed-cleanup render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "old-generation cleanup: a malformed subwindow vector fails the cleanup after "
              "enter without killing the old window");
        ClearLogs();
        ResizeInGameTo(h, 1600, 900);
        Check(GetInt(h.graphics, 0x1d8) == 1600 && g_idlerLeaveCalls == 1 &&
                  g_idlerEnterCalls == 1 &&
                  HasLog("window: ui rebuild disabled render 1600x900") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "old-generation cleanup: the failed cleanup disables further rebuilds");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "old-generation cleanup: Load succeeds for the kill failure test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        IsolatePersistentWindowCleanup(h);
        SetupFakeOldGenDefinition(g_fakeOldGenDefinitionA, kWindowDefinitionVtableRva);
        SetupFakeOldGenWindow(g_fakeOldGenStandalone, sizeof(g_fakeOldGenStandalone),
                              g_fakeOldGenDefinitionA);
        SetupFakeOldGenWindow(g_fakeOldGenFreshRoot, sizeof(g_fakeOldGenFreshRoot),
                              g_fakeOldGenDefinitionA);
        std::memset(g_fakeOldGenRegistry, 0, sizeof(g_fakeOldGenRegistry));
        std::memset(g_fakeOldGenFreshList, 0, sizeof(g_fakeOldGenFreshList));
        g_fakeOldGenRegistry[0] = g_fakeOldGenStandalone + 0x28;
        g_fakeOldGenRegistryCount = 1;
        SetStoreRegistry(h.store, g_fakeOldGenRegistry, 1);
        g_fakeOldGenFreshList[0] = g_fakeOldGenFreshRoot;
        g_fakeOldGenFreshCount = 1;
        g_fakeIdlerEnterExtra = FakeOldGenAppendFreshOnEnter;
        g_killRaises = true;
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 1 &&
                  g_idlerEnterCalls == 1 && g_hideCalls == 1 && g_killCalls == 1 &&
                  HasLog("window: in-game HUD rebuild failed at cleanup - old-generation window "
                         "state is unreadable or could not be closed") &&
                  HasLog("window: ui rebuild failed-cleanup render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "old-generation cleanup: a stale old-generation window that cannot be closed "
              "fails the cleanup after enter");
    }
    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "old-generation cleanup: Load succeeds for the hide failure test");
        SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
        ResizeInGameTo(h, 2560, 1080);
        IsolatePersistentWindowCleanup(h);
        SetupFakeOldGenDefinition(g_fakeOldGenDefinitionA, kWindowDefinitionVtableRva);
        SetupFakeOldGenWindow(g_fakeOldGenStandalone, sizeof(g_fakeOldGenStandalone),
                              g_fakeOldGenDefinitionA);
        SetupFakeOldGenWindow(g_fakeOldGenFreshRoot, sizeof(g_fakeOldGenFreshRoot),
                              g_fakeOldGenDefinitionA);
        std::memset(g_fakeOldGenRegistry, 0, sizeof(g_fakeOldGenRegistry));
        std::memset(g_fakeOldGenFreshList, 0, sizeof(g_fakeOldGenFreshList));
        g_fakeOldGenRegistry[0] = g_fakeOldGenStandalone + 0x28;
        g_fakeOldGenRegistryCount = 1;
        SetStoreRegistry(h.store, g_fakeOldGenRegistry, 1);
        g_fakeOldGenFreshList[0] = g_fakeOldGenFreshRoot;
        g_fakeOldGenFreshCount = 1;
        g_fakeIdlerEnterExtra = FakeOldGenAppendFreshOnEnter;
        g_hideRaises = true;
        ClearLogs();
        ResizeInGameTo(h, 3440, 1080);
        Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 1 &&
                  g_idlerEnterCalls == 1 && g_hideCalls == 1 && g_killCalls == 0 &&
                  GetByte(g_fakeOldGenStandalone, 0x84) == 0x00 &&
                  HasLog("window: in-game HUD rebuild failed at cleanup - old-generation window "
                         "state is unreadable or could not be closed") &&
                  HasLog("window: ui rebuild failed-cleanup render 3440x1080") &&
                  CountLevelLogs(kLogLevel_Error) == 1,
              "old-generation cleanup: an old-generation window that cannot be hidden fails the "
              "cleanup after enter without killing it");
    }
}

}  // namespace

int main(int argc, char** argv) {
    _putenv_s("CK2SE_ENGINEFIXES_MENU_SETTLE_MS", "0");
    _putenv_s("CK2SE_ENGINEFIXES_REFRESH_HZ", "");
    if (argc < 2) {
        std::printf("usage: enginefixes_plugin_test.exe <enginefixes.dll>\n");
        return 2;
    }
    const std::wstring dllPath = FromUtf8(argv[1]);
    if (dllPath.empty()) {
        std::printf("FAIL argument path is valid UTF-8\n");
        return 2;
    }
    ResolveTestDpiApis();
    InitFakeEngineVtables();
    Check(g_fakeVtableMapping != nullptr,
          "the test host can map the pinned frontend vtable RVA");
    Check(g_fakeIdlerVtableMapping != nullptr,
          "the test host can map the pinned in-game idler vtable RVAs");
    wchar_t testExePath[MAX_PATH] = {};
    const DWORD testExeLength = GetModuleFileNameW(nullptr, testExePath, MAX_PATH);
    std::wstring testExeDir;
    if (testExeLength > 0 && testExeLength < MAX_PATH) {
        std::wstring testExeWide(testExePath, testExeLength);
        const std::size_t slash = testExeWide.find_last_of(L"\\/");
        if (slash != std::wstring::npos) testExeDir = testExeWide.substr(0, slash);
    }
    HMODULE fakeSdl =
        testExeDir.empty() ? nullptr : LoadLibraryW((testExeDir + L"\\SDL2.dll").c_str());
    Check(fakeSdl != nullptr, "the fake SDL2.dll loads for the resize sampling tests");
    if (fakeSdl != nullptr) {
        g_fakeSdlSetSize = reinterpret_cast<FakeSdlSetSizeFn>(
            GetProcAddress(fakeSdl, "FakeSdlSetSize"));
        g_fakeSdlGetMinimumSize = reinterpret_cast<FakeSdlGetMinimumSizeFn>(
            GetProcAddress(fakeSdl, "FakeSdlGetMinimumSize"));
        g_fakeSdlGetSize = reinterpret_cast<FakeSdlGetMinimumSizeFn>(
            GetProcAddress(fakeSdl, "FakeSdlGetSize"));
        g_fakeSdlGetPosition = reinterpret_cast<FakeSdlGetPositionFn>(
            GetProcAddress(fakeSdl, "FakeSdlGetPosition"));
        g_fakeSdlGetCounters = reinterpret_cast<FakeSdlGetCountersFn>(
            GetProcAddress(fakeSdl, "FakeSdlGetCounters"));
        g_fakeSdlResetCounters = reinterpret_cast<FakeSdlResetCountersFn>(
            GetProcAddress(fakeSdl, "FakeSdlResetCounters"));
    }
    Check(g_fakeSdlSetSize != nullptr && g_fakeSdlGetMinimumSize != nullptr &&
              g_fakeSdlGetSize != nullptr && g_fakeSdlGetPosition != nullptr &&
              g_fakeSdlGetCounters != nullptr && g_fakeSdlResetCounters != nullptr,
          "the fake SDL2.dll exports its test controls");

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
    fs::create_directories(baseDir / L"ck2se" / L"config", ec);
    fs::create_directories(activeDir / L"ck2se" / L"config", ec);
    const fs::path activeConfig = activeDir / L"ck2se" / L"config" / L"enginefixes.json";
    const fs::path baseConfig = baseDir / L"ck2se" / L"config" / L"enginefixes.json";
    WriteFileText(activeConfig, "{\"version\": 1, \"high_dpi\": false, \"resizable_window\": true, \"edge_pan_focus\": false}\n");
    WriteFileText(baseConfig, "{\"version\": 1, \"high_dpi\": true, \"resizable_window\": false, \"edge_pan_focus\": false}\n");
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
    Check(g_getThreadDpiAwarenessContext != nullptr && g_getDpiAwareness != nullptr &&
              g_areDpiContextsEqual != nullptr,
          "the test host can query thread DPI awareness");
    Check(TestProcessIsUnaware(), "the test process starts DPI unaware");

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
        Check(g_installByIdCalls == 8 &&
                  g_installedIds.size() == 8 && g_installedIds[0] == kIdEventPump &&
                  g_installedIds[1] == kIdFrameReady &&
                  g_installedIds[2] == kIdGfxSpriteDraw &&
                  g_installedIds[3] == kIdSpriteDraw &&
                  g_installedIds[4] == kIdStoreWindowOpener &&
                  g_installedIds[5] == kIdExtendBrowserWindow &&
                  g_installedIds[6] == kIdCameraUpdate &&
                  g_installedIds[7] == kIdMouseGetter,
              "resizable_window=on installs the pump, frame-ready and two sprite draw hooks, "
              "the promo browser suppression hooks and the edge-pan bounds/pointer hooks by "
              "CK2AL id");
        Check(g_installByAddressCalls == 0, "the resize feature installs no by-address hooks");
        const int expectedLookups =
            3 + kResizeEngineIdCount + kRebuildIdCount + kIdlerIdCount;
        Check(g_lookupByIdCalls == expectedLookups &&
                  g_lookupIds.size() == static_cast<std::size_t>(expectedLookups) &&
                  g_lookupIds[0] == kIdSdlWindow &&
                  g_lookupIds.back() == kIdWindowActiveFlag,
              "resizable_window=on resolves the sdl_window and window_active_flag data ids, "
              "reset helpers and rebuild ids");
        bool allEngineIds = true;
        for (int i = 0; i < kResizeEngineIdCount; ++i) {
            bool found = false;
            for (std::uint64_t id : g_lookupIds) {
                if (id == kResizeEngineIds[i]) found = true;
            }
            if (!found) allEngineIds = false;
        }
        bool allRebuildIds = true;
        for (int i = 0; i < kRebuildIdCount; ++i) {
            bool found = false;
            for (std::uint64_t id : g_lookupIds) {
                if (id == kRebuildIds[i]) found = true;
            }
            if (!found) allRebuildIds = false;
        }
        Check(allEngineIds, "resizable_window=on resolves every reset-sequence helper id");
        Check(allRebuildIds, "window_rebuild=on resolves the frontend rebuild ids");
        Check(HasLog("load: enginefixes config") &&
                  HasLog(ToUtf8(activeDir.wstring()) + "\\ck2se\\config\\enginefixes.json"),
              "Load logs the active user directory config path");
        Check(HasLog("high_dpi=off") && HasLog("resizable_window=on") &&
                  HasLog("window_rebuild=on") && HasLog("edge_pan_focus=off") &&
                  !HasLog("window_mouse_remap") && HasLog("dpi_scale_percent=100"),
              "Load logs each feature's effective state without the removed mouse knob");
        Check(HasLog("edge_pan: edge_pan_focus is off - focus gating disabled; edge-pan "
                     "bounds and pointer mapping stay active with resizable_window") &&
                  HasLog("hooked: camera update (id 11749)") &&
                  HasLog("hooked: mouse getter (id 23031)") &&
                  !HasLog("edge_pan: armed") && g_capturedCameraDetour != nullptr &&
                  g_capturedMouseGetterDetour != nullptr &&
                  !HasLog("edge_pan: edge_pan_focus is off - no edge-pan hook installed"),
              "edge_pan_focus=off with resizable_window keeps bounds and pointer hooks "
              "without focus gating");
        Check(HasLog("hooked: event pump") && HasLog("hooked: frame ready") &&
                  HasLog("window: armed") && HasLog("frontend rebuild on"),
              "Load logs both hooks and the armed line for the resizable window");
        Check(TestProcessIsUnaware() && HasLog("dpi: high_dpi is off") &&
                  !HasLog("awareness ok") && !HasLog("already DPI aware"),
              "high_dpi=false makes no DPI awareness call and logs that it is off");
        Check(CountLevelLogs(kLogLevel_Warn) == 0 && CountLevelLogs(kLogLevel_Error) == 0,
              "a valid config with both hooks logs no warnings or errors");
        Check(HasLog("load: enginefixes ready") &&
                  g_lastLog == "load: enginefixes ready",
              "Load logs readiness as its last line");
        Check(g_capturedFrameDetour != nullptr,
              "resizable_window=on captures the frame-ready detour");
        if (g_capturedFrameDetour != nullptr) {
            using FrameDetourFn = unsigned long long (*)(void*);
            const auto detour = reinterpret_cast<FrameDetourFn>(g_capturedFrameDetour);
            alignas(8) unsigned char fakeGraphics[0x700] = {};
            g_frameTrampolineCalls = 0;
            g_frameTrampolineGraphics = nullptr;
            const unsigned long long result = detour(fakeGraphics);
            Check(result == 0x77ull && g_frameTrampolineCalls == 1 &&
                      g_frameTrampolineGraphics == fakeGraphics,
                  "the frame-ready detour calls its trampoline when no resize is pending");
        }
    }

    {
        WriteFileText(activeConfig,
                      "{\"version\": 1, \"high_dpi\": false, \"resizable_window\": true, "
                      "\"window_mouse_remap\": false, \"edge_pan_focus\": false}\n");
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load succeeds with the removed window_mouse_remap key present");
        Check(g_installByIdCalls == 8 && g_installedIds.size() == 8 &&
                  g_installedIds[0] == kIdEventPump && g_installedIds[1] == kIdFrameReady &&
                  g_installedIds[3] == kIdSpriteDraw &&
                  g_installedIds[4] == kIdStoreWindowOpener &&
                  g_installedIds[5] == kIdExtendBrowserWindow &&
                  g_installedIds[6] == kIdCameraUpdate &&
                  g_installedIds[7] == kIdMouseGetter,
              "the removed window_mouse_remap key does not change the installed hooks");
        Check(HasLog("hooked: event pump") && HasLog("hooked: frame ready") &&
                  !HasLog("window_mouse_remap") && HasLog("window: armed"),
              "the removed window_mouse_remap key is ignored without a log line");
        Check(CountLevelLogs(kLogLevel_Warn) == 0 && CountLevelLogs(kLogLevel_Error) == 0,
              "the removed window_mouse_remap key logs no warnings or errors");
    }

    {
        WriteFileText(activeConfig,
                      "{\"version\": 1, \"high_dpi\": false, \"resizable_window\": false, \"edge_pan_focus\": false}\n");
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

    {
        const std::string allOffConfig =
            "{\"version\": 1, \"high_dpi\": false, \"auto_scale\": false, "
            "\"auto_refresh_rate\": false, \"dpi_scale_percent\": 100, "
            "\"resizable_window\": false, \"window_rebuild\": false, "
            "\"edge_pan_focus\": false, \"disable_edge_panning\": false}\n";
        WriteFileText(activeConfig, allOffConfig);
        const fs::path sentinelSettings = activeDir / L"settings.txt";
        const std::string sentinelSettingsText = "refreshRate=60\n";
        WriteFileText(sentinelSettings, sentinelSettingsText);
        const std::vector<std::wstring> filesBefore = ListFiles(root);
        const std::string configBefore = ReadFileText(activeConfig);
        const std::uint32_t threadsBefore = ProcessThreadCount();
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(TestProcessIsUnaware(), "all-off: the process is DPI unaware before Load");
        Check(load(&apiIn), "all-off: Load succeeds with every option disabled");
        Check(g_installByIdCalls == 0 && g_installByAddressCalls == 0 &&
                  g_uninstallCalls == 0 && g_installedIds.empty(),
              "all-off: Load requests no hooks and uninstalls nothing");
        Check(g_lookupByIdCalls == 0 && g_lookupIds.empty(),
              "all-off: Load makes no address-library lookups");
        Check(g_capturedGraphicsCtorDetour == nullptr && g_capturedPumpDetour == nullptr &&
                  g_capturedFrameDetour == nullptr && g_capturedCameraDetour == nullptr &&
                  g_capturedMouseGetterDetour == nullptr &&
                  g_capturedStoreOpenDetour == nullptr &&
                  g_capturedExtendBrowserDetour == nullptr,
              "all-off: no detour is captured by the host");
        Check(TestProcessIsUnaware(), "all-off: Load makes no DPI awareness call");
        Check(ProcessThreadCount() == threadsBefore, "all-off: Load starts no threads");
        Check(HasLog("load: enginefixes config") &&
                  HasLog("high_dpi=off, auto_scale=off, auto_refresh_rate=off, "
                         "dpi_scale_percent=100, resizable_window=off, window_rebuild=off, "
                         "edge_pan_focus=off, disable_edge_panning=off") &&
                  HasLog("dpi: high_dpi is off - no DPI awareness call and no gui_scale hook "
                         "(auto_scale=off)") &&
                  HasLog("refresh: auto_refresh_rate is off - the game refreshRate is left "
                         "untouched") &&
                  HasLog("window: resizable_window is off - no resize hooks installed") &&
                  HasLog("edge_pan: edge_pan_focus is off - no edge-pan hook installed") &&
                  g_lastLog == "load: enginefixes ready" && g_logs.size() == 6,
              "all-off: Load only logs the config, off-state and readiness lines");
        Check(CountLevelLogs(kLogLevel_Warn) == 0 && CountLevelLogs(kLogLevel_Error) == 0,
              "all-off: Load logs no warnings or errors");
        Check(ReadFileText(sentinelSettings) == sentinelSettingsText &&
                  ReadFileText(activeConfig) == configBefore && ListFiles(root) == filesBefore,
              "all-off: Load writes no settings, config or other files");
    }

    {
        WriteFileText(activeConfig,
                      "{\"version\": 1, \"high_dpi\": false, \"resizable_window\": true, "
                      "\"window_rebuild\": false, \"edge_pan_focus\": false}\n");
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load succeeds with window_rebuild=false");
        Check(g_installByIdCalls == 6 && g_installedIds.size() == 6 &&
                  g_installedIds[0] == kIdEventPump && g_installedIds[1] == kIdFrameReady &&
                  g_installedIds[2] == kIdGfxSpriteDraw && g_installedIds[3] == kIdSpriteDraw &&
                  g_installedIds[4] == kIdCameraUpdate &&
                  g_installedIds[5] == kIdMouseGetter,
              "window_rebuild=false still installs the four resize hooks plus the edge-pan "
              "bounds and pointer hooks");
        Check(g_lookupByIdCalls == 3 + kResizeEngineIdCount &&
                  g_lookupIds.back() == kIdWindowActiveFlag,
              "window_rebuild=false skips the frontend rebuild id lookups and resolves the "
              "edge-pan flag after the resize ids");
        Check(g_capturedStoreOpenDetour == nullptr &&
                  g_capturedExtendBrowserDetour == nullptr &&
                  !HasLog("suppression armed") && !HasLog("hooked: store window opener"),
              "window_rebuild=false leaves the main-menu Steam promo browser untouched");
        Check(HasLog("window_rebuild=off") && HasLog("window: frontend rebuild is off") &&
                  HasLog("frontend rebuild off") && !HasLog("frontend rebuild on"),
              "window_rebuild=false logs the off path and the armed state");
        Check(CountLevelLogs(kLogLevel_Warn) == 0 && CountLevelLogs(kLogLevel_Error) == 0,
              "window_rebuild=false logs no warnings or errors");
    }

    {
        WriteFileText(activeConfig,
                      "{\"version\": 1, \"high_dpi\": false, \"resizable_window\": true, "
                      "\"window_rebuild\": true, \"edge_pan_focus\": false}\n");
        ResetFeatureFakes();
        g_deniedDataId = kIdFrontendTeardown;
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load still succeeds when a frontend rebuild id is missing");
        Check(g_installByIdCalls == 8 && g_installedIds.size() == 8 &&
                  g_installedIds[4] == kIdStoreWindowOpener &&
                  g_installedIds[5] == kIdExtendBrowserWindow &&
                  g_installedIds[6] == kIdCameraUpdate &&
                  g_installedIds[7] == kIdMouseGetter,
              "a missing frontend rebuild id leaves the resize hooks installed");
        Check(CountLevelLogs(kLogLevel_Error) == 1 && HasLog("frontend_teardown") &&
                  HasLog("ui rebuild disabled"),
              "a missing frontend rebuild id logs one refusal line naming the id");
        Check(HasLog("window: armed") && HasLog("frontend rebuild unavailable") &&
                  !HasLog("frontend rebuild on"),
              "the armed line reports the frontend rebuild as unavailable");
    }

    WriteFileText(activeConfig, "{\"version\": 1, \"high_dpi\": false, \"resizable_window\": true, \"edge_pan_focus\": false}\n");
    {
        ResetFeatureFakes();
        g_installByIdSucceeds = false;
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load still succeeds when the event pump hook is refused");
        Check(g_installByIdCalls == 1 && g_installedIds.size() == 1 &&
                  g_installedIds[0] == kIdEventPump,
              "a refused pump hook stops the feature without requesting the frame-ready hook");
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
        g_deniedDataId = kIdResetEngineId;
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load still succeeds when a reset-sequence helper id is missing");
        Check(g_installByIdCalls == 0 && g_lookupIds.back() == kIdResetEngineId &&
                  g_lookupByIdCalls > 1,
              "a missing helper id stops the resize feature before any hook request");
        Check(CountLevelLogs(kLogLevel_Error) == 1 && HasLog("reset_device") && HasLog("inert"),
              "a missing reset_device id logs one refusal line naming the role and id");
        Check(!HasLog("hooked:") && !HasLog("window: armed"),
              "a missing reset_device id leaves the resizable window inert");
    }

    {
        ResetFeatureFakes();
        g_refusedInstallId = kIdFrameReady;
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load still succeeds when the frame-ready hook is refused");
        Check(g_installByIdCalls == 2 && g_installedIds.size() == 2 &&
                  g_installedIds[1] == kIdFrameReady && g_uninstallCalls == 1,
              "a refused frame-ready hook rolls back the pump hook");
        Check(CountLevelLogs(kLogLevel_Error) == 1 && HasLog("frame-ready") &&
                  HasLog("refused"),
              "a refused frame-ready hook logs one refusal line naming the hook");
        Check(!HasLog("hooked:") && !HasLog("window: armed"),
              "a refused frame-ready hook leaves the resizable window inert");
        Check(g_lastLog == "load: enginefixes ready",
              "the readiness line is last after a refused frame-ready hook");
    }

    {
        ResetFeatureFakes();
        g_nullTrampolineId = kIdEventPump;
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load still succeeds when the event pump hook has no trampoline");
        Check(g_installByIdCalls == 1 && g_uninstallCalls == 1,
              "a pump hook without a trampoline is uninstalled before the frame-ready hook is "
              "requested");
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
        g_nullTrampolineId = kIdFrameReady;
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load still succeeds when the frame-ready hook has no trampoline");
        Check(g_installByIdCalls == 2 && g_uninstallCalls == 2,
              "a frame-ready hook without a trampoline rolls back both hooks");
        Check(CountLevelLogs(kLogLevel_Error) == 1 && HasLog("frame-ready") &&
                  HasLog("no trampoline"),
              "a frame-ready hook without a trampoline logs one refusal line naming the hook");
        Check(!HasLog("hooked:") && !HasLog("window: armed"),
              "a frame-ready hook without a trampoline leaves the resizable window inert");
        Check(g_lastLog == "load: enginefixes ready",
              "the readiness line is last after a frame-ready hook without a trampoline");
    }

    {
        WriteFileText(activeConfig,
                      "{\"version\": 1, \"high_dpi\": true, \"dpi_scale_percent\": 150, "
                      "\"resizable_window\": false, \"edge_pan_focus\": false}\n");
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load succeeds with high_dpi=true");
        Check(TestProcessIsPmv2(), "dpi: Load makes the process per-monitor v2 DPI aware");
        Check(HasLog("dpi: per-monitor v2 awareness ok via SetProcessDpiAwarenessContext") &&
                  HasLog("verified (actual:") && HasLog("GetProcessDpiAwareness=2") &&
                  HasLog("thread_context=2 (per-monitor v2)") &&
                  HasLog("load: enginefixes config") && HasLog("high_dpi=on") &&
                  HasLog("auto_scale=on") && HasLog("dpi_scale_percent=150"),
              "dpi: the verified awareness call and effective percent are logged once");
        Check(g_installByIdCalls == 1 && g_installedIds.size() == 1 &&
                  g_installedIds[0] == kIdGraphicsCtor,
              "high_dpi=true installs the Graphics constructor hook by CK2AL id");
        Check(g_lookupByIdCalls == 2 && g_lookupIds.size() == 2 &&
                  g_lookupIds[0] == kIdSystemSettings && g_lookupIds[1] == kIdSdlWindow,
              "high_dpi=true resolves the system_settings and launcher sdl_window data ids");
        Check(HasLog("hooked: graphics constructor") && HasLog("dpi: armed") &&
                  HasLog("auto_scale=on") && HasLog("GetDpiForWindow=yes") &&
                  HasLog("dpi_scale_percent=150"),
              "high_dpi=true logs the constructor hook, trampoline and armed line");
        Check(CountLevelLogs(kLogLevel_Warn) == 0 && CountLevelLogs(kLogLevel_Error) == 0,
              "high_dpi=true with a valid config logs no warnings or errors");
        Check(g_lastLog == "load: enginefixes ready",
              "the readiness line is last after a high-DPI load");
    }

    {
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load succeeds again with high_dpi=true");
        Check(TestProcessIsPmv2() && HasLog("dpi: process is already DPI aware") &&
                  HasLog("(actual: GetProcessDpiAwareness=2") && !HasLog("awareness ok") &&
                  !HasLog("high_dpi is off") &&
                  CountLevelLogs(kLogLevel_Warn) == 0 &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "dpi: an already-aware process skips the awareness call and stays PMv2");
        Check(g_installByIdCalls == 1 && g_installedIds.size() == 1 &&
                  g_installedIds[0] == kIdGraphicsCtor,
              "dpi: a second high-DPI load still installs the constructor hook");
    }

    {
        WriteFileText(activeConfig,
                      "{\"version\": 1, \"high_dpi\": true, \"dpi_scale_percent\": 150, "
                      "\"resizable_window\": false, \"edge_pan_focus\": false}\n");
        ResetFeatureFakes();
        ClearLogs();

        alignas(8) unsigned char systemSettings[0x20] = {};
        alignas(8) unsigned char gameSettings[0x80] = {};
        alignas(8) unsigned char launcherSettings[0x80] = {};
        const auto putPointer = [](unsigned char* base, std::size_t offset, const void* value) {
            std::memcpy(base + offset, &value, sizeof(value));
        };
        const auto putFloat = [](unsigned char* base, std::size_t offset, float value) {
            std::memcpy(base + offset, &value, sizeof(value));
        };
        const auto putInt = [](unsigned char* base, std::size_t offset, int value) {
            std::memcpy(base + offset, &value, sizeof(value));
        };
        const auto getFloat = [](const unsigned char* base, std::size_t offset) {
            float value = 0.0f;
            std::memcpy(&value, base + offset, sizeof(value));
            return value;
        };
        const auto initSettings = [&](unsigned char* settings, int width, int height,
                                      float user) {
            putInt(settings, 0x48, width);
            putInt(settings, 0x4c, height);
            putFloat(settings, 0x70, user);
            putFloat(settings, 0x74, 1.0f);
            putFloat(settings, 0x78, 3.0f);
            putFloat(settings, 0x7c, 1.01f);
        };
        initSettings(gameSettings, 3840, 2160, 1.0f);
        // The launcher's stack-local defaults: 1000x600, gui_scale 1.0.
        initSettings(launcherSettings, 1000, 600, 1.0f);

        // Data id slot -> system-settings object -> GraphicsSettings* at +0x10.
        putPointer(systemSettings, 0x10, gameSettings);
        g_fakeSettingsSlotWords[0] = reinterpret_cast<std::uintptr_t>(systemSettings);
        // The qword at slot+0x10 is unrelated; a single-dereference read picks it.
        g_fakeSettingsSlotWords[2] = reinterpret_cast<std::uintptr_t>(launcherSettings);
        g_useFakeSettingsSlot = true;

        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load succeeds before exercising the Graphics constructor detour");
        Check(g_capturedGraphicsCtorDetour != nullptr && g_installByIdCalls == 1 &&
                  g_installedIds[0] == kIdGraphicsCtor,
              "dpi: the harness captures the installed Graphics constructor detour");

        using DetourFn = void* (*)(void*, std::uintptr_t, void*, void*);
        const auto detour = reinterpret_cast<DetourFn>(g_capturedGraphicsCtorDetour);
        if (detour != nullptr) {
            int dummySelf = 0;
            const HWND desktop = GetDesktopWindow();
            const int dpi = QueryTestDpi(desktop);
            const enginefixes::GuiScaleResult expected = enginefixes::ComputeGuiScale(
                1.0f, dpi, 150, 1.0f, 3.0f, enginefixes::kMinLogicalWidth,
                enginefixes::kMinLogicalHeight, 3840, 2160);
            Check(expected.scale > 1.0f,
                  "dpi: the expected effective scale exceeds the user value");

            g_gfxTrampolineCalls = 0;
            void* returned = detour(&dummySelf, reinterpret_cast<std::uintptr_t>(desktop),
                                    gameSettings, nullptr);
            Check(returned == &dummySelf && g_gfxTrampolineCalls == 1 &&
                      g_gfxTrampolineSelf == &dummySelf &&
                      g_gfxTrampolineSettings == gameSettings,
                  "dpi: the detour resolves the game settings and calls the trampoline once");
            Check(g_gfxTrampolineScale == expected.scale,
                  "dpi: the trampoline sees the DPI-derived effective scale at settings+0x70");
            Check(getFloat(gameSettings, 0x70) == 1.0f,
                  "dpi: the detour restores the user gui_scale after the trampoline");
            Check(HasLog("dpi: gui_scale user=1.000") && HasLog("effective="),
                  "dpi: the detour logs the applied scale line");

            // Launcher window scaling: the launcher's stack-local settings and
            // non-resizable window are scaled by the display DPI within the work
            // area, then the stack values are restored.
            g_fakeDataSlot = reinterpret_cast<std::uintptr_t>(&dummySelf);
            int workLeft = 0;
            int workTop = 0;
            int workWidth = 0;
            int workHeight = 0;
            QueryTestWorkArea(desktop, &workLeft, &workTop, &workWidth, &workHeight);
            const enginefixes::LauncherScaleResult launcherExpected =
                enginefixes::ComputeLauncherScale(dpi, 150, 3.0f, 1000, 600, workWidth,
                                                  workHeight);
            if (g_fakeSdlResetCounters != nullptr) g_fakeSdlResetCounters();
            if (g_fakeSdlSetSize != nullptr) g_fakeSdlSetSize(1000, 600);
            ClearLogs();
            g_gfxTrampolineCalls = 0;
            g_gfxTrampolineScale = 0.0f;
            g_gfxTrampolineWidth = 0;
            g_gfxTrampolineHeight = 0;
            returned = detour(&dummySelf, reinterpret_cast<std::uintptr_t>(desktop),
                              launcherSettings, nullptr);
            Check(returned == &dummySelf && g_gfxTrampolineCalls == 1 &&
                      g_gfxTrampolineSettings == launcherSettings,
                  "dpi: the launcher detour calls the trampoline once with its settings");
            const auto getIntAt = [](const unsigned char* base, std::size_t offset) {
                int value = 0;
                std::memcpy(&value, base + offset, sizeof(value));
                return value;
            };
            if (launcherExpected.apply) {
                int setSizeCalls = 0;
                int setPositionCalls = 0;
                if (g_fakeSdlGetCounters != nullptr) {
                    g_fakeSdlGetCounters(&setSizeCalls, &setPositionCalls);
                }
                const int expectedX =
                    workLeft + (workWidth - launcherExpected.physicalWidth) / 2;
                const int expectedY =
                    workTop + (workHeight - launcherExpected.physicalHeight) / 2;
                int fakeX = 0;
                int fakeY = 0;
                if (g_fakeSdlGetPosition != nullptr) g_fakeSdlGetPosition(&fakeX, &fakeY);
                int fakeWidth = 0;
                int fakeHeight = 0;
                if (g_fakeSdlGetSize != nullptr) g_fakeSdlGetSize(&fakeWidth, &fakeHeight);
                Check(g_gfxTrampolineScale == launcherExpected.scale &&
                          g_gfxTrampolineWidth == launcherExpected.physicalWidth &&
                          g_gfxTrampolineHeight == launcherExpected.physicalHeight,
                      "dpi: the launcher trampoline sees the scaled gui_scale and render size");
                Check(getIntAt(launcherSettings, 0x48) == 1000 &&
                          getIntAt(launcherSettings, 0x4c) == 600 &&
                          getFloat(launcherSettings, 0x70) == 1.0f,
                      "dpi: the launcher stack settings are restored after the trampoline");
                Check(setSizeCalls == 1 && setPositionCalls == 1 &&
                          fakeWidth == launcherExpected.physicalWidth &&
                          fakeHeight == launcherExpected.physicalHeight &&
                          fakeX == expectedX && fakeY == expectedY,
                      "dpi: the launcher SDL window is resized and centered in the work area");
                Check(HasLog("dpi: launcher gui_scale") && HasLog("effective=") &&
                          HasLog("logical=1000x600") && !HasLog("dpi: gui_scale user="),
                      "dpi: the launcher apply logs one launcher line, not the game line");
            } else {
                int setSizeCalls = 0;
                int setPositionCalls = 0;
                if (g_fakeSdlGetCounters != nullptr) {
                    g_fakeSdlGetCounters(&setSizeCalls, &setPositionCalls);
                }
                Check(g_gfxTrampolineScale == 1.0f && g_gfxTrampolineWidth == 1000 &&
                          g_gfxTrampolineHeight == 600 && setSizeCalls == 0 &&
                          setPositionCalls == 0 && !HasLog("dpi: launcher gui_scale") &&
                          HasLog("dpi: launcher scale is"),
                      "dpi: a 1.0 launcher scale leaves the window and settings vanilla");
            }

            // A launcher size that cannot fit the work area at any scale above
            // 1.0 takes the 1.0 fallback: no resize, vanilla values, one line.
            alignas(8) unsigned char hugeLauncherSettings[0x80] = {};
            initSettings(hugeLauncherSettings, 8000, 5000, 1.0f);
            if (g_fakeSdlResetCounters != nullptr) g_fakeSdlResetCounters();
            if (g_fakeSdlSetSize != nullptr) g_fakeSdlSetSize(8000, 5000);
            ClearLogs();
            g_gfxTrampolineCalls = 0;
            g_gfxTrampolineScale = 0.0f;
            g_gfxTrampolineWidth = 0;
            g_gfxTrampolineHeight = 0;
            returned = detour(&dummySelf, reinterpret_cast<std::uintptr_t>(desktop),
                              hugeLauncherSettings, nullptr);
            int hugeResizeCalls = 0;
            int hugePositionCalls = 0;
            if (g_fakeSdlGetCounters != nullptr) {
                g_fakeSdlGetCounters(&hugeResizeCalls, &hugePositionCalls);
            }
            Check(returned == &dummySelf && g_gfxTrampolineCalls == 1 &&
                      g_gfxTrampolineSettings == hugeLauncherSettings &&
                      g_gfxTrampolineScale == 1.0f && g_gfxTrampolineWidth == 8000 &&
                      g_gfxTrampolineHeight == 5000 && hugeResizeCalls == 0 &&
                      hugePositionCalls == 0 && HasLog("dpi: launcher scale is") &&
                      !HasLog("dpi: launcher gui_scale"),
                  "dpi: a launcher size that cannot fit the work area takes the 1.0 fallback");

            g_fakeSettingsSlotWords[0] = 0;
            ClearLogs();
            g_gfxTrampolineCalls = 0;
            g_gfxTrampolineScale = 0.0f;
            returned = detour(&dummySelf, reinterpret_cast<std::uintptr_t>(desktop),
                              gameSettings, nullptr);
            Check(returned == &dummySelf && g_gfxTrampolineCalls == 1 &&
                      g_gfxTrampolineScale == 1.0f && getFloat(gameSettings, 0x70) == 1.0f &&
                      !HasLog("dpi: gui_scale"),
                  "dpi: a null system-settings object skips the scale injection");
        }
        g_useFakeSettingsSlot = false;
    }

    {
        // auto_scale=false with high_dpi=true: the awareness call and the
        // Graphics constructor hook (window capture) still run, but the user
        // gui_scale is left untouched at boot.
        WriteFileText(activeConfig,
                      "{\"version\": 1, \"high_dpi\": true, \"auto_scale\": false, "
                      "\"dpi_scale_percent\": 150, \"resizable_window\": false, "
                      "\"edge_pan_focus\": false}\n");
        ResetFeatureFakes();
        ClearLogs();
        alignas(8) unsigned char systemSettings[0x20] = {};
        alignas(8) unsigned char gameSettings[0x80] = {};
        const auto putPtr = [](unsigned char* base, std::size_t offset, const void* value) {
            std::memcpy(base + offset, &value, sizeof(value));
        };
        const auto putFlt = [](unsigned char* base, std::size_t offset, float value) {
            std::memcpy(base + offset, &value, sizeof(value));
        };
        const auto putInt2 = [](unsigned char* base, std::size_t offset, int value) {
            std::memcpy(base + offset, &value, sizeof(value));
        };
        const auto getFlt = [](const unsigned char* base, std::size_t offset) {
            float value = 0.0f;
            std::memcpy(&value, base + offset, sizeof(value));
            return value;
        };
        putInt2(gameSettings, 0x48, 3840);
        putInt2(gameSettings, 0x4c, 2160);
        putFlt(gameSettings, 0x70, 1.0f);
        putFlt(gameSettings, 0x74, 1.0f);
        putFlt(gameSettings, 0x78, 3.0f);
        putFlt(gameSettings, 0x7c, 1.01f);
        putPtr(systemSettings, 0x10, gameSettings);
        g_fakeSettingsSlotWords[0] = reinterpret_cast<std::uintptr_t>(systemSettings);
        g_useFakeSettingsSlot = true;
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load succeeds with high_dpi=true and auto_scale=false");
        Check(HasLog("auto_scale=off") && HasLog("dpi: armed - auto_scale=off") &&
                  HasLog("hooked: graphics constructor") && g_installByIdCalls == 1 &&
                  g_installedIds[0] == kIdGraphicsCtor,
              "auto_scale=false still installs the constructor hook and logs auto_scale=off");
        using DetourFn = void* (*)(void*, std::uintptr_t, void*, void*);
        const auto detour = reinterpret_cast<DetourFn>(g_capturedGraphicsCtorDetour);
        if (detour != nullptr) {
            int dummySelf = 0;
            const HWND desktop = GetDesktopWindow();
            g_gfxTrampolineCalls = 0;
            g_gfxTrampolineScale = 0.0f;
            void* returned = detour(&dummySelf, reinterpret_cast<std::uintptr_t>(desktop),
                                    gameSettings, nullptr);
            Check(returned == &dummySelf && g_gfxTrampolineCalls == 1 &&
                      g_gfxTrampolineSettings == gameSettings &&
                      g_gfxTrampolineScale == 1.0f && getFlt(gameSettings, 0x70) == 1.0f,
                  "auto_scale=false: the trampoline sees the untouched user gui_scale");
            Check(!HasLog("dpi: gui_scale") && HasLog("dpi: auto_scale is off"),
                  "auto_scale=false logs that the user scale is left untouched without a "
                  "scale apply line");

            // auto_scale=false: the launcher settings and window stay vanilla.
            alignas(8) unsigned char launcherSettings[0x80] = {};
            putInt2(launcherSettings, 0x48, 1000);
            putInt2(launcherSettings, 0x4c, 600);
            putFlt(launcherSettings, 0x70, 1.0f);
            putFlt(launcherSettings, 0x74, 1.0f);
            putFlt(launcherSettings, 0x78, 3.0f);
            putFlt(launcherSettings, 0x7c, 1.01f);
            g_fakeDataSlot = reinterpret_cast<std::uintptr_t>(&dummySelf);
            if (g_fakeSdlResetCounters != nullptr) g_fakeSdlResetCounters();
            if (g_fakeSdlSetSize != nullptr) g_fakeSdlSetSize(1000, 600);
            ClearLogs();
            g_gfxTrampolineCalls = 0;
            g_gfxTrampolineScale = 0.0f;
            g_gfxTrampolineWidth = 0;
            g_gfxTrampolineHeight = 0;
            returned = detour(&dummySelf, reinterpret_cast<std::uintptr_t>(desktop),
                              launcherSettings, nullptr);
            int autoOffResizeCalls = 0;
            int autoOffPositionCalls = 0;
            if (g_fakeSdlGetCounters != nullptr) {
                g_fakeSdlGetCounters(&autoOffResizeCalls, &autoOffPositionCalls);
            }
            Check(returned == &dummySelf && g_gfxTrampolineCalls == 1 &&
                      g_gfxTrampolineSettings == launcherSettings &&
                      g_gfxTrampolineScale == 1.0f && g_gfxTrampolineWidth == 1000 &&
                      g_gfxTrampolineHeight == 600 && autoOffResizeCalls == 0 &&
                      autoOffPositionCalls == 0 && getFlt(launcherSettings, 0x70) == 1.0f &&
                      !HasLog("dpi: launcher"),
                  "auto_scale=false: the launcher settings and window stay vanilla");
        }
        g_useFakeSettingsSlot = false;
    }

    {
        WriteFileText(activeConfig,
                      "{\"version\": 1, \"high_dpi\": true, \"dpi_scale_percent\": 150, "
                      "\"resizable_window\": true, \"edge_pan_focus\": false}\n");
        ResetFeatureFakes();
        g_refusedInstallId = kIdGraphicsCtor;
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load still succeeds when the Graphics constructor hook is refused");
        Check(g_installByIdCalls == 9 && g_installedIds.size() == 9 &&
                  g_installedIds[0] == kIdGraphicsCtor && g_installedIds[1] == kIdEventPump &&
                  g_installedIds[2] == kIdFrameReady && g_installedIds[3] == kIdGfxSpriteDraw &&
                  g_installedIds[4] == kIdSpriteDraw &&
                  g_installedIds[5] == kIdStoreWindowOpener &&
                  g_installedIds[6] == kIdExtendBrowserWindow &&
                  g_installedIds[7] == kIdCameraUpdate &&
                  g_installedIds[8] == kIdMouseGetter && g_uninstallCalls == 0,
              "a refused Graphics constructor hook leaves the resizable window hooks installed");
        Check(CountLevelLogs(kLogLevel_Error) == 1 && HasLog("graphics constructor") &&
                  HasLog("refused") && HasLog("inert"),
              "a refused Graphics constructor hook logs one refusal line naming the hook");
        Check(HasLog("hooked: event pump") && HasLog("hooked: frame ready") &&
                  HasLog("window: armed") && !HasLog("hooked: graphics constructor") &&
                  !HasLog("dpi: armed"),
              "a refused Graphics constructor hook leaves only the scale injection inert");
        Check(g_lastLog == "load: enginefixes ready",
              "the readiness line is last after a refused Graphics constructor hook");
    }

    {
        WriteFileText(activeConfig,
                      "{\"version\": 1, \"high_dpi\": true, \"resizable_window\": false, \"edge_pan_focus\": false}\n");
        ResetFeatureFakes();
        g_nullTrampolineId = kIdGraphicsCtor;
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn),
              "Load still succeeds when the Graphics constructor hook has no trampoline");
        Check(g_installByIdCalls == 1 && g_uninstallCalls == 1,
              "a Graphics constructor hook without a trampoline is uninstalled");
        Check(CountLevelLogs(kLogLevel_Error) == 1 && HasLog("graphics constructor") &&
                  HasLog("no trampoline"),
              "a Graphics constructor hook without a trampoline logs one refusal line");
        Check(!HasLog("hooked: graphics constructor") && !HasLog("dpi: armed"),
              "a Graphics constructor hook without a trampoline leaves the feature inert");
        Check(g_lastLog == "load: enginefixes ready",
              "the readiness line is last after a Graphics hook without a trampoline");
    }

    {
        ResetFeatureFakes();
        g_deniedDataId = kIdSystemSettings;
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load still succeeds when the system_settings data id is missing");
        Check(g_lookupByIdCalls == 1 && g_lookupIds.size() == 1 &&
                  g_lookupIds[0] == kIdSystemSettings && g_installByIdCalls == 0,
              "a missing system_settings id stops the high-DPI feature before any hook request");
        Check(CountLevelLogs(kLogLevel_Error) == 1 && HasLog("system_settings") &&
                  HasLog("inert"),
              "a missing system_settings id logs one refusal line naming the id");
        Check(!HasLog("hooked: graphics constructor") && !HasLog("dpi: armed"),
              "a missing system_settings id leaves the scale injection inert");
    }

    {
        WriteFileText(activeConfig,
                      "{\"version\": 1, \"high_dpi\": false, \"dpi_scale_percent\": 10, "
                      "\"resizable_window\": false, \"edge_pan_focus\": false}\n");
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load succeeds with high_dpi=false and an out-of-range percent");
        Check(TestProcessIsPmv2() && HasLog("dpi: high_dpi is off") && HasLog("high_dpi=off") &&
                  HasLog("dpi_scale_percent=100") && !HasLog("dpi: armed") &&
                  g_installByIdCalls == 0 && g_lookupByIdCalls == 0,
              "high_dpi=false skips awareness and the hook and logs the off state");
        Check(HasLog("auto_scale=on is inactive without high_dpi"),
              "high_dpi=false logs that auto_scale stays inactive without high_dpi");
        Check(HasLog("refresh: high_dpi is off") &&
                  HasLog("auto_refresh_rate=on is inactive without high_dpi") &&
                  !HasLog("refresh: armed"),
              "high_dpi=false logs that auto_refresh_rate stays inactive without high_dpi");
        Check(CountLevelLogs(kLogLevel_Warn) == 1 && HasLog("dpi_scale_percent") &&
                  HasLog("25..400") && CountLevelLogs(kLogLevel_Error) == 0,
              "an out-of-range dpi_scale_percent falls back to 100 with one warning");
    }

    {
        WriteFileText(activeConfig,
                      "{\"version\": 1, \"high_dpi\": false, \"auto_refresh_rate\": false, "
                      "\"resizable_window\": false, \"edge_pan_focus\": false}\n");
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load succeeds with high_dpi=false and auto_refresh_rate=false");
        Check(HasLog("auto_refresh_rate=off") &&
                  HasLog("refresh: auto_refresh_rate is off - the game refreshRate is left "
                         "untouched") &&
                  !HasLog("refresh: armed") && g_installByIdCalls == 0 && g_lookupByIdCalls == 0,
              "high_dpi=false with auto_refresh_rate=false logs the off state and installs "
              "nothing");
    }

    {
        WriteFileText(activeConfig,
                      "{\"version\": 1, \"high_dpi\": true, \"dpi_scale_percent\": 125.5, "
                      "\"resizable_window\": false, \"edge_pan_focus\": false}\n");
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load succeeds with a non-integral dpi_scale_percent");
        Check(HasLog("dpi_scale_percent=100") && HasLog("hooked: graphics constructor") &&
                  CountLevelLogs(kLogLevel_Warn) == 1 && HasLog("not an integer") &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "a non-integral dpi_scale_percent falls back to 100 with one warning");
    }

    {
        fs::remove(activeConfig, ec);
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load succeeds when the config file is missing");
        Check(HasLog("load: enginefixes config") && HasLog("high_dpi=on") &&
                  HasLog("auto_scale=on") && HasLog("auto_refresh_rate=on") &&
                  HasLog("dpi_scale_percent=100") && HasLog("resizable_window=on") &&
                  HasLog("window_rebuild=on") && HasLog("edge_pan_focus=on") &&
                  HasLog("disable_edge_panning=off") &&
                  !HasLog("window_mouse_remap") && HasLog("hooked: camera update") &&
                  HasLog("edge_pan: armed") && HasLog("refresh: armed") &&
                  CountLevelLogs(kLogLevel_Warn) == 0 && CountLevelLogs(kLogLevel_Error) == 0,
              "a missing config uses defaults silently");
        Check(g_installByIdCalls == 9 && g_installedIds.size() == 9 &&
                  g_installedIds[0] == kIdGraphicsCtor && g_installedIds[1] == kIdEventPump &&
                  g_installedIds[2] == kIdFrameReady && g_installedIds[3] == kIdGfxSpriteDraw &&
                  g_installedIds[4] == kIdSpriteDraw &&
                  g_installedIds[5] == kIdStoreWindowOpener &&
                  g_installedIds[6] == kIdExtendBrowserWindow &&
                  g_installedIds[7] == kIdCameraUpdate &&
                  g_installedIds[8] == kIdMouseGetter &&
                  g_lookupByIdCalls == 5 + kResizeEngineIdCount + kRebuildIdCount +
                                             kIdlerIdCount,
              "the default config enables the high-DPI, resizable window, promo suppression "
              "and edge-pan hooks");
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
                  HasLog("window_rebuild=on") && HasLog("edge_pan_focus=on") &&
                  !HasLog("window_mouse_remap") && HasLog("hooked: camera update") &&
                  HasLog("hooked: mouse getter") && HasLog("edge_pan: armed") &&
                  g_installByIdCalls == 9,
              "a malformed config falls back to all defaults");
        Check(g_lastLog == "load: enginefixes ready",
              "the readiness line is last after a malformed config");
    }
    {
        WriteFileText(activeConfig,
                      "{\"version\": 1, \"high_dpi\": false, \"resizable_window\": false, "
                      "\"edge_pan_focus\": true}\n");
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load succeeds with edge_pan_focus=true");
        Check(g_installByIdCalls == 1 && g_installedIds.size() == 1 &&
                  g_installedIds[0] == kIdCameraUpdate && g_installByAddressCalls == 0,
              "edge_pan_focus=on installs the camera update hook by CK2AL id");
        Check(g_lookupByIdCalls == 2 && g_lookupIds.size() == 2 &&
                  g_lookupIds[0] == kIdCameraProjection &&
                  g_lookupIds[1] == kIdWindowActiveFlag,
              "edge_pan_focus=on resolves the camera projection and window_active_flag ids");
        Check(HasLog("edge_pan_focus=on") && HasLog("hooked: camera update (id 11749)") &&
                  HasLog("edge_pan: armed") && !HasLog("window: armed") &&
                  CountLevelLogs(kLogLevel_Warn) == 0 && CountLevelLogs(kLogLevel_Error) == 0,
              "edge_pan_focus=on logs its hook and armed line with no warnings");
        Check(g_capturedCameraDetour != nullptr,
              "edge_pan_focus=on captures the camera update detour");
        if (g_capturedCameraDetour != nullptr) {
            using CameraDetourFn = void (*)(void*, void*, void*, void*, float);
            const auto detour = reinterpret_cast<CameraDetourFn>(g_capturedCameraDetour);
            alignas(8) int camera = 0;
            const HWND foreground = GetForegroundWindow();
            DWORD foregroundPid = 0;
            const bool testProcessForeground =
                foreground != nullptr &&
                GetWindowThreadProcessId(foreground, &foregroundPid) != 0 &&
                foregroundPid == GetCurrentProcessId();

            // Unfocused: the test process does not own the foreground window.
            g_fakeActiveFlagStorage[0] = 1;
            g_cameraTrampolineCalls = 0;
            g_cameraTrampolineCamera = nullptr;
            g_cameraTrampolineDelta = 0.0f;
            g_cameraTrampolineFlag = 0xFF;
            detour(&camera, nullptr, nullptr, nullptr, 1.5f);
            if (testProcessForeground) {
                Check(g_cameraTrampolineCalls == 1 && g_cameraTrampolineCamera == &camera &&
                          g_cameraTrampolineDelta == 1.5f && g_cameraTrampolineFlag == 1 &&
                          g_fakeActiveFlagStorage[0] == 1,
                      "edge pan: a focused harness leaves the engine flag set");
            } else {
                Check(g_cameraTrampolineCalls == 1 && g_cameraTrampolineCamera == &camera &&
                          g_cameraTrampolineDelta == 1.5f && g_cameraTrampolineFlag == 0 &&
                          g_fakeActiveFlagStorage[0] == 1,
                      "edge pan: an unfocused window clears window_active_flag for the camera "
                      "update and restores it afterwards");
            }

            // An already-clear flag is left alone.
            g_fakeActiveFlagStorage[0] = 0;
            g_cameraTrampolineCalls = 0;
            g_cameraTrampolineFlag = 0xFF;
            g_cameraTrampolineCamera = nullptr;
            detour(&camera, nullptr, nullptr, nullptr, 2.0f);
            Check(g_cameraTrampolineCalls == 1 && g_cameraTrampolineCamera == &camera &&
                      g_cameraTrampolineFlag == 0 && g_fakeActiveFlagStorage[0] == 0,
                  "edge pan: an already-clear window_active_flag needs no write");

            // Valid camera: the focus gate suppresses only the cursor edge rect
            // and keeps the active flag set for the call so keyboard pan applies.
            alignas(8) unsigned char graphics[0x200] = {};
            alignas(16) unsigned char validCamera[0xae0] = {};
            PutPtr(validCamera, 0x00, graphics);
            PutInt(graphics, 0x1d8, 2560);
            PutInt(graphics, 0x1dc, 1440);
            g_cameraCaptureBounds = true;
            g_fakeActiveFlagStorage[0] = 1;
            g_cameraTrampolineCalls = 0;
            g_cameraTrampolineFlag = 0xFF;
            g_cameraTrampolineBounds[0] = g_cameraTrampolineBounds[1] = 0;
            g_cameraTrampolineBounds[2] = g_cameraTrampolineBounds[3] = 0;
            detour(validCamera, nullptr, nullptr, nullptr, 2.5f);
            if (testProcessForeground) {
                Check(g_cameraTrampolineCalls == 1 && g_cameraTrampolineFlag == 1 &&
                          g_cameraTrampolineBounds[0] == 0 &&
                          g_cameraTrampolineBounds[1] == 0 &&
                          g_cameraTrampolineBounds[2] == 2560 &&
                          g_cameraTrampolineBounds[3] == 1440 &&
                          GetInt(validCamera, 0xac4) == 0 &&
                          GetInt(validCamera, 0xacc) == 2560,
                      "edge pan: a focused valid camera keeps the flag and the render edge "
                      "rect");
            } else {
                Check(g_cameraTrampolineCalls == 1 && g_cameraTrampolineFlag == 1 &&
                          g_fakeActiveFlagStorage[0] == 1 &&
                          g_cameraTrampolineBounds[0] < -65536 &&
                          g_cameraTrampolineBounds[1] < -65536 &&
                          g_cameraTrampolineBounds[2] > 65536 &&
                          g_cameraTrampolineBounds[3] > 65536 &&
                          GetInt(validCamera, 0xac4) == 0 &&
                          GetInt(validCamera, 0xac8) == 0 &&
                          GetInt(validCamera, 0xacc) == 2560 &&
                          GetInt(validCamera, 0xad0) == 1440,
                      "edge pan: unfocused suppresses the edge rect for the call while the "
                      "flag stays set for keyboard pan, then restores the bounds");
            }

            g_fakeActiveFlagStorage[0] = 0;
            g_cameraTrampolineCalls = 0;
            g_cameraTrampolineFlag = 0xFF;
            detour(validCamera, nullptr, nullptr, nullptr, 3.5f);
            if (testProcessForeground) {
                Check(g_cameraTrampolineCalls == 1 && g_cameraTrampolineFlag == 0 &&
                          GetInt(validCamera, 0xacc) == 2560,
                      "edge pan: a focused valid camera with a clear flag stays untouched");
            } else {
                Check(g_cameraTrampolineCalls == 1 && g_cameraTrampolineFlag == 1 &&
                          g_fakeActiveFlagStorage[0] == 0 &&
                          g_cameraTrampolineBounds[0] < -65536 &&
                          g_cameraTrampolineBounds[2] > 65536 &&
                          GetInt(validCamera, 0xacc) == 2560 &&
                          GetInt(validCamera, 0xad0) == 1440,
                      "edge pan: unfocused raises a clear flag for the camera call, suppresses "
                      "the edge rect and restores both afterwards");
            }

            // Camera aspect sync: the controller base camera aspect follows the
            // render size, the projection rebuild runs only on a change, and
            // an unchanged render aspect leaves the camera untouched.
            alignas(8) unsigned char aspectGraphics[0x200] = {};
            alignas(16) unsigned char aspectCamera[0xae0] = {};
            PutPtr(aspectCamera, 0x00, aspectGraphics);
            PutByte(aspectCamera, 0x1a0, 0);
            PutInt(aspectGraphics, 0x1d8, 2560);
            PutInt(aspectGraphics, 0x1dc, 1080);
            const float wide = 2560.0f / 1080.0f;
            const float narrow = 1439.0f / 1155.0f;
            PutFloat(aspectCamera, 0x190, wide);
            g_cameraProjectionCalls = 0;
            g_cameraProjectionCamera = nullptr;
            g_cameraProjectionOrtho = -1;
            g_cameraTrampolineCalls = 0;
            detour(aspectCamera, nullptr, nullptr, nullptr, 6.0f);
            Check(g_cameraTrampolineCalls == 1 && GetFloat(aspectCamera, 0x190) == wide &&
                      g_cameraProjectionCalls == 0,
                  "camera aspect: an unchanged render aspect leaves the camera untouched");
            PutInt(aspectGraphics, 0x1d8, 1439);
            PutInt(aspectGraphics, 0x1dc, 1155);
            g_cameraTrampolineCalls = 0;
            detour(aspectCamera, nullptr, nullptr, nullptr, 6.5f);
            Check(g_cameraTrampolineCalls == 1 && GetFloat(aspectCamera, 0x190) == narrow &&
                      g_cameraProjectionCalls == 1 &&
                      g_cameraProjectionCamera == aspectCamera + 0x10 &&
                      g_cameraProjectionOrtho == 0,
                  "camera aspect: 21:9 -> 4:3 syncs the camera and rebuilds its projection");
            PutInt(aspectGraphics, 0x1d8, 2560);
            PutInt(aspectGraphics, 0x1dc, 1080);
            g_cameraTrampolineCalls = 0;
            detour(aspectCamera, nullptr, nullptr, nullptr, 7.0f);
            Check(g_cameraTrampolineCalls == 1 && GetFloat(aspectCamera, 0x190) == wide &&
                      g_cameraProjectionCalls == 2,
                  "camera aspect: 4:3 -> 21:9 restores the aspect and rebuilds its projection");
            PutInt(aspectGraphics, 0x1d8, 1280);
            PutInt(aspectGraphics, 0x1dc, 540);
            g_cameraTrampolineCalls = 0;
            detour(aspectCamera, nullptr, nullptr, nullptr, 7.5f);
            Check(g_cameraTrampolineCalls == 1 && GetFloat(aspectCamera, 0x190) == wide &&
                      g_cameraProjectionCalls == 2,
                  "camera aspect: a same-aspect resize rebuilds nothing");

            // Ortho-mode camera: the early return leaves aspect and
            // projection untouched.
            PutByte(aspectCamera, 0x1a0, 1);
            PutInt(aspectGraphics, 0x1d8, 1439);
            PutInt(aspectGraphics, 0x1dc, 1155);
            g_cameraTrampolineCalls = 0;
            detour(aspectCamera, nullptr, nullptr, nullptr, 7.8f);
            Check(g_cameraTrampolineCalls == 1 && GetFloat(aspectCamera, 0x190) == wide &&
                      g_cameraProjectionCalls == 2,
                  "camera aspect: an ortho-mode camera keeps its aspect and projection");
            PutByte(aspectCamera, 0x1a0, 0);

            // Projection-call fault: the old aspect is restored, no sync log
            // line is emitted, and the next call retries.
            ClearLogs();
            g_cameraProjectionRaises = true;
            g_cameraTrampolineCalls = 0;
            detour(aspectCamera, nullptr, nullptr, nullptr, 8.0f);
            Check(g_cameraTrampolineCalls == 1 && GetFloat(aspectCamera, 0x190) == wide &&
                      g_cameraProjectionCalls == 3 &&
                      !HasLog("camera aspect synced"),
                  "camera aspect: a faulting projection call restores the old aspect");
            g_cameraProjectionRaises = false;
            g_cameraTrampolineCalls = 0;
            detour(aspectCamera, nullptr, nullptr, nullptr, 8.2f);
            Check(g_cameraTrampolineCalls == 1 && GetFloat(aspectCamera, 0x190) == narrow &&
                      g_cameraProjectionCalls == 4 &&
                      HasLog("camera aspect synced to render 1439x1155"),
                  "camera aspect: after a projection fault the next call syncs and logs");
            g_cameraCaptureBounds = false;
        }
    }

    {
        // disable_edge_panning=true: cursor edge pan is disabled in every
        // window state with only the camera update hook (no resizable window
        // or focus gate needed); the widened edge rect keeps keyboard pan live.
        WriteFileText(activeConfig,
                      "{\"version\": 1, \"high_dpi\": false, \"resizable_window\": false, "
                      "\"edge_pan_focus\": false, \"disable_edge_panning\": true}\n");
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load succeeds with disable_edge_panning=true");
        Check(HasLog("disable_edge_panning=on") && HasLog("edge_pan_focus=off"),
              "disable_edge_panning=on is logged with the effective config state");
        Check(g_installByIdCalls == 1 && g_installedIds.size() == 1 &&
                  g_installedIds[0] == kIdCameraUpdate && g_installByAddressCalls == 0 &&
                  g_lookupByIdCalls == 2 && g_lookupIds.size() == 2 &&
                  g_lookupIds[0] == kIdCameraProjection &&
                  g_lookupIds[1] == kIdWindowActiveFlag,
              "disable_edge_panning=on installs only the camera update hook and resolves "
              "the camera projection and window_active_flag ids even with edge_pan_focus "
              "and resizable_window off");
        Check(HasLog("hooked: camera update (id 11749)") &&
                  HasLog("edge_pan: armed - disable_edge_panning=on") &&
                  HasLog("keyboard pan stays active") &&
                  !HasLog("hooked: mouse getter") &&
                  CountLevelLogs(kLogLevel_Warn) == 0 &&
                  CountLevelLogs(kLogLevel_Error) == 0,
              "disable_edge_panning=on logs its armed line and installs no pointer hook");
        Check(g_capturedCameraDetour != nullptr && g_capturedMouseGetterDetour == nullptr,
              "disable_edge_panning=on captures only the camera update detour");
        if (g_capturedCameraDetour != nullptr) {
            using CameraDetourFn = void (*)(void*, void*, void*, void*, float);
            const auto detour = reinterpret_cast<CameraDetourFn>(g_capturedCameraDetour);
            const HWND foreground = GetForegroundWindow();
            DWORD foregroundPid = 0;
            const bool testProcessForeground =
                foreground != nullptr &&
                GetWindowThreadProcessId(foreground, &foregroundPid) != 0 &&
                foregroundPid == GetCurrentProcessId();
            alignas(8) unsigned char graphics[0x200] = {};
            alignas(16) unsigned char validCamera[0xae0] = {};
            PutPtr(validCamera, 0x00, graphics);
            PutInt(graphics, 0x1d8, 2560);
            PutInt(graphics, 0x1dc, 1440);
            PutInt(validCamera, 0xac4, 0);
            PutInt(validCamera, 0xac8, 0);
            PutInt(validCamera, 0xacc, 2560);
            PutInt(validCamera, 0xad0, 1440);
            g_cameraCaptureBounds = true;

            // Flag set: focused or unfocused, the edge rect is widened for the
            // call so the cursor edge tests cannot fire, the flag stays set
            // for keyboard pan and the bounds are restored afterwards.
            g_fakeActiveFlagStorage[0] = 1;
            g_cameraTrampolineCalls = 0;
            g_cameraTrampolineFlag = 0xFF;
            g_cameraTrampolineBounds[0] = g_cameraTrampolineBounds[1] = 0;
            g_cameraTrampolineBounds[2] = g_cameraTrampolineBounds[3] = 0;
            detour(validCamera, nullptr, nullptr, nullptr, 4.0f);
            Check(g_cameraTrampolineCalls == 1 && g_cameraTrampolineFlag == 1 &&
                      g_fakeActiveFlagStorage[0] == 1 &&
                      g_cameraTrampolineBounds[0] < -65536 &&
                      g_cameraTrampolineBounds[1] < -65536 &&
                      g_cameraTrampolineBounds[2] > 65536 &&
                      g_cameraTrampolineBounds[3] > 65536 &&
                      GetInt(validCamera, 0xac4) == 0 &&
                      GetInt(validCamera, 0xac8) == 0 &&
                      GetInt(validCamera, 0xacc) == 2560 &&
                      GetInt(validCamera, 0xad0) == 1440,
                  testProcessForeground
                      ? "disable_edge_panning: a focused window with the flag set gets the "
                        "widened edge rect, keeps the flag and restores the bounds"
                      : "disable_edge_panning: an unfocused window with the flag set gets "
                        "the widened edge rect, keeps the flag and restores the bounds");

            // Flag clear: the detour still suppresses the edge rect and raises
            // the flag for the call so keyboard pan applies, then restores both.
            g_fakeActiveFlagStorage[0] = 0;
            g_cameraTrampolineCalls = 0;
            g_cameraTrampolineFlag = 0xFF;
            detour(validCamera, nullptr, nullptr, nullptr, 4.5f);
            Check(g_cameraTrampolineCalls == 1 && g_cameraTrampolineFlag == 1 &&
                      g_fakeActiveFlagStorage[0] == 0 &&
                      g_cameraTrampolineBounds[0] < -65536 &&
                      g_cameraTrampolineBounds[2] > 65536 &&
                      GetInt(validCamera, 0xacc) == 2560 &&
                      GetInt(validCamera, 0xad0) == 1440,
                  "disable_edge_panning: a clear flag is raised for the camera call so "
                  "keyboard pan applies, the edge rect is suppressed and both are restored");

            // No writable edge rect: the fallback clears the engine flag for
            // the call and restores it afterwards.
            g_fakeActiveFlagStorage[0] = 1;
            g_cameraTrampolineCalls = 0;
            g_cameraTrampolineFlag = 0xFF;
            alignas(8) int plainCamera = 0;
            detour(&plainCamera, nullptr, nullptr, nullptr, 5.0f);
            Check(g_cameraTrampolineCalls == 1 && g_cameraTrampolineFlag == 0 &&
                      g_fakeActiveFlagStorage[0] == 1,
                  "disable_edge_panning: without a writable edge rect the flag is cleared "
                  "for the call and restored");
            g_cameraCaptureBounds = false;
        }
    }

    {
        // disable_edge_panning with an unreadable window_active_flag: the edge
        // rect is still suppressed for the call (fail-closed on edge pan) and
        // the flag state is left untouched; one warning is logged.
        WriteFileText(activeConfig,
                      "{\"version\": 1, \"high_dpi\": false, \"resizable_window\": false, "
                      "\"edge_pan_focus\": false, \"disable_edge_panning\": true}\n");
        ResetFeatureFakes();
        g_badActiveFlagAddress = true;
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load succeeds with disable_edge_panning=true and an unreadable "
                            "window_active_flag");
        Check(g_capturedCameraDetour != nullptr,
              "disable_edge_panning fault: the camera detour is captured with an unreadable "
              "flag");
        if (g_capturedCameraDetour != nullptr) {
            using CameraDetourFn = void (*)(void*, void*, void*, void*, float);
            const auto detour = reinterpret_cast<CameraDetourFn>(g_capturedCameraDetour);
            g_cameraFlagAddress = nullptr;
            alignas(8) unsigned char graphics[0x200] = {};
            alignas(16) unsigned char validCamera[0xae0] = {};
            PutPtr(validCamera, 0x00, graphics);
            PutInt(graphics, 0x1d8, 2560);
            PutInt(graphics, 0x1dc, 1440);
            g_cameraCaptureBounds = true;
            g_cameraTrampolineCalls = 0;
            g_cameraTrampolineFlag = 0xEE;
            g_cameraTrampolineBounds[0] = g_cameraTrampolineBounds[1] = 0;
            g_cameraTrampolineBounds[2] = g_cameraTrampolineBounds[3] = 0;
            detour(validCamera, nullptr, nullptr, nullptr, 6.0f);
            Check(g_cameraTrampolineCalls == 1 && g_cameraTrampolineFlag == 0xFF &&
                      g_cameraTrampolineBounds[0] < -65536 &&
                      g_cameraTrampolineBounds[2] > 65536 &&
                      GetInt(validCamera, 0xacc) == 2560 &&
                      GetInt(validCamera, 0xad0) == 1440,
                  "disable_edge_panning fault: an unreadable flag still suppresses the edge "
                  "rect for the call (fail-closed)");
            detour(validCamera, nullptr, nullptr, nullptr, 6.5f);
            Check(g_cameraTrampolineCalls == 2 && CountLevelLogs(kLogLevel_Warn) == 1 &&
                      HasLog("window_active_flag is unreadable"),
                  "disable_edge_panning fault: the unreadable flag warns once while the edge "
                  "rect stays suppressed");
            g_cameraCaptureBounds = false;
        }
        g_badActiveFlagAddress = false;
    }

    {
        WriteFileText(activeConfig,
                      "{\"version\": 1, \"high_dpi\": false, \"resizable_window\": false, "
                      "\"edge_pan_focus\": false, \"disable_edge_panning\": \"yes\"}\n");
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load succeeds with a non-boolean disable_edge_panning");
        Check(HasLog("disable_edge_panning=off") && CountLevelLogs(kLogLevel_Warn) == 1 &&
                  HasLog("disable_edge_panning") && HasLog("not a boolean") &&
                  HasLog("using default false") && g_installByIdCalls == 0,
              "a non-boolean disable_edge_panning falls back to false with one warning and "
              "installs no edge-pan hook");
    }

    {
        WriteFileText(activeConfig,
                      "{\"version\": 1, \"high_dpi\": false, \"resizable_window\": false, "
                      "\"edge_pan_focus\": true}\n");
        ResetFeatureFakes();
        g_badActiveFlagAddress = true;
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load succeeds when window_active_flag resolves to unreadable "
                            "memory");
        Check(g_capturedCameraDetour != nullptr,
              "edge pan fault: the camera detour is captured with an unreadable flag");
        if (g_capturedCameraDetour != nullptr) {
            using CameraDetourFn = void (*)(void*, void*, void*, void*, float);
            const auto detour = reinterpret_cast<CameraDetourFn>(g_capturedCameraDetour);
            g_cameraFlagAddress = nullptr;
            g_cameraTrampolineCalls = 0;
            g_cameraTrampolineFlag = 0xFE;
            alignas(8) int camera = 0;
            detour(&camera, nullptr, nullptr, nullptr, 3.0f);
            detour(&camera, nullptr, nullptr, nullptr, 4.0f);
            Check(g_cameraTrampolineCalls == 2 && g_cameraTrampolineCamera == &camera &&
                      g_cameraTrampolineFlag == 0xFF &&
                      CountLevelLogs(kLogLevel_Warn) == 1 &&
                      HasLog("window_active_flag is unreadable"),
                  "edge pan fault: an unreadable flag skips the gate, runs the trampoline and "
                  "warns once");
        }
        g_badActiveFlagAddress = false;
    }

    {
        WriteFileText(activeConfig,
                      "{\"version\": 1, \"high_dpi\": false, \"resizable_window\": false, "
                      "\"edge_pan_focus\": false}\n");
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load succeeds with all three features off");
        Check(g_installByIdCalls == 0 && g_lookupByIdCalls == 0 && g_uninstallCalls == 0,
              "edge_pan_focus=false requests no edge-pan hook or address lookup");
        Check(HasLog("edge_pan_focus=off") &&
                  HasLog("edge_pan: edge_pan_focus is off - no edge-pan hook installed") &&
                  !HasLog("hooked: camera update") && !HasLog("edge_pan: armed") &&
                  CountLevelLogs(kLogLevel_Warn) == 0 && CountLevelLogs(kLogLevel_Error) == 0,
              "edge_pan_focus=false logs the off path and installs nothing");
    }

    {
        WriteFileText(activeConfig,
                      "{\"version\": 1, \"high_dpi\": false, \"resizable_window\": false, "
                      "\"edge_pan_focus\": true}\n");
        ResetFeatureFakes();
        g_deniedDataId = kIdWindowActiveFlag;
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load still succeeds when the window_active_flag id is missing");
        Check(g_lookupByIdCalls == 2 && g_installByIdCalls == 0 &&
                  g_lookupIds.size() == 2 && g_lookupIds[0] == kIdCameraProjection &&
                  g_lookupIds[1] == kIdWindowActiveFlag,
              "a missing window_active_flag id stops the gate before any hook request");
        Check(CountLevelLogs(kLogLevel_Error) == 1 && HasLog("window_active_flag") &&
                  HasLog("inert") && !HasLog("hooked: camera update") &&
                  !HasLog("edge_pan: armed"),
              "a missing window_active_flag id logs one refusal line and leaves the gate inert");
        Check(g_lastLog == "load: enginefixes ready",
              "the readiness line is last after a missing window_active_flag id");
    }

    {
        WriteFileText(activeConfig,
                      "{\"version\": 1, \"high_dpi\": false, \"resizable_window\": false, "
                      "\"edge_pan_focus\": true}\n");
        ResetFeatureFakes();
        g_deniedDataId = kIdCameraProjection;
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load still succeeds when the camera_projection id is missing");
        Check(g_lookupByIdCalls == 2 && g_installByIdCalls == 1 &&
                  g_installedIds.size() == 1 && g_installedIds[0] == kIdCameraUpdate &&
                  g_lookupIds.size() == 2 && g_lookupIds[0] == kIdCameraProjection &&
                  g_lookupIds[1] == kIdWindowActiveFlag,
              "a missing camera_projection id still installs the camera update hook");
        Check(CountLevelLogs(kLogLevel_Warn) == 1 &&
                  CountLevelLogs(kLogLevel_Error) == 0 &&
                  HasLog("camera_projection") && HasLog("23891") &&
                  HasLog("without a projection rebuild") && HasLog("edge_pan: armed"),
              "a missing camera_projection id logs one install warning and keeps edge pan "
              "armed");
        Check(g_capturedCameraDetour != nullptr,
              "the camera detour is captured with a missing camera_projection id");
        if (g_capturedCameraDetour != nullptr) {
            using CameraDetourFn = void (*)(void*, void*, void*, void*, float);
            const auto detour = reinterpret_cast<CameraDetourFn>(g_capturedCameraDetour);
            alignas(8) unsigned char aspectGraphics[0x200] = {};
            alignas(16) unsigned char aspectCamera[0xae0] = {};
            PutPtr(aspectCamera, 0x00, aspectGraphics);
            PutByte(aspectCamera, 0x1a0, 0);
            PutInt(aspectGraphics, 0x1d8, 1439);
            PutInt(aspectGraphics, 0x1dc, 1155);
            const float wide = 2560.0f / 1080.0f;
            const float narrow = 1439.0f / 1155.0f;
            PutFloat(aspectCamera, 0x190, wide);
            g_cameraProjectionCalls = 0;
            g_cameraTrampolineCalls = 0;
            detour(aspectCamera, nullptr, nullptr, nullptr, 9.0f);
            Check(g_cameraTrampolineCalls == 1 && GetFloat(aspectCamera, 0x190) == narrow &&
                      g_cameraProjectionCalls == 0,
                  "camera aspect: without the projection id the aspect still syncs and no "
                  "rebuild runs");
        }
    }

    {
        WriteFileText(activeConfig,
                      "{\"version\": 1, \"high_dpi\": false, \"resizable_window\": false, "
                      "\"edge_pan_focus\": true}\n");
        ResetFeatureFakes();
        g_refusedInstallId = kIdCameraUpdate;
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load still succeeds when the camera update hook is refused");
        Check(g_installByIdCalls == 1 && g_installedIds[0] == kIdCameraUpdate &&
                  g_uninstallCalls == 0,
              "a refused camera update hook requests no other hook or rollback");
        Check(CountLevelLogs(kLogLevel_Error) == 1 && HasLog("camera update") &&
                  HasLog("refused") && HasLog("inert") && !HasLog("hooked: camera update") &&
                  !HasLog("edge_pan: armed"),
              "a refused camera update hook logs one refusal line and leaves the gate inert");
        Check(g_lastLog == "load: enginefixes ready",
              "the readiness line is last after a refused camera update hook");
    }

    {
        WriteFileText(activeConfig,
                      "{\"version\": 1, \"high_dpi\": false, \"resizable_window\": false, "
                      "\"edge_pan_focus\": true}\n");
        ResetFeatureFakes();
        g_nullTrampolineId = kIdCameraUpdate;
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load still succeeds when the camera update hook has no trampoline");
        Check(g_installByIdCalls == 1 && g_uninstallCalls == 1,
              "a camera update hook without a trampoline is uninstalled");
        Check(CountLevelLogs(kLogLevel_Error) == 1 && HasLog("camera update") &&
                  HasLog("no trampoline") && !HasLog("hooked: camera update") &&
                  !HasLog("edge_pan: armed"),
              "a camera update hook without a trampoline logs one refusal line");
        Check(g_lastLog == "load: enginefixes ready",
              "the readiness line is last after a camera hook without a trampoline");
    }

    {
        WriteFileText(activeConfig,
                      "{\"version\": 1, \"high_dpi\": false, \"resizable_window\": true, "
                      "\"window_rebuild\": false, \"edge_pan_focus\": false}\n");
        ResetFeatureFakes();
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "edge bounds: Load succeeds with resizable_window=true and "
                            "edge_pan_focus=false");
        Check(g_capturedCameraDetour != nullptr && g_capturedMouseGetterDetour != nullptr,
              "edge bounds: the camera update and mouse getter detours are captured");
        if (g_capturedCameraDetour != nullptr && g_capturedMouseGetterDetour != nullptr) {
            using CameraDetourFn = void (*)(void*, void*, void*, void*, float);
            using MouseGetterDetourFn = int* (*)(int*);
            const auto cameraDetour =
                reinterpret_cast<CameraDetourFn>(g_capturedCameraDetour);
            const auto mouseDetour =
                reinterpret_cast<MouseGetterDetourFn>(g_capturedMouseGetterDetour);

            alignas(8) unsigned char graphics[0x200] = {};
            alignas(8) unsigned char camera[0xad8] = {};
            PutPtr(camera, 0x00, graphics);
            PutInt(camera, 0xac4, 0);
            PutInt(camera, 0xac8, 0);
            PutInt(camera, 0xacc, 1024);
            PutInt(camera, 0xad0, 768);
            PutInt(graphics, 0x1d8, 3840);
            PutInt(graphics, 0x1dc, 2051);
            g_cameraTrampolineCalls = 0;
            cameraDetour(camera, nullptr, nullptr, nullptr, 0.5f);
            Check(g_cameraTrampolineCalls == 1 && GetInt(camera, 0xac4) == 0 &&
                      GetInt(camera, 0xac8) == 0 && GetInt(camera, 0xacc) == 3840 &&
                      GetInt(camera, 0xad0) == 2051,
                  "edge bounds: the camera update syncs left/top/right/bottom from the render "
                  "size");
            PutInt(graphics, 0x1d8, 2560);
            PutInt(graphics, 0x1dc, 1440);
            cameraDetour(camera, nullptr, nullptr, nullptr, 0.5f);
            Check(GetInt(camera, 0xacc) == 2560 && GetInt(camera, 0xad0) == 1440,
                  "edge bounds: a later resize syncs the camera on the next update");
            PutInt(graphics, 0x1d8, 0);
            cameraDetour(camera, nullptr, nullptr, nullptr, 0.5f);
            Check(GetInt(camera, 0xacc) == 2560 && GetInt(camera, 0xad0) == 1440,
                  "edge bounds: an invalid render size leaves the camera bounds untouched");
            alignas(8) unsigned char noGraphicsCamera[0xad8] = {};
            PutInt(noGraphicsCamera, 0xacc, 1234);
            PutInt(noGraphicsCamera, 0xad0, 567);
            cameraDetour(noGraphicsCamera, nullptr, nullptr, nullptr, 0.5f);
            Check(GetInt(noGraphicsCamera, 0xacc) == 1234 &&
                      GetInt(noGraphicsCamera, 0xad0) == 567,
                  "edge bounds: a camera without a Graphics pointer is left untouched");
            cameraDetour(nullptr, nullptr, nullptr, nullptr, 0.5f);
            Check(g_cameraTrampolineCalls == 5,
                  "edge bounds: the camera update still calls its trampoline on every path");

            int out[2] = {-1, -1};
            g_fakeActiveFlagStorage[0] = 0;
            g_mouseGetterTrampolineCalls = 0;
            int* result = mouseDetour(out);
            Check(result == out && g_mouseGetterTrampolineCalls == 1 && out[0] == 77 &&
                      out[1] == 88,
                  "edge pointer: a clear active flag keeps the original mouse getter");
            g_fakeActiveFlagStorage[0] = 1;
            g_mouseGetterTrampolineCalls = 0;
            out[0] = -1;
            out[1] = -1;
            result = mouseDetour(out);
            if (GetActiveWindow() == nullptr) {
                Check(result == out && g_mouseGetterTrampolineCalls == 1 && out[0] == 77 &&
                          out[1] == 88,
                      "edge pointer: a missing game window falls back to the original getter");
            }
            Check(mouseDetour(nullptr) == nullptr,
                  "edge pointer: a null output pointer is tolerated");
        }
    }

    {
        WriteFileText(activeConfig,
                      "{\"version\": 1, \"high_dpi\": false, \"resizable_window\": true, "
                      "\"window_rebuild\": false, \"edge_pan_focus\": false}\n");
        ResetFeatureFakes();
        g_refusedInstallId = kIdMouseGetter;
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "edge bounds: Load still succeeds when the mouse getter hook is "
                            "refused");
        Check(g_installByIdCalls == 6 && g_installedIds.size() == 6 &&
                  g_installedIds[4] == kIdCameraUpdate &&
                  g_installedIds[5] == kIdMouseGetter && g_uninstallCalls == 0 &&
                  g_capturedCameraDetour != nullptr &&
                  g_capturedMouseGetterDetour == nullptr,
              "edge bounds: a refused mouse getter hook keeps the camera update hook");
        Check(CountLevelLogs(kLogLevel_Warn) == 1 && CountLevelLogs(kLogLevel_Error) == 0 &&
                  HasLog("mouse getter hook (id 23031) was refused") &&
                  HasLog("pointer mapping stays vanilla"),
              "edge bounds: a refused mouse getter hook logs one warning");
    }

    {
        WriteFileText(activeConfig,
                      "{\"version\": 1, \"high_dpi\": false, \"resizable_window\": true, "
                      "\"window_rebuild\": false, \"edge_pan_focus\": false}\n");
        ResetFeatureFakes();
        g_nullTrampolineId = kIdMouseGetter;
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "edge bounds: Load still succeeds when the mouse getter hook has "
                            "no trampoline");
        Check(g_installByIdCalls == 6 && g_installedIds.size() == 6 &&
                  g_installedIds[4] == kIdCameraUpdate &&
                  g_installedIds[5] == kIdMouseGetter && g_uninstallCalls == 1 &&
                  HasLog("hooked: camera update (id 11749)"),
              "edge bounds: a mouse getter hook without a trampoline is uninstalled while the "
              "camera hook stays");
        Check(CountLevelLogs(kLogLevel_Warn) == 1 && HasLog("id 23031") &&
                  HasLog("no trampoline") && HasLog("pointer mapping stays vanilla"),
              "edge bounds: a mouse getter hook without a trampoline logs one warning");
    }

    WriteFileText(activeConfig, "{\"version\": 1, \"high_dpi\": false, \"resizable_window\": true, \"edge_pan_focus\": false}\n");

    {
        ResetFeatureFakes();
        g_userDirectoryV1 = true;
        ClearLogs();
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "Load succeeds with a v1 UserDirectory interface");
        Check(HasLog(ToUtf8(baseDir.wstring())) && HasLog("resizable_window=off") &&
                  HasLog("hooked: graphics constructor") && CountLevelLogs(kLogLevel_Warn) == 0 &&
                  CountLevelLogs(kLogLevel_Error) == 0 && g_installByIdCalls == 1 &&
                  g_installedIds[0] == kIdGraphicsCtor && g_lookupByIdCalls == 2 &&
                  g_lookupIds[0] == kIdSystemSettings && g_lookupIds[1] == kIdSdlWindow,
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
                  g_installByIdCalls == 1 && g_installedIds[0] == kIdGraphicsCtor,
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
        const std::wstring fallbackBase =
            (localAppDataLength > 0 && localAppDataLength < MAX_PATH)
                ? std::wstring(localAppData, localAppDataLength)
                : L".";
        Check(HasLog("load: enginefixes config") &&
                  HasLog(ToUtf8(fallbackBase) + "\\ck2se\\config\\enginefixes.json"),
              "the fallback config path lives under LOCALAPPDATA\\ck2se");
        Check(g_lastLog == "load: enginefixes ready",
              "the readiness line is last after the fallback");
        g_missing = Missing::None;
    }

    {
        // auto_refresh_rate: windowed boot reads the monitor rate (test
        // override 144 Hz), sets settings+0x54 before the Graphics constructor
        // and re-applies it after the engine's windowed init zeroes the field.
        WriteFileText(activeConfig,
                      "{\"version\": 1, \"high_dpi\": true, \"auto_scale\": false, "
                      "\"auto_refresh_rate\": true, \"resizable_window\": false, "
                      "\"edge_pan_focus\": false}\n");
        SetRefreshEnv("144");
        ResetFeatureFakes();
        ClearLogs();
        alignas(8) unsigned char systemSettings[0x20] = {};
        alignas(8) unsigned char gameSettings[0x80] = {};
        alignas(8) unsigned char launcherSettings[0x80] = {};
        PutInt(gameSettings, 0x48, 1920);
        PutInt(gameSettings, 0x4c, 1080);
        PutFloat(gameSettings, 0x70, 1.0f);
        PutFloat(gameSettings, 0x74, 1.0f);
        PutFloat(gameSettings, 0x78, 3.0f);
        PutFloat(gameSettings, 0x7c, 1.01f);
        PutInt(gameSettings, 0x54, 75);
        PutInt(launcherSettings, 0x54, 60);
        PutPtr(systemSettings, 0x10, gameSettings);
        g_fakeSettingsSlotWords[0] = reinterpret_cast<std::uintptr_t>(systemSettings);
        g_useFakeSettingsSlot = true;
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "refresh: Load succeeds with auto_refresh_rate=true");
        Check(HasLog("auto_refresh_rate=on") && HasLog("refresh: armed") &&
                  HasLog("QueryDisplayConfig=") && HasLog("EnumDisplaySettings=") &&
                  HasLog("hooked: graphics constructor") &&
                  CountLevelLogs(kLogLevel_Warn) == 0 && CountLevelLogs(kLogLevel_Error) == 0,
              "refresh: load logs auto_refresh_rate=on and the armed line");
        using DetourFn = void* (*)(void*, std::uintptr_t, void*, void*);
        const auto detour = reinterpret_cast<DetourFn>(g_capturedGraphicsCtorDetour);
        if (detour != nullptr) {
            int dummySelf = 0;
            const HWND desktop = GetDesktopWindow();
            g_gfxTrampolineCalls = 0;
            g_gfxTrampolineRefreshBefore = 0;
            g_gfxTrampolinePostInitRefresh = 0;  // windowed Graphics::Init zeroes refreshRate
            void* returned = detour(&dummySelf, reinterpret_cast<std::uintptr_t>(desktop),
                                    gameSettings, nullptr);
            Check(returned == &dummySelf && g_gfxTrampolineCalls == 1 &&
                      g_gfxTrampolineRefreshBefore == 144 && GetInt(gameSettings, 0x54) == 144,
                  "refresh: boot passes the monitor rate to the constructor and re-applies it "
                  "after the windowed init zeroes the field");
            Check(GetFloat(gameSettings, 0x70) == 1.0f && g_gfxTrampolineScale == 1.0f &&
                      !HasLog("dpi: gui_scale"),
                  "refresh: auto_scale=false leaves the user gui_scale untouched");
            Check(HasLog("refresh: monitor") &&
                      HasLog("detected 144 Hz (144/1, override)") &&
                      HasLog("settings refreshRate 75 -> 144 (windowed, boot)"),
                  "refresh: the boot line names the detected rate and the applied value");

            ClearLogs();
            g_gfxTrampolineCalls = 0;
            g_gfxTrampolineRefreshBefore = 0;
            g_gfxTrampolinePostInitRefresh = -1;
            returned = detour(&dummySelf, reinterpret_cast<std::uintptr_t>(desktop),
                              launcherSettings, nullptr);
            Check(returned == &dummySelf && g_gfxTrampolineCalls == 1 &&
                      g_gfxTrampolineRefreshBefore == 60 &&
                      GetInt(launcherSettings, 0x54) == 60 && !HasLog("refresh: monitor"),
                  "refresh: the launcher settings are skipped without a write or a log");
        }
        g_useFakeSettingsSlot = false;
        SetRefreshEnv("");
    }

    {
        // auto_refresh_rate=false: the plugin never touches settings+0x54 (the
        // game's own windowed init behaviour stays vanilla) and logs the off
        // state.
        WriteFileText(activeConfig,
                      "{\"version\": 1, \"high_dpi\": true, \"auto_scale\": false, "
                      "\"auto_refresh_rate\": false, \"resizable_window\": false, "
                      "\"edge_pan_focus\": false}\n");
        SetRefreshEnv("144");
        ResetFeatureFakes();
        ClearLogs();
        alignas(8) unsigned char systemSettings[0x20] = {};
        alignas(8) unsigned char gameSettings[0x80] = {};
        PutInt(gameSettings, 0x54, 75);
        PutPtr(systemSettings, 0x10, gameSettings);
        g_fakeSettingsSlotWords[0] = reinterpret_cast<std::uintptr_t>(systemSettings);
        g_useFakeSettingsSlot = true;
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "refresh: Load succeeds with auto_refresh_rate=false");
        Check(HasLog("auto_refresh_rate=off") &&
                  HasLog("refresh: auto_refresh_rate is off - the game refreshRate is left "
                         "untouched") &&
                  !HasLog("refresh: armed"),
              "refresh: auto_refresh_rate=false logs the off state and does not arm");
        using DetourFn = void* (*)(void*, std::uintptr_t, void*, void*);
        const auto detour = reinterpret_cast<DetourFn>(g_capturedGraphicsCtorDetour);
        if (detour != nullptr) {
            int dummySelf = 0;
            const HWND desktop = GetDesktopWindow();
            g_gfxTrampolineCalls = 0;
            g_gfxTrampolineRefreshBefore = 0;
            g_gfxTrampolinePostInitRefresh = 0;
            detour(&dummySelf, reinterpret_cast<std::uintptr_t>(desktop), gameSettings,
                   nullptr);
            Check(g_gfxTrampolineCalls == 1 && g_gfxTrampolineRefreshBefore == 75 &&
                      GetInt(gameSettings, 0x54) == 0 && !HasLog("refresh: monitor"),
                  "refresh: auto_refresh_rate=false leaves the user rate to the engine's own "
                  "vanilla handling");
        }
        g_useFakeSettingsSlot = false;
        SetRefreshEnv("");
    }

    {
        // Refusals: an unavailable or out-of-range reading leaves the user
        // refreshRate untouched and logs one warning naming the reason.
        WriteFileText(activeConfig,
                      "{\"version\": 1, \"high_dpi\": true, \"auto_scale\": false, "
                      "\"auto_refresh_rate\": true, \"resizable_window\": false, "
                      "\"edge_pan_focus\": false}\n");
        SetRefreshEnv("-1");
        ResetFeatureFakes();
        ClearLogs();
        alignas(8) unsigned char systemSettings[0x20] = {};
        alignas(8) unsigned char gameSettings[0x80] = {};
        PutInt(gameSettings, 0x54, 75);
        PutPtr(systemSettings, 0x10, gameSettings);
        g_fakeSettingsSlotWords[0] = reinterpret_cast<std::uintptr_t>(systemSettings);
        g_useFakeSettingsSlot = true;
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "refresh refusal: Load succeeds");
        using DetourFn = void* (*)(void*, std::uintptr_t, void*, void*);
        const auto detour = reinterpret_cast<DetourFn>(g_capturedGraphicsCtorDetour);
        if (detour != nullptr) {
            int dummySelf = 0;
            const HWND desktop = GetDesktopWindow();
            ClearLogs();
            g_gfxTrampolineCalls = 0;
            g_gfxTrampolineRefreshBefore = 0;
            g_gfxTrampolinePostInitRefresh = -1;
            detour(&dummySelf, reinterpret_cast<std::uintptr_t>(desktop), gameSettings,
                   nullptr);
            Check(g_gfxTrampolineCalls == 1 && g_gfxTrampolineRefreshBefore == 75 &&
                      GetInt(gameSettings, 0x54) == 75 &&
                      HasLog("refresh: could not read the refresh rate of monitor") &&
                      HasLog("override refused") && HasLog("settings refreshRate stays 75") &&
                      CountLevelLogs(kLogLevel_Warn) == 1,
                  "refresh refusal: an unavailable reading keeps the user refreshRate and logs "
                  "the reason");

            ClearLogs();
            SetRefreshEnv("1001");
            g_gfxTrampolineCalls = 0;
            g_gfxTrampolineRefreshBefore = 0;
            detour(&dummySelf, reinterpret_cast<std::uintptr_t>(desktop), gameSettings,
                   nullptr);
            Check(g_gfxTrampolineCalls == 1 && g_gfxTrampolineRefreshBefore == 75 &&
                      GetInt(gameSettings, 0x54) == 75 &&
                      HasLog("override 1001 Hz is outside 1..1000") &&
                      HasLog("refresh: could not read the refresh rate of monitor") &&
                      CountLevelLogs(kLogLevel_Warn) == 1,
                  "refresh refusal: an out-of-range rate is refused with the range in the log");
        }
        g_useFakeSettingsSlot = false;
        SetRefreshEnv("");
    }

    {
        // Fullscreen boot: the rate is only handed to device creation when the
        // monitor lists the configured resolution at that rate; a non-zero
        // fullscreen rate the engine resolved is kept.
        WriteFileText(activeConfig,
                      "{\"version\": 1, \"high_dpi\": true, \"auto_scale\": false, "
                      "\"auto_refresh_rate\": true, \"resizable_window\": false, "
                      "\"edge_pan_focus\": false}\n");
        DEVMODEW currentMode{};
        currentMode.dmSize = sizeof(currentMode);
        const bool haveCurrentMode =
            EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &currentMode) != FALSE &&
            currentMode.dmPelsWidth >= 1024 && currentMode.dmPelsHeight >= 720 &&
            currentMode.dmDisplayFrequency >= 1 && currentMode.dmDisplayFrequency <= 1000;
        if (haveCurrentMode) {
            char hzText[32] = {};
            std::snprintf(hzText, sizeof(hzText), "%lu",
                          static_cast<unsigned long>(currentMode.dmDisplayFrequency));
            SetRefreshEnv(hzText);
            ResetFeatureFakes();
            ClearLogs();
            alignas(8) unsigned char systemSettings[0x20] = {};
            alignas(8) unsigned char gameSettings[0x80] = {};
            PutInt(gameSettings, 0x48, static_cast<int>(currentMode.dmPelsWidth));
            PutInt(gameSettings, 0x4c, static_cast<int>(currentMode.dmPelsHeight));
            PutInt(gameSettings, 0x54, 75);
            PutByte(gameSettings, 0x58, 1);
            PutPtr(systemSettings, 0x10, gameSettings);
            g_fakeSettingsSlotWords[0] = reinterpret_cast<std::uintptr_t>(systemSettings);
            g_useFakeSettingsSlot = true;
            Ck2seInterface apiIn = MakeInterface();
            Check(load(&apiIn), "refresh fullscreen: Load succeeds");
            using DetourFn = void* (*)(void*, std::uintptr_t, void*, void*);
            const auto detour = reinterpret_cast<DetourFn>(g_capturedGraphicsCtorDetour);
            if (detour != nullptr) {
                int dummySelf = 0;
                const HWND desktop = GetDesktopWindow();
                ClearLogs();
                g_gfxTrampolineCalls = 0;
                g_gfxTrampolineRefreshBefore = 0;
                g_gfxTrampolinePostInitRefresh = -1;
                detour(&dummySelf, reinterpret_cast<std::uintptr_t>(desktop), gameSettings,
                       nullptr);
                const int modeHz =
                    static_cast<int>(currentMode.dmDisplayFrequency);
                Check(g_gfxTrampolineCalls == 1 && g_gfxTrampolineRefreshBefore == modeHz &&
                          GetInt(gameSettings, 0x54) == modeHz &&
                          HasLog("refresh: monitor") && HasLog("(fullscreen, boot)") &&
                          HasLog("settings refreshRate 75 -> "),
                      "refresh fullscreen: boot passes the monitor rate to device creation when "
                      "the resolution lists it");

                // A different non-zero rate the engine resolved is kept.
                const int resolved = modeHz == 120 ? 100 : 120;
                ClearLogs();
                g_gfxTrampolineCalls = 0;
                g_gfxTrampolineRefreshBefore = 0;
                g_gfxTrampolinePostInitRefresh = resolved;
                detour(&dummySelf, reinterpret_cast<std::uintptr_t>(desktop), gameSettings,
                       nullptr);
                Check(g_gfxTrampolineCalls == 1 && g_gfxTrampolineRefreshBefore == modeHz &&
                          GetInt(gameSettings, 0x54) == resolved &&
                          HasLog("Graphics init resolved settings refreshRate") &&
                          CountLevelLogs(kLogLevel_Warn) == 1,
                      "refresh fullscreen: a different non-zero rate the engine resolved is "
                      "kept and reported");
            }
            g_useFakeSettingsSlot = false;
        }
        // An unsupported fullscreen mode keeps the user value.
        SetRefreshEnv("144");
        ResetFeatureFakes();
        ClearLogs();
        alignas(8) unsigned char systemSettings[0x20] = {};
        alignas(8) unsigned char gameSettings[0x80] = {};
        PutInt(gameSettings, 0x48, 1111);
        PutInt(gameSettings, 0x4c, 222);
        PutInt(gameSettings, 0x54, 75);
        PutByte(gameSettings, 0x58, 1);
        PutPtr(systemSettings, 0x10, gameSettings);
        g_fakeSettingsSlotWords[0] = reinterpret_cast<std::uintptr_t>(systemSettings);
        g_useFakeSettingsSlot = true;
        Ck2seInterface apiIn = MakeInterface();
        Check(load(&apiIn), "refresh fullscreen refusal: Load succeeds");
        using DetourFn = void* (*)(void*, std::uintptr_t, void*, void*);
        const auto detour = reinterpret_cast<DetourFn>(g_capturedGraphicsCtorDetour);
        if (detour != nullptr) {
            int dummySelf = 0;
            const HWND desktop = GetDesktopWindow();
            ClearLogs();
            g_gfxTrampolineCalls = 0;
            g_gfxTrampolineRefreshBefore = 0;
            g_gfxTrampolinePostInitRefresh = -1;
            detour(&dummySelf, reinterpret_cast<std::uintptr_t>(desktop), gameSettings,
                   nullptr);
            Check(g_gfxTrampolineCalls == 1 && g_gfxTrampolineRefreshBefore == 75 &&
                      GetInt(gameSettings, 0x54) == 75 &&
                      HasLog("has no 1111x222@144 Hz display mode") &&
                      HasLog("settings refreshRate stays 75 for fullscreen device creation") &&
                      CountLevelLogs(kLogLevel_Warn) == 1,
                  "refresh fullscreen refusal: a rate the resolution does not list leaves the "
                  "user refreshRate untouched");
        }
        g_useFakeSettingsSlot = false;
        SetRefreshEnv("");
    }

    if (g_fakeVtableMapping != nullptr && g_fakeSdlSetSize != nullptr) {
        WriteFileText(activeConfig,
                      "{\"version\": 1, \"high_dpi\": false, \"resizable_window\": true, "
                      "\"window_rebuild\": true, \"edge_pan_focus\": false}\n");
        {
            ResetFeatureFakes();
            ClearLogs();
            SetFakeFrontendVtable(reinterpret_cast<void*>(&FakeFrontendBuildOp),
                                  reinterpret_cast<void*>(&FakeFrontendTeardownOp));
            Ck2seInterface apiIn = MakeInterface();
            Check(load(&apiIn), "resize path: Load succeeds for the frontend rebuild harness");
            static FakeResizeHarness h;
            SetupFakeResizeHarness(&h, 2560, 1080);
            ResizeTo(h, 2560, 1080);
            Check(!HasLog("window: resized to"),
                  "resize path: the startup size does not trigger a resize");
            ClearLogs();
            ResizeTo(h, 3440, 1080);
            Check(GetInt(h.graphics, 0x1d8) == 3440 && GetInt(h.graphics, 0x1dc) == 1080 &&
                      GetInt(h.graphics, 0x1e0) == 3440 && GetInt(h.graphics, 0x1e4) == 1080 &&
                      GetFloat(h.graphics, 0x1e8) == 1.0f &&
                      GetInt(h.renderer, 0x30) == 3440 && GetInt(h.renderer, 0x34) == 1080 &&
                      (GetInt(h.graphics, 0x638) & 0xffff) == 0x0101,
                  "resize path: the committed layout writes the render/logical/device fields");
            Check(g_teardownCalls == 1 && g_buildCalls == 1 &&
                      g_tooltipFreeCalls == 1 && g_hideCalls == 2 && g_killCalls == 2 &&
                      g_callSequenceCount == 7 && g_callSequence[0] == 0 &&
                      g_callSequence[1] == 1 && g_callSequence[2] == 3 &&
                      g_callSequence[3] == 4 && g_callSequence[4] == 5 &&
                      g_callSequence[5] == 0 && g_callSequence[6] == 1,
                  "resize path: rightClickMenu is hidden/killed, then teardown, build, tooltip "
                  "overlay free and stale menu_settings cleanup run in order");
            Check(g_hiddenElements[0] == h.rightClickMenu + 0x28 &&
                      g_killedWindows[0] == h.rightClickMenu &&
                      GetPtr(h.frontendView, 0x3e8) == nullptr,
                  "resize path: rightClickMenu is hidden/killed and cleared");
            Check(g_killedWindows[1] == h.newMenuSettingsOrphanWindow &&
                      g_hiddenElements[1] == h.newMenuSettingsOrphanWindow + 0x28 &&
                      GetByte(h.newMenuSettingsOrphanWindow, 0x84) == 0x80 &&
                      GetByte(h.newMenuSettingsLiveWindow, 0x84) == 0x00 &&
                      g_killedWindowCount == 2 &&
                      HasLog("window: ui rebuild closed 1 stale menu_settings window(s)"),
                  "resize path: the stale menu_settings window from the build is hidden/killed "
                  "and the live menu_settings window is kept");
            bool controllersZeroed = h.controllers[3] ==
                                     h.newMenuSettingsController + kMenuSettingsControllerSubobject;
            for (int i = 0; i < 8; ++i) {
                if (i != 3 && h.controllers[i] != nullptr) controllersZeroed = false;
            }
            Check(controllersZeroed &&
                      GetPtr(h.frontendView, 0x7a0) == g_fakeNewView &&
                      GetPtr(h.frontendView, 0x1388) == g_fakeNewRoot &&
                      GetPtr(h.frontendView, 0x5a8) == g_fakeNewTooltip &&
                      GetInt(h.frontendView, 0x5c0 + 0xd8) == 3440 &&
                      GetInt(h.frontendView, 0x5c0 + 0xdc) == 1080 &&
                      GetInt(h.definition, 0xd8) == 3440 &&
                      GetInt(h.definition, 0xdc) == 1080 &&
                      GetInt(g_fakeHudDefinition, 0xd8) == 3440 &&
                      GetInt(g_fakeHudDefinition, 0xdc) == 1080 &&
                      GetFloat(h.frontendView, 0x1428) == 0.0f &&
                      GetFloat(h.frontendView, 0x1430) == 0.0f,
                  "resize path: the controller vector and stale window pointers are cleared, "
                  "the window context logical size is updated and the build fields are restored");
            Check(GetInt(g_fakeHudDefinition, 0xd8) == 3440 && GetInt(g_fakeHudDefinition, 0xdc) == 1080,
                  "resize path: the store definition map refreshes fullscreen definitions "
                  "outside the old frontend window tree for a later save load");
            Check(GetInt(h.fontObject, 0x48) == 3440 && GetInt(h.fontObject, 0x4c) == 1080 &&
                      GetInt(h.baseFontObject, 0x48) == 3440 &&
                      GetInt(h.baseFontObject, 0x4c) == 1080 &&
                      GetPtr(h.otherResourceNode, 0) ==
                          reinterpret_cast<void*>(g_mainModuleBase + 0x105AA20) &&
                      HasLog("window: font layout caches refreshed (2) logical 3440x1080"),
                  "resize path: both bitmapfont layout caches take the new logical size and a "
                  "non-font resource node is untouched");
            Check(HasLog("window: resized to 3440x1080 (logical 3440x1080, scale 1.000, dpi 96, "
                         "client 3440x1080)") &&
                      HasLog("window: ui rebuild frontend render 3440x1080 logical 3440x1080 "
                             "scale 1.000 dpi 96 client 3440x1080"),
                  "resize path: the resize and frontend rebuild lines are logged");
            Check(CountLevelLogs(kLogLevel_Warn) == 0 && CountLevelLogs(kLogLevel_Error) == 0,
                  "resize path: a successful frontend rebuild logs no warnings or errors");

            PutPtr(h.frontendView, 0x1388, h.rootWindow);
            ClearLogs();
            ResizeTo(h, 1600, 900);
            Check(GetInt(h.graphics, 0x1d8) == 1600 && GetInt(h.graphics, 0x1dc) == 900 &&
                      g_teardownCalls == 2 && g_buildCalls == 2 &&
                      GetInt(h.frontendView, 0x5c0 + 0xd8) == 1600 &&
                      GetInt(h.frontendView, 0x5c0 + 0xdc) == 900 &&
                      GetInt(h.definition, 0xd8) == 1600 &&
                      GetInt(h.definition, 0xdc) == 900 &&
                      GetInt(g_fakeHudDefinition, 0xd8) == 1600 &&
                      GetInt(g_fakeHudDefinition, 0xdc) == 900 &&
                      g_killedWindowCount == 3 &&
                      g_killedWindows[2] == h.newMenuSettingsOrphanWindow &&
                      HasLog("window: ui rebuild closed 1 stale menu_settings window(s)") &&
                      HasLog("window: ui rebuild frontend render 1600x900 logical 1600x900"),
                  "resize path: a later resize rebuilds the frontend again at the new size and "
                  "closes the new stale menu_settings window");
        }

        {
            // auto_scale: with high_dpi on, the boot constructor derives the
            // effective scale from the game window's monitor DPI and every
            // settled resize re-derives it from the current monitor (same
            // formula: user * dpi/96 * percent/100, clamps and the 1024x720
            // logical floor), with dpi_scale_percent multiplying on top of the
            // OS factor on every path.
            WriteFileText(activeConfig,
                          "{\"version\": 1, \"high_dpi\": true, \"auto_scale\": true, "
                          "\"dpi_scale_percent\": 125, \"resizable_window\": true, "
                          "\"window_rebuild\": true, \"edge_pan_focus\": false}\n");
            ResetFeatureFakes();
            ClearLogs();
            SetFakeFrontendVtable(reinterpret_cast<void*>(&FakeFrontendBuildOp),
                                  reinterpret_cast<void*>(&FakeFrontendTeardownOp));
            g_useFakeSettingsSlot = true;
            Ck2seInterface apiIn = MakeInterface();
            Check(load(&apiIn), "auto_scale: Load succeeds with high_dpi and auto_scale on");
            static FakeResizeHarness h;
            SetupFakeResizeHarness(&h, 2560, 1080);
            alignas(8) unsigned char systemSettings[0x20] = {};
            PutPtr(systemSettings, 0x10, h.settings);
            g_fakeSettingsSlotWords[0] = reinterpret_cast<std::uintptr_t>(systemSettings);
            const HWND desktop = GetDesktopWindow();
            const int hostDpi = QueryTestDpi(desktop);
            const enginefixes::GuiScaleResult bootExpected = enginefixes::ComputeGuiScale(
                1.0f, hostDpi, 125, 1.0f, 3.0f, enginefixes::kMinLogicalWidth,
                enginefixes::kMinLogicalHeight, 3840, 2160);
            using DetourFn = void* (*)(void*, std::uintptr_t, void*, void*);
            const auto detour = reinterpret_cast<DetourFn>(g_capturedGraphicsCtorDetour);
            if (detour != nullptr) {
                int dummySelf = 0;
                g_gfxTrampolineCalls = 0;
                g_gfxTrampolineScale = 0.0f;
                detour(&dummySelf, reinterpret_cast<std::uintptr_t>(desktop), h.settings,
                       nullptr);
                Check(g_gfxTrampolineCalls == 1 &&
                          g_gfxTrampolineScale == bootExpected.scale &&
                          GetFloat(h.settings, 0x70) == 1.0f &&
                          HasLog("dpi: gui_scale user=1.000") && HasLog("percent=125"),
                      "auto_scale: boot derives the effective scale including "
                      "dpi_scale_percent 125 from the window monitor and restores the user "
                      "value");
            }

            // The startup size does not trigger a resize.
            ClearLogs();
            ResizeTo(h, 2560, 1080);
            Check(!HasLog("window: resized to"),
                  "auto_scale: the startup size matching the monitor sample is a no-op");

            // A settled resize re-derives the scale from the current monitor
            // even though the sampled DPI did not change.
            const enginefixes::GuiScaleResult wideExpected = enginefixes::ComputeGuiScale(
                1.0f, hostDpi, 125, 1.0f, 3.0f, enginefixes::kMinLogicalWidth,
                enginefixes::kMinLogicalHeight, 3440, 1385);
            ClearLogs();
            ResizeTo(h, 3440, 1385);
            Check(GetInt(h.graphics, 0x1d8) == 3440 && GetInt(h.graphics, 0x1dc) == 1385 &&
                      GetFloat(h.graphics, 0x1e8) == wideExpected.scale &&
                      GetInt(h.graphics, 0x1e0) ==
                          static_cast<int>(3440.0f / wideExpected.scale) &&
                      GetInt(h.graphics, 0x1e4) ==
                          static_cast<int>(1385.0f / wideExpected.scale),
                  "auto_scale: a resize re-derives the effective scale including "
                  "dpi_scale_percent 125 and the logical size from the monitor DPI");
            Check(HasLog("dpi: gui_scale user=1.000") && HasLog("percent=125") &&
                      HasLog("window: resized to 3440x1385") &&
                      HasLog("window: ui rebuild frontend"),
                  "auto_scale: the resize logs the re-derived percent scale line, resize and "
                  "rebuild");

            const enginefixes::GuiScaleResult backExpected = enginefixes::ComputeGuiScale(
                1.0f, hostDpi, 125, 1.0f, 3.0f, enginefixes::kMinLogicalWidth,
                enginefixes::kMinLogicalHeight, 2560, 1080);
            ClearLogs();
            ResizeTo(h, 2560, 1080);
            Check(GetInt(h.graphics, 0x1d8) == 2560 && GetFloat(h.graphics, 0x1e8) == backExpected.scale &&
                      HasLog("window: resized to 2560x1080"),
                  "auto_scale: resizing back re-derives the scale for that render size again");
            g_useFakeSettingsSlot = false;
            WriteFileText(activeConfig,
                          "{\"version\": 1, \"high_dpi\": false, \"resizable_window\": true, "
                          "\"window_rebuild\": true, \"edge_pan_focus\": false}\n");
        }

        {
            // Stale menu_settings cleanup: pre-existing stale windows from earlier
            // builds are closed together with the fresh one; dying entries, other
            // windows and non-window elements are skipped.
            ResetFeatureFakes();
            ClearLogs();
            SetFakeFrontendVtable(reinterpret_cast<void*>(&FakeFrontendBuildOp),
                                  reinterpret_cast<void*>(&FakeFrontendTeardownOp));
            Ck2seInterface apiIn = MakeInterface();
            Check(load(&apiIn), "menu_settings cleanup: Load succeeds");
            static FakeResizeHarness h;
            SetupFakeResizeHarness(&h, 2560, 1080);
            alignas(8) unsigned char staleMenuSettings[0x900] = {};
            alignas(8) unsigned char dyingMenuSettings[0x900] = {};
            alignas(8) unsigned char otherDefinitionWindow[0x900] = {};
            alignas(8) unsigned char nonWindowElement[0x40] = {};
            SetupFakeMenuSettingsWindow(staleMenuSettings, h.menuSettingsDefinition);
            SetupFakeMenuSettingsWindow(dyingMenuSettings, h.menuSettingsDefinition);
            static_cast<unsigned char*>(dyingMenuSettings)[0x84] = 0x80;
            SetupFakeWindow(otherDefinitionWindow, sizeof(otherDefinitionWindow));
            PutPtr(otherDefinitionWindow, 0x28,
                   reinterpret_cast<void*>(g_mainModuleBase + kWindowElementVtableRva));
            PutPtr(otherDefinitionWindow, 0xc8, h.definition);
            alignas(8) void* registry[16] = {};
            registry[0] = h.menuSettingsWindow + 0x28;
            registry[1] = staleMenuSettings + 0x28;
            registry[2] = dyingMenuSettings + 0x28;
            registry[3] = otherDefinitionWindow + 0x28;
            registry[4] = nonWindowElement;
            registry[5] = nullptr;
            SetStoreRegistry(h.store, registry, 6);
            ResizeTo(h, 2560, 1080);
            ClearLogs();
            ResizeTo(h, 3440, 1080);
            Check(g_teardownCalls == 1 && g_buildCalls == 1 &&
                      HasLog("window: ui rebuild closed 2 stale menu_settings window(s)") &&
                      g_killedWindowCount == 3 &&
                      g_killedWindows[0] == h.rightClickMenu &&
                      g_killedWindows[1] == staleMenuSettings &&
                      g_killedWindows[2] == h.newMenuSettingsOrphanWindow &&
                      GetByte(staleMenuSettings, 0x84) == 0x80 &&
                      GetByte(h.newMenuSettingsOrphanWindow, 0x84) == 0x80 &&
                      GetByte(h.newMenuSettingsLiveWindow, 0x84) == 0x00 &&
                      GetByte(dyingMenuSettings, 0x84) == 0x80 &&
                      GetByte(otherDefinitionWindow, 0x84) == 0x00 &&
                      CountLevelLogs(kLogLevel_Warn) == 0 &&
                      CountLevelLogs(kLogLevel_Error) == 0,
                  "menu_settings cleanup: stale windows from earlier builds are closed, dying "
                  "entries, other windows and non-window elements are skipped");
        }

        {
            ResetFeatureFakes();
            ClearLogs();
            SetFakeFrontendVtable(reinterpret_cast<void*>(&FakeFrontendBuildOp),
                                  reinterpret_cast<void*>(&FakeFrontendTeardownOp));
            Ck2seInterface apiIn = MakeInterface();
            Check(load(&apiIn), "menu_settings cleanup refusal: Load succeeds");
            static FakeResizeHarness h;
            SetupFakeResizeHarness(&h, 2560, 1080);
            ResizeTo(h, 2560, 1080);
            PutPtr(h.store, 0x98, reinterpret_cast<void*>(0x10));
            ClearLogs();
            ResizeTo(h, 3440, 1080);
            Check(GetInt(h.graphics, 0x1d8) == 3440 && g_teardownCalls == 1 &&
                      g_buildCalls == 1 &&
                      HasLog("window: ui rebuild failed at cleanup") &&
                      HasLog("window: ui rebuild failed-cleanup render 3440x1080") &&
                      CountLevelLogs(kLogLevel_Error) == 1,
                  "menu_settings cleanup refusal: an unreadable registry logs the cleanup "
                  "failure and disables further rebuilds");
            ClearLogs();
            ResizeTo(h, 1600, 900);
            Check(GetInt(h.graphics, 0x1d8) == 1600 && g_teardownCalls == 1 &&
                      g_buildCalls == 1 &&
                      HasLog("window: ui rebuild disabled render 1600x900") &&
                      CountLevelLogs(kLogLevel_Error) == 0,
                  "menu_settings cleanup refusal: the disabled rebuild is not retried");
        }

        {
            ResetFeatureFakes();
            ClearLogs();
            SetFakeFrontendVtable(reinterpret_cast<void*>(&FakeFrontendBuildOp),
                                  reinterpret_cast<void*>(&FakeFrontendTeardownOp));
            Ck2seInterface apiIn = MakeInterface();
            Check(load(&apiIn), "menu_settings live refusal: Load succeeds");
            static FakeResizeHarness h;
            SetupFakeResizeHarness(&h, 2560, 1080);
            ResizeTo(h, 2560, 1080);
            g_fakeBuildSkipsMenuSettings = true;
            ClearLogs();
            ResizeTo(h, 3440, 1080);
            Check(GetInt(h.graphics, 0x1d8) == 3440 && g_teardownCalls == 1 &&
                      g_buildCalls == 1 && g_killCalls == 1 &&
                      HasLog("window: ui rebuild failed at cleanup") &&
                      HasLog("window: ui rebuild failed-cleanup render 3440x1080") &&
                      CountLevelLogs(kLogLevel_Error) == 1,
                  "menu_settings live refusal: a missing live menu_settings controller refuses "
                  "the cleanup after the build and disables further rebuilds");
            ClearLogs();
            ResizeTo(h, 1600, 900);
            Check(GetInt(h.graphics, 0x1d8) == 1600 && g_teardownCalls == 1 &&
                      g_buildCalls == 1 &&
                      HasLog("window: ui rebuild disabled render 1600x900") &&
                      CountLevelLogs(kLogLevel_Error) == 0,
                  "menu_settings live refusal: the disabled rebuild is not retried");
        }

        {
            ResetFeatureFakes();
            ClearLogs();
            SetFakeFrontendVtable(reinterpret_cast<void*>(&FakeGraphicsOp),
                                  reinterpret_cast<void*>(&FakeFrontendTeardownOp));
            Ck2seInterface apiIn = MakeInterface();
            Check(load(&apiIn), "resize refusal: Load succeeds with a mismatched pinned vtable");
            static FakeResizeHarness h;
            SetupFakeResizeHarness(&h, 2560, 1080);
            ResizeTo(h, 2560, 1080);
            ClearLogs();
            ResizeTo(h, 3440, 1080);
            Check(GetInt(h.graphics, 0x1d8) == 3440 && g_teardownCalls == 0 &&
                      g_closeAllCalls == 0 && g_buildCalls == 0 && g_hideCalls == 0 &&
                      g_killCalls == 0,
                  "resize refusal: a mismatched vtable disables the rebuild but keeps the "
                  "resize");
            Check(HasLog("window: resized to 3440x1080") &&
                      HasLog("window: ui rebuild refused - frontend vtable mismatch") &&
                      HasLog("window: ui rebuild refused render 3440x1080") &&
                      CountLevelLogs(kLogLevel_Error) == 1 &&
                      CountLevelLogs(kLogLevel_Warn) == 0,
                  "resize refusal: the vtable mismatch is logged once and refused");
            ClearLogs();
            ResizeTo(h, 1600, 900);
            Check(GetInt(h.graphics, 0x1d8) == 1600 && g_teardownCalls == 0 &&
                      g_buildCalls == 0 && HasLog("window: ui rebuild disabled render 1600x900") &&
                      !HasLog("refused - frontend vtable mismatch") &&
                      CountLevelLogs(kLogLevel_Error) == 0,
                  "resize refusal: a disabled rebuild is not retried or re-logged as an error");
        }

        {
            ResetFeatureFakes();
            ClearLogs();
            SetFakeFrontendVtable(reinterpret_cast<void*>(&FakeFrontendBuildOp),
                                  reinterpret_cast<void*>(&FakeFrontendTeardownOp));
            Ck2seInterface apiIn = MakeInterface();
            Check(load(&apiIn), "precondition refusal: Load succeeds for the precondition test");
            static FakeResizeHarness h;
            SetupFakeResizeHarness(&h, 2560, 1080);
            ResizeTo(h, 2560, 1080);
            PutPtr(h.frontendView, 0x5a8, nullptr);
            ClearLogs();
            ResizeTo(h, 3440, 1080);
            Check(GetInt(h.graphics, 0x1d8) == 3440 && g_teardownCalls == 0 &&
                      g_closeAllCalls == 0 && g_buildCalls == 0 && g_hideCalls == 0 &&
                      g_killCalls == 0,
                  "precondition refusal: a null ToolTip refuses the rebuild but keeps the "
                  "resize");
            Check(HasLog("window: ui rebuild refused - frontend precondition mismatch") &&
                      HasLog("window: ui rebuild refused render 3440x1080") &&
                      CountLevelLogs(kLogLevel_Error) == 1,
                  "precondition refusal: the mismatch is logged once and refused");
        }

        {
            ResetFeatureFakes();
            ClearLogs();
            SetFakeFrontendVtable(reinterpret_cast<void*>(&FakeFrontendBuildOp),
                                  reinterpret_cast<void*>(&FakeFrontendTeardownOp));
            Ck2seInterface apiIn = MakeInterface();
            Check(load(&apiIn), "definition map refusal: Load succeeds for the map refusal test");
            FakeResizeHarness& h = *new FakeResizeHarness;
            SetupFakeResizeHarness(&h, 2560, 1080);
            ResizeTo(h, 2560, 1080);
            PutPtr(h.store, 0x58, nullptr);
            ClearLogs();
            ResizeTo(h, 3440, 1080);
            Check(GetInt(h.graphics, 0x1d8) == 3440 && g_teardownCalls == 0 &&
                      g_buildCalls == 0 && g_hideCalls == 0 && g_killCalls == 0 &&
                      GetInt(g_fakeHudDefinition, 0xd8) == 1024 &&
                      GetInt(g_fakeHudDefinition, 0xdc) == 768,
                  "definition map refusal: an unreadable store definition map refuses the "
                  "rebuild and keeps the resize");
            Check(HasLog("window: ui rebuild refused - window definition map is unreadable") &&
                      HasLog("window: ui rebuild refused render 3440x1080") &&
                      CountLevelLogs(kLogLevel_Error) == 1,
                  "definition map refusal: the unreadable map is logged once and refused");
            ClearLogs();
            ResizeTo(h, 1600, 900);
            Check(GetInt(h.graphics, 0x1d8) == 1600 && g_teardownCalls == 0 &&
                      g_buildCalls == 0 &&
                      HasLog("window: ui rebuild disabled render 1600x900") &&
                      !HasLog("window definition map is unreadable") &&
                      CountLevelLogs(kLogLevel_Error) == 0,
                  "definition map refusal: the rebuild is disabled for the session without "
                  "retrying");
            delete &h;
        }

        {
            ResetFeatureFakes();
            ClearLogs();
            SetFakeFrontendVtable(reinterpret_cast<void*>(&FakeFrontendBuildOp),
                                  reinterpret_cast<void*>(&FakeFrontendTeardownOp));
            Ck2seInterface apiIn = MakeInterface();
            Check(load(&apiIn), "deferral: Load succeeds for the pending launch/swap test");
            static FakeResizeHarness h;
            SetupFakeResizeHarness(&h, 2560, 1080);
            ResizeTo(h, 2560, 1080);
            PutByte(h.frontendView, 0x1425, 1);
            ClearLogs();
            ResizeTo(h, 3440, 1080);
            Check(GetInt(h.graphics, 0x1d8) == 3440 && g_teardownCalls == 0 &&
                      g_buildCalls == 0 &&
                      HasLog("window: ui rebuild deferred - pending launch or view swap") &&
                      HasLog("window: ui rebuild deferred render 3440x1080") &&
                      CountLevelLogs(kLogLevel_Error) == 0,
                  "deferral: a pending launch defers the rebuild without disabling it");
            PutByte(h.frontendView, 0x1425, 0);
            PutByte(h.app, 0xe0, 1);
            ClearLogs();
            ResizeTo(h, 2000, 1000);
            Check(GetInt(h.graphics, 0x1d8) == 2000 && g_teardownCalls == 0 &&
                      g_buildCalls == 0 && HasLog("window: ui rebuild deferred render 2000x1000"),
                  "deferral: a pending view swap also defers the rebuild");
            PutByte(h.app, 0xe0, 0);
            ClearLogs();
            ResizeTo(h, 1600, 900);
            Check(g_teardownCalls == 1 && g_buildCalls == 1 &&
                      HasLog("window: ui rebuild frontend render 1600x900 logical 1600x900") &&
                      CountLevelLogs(kLogLevel_Error) == 0,
                  "deferral: the next settled resize with no pending swap rebuilds normally");
        }

        {
            ResetFeatureFakes();
            ClearLogs();
            SetFakeFrontendVtable(reinterpret_cast<void*>(&FakeFrontendBuildOp),
                                  reinterpret_cast<void*>(&FakeFrontendTeardownOp));
            Ck2seInterface apiIn = MakeInterface();
            Check(load(&apiIn), "teardown failure: Load succeeds for the fault test");
            static FakeResizeHarness h;
            SetupFakeResizeHarness(&h, 2560, 1080);
            ResizeTo(h, 2560, 1080);
            g_teardownRaises = true;
            ClearLogs();
            ResizeTo(h, 3440, 1080);
            Check(GetInt(h.graphics, 0x1d8) == 3440 && g_teardownCalls == 1 &&
                      g_buildCalls == 0 && g_tooltipFreeCalls == 0 &&
                      HasLog("window: ui rebuild failed at teardown") &&
                      HasLog("window: ui rebuild failed-teardown render 3440x1080") &&
                      CountLevelLogs(kLogLevel_Error) == 1,
                  "teardown failure: the fault is logged, the build is skipped and the resize "
                  "keeps the committed layout");
            ClearLogs();
            ResizeTo(h, 1600, 900);
            Check(GetInt(h.graphics, 0x1d8) == 1600 && g_teardownCalls == 1 &&
                      g_buildCalls == 0 && HasLog("window: ui rebuild disabled render 1600x900") &&
                      CountLevelLogs(kLogLevel_Error) == 0,
                  "teardown failure: the rebuild is disabled for the session without retrying");
        }

        {
            // Default settle wait (no environment override): a resize right after
            // the frontend appears waits instead of applying.
            _putenv_s("CK2SE_ENGINEFIXES_MENU_SETTLE_MS", "");
            ResetFeatureFakes();
            ClearLogs();
            SetFakeFrontendVtable(reinterpret_cast<void*>(&FakeFrontendBuildOp),
                                  reinterpret_cast<void*>(&FakeFrontendTeardownOp));
            Ck2seInterface apiIn = MakeInterface();
            Check(load(&apiIn), "settle gate: Load succeeds with the default settle wait");
            static FakeResizeHarness h;
            SetupFakeResizeHarness(&h, 2560, 1080);
            ResizeTo(h, 2560, 1080);
            ClearLogs();
            ResizeTo(h, 3440, 1080);
            Check(GetInt(h.graphics, 0x1d8) == 2560 && g_teardownCalls == 0 &&
                      g_closeAllCalls == 0 && g_buildCalls == 0 &&
                      HasLog("window: resize to 3440x1080 waits for the main menu to finish "
                             "opening") &&
                      !HasLog("window: resized to 3440x1080") &&
                      CountLevelLogs(kLogLevel_Warn) == 0 && CountLevelLogs(kLogLevel_Error) == 0,
                  "settle gate: a resize on the just-opened frontend waits without committing "
                  "or rebuilding");
        }

        {
            // A short settle wait can be satisfied: 30 pump frames plus the wait.
            _putenv_s("CK2SE_ENGINEFIXES_MENU_SETTLE_MS", "40");
            ResetFeatureFakes();
            ClearLogs();
            SetFakeFrontendVtable(reinterpret_cast<void*>(&FakeFrontendBuildOp),
                                  reinterpret_cast<void*>(&FakeFrontendTeardownOp));
            Ck2seInterface apiIn = MakeInterface();
            Check(load(&apiIn), "settle gate release: Load succeeds with a short settle wait");
            static FakeResizeHarness h;
            SetupFakeResizeHarness(&h, 2560, 1080);
            ResizeTo(h, 2560, 1080);
            ClearLogs();
            ResizeTo(h, 3440, 1080);
            Check(HasLog("window: resize to 3440x1080 waits for the main menu to finish "
                         "opening") &&
                      GetInt(h.graphics, 0x1d8) == 2560,
                  "settle gate release: the first attempt waits");
            Sleep(60);
            for (int i = 0; i < 30; ++i) RunPumpOnce(h.frontendView);
            RunFrameReadyOnce(h.graphics);
            Check(GetInt(h.graphics, 0x1d8) == 3440 && g_teardownCalls == 1 &&
                      g_buildCalls == 1 && g_tooltipFreeCalls == 1 &&
                      HasLog("window: ui rebuild frontend render 3440x1080 logical 3440x1080"),
                  "settle gate release: once the menu has settled the pending resize applies "
                  "and rebuilds");
            _putenv_s("CK2SE_ENGINEFIXES_MENU_SETTLE_MS", "0");
        }

        {
            ResetFeatureFakes();
            ClearLogs();
            SetFakeFrontendVtable(reinterpret_cast<void*>(&FakeFrontendBuildOp),
                                  reinterpret_cast<void*>(&FakeFrontendTeardownOp));
            Ck2seInterface apiIn = MakeInterface();
            Check(load(&apiIn), "browser deferral: Load succeeds for the browser guard test");
            static FakeResizeHarness h;
            SetupFakeResizeHarness(&h, 2560, 1080);
            ResizeTo(h, 2560, 1080);
            PutPtr(h.mainMenuController, 0x18, h.rttView);
            ClearLogs();
            ResizeTo(h, 3440, 1080);
            Check(GetInt(h.graphics, 0x1d8) == 3440 && g_teardownCalls == 0 &&
                      g_buildCalls == 0 && g_hideCalls == 0 && g_killCalls == 0 &&
                      HasLog("window: main-menu UI rebuild deferred - Steam browser window is "
                             "open; Graphics resized only") &&
                      HasLog("window: ui rebuild browser-deferred render 3440x1080 logical "
                             "3440x1080") &&
                      CountLevelLogs(kLogLevel_Error) == 0,
                  "browser deferral: an open main-menu Steam browser window keeps the resize "
                  "without rebuilding");
            ClearLogs();
            ResizeTo(h, 1600, 900);
            Check(GetInt(h.graphics, 0x1d8) == 1600 && g_teardownCalls == 0 &&
                      g_buildCalls == 0 &&
                      HasLog("window: ui rebuild browser-deferred render 1600x900") &&
                      !HasLog("Steam browser window is open"),
                  "browser deferral: the one-time line is logged once and the resize still "
                  "applies");
            PutPtr(h.mainMenuController, 0x18, nullptr);
            ClearLogs();
            ResizeTo(h, 2560, 1080);
            Check(g_teardownCalls == 1 && g_buildCalls == 1 &&
                      HasLog("window: ui rebuild frontend render 2560x1080"),
                  "browser deferral: with the browser window closed the rebuild runs again");
        }

        {
            WriteFileText(activeConfig,
                          "{\"version\": 1, \"high_dpi\": false, \"resizable_window\": true, "
                          "\"window_rebuild\": true, \"edge_pan_focus\": false}\n");
            ResetFeatureFakes();
            ClearLogs();
            Ck2seInterface apiIn = MakeInterface();
            Check(load(&apiIn), "promo suppression: Load succeeds");
            Check(HasLog("hooked: store window opener (id 22693)") &&
                      HasLog("hooked: extend_browser_window handler (id 13329)") &&
                      HasLog("window: main-menu Steam promo browser (rtt_view) suppression "
                             "armed") &&
                      CountLevelLogs(kLogLevel_Warn) == 0 &&
                      CountLevelLogs(kLogLevel_Error) == 0,
                  "promo suppression: both hooks and the armed line are logged with no "
                  "warnings");
            Check(g_capturedStoreOpenDetour != nullptr &&
                      g_capturedExtendBrowserDetour != nullptr,
                  "promo suppression: the store opener and extend handler detours are captured");
            if (g_capturedStoreOpenDetour != nullptr &&
                g_capturedExtendBrowserDetour != nullptr) {
                using StoreOpenDetourFn = void* (*)(void*, void*, void*);
                const auto openDetour =
                    reinterpret_cast<StoreOpenDetourFn>(g_capturedStoreOpenDetour);
                alignas(8) int storeToken = 0;
                alignas(8) int contextToken = 0;
                std::string promoName("rtt_view");
                ClearLogs();
                g_storeOpenTrampolineCalls = 0;
                void* result = openDetour(&storeToken, &promoName, &contextToken);
                Check(result == nullptr && g_storeOpenTrampolineCalls == 0 &&
                          HasLog("window: main-menu Steam promo browser (rtt_view) suppressed"),
                      "promo suppression: the rtt_view window opener is refused without "
                      "calling the trampoline");
                result = openDetour(&storeToken, &promoName, &contextToken);
                Check(result == nullptr && g_storeOpenTrampolineCalls == 0 &&
                          CountLogContaining("Steam promo browser (rtt_view) suppressed") == 1,
                      "promo suppression: the suppression log line is written once");

                std::string otherName("mainmenu_panel");
                result = openDetour(&storeToken, &otherName, &contextToken);
                Check(result == g_storeOpenTrampolineResult &&
                          g_storeOpenTrampolineCalls == 1 &&
                          g_storeOpenTrampolineStore == &storeToken &&
                          g_storeOpenTrampolineName == &otherName &&
                          g_storeOpenTrampolineContext == &contextToken,
                      "promo suppression: any other window definition calls the opener "
                      "trampoline with the same arguments");

                alignas(8) unsigned char heapName[32] = {};
                char* heapText = new char[16];
                std::memcpy(heapText, "rtt_view", 8);
                heapText[8] = '\0';
                std::memcpy(heapName, &heapText, sizeof(heapText));
                const std::uint64_t nameSize = 8;
                const std::uint64_t nameCapacity = 32;
                std::memcpy(heapName + 16, &nameSize, sizeof(nameSize));
                std::memcpy(heapName + 24, &nameCapacity, sizeof(nameCapacity));
                g_storeOpenTrampolineCalls = 0;
                result = openDetour(&storeToken, heapName, &contextToken);
                Check(result == nullptr && g_storeOpenTrampolineCalls == 0,
                      "promo suppression: a heap-backed rtt_view std::string is refused too");
                delete[] heapText;

                g_storeOpenTrampolineCalls = 0;
                result = openDetour(&storeToken, nullptr, &contextToken);
                Check(result == g_storeOpenTrampolineResult &&
                          g_storeOpenTrampolineCalls == 1,
                      "promo suppression: a null window name calls the trampoline");

                g_storeOpenTrampolineCalls = 0;
                result = openDetour(&storeToken,
                                    reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x10)),
                                    &contextToken);
                Check(result == g_storeOpenTrampolineResult &&
                          g_storeOpenTrampolineCalls == 1,
                      "promo suppression: an unreadable window name calls the trampoline");

                using ExtendDetourFn = void (*)(void*, void*, void*, void*);
                const auto extendDetour =
                    reinterpret_cast<ExtendDetourFn>(g_capturedExtendBrowserDetour);
                alignas(8) unsigned char controller[0x20] = {};
                g_extendBrowserTrampolineCalls = 0;
                extendDetour(controller, nullptr, nullptr, nullptr);
                Check(g_extendBrowserTrampolineCalls == 0,
                      "promo suppression: the extend_browser_window handler is skipped while "
                      "the controller's rtt_view field is null");
                alignas(8) int rttToken = 0;
                PutPtr(controller, 0x18, &rttToken);
                extendDetour(controller, nullptr, nullptr, nullptr);
                Check(g_extendBrowserTrampolineCalls == 1 &&
                          g_extendBrowserTrampolineController == controller,
                      "promo suppression: the extend_browser_window handler calls its "
                      "trampoline when a browser window exists");
                extendDetour(nullptr, nullptr, nullptr, nullptr);
                Check(g_extendBrowserTrampolineCalls == 1,
                      "promo suppression: the extend handler skips a null controller");
            }
        }

        {
            WriteFileText(activeConfig,
                          "{\"version\": 1, \"high_dpi\": false, \"resizable_window\": true, "
                          "\"window_rebuild\": true, \"edge_pan_focus\": false}\n");
            ResetFeatureFakes();
            g_refusedInstallId = kIdStoreWindowOpener;
            ClearLogs();
            Ck2seInterface apiIn = MakeInterface();
            Check(load(&apiIn), "promo suppression: Load succeeds when the store opener hook "
                  "is refused");
            Check(g_installByIdCalls == 7 && g_installedIds.size() == 7 &&
                      g_installedIds[4] == kIdStoreWindowOpener &&
                      g_installedIds[6] == kIdMouseGetter && g_uninstallCalls == 0 &&
                      g_capturedExtendBrowserDetour == nullptr,
                  "promo suppression: a refused store opener hook installs no extend hook");
            Check(CountLevelLogs(kLogLevel_Error) == 1 && HasLog("id 22693") &&
                      HasLog("store window opener") && HasLog("was refused") &&
                      HasLog("defer") && !HasLog("suppression armed"),
                  "promo suppression: a refused store opener hook logs one refusal and "
                  "leaves the vanilla promo browser with the deferral guard");
            Check(HasLog("hooked: event pump") && HasLog("window: armed") &&
                      !HasLog("hooked: store window opener"),
                  "promo suppression: the resize hooks stay installed after a refusal");
        }

        {
            ResetFeatureFakes();
            g_refusedInstallId = kIdExtendBrowserWindow;
            ClearLogs();
            Ck2seInterface apiIn = MakeInterface();
            Check(load(&apiIn), "promo suppression: Load succeeds when the extend handler "
                  "hook is refused");
            Check(g_installByIdCalls == 8 && g_installedIds.size() == 8 &&
                      g_installedIds[5] == kIdExtendBrowserWindow &&
                      g_installedIds[7] == kIdMouseGetter &&
                      g_uninstallCalls == 1 && !HasLog("suppression armed"),
                  "promo suppression: a refused extend handler uninstalls the store opener "
                  "hook");
            Check(CountLevelLogs(kLogLevel_Error) == 1 && HasLog("id 13329") &&
                      HasLog("extend_browser_window handler") && HasLog("was refused") &&
                      HasLog("defer"),
                  "promo suppression: a refused extend handler logs one refusal naming the "
                  "id");
        }

        {
            ResetFeatureFakes();
            g_nullTrampolineId = kIdStoreWindowOpener;
            ClearLogs();
            Ck2seInterface apiIn = MakeInterface();
            Check(load(&apiIn), "promo suppression: Load succeeds when the store opener hook "
                  "has no trampoline");
            Check(g_installByIdCalls == 7 && g_installedIds.size() == 7 &&
                      g_installedIds[4] == kIdStoreWindowOpener &&
                      g_installedIds[6] == kIdMouseGetter && g_uninstallCalls == 1 &&
                      CountLevelLogs(kLogLevel_Error) == 1 && HasLog("id 22693") &&
                      HasLog("no trampoline") && !HasLog("suppression armed"),
                  "promo suppression: a store opener hook without a trampoline is uninstalled "
                  "and refused");
        }

        {
            ResetFeatureFakes();
            g_nullTrampolineId = kIdExtendBrowserWindow;
            ClearLogs();
            Ck2seInterface apiIn = MakeInterface();
            Check(load(&apiIn), "promo suppression: Load succeeds when the extend handler hook "
                  "has no trampoline");
            Check(g_installByIdCalls == 8 && g_installedIds.size() == 8 &&
                      g_installedIds[5] == kIdExtendBrowserWindow &&
                      g_installedIds[7] == kIdMouseGetter && g_uninstallCalls == 2 &&
                      CountLevelLogs(kLogLevel_Error) == 1 && HasLog("id 13329") &&
                      HasLog("no trampoline") && !HasLog("suppression armed"),
                  "promo suppression: an extend handler hook without a trampoline uninstalls "
                  "both suppression hooks");
        }

        {
            ResetFeatureFakes();
            ClearLogs();
            SetFakeFrontendVtable(reinterpret_cast<void*>(&FakeFrontendBuildOp),
                                  reinterpret_cast<void*>(&FakeFrontendTeardownOp));
            Ck2seInterface apiIn = MakeInterface();
            Check(load(&apiIn), "build failure: Load succeeds for the build fault test");
            static FakeResizeHarness h;
            SetupFakeResizeHarness(&h, 2560, 1080);
            ResizeTo(h, 2560, 1080);
            g_buildRaises = true;
            ClearLogs();
            ResizeTo(h, 3440, 1080);
            Check(GetInt(h.graphics, 0x1d8) == 3440 && g_teardownCalls == 1 &&
                      g_buildCalls == 1 && g_tooltipFreeCalls == 0 &&
                      HasLog("window: ui rebuild failed at build") &&
                      HasLog("window: ui rebuild failed-build render 3440x1080") &&
                      CountLevelLogs(kLogLevel_Error) == 1,
                  "build failure: the fault is logged and the rebuild is marked failed");
            ClearLogs();
            ResizeTo(h, 1600, 900);
            Check(GetInt(h.graphics, 0x1d8) == 1600 && g_teardownCalls == 1 &&
                      g_buildCalls == 1 && HasLog("window: ui rebuild disabled render 1600x900") &&
                      CountLevelLogs(kLogLevel_Error) == 0,
                  "build failure: the rebuild is disabled for the session without retrying");
        }

        {
            // window_rebuild=false: the resize applies on a just-opened frontend
            // without the menu settle wait and without rebuilding.
            WriteFileText(activeConfig,
                          "{\"version\": 1, \"high_dpi\": false, \"resizable_window\": true, "
                          "\"window_rebuild\": false, \"edge_pan_focus\": false}\n");
            _putenv_s("CK2SE_ENGINEFIXES_MENU_SETTLE_MS", "");
            ResetFeatureFakes();
            ClearLogs();
            Ck2seInterface apiIn = MakeInterface();
            Check(load(&apiIn), "rebuild off resize: Load succeeds with window_rebuild=false");
            static FakeResizeHarness h;
            SetupFakeResizeHarness(&h, 2560, 1080);
            ResizeTo(h, 2560, 1080);
            ClearLogs();
            ResizeTo(h, 3440, 1080);
            Check(GetInt(h.graphics, 0x1d8) == 3440 && GetInt(h.graphics, 0x1dc) == 1080 &&
                      GetInt(h.graphics, 0x1e0) == 3440 && g_teardownCalls == 0 &&
                      g_buildCalls == 0 && g_hideCalls == 0 && g_killCalls == 0 &&
                      g_tooltipFreeCalls == 0,
                  "rebuild off resize: the resize applies at the new size without rebuilding "
                  "the UI");
            Check(HasLog("window: resized to 3440x1080") &&
                      HasLog("window: ui rebuild off render 3440x1080 logical 3440x1080") &&
                      !HasLog("waits for the main menu") &&
                      CountLevelLogs(kLogLevel_Warn) == 0 && CountLevelLogs(kLogLevel_Error) == 0,
                  "rebuild off resize: the off status is logged and no menu settle wait applies");
            _putenv_s("CK2SE_ENGINEFIXES_MENU_SETTLE_MS", "0");
            WriteFileText(activeConfig,
                          "{\"version\": 1, \"high_dpi\": false, \"resizable_window\": true, "
                          "\"window_rebuild\": true, \"edge_pan_focus\": false}\n");
        }

        {
            // Rebuild ids unresolved (window_rebuild=true): the resize applies
            // without the menu settle wait and reports the disabled rebuild.
            _putenv_s("CK2SE_ENGINEFIXES_MENU_SETTLE_MS", "");
            ResetFeatureFakes();
            g_deniedDataId = kIdFrontendTeardown;
            ClearLogs();
            Ck2seInterface apiIn = MakeInterface();
            Check(load(&apiIn),
                  "rebuild unavailable resize: Load still succeeds with a missing rebuild id");
            static FakeResizeHarness h;
            SetupFakeResizeHarness(&h, 2560, 1080);
            ResizeTo(h, 2560, 1080);
            ClearLogs();
            ResizeTo(h, 3440, 1080);
            Check(GetInt(h.graphics, 0x1d8) == 3440 && GetInt(h.graphics, 0x1dc) == 1080 &&
                      g_teardownCalls == 0 && g_buildCalls == 0,
                  "rebuild unavailable resize: the resize applies without rebuilding");
            Check(HasLog("window: resized to 3440x1080") &&
                      HasLog("window: ui rebuild disabled render 3440x1080 logical 3440x1080") &&
                      !HasLog("waits for the main menu") &&
                      CountLevelLogs(kLogLevel_Error) == 0,
                  "rebuild unavailable resize: the disabled status is logged and no menu "
                  "settle wait applies");
            g_deniedDataId = 0;
            _putenv_s("CK2SE_ENGINEFIXES_MENU_SETTLE_MS", "0");
        }

        {
            // A malformed Graphics resource-node vector refuses the frontend
            // rebuild before the teardown instead of writing through it.
            _putenv_s("CK2SE_ENGINEFIXES_MENU_SETTLE_MS", "0");
            WriteFileText(activeConfig,
                          "{\"version\": 1, \"high_dpi\": false, \"resizable_window\": true, "
                          "\"window_rebuild\": true, \"edge_pan_focus\": false}\n");
            ResetFeatureFakes();
            ClearLogs();
            SetFakeFrontendVtable(reinterpret_cast<void*>(&FakeFrontendBuildOp),
                                  reinterpret_cast<void*>(&FakeFrontendTeardownOp));
            Ck2seInterface apiIn = MakeInterface();
            Check(load(&apiIn), "font cache refusal: Load succeeds for the frontend harness");
            static FakeResizeHarness h;
            SetupFakeResizeHarness(&h, 2560, 1080);
            ResizeTo(h, 2560, 1080);
            PutPtr(h.graphics, 0x628, nullptr);
            ClearLogs();
            ResizeTo(h, 3440, 1080);
            Check(GetInt(h.graphics, 0x1d8) == 3440 && g_teardownCalls == 0 &&
                      g_buildCalls == 0 && GetInt(h.fontObject, 0x48) == 2560 &&
                      HasLog("window: ui rebuild refused - font layout cache is unreadable") &&
                      HasLog("window: ui rebuild refused render 3440x1080") &&
                      CountLevelLogs(kLogLevel_Error) == 1,
                  "font cache refusal: an unreadable font layout cache refuses the frontend "
                  "rebuild before teardown and keeps the resize");
            ClearLogs();
            ResizeTo(h, 3200, 1080);
            Check(GetInt(h.graphics, 0x1d8) == 3200 &&
                      HasLog("window: ui rebuild disabled render 3200x1080") &&
                      CountLevelLogs(kLogLevel_Error) == 0,
                  "font cache refusal: the rebuild stays disabled without retrying");
            _putenv_s("CK2SE_ENGINEFIXES_MENU_SETTLE_MS", "");
        }

        {
            // Fullscreen and borderless settings bytes make the resize path skip
            // the windowed render resize and rebuild entirely.
            WriteFileText(activeConfig,
                          "{\"version\": 1, \"high_dpi\": false, \"resizable_window\": true, "
                          "\"window_rebuild\": true, \"edge_pan_focus\": false}\n");
            ResetFeatureFakes();
            ClearLogs();
            SetFakeFrontendVtable(reinterpret_cast<void*>(&FakeFrontendBuildOp),
                                  reinterpret_cast<void*>(&FakeFrontendTeardownOp));
            Ck2seInterface apiIn = MakeInterface();
            Check(load(&apiIn), "fullscreen/borderless: Load succeeds");
            static FakeResizeHarness h;
            SetupFakeResizeHarness(&h, 2560, 1080);
            ResizeTo(h, 2560, 1080);
            PutByte(h.settings, 0x58, 1);
            ClearLogs();
            ResizeTo(h, 3440, 1080);
            Check(GetInt(h.graphics, 0x1d8) == 2560 && g_teardownCalls == 0 &&
                      g_buildCalls == 0 && !HasLog("window: resized to 3440x1080") &&
                      CountLevelLogs(kLogLevel_Warn) == 0 && CountLevelLogs(kLogLevel_Error) == 0,
                  "fullscreen/borderless: a fullscreen setting leaves the resize and rebuild "
                  "untouched");
            PutByte(h.settings, 0x58, 0);
            PutByte(h.settings, 0x59, 1);
            ClearLogs();
            ResizeTo(h, 3000, 1000);
            Check(GetInt(h.graphics, 0x1d8) == 2560 && g_teardownCalls == 0 &&
                      g_buildCalls == 0 && !HasLog("window: resized to 3000x1000") &&
                      CountLevelLogs(kLogLevel_Warn) == 0 && CountLevelLogs(kLogLevel_Error) == 0,
                  "fullscreen/borderless: a borderless setting leaves the resize and rebuild "
                  "untouched");
        }
    }

    if (g_fakeIdlerVtableMapping != nullptr && g_fakeSdlSetSize != nullptr) {
        const char* inGameConfig =
            "{\"version\": 1, \"high_dpi\": false, \"resizable_window\": true, "
            "\"window_rebuild\": true, \"edge_pan_focus\": false}\n";
        WriteFileText(activeConfig, inGameConfig);

        {
            ResetFeatureFakes();
            ClearLogs();
            Ck2seInterface apiIn = MakeInterface();
            Check(load(&apiIn), "in-game: Load succeeds for the HUD rebuild harness");
            static FakeInGameHarness h;
            SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
            ResizeInGameTo(h, 2560, 1080);
            Check(!HasLog("window: resized to"),
                  "in-game: the startup size does not trigger a resize");
            ClearLogs();
            ResizeInGameTo(h, 3440, 1080);
            RunPumpOnce(h.idler);
            RunPumpOnce(h.idler);
            Check(GetInt(h.graphics, 0x1d8) == 3440 && GetInt(h.graphics, 0x1dc) == 1080 &&
                      GetInt(h.graphics, 0x1e0) == 3440 && GetInt(h.graphics, 0x1e4) == 1080 &&
                      (GetInt(h.graphics, 0x638) & 0xffff) == 0x0101,
                  "in-game: the committed layout writes the render/logical/device fields");
            Check(g_idlerLeaveCalls == 1 && g_idlerEnterCalls == 1 &&
                      g_callSequenceCount == 20 && g_callSequence[0] == 0 &&
                      g_callSequence[1] == 1 && g_callSequence[2] == 0 &&
                      g_callSequence[3] == 1 && g_callSequence[4] == 0 &&
                      g_callSequence[5] == 1 && g_callSequence[6] == 0 &&
                      g_callSequence[7] == 1 && g_callSequence[8] == 0 &&
                      g_callSequence[9] == 1 && g_callSequence[10] == 0 &&
                      g_callSequence[11] == 1 && g_callSequence[12] == 0 &&
                      g_callSequence[13] == 1 && g_callSequence[14] == 0 &&
                      g_callSequence[15] == 1 && g_callSequence[16] == 0 &&
                      g_callSequence[17] == 1 && g_callSequence[18] == 6 &&
                      g_callSequence[19] == 7,
                  "in-game: outliner/config/multi-unit/dragged/diplomacy/war-icon and alert "
                  "windows hide+kill, then idler leave, then idler enter");
            Check(g_hideCalls == 9 && g_killCalls == 9 &&
                      g_killedWindows[4] == h.diploIcons &&
                      g_killedWindows[5] == g_fakeWarIconBox &&
                      g_hiddenElements[5] == g_fakeWarIconBox + 0x28 &&
                      g_killedWindows[6] == g_fakeAlertWindow0 &&
                      g_hiddenElements[6] == g_fakeAlertWindow0 + 0x28 &&
                      g_killedWindows[7] == g_fakeAlertWindow1 &&
                      g_killedWindows[8] == g_fakeAlertWindow2 &&
                      g_lastKilledWindow == g_fakeAlertWindow2 &&
                      GetPtr(h.idler, 0x53c8) == nullptr &&
                      GetInt(g_fakeAlertController, kAlertControllerCountOffset) == 0 &&
                      GetPtr(g_fakeAlertController, kAlertEntryFirstWindow) == nullptr &&
                      GetPtr(g_fakeAlertController,
                             kAlertEntryFirstWindow + kAlertEntryStride) == nullptr &&
                      GetPtr(g_fakeAlertController,
                             kAlertEntryFirstWindow + 2 * kAlertEntryStride) == nullptr,
                  "in-game: the owned windows at idler+0x5400/0x59f8/0x6738, the outliner "
                  "windows and the waricon_box window (idler+0x53c8 controller+0x88) are "
                  "hidden and killed, and the war icon controller field is cleared");
            Check(g_leaveSawMenuBanner == nullptr && g_leaveSawFarObject == nullptr &&
                      GetPtr(h.idler, 0x6620) == h.menuBanner &&
                      GetPtr(h.idler, 0x2600) == h.farObject,
                  "in-game: the menu banner and far object are hidden from leave and restored");
            Check(g_enterSawRoot == nullptr &&
                      g_enterSawControllersEnd == h.controllers &&
                      GetPtr(h.idler, 0x57d0) == h.newMapView &&
                      GetPtr(h.idler, 0x5388) == h.newRootWindow,
                  "in-game: root and controller vector are cleared before enter and the map "
                  "view/root are rebuilt");
            Check(GetInt(h.defMain, 0xd8) == 3440 && GetInt(h.defMain, 0xdc) == 1080 &&
                      GetInt(h.defLaws, 0xd8) == 3440 && GetInt(h.defLaws, 0xdc) == 1080 &&
                      GetInt(h.definition, 0xd8) == 3440 && GetInt(h.definition, 0xdc) == 1080 &&
                      GetInt(h.defOther, 0xd8) == 1280 && GetInt(h.defOther, 0xdc) == 720,
                  "in-game: every fullscreen window definition in the definition map gets the "
                  "new logical size and non-window definitions are untouched");
            Check(GetByte(h.idler, 0x6a48) == 0 && GetByte(h.idler, 0x6a49) == 0 &&
                      GetPtr(h.idler, 0x6a58) == h.extensions &&
                      GetInt(h.idler, 0x57c8) == 0,
                  "in-game: the topbar layout state and extension vector reset to the "
                  "constructor state and the date cache is cleared");
            Check(GetInt(h.fontObject, 0x48) == 3440 && GetInt(h.fontObject, 0x4c) == 1080 &&
                      GetInt(h.baseFontObject, 0x48) == 3440 &&
                      GetInt(h.baseFontObject, 0x4c) == 1080 &&
                      HasLog("window: font layout caches refreshed (2) logical 3440x1080"),
                  "in-game: both bitmapfont layout caches take the new logical size");
            Check(HasLog("window: resized to 3440x1080 (logical 3440x1080, scale 1.000, dpi 96, "
                         "client 3440x1080)") &&
                      HasLog("window: in-game HUD rebuilt at the new logical size") &&
                      HasLog("window: ui rebuild in-game render 3440x1080 logical 3440x1080 "
                             "scale 1.000 dpi 96 client 3440x1080") &&
                      CountLevelLogs(kLogLevel_Warn) == 0 &&
                      CountLevelLogs(kLogLevel_Error) == 0,
                  "in-game: the resize and in-game rebuild lines are logged with no warnings");
        }

        {
            ResetFeatureFakes();
            ClearLogs();
            Ck2seInterface apiIn = MakeInterface();
            Check(load(&apiIn), "in-game gates: Load succeeds");
            static FakeInGameHarness h;
            SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
            ResizeInGameTo(h, 2560, 1080);
            PutByte(h.idler, 0x328, 1);
            ClearLogs();
            ResizeInGameTo(h, 3440, 1080);
            Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                      g_idlerEnterCalls == 0 &&
                      HasLog("window: in-game HUD rebuild deferred - multiplayer session") &&
                      HasLog("window: ui rebuild in-game-deferred render 3440x1080"),
                  "in-game gate: the multiplayer byte defers the rebuild and keeps the resize");
            PutByte(h.idler, 0x328, 0);
            PutInt(h.idler, 0x16c8, 1);
            ClearLogs();
            ResizeInGameTo(h, 3200, 1080);
            Check(GetInt(h.graphics, 0x1d8) == 3200 && g_idlerLeaveCalls == 0 &&
                      g_idlerEnterCalls == 0 &&
                      HasLog("window: in-game HUD rebuild deferred - event window or dialog is "
                             "open") &&
                      HasLog("window: ui rebuild deferred render 3200x1080"),
                  "in-game gate: an open event window defers the rebuild");
            PutInt(h.idler, 0x16c8, 0);
            PutPtr(h.idler, 0x6728, h.successionView);
            PutPtr(h.successionView, 0,
                   reinterpret_cast<void*>(g_mainModuleBase + 0x108D470));
            PutPtr(h.successionView, 0x138, h.successionWindow);
            PutByte(h.successionWindow, 0x28 + 0x5d, 0x04);
            PutPtr(h.idler, 0x6620, h.menuBanner);
            PutPtr(h.idler, 0x2600, h.farObject);
            PutPtr(h.idler, 0x6748, h.outlinerController);
            PutPtr(h.idler, 0x5400, h.multiUnit);
            PutPtr(h.idler, 0x59f8, h.dragged);
            PutPtr(h.idler, 0x6738, h.diploIcons);
            PutPtr(h.idler, 0x57d0, h.mapView);
            PutPtr(h.idler, 0x5388, h.rootWindow);
            ClearLogs();
            ResizeInGameTo(h, 3440, 1080);
            Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                      HasLog("window: ui rebuild deferred render 3440x1080"),
                  "in-game gate: a visible succession dialog defers the rebuild");
            PutByte(h.successionWindow, 0x28 + 0x5d, 0x00);
            ClearLogs();
            ResizeInGameTo(h, 3200, 1080);
            Check(g_idlerLeaveCalls == 1 && g_idlerEnterCalls == 1 &&
                      HasLog("window: in-game HUD rebuilt at the new logical size") &&
                      CountLevelLogs(kLogLevel_Error) == 0,
                  "in-game gate: the next resize with the dialog hidden rebuilds normally");
        }

        {
            ResetFeatureFakes();
            ClearLogs();
            Ck2seInterface apiIn = MakeInterface();
            Check(load(&apiIn), "in-game refusal: Load succeeds for the unreadable gate test");
            static FakeInGameHarness h;
            SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
            ResizeInGameTo(h, 2560, 1080);
            PutPtr(h.idler, 0x6728, reinterpret_cast<void*>(0x10));
            ClearLogs();
            ResizeInGameTo(h, 3440, 1080);
            Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                      HasLog("window: in-game HUD rebuild refused - succession dialog state is "
                             "unreadable") &&
                      HasLog("window: ui rebuild refused render 3440x1080") &&
                      CountLevelLogs(kLogLevel_Error) == 1,
                  "in-game refusal: an unreadable succession dialog state refuses without a "
                  "fault and keeps the resize");
            ClearLogs();
            ResizeInGameTo(h, 3200, 1080);
            Check(GetInt(h.graphics, 0x1d8) == 3200 &&
                      HasLog("window: ui rebuild disabled render 3200x1080") &&
                      CountLevelLogs(kLogLevel_Error) == 0,
                  "in-game refusal: the rebuild stays disabled without retrying");
        }

        {
            // Unreadable font cache vector refuses the HUD rebuild before leave.
            ResetFeatureFakes();
            ClearLogs();
            Ck2seInterface apiIn = MakeInterface();
            Check(load(&apiIn), "in-game font refusal: Load succeeds");
            static FakeInGameHarness h;
            SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
            ResizeInGameTo(h, 2560, 1080);
            h.graphicsVector[0] = reinterpret_cast<void*>(0x10);
            ClearLogs();
            ResizeInGameTo(h, 3440, 1080);
            Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                      g_idlerEnterCalls == 0 && GetInt(h.fontObject, 0x48) == 2560 &&
                      HasLog("window: in-game HUD rebuild refused - font layout cache is "
                             "unreadable") &&
                      HasLog("window: ui rebuild refused render 3440x1080") &&
                      CountLevelLogs(kLogLevel_Error) == 1,
                  "in-game font refusal: an unreadable font layout cache refuses the HUD "
                  "rebuild before leave and keeps the resize");
            ClearLogs();
            ResizeInGameTo(h, 3200, 1080);
            Check(GetInt(h.graphics, 0x1d8) == 3200 &&
                      HasLog("window: ui rebuild disabled render 3200x1080") &&
                      CountLevelLogs(kLogLevel_Error) == 0,
                  "in-game font refusal: the rebuild stays disabled without retrying");
        }

        {
            ResetFeatureFakes();
            ClearLogs();
            Ck2seInterface apiIn = MakeInterface();
            Check(load(&apiIn), "in-game vtable refusal: Load succeeds");
            static FakeInGameHarness h;
            SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
            ResizeInGameTo(h, 2560, 1080);
            WritePointerAt(g_mainModuleBase + 0x105AA20 + 0x28,
                           reinterpret_cast<void*>(&FakeGraphicsOp));
            ClearLogs();
            ResizeInGameTo(h, 3440, 1080);
            Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                      HasLog("window: in-game HUD rebuild refused - idler vtable mismatch") &&
                      CountLevelLogs(kLogLevel_Error) == 1,
                  "in-game refusal: an idler vtable mismatch refuses the rebuild");
            WritePointerAt(g_mainModuleBase + 0x105AA20 + 0x28,
                           reinterpret_cast<void*>(g_mainModuleBase + 0x667DD0));
        }

        {
            ResetFeatureFakes();
            ClearLogs();
            Ck2seInterface apiIn = MakeInterface();
            Check(load(&apiIn), "in-game refusal: Load succeeds for the layout map tests");
            static FakeInGameHarness h;
            SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
            ResizeInGameTo(h, 2560, 1080);
            PutPtr(h.rootWindow, 0xc8, h.defOther);
            ClearLogs();
            ResizeInGameTo(h, 3440, 1080);
            Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                      HasLog("window: in-game HUD rebuild refused - window definition layout "
                             "mismatch") &&
                      CountLevelLogs(kLogLevel_Error) == 1,
                  "in-game refusal: a root window whose definition is not the pinned window "
                  "definition class refuses the rebuild");
        }

        {
            ResetFeatureFakes();
            ClearLogs();
            Ck2seInterface apiIn = MakeInterface();
            Check(load(&apiIn), "in-game refusal: Load succeeds for the definition map test");
            static FakeInGameHarness h;
            SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
            ResizeInGameTo(h, 2560, 1080);
            PutPtr(h.store, 0x58, nullptr);
            ClearLogs();
            ResizeInGameTo(h, 3440, 1080);
            Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 0 &&
                      HasLog("window: in-game HUD rebuild refused - window definition map is "
                             "unreadable") &&
                      CountLevelLogs(kLogLevel_Error) == 1,
                  "in-game refusal: a missing definition map refuses the rebuild");
        }

        RunWarIconCleanupTests(load);
        RunAlertCleanupTests(load);
        RunMapIconCleanupTests(load);
        RunFlankDesignerCleanupTests(load);
        RunRightClickMenuCleanupTests(load);
        RunBrowserWindowCleanupTests(load);
        RunGotoBoxCleanupTests(load);
        RunLedgerCleanupTests(load);
        RunUnitPanelReorgCleanupTests(load);
        RunMenuSettingsCleanupTests(load);
        RunOldGenerationWindowCleanupTests(load);

        {
            ResetFeatureFakes();
            ClearLogs();
            Ck2seInterface apiIn = MakeInterface();
            Check(load(&apiIn), "in-game fault: Load succeeds for the leave fault test");
            static FakeInGameHarness h;
            SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
            ResizeInGameTo(h, 2560, 1080);
            g_idlerLeaveRaises = true;
            ClearLogs();
            ResizeInGameTo(h, 3440, 1080);
            Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 1 &&
                      g_idlerEnterCalls == 0 &&
                      HasLog("window: in-game HUD rebuild failed at leave (fault 0xC0000005 at "
                             "+0x") &&
                      HasLog("window: ui rebuild failed-teardown render 3440x1080") &&
                      CountLevelLogs(kLogLevel_Error) == 1,
                  "in-game fault: a leave fault is logged, enter is skipped and the resize "
                  "keeps the committed layout");
            ClearLogs();
            ResizeInGameTo(h, 3200, 1080);
            Check(GetInt(h.graphics, 0x1d8) == 3200 && g_idlerLeaveCalls == 1 &&
                      g_idlerEnterCalls == 0 &&
                      HasLog("window: ui rebuild disabled render 3200x1080") &&
                      CountLevelLogs(kLogLevel_Error) == 0,
                  "in-game fault: the rebuild is disabled for the session without retrying");
        }

        {
            ResetFeatureFakes();
            ClearLogs();
            Ck2seInterface apiIn = MakeInterface();
            Check(load(&apiIn), "in-game fault: Load succeeds for the enter fault test");
            static FakeInGameHarness h;
            SetupFakeInGameHarness(&h, 2560, 1080, 2560, 1080);
            ResizeInGameTo(h, 2560, 1080);
            g_idlerEnterRaises = true;
            ClearLogs();
            ResizeInGameTo(h, 3440, 1080);
            Check(GetInt(h.graphics, 0x1d8) == 3440 && g_idlerLeaveCalls == 1 &&
                      g_idlerEnterCalls == 1 &&
                      HasLog("window: in-game HUD rebuild failed at enter (fault 0xC0000005 at "
                             "+0x") &&
                      HasLog("window: ui rebuild failed-build render 3440x1080") &&
                      CountLevelLogs(kLogLevel_Error) == 1,
                  "in-game fault: an enter fault is logged and the rebuild is marked failed");
            ClearLogs();
            ResizeInGameTo(h, 3200, 1080);
            Check(GetInt(h.graphics, 0x1d8) == 3200 && g_idlerEnterCalls == 1 &&
                      HasLog("window: ui rebuild disabled render 3200x1080") &&
                      CountLevelLogs(kLogLevel_Error) == 0,
                  "in-game fault: the rebuild is disabled after an enter fault without "
                  "retrying");
        }

        {
            // auto_refresh_rate runtime: every settled resize/monitor change
            // re-reads the window monitor rate (test override) and updates
            // settings+0x54; the same rate is a no-op and a refusal keeps it.
            WriteFileText(activeConfig,
                          "{\"version\": 1, \"high_dpi\": true, \"auto_scale\": true, "
                          "\"auto_refresh_rate\": true, \"dpi_scale_percent\": 100, "
                          "\"resizable_window\": true, \"window_rebuild\": true, "
                          "\"edge_pan_focus\": false}\n");
            ResetFeatureFakes();
            ClearLogs();
            SetFakeFrontendVtable(reinterpret_cast<void*>(&FakeFrontendBuildOp),
                                  reinterpret_cast<void*>(&FakeFrontendTeardownOp));
            g_useFakeSettingsSlot = true;
            Ck2seInterface apiIn = MakeInterface();
            Check(load(&apiIn), "refresh runtime: Load succeeds");
            static FakeResizeHarness h;
            SetupFakeResizeHarness(&h, 2560, 1080);
            PutInt(h.settings, 0x54, 0);
            alignas(8) unsigned char systemSettings[0x20] = {};
            PutPtr(systemSettings, 0x10, h.settings);
            g_fakeSettingsSlotWords[0] = reinterpret_cast<std::uintptr_t>(systemSettings);
            SetRefreshEnv("165");
            const HWND desktop = GetDesktopWindow();
            using DetourFn = void* (*)(void*, std::uintptr_t, void*, void*);
            const auto detour = reinterpret_cast<DetourFn>(g_capturedGraphicsCtorDetour);
            if (detour != nullptr) {
                int dummySelf = 0;
                g_gfxTrampolineCalls = 0;
                g_gfxTrampolineRefreshBefore = 0;
                g_gfxTrampolinePostInitRefresh = 0;
                detour(&dummySelf, reinterpret_cast<std::uintptr_t>(desktop), h.settings,
                       nullptr);
                g_gfxTrampolinePostInitRefresh = -1;
                Check(GetInt(h.settings, 0x54) == 165 &&
                          HasLog("settings refreshRate 0 -> 165 (windowed, boot)"),
                      "refresh runtime: boot applies the override rate");
                ResizeTo(h, 2560, 1080);

                SetRefreshEnv("60");
                ClearLogs();
                ResizeTo(h, 3440, 1385);
                Check(GetInt(h.settings, 0x54) == 60 && HasLog("refresh: monitor") &&
                          HasLog("detected 60 Hz (60/1, override)") &&
                          HasLog("settings refreshRate 165 -> 60 (windowed, display mode "
                                 "change)"),
                      "refresh runtime: a settled resize/display-mode change updates settings "
                      "refreshRate to the new monitor rate");

                SetRefreshEnv("75");
                ClearLogs();
                ResizeTo(h, 3200, 1080);
                Check(GetInt(h.settings, 0x54) == 75 &&
                          HasLog("settings refreshRate 60 -> 75 (windowed, display mode "
                                 "change)"),
                      "refresh runtime: a later rate change is applied again");

                ClearLogs();
                ResizeTo(h, 3000, 1080);
                Check(GetInt(h.settings, 0x54) == 75 && !HasLog("refresh: monitor"),
                      "refresh runtime: the same monitor rate is a no-op without a log");

                SetRefreshEnv("-1");
                ClearLogs();
                ResizeTo(h, 2800, 1080);
                Check(GetInt(h.settings, 0x54) == 75 &&
                          HasLog("refresh: could not read the refresh rate of monitor") &&
                          HasLog("settings refreshRate stays 75") &&
                          CountLevelLogs(kLogLevel_Warn) == 1,
                      "refresh runtime: an unreadable rate is refused and keeps the previous "
                      "value");
            }
            g_useFakeSettingsSlot = false;
            SetRefreshEnv("");
        }

    RefreshFullscreenPollTests(load, activeConfig);

    }

    fs::remove_all(root, ec);
    std::printf("%d check(s), %d failure(s)\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
