// Internal glue between the plugin loader, the flat ABI and the pure core.
#pragma once

#include <string>

#include "ck2keybind_core.h"

namespace ck2keybind {
namespace runtime {

bool Initialize(const std::wstring& configPath);
bool ReloadConfigFromPath(const std::wstring& configPath);
bool IsLoaded();
Core* Current();
bool WriteConfig();
void SetLastErrorText(const std::string& text);
void ClearLastError();
const char* LastErrorText();

}  // namespace runtime
}  // namespace ck2keybind
