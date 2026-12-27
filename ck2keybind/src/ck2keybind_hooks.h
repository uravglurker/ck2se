// SDL input front end and CK2AL hook glue for CK2KEYBIND. The pure state machine is
// in ck2keybind_input.*; the matcher detours are in ck2keybind_dispatch.cpp.
#pragma once

#include <cstdint>
#include <string>

#include "ck2keybind_abi.h"
#include "ck2keybind_core.h"
#include "ck2keybind_input.h"
#include "ck2se_plugin_api.h"

namespace ck2keybind {
namespace hooks {

bool Install(PluginHandle plugin, const Ck2seTrampolineInterface* trampoline);
void ConfigureUserDirectory(const Ck2seUserDirectoryInterface* userDirectory,
                            const std::wstring& chosenDirectory);
void OnMenuOpenChanged(bool open);

// Synthetic input through the SDL queue (game thread): validates, pushes
// SDL_KEYDOWN/KEYUP/TEXTINPUT events and mirrors held keys in the state view.
// Returns a Ck2KeybindInjectResult and sets error on failure.
std::uint32_t SyntheticInjectKey(const std::string& key, std::uint32_t action,
                                 std::uint32_t modifiers, Ck2KeybindInjectInfo* info,
                                 std::string* error);
std::uint32_t SyntheticInjectText(const std::string& text, Ck2KeybindInjectInfo* info,
                                  std::string* error);
// Synthetic pointer injection through the SDL queue: overrides the engine mouse position
// getter and SDL_GetMouseState view at client pixels and pushes SDL mouse events.
// Returns a Ck2KeybindInjectResult and sets error on failure.
std::uint32_t SyntheticInjectMouse(std::int32_t x, std::int32_t y, std::uint32_t action,
                                   std::uint32_t button, std::uint32_t clicks,
                                   std::int32_t delta, Ck2KeybindMouseInfo* info,
                                   std::string* error);

// Shared read-only view for the matcher detours (game thread).
Core* CorePtr();
const GuiNameMap& GuiNames();
InputFrontEnd& FrontEnd();
bool MenuIsOpen();
bool ActiveCarrier(KeyChord* chord);
std::uint32_t CharToScancode(std::uint32_t keycode);

// Accessors for the test-side counters (also used by logging on the game thread).
const FrontEndCounters& Counters();

}  // namespace hooks
}  // namespace ck2keybind
