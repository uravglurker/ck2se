// Matcher detours for live GUI shortcut dispatch: guiButton (CK2AL 24152),
// checkbox (22606) and the window key-event gate (22702).
#pragma once

namespace ck2keybind {
namespace dispatch {

using GuiButtonMatcherFn = void (*)(void* control, int* event, void* param3, char priorityPass);
using CheckboxMatcherFn = void (*)(void* control, int* event);
using WindowDispatchFn = void (*)(void* app, int* event, void* param3);

void SetGuiButtonOriginal(GuiButtonMatcherFn original);
void SetCheckboxOriginal(CheckboxMatcherFn original);
void SetWindowDispatchOriginal(WindowDispatchFn original);

void GuiButtonDetour(void* control, int* event, void* param3, char priorityPass);
void CheckboxDetour(void* control, int* event);
void WindowDispatchDetour(void* app, int* event, void* param3);

}  // namespace dispatch
}  // namespace ck2keybind
