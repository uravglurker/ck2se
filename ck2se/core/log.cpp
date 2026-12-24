#include "log.h"

#include "host_image.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>

namespace ck2se {
namespace {

CRITICAL_SECTION g_cs;
volatile LONG g_csReady = 0;
volatile LONG g_detaching = 0;
HANDLE g_file = INVALID_HANDLE_VALUE;
wchar_t g_path[MAX_PATH * 2] = {};
bool g_pathIsTemp = false;

const char* LevelTag(LogLevel level) {
    switch (level) {
        case LogLevel::Warn:
            return "WARN ";
        case LogLevel::Error:
            return "ERROR";
        case LogLevel::Info:
        default:
            return "INFO ";
    }
}

void FormatTimestamp(char* out, size_t outSize) {
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    ULARGE_INTEGER ticks;
    ticks.LowPart = ft.dwLowDateTime;
    ticks.HighPart = ft.dwHighDateTime;
    SYSTEMTIME st;
    if (!FileTimeToSystemTime(&ft, &st)) {
        std::snprintf(out, outSize, "0000-00-00T00:00:00.000Z");
        return;
    }
    const unsigned ms = static_cast<unsigned>((ticks.QuadPart / 10000ull) % 1000ull);
    std::snprintf(out, outSize, "%04u-%02u-%02uT%02u:%02u:%02u.%03uZ", st.wYear, st.wMonth,
                  st.wDay, st.wHour, st.wMinute, st.wSecond, ms);
}

bool WriteAll(const void* data, size_t size) {
    if (g_file == INVALID_HANDLE_VALUE || size == 0) return false;
    const char* p = static_cast<const char*>(data);
    size_t left = size;
    while (left > 0) {
        DWORD written = 0;
        const DWORD chunk = static_cast<DWORD>(left > 0x10000 ? 0x10000 : left);
        if (!WriteFile(g_file, p, chunk, &written, nullptr) || written == 0) return false;
        p += written;
        left -= written;
    }
    return true;
}

void WriteLineLocked(const char* level, const char* text) {
    char ts[40];
    FormatTimestamp(ts, sizeof(ts));
    WriteAll("[", 1);
    WriteAll(ts, std::strlen(ts));
    WriteAll("] ", 2);
    WriteAll(level, std::strlen(level));
    WriteAll(" ", 1);
    WriteAll(text, std::strlen(text));
    WriteAll("\r\n", 2);
    FlushFileBuffers(g_file);
}

const wchar_t* DirName(const wchar_t* path, wchar_t* out, size_t outChars) {
    if (!path || !*path) return nullptr;
    size_t len = wcslen(path);
    while (len > 0 && path[len - 1] != L'\\' && path[len - 1] != L'/') --len;
    if (len == 0) {
        out[0] = L'\0';
        return out;
    }
    if (len >= outChars) len = outChars - 1;
    memcpy(out, path, len * sizeof(wchar_t));
    out[len] = L'\0';
    return out;
}

}  // namespace

void LogInitCriticalSection() {
    if (InterlockedCompareExchange(&g_csReady, 1, 0) == 0) {
        InitializeCriticalSection(&g_cs);
    }
}

bool LogOpen(const wchar_t* moduleDir, const wchar_t* dllPath) {
    LogInitCriticalSection();
    if (g_file != INVALID_HANDLE_VALUE) return true;

    wchar_t candidate[MAX_PATH * 2] = {};
    if (moduleDir && *moduleDir) {
        swprintf_s(candidate, L"%s\\CK2SE.log", moduleDir);
        g_file = CreateFileW(candidate, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                             CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (g_file != INVALID_HANDLE_VALUE) {
            wcscpy_s(g_path, candidate);
            g_pathIsTemp = false;
        }
    }

    if (g_file == INVALID_HANDLE_VALUE) {
        wchar_t tempDir[MAX_PATH] = {};
        const DWORD n = GetTempPathW(MAX_PATH, tempDir);
        if (n > 0 && n < MAX_PATH) {
            swprintf_s(candidate, L"%sCK2SE.log", tempDir);
            g_file = CreateFileW(candidate, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                 nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (g_file != INVALID_HANDLE_VALUE) {
                wcscpy_s(g_path, candidate);
                g_pathIsTemp = true;
            }
        }
    }

    if (g_file == INVALID_HANDLE_VALUE) return false;

    LogWrite(LogLevel::Info, "log opened: %s", ToUtf8(g_path).c_str());
    if (g_pathIsTemp) {
        LogWrite(LogLevel::Warn,
                 "the DLL directory was not writable, so this log is in %%TEMP%% - nothing was "
                 "written to the game install");
    }
    if (dllPath && *dllPath) LogWrite(LogLevel::Info, "module: %s", ToUtf8(dllPath).c_str());
    return true;
}

void LogWrite(LogLevel level, const char* fmt, ...) {
    if (g_file == INVALID_HANDLE_VALUE) return;
    if (InterlockedCompareExchange(&g_detaching, 0, 0) != 0) return;

    char text[2048];
    va_list args;
    va_start(args, fmt);
    const int n = std::vsnprintf(text, sizeof(text), fmt, args);
    va_end(args);
    if (n < 0) return;
    text[sizeof(text) - 1] = '\0';

    EnterCriticalSection(&g_cs);
    WriteLineLocked(LevelTag(level), text);
    LeaveCriticalSection(&g_cs);
}

void LogDetach(const char* reason) {
    if (InterlockedCompareExchange(&g_detaching, 0, 0) != 0) return;
    if (g_file == INVALID_HANDLE_VALUE) return;
    EnterCriticalSection(&g_cs);
    if (g_file != INVALID_HANDLE_VALUE) {
        WriteLineLocked("INFO ", reason);
        CloseHandle(g_file);
        g_file = INVALID_HANDLE_VALUE;
    }
    LeaveCriticalSection(&g_cs);
    InterlockedExchange(&g_detaching, 1);
}

}  // namespace ck2se
