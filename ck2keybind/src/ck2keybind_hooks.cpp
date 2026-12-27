#include "ck2keybind_hooks.h"

#include "ck2keybind_dispatch.h"
#include "ck2keybind_internal.h"
#include "ck2keybind_store.h"

#include <windows.h>

#include <atomic>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>
#include <set>
#include <string>
#include <vector>

namespace ck2keybind {
namespace hooks {
namespace {

constexpr std::uint64_t kIdEventPump = 24172ull;
constexpr std::uint64_t kIdPollKeys = 12049ull;
constexpr std::uint64_t kIdGuiButtonMatcher = 24152ull;
constexpr std::uint64_t kIdCheckboxMatcher = 22606ull;
constexpr std::uint64_t kIdWindowDispatch = 22702ull;
constexpr std::uint64_t kIdMouseGetter = 23031ull;
constexpr std::uint64_t kIdPresent = 22318ull;

// SDL_MouseButtonEvent/MotionEvent/WheelEvent `which` tag for events pushed by this plugin, so
// real hardware mouse events can clear the virtual pointer; SDL device indices never use it.
constexpr std::uint32_t kSyntheticMouseWhich = 0x434B3253u;
constexpr std::size_t kSdlMouseWhichOffset = 12;
constexpr std::size_t kSdlMouseStateOffset = 16;
constexpr std::size_t kSdlMouseButtonOffset = 16;
constexpr std::size_t kSdlMouseClicksOffset = 18;
constexpr std::size_t kSdlMouseXOffset = 20;
constexpr std::size_t kSdlMouseYOffset = 24;
constexpr std::size_t kSdlMouseXrelOffset = 28;
constexpr std::size_t kSdlMouseYrelOffset = 32;
constexpr std::size_t kSdlWheelDirectionOffset = 24;
constexpr std::size_t kGraphicsRenderWidth = 0x1d8;
constexpr std::size_t kGraphicsRenderHeight = 0x1dc;

constexpr std::uint32_t kSdlKeyDown = 0x300;
constexpr std::uint32_t kSdlKeyUp = 0x301;
constexpr std::uint32_t kSdlTextEditing = 0x302;
constexpr std::uint32_t kSdlTextInput = 0x303;
constexpr std::size_t kSdlKeyRepeatOffset = 13;
constexpr std::size_t kSdlKeyScancodeOffset = 16;
constexpr std::size_t kSdlKeySymOffset = 20;
constexpr std::size_t kSdlKeyModOffset = 24;
constexpr std::size_t kSdlEventBytes = 56;

constexpr std::uint32_t kCarrierScancode = 69;  // F12, a reserved dispatch key
constexpr std::int32_t kCarrierSym = 0x40000045;

// The F11 screenshot flag byte at app+0x6796 and the F10 map-export int at
// app+0x6798 are the two writes the engine's key poll (CK2AL 12049) makes.
constexpr std::size_t kScreenshotFlagOffset = 0x6796;
constexpr std::size_t kMapExportFlagOffset = 0x6798;

constexpr int kUserDirProbeWindowTicks = 600;
constexpr int kUserDirProbeInterval = 10;

using PumpFn = unsigned long long (*)(void*, void*, void*);
using PollKeysFn = void (*)(void*);
using SdlPollEventFn = int (*)(void*);
using SdlGetKeyboardStateFn = const std::uint8_t* (*)(int*);
using SdlPushEventFn = int (*)(const void*);
using SdlGetTicksFn = std::uint32_t (*)(void);
using SdlGetScancodeFromKeyFn = int (*)(std::int32_t);
using SdlGetMouseStateFn = std::uint32_t (*)(int*, int*);
using PresentFn = void (*)(void*);
using MouseGetterFn = int* (*)(int*);

std::atomic<PumpFn> g_pumpOriginal{nullptr};
std::atomic<PollKeysFn> g_pollKeysOriginal{nullptr};
std::atomic<SdlPollEventFn> g_sdlPollOriginal{nullptr};
std::atomic<SdlGetKeyboardStateFn> g_sdlKeyboardOriginal{nullptr};
std::atomic<SdlPushEventFn> g_sdlPushEvent{nullptr};
std::atomic<SdlGetTicksFn> g_sdlGetTicks{nullptr};
std::atomic<SdlGetScancodeFromKeyFn> g_sdlGetScancodeFromKey{nullptr};
std::atomic<SdlGetMouseStateFn> g_sdlGetMouseStateOriginal{nullptr};
std::atomic<PresentFn> g_presentOriginal{nullptr};
std::atomic<MouseGetterFn> g_mouseGetterOriginal{nullptr};

ck2se::HookHandle g_pumpHook{};
ck2se::HookHandle g_pollKeysHook{};
ck2se::HookHandle g_sdlPollHook{};
ck2se::HookHandle g_sdlKeyboardHook{};
ck2se::HookHandle g_sdlMouseStateHook{};
ck2se::HookHandle g_presentHook{};
ck2se::HookHandle g_mouseGetterHook{};

std::atomic<int> g_renderWidth{0};
std::atomic<int> g_renderHeight{0};
std::atomic<bool> g_pointerActive{false};
std::atomic<int> g_pointerX{0};
std::atomic<int> g_pointerY{0};
std::atomic<std::uint8_t> g_pointerButtons{0};

InputFrontEnd g_frontEnd;
GuiNameMap g_guiNames;

enum class InjectedKind : std::uint8_t {
    Carrier = 0,    // F12 GUI chord carrier: swallowed from the front end
    Pan = 1,        // camera pan arrow: swallowed from the front end
    Synthetic = 2,  // ABI InjectKey/InjectText event: processed like a real key
};

struct InjectedTag {
    std::uint32_t type = 0;
    std::int32_t scancode = 0;
    InjectedKind kind = InjectedKind::Carrier;
};
std::deque<InjectedTag> g_injected;

// Pointer button/wheel events are queued for the pump tick after next so the engine's
// view tick refreshes its hovered control from the new virtual pointer position first.
struct PendingMouseBatch {
    MouseEventSpec events[kMaxMouseEvents] = {};
    std::size_t count = 0;
    int ticksLeft = 0;
};
constexpr std::size_t kMaxPendingMouseBatches = 32;
std::deque<PendingMouseBatch> g_pendingMouse;

const Ck2seUserDirectoryInterface* g_userDirectory = nullptr;
std::wstring g_userDirChosen;
int g_userDirTicks = 0;
bool g_userDirDone = false;
bool g_menuWasOpen = false;
bool g_dispatchGateInstalled = false;

bool LogOnceKey(const std::string& key, std::uint32_t level, const char* text) {
    static std::mutex mutex;
    static std::set<std::string> seen;
    {
        std::lock_guard<std::mutex> lock(mutex);
        if (!seen.insert(key).second) return false;
    }
    Log(level, "%s", text);
    return true;
}

void WriteSwallow(void* rawEvent) {
    const std::uint32_t empty = 0;
    std::memcpy(rawEvent, &empty, sizeof(empty));
}

std::int32_t SymForScancode(std::uint32_t scancode) {
    if (scancode >= 4 && scancode <= 29) return static_cast<std::int32_t>('a' + (scancode - 4));
    if (scancode >= 30 && scancode <= 39) {
        static const char kDigits[10] = {'1', '2', '3', '4', '5', '6', '7', '8', '9', '0'};
        return static_cast<std::int32_t>(kDigits[scancode - 30]);
    }
    switch (scancode) {
        case 40: return 0x0D;
        case 41: return 0x1B;
        case 42: return 0x08;
        case 43: return 0x09;
        case 44: return 0x20;
        case 45: return 0x2D;
        case 46: return 0x3D;
        case 47: return 0x5B;
        case 48: return 0x5D;
        case 49: return 0x5C;
        case 51: return 0x3B;
        case 52: return 0x27;
        case 53: return 0x60;
        case 54: return 0x2C;
        case 55: return 0x2E;
        case 56: return 0x2F;
        case 73: return 0x40000049;
        case 74: return 0x4000004A;
        case 75: return 0x4000004B;
        case 76: return 0x7F;
        case 77: return 0x4000004D;
        case 78: return 0x4000004E;
        case 79: return 0x4000004F;
        case 80: return 0x40000050;
        case 81: return 0x40000051;
        case 82: return 0x40000052;
        case 88: return 0x40000058;
        default: break;
    }
    if (scancode >= 58 && scancode <= 69) {
        return static_cast<std::int32_t>(0x4000003A + (scancode - 58));
    }
    return 0;
}

std::uint16_t SdlModFromBits(std::uint8_t modifiers) {
    std::uint16_t mod = 0;
    if ((modifiers & kModShift) != 0) mod |= 0x0001;  // KMOD_LSHIFT
    if ((modifiers & kModCtrl) != 0) mod |= 0x0040;   // KMOD_LCTRL
    if ((modifiers & kModAlt) != 0) mod |= 0x0100;    // KMOD_LALT
    if ((modifiers & kModGui) != 0) mod |= 0x0400;    // KMOD_LGUI
    return mod;
}

bool PushKeyEvent(std::uint32_t type, std::int32_t scancode, std::int32_t sym,
                  std::uint16_t mod, InjectedKind kind) {
    SdlPushEventFn push = g_sdlPushEvent.load(std::memory_order_acquire);
    if (push == nullptr) {
        LogOnceKey("sdl-push-missing", kLogWarn,
                   "keybind: SDL_PushEvent is unavailable; synthetic input events are dropped");
        return false;
    }
    alignas(8) std::uint8_t buffer[kSdlEventBytes] = {};
    std::memcpy(buffer + 0x00, &type, sizeof(type));
    SdlGetTicksFn ticks = g_sdlGetTicks.load(std::memory_order_acquire);
    const std::uint32_t timestamp = ticks != nullptr ? ticks() : 0;
    std::memcpy(buffer + 0x04, &timestamp, sizeof(timestamp));
    buffer[0x0C] = type == kSdlKeyDown ? 1 : 0;
    buffer[0x0D] = 0;
    std::memcpy(buffer + 0x10, &scancode, sizeof(scancode));
    std::memcpy(buffer + 0x14, &sym, sizeof(sym));
    std::memcpy(buffer + kSdlKeyModOffset, &mod, sizeof(mod));
    if (push(buffer) == 0) return false;
    g_injected.push_back(InjectedTag{type, scancode, kind});
    return true;
}

bool PushTextEvent(const std::string& utf8, InjectedKind kind) {
    SdlPushEventFn push = g_sdlPushEvent.load(std::memory_order_acquire);
    if (push == nullptr) {
        LogOnceKey("sdl-push-missing", kLogWarn,
                   "keybind: SDL_PushEvent is unavailable; synthetic input events are dropped");
        return false;
    }
    if (utf8.empty() || utf8.size() >= 32) return false;
    alignas(8) std::uint8_t buffer[kSdlEventBytes] = {};
    const std::uint32_t type = kSdlTextInput;
    std::memcpy(buffer + 0x00, &type, sizeof(type));
    SdlGetTicksFn ticks = g_sdlGetTicks.load(std::memory_order_acquire);
    const std::uint32_t timestamp = ticks != nullptr ? ticks() : 0;
    std::memcpy(buffer + 0x04, &timestamp, sizeof(timestamp));
    std::memcpy(buffer + 0x0C, utf8.data(), utf8.size());
    buffer[0x0C + utf8.size()] = 0;
    if (push(buffer) == 0) return false;
    // Text events are always processed like real typing; no skip tag is needed.
    (void)kind;
    return true;
}

bool PushMouseEvent(const MouseEventSpec& spec) {
    SdlPushEventFn push = g_sdlPushEvent.load(std::memory_order_acquire);
    if (push == nullptr) {
        LogOnceKey("sdl-push-missing", kLogWarn,
                   "keybind: SDL_PushEvent is unavailable; synthetic input events are dropped");
        return false;
    }
    alignas(8) std::uint8_t buffer[kSdlEventBytes] = {};
    const std::uint32_t type = spec.type;
    std::memcpy(buffer + 0x00, &type, sizeof(type));
    SdlGetTicksFn ticks = g_sdlGetTicks.load(std::memory_order_acquire);
    const std::uint32_t timestamp = ticks != nullptr ? ticks() : 0;
    std::memcpy(buffer + 0x04, &timestamp, sizeof(timestamp));
    const std::uint32_t which = kSyntheticMouseWhich;
    std::memcpy(buffer + kSdlMouseWhichOffset, &which, sizeof(which));
    if (type == kSdlMouseMotionEvent) {
        const std::uint8_t state = spec.buttonsMask;
        std::memcpy(buffer + kSdlMouseStateOffset, &state, sizeof(state));
        std::memcpy(buffer + kSdlMouseXOffset, &spec.x, sizeof(spec.x));
        std::memcpy(buffer + kSdlMouseYOffset, &spec.y, sizeof(spec.y));
        std::memcpy(buffer + kSdlMouseXrelOffset, &spec.xrel, sizeof(spec.xrel));
        std::memcpy(buffer + kSdlMouseYrelOffset, &spec.yrel, sizeof(spec.yrel));
    } else if (type == kSdlMouseButtonDownEvent || type == kSdlMouseButtonUpEvent) {
        buffer[kSdlMouseButtonOffset] = spec.sdlButton;
        buffer[kSdlMouseButtonOffset + 1] = spec.state;
        buffer[kSdlMouseClicksOffset] = spec.clicks;
        std::memcpy(buffer + kSdlMouseXOffset, &spec.x, sizeof(spec.x));
        std::memcpy(buffer + kSdlMouseYOffset, &spec.y, sizeof(spec.y));
    } else if (type == kSdlMouseWheelEvent) {
        const std::int32_t zero = 0;
        const std::uint32_t direction = 0;  // SDL_MOUSEWHEEL_NORMAL
        std::memcpy(buffer + kSdlMouseXOffset, &zero, sizeof(zero));
        std::memcpy(buffer + kSdlMouseYOffset, &spec.delta, sizeof(spec.delta));
        std::memcpy(buffer + kSdlWheelDirectionOffset, &direction, sizeof(direction));
    } else {
        return false;
    }
    return push(buffer) != 0;
}

bool WritePointerPair(int* out, int x, int y) {
    __try {
        out[0] = x;
        out[1] = y;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool ReadRenderGrid(const void* graphics, int* widthOut, int* heightOut) {
    __try {
        const auto* bytes = static_cast<const std::uint8_t*>(graphics);
        int width = 0;
        int height = 0;
        std::memcpy(&width, bytes + kGraphicsRenderWidth, sizeof(width));
        std::memcpy(&height, bytes + kGraphicsRenderHeight, sizeof(height));
        *widthOut = width;
        *heightOut = height;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

int* MouseGetterDetour(int* out) {
    MouseGetterFn original = g_mouseGetterOriginal.load(std::memory_order_acquire);
    if (out == nullptr) return original != nullptr ? original(out) : out;
    if (g_pointerActive.load(std::memory_order_acquire)) {
        const int x = g_pointerX.load(std::memory_order_relaxed);
        const int y = g_pointerY.load(std::memory_order_relaxed);
        if (WritePointerPair(out, x, y)) return out;
    }
    if (original == nullptr) {
        LogOnceKey("mouse-getter-missing", kLogError,
                   "keybind: the mouse position getter trampoline is missing; reporting 0,0");
        WritePointerPair(out, 0, 0);
        return out;
    }
    return original(out);
}

std::uint32_t SdlGetMouseStateDetour(int* x, int* y) {
    if (g_pointerActive.load(std::memory_order_acquire)) {
        if (x != nullptr) *x = g_pointerX.load(std::memory_order_relaxed);
        if (y != nullptr) *y = g_pointerY.load(std::memory_order_relaxed);
        return static_cast<std::uint32_t>(g_pointerButtons.load(std::memory_order_relaxed));
    }
    SdlGetMouseStateFn original = g_sdlGetMouseStateOriginal.load(std::memory_order_acquire);
    if (original != nullptr) return original(x, y);
    if (x != nullptr) *x = 0;
    if (y != nullptr) *y = 0;
    return 0;
}

void PresentDetour(void* graphics) {
    if (graphics != nullptr) {
        int width = 0;
        int height = 0;
        if (ReadRenderGrid(graphics, &width, &height) && width > 0 && height > 0 &&
            width <= 16384 && height <= 16384) {
            g_renderWidth.store(width, std::memory_order_relaxed);
            g_renderHeight.store(height, std::memory_order_relaxed);
        }
    }
    PresentFn original = g_presentOriginal.load(std::memory_order_acquire);
    if (original == nullptr) {
        LogOnceKey("present-trampoline-missing", kLogError,
                   "keybind: the Present trampoline is missing; the render grid cannot be "
                   "sampled");
        return;
    }
    original(graphics);
}

void ObservePointerEvent(std::uint32_t type, std::uint8_t* bytes) {
    if (type < kSdlMouseMotionEvent || type > kSdlMouseWheelEvent) return;
    std::uint32_t which = 0;
    std::memcpy(&which, bytes + kSdlMouseWhichOffset, sizeof(which));
    if (which == kSyntheticMouseWhich) return;
    if (!g_pointerActive.load(std::memory_order_acquire)) return;
    g_pointerActive.store(false, std::memory_order_release);
    g_pointerButtons.store(0, std::memory_order_relaxed);
    g_pendingMouse.clear();
}

void AdvancePendingMouse() {
    for (auto it = g_pendingMouse.begin(); it != g_pendingMouse.end();) {
        if (it->ticksLeft > 1) {
            --it->ticksLeft;
            ++it;
            continue;
        }
        bool ok = true;
        for (std::size_t i = 0; i < it->count; ++i) {
            if (!PushMouseEvent(it->events[i])) {
                ok = false;
                break;
            }
        }
        if (!ok)
            LogOnceKey("mouse-scheduled-push-failed", kLogWarn,
                       "keybind: SDL_PushEvent refused a scheduled mouse event; remaining "
                       "events were dropped");
        it = g_pendingMouse.erase(it);
    }
}

bool PushCarrierPair(const KeyChord& chord) {
    (void)chord;
    const std::int32_t scancode = static_cast<std::int32_t>(kCarrierScancode);
    if (!PushKeyEvent(kSdlKeyDown, scancode, kCarrierSym, 0, InjectedKind::Carrier)) return false;
    PushKeyEvent(kSdlKeyUp, scancode, kCarrierSym, 0, InjectedKind::Carrier);
    return true;
}

bool ConsumeInjectedEvent(std::uint32_t type, std::int32_t scancode, InjectedKind* kindOut) {
    if (g_injected.empty()) return false;
    const InjectedTag tag = g_injected.front();
    if (tag.type != type || tag.scancode != scancode) return false;
    g_injected.pop_front();
    if (kindOut != nullptr) *kindOut = tag.kind;
    // The pump loops SDL_PollEvent until 0, so the injected F12 KEYDOWN and
    // KEYUP are polled in the same pump call; the GUI event is queued and
    // dispatched later by the view tick (22700 -> 22702). Only count the
    // polled KEYDOWN; the pending chord is matched to the event at 22702.
    if (tag.kind == InjectedKind::Carrier && type == kSdlKeyDown) {
        g_frontEnd.OnInjectedCarrierPolled();
    }
    return true;
}

void ProcessSdlEvent(void* rawEvent) {
    auto* bytes = static_cast<std::uint8_t*>(rawEvent);
    std::uint32_t type = 0;
    std::memcpy(&type, bytes, sizeof(type));
    ObservePointerEvent(type, bytes);
    if (type == kSdlKeyDown || type == kSdlKeyUp) {
        std::int32_t scancode = 0;
        std::uint16_t mod = 0;
        std::memcpy(&scancode, bytes + kSdlKeyScancodeOffset, sizeof(scancode));
        std::memcpy(&mod, bytes + kSdlKeyModOffset, sizeof(mod));
        const bool repeat = bytes[kSdlKeyRepeatOffset] != 0;
        InjectedKind kind = InjectedKind::Synthetic;
        if (ConsumeInjectedEvent(type, scancode, &kind) && kind != InjectedKind::Synthetic) return;
        RawKeyEvent event;
        event.kind = type == kSdlKeyDown ? RawEventKind::KeyDown : RawEventKind::KeyUp;
        event.scancode = scancode < 0 ? 0xFFFFFFFFu : static_cast<std::uint32_t>(scancode);
        event.mod = mod;
        event.repeat = repeat;
        const EventOutcome outcome = g_frontEnd.ProcessEvent(event);
        if (outcome.pushCarrier) {
            if (!g_dispatchGateInstalled) {
                LogOnceKey("carrier-gate-missing", kLogWarn,
                           "keybind: GUI key dispatch gate (22702) is not installed; the F12 "
                           "carrier is not pushed");
            } else if (PushCarrierPair(outcome.carrierChord)) {
                g_frontEnd.QueueCarrier(outcome.carrierChord);
            } else {
                LogOnceKey("carrier-push-failed", kLogWarn,
                           "keybind: could not push the F12 carrier event; the chord stays "
                           "consumed");
            }
        }
        if (outcome.swallow) WriteSwallow(rawEvent);
        return;
    }
    if (type == kSdlTextInput || type == kSdlTextEditing) {
        RawKeyEvent event;
        event.kind = type == kSdlTextInput ? RawEventKind::TextInput : RawEventKind::TextEditing;
        const EventOutcome outcome = g_frontEnd.ProcessEvent(event);
        if (outcome.swallow) WriteSwallow(rawEvent);
        return;
    }
}

void ProcessSdlEventSafe(void* rawEvent) { ProcessSdlEvent(rawEvent); }

int SdlPollEventDetour(void* rawEvent) {
    SdlPollEventFn original = g_sdlPollOriginal.load(std::memory_order_acquire);
    if (original == nullptr) {
        LogOnceKey("sdl-poll-missing", kLogError,
                   "keybind: SDL_PollEvent trampoline is missing; passing no events");
        return 0;
    }
    const int result = original(rawEvent);
    if (result == 0 || rawEvent == nullptr) return result;
    ProcessSdlEventSafe(rawEvent);
    return result;
}

const std::uint8_t* SdlGetKeyboardStateDetour(int* numkeys) {
    static const std::uint8_t zeros[kSdlScancodeCount] = {};
    SdlGetKeyboardStateFn original = g_sdlKeyboardOriginal.load(std::memory_order_acquire);
    if (original == nullptr) {
        LogOnceKey("sdl-state-missing", kLogError,
                   "keybind: SDL_GetKeyboardState trampoline is missing; returning zeros");
        if (numkeys != nullptr) *numkeys = static_cast<int>(kSdlScancodeCount);
        return zeros;
    }
    const std::uint8_t* real = original(numkeys);
    if (numkeys != nullptr) *numkeys = static_cast<int>(kSdlScancodeCount);
    if (real == nullptr) return real;
    Core* core = runtime::Current();
    if (core != nullptr && core->MenuOpen() != 0) return zeros;
    thread_local std::uint8_t view[kSdlScancodeCount];
    g_frontEnd.BuildView(real, false, view);
    return view;
}

void PollKeysDetour(void* app) {
    PollKeysFn original = g_pollKeysOriginal.load(std::memory_order_acquire);
    if (original == nullptr) {
        LogOnceKey("poll-keys-missing", kLogError,
                   "keybind: the F10/F11 key poll trampoline is missing");
        return;
    }
    original(app);
    if (app == nullptr) return;
    const bool screenshot = g_frontEnd.HasScreenshotTap();
    const bool mapExport = g_frontEnd.HasMapExportTap();
    if (!screenshot && !mapExport) return;
    auto* base = static_cast<std::uint8_t*>(app);
    if (screenshot) {
        *reinterpret_cast<volatile std::uint8_t*>(base + kScreenshotFlagOffset) = 1;
    }
    if (mapExport) {
        *reinterpret_cast<volatile std::int32_t*>(base + kMapExportFlagOffset) = 1;
    }
    if (screenshot) g_frontEnd.ConsumeScreenshotTap();
    if (mapExport) g_frontEnd.ConsumeMapExportTap();
}

void OnPumpTick() {
    if (!g_userDirDone) {
        const bool probe =
            (g_userDirTicks == 0) || ((g_userDirTicks % kUserDirProbeInterval) == 0);
        if (probe && g_userDirectory != nullptr && g_userDirectory->interfaceVersion >= 2 &&
            g_userDirectory->GetActiveUserDirectory != nullptr) {
            char buffer[1024] = {};
            const std::uint32_t length = g_userDirectory->GetActiveUserDirectory(
                buffer, static_cast<std::uint32_t>(sizeof(buffer)));
            if (length > 0 && length < sizeof(buffer)) {
                buffer[length] = '\0';
                const std::wstring active =
                    store::WideFromUtf8(std::string(buffer, length));
                if (!active.empty() && active != g_userDirChosen) {
                    const std::wstring path = store::ConfigPathForUserDir(active);
                    if (runtime::ReloadConfigFromPath(path)) {
                        Log(kLogInfo,
                            "load: active user directory changed; keybind config '%s'",
                            store::Utf8FromWide(path).c_str());
                        g_userDirChosen = active;
                    }
                    g_userDirDone = true;
                }
            }
        }
        ++g_userDirTicks;
        if (g_userDirTicks > kUserDirProbeWindowTicks) g_userDirDone = true;
    }

    Core* core = runtime::Current();
    if (core == nullptr) return;
    // Any carrier still queued when the next frame's pump starts never reached
    // the view tick drain; drop it so the FIFO cannot desync later carriers.
    g_frontEnd.ExpireStaleCarriers();
    SdlGetKeyboardStateFn stateFn = g_sdlKeyboardOriginal.load(std::memory_order_acquire);
    const std::uint8_t* real = stateFn != nullptr ? stateFn(nullptr) : nullptr;
    std::uint8_t mergedState[kSdlScancodeCount] = {};
    g_frontEnd.MergeSyntheticState(real, mergedState);
    const PanPlan plan = g_frontEnd.PlanPan(mergedState, core->MenuOpen() != 0);
    for (std::size_t i = 0; i < plan.count; ++i) {
        const PanEvent& event = plan.events[i];
        if (event.direction < 0 || event.direction >= kPanDirections) continue;
        const std::int32_t scancode =
            static_cast<std::int32_t>(kArrowScancode[event.direction]);
        const std::int32_t sym = kArrowSym[event.direction];
        PushKeyEvent(event.down ? kSdlKeyDown : kSdlKeyUp, scancode, sym, 0, InjectedKind::Pan);
    }

    std::vector<SyntheticRelease> releases;
    g_frontEnd.AdvanceSyntheticTick(&releases);
    for (const SyntheticRelease& release : releases) {
        const std::int32_t scancode = static_cast<std::int32_t>(release.scancode);
        PushKeyEvent(kSdlKeyUp, scancode, SymForScancode(release.scancode),
                     SdlModFromBits(release.modifiers), InjectedKind::Synthetic);
    }
    AdvancePendingMouse();
}

unsigned long long PumpDetour(void* one, void* two, void* three) {
    PumpFn original = g_pumpOriginal.load(std::memory_order_acquire);
    if (original == nullptr) {
        LogOnceKey("pump-missing", kLogError, "keybind: event pump trampoline is missing");
        return 0;
    }
    OnPumpTick();
    return original(one, two, three);
}

bool InstallHookById(PluginHandle plugin, const Ck2seTrampolineInterface* trampoline,
                     std::uint64_t id, void* detour, const char* label,
                     ck2se::HookHandle* out) {
    ck2se::HookHandle handle{};
    if (trampoline->InstallByID(plugin, id, detour, &handle)) {
        *out = handle;
        Log(kLogInfo, "hooked: %s (id %llu) at %p, trampoline %p", label,
            static_cast<unsigned long long>(id), handle.target, handle.trampoline);
        return true;
    }
    Log(kLogWarn, "refusal: hook id %llu (%s) was refused; continuing without that hook",
        static_cast<unsigned long long>(id), label);
    return false;
}

bool ResolveSdl(HMODULE* moduleOut) {
    HMODULE module = GetModuleHandleA("SDL2.dll");
    if (module == nullptr) module = LoadLibraryA("SDL2.dll");
    if (module == nullptr) {
        Log(kLogWarn, "load: SDL2.dll is unavailable; SDL input hooks are not installed");
        return false;
    }
    *moduleOut = module;
    if (auto push = reinterpret_cast<SdlPushEventFn>(GetProcAddress(module, "SDL_PushEvent"))) {
        g_sdlPushEvent.store(push, std::memory_order_release);
    } else {
        Log(kLogWarn, "load: SDL_PushEvent export was not found; carrier and pan events cannot "
                      "be pushed");
    }
    if (auto ticks = reinterpret_cast<SdlGetTicksFn>(GetProcAddress(module, "SDL_GetTicks"))) {
        g_sdlGetTicks.store(ticks, std::memory_order_release);
    }
    if (auto scan = reinterpret_cast<SdlGetScancodeFromKeyFn>(
            GetProcAddress(module, "SDL_GetScancodeFromKey"))) {
        g_sdlGetScancodeFromKey.store(scan, std::memory_order_release);
    } else {
        Log(kLogWarn, "load: SDL_GetScancodeFromKey export was not found; character descriptors "
                      "cannot be resolved");
    }
    return true;
}

void ClearInjectInfo(Ck2KeybindInjectInfo* info) {
    if (info == nullptr) return;
    const std::uint32_t structSize = info->structSize;
    std::memset(info, 0, sizeof(Ck2KeybindInjectInfo));
    info->structSize = structSize;
}

void ClearMouseInfo(Ck2KeybindMouseInfo* info) {
    if (info == nullptr) return;
    const std::uint32_t structSize = info->structSize;
    std::memset(info, 0, sizeof(Ck2KeybindMouseInfo));
    info->structSize = structSize;
}

std::uint32_t Reject(std::string* error, std::uint32_t result, const std::string& message) {
    if (error != nullptr) *error = message;
    return result;
}

}  // namespace

std::uint32_t SyntheticInjectKey(const std::string& key, std::uint32_t action,
                                 std::uint32_t modifiers, Ck2KeybindInjectInfo* info,
                                 std::string* error) {
    if (info != nullptr && info->structSize != sizeof(Ck2KeybindInjectInfo)) {
        return Reject(error, kCk2KeybindInject_Faulted, "invalid inject info struct");
    }
    if (action > kCk2KeybindInjectAction_Up) {
        return Reject(error, kCk2KeybindInject_InvalidKey, "invalid inject action");
    }
    const std::uint32_t allowedMods =
        kCk2KeybindInjectMod_Ctrl | kCk2KeybindInjectMod_Alt | kCk2KeybindInjectMod_Shift;
    if ((modifiers & ~allowedMods) != 0) {
        return Reject(error, kCk2KeybindInject_InvalidKey, "unsupported inject modifier bits");
    }
    std::uint32_t scancode = 0;
    if (!InjectKeyNameToScancode(key, &scancode)) {
        return Reject(error, kCk2KeybindInject_InvalidKey, "unknown key '" + key + "'");
    }
    if (g_sdlPushEvent.load(std::memory_order_acquire) == nullptr) {
        return Reject(error, kCk2KeybindInject_Unavailable, "SDL_PushEvent is unavailable");
    }
    if (action != kCk2KeybindInjectAction_Up &&
        g_sdlKeyboardOriginal.load(std::memory_order_acquire) == nullptr) {
        return Reject(error, kCk2KeybindInject_Unavailable,
                      "the SDL_GetKeyboardState hook is unavailable");
    }
    if (action == kCk2KeybindInjectAction_Tap &&
        g_pumpOriginal.load(std::memory_order_acquire) == nullptr) {
        return Reject(error, kCk2KeybindInject_Unavailable, "the event pump hook is unavailable");
    }
    ClearInjectInfo(info);
    if (info != nullptr) info->scancode = scancode;
    const std::int32_t sym = SymForScancode(scancode);

    if (action == kCk2KeybindInjectAction_Up) {
        std::uint8_t heldMods = 0;
        const std::uint32_t effectiveMods = g_frontEnd.SyntheticHoldModifiers(scancode, &heldMods)
                                                ? heldMods
                                                : modifiers;
        const std::uint8_t modBits = static_cast<std::uint8_t>(effectiveMods);
        if (!PushKeyEvent(kSdlKeyUp, static_cast<std::int32_t>(scancode), sym,
                          SdlModFromBits(modBits), InjectedKind::Synthetic)) {
            return Reject(error, kCk2KeybindInject_Faulted, "SDL_PushEvent refused the event");
        }
        g_frontEnd.SyntheticKeyUp(scancode, nullptr);
        if (info != nullptr) {
            info->keyupEvents = 1;
            std::string text;
            info->isCharacter = InjectKeyText(scancode, modBits, &text) ? 1 : 0;
        }
        if (error != nullptr) error->clear();
        return kCk2KeybindInject_Ok;
    }

    const bool tap = action == kCk2KeybindInjectAction_Tap;
    if (!g_frontEnd.IsSyntheticHeld(scancode) &&
        g_frontEnd.SyntheticHeldCount() >= kMaxSyntheticHolds) {
        return Reject(error, kCk2KeybindInject_Faulted, "too many synthetic keys held");
    }
    const std::uint8_t modBits = static_cast<std::uint8_t>(modifiers);
    if (!PushKeyEvent(kSdlKeyDown, static_cast<std::int32_t>(scancode), sym,
                      SdlModFromBits(modBits), InjectedKind::Synthetic)) {
        return Reject(error, kCk2KeybindInject_Faulted, "SDL_PushEvent refused the event");
    }
    g_frontEnd.SyntheticKeyDown(scancode, modBits, tap);
    if (info != nullptr) {
        info->keydownEvents = 1;
        info->scheduledKeyups = tap ? 1 : 0;
    }
    std::string text;
    const bool hasText = InjectKeyText(scancode, modBits, &text) && !text.empty();
    if (hasText) {
        if (!PushTextEvent(text, InjectedKind::Synthetic)) {
            if (info != nullptr) info->isCharacter = 1;
            return Reject(error, kCk2KeybindInject_Faulted, "SDL_PushEvent refused the event");
        }
        if (info != nullptr) {
            info->textEvents = 1;
            info->isCharacter = 1;
        }
    }
    if (error != nullptr) error->clear();
    return kCk2KeybindInject_Ok;
}

std::uint32_t SyntheticInjectText(const std::string& text, Ck2KeybindInjectInfo* info,
                                  std::string* error) {
    if (info != nullptr && info->structSize != sizeof(Ck2KeybindInjectInfo)) {
        return Reject(error, kCk2KeybindInject_Faulted, "invalid inject info struct");
    }
    if (text.empty()) {
        return Reject(error, kCk2KeybindInject_InvalidText, "text is required");
    }
    if (text.size() > kMaxInjectTextBytes) {
        return Reject(error, kCk2KeybindInject_InvalidText, "text is too long (max 1024 bytes)");
    }
    std::vector<std::string> codepoints;
    if (!SplitUtf8Codepoints(text, &codepoints)) {
        return Reject(error, kCk2KeybindInject_InvalidText, "text is not valid UTF-8");
    }
    if (g_sdlPushEvent.load(std::memory_order_acquire) == nullptr) {
        return Reject(error, kCk2KeybindInject_Unavailable, "SDL_PushEvent is unavailable");
    }
    ClearInjectInfo(info);
    std::uint32_t pushed = 0;
    for (const std::string& codepoint : codepoints) {
        if (!PushTextEvent(codepoint, InjectedKind::Synthetic)) {
            if (info != nullptr) info->textEvents = pushed;
            return Reject(error, kCk2KeybindInject_Faulted, "SDL_PushEvent refused the event");
        }
        ++pushed;
    }
    if (info != nullptr) info->textEvents = pushed;
    if (error != nullptr) error->clear();
    return kCk2KeybindInject_Ok;
}

std::uint32_t SyntheticInjectMouse(std::int32_t x, std::int32_t y, std::uint32_t action,
                                   std::uint32_t button, std::uint32_t clicks,
                                   std::int32_t delta, Ck2KeybindMouseInfo* info,
                                   std::string* error) {
    if (info != nullptr && info->structSize != sizeof(Ck2KeybindMouseInfo))
        return Reject(error, kCk2KeybindInject_Faulted, "invalid inject info struct");
    const MouseInjectRequest request{x, y, action, button, clicks, delta};
    std::string invalid;
    if (!ValidateMouseInject(request, &invalid))
        return Reject(error, kCk2KeybindInject_InvalidPointer, invalid);
    const std::int32_t renderWidth = g_renderWidth.load(std::memory_order_acquire);
    const std::int32_t renderHeight = g_renderHeight.load(std::memory_order_acquire);
    if (renderWidth <= 0 || renderHeight <= 0)
        return Reject(error, kCk2KeybindInject_Unavailable, "the render grid is not known yet");
    if (!MouseInRenderBounds(x, y, renderWidth, renderHeight)) {
        char message[160];
        std::snprintf(message, sizeof(message),
                      "point (%d,%d) is outside the render area %dx%d", static_cast<int>(x),
                      static_cast<int>(y), static_cast<int>(renderWidth),
                      static_cast<int>(renderHeight));
        return Reject(error, kCk2KeybindInject_OutOfBounds, message);
    }
    if (g_mouseGetterOriginal.load(std::memory_order_acquire) == nullptr)
        return Reject(error, kCk2KeybindInject_Unavailable, "the mouse position hook is unavailable");
    if (g_sdlGetMouseStateOriginal.load(std::memory_order_acquire) == nullptr)
        return Reject(error, kCk2KeybindInject_Unavailable, "the SDL_GetMouseState hook is unavailable");
    if (g_sdlPushEvent.load(std::memory_order_acquire) == nullptr)
        return Reject(error, kCk2KeybindInject_Unavailable, "SDL_PushEvent is unavailable");
    ClearMouseInfo(info);
    if (info != nullptr) {
        info->x = x;
        info->y = y;
        info->renderWidth = renderWidth;
        info->renderHeight = renderHeight;
    }
    const bool wasActive = g_pointerActive.load(std::memory_order_relaxed);
    const std::int32_t previousX = g_pointerX.load(std::memory_order_relaxed);
    const std::int32_t previousY = g_pointerY.load(std::memory_order_relaxed);
    const std::uint8_t heldBefore = g_pointerButtons.load(std::memory_order_relaxed);
    MouseEventPlan plan;
    PlanMouseEvents(request, wasActive, previousX, previousY, heldBefore, &plan);
    if (plan.count == 0) return Reject(error, kCk2KeybindInject_Faulted, "empty mouse plan");
    if (plan.count > 1 && g_pendingMouse.size() >= kMaxPendingMouseBatches)
        return Reject(error, kCk2KeybindInject_Faulted, "the synthetic mouse event queue is full");
    g_pointerActive.store(true, std::memory_order_release);
    g_pointerX.store(x, std::memory_order_relaxed);
    g_pointerY.store(y, std::memory_order_relaxed);
    g_pointerButtons.store(plan.heldAfter, std::memory_order_relaxed);
    if (!PushMouseEvent(plan.events[0])) {
        if (info != nullptr) {
            info->events = 0;
            info->scheduled = 0;
            info->pointerActive = 1;
        }
        return Reject(error, kCk2KeybindInject_Faulted, "SDL_PushEvent refused the event");
    }
    if (plan.count > 1) {
        PendingMouseBatch batch;
        batch.count = plan.count - 1;
        batch.ticksLeft = 2;
        for (std::size_t i = 1; i < plan.count; ++i) batch.events[i - 1] = plan.events[i];
        g_pendingMouse.push_back(batch);
    }
    if (info != nullptr) {
        info->events = 1;
        info->scheduled = static_cast<std::uint32_t>(plan.count - 1);
        info->pointerActive = 1;
    }
    if (error != nullptr) error->clear();
    return kCk2KeybindInject_Ok;
}

Core* CorePtr() { return runtime::Current(); }

const GuiNameMap& GuiNames() { return g_guiNames; }

InputFrontEnd& FrontEnd() { return g_frontEnd; }

bool MenuIsOpen() {
    Core* core = runtime::Current();
    return core != nullptr && core->MenuOpen() != 0;
}

bool ActiveCarrier(KeyChord* chord) {
    if (!g_frontEnd.HasActiveCarrier()) return false;
    if (chord != nullptr) *chord = g_frontEnd.ActiveCarrierChord();
    return true;
}

std::uint32_t CharToScancode(std::uint32_t keycode) {
    SdlGetScancodeFromKeyFn fn = g_sdlGetScancodeFromKey.load(std::memory_order_acquire);
    if (fn == nullptr) return 0;
    const int scancode = fn(static_cast<std::int32_t>(keycode));
    return scancode > 0 ? static_cast<std::uint32_t>(scancode) : 0;
}

const FrontEndCounters& Counters() { return g_frontEnd.Counters(); }

bool Install(PluginHandle plugin, const Ck2seTrampolineInterface* trampoline) {
    if (trampoline == nullptr || trampoline->InstallByID == nullptr) return false;
    Core* core = runtime::Current();
    if (core == nullptr) return false;
    g_frontEnd.Reset(core);
    g_guiNames.Build(*core);
    g_menuWasOpen = false;
    g_pointerActive.store(false, std::memory_order_release);
    g_pointerButtons.store(0, std::memory_order_relaxed);
    g_pointerX.store(0, std::memory_order_relaxed);
    g_pointerY.store(0, std::memory_order_relaxed);
    g_pendingMouse.clear();
    g_renderWidth.store(0, std::memory_order_relaxed);
    g_renderHeight.store(0, std::memory_order_relaxed);
    g_mouseGetterOriginal.store(nullptr, std::memory_order_release);
    g_presentOriginal.store(nullptr, std::memory_order_release);
    g_sdlGetMouseStateOriginal.store(nullptr, std::memory_order_release);

    int installed = 0;

    if (InstallHookById(plugin, trampoline, kIdEventPump, reinterpret_cast<void*>(&PumpDetour),
                        "event pump", &g_pumpHook)) {
        g_pumpOriginal.store(ck2se::hook_original<PumpFn>(g_pumpHook),
                             std::memory_order_release);
        ++installed;
    }
    if (InstallHookById(plugin, trampoline, kIdPollKeys,
                        reinterpret_cast<void*>(&PollKeysDetour), "F10/F11 key poll",
                        &g_pollKeysHook)) {
        g_pollKeysOriginal.store(ck2se::hook_original<PollKeysFn>(g_pollKeysHook),
                                 std::memory_order_release);
        ++installed;
    }

    ck2se::HookHandle guiMatcher{};
    if (InstallHookById(plugin, trampoline, kIdGuiButtonMatcher,
                        reinterpret_cast<void*>(&dispatch::GuiButtonDetour),
                        "guiButton shortcut matcher", &guiMatcher)) {
        dispatch::SetGuiButtonOriginal(
            ck2se::hook_original<dispatch::GuiButtonMatcherFn>(guiMatcher));
        ++installed;
    }
    ck2se::HookHandle checkboxMatcher{};
    if (InstallHookById(plugin, trampoline, kIdCheckboxMatcher,
                        reinterpret_cast<void*>(&dispatch::CheckboxDetour),
                        "checkbox shortcut matcher", &checkboxMatcher)) {
        dispatch::SetCheckboxOriginal(
            ck2se::hook_original<dispatch::CheckboxMatcherFn>(checkboxMatcher));
        ++installed;
    }
    ck2se::HookHandle windowDispatch{};
    g_dispatchGateInstalled = false;
    if (InstallHookById(plugin, trampoline, kIdWindowDispatch,
                        reinterpret_cast<void*>(&dispatch::WindowDispatchDetour),
                        "GUI key dispatch gate", &windowDispatch)) {
        dispatch::SetWindowDispatchOriginal(
            ck2se::hook_original<dispatch::WindowDispatchFn>(windowDispatch));
        g_dispatchGateInstalled = true;
        ++installed;
    }

    if (InstallHookById(plugin, trampoline, kIdMouseGetter,
                        reinterpret_cast<void*>(&MouseGetterDetour), "mouse position getter",
                        &g_mouseGetterHook)) {
        g_mouseGetterOriginal.store(ck2se::hook_original<MouseGetterFn>(g_mouseGetterHook),
                                    std::memory_order_release);
        ++installed;
    }
    if (InstallHookById(plugin, trampoline, kIdPresent,
                        reinterpret_cast<void*>(&PresentDetour), "Present wrapper",
                        &g_presentHook)) {
        g_presentOriginal.store(ck2se::hook_original<PresentFn>(g_presentHook),
                                std::memory_order_release);
        ++installed;
    }

    HMODULE sdl = nullptr;
    if (ResolveSdl(&sdl)) {
        const bool haveByAddress = trampoline->interfaceVersion >= 2 &&
                                   trampoline->InstallByAddress != nullptr;
        void* pollTarget = reinterpret_cast<void*>(GetProcAddress(sdl, "SDL_PollEvent"));
        if (pollTarget == nullptr) {
            Log(kLogWarn, "refusal: SDL_PollEvent export was not found");
        } else if (!haveByAddress) {
            Log(kLogWarn, "refusal: InstallByAddress is unavailable; SDL_PollEvent is not hooked");
        } else {
            ck2se::HookHandle handle{};
            if (trampoline->InstallByAddress(plugin, pollTarget,
                                             reinterpret_cast<void*>(&SdlPollEventDetour),
                                             &handle)) {
                g_sdlPollHook = handle;
                g_sdlPollOriginal.store(ck2se::hook_original<SdlPollEventFn>(handle),
                                        std::memory_order_release);
                Log(kLogInfo, "hooked: SDL_PollEvent at %p, trampoline %p", handle.target,
                    handle.trampoline);
                ++installed;
            } else {
                Log(kLogWarn, "refusal: SDL_PollEvent hook was refused");
            }
        }
        void* keyboardTarget =
            reinterpret_cast<void*>(GetProcAddress(sdl, "SDL_GetKeyboardState"));
        if (keyboardTarget == nullptr) {
            Log(kLogWarn, "refusal: SDL_GetKeyboardState export was not found");
        } else if (!haveByAddress) {
            Log(kLogWarn,
                "refusal: InstallByAddress is unavailable; SDL_GetKeyboardState is not hooked");
        } else {
            ck2se::HookHandle handle{};
            if (trampoline->InstallByAddress(plugin, keyboardTarget,
                                             reinterpret_cast<void*>(&SdlGetKeyboardStateDetour),
                                             &handle)) {
                g_sdlKeyboardHook = handle;
                g_sdlKeyboardOriginal.store(ck2se::hook_original<SdlGetKeyboardStateFn>(handle),
                                            std::memory_order_release);
                Log(kLogInfo, "hooked: SDL_GetKeyboardState at %p, trampoline %p", handle.target,
                    handle.trampoline);
                ++installed;
            } else {
                Log(kLogWarn, "refusal: SDL_GetKeyboardState hook was refused");
            }
        }
        void* mouseStateTarget =
            reinterpret_cast<void*>(GetProcAddress(sdl, "SDL_GetMouseState"));
        if (mouseStateTarget == nullptr) {
            Log(kLogWarn, "refusal: SDL_GetMouseState export was not found");
        } else if (!haveByAddress) {
            Log(kLogWarn,
                "refusal: InstallByAddress is unavailable; SDL_GetMouseState is not hooked");
        } else {
            ck2se::HookHandle handle{};
            if (trampoline->InstallByAddress(plugin, mouseStateTarget,
                                             reinterpret_cast<void*>(&SdlGetMouseStateDetour),
                                             &handle)) {
                g_sdlMouseStateHook = handle;
                g_sdlGetMouseStateOriginal.store(
                    ck2se::hook_original<SdlGetMouseStateFn>(handle),
                    std::memory_order_release);
                Log(kLogInfo, "hooked: SDL_GetMouseState at %p, trampoline %p", handle.target,
                    handle.trampoline);
                ++installed;
            } else {
                Log(kLogWarn, "refusal: SDL_GetMouseState hook was refused");
            }
        }
    }

    Log(kLogInfo,
        "armed: %d hook(s) active; toggle '%s', menu gate, native capture, combos and camera pan "
        "%s; definitions are never rewritten",
        installed, core->ToggleChordString().c_str(),
        installed > 0 ? "ready" : "inert (hooks refused)");
    return true;
}

void ConfigureUserDirectory(const Ck2seUserDirectoryInterface* userDirectory,
                            const std::wstring& chosenDirectory) {
    g_userDirectory = userDirectory;
    g_userDirChosen = chosenDirectory;
    g_userDirTicks = 0;
    g_userDirDone = false;
}

void OnMenuOpenChanged(bool open) {
    g_frontEnd.OnMenuOpenChanged(open);
    if (open != g_menuWasOpen) {
        g_menuWasOpen = open;
        Log(kLogInfo, "input: menu gate %s", open ? "on" : "off");
    }
}

}  // namespace hooks
}  // namespace ck2keybind
