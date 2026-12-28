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

std::wstring JoinPath(const std::wstring& directory, const wchar_t* leaf) {
    if (directory.empty()) return leaf;
    if (directory.back() == L'\\' || directory.back() == L'/') return directory + leaf;
    return directory + L"\\" + leaf;
}

std::wstring LocalAppDataBase() {
    wchar_t localAppData[MAX_PATH] = {};
    const DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", localAppData, MAX_PATH);
    if (length > 0 && length < MAX_PATH) return std::wstring(localAppData, length);
    return std::wstring();
}

std::wstring DatedStamp() {
    SYSTEMTIME st;
    GetLocalTime(&st);
    wchar_t stamp[32] = {};
    swprintf_s(stamp, L"%04u-%02u-%02u-%02u%02u%02u", st.wYear, st.wMonth, st.wDay, st.wHour,
               st.wMinute, st.wSecond);
    return std::wstring(stamp);
}

HANDLE OpenUniqueDatedFile(const std::wstring& logsDirectory, const wchar_t* prefix,
                           std::wstring& openedPath) {
    if (!EnsureDirectoryTree(logsDirectory)) return INVALID_HANDLE_VALUE;
    const std::wstring base = JoinPath(logsDirectory, prefix) + L"-" + DatedStamp();
    for (int suffix = 0; suffix < 1000; ++suffix) {
        std::wstring candidate = base;
        if (suffix > 0) candidate += L"-" + std::to_wstring(suffix);
        candidate += L".log";
        HANDLE file = CreateFileW(candidate.c_str(), GENERIC_WRITE,
                                  FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, CREATE_NEW,
                                  FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file != INVALID_HANDLE_VALUE) {
            openedPath = candidate;
            return file;
        }
        if (GetLastError() != ERROR_FILE_EXISTS) return INVALID_HANDLE_VALUE;
    }
    return INVALID_HANDLE_VALUE;
}

}  // namespace

void LogInitCriticalSection() {
    if (InterlockedCompareExchange(&g_csReady, 1, 0) == 0) {
        InitializeCriticalSection(&g_cs);
    }
}

bool EnsureDirectoryTree(const std::wstring& input) {
    if (input.empty()) return false;
    std::wstring path = input;
    for (wchar_t& ch : path) {
        if (ch == L'/') ch = L'\\';
    }
    while (path.size() > 3 && path.back() == L'\\') path.pop_back();
    if (path.empty()) return false;
    for (std::size_t i = 1; i < path.size(); ++i) {
        if (path[i] != L'\\') continue;
        if (i == 2 && path[1] == L':') continue;
        const std::wstring prefix = path.substr(0, i);
        if (prefix.empty()) continue;
        if (CreateDirectoryW(prefix.c_str(), nullptr) == 0) {
            const DWORD error = GetLastError();
            if (error != ERROR_ALREADY_EXISTS) {
                const DWORD attributes = GetFileAttributesW(prefix.c_str());
                if (attributes == INVALID_FILE_ATTRIBUTES ||
                    (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0) {
                    return false;
                }
            }
        }
    }
    if (CreateDirectoryW(path.c_str(), nullptr) == 0) {
        const DWORD error = GetLastError();
        if (error != ERROR_ALREADY_EXISTS) {
            const DWORD attributes = GetFileAttributesW(path.c_str());
            return attributes != INVALID_FILE_ATTRIBUTES &&
                   (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        }
    }
    return true;
}

bool LogOpen(const wchar_t* userDirectory, const wchar_t* dllPath) {
    LogInitCriticalSection();
    if (g_file != INVALID_HANDLE_VALUE) return true;

    std::wstring opened;
    HANDLE file = INVALID_HANDLE_VALUE;
    const char* fallbackNote = nullptr;

    if (userDirectory != nullptr && *userDirectory != L'\0') {
        const std::wstring logsDirectory =
            JoinPath(JoinPath(userDirectory, L"ck2se"), L"logs");
        file = OpenUniqueDatedFile(logsDirectory, L"CK2SE", opened);
    }
    if (file == INVALID_HANDLE_VALUE) {
        const std::wstring localBase = LocalAppDataBase();
        if (!localBase.empty()) {
            const std::wstring logsDirectory =
                JoinPath(JoinPath(localBase, L"ck2se"), L"logs");
            file = OpenUniqueDatedFile(logsDirectory, L"CK2SE", opened);
            if (file != INVALID_HANDLE_VALUE) {
                fallbackNote =
                    "the user directory log folder was not writable, so this log is in "
                    "%LOCALAPPDATA%\\ck2se\\logs - nothing was written to the game install";
            }
        }
    }
    if (file == INVALID_HANDLE_VALUE) {
        wchar_t tempDir[MAX_PATH] = {};
        const DWORD n = GetTempPathW(MAX_PATH, tempDir);
        if (n > 0 && n < MAX_PATH) {
            const std::wstring logsDirectory =
                JoinPath(JoinPath(std::wstring(tempDir), L"ck2se"), L"logs");
            file = OpenUniqueDatedFile(logsDirectory, L"CK2SE", opened);
            if (file != INVALID_HANDLE_VALUE) {
                fallbackNote =
                    "the user directory log folder was not writable, so this log is in "
                    "%TEMP%\\ck2se\\logs - nothing was written to the game install";
            }
        }
    }
    if (file == INVALID_HANDLE_VALUE) return false;

    g_file = file;
    wcscpy_s(g_path, opened.c_str());

    LogWrite(LogLevel::Info, "log opened: %s", ToUtf8(g_path).c_str());
    if (fallbackNote != nullptr) {
        LogWrite(LogLevel::Warn, "%s", fallbackNote);
    }
    if (dllPath && *dllPath) LogWrite(LogLevel::Info, "module: %s", ToUtf8(dllPath).c_str());
    return true;
}

bool LogIsOpen() { return g_file != INVALID_HANDLE_VALUE; }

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
