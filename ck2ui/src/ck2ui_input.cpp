// Pointer, keyboard and tooltip hooks routed to the CK2UI engine. SDL events are
// observed at SDL_PollEvent and the game's mouse dispatch seam; the game keeps its
// normal input unless the pointer is over (or captured by) an interactive view or a
// view owns keyboard capture.

#include "ck2ui_internal.h"

#include <windows.h>

#include <atomic>
#include <cstdint>
#include <cstring>

namespace ck2ui::input {
namespace {

constexpr std::uint64_t kIdMouseButtonDispatch = 24871ull;
constexpr std::uint64_t kIdMouseMoveDispatch = 24870ull;
constexpr std::uint64_t kIdTooltipFrame = 11978ull;

constexpr std::uint32_t kSdlMouseMotion = 0x400;
constexpr std::uint32_t kSdlMouseButtonDown = 0x401;
constexpr std::uint32_t kSdlMouseButtonUp = 0x402;
constexpr std::uint32_t kSdlMouseWheel = 0x403;
constexpr std::uint32_t kSdlKeyDown = 0x300;
constexpr std::uint32_t kSdlKeyUp = 0x301;
constexpr std::uint32_t kSdlTextEditing = 0x302;
constexpr std::uint32_t kSdlTextInput = 0x303;
constexpr std::size_t kSdlMouseXYOffset = 20;
constexpr std::size_t kSdlMouseButtonOffset = 16;
constexpr std::size_t kSdlWheelYOffset = 20;
constexpr std::size_t kSdlKeyRepeatOffset = 13;
constexpr std::size_t kSdlKeyScancodeOffset = 16;
constexpr std::size_t kSdlKeySymOffset = 20;
constexpr std::size_t kSdlKeyModOffset = 24;
constexpr std::uint16_t kSdlKmodAlt = 0x0300;
constexpr int kSdlNumScancodes = 512;

using SdlGetMouseStateFn = std::uint32_t (*)(int*, int*);
using SdlPollEventFn = int (*)(void*);
using SdlGetKeyboardStateFn = const unsigned char* (*)(int*);
using MouseButtonDispatchFn = std::uint64_t (*)(void*, int, std::uint32_t, std::uint32_t);
using MouseMoveDispatchFn = std::uint8_t (*)(void*);
using TooltipFrameFn = void (*)(void*);

std::atomic<SdlGetMouseStateFn> g_getMouseState{nullptr};
std::atomic<SdlPollEventFn> g_sdlPollEventOriginal{nullptr};
std::atomic<SdlGetKeyboardStateFn> g_sdlGetKeyboardStateOriginal{nullptr};
std::atomic<MouseButtonDispatchFn> g_mouseButtonOriginal{nullptr};
std::atomic<MouseMoveDispatchFn> g_mouseMoveOriginal{nullptr};
std::atomic<TooltipFrameFn> g_tooltipOriginal{nullptr};

ck2se::HookHandle g_mouseButtonHook{};
ck2se::HookHandle g_mouseMoveHook{};
ck2se::HookHandle g_tooltipHook{};
ck2se::HookHandle g_sdlPollEventHook{};
ck2se::HookHandle g_sdlKeyboardHook{};

ViewId g_pointerCapture = nullptr;
ViewId g_hoverView = nullptr;
ViewId g_keyDownOwner[256] = {};
bool g_tooltipGated = false;
bool g_haveLastPointer = false;
int g_lastPointerX = 0;
int g_lastPointerY = 0;

bool ReadPointer(int* x, int* y) {
    SdlGetMouseStateFn getState = g_getMouseState.load(std::memory_order_acquire);
    if (getState != nullptr) {
        int px = 0;
        int py = 0;
        getState(&px, &py);
        *x = px;
        *y = py;
        return true;
    }
    if (!g_haveLastPointer) return false;
    *x = g_lastPointerX;
    *y = g_lastPointerY;
    return true;
}

bool CaptureValid() {
    if (g_pointerCapture == nullptr) return false;
    if (!engine::IsInteractiveView(g_pointerCapture)) {
        g_pointerCapture = nullptr;
        return false;
    }
    return true;
}

bool SendMouse(ViewId view, browser::MouseKind kind, int clientX, int clientY, std::uint32_t mouseData) {
    if (view == nullptr) return false;
    Rect rect{};
    std::uint64_t document = 0;
    if (!engine::GetInteractiveViewInfo(view, &rect, &document)) return false;
    const int localX = clientX - rect.x;
    const int localY = clientY - rect.y;
    browser::SendMouseInput(view, document, kind, localX, localY, mouseData);
    return true;
}

void UpdatePointerFromEvent(const unsigned char* bytes) {
    int x = 0;
    int y = 0;
    std::memcpy(&x, bytes + kSdlMouseXYOffset, sizeof(x));
    std::memcpy(&y, bytes + kSdlMouseXYOffset + sizeof(x), sizeof(y));
    g_lastPointerX = x;
    g_lastPointerY = y;
    g_haveLastPointer = true;
}

bool HandleLeftDown(int x, int y) {
    ViewId target = CaptureValid() ? g_pointerCapture : engine::HitTestInteractive(x, y);
    if (target == nullptr) {
        engine::HandlePointerPress(nullptr);
        return false;
    }
    if (g_pointerCapture == nullptr) g_pointerCapture = target;
    engine::HandlePointerPress(target);
    SendMouse(target, browser::MouseKind::LeftDown, x, y, 0);
    g_hoverView = target;
    return true;
}

bool HandleLeftUp(int x, int y) {
    if (!CaptureValid()) return false;
    const ViewId target = g_pointerCapture;
    g_pointerCapture = nullptr;
    SendMouse(target, browser::MouseKind::LeftUp, x, y, 0);
    return true;
}

bool HandleOtherButton(int button, bool down, int x, int y) {
    ViewId target = CaptureValid() ? g_pointerCapture : engine::HitTestInteractive(x, y);
    if (target == nullptr) return false;
    browser::MouseKind kind = browser::MouseKind::Move;
    if (button == 2) {
        kind = down ? browser::MouseKind::MiddleDown : browser::MouseKind::MiddleUp;
    } else if (button == 3) {
        kind = down ? browser::MouseKind::RightDown : browser::MouseKind::RightUp;
    } else {
        return false;
    }
    if (down) engine::HandlePointerPress(target);
    SendMouse(target, kind, x, y, 0);
    return true;
}

bool HandleWheel(int x, int y, int wheelY) {
    ViewId target = CaptureValid() ? g_pointerCapture : engine::HitTestInteractive(x, y);
    if (target == nullptr) return false;
    const std::uint32_t data =
        static_cast<std::uint32_t>(wheelY) * 120u;
    SendMouse(target, browser::MouseKind::Wheel, x, y, data);
    return true;
}

void HandlePointerMove(int x, int y) {
    if (CaptureValid()) {
        SendMouse(g_pointerCapture, browser::MouseKind::Move, x, y, 0);
        return;
    }
    const ViewId hit = engine::HitTestInteractive(x, y);
    if (g_hoverView != nullptr && g_hoverView != hit) {
        if (engine::IsInteractiveView(g_hoverView)) {
            SendMouse(g_hoverView, browser::MouseKind::Leave, 0, 0, 0);
        }
    }
    g_hoverView = hit;
    if (hit != nullptr) SendMouse(hit, browser::MouseKind::Move, x, y, 0);
}

void SwallowSdlEvent(void* rawEvent) {
    const std::uint32_t ignored = 0;
    std::memcpy(rawEvent, &ignored, sizeof(ignored));
}

bool ConsumeSdlMouseEvent(void* rawEvent) {
    if (rawEvent == nullptr) return false;
    auto* bytes = static_cast<unsigned char*>(rawEvent);
    std::uint32_t type = 0;
    std::memcpy(&type, bytes, sizeof(type));
    if (type == kSdlMouseMotion) {
        UpdatePointerFromEvent(bytes);
        const bool over = CaptureValid() ||
                          engine::HitTestInteractive(g_lastPointerX, g_lastPointerY) != nullptr;
        if (over || g_hoverView != nullptr) HandlePointerMove(g_lastPointerX, g_lastPointerY);
        if (over) {
            SwallowSdlEvent(rawEvent);
            return true;
        }
        return false;
    }
    if (type == kSdlMouseButtonDown || type == kSdlMouseButtonUp) {
        UpdatePointerFromEvent(bytes);
        std::uint8_t button = 0;
        std::memcpy(&button, bytes + kSdlMouseButtonOffset, sizeof(button));
        const int x = g_lastPointerX;
        const int y = g_lastPointerY;
        const bool down = type == kSdlMouseButtonDown;
        bool swallow = false;
        if (button == 1) {
            swallow = down ? HandleLeftDown(x, y) : HandleLeftUp(x, y);
        } else {
            swallow = HandleOtherButton(button, down, x, y);
        }
        if (swallow) SwallowSdlEvent(rawEvent);
        return swallow;
    }
    if (type == kSdlMouseWheel) {
        std::int32_t wheelY = 0;
        std::memcpy(&wheelY, bytes + kSdlWheelYOffset, sizeof(wheelY));
        int x = 0;
        int y = 0;
        if (!ReadPointer(&x, &y)) return false;
        if (HandleWheel(x, y, wheelY)) {
            SwallowSdlEvent(rawEvent);
            return true;
        }
    }
    return false;
}

std::uint32_t VkFromSdlKey(std::uint32_t sym, bool* extended) {
    *extended = false;
    if ((sym & 0x40000000u) != 0) {
        const std::uint32_t scancode = sym & 0xffu;
        if (scancode >= 58 && scancode <= 69) return VK_F1 + (scancode - 58);
        if (scancode >= 89 && scancode <= 97) return VK_NUMPAD1 + (scancode - 89);
        switch (scancode) {
            case 57: return VK_CAPITAL;
            case 70: return VK_SNAPSHOT;
            case 71: return VK_SCROLL;
            case 72: return VK_PAUSE;
            case 73: *extended = true; return VK_INSERT;
            case 74: *extended = true; return VK_HOME;
            case 75: *extended = true; return VK_PRIOR;
            case 76: *extended = true; return VK_DELETE;
            case 77: *extended = true; return VK_END;
            case 78: *extended = true; return VK_NEXT;
            case 79: *extended = true; return VK_RIGHT;
            case 80: *extended = true; return VK_LEFT;
            case 81: *extended = true; return VK_DOWN;
            case 82: *extended = true; return VK_UP;
            case 83: return VK_NUMLOCK;
            case 84: *extended = true; return VK_DIVIDE;
            case 85: return VK_MULTIPLY;
            case 86: return VK_SUBTRACT;
            case 87: return VK_ADD;
            case 88: *extended = true; return VK_RETURN;
            case 98: return VK_NUMPAD0;
            case 99: return VK_DECIMAL;
            case 224: return VK_LCONTROL;
            case 225: return VK_LSHIFT;
            case 226: return VK_LMENU;
            case 227: return VK_LWIN;
            case 228: *extended = true; return VK_RCONTROL;
            case 229: return VK_RSHIFT;
            case 230: *extended = true; return VK_RMENU;
            case 231: *extended = true; return VK_RWIN;
            default: return 0;
        }
    }
    if (sym == 8) return VK_BACK;
    if (sym == 9) return VK_TAB;
    if (sym == 13) return VK_RETURN;
    if (sym == 27) return VK_ESCAPE;
    if (sym == 127) return VK_DELETE;
    if (sym >= 32 && sym <= 126) {
        const SHORT vk = VkKeyScanW(static_cast<wchar_t>(sym));
        if (vk != -1) return static_cast<std::uint32_t>(vk & 0xff);
        if (sym >= 'a' && sym <= 'z') return sym - 'a' + 'A';
        if (sym >= 'A' && sym <= 'Z') return sym;
        if (sym >= '0' && sym <= '9') return sym;
    }
    return 0;
}

std::uint32_t ScanFromVk(std::uint32_t vk) {
    if (vk == 0) return 0;
    UINT scan = MapVirtualKeyW(vk, MAPVK_VK_TO_VSC);
    if (scan == 0) scan = MapVirtualKeyW(vk & 0xffu, MAPVK_VK_TO_VSC);
    return scan & 0xffu;
}

bool SendKeyToOwner(ViewId owner, bool down, std::uint32_t vk, std::uint32_t scan,
                    bool extended, bool alt, bool repeat, const wchar_t* chars, int charCount) {
    if (owner == nullptr) return false;
    Rect rect{};
    std::uint64_t document = 0;
    if (!engine::GetInteractiveViewInfo(owner, &rect, &document)) return false;
    browser::SendKeyInput(owner, document, down, vk, scan, extended, alt, repeat, chars,
                          charCount);
    return true;
}

bool ConsumeSdlKeyboardEvent(void* rawEvent) {
    if (rawEvent == nullptr) return false;
    auto* bytes = static_cast<unsigned char*>(rawEvent);
    std::uint32_t type = 0;
    std::memcpy(&type, bytes, sizeof(type));
    if (type != kSdlKeyDown && type != kSdlKeyUp && type != kSdlTextEditing &&
        type != kSdlTextInput) {
        return false;
    }
    const ViewId owner = engine::KeyboardCaptureOwner();
    if (type == kSdlTextEditing || type == kSdlTextInput) {
        if (owner == nullptr) return false;
        SwallowSdlEvent(rawEvent);
        return true;
    }
    std::int32_t scancode = 0;
    std::uint32_t sym = 0;
    std::uint16_t mod = 0;
    std::memcpy(&scancode, bytes + kSdlKeyScancodeOffset, sizeof(scancode));
    std::memcpy(&sym, bytes + kSdlKeySymOffset, sizeof(sym));
    std::memcpy(&mod, bytes + kSdlKeyModOffset, sizeof(mod));
    const bool repeat = bytes[kSdlKeyRepeatOffset] != 0;
    const bool down = type == kSdlKeyDown;
    const bool inRange = scancode >= 0 && scancode < 256;
    const ViewId tracked =
        inRange ? g_keyDownOwner[static_cast<std::size_t>(scancode)] : nullptr;

    if (!down) {
        if (tracked == nullptr) {
            if (owner == nullptr) return false;
            SwallowSdlEvent(rawEvent);
            return true;
        }
        if (inRange) g_keyDownOwner[static_cast<std::size_t>(scancode)] = nullptr;
        bool extended = false;
        const std::uint32_t vk = VkFromSdlKey(sym, &extended);
        const std::uint32_t scan = ScanFromVk(vk);
        const bool alt = (mod & kSdlKmodAlt) != 0;
        SendKeyToOwner(tracked, false, vk, scan, extended, alt, false, nullptr, 0);
        SwallowSdlEvent(rawEvent);
        if (vk == VK_ESCAPE) {
            const ViewId current = engine::KeyboardCaptureOwner();
            Rect rect{};
            std::uint64_t document = 0;
            if (current != nullptr &&
                engine::GetInteractiveViewInfo(current, &rect, &document)) {
                engine::PageReleaseKeyboard(current, document);
            }
        }
        return true;
    }

    if (owner == nullptr) return false;
    if (scancode < 0 || scancode >= 256) {
        SwallowSdlEvent(rawEvent);
        return true;
    }
    bool extended = false;
    const std::uint32_t vk = VkFromSdlKey(sym, &extended);
    const std::uint32_t scan = ScanFromVk(vk);
    const bool alt = (mod & kSdlKmodAlt) != 0;
    wchar_t chars[4] = {};
    int charCount = 0;
    if (vk != 0) {
        BYTE keyboardState[256] = {};
        if (GetKeyboardState(keyboardState)) {
            wchar_t buffer[4] = {};
            const int produced = ToUnicode(vk, scan, keyboardState, buffer, 4, 0);
            if (produced > 0) {
                for (int i = 0; i < produced && charCount < 4; ++i) {
                    const wchar_t ch = buffer[i];
                    if (ch >= 0x20 || ch == 8 || ch == 9 || ch == 13 || ch == 27) {
                        chars[charCount++] = ch;
                    }
                }
            }
        }
    }
    g_keyDownOwner[static_cast<std::size_t>(scancode)] = owner;
    SendKeyToOwner(owner, true, vk, scan, extended, alt, repeat, chars, charCount);
    SwallowSdlEvent(rawEvent);
    return true;
}

int SdlPollEventDetour(void* event) {
    SdlPollEventFn original = g_sdlPollEventOriginal.load(std::memory_order_acquire);
    if (original == nullptr) {
        static std::atomic<bool> logged{false};
        if (!logged.exchange(true, std::memory_order_relaxed)) {
            Log(kLogLevel_Error, "input: SDL_PollEvent trampoline is missing; passing no events");
        }
        return 0;
    }
    const int result = original(event);
    if (result == 0 || event == nullptr) return result;
    __try {
        if (!ConsumeSdlKeyboardEvent(event)) ConsumeSdlMouseEvent(event);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        static std::atomic<bool> logged{false};
        if (!logged.exchange(true, std::memory_order_relaxed)) {
            Log(kLogLevel_Warn, "input: an exception occurred while filtering an SDL event");
        }
    }
    return result;
}

const unsigned char* SdlGetKeyboardStateDetour(int* numkeys) {
    SdlGetKeyboardStateFn original =
        g_sdlGetKeyboardStateOriginal.load(std::memory_order_acquire);
    if (original == nullptr) {
        static std::atomic<bool> logged{false};
        if (!logged.exchange(true, std::memory_order_relaxed)) {
            Log(kLogLevel_Error, "input: SDL_GetKeyboardState trampoline is missing");
        }
        static const unsigned char zeros[kSdlNumScancodes] = {};
        if (numkeys != nullptr) *numkeys = kSdlNumScancodes;
        return zeros;
    }
    if (engine::KeyboardCaptureActive()) {
        static const unsigned char zeros[kSdlNumScancodes] = {};
        if (numkeys != nullptr) *numkeys = kSdlNumScancodes;
        return zeros;
    }
    return original(numkeys);
}

std::uint64_t MouseButtonDetour(void* self, int kind, std::uint32_t a, std::uint32_t b) {
    MouseButtonDispatchFn original = g_mouseButtonOriginal.load(std::memory_order_acquire);
    if (original == nullptr) {
        static std::atomic<bool> logged{false};
        if (!logged.exchange(true, std::memory_order_relaxed)) {
            Log(kLogLevel_Error, "input: mouse button dispatch trampoline is missing");
        }
        return 0;
    }
    bool swallow = false;
    __try {
        int x = 0;
        int y = 0;
        if (ReadPointer(&x, &y)) {
            const bool capture = CaptureValid();
            const ViewId hit = capture ? g_pointerCapture : engine::HitTestInteractive(x, y);
            if (hit != nullptr) {
                swallow = true;
                if (kind == 1) {
                    swallow = HandleLeftDown(x, y);
                } else if (kind == 4) {
                    swallow = HandleLeftUp(x, y);
                } else if (kind == 0) {
                    swallow = HandleWheel(x, y, static_cast<int>(b));
                } else if (kind == 2) {
                    engine::HandlePointerPress(hit);
                    SendMouse(hit, browser::MouseKind::RightDown, x, y, 0);
                } else if (kind == 3) {
                    engine::HandlePointerPress(hit);
                    SendMouse(hit, browser::MouseKind::MiddleDown, x, y, 0);
                } else if (kind == 5) {
                    SendMouse(hit, browser::MouseKind::RightUp, x, y, 0);
                } else if (kind == 6) {
                    SendMouse(hit, browser::MouseKind::MiddleUp, x, y, 0);
                }
            } else if (kind == 1) {
                engine::HandlePointerPress(nullptr);
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        swallow = false;
        static std::atomic<bool> logged{false};
        if (!logged.exchange(true, std::memory_order_relaxed)) {
            Log(kLogLevel_Warn, "input: mouse button routing faulted; the event passed through");
        }
    }
    if (swallow) return 1;
    return original(self, kind, a, b);
}

std::uint8_t MouseMoveDetour(void* self) {
    MouseMoveDispatchFn original = g_mouseMoveOriginal.load(std::memory_order_acquire);
    if (original == nullptr) {
        static std::atomic<bool> logged{false};
        if (!logged.exchange(true, std::memory_order_relaxed)) {
            Log(kLogLevel_Error, "input: mouse move dispatch trampoline is missing");
        }
        return 0;
    }
    const std::uint8_t result = original(self);
    __try {
        int x = 0;
        int y = 0;
        if (ReadPointer(&x, &y)) HandlePointerMove(x, y);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        static std::atomic<bool> logged{false};
        if (!logged.exchange(true, std::memory_order_relaxed)) {
            Log(kLogLevel_Warn, "input: pointer move routing faulted");
        }
    }
    return result;
}

void HideTooltipForFrame(void* frame) {
    auto* bytes = static_cast<unsigned char*>(frame);
    auto* box = *reinterpret_cast<void**>(bytes + 0x308);
    if (box != nullptr) {
        auto** vtable = *reinterpret_cast<void***>(box);
        if (vtable != nullptr) {
            auto hide = reinterpret_cast<void (*)(void*)>(vtable[0xf]);
            if (hide != nullptr) hide(box);
        }
    }
    auto* text = bytes + 0x2e0;
    const std::uint64_t capacity = *reinterpret_cast<std::uint64_t*>(text + 0x18);
    char* data = capacity < 0x10 ? reinterpret_cast<char*>(text)
                                 : *reinterpret_cast<char**>(text);
    if (data != nullptr) data[0] = '\0';
    *reinterpret_cast<std::uint64_t*>(text + 0x10) = 0;
}

void TooltipFrameDetour(void* frame) {
    TooltipFrameFn original = g_tooltipOriginal.load(std::memory_order_acquire);
    if (original == nullptr) {
        static std::atomic<bool> logged{false};
        if (!logged.exchange(true, std::memory_order_relaxed)) {
            Log(kLogLevel_Error, "input: tooltip frame trampoline is missing");
        }
        return;
    }
    bool suppress = false;
    if (frame != nullptr) {
        __try {
            if (CaptureValid()) {
                suppress = true;
            } else {
                int x = 0;
                int y = 0;
                if (ReadPointer(&x, &y)) suppress = engine::HitTestInteractive(x, y) != nullptr;
            }
            if (suppress) HideTooltipForFrame(frame);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            suppress = false;
            static std::atomic<bool> logged{false};
            if (!logged.exchange(true, std::memory_order_relaxed)) {
                Log(kLogLevel_Warn, "input: tooltip suppression faulted; tooltip frame ran unchanged");
            }
        }
    }
    if (suppress != g_tooltipGated) {
        g_tooltipGated = suppress;
        Log(kLogLevel_Info, "input: tooltip gate %s", suppress ? "on" : "off");
    }
    if (suppress) return;
    original(frame);
}

bool ResolveSdl() {
    HMODULE module = GetModuleHandleA("SDL2.dll");
    if (module == nullptr) module = LoadLibraryA("SDL2.dll");
    if (module == nullptr) {
        Log(kLogLevel_Error, "input: SDL2.dll is unavailable; pointer and keyboard gates are inert");
        return false;
    }
    const auto getState =
        reinterpret_cast<SdlGetMouseStateFn>(GetProcAddress(module, "SDL_GetMouseState"));
    if (getState == nullptr) {
        Log(kLogLevel_Warn, "input: SDL_GetMouseState is unavailable; pointer reads use SDL events");
    } else {
        g_getMouseState.store(getState, std::memory_order_release);
    }
    return true;
}

}  // namespace

bool Install(PluginHandle plugin, const Ck2seTrampolineInterface* trampoline) {
    if (trampoline == nullptr || trampoline->interfaceVersion < kInterfaceVersion_Trampoline ||
        trampoline->InstallByID == nullptr) {
        Log(kLogLevel_Error, "input: trampoline interface is missing; input hooks not installed");
        return false;
    }
    if (trampoline->InstallByID(plugin, kIdMouseButtonDispatch,
                                reinterpret_cast<void*>(&MouseButtonDetour),
                                &g_mouseButtonHook)) {
        g_mouseButtonOriginal.store(
            ck2se::hook_original<MouseButtonDispatchFn>(g_mouseButtonHook),
            std::memory_order_release);
    } else {
        Log(kLogLevel_Error, "input: mouse button dispatch hook (id 24871) was refused");
    }
    if (trampoline->InstallByID(plugin, kIdMouseMoveDispatch,
                                reinterpret_cast<void*>(&MouseMoveDetour), &g_mouseMoveHook)) {
        g_mouseMoveOriginal.store(
            ck2se::hook_original<MouseMoveDispatchFn>(g_mouseMoveHook),
            std::memory_order_release);
    } else {
        Log(kLogLevel_Error, "input: mouse move dispatch hook (id 24870) was refused");
    }
    if (trampoline->InstallByID(plugin, kIdTooltipFrame,
                                reinterpret_cast<void*>(&TooltipFrameDetour), &g_tooltipHook)) {
        g_tooltipOriginal.store(ck2se::hook_original<TooltipFrameFn>(g_tooltipHook),
                                std::memory_order_release);
    } else {
        Log(kLogLevel_Error, "input: tooltip frame hook (id 11978) was refused");
    }

    if (!ResolveSdl()) return true;
    const bool haveByAddress =
        trampoline->interfaceVersion >= 2 && trampoline->InstallByAddress != nullptr;
    HMODULE module = GetModuleHandleA("SDL2.dll");
    if (module == nullptr) module = LoadLibraryA("SDL2.dll");
    if (module == nullptr) return true;
    void* pollTarget = reinterpret_cast<void*>(GetProcAddress(module, "SDL_PollEvent"));
    if (pollTarget == nullptr) {
        Log(kLogLevel_Error, "input: SDL_PollEvent export was not found");
    } else if (!haveByAddress) {
        Log(kLogLevel_Error, "input: InstallByAddress is unavailable; SDL_PollEvent is not hooked");
    } else if (trampoline->InstallByAddress(plugin, pollTarget,
                                            reinterpret_cast<void*>(&SdlPollEventDetour),
                                            &g_sdlPollEventHook)) {
        g_sdlPollEventOriginal.store(ck2se::hook_original<SdlPollEventFn>(g_sdlPollEventHook),
                                     std::memory_order_release);
    } else {
        Log(kLogLevel_Error, "input: SDL_PollEvent hook was refused");
    }
    void* keyboardTarget =
        reinterpret_cast<void*>(GetProcAddress(module, "SDL_GetKeyboardState"));
    if (keyboardTarget == nullptr) {
        Log(kLogLevel_Error, "input: SDL_GetKeyboardState export was not found");
    } else if (!haveByAddress) {
        Log(kLogLevel_Error, "input: InstallByAddress is unavailable; SDL_GetKeyboardState is not hooked");
    } else if (trampoline->InstallByAddress(plugin, keyboardTarget,
                                            reinterpret_cast<void*>(&SdlGetKeyboardStateDetour),
                                            &g_sdlKeyboardHook)) {
        g_sdlGetKeyboardStateOriginal.store(
            ck2se::hook_original<SdlGetKeyboardStateFn>(g_sdlKeyboardHook),
            std::memory_order_release);
    } else {
        Log(kLogLevel_Error, "input: SDL_GetKeyboardState hook was refused");
    }
    Log(kLogLevel_Info, "hooks: input hooks installed (mouse, keyboard, tooltip)");
    return true;
}

void Shutdown() {
    // Hooks belong to the loaded plugin for process lifetime; CK2SE has no unload step.
}

}  // namespace ck2ui::input
