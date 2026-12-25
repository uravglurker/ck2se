// File persistence helpers for CK2KEYBIND: user-dir path building, bounded read and
// atomic keybinds.json replace. No STL crosses the DLL boundary; these are internal.
#pragma once

#include <string>

namespace ck2keybind {
namespace store {

std::wstring ConfigPathForUserDir(const std::wstring& userDir);
std::wstring LegacyKeybindPathForUserDir(const std::wstring& userDir);
bool FileExists(const std::wstring& path);

bool ReadConfigFile(const std::wstring& path, std::string* contents, bool* exists,
                    bool* oversize, std::string* error);
bool WriteConfigFileAtomic(const std::wstring& path, const std::string& contents,
                           std::string* error);

// Test seam: simulates MoveFileExW failure without touching the existing target.
using ReplaceHook = bool (*)(const std::wstring& from, const std::wstring& to, void* context);
void SetReplaceHookForTest(ReplaceHook hook, void* context);

std::string Utf8FromWide(const std::wstring& wide);
std::wstring WideFromUtf8(const std::string& text);

}  // namespace store
}  // namespace ck2keybind
