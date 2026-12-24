#include "ck2se_plugin_api.h"

#include "arrow_events.h"

#include <windows.h>

#include <cstdarg>
#include <cstdio>
#include <cstring>

namespace {

constexpr const char* kPluginName = "WasdPan";
constexpr const char* kPluginAuthor = "CK2SE contributors";

constexpr std::uint64_t kIdEventPump = 24172ull;     // FUN_140cf99a0, once per frame
constexpr std::uint64_t kIdPropertyApply = 24217ull; // FUN_140cfdb30, GUI property setter

constexpr std::uint32_t kTokenShortcut = 329;         // "shortcut"
constexpr std::uint32_t kTokenPriorityShortcut = 491; // "priority_shortcut"

constexpr std::size_t kShortcutOffset = 0x230;
constexpr std::size_t kPriorityShortcutOffset = 0x250;
constexpr std::size_t kStringSizeOffset = 0x10;
constexpr std::size_t kStringCapacityOffset = 0x18;
constexpr std::size_t kSmallStringCapacity = 15;

PluginHandle g_handle = kPluginHandle_Invalid;
const Ck2seLoggingInterface* g_logging = nullptr;

using PumpFn = unsigned long long (*)(void*, void*, void*);
using PropertyApplyFn = void (*)(void*, void*, unsigned long long, void*);

PumpFn g_pumpOriginal = nullptr;
PropertyApplyFn g_propertyOriginal = nullptr;

using SdlGetKeyboardStateFn = const std::uint8_t* (*)(int* numkeys);
using SdlPushEventFn = int (*)(const void*);
using SdlGetTicksFn = std::uint32_t (*)(void);

SdlGetKeyboardStateFn g_getKeyboardStateAddress = nullptr;  // SDL's own function
SdlGetKeyboardStateFn g_getKeyboardStateReal = nullptr;     // the trampoline for it
SdlPushEventFn g_pushEvent = nullptr;
SdlGetTicksFn g_getTicks = nullptr;

inline constexpr std::size_t kKeyStateLength = 512;

wasd::DirectionState g_directionState[wasd::kDirections];
std::uint64_t g_frames = 0;
std::uint64_t g_pushed = 0;
std::uint32_t g_pushedPerDirection[wasd::kDirections] = {0, 0, 0, 0};
std::uint32_t g_framesSinceReport = 0;
std::uint32_t g_unbound = 0;
bool g_sdlReportedMissing = false;

void Log(std::uint32_t level, const char* format, ...) {
    if (g_logging == nullptr) return;
    char text[512];
    va_list args;
    va_start(args, format);
    const int written = std::vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    if (written < 0) return;
    text[sizeof(text) - 1] = '\0';
    g_logging->Log(g_handle, level, "%s", text);
}

void CopyText(char* destination, std::size_t capacity, const char* source) {
    if (capacity == 0) return;
    std::size_t index = 0;
    while (index + 1 < capacity && source[index] != '\0') {
        destination[index] = source[index];
        ++index;
    }
    destination[index] = '\0';
}

Ck2sePluginVersionData BuildVersionData() {
    Ck2sePluginVersionData data{};
    data.dataVersion = kCk2sePluginVersionDataVersion;
    data.pluginVersion = MakeVersion(3, 0, 0, 0);
    data.minimumCk2seVersion = kCk2seVersion;
    data.compatibleBuilds[0] = kCk2RuntimeVersion;
    CopyText(data.name, kPluginNameMax, kPluginName);
    CopyText(data.author, kPluginAuthorMax, kPluginAuthor);
    return data;
}

bool UnbindIfBorrowed(void* stringAddress, char* outKey) {
    if (stringAddress == nullptr) return false;
    auto* base = static_cast<std::uint8_t*>(stringAddress);

    const std::size_t size = *reinterpret_cast<const std::size_t*>(base + kStringSizeOffset);
    const std::size_t capacity =
        *reinterpret_cast<const std::size_t*>(base + kStringCapacityOffset);
    if (size != 1) return false;
    if (capacity < size) return false;  // not a plausible string

    char* data = (capacity > kSmallStringCapacity)
                     ? *reinterpret_cast<char**>(base)
                     : reinterpret_cast<char*>(base);
    if (data == nullptr) return false;

    char key = data[0];
    if (key >= 'A' && key <= 'Z') key = static_cast<char>(key - 'A' + 'a');

    bool borrowed = false;
    for (std::size_t index = 0; index < wasd::kDirections; ++index) {
        if (key == wasd::kPhysicalLetter[index]) borrowed = true;
    }
    if (!borrowed) return false;

    *reinterpret_cast<std::size_t*>(base + kStringSizeOffset) = 0;
    data[0] = '\0';
    ++g_unbound;
    if (outKey != nullptr) *outKey = key;
    return true;
}

void PropertyApplyDetour(void* element, void* parser, unsigned long long token, void* context) {
    g_propertyOriginal(element, parser, token, context);

    const std::uint32_t id = static_cast<std::uint32_t>(token);
    if (id != kTokenShortcut && id != kTokenPriorityShortcut) return;

    const std::size_t offset =
        (id == kTokenShortcut) ? kShortcutOffset : kPriorityShortcutOffset;
    auto* field = static_cast<std::uint8_t*>(element) + offset;

    char key = '\0';
    if (UnbindIfBorrowed(field, &key)) {
        Log(kLogLevel_Info, "unbound a GUI shortcut: '%c' no longer triggers that control (%s)",
            key, id == kTokenShortcut ? "shortcut" : "priority_shortcut");
    }
}

thread_local std::uint8_t g_stateView[kKeyStateLength];

const std::uint8_t* KeyboardStateDetour(int* numkeys) {
    const std::uint8_t* real =
        g_getKeyboardStateReal != nullptr ? g_getKeyboardStateReal(numkeys) : nullptr;
    if (real == nullptr) return real;

    for (std::size_t index = 0; index < kKeyStateLength; ++index) {
        g_stateView[index] = real[index];
    }

    for (std::size_t index = 0; index < wasd::kDirections; ++index) {
        const std::size_t physical = static_cast<std::size_t>(wasd::kPhysicalScancode[index]);
        const std::size_t arrow = static_cast<std::size_t>(wasd::kArrowScancode[index]);
        const bool held = real[physical] != 0 || real[arrow] != 0;
        g_stateView[physical] = 0;
        g_stateView[arrow] = held ? 1 : 0;
    }
    return g_stateView;
}

void PushArrowEvent(const wasd::KeyEvent& event) {
    alignas(8) std::uint8_t buffer[56] = {};
    std::memcpy(buffer + 0x00, &event.type, sizeof(event.type));
    const std::uint32_t timestamp = g_getTicks();
    std::memcpy(buffer + 0x04, &timestamp, sizeof(timestamp));
    buffer[0x0C] = (event.type == wasd::kEventKeyDown) ? 1 : 0;  // SDL_PRESSED/RELEASED
    buffer[0x0D] = event.repeat ? 1 : 0;
    std::memcpy(buffer + 0x10, &event.scancode, sizeof(event.scancode));
    std::memcpy(buffer + 0x14, &event.sym, sizeof(event.sym));
    g_pushEvent(buffer);
}

bool ResolveSdl() {
    if (g_pushEvent != nullptr) return true;

    HMODULE sdl = GetModuleHandleA("SDL2.dll");
    if (sdl == nullptr) sdl = LoadLibraryA("SDL2.dll");
    if (sdl == nullptr) {
        if (!g_sdlReportedMissing) {
            g_sdlReportedMissing = true;
            Log(kLogLevel_Error, "SDL2.dll is not loaded; cannot read keys or push events");
        }
        return false;
    }

    g_getKeyboardStateAddress =
        reinterpret_cast<SdlGetKeyboardStateFn>(GetProcAddress(sdl, "SDL_GetKeyboardState"));
    g_pushEvent = reinterpret_cast<SdlPushEventFn>(GetProcAddress(sdl, "SDL_PushEvent"));
    g_getTicks = reinterpret_cast<SdlGetTicksFn>(GetProcAddress(sdl, "SDL_GetTicks"));
    if (g_getKeyboardStateAddress == nullptr || g_pushEvent == nullptr ||
        g_getTicks == nullptr) {
        if (!g_sdlReportedMissing) {
            g_sdlReportedMissing = true;
            Log(kLogLevel_Error,
                "SDL2.dll is missing SDL_GetKeyboardState/SDL_PushEvent/SDL_GetTicks; this is "
                "not the SDL the plugin was written for");
        }
        return false;
    }
    Log(kLogLevel_Info, "SDL bound: GetKeyboardState %p, PushEvent %p, GetTicks %p",
        reinterpret_cast<void*>(g_getKeyboardStateAddress),
        reinterpret_cast<void*>(g_pushEvent), reinterpret_cast<void*>(g_getTicks));
    return true;
}

void Tick() {
    ++g_frames;
    if (!ResolveSdl()) return;

    const std::uint8_t* keys =
        g_getKeyboardStateReal != nullptr ? g_getKeyboardStateReal(nullptr) : nullptr;
    if (keys == nullptr) return;

    bool down[wasd::kDirections];
    for (std::size_t index = 0; index < wasd::kDirections; ++index) {
        down[index] = keys[wasd::kPhysicalScancode[index]] != 0;
    }

    const wasd::Plan plan = wasd::PlanEvents(g_directionState, down);
    for (std::size_t index = 0; index < plan.count; ++index) {
        PushArrowEvent(plan.events[index]);
        ++g_pushed;
        for (std::size_t d = 0; d < wasd::kDirections; ++d) {
            if (wasd::kArrowScancode[d] != plan.events[index].scancode) continue;
            ++g_pushedPerDirection[d];
            break;
        }
    }

    if (++g_framesSinceReport >= 900) {
        g_framesSinceReport = 0;
        Log(kLogLevel_Info,
            "alive: frame %llu, %llu events pushed (L%u R%u U%u D%u), %u shortcuts unbound",
            static_cast<unsigned long long>(g_frames),
            static_cast<unsigned long long>(g_pushed), g_pushedPerDirection[wasd::kLeft],
            g_pushedPerDirection[wasd::kRight], g_pushedPerDirection[wasd::kUp],
            g_pushedPerDirection[wasd::kDown], g_unbound);
    }
}

unsigned long long PumpDetour(void* one, void* two, void* three) {
    Tick();
    return g_pumpOriginal(one, two, three);
}

}  // namespace

