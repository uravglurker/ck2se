#include "ck2se_plugin_api.h"
#include "enginefixes_config.h"
#include "enginefixes_dpi.h"
#include "enginefixes_window.h"

#include <windows.h>

#include <atomic>
#include <cstdint>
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

// High-DPI mode: process per-monitor awareness is set in Load while the game is
// still suspended, and the Graphics constructor hook injects an automatic
// gui_scale for the display DPI without persisting it.
constexpr std::uint64_t kIdGraphicsCtor = 22291ull;    // Graphics constructor
constexpr std::uint64_t kIdSystemSettings = 202274ull;  // system settings pointer slot

constexpr std::size_t kSystemSettingsGraphicsSettings = 0x10;
constexpr std::size_t kSettingsWidth = 0x48;
constexpr std::size_t kSettingsHeight = 0x4c;
constexpr std::size_t kSettingsGuiScale = 0x70;
constexpr std::size_t kSettingsGuiScaleMin = 0x74;
constexpr std::size_t kSettingsGuiScaleMax = 0x78;
constexpr std::size_t kSettingsGuiScaleFontThreshold = 0x7c;

using GraphicsCtorFn = void* (*)(void*, std::uintptr_t, void*, void*);
using GetDpiForWindowFn = UINT(WINAPI*)(HWND);
using MonitorFromPointFn = HMONITOR(WINAPI*)(POINT, DWORD);
using GetDpiForMonitorFn = HRESULT(WINAPI*)(HMONITOR, int, UINT*, UINT*);

std::uintptr_t g_systemSettingsSlot = 0;
ck2se::HookHandle g_gfxCtorHook{};
GraphicsCtorFn g_gfxCtorOriginal = nullptr;
GetDpiForWindowFn g_getDpiForWindow = nullptr;
MonitorFromPointFn g_monitorFromPoint = nullptr;
GetDpiForMonitorFn g_getDpiForMonitor = nullptr;
std::atomic<int> g_dpiScalePercent{enginefixes::kDpiScalePercentDefault};

// Resizable windowed window (stretch mode): the game keeps its startup backbuffer
// and layout, the pump samples the SDL client size and the mouse getter remaps the
// cursor from client pixels into render pixels.
constexpr std::uint64_t kIdEventPump = 24172ull;    // per-frame SDL event pump
constexpr std::uint64_t kIdMouseGetter = 23031ull;  // cursor in client pixels
constexpr std::uint64_t kIdSdlWindow = 202273ull;   // global SDL_Window* slot
constexpr std::uint64_t kIdGraphics = 202272ull;    // global Graphics* slot

constexpr std::size_t kGraphicsRenderWidth = 0x1d8;
constexpr std::size_t kGraphicsRenderHeight = 0x1dc;

using PumpFn = unsigned long long (*)(void*, void*, void*);
using MouseGetterFn = int* (*)(int*);
using SdlGetWindowSizeFn = void (*)(void*, int*, int*);

std::uintptr_t g_sdlWindowSlot = 0;
std::uintptr_t g_graphicsSlot = 0;
SdlGetWindowSizeFn g_getWindowSize = nullptr;
bool g_sdlResolveFailed = false;

ck2se::HookHandle g_pumpHook{};
ck2se::HookHandle g_mouseHook{};
PumpFn g_pumpOriginal = nullptr;
MouseGetterFn g_mouseOriginal = nullptr;

enginefixes::ResizeTracker g_resizeTracker;
std::atomic<int> g_clientWidth{0};
std::atomic<int> g_clientHeight{0};

