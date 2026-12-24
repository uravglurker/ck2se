#include "arrow_events.h"

#include <cstdio>
#include <cstring>

namespace {

int g_failures = 0;
int g_checks = 0;

void check(bool condition, const char* what) {
    ++g_checks;
    if (!condition) {
        std::printf("  FAIL %s\n", what);
        ++g_failures;
    }
}

void checkEq(std::size_t actual, std::size_t expected, const char* what) {
    ++g_checks;
    if (actual != expected) {
        std::printf("  FAIL %s: got %zu expected %zu\n", what, actual, expected);
        ++g_failures;
    }
}

void test_tables() {
    check(wasd::kPhysicalScancode[wasd::kLeft] == 4, "A is scancode 4");
    check(wasd::kPhysicalScancode[wasd::kRight] == 7, "D is scancode 7");
    check(wasd::kPhysicalScancode[wasd::kUp] == 26, "W is scancode 26");
    check(wasd::kPhysicalScancode[wasd::kDown] == 22, "S is scancode 22");

    check(wasd::kPhysicalLetter[wasd::kLeft] == 'a', "left is the A key");
    check(wasd::kPhysicalLetter[wasd::kRight] == 'd', "right is the D key");
    check(wasd::kPhysicalLetter[wasd::kUp] == 'w', "up is the W key");
    check(wasd::kPhysicalLetter[wasd::kDown] == 's', "down is the S key");

    check(wasd::kArrowScancode[wasd::kLeft] == 80, "left arrow is scancode 80");
    check(wasd::kArrowScancode[wasd::kRight] == 79, "right arrow is scancode 79");
    check(wasd::kArrowScancode[wasd::kUp] == 82, "up arrow is scancode 82");
    check(wasd::kArrowScancode[wasd::kDown] == 81, "down arrow is scancode 81");

    check(wasd::kArrowSym[wasd::kLeft] == 0x40000050, "SDLK_LEFT");
    check(wasd::kArrowSym[wasd::kRight] == 0x4000004F, "SDLK_RIGHT");
    check(wasd::kArrowSym[wasd::kUp] == 0x40000052, "SDLK_UP");
    check(wasd::kArrowSym[wasd::kDown] == 0x40000051, "SDLK_DOWN");
}

void test_idle() {
    wasd::DirectionState state[wasd::kDirections]{};
    bool down[wasd::kDirections] = {false, false, false, false};
    for (int frame = 0; frame < 10; ++frame) {
        checkEq(wasd::PlanEvents(state, down).count, 0, "idle pushes nothing");
    }
}

void test_hold_presses_once() {
    wasd::DirectionState state[wasd::kDirections]{};
    bool down[wasd::kDirections] = {false, false, false, false};
    down[wasd::kLeft] = true;

    wasd::Plan plan = wasd::PlanEvents(state, down);
    checkEq(plan.count, 1, "press emits one event");
    check(plan.events[0].type == wasd::kEventKeyDown, "the press is a keydown");
    check(!plan.events[0].repeat, "the press is not a repeat");
    check(plan.events[0].scancode == 80, "left drives the left arrow");

    for (int frame = 0; frame < 1000; ++frame) {
        plan = wasd::PlanEvents(state, down);
        checkEq(plan.count, 0, "a held key emits nothing after the press");
    }

    down[wasd::kLeft] = false;
    plan = wasd::PlanEvents(state, down);
    checkEq(plan.count, 1, "release emits one event");
    check(plan.events[0].type == wasd::kEventKeyUp, "the release is a keyup");
    checkEq(wasd::PlanEvents(state, down).count, 0, "release is emitted once");
}

void test_tap() {
    wasd::DirectionState state[wasd::kDirections]{};
    bool down[wasd::kDirections] = {false, false, false, false};

    down[wasd::kUp] = true;
    checkEq(wasd::PlanEvents(state, down).count, 1, "tap: press");
    down[wasd::kUp] = false;
    checkEq(wasd::PlanEvents(state, down).count, 1, "tap: release");
    checkEq(wasd::PlanEvents(state, down).count, 0, "tap: nothing after");
}

void test_diagonal() {
    wasd::DirectionState state[wasd::kDirections]{};
    bool down[wasd::kDirections] = {false, false, false, false};
    down[wasd::kLeft] = true;
    down[wasd::kUp] = true;

    const wasd::Plan plan = wasd::PlanEvents(state, down);
    checkEq(plan.count, 2, "diagonal press emits both");
    check(plan.events[0].scancode == 80, "first is the left arrow");
    check(plan.events[1].scancode == 82, "second is the up arrow");
}

void test_release_all() {
    wasd::DirectionState state[wasd::kDirections]{};
    bool down[wasd::kDirections] = {true, true, true, true};

    wasd::Plan plan = wasd::PlanEvents(state, down);
    checkEq(plan.count, 4, "all four pressed");
    for (std::size_t i = 0; i < plan.count; ++i) {
        check(plan.events[i].type == wasd::kEventKeyDown, "all presses are keydowns");
    }

    down[wasd::kLeft] = down[wasd::kRight] = down[wasd::kUp] = down[wasd::kDown] = false;
    plan = wasd::PlanEvents(state, down);
    checkEq(plan.count, 4, "all four released");
    for (std::size_t i = 0; i < plan.count; ++i) {
        check(plan.events[i].type == wasd::kEventKeyUp, "all releases are keyups");
    }
}

void test_repress() {
    wasd::DirectionState state[wasd::kDirections]{};
    bool down[wasd::kDirections] = {false, false, false, false};

    down[wasd::kDown] = true;
    checkEq(wasd::PlanEvents(state, down).count, 1, "first press");
    down[wasd::kDown] = false;
    checkEq(wasd::PlanEvents(state, down).count, 1, "first release");
    down[wasd::kDown] = true;
    const wasd::Plan plan = wasd::PlanEvents(state, down);
    checkEq(plan.count, 1, "second press");
    check(plan.events[0].type == wasd::kEventKeyDown, "the second press is a keydown");
}

}  // namespace

int main() {
    std::printf("WASD arrow-key emulation test\n");
    test_tables();
    test_idle();
    test_hold_presses_once();
    test_tap();
    test_diagonal();
    test_release_all();
    test_repress();

    std::printf("\n%d checks, %d failure(s)\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