CK2SE_PLUGIN_EXPORT Ck2sePluginVersionData Ck2sePlugin_Version = BuildVersionData();

CK2SE_PLUGIN_EXPORT bool Ck2sePlugin_Load(const Ck2seInterface* ck2se) {
    if (ck2se == nullptr) return false;

    g_handle = ck2se->GetPluginHandle();

    const auto* logging =
        static_cast<const Ck2seLoggingInterface*>(ck2se->QueryInterface(kInterface_Logging));
    if (logging == nullptr || logging->interfaceVersion < 1) return false;
    g_logging = logging;

    Log(kLogLevel_Info, "load: WASD map panning v3.0 (pan by events, unbind by property)");

    const auto* trampoline =
        static_cast<const Ck2seTrampolineInterface*>(ck2se->QueryInterface(kInterface_Trampoline));
    if (trampoline == nullptr || trampoline->interfaceVersion < 1) {
        Log(kLogLevel_Error, "load: no usable Trampoline interface");
        return false;
    }

    static ck2se::HookHandle pumpHook{};
    if (!trampoline->InstallByID(g_handle, kIdEventPump, reinterpret_cast<void*>(&PumpDetour),
                                 &pumpHook)) {
        Log(kLogLevel_Error, "load: could not hook the event pump (id %llu)",
            static_cast<unsigned long long>(kIdEventPump));
        return false;
    }
    g_pumpOriginal = ck2se::hook_original<PumpFn>(pumpHook);
    Log(kLogLevel_Info, "hooked: event pump at %p, trampoline %p", pumpHook.target,
        pumpHook.trampoline);

    static ck2se::HookHandle propertyHook{};
    if (!trampoline->InstallByID(g_handle, kIdPropertyApply,
                                 reinterpret_cast<void*>(&PropertyApplyDetour), &propertyHook)) {
        Log(kLogLevel_Error, "load: could not hook the GUI property applier (id %llu)",
            static_cast<unsigned long long>(kIdPropertyApply));
        return false;
    }
    g_propertyOriginal = ck2se::hook_original<PropertyApplyFn>(propertyHook);
    Log(kLogLevel_Info, "hooked: GUI property applier at %p, trampoline %p",
        propertyHook.target, propertyHook.trampoline);

    if (!ResolveSdl()) {
        Log(kLogLevel_Error, "load: SDL unavailable; refusing");
        return false;
    }

    static ck2se::HookHandle stateHook{};
    if (!trampoline->InstallByAddress(g_handle,
                                      reinterpret_cast<void*>(g_getKeyboardStateAddress),
                                      reinterpret_cast<void*>(&KeyboardStateDetour), &stateHook)) {
        Log(kLogLevel_Error, "load: could not hook SDL_GetKeyboardState");
        return false;
    }
    g_getKeyboardStateReal = ck2se::hook_original<SdlGetKeyboardStateFn>(stateHook);
    Log(kLogLevel_Info, "hooked: SDL_GetKeyboardState at %p, trampoline %p", stateHook.target,
        stateHook.trampoline);

    Log(kLogLevel_Info,
        "armed: the a/d/s/w GUI shortcuts are removed as they are parsed; W/A/S/D are presented "
        "to the game as held arrow keys (one press, one release, state mirrored).");
    return true;
}
