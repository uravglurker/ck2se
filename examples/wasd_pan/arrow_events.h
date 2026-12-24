#pragma once

#include <cstddef>
#include <cstdint>

namespace wasd {

inline constexpr std::size_t kLeft = 0;
inline constexpr std::size_t kRight = 1;
inline constexpr std::size_t kUp = 2;
inline constexpr std::size_t kDown = 3;
inline constexpr std::size_t kDirections = 4;

inline constexpr std::uint32_t kEventKeyDown = 0x300;
inline constexpr std::uint32_t kEventKeyUp = 0x301;

inline constexpr std::int32_t kArrowScancode[kDirections] = {80, 79, 82, 81};
inline constexpr std::int32_t kArrowSym[kDirections] = {
    0x40000050,  // SDLK_LEFT
    0x4000004F,  // SDLK_RIGHT
    0x40000052,  // SDLK_UP
    0x40000051,  // SDLK_DOWN
};

inline constexpr std::int32_t kPhysicalScancode[kDirections] = {4, 7, 26, 22};

inline constexpr char kPhysicalLetter[kDirections] = {'a', 'd', 'w', 's'};

struct KeyEvent {
    std::uint32_t type;
    std::int32_t scancode;
    std::int32_t sym;
    bool repeat;
};

struct DirectionState {
    bool wasDown = false;
};

struct Plan {
    KeyEvent events[kDirections];
    std::size_t count = 0;
};

inline Plan PlanEvents(DirectionState states[kDirections], const bool down[kDirections]) {
    Plan plan{};
    for (std::size_t index = 0; index < kDirections; ++index) {
        if (down[index] && !states[index].wasDown) {
            plan.events[plan.count++] =
                KeyEvent{kEventKeyDown, kArrowScancode[index], kArrowSym[index], false};
        } else if (!down[index] && states[index].wasDown) {
            plan.events[plan.count++] =
                KeyEvent{kEventKeyUp, kArrowScancode[index], kArrowSym[index], false};
        }
        states[index].wasDown = down[index];
    }
    return plan;
}

}  // namespace wasd
