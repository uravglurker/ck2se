#pragma once

#include <windows.h>

namespace ck2se {

enum class LogLevel { Info, Warn, Error };

void LogInitCriticalSection();

bool LogOpen(const wchar_t* moduleDir, const wchar_t* dllPath);

void LogWrite(LogLevel level, const char* fmt, ...);

void LogDetach(const char* reason);

}  // namespace ck2se
