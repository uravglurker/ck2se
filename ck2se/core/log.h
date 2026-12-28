#pragma once

#include <windows.h>

#include <string>

namespace ck2se {

enum class LogLevel { Info, Warn, Error };

void LogInitCriticalSection();

// Opens one dated log file under <userDirectory>\ck2se\logs; fallbacks are
// <LOCALAPPDATA>\ck2se\logs and <TEMP>\ck2se\logs.
bool LogOpen(const wchar_t* userDirectory, const wchar_t* dllPath);

bool LogIsOpen();

bool EnsureDirectoryTree(const std::wstring& path);

void LogWrite(LogLevel level, const char* fmt, ...);

void LogDetach(const char* reason);

}  // namespace ck2se