void* ReadSlotPointer(std::uintptr_t slot) {
    if (slot == 0) return nullptr;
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

void ResolveDpiQueryApis() {
    HMODULE user32 = GetModuleHandleA("user32.dll");
    if (user32 == nullptr) user32 = LoadLibraryA("user32.dll");
    if (user32 != nullptr) {
        g_getDpiForWindow = reinterpret_cast<GetDpiForWindowFn>(
            GetProcAddress(user32, "GetDpiForWindow"));
        g_monitorFromPoint = reinterpret_cast<MonitorFromPointFn>(
            GetProcAddress(user32, "MonitorFromPoint"));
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

// The engine carries the HWND as a 32-bit value; the window's DPI is preferred,
// then the primary monitor, then 96. Every call is SEH-guarded because the
// handle value is engine-owned and cannot be validated beforehand.
DpiQueryResult QueryWindowDpi(std::uintptr_t hwndLike) {
    DpiQueryResult out;
    const std::uint32_t low = static_cast<std::uint32_t>(hwndLike);
    out.hwndTruncated = static_cast<std::uintptr_t>(low) != hwndLike;
    const HWND hwnd = reinterpret_cast<HWND>(static_cast<std::uintptr_t>(low));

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
    if (g_monitorFromPoint != nullptr && g_getDpiForMonitor != nullptr) {
        UINT dpiX = 0;
        UINT dpiY = 0;
        __try {
            const POINT origin{0, 0};
            const HMONITOR monitor = g_monitorFromPoint(origin, MONITOR_DEFAULTTOPRIMARY);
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

void* GraphicsCtorDetour(void* self, std::uintptr_t hwndLike, void* settings, void* param4) {
    const GraphicsCtorFn original = g_gfxCtorOriginal;
    if (original == nullptr) return nullptr;

    // The constructor also runs for the launcher's stack-local settings; only the
    // game's global GraphicsSettings gets the DPI-derived scale.
    void* gameSettings = ReadGameGraphicsSettings();
    if (settings == nullptr || gameSettings == nullptr || settings != gameSettings) {
        return original(self, hwndLike, settings, param4);
    }

    GraphicsSettingsSnapshot snapshot{};
    if (!ReadGraphicsSettings(settings, &snapshot)) {
        return original(self, hwndLike, settings, param4);
    }

    const DpiQueryResult query = QueryWindowDpi(hwndLike);
    const int percent = g_dpiScalePercent.load(std::memory_order_relaxed);
    const enginefixes::GuiScaleResult result = enginefixes::ComputeGuiScale(
        snapshot.user, query.dpi, percent, snapshot.minScale, snapshot.maxScale,
        enginefixes::kMinLogicalWidth, enginefixes::kMinLogicalHeight, snapshot.renderWidth,
        snapshot.renderHeight);
    if (!WriteGuiScale(settings, result.scale)) {
        return original(self, hwndLike, settings, param4);
    }

    void* created = original(self, hwndLike, settings, param4);
    // Restore the user value so the in-game slider and settings.txt keep it and
    // the DPI scale does not compound on the next start.
    if (!WriteGuiScale(settings, snapshot.user)) {
        enginefixes::Log(kLogLevel_Warn,
                         "dpi: could not restore the user gui_scale after Graphics construction");
    }
    LogGuiScaleApplied(result, snapshot, hwndLike, query);
    return created;
}

void ResetHighDpiState() {
    g_systemSettingsSlot = 0;
    g_gfxCtorHook = ck2se::HookHandle{};
    g_gfxCtorOriginal = nullptr;
    g_getDpiForWindow = nullptr;
    g_monitorFromPoint = nullptr;
    g_getDpiForMonitor = nullptr;
    g_dpiScalePercent.store(enginefixes::kDpiScalePercentDefault, std::memory_order_relaxed);
}

void ApplyProcessDpiAwareness() {
    enginefixes::DpiAwarenessApi api{};
    HMODULE user32 = GetModuleHandleA("user32.dll");
    if (user32 == nullptr) user32 = LoadLibraryA("user32.dll");
    if (user32 != nullptr) {
        api.isProcessDpiAware = reinterpret_cast<bool (*)()>(
            GetProcAddress(user32, "IsProcessDPIAware"));
        api.setProcessDpiAwarenessContext = reinterpret_cast<bool (*)(std::intptr_t)>(
            GetProcAddress(user32, "SetProcessDpiAwarenessContext"));
        api.setProcessDPIAware =
            reinterpret_cast<bool (*)()>(GetProcAddress(user32, "SetProcessDPIAware"));
    }
    HMODULE shcore = GetModuleHandleA("shcore.dll");
    if (shcore == nullptr) shcore = LoadLibraryA("shcore.dll");
    if (shcore != nullptr) {
        api.setProcessDpiAwareness =
            reinterpret_cast<long (*)(int)>(GetProcAddress(shcore, "SetProcessDpiAwareness"));
    }
    api.getLastError = &GetLastError;

    const enginefixes::DpiAwarenessResult result = enginefixes::ApplyDpiAwareness(api);
    char contextDetail[48];
    if (result.triedContext) {
        std::snprintf(contextDetail, sizeof(contextDetail), "failed win32 %lu",
                      result.contextError);
    } else {
        std::snprintf(contextDetail, sizeof(contextDetail), "unavailable");
    }
    char monitorDetail[48];
    if (result.triedMonitor) {
        std::snprintf(monitorDetail, sizeof(monitorDetail), "failed hr 0x%08lX",
                      static_cast<unsigned long>(result.monitorResult));
    } else {
        std::snprintf(monitorDetail, sizeof(monitorDetail), "unavailable");
    }
    char systemDetail[48];
    if (result.triedSystem) {
        std::snprintf(systemDetail, sizeof(systemDetail), "failed win32 %lu",
                      result.systemError);
    } else {
        std::snprintf(systemDetail, sizeof(systemDetail), "unavailable");
    }

    switch (result.outcome) {
        case enginefixes::DpiAwarenessOutcome::AlreadyAware:
            enginefixes::Log(kLogLevel_Info,
                             "dpi: process is already DPI aware - no awareness call made");
            break;
        case enginefixes::DpiAwarenessOutcome::PerMonitorV2:
            enginefixes::Log(kLogLevel_Info,
                             "dpi: per-monitor v2 awareness ok via "
                             "SetProcessDpiAwarenessContext(PER_MONITOR_AWARE_V2)");
            break;
        case enginefixes::DpiAwarenessOutcome::PerMonitor:
            enginefixes::Log(kLogLevel_Info,
                             "dpi: SetProcessDpiAwarenessContext(PER_MONITOR_AWARE_V2) %s - "
                             "per-monitor awareness ok via SetProcessDpiAwareness",
                             contextDetail);
            break;
        case enginefixes::DpiAwarenessOutcome::System:
            enginefixes::Log(kLogLevel_Info,
                             "dpi: SetProcessDpiAwarenessContext(PER_MONITOR_AWARE_V2) %s and "
                             "SetProcessDpiAwareness(PER_MONITOR_DPI_AWARE) %s - system "
                             "awareness ok via SetProcessDPIAware",
                             contextDetail, monitorDetail);
            break;
        case enginefixes::DpiAwarenessOutcome::Failed:
        default:
            enginefixes::Log(kLogLevel_Warn,
                             "dpi: no awareness call succeeded (SetProcessDpiAwarenessContext "
                             "%s, SetProcessDpiAwareness %s, SetProcessDPIAware %s) - "
                             "continuing without a change",
                             contextDetail, monitorDetail, systemDetail);
            break;
    }
}

void InstallHighDpiScaleHook(const Ck2seTrampolineInterface* trampoline,
                             const Ck2seAddressLibraryInterface* addressLibrary,
                             int dpiScalePercent) {
    ResetHighDpiState();
    const PluginHandle handle = g_handle.load(std::memory_order_relaxed);

    g_systemSettingsSlot = addressLibrary->LookupByID(kIdSystemSettings);
    if (g_systemSettingsSlot == 0) {
        enginefixes::Log(kLogLevel_Error,
                         "dpi: CK2AL data id %llu (system_settings) is missing - high-DPI "
                         "gui_scale stays inert",
                         static_cast<unsigned long long>(kIdSystemSettings));
        return;
    }
    ResolveDpiQueryApis();

    if (!trampoline->InstallByID(handle, kIdGraphicsCtor,
                                 reinterpret_cast<void*>(&GraphicsCtorDetour),
                                 &g_gfxCtorHook)) {
        enginefixes::Log(kLogLevel_Error,
                         "dpi: graphics constructor hook (id %llu) was refused - high-DPI "
                         "gui_scale stays inert",
                         static_cast<unsigned long long>(kIdGraphicsCtor));
        return;
    }
    g_gfxCtorOriginal = ck2se::hook_original<GraphicsCtorFn>(g_gfxCtorHook);
    if (g_gfxCtorOriginal == nullptr) {
        if (trampoline->Uninstall != nullptr) trampoline->Uninstall(handle, &g_gfxCtorHook);
        g_gfxCtorHook = ck2se::HookHandle{};
        enginefixes::Log(kLogLevel_Error,
                         "dpi: graphics constructor hook (id %llu) has no trampoline - "
                         "high-DPI gui_scale stays inert",
                         static_cast<unsigned long long>(kIdGraphicsCtor));
        return;
    }
    g_dpiScalePercent.store(dpiScalePercent, std::memory_order_relaxed);
    enginefixes::Log(kLogLevel_Info,
                     "hooked: graphics constructor (id %llu) at %p, trampoline %p",
                     static_cast<unsigned long long>(kIdGraphicsCtor), g_gfxCtorHook.target,
                     g_gfxCtorHook.trampoline);
    enginefixes::Log(kLogLevel_Info,
                     "dpi: armed - gui_scale = clamp(user * dpi/96 * percent/100, min, max) "
                     "with a %dx%d logical floor (dpi_scale_percent=%d, "
                     "GetDpiForWindow=%s, GetDpiForMonitor=%s)",
                     enginefixes::kMinLogicalWidth, enginefixes::kMinLogicalHeight,
                     dpiScalePercent, g_getDpiForWindow != nullptr ? "yes" : "no",
                     g_getDpiForMonitor != nullptr ? "yes" : "no");
}

bool ReadGraphicsRenderSize(int* width, int* height) {
    void* graphics = ReadSlotPointer(g_graphicsSlot);
    if (graphics == nullptr) return false;
    __try {
        const auto* bytes = static_cast<const unsigned char*>(graphics);
        *width = *reinterpret_cast<const int*>(bytes + kGraphicsRenderWidth);
        *height = *reinterpret_cast<const int*>(bytes + kGraphicsRenderHeight);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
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

void SampleClientSize() {
    if (g_getWindowSize == nullptr && !g_sdlResolveFailed) ResolveSdlGetWindowSize();
    if (g_getWindowSize == nullptr) return;

    void* window = ReadSlotPointer(g_sdlWindowSlot);
    if (window == nullptr) return;

    int width = 0;
    int height = 0;
    __try {
        g_getWindowSize(window, &width, &height);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return;
    }
    if (width <= 0 || height <= 0) return;

    g_clientWidth.store(width, std::memory_order_relaxed);
    g_clientHeight.store(height, std::memory_order_relaxed);
    if (!g_resizeTracker.Update(width, height)) return;

    int renderWidth = 0;
    int renderHeight = 0;
    if (ReadGraphicsRenderSize(&renderWidth, &renderHeight)) {
        enginefixes::Log(kLogLevel_Info,
                         "window: client %dx%d, render %dx%d (stretched to the window)", width,
                         height, renderWidth, renderHeight);
    } else {
        enginefixes::Log(kLogLevel_Info, "window: client %dx%d", width, height);
    }
}

unsigned long long PumpDetour(void* view, void* mouseState, void* other) {
    const PumpFn original = g_pumpOriginal;
    const unsigned long long result =
        original != nullptr ? original(view, mouseState, other) : 0ull;
    SampleClientSize();
    return result;
}

int* MouseGetterDetour(int* out) {
    const MouseGetterFn original = g_mouseOriginal;
    int* result = original != nullptr ? original(out) : out;
    if (result == nullptr) return result;

    const int clientWidth = g_clientWidth.load(std::memory_order_relaxed);
    const int clientHeight = g_clientHeight.load(std::memory_order_relaxed);
    if (clientWidth <= 0 || clientHeight <= 0) return result;

    int renderWidth = 0;
    int renderHeight = 0;
    if (!ReadGraphicsRenderSize(&renderWidth, &renderHeight)) return result;

    __try {
        enginefixes::RemapMouseToRender(&result[0], &result[1], clientWidth, clientHeight,
                                        renderWidth, renderHeight);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    return result;
}

void ResetWindowState() {
    g_sdlWindowSlot = 0;
    g_graphicsSlot = 0;
    g_getWindowSize = nullptr;
    g_sdlResolveFailed = false;
    g_pumpHook = ck2se::HookHandle{};
    g_mouseHook = ck2se::HookHandle{};
    g_pumpOriginal = nullptr;
    g_mouseOriginal = nullptr;
    g_resizeTracker.Reset();
    g_clientWidth.store(0, std::memory_order_relaxed);
    g_clientHeight.store(0, std::memory_order_relaxed);
}

void InstallResizableWindow(const Ck2seTrampolineInterface* trampoline,
                            const Ck2seAddressLibraryInterface* addressLibrary,
                            bool mouseRemap) {
    ResetWindowState();
    const PluginHandle handle = g_handle.load(std::memory_order_relaxed);

    g_sdlWindowSlot = addressLibrary->LookupByID(kIdSdlWindow);
    if (g_sdlWindowSlot == 0) {
        enginefixes::Log(kLogLevel_Error,
                         "window: CK2AL data id %llu (sdl_window) is missing - resizable "
                         "window stays inert",
                         static_cast<unsigned long long>(kIdSdlWindow));
        return;
    }
    if (mouseRemap) {
        g_graphicsSlot = addressLibrary->LookupByID(kIdGraphics);
        if (g_graphicsSlot == 0) {
            enginefixes::Log(kLogLevel_Error,
                             "window: CK2AL data id %llu (graphics) is missing - resizable "
                             "window stays inert",
                             static_cast<unsigned long long>(kIdGraphics));
            return;
        }
    }

    if (!trampoline->InstallByID(handle, kIdEventPump, reinterpret_cast<void*>(&PumpDetour),
                                 &g_pumpHook)) {
        enginefixes::Log(kLogLevel_Error,
                         "window: event pump hook (id %llu) was refused - resizable window "
                         "stays inert",
                         static_cast<unsigned long long>(kIdEventPump));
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
        return;
    }

    if (mouseRemap) {
        if (!trampoline->InstallByID(handle, kIdMouseGetter,
                                     reinterpret_cast<void*>(&MouseGetterDetour), &g_mouseHook)) {
            if (trampoline->Uninstall != nullptr) {
                trampoline->Uninstall(handle, &g_pumpHook);
                g_pumpHook = ck2se::HookHandle{};
                g_pumpOriginal = nullptr;
            }
            enginefixes::Log(kLogLevel_Error,
                             "window: mouse getter hook (id %llu) was refused - resizable "
                             "window stays inert",
                             static_cast<unsigned long long>(kIdMouseGetter));
            return;
        }
        g_mouseOriginal = ck2se::hook_original<MouseGetterFn>(g_mouseHook);
        if (g_mouseOriginal == nullptr) {
            if (trampoline->Uninstall != nullptr) {
                trampoline->Uninstall(handle, &g_mouseHook);
                trampoline->Uninstall(handle, &g_pumpHook);
            }
            g_mouseHook = ck2se::HookHandle{};
            g_pumpHook = ck2se::HookHandle{};
            g_pumpOriginal = nullptr;
            enginefixes::Log(kLogLevel_Error,
                             "window: mouse getter hook (id %llu) has no trampoline - "
                             "resizable window stays inert",
                             static_cast<unsigned long long>(kIdMouseGetter));
            return;
        }
    }

    enginefixes::Log(kLogLevel_Info, "hooked: event pump (id %llu) at %p, trampoline %p",
                     static_cast<unsigned long long>(kIdEventPump), g_pumpHook.target,
                     g_pumpHook.trampoline);
    if (mouseRemap) {
        enginefixes::Log(kLogLevel_Info, "hooked: mouse getter (id %llu) at %p, trampoline %p",
                         static_cast<unsigned long long>(kIdMouseGetter), g_mouseHook.target,
                         g_mouseHook.trampoline);
        enginefixes::Log(kLogLevel_Info,
                         "window: armed - the backbuffer keeps the startup size, the window "
                         "stretches it and the cursor is remapped to render pixels");
    } else {
        enginefixes::Log(kLogLevel_Info,
                         "window: armed - the backbuffer keeps the startup size and the window "
                         "stretches it (mouse remap off)");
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
                         "load: enginefixes config '%s' (high_dpi=%s, dpi_scale_percent=%d, "
                         "resizable_window=%s, window_mouse_remap=%s)",
                         enginefixes::store::Utf8FromWide(configPath).c_str(),
                         config.highDpi ? "on" : "off", config.dpiScalePercent,
                         config.resizableWindow ? "on" : "off",
                         config.windowMouseRemap ? "on" : "off");
        if (config.highDpi) {
            ApplyProcessDpiAwareness();
            InstallHighDpiScaleHook(trampoline, addressLibrary, config.dpiScalePercent);
        } else {
            enginefixes::Log(kLogLevel_Info,
                             "dpi: high_dpi is off - no DPI awareness call and no gui_scale "
                             "hook");
        }
        if (config.resizableWindow) {
            InstallResizableWindow(trampoline, addressLibrary, config.windowMouseRemap);
        } else {
            enginefixes::Log(kLogLevel_Info,
                             "window: resizable_window is off - no resize hooks installed");
        }
        enginefixes::Log(kLogLevel_Info, "load: enginefixes ready");
        return true;
    } catch (...) {
        return false;
    }
}
