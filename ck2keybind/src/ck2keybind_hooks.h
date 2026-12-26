// SDL input front end and CK2AL hook glue for CK2KEYBIND. The pure state machine is
// in ck2keybind_input.*; the matcher detours are in ck2keybind_dispatch.cpp.
#pragma once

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
