#include "ck2keybind_dispatch.h"

#include "ck2keybind_hooks.h"
#include "ck2keybind_input.h"

#include <atomic>
#include <cstdint>
#include <cstring>

namespace ck2keybind {
namespace dispatch {
namespace {

constexpr std::size_t kElementNameOffset = 0x10;
constexpr std::size_t kStringSizeOffset = 0x10;
constexpr std::size_t kStringCapacityOffset = 0x18;
constexpr std::size_t kSmallStringCapacity = 15;

constexpr std::size_t kGuiButtonPlainCode = 0x9C;
constexpr std::size_t kGuiButtonPlainChar = 0xA0;
constexpr std::size_t kGuiButtonPriorityCode = 0xA4;
constexpr std::size_t kGuiButtonPriorityChar = 0xA8;

constexpr std::size_t kCheckboxPlainCode = 0x124;
constexpr std::size_t kCheckboxPlainChar = 0x128;
constexpr std::size_t kCheckboxPriorityCode = 0x12C;
constexpr std::size_t kCheckboxPriorityChar = 0x130;

constexpr std::size_t kGuiEventTypeOffset = 8;
constexpr std::size_t kGuiEventConsumedOffset = 0x20;
constexpr std::size_t kGuiEventBytes = 0x30;

std::atomic<GuiButtonMatcherFn> g_guiButtonOriginal{nullptr};
std::atomic<CheckboxMatcherFn> g_checkboxOriginal{nullptr};
std::atomic<WindowDispatchFn> g_windowDispatchOriginal{nullptr};

void ReadControlName(const void* control, char* out, std::size_t capacity) {
    if (out == nullptr || capacity == 0) return;
    out[0] = '\0';
    if (control == nullptr) return;
    const auto* base = static_cast<const std::uint8_t*>(control) + kElementNameOffset;
    std::uint64_t size = 0;
    std::uint64_t capacityBytes = 0;
    std::memcpy(&size, base + kStringSizeOffset, sizeof(size));
    std::memcpy(&capacityBytes, base + kStringCapacityOffset, sizeof(capacityBytes));
    if (capacityBytes < size || size + 1 > capacity || size > 255) return;
    const char* data = nullptr;
    if (capacityBytes > kSmallStringCapacity) {
        std::memcpy(&data, base, sizeof(data));
        if (data == nullptr) return;
    } else {
        data = reinterpret_cast<const char*>(base);
    }
    std::memcpy(out, data, static_cast<std::size_t>(size));
    out[size] = '\0';
}

KeyDescriptor ReadDescriptor(const void* control, std::size_t codeOffset,
                             std::size_t charOffset) {
    KeyDescriptor descriptor;
    if (control == nullptr) return descriptor;
    const auto* base = static_cast<const std::uint8_t*>(control);
    std::memcpy(&descriptor.code, base + codeOffset, sizeof(descriptor.code));
    descriptor.isCharacter = base[charOffset];
    return descriptor;
}

std::int32_t EventType(const int* event) {
    std::int32_t type = 0;
    if (event == nullptr) return type;
    std::memcpy(&type, reinterpret_cast<const std::uint8_t*>(event) + kGuiEventTypeOffset,
                sizeof(type));
    return type;
}

std::int32_t EventCode(const int* event) {
    std::int32_t code = 0;
    if (event == nullptr) return code;
    std::memcpy(&code, reinterpret_cast<const std::uint8_t*>(event), sizeof(code));
    return code;
}

std::uint8_t EventIsCharacter(const int* event) {
    if (event == nullptr) return 0;
    return reinterpret_cast<const std::uint8_t*>(event)[4];
}

}  // namespace

void SetGuiButtonOriginal(GuiButtonMatcherFn original) {
    g_guiButtonOriginal.store(original, std::memory_order_release);
}

void SetCheckboxOriginal(CheckboxMatcherFn original) {
    g_checkboxOriginal.store(original, std::memory_order_release);
}

void SetWindowDispatchOriginal(WindowDispatchFn original) {
    g_windowDispatchOriginal.store(original, std::memory_order_release);
}

void GuiButtonDetour(void* control, int* event, void* param3, char priorityPass) {
    GuiButtonMatcherFn original = g_guiButtonOriginal.load(std::memory_order_acquire);
    if (original == nullptr) return;
    Core* core = hooks::CorePtr();
    if (control == nullptr || event == nullptr || core == nullptr) {
        original(control, event, param3, priorityPass);
        return;
    }
    KeyChord pending{};
    const bool carrier = hooks::ActiveCarrier(&pending);
    const std::int32_t type = EventType(event);
    char name[256] = {};
    ReadControlName(control, name, sizeof(name));
    const bool tableControl = hooks::GuiNames().Contains(name);
    const MatcherMode mode =
        DecideMatcherMode(carrier, type == 1, tableControl, hooks::MenuIsOpen());
    if (mode == MatcherMode::kPassOriginal) {
        original(control, event, param3, priorityPass);
        return;
    }
    if (mode == MatcherMode::kSuppress) return;

    const KeyDescriptor plain = ReadDescriptor(control, kGuiButtonPlainCode, kGuiButtonPlainChar);
    const KeyDescriptor priority =
        ReadDescriptor(control, kGuiButtonPriorityCode, kGuiButtonPriorityChar);
    const MatcherDecision decision =
        DecideCarrierMatch(*core, hooks::GuiNames(), name, plain, priority, pending,
                           priorityPass != 0, false, &hooks::CharToScancode);
    if (!decision.match) return;

    alignas(8) std::uint8_t synthetic[kGuiEventBytes];
    std::memcpy(synthetic, event, sizeof(synthetic));
    const std::int32_t code = decision.synthetic.code;
    std::memcpy(synthetic, &code, sizeof(code));
    synthetic[4] = decision.synthetic.isCharacter;
    original(control, reinterpret_cast<int*>(synthetic), param3, priorityPass);
    if (synthetic[kGuiEventConsumedOffset] != 0) {
        reinterpret_cast<std::uint8_t*>(event)[kGuiEventConsumedOffset] = 1;
    }
}

void CheckboxDetour(void* control, int* event) {
    CheckboxMatcherFn original = g_checkboxOriginal.load(std::memory_order_acquire);
    if (original == nullptr) return;
    Core* core = hooks::CorePtr();
    if (control == nullptr || event == nullptr || core == nullptr) {
        original(control, event);
        return;
    }
    KeyChord pending{};
    const bool carrier = hooks::ActiveCarrier(&pending);
    const std::int32_t type = EventType(event);
    char name[256] = {};
    ReadControlName(control, name, sizeof(name));
    const bool tableControl = hooks::GuiNames().Contains(name);
    const MatcherMode mode =
        DecideMatcherMode(carrier, type == 1, tableControl, hooks::MenuIsOpen());
    if (mode == MatcherMode::kPassOriginal) {
        original(control, event);
        return;
    }
    if (mode == MatcherMode::kSuppress) return;

    const KeyDescriptor plain = ReadDescriptor(control, kCheckboxPlainCode, kCheckboxPlainChar);
    const KeyDescriptor priority =
        ReadDescriptor(control, kCheckboxPriorityCode, kCheckboxPriorityChar);
    const MatcherDecision decision =
        DecideCarrierMatch(*core, hooks::GuiNames(), name, plain, priority, pending, false, true,
                           &hooks::CharToScancode);
    if (!decision.match) return;

    alignas(8) std::uint8_t synthetic[kGuiEventBytes];
    std::memcpy(synthetic, event, sizeof(synthetic));
    const std::int32_t code = decision.synthetic.code;
    std::memcpy(synthetic, &code, sizeof(code));
    synthetic[4] = decision.synthetic.isCharacter;
    original(control, reinterpret_cast<int*>(synthetic));
    if (synthetic[kGuiEventConsumedOffset] != 0) {
        reinterpret_cast<std::uint8_t*>(event)[kGuiEventConsumedOffset] = 1;
    }
}

void WindowDispatchDetour(void* app, int* event, void* param3) {
    WindowDispatchFn original = g_windowDispatchOriginal.load(std::memory_order_acquire);
    if (original == nullptr) {
        Log(kLogError, "keybind: GUI key dispatch trampoline is missing");
        return;
    }
    if (event == nullptr) {
        original(app, event, param3);
        return;
    }
    // The pump (24172) enqueues key events into the active root's queue; the
    // view tick drain (22700) later calls 22702 to dispatch each queued event.
    // The injected F12 KEYDOWN and KEYUP are polled in the same pump call, so
    // the pending chord cannot key off SDL_PollEvent at all: bind it to the
    // carrier event here for the duration of this 22702 call only.
    const std::int32_t type = EventType(event);
    const bool looksLikeCarrier =
        type == 1 && EventCode(event) == 0x45 && EventIsCharacter(event) == 0;
    InputFrontEnd& front = hooks::FrontEnd();
    const CarrierDispatch dispatch = front.BeginDispatch(looksLikeCarrier);
    if (dispatch == CarrierDispatch::kCarrierStale) {
        front.EndDispatch();
        return;
    }
    if (hooks::MenuIsOpen() && type == 1) {
        front.EndDispatch();
        return;
    }
    original(app, event, param3);
    front.EndDispatch();
}

}  // namespace dispatch
}  // namespace ck2keybind
