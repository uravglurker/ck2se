#include "ck2se_plugin_api.h"
#include "enginefixes_config.h"
#include "enginefixes_window.h"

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
                         "load: enginefixes config '%s' (high_dpi=%s, resizable_window=%s, "
                         "window_mouse_remap=%s)",
                         enginefixes::store::Utf8FromWide(configPath).c_str(),
                         config.highDpi ? "on" : "off",
                         config.resizableWindow ? "on" : "off",
                         config.windowMouseRemap ? "on" : "off");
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
