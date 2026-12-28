#include "ck2keybind_store.h"

#include "ck2keybind_core.h"

#include <windows.h>

#include <filesystem>
#include <system_error>

namespace ck2keybind {
namespace store {
namespace {

ReplaceHook g_replaceHook = nullptr;
void* g_replaceContext = nullptr;

std::string Win32ErrorText(const char* what, DWORD code) {
    return std::string(what) + " failed (win32 " + std::to_string(code) + ")";
}

}  // namespace

std::wstring ConfigPathForUserDir(const std::wstring& userDir) {
    std::wstring base = userDir;
    while (!base.empty() && (base.back() == L'\\' || base.back() == L'/')) base.pop_back();
    if (base.empty()) return L"ck2se\\config\\keybinds.json";
    return base + L"\\ck2se\\config\\keybinds.json";
}

std::wstring LegacyKeybindPathForUserDir(const std::wstring& userDir) {
    std::wstring base = userDir;
    while (!base.empty() && (base.back() == L'\\' || base.back() == L'/')) base.pop_back();
    if (base.empty()) return L"keybind.txt";
    return base + L"\\keybind.txt";
}

bool FileExists(const std::wstring& path) {
    const DWORD attributes = GetFileAttributesW(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES &&
           (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

std::string Utf8FromWide(const std::wstring& wide) {
    if (wide.empty()) return std::string();
    const int size = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), -1, nullptr, 0, nullptr,
                                         nullptr);
    if (size <= 1) return std::string();
    std::string out(static_cast<std::size_t>(size - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), -1, out.data(), size, nullptr, nullptr);
    return out;
}

std::wstring WideFromUtf8(const std::string& text) {
    if (text.empty()) return std::wstring();
    const int size = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
    if (size <= 1) return std::wstring();
    std::wstring out(static_cast<std::size_t>(size - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, out.data(), size);
    return out;
}

bool ReadConfigFile(const std::wstring& path, std::string* contents, bool* exists,
                    bool* oversize, std::string* error) {
    if (contents != nullptr) contents->clear();
    if (exists != nullptr) *exists = false;
    if (oversize != nullptr) *oversize = false;
    if (error != nullptr) error->clear();

    WIN32_FILE_ATTRIBUTE_DATA data{};
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data)) {
        const DWORD code = GetLastError();
        if (code == ERROR_FILE_NOT_FOUND || code == ERROR_PATH_NOT_FOUND) return true;
        if (error != nullptr) *error = Win32ErrorText("GetFileAttributesExW", code);
        return false;
    }
    if (exists != nullptr) *exists = true;
    if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
        if (error != nullptr) *error = "keybinds.json path is a directory";
        if (exists != nullptr) *exists = false;
        return false;
    }
    const ULONGLONG size = (static_cast<ULONGLONG>(data.nFileSizeHigh) << 32) |
                           static_cast<ULONGLONG>(data.nFileSizeLow);
    if (size > kMaxConfigBytes) {
        if (oversize != nullptr) *oversize = true;
        return true;
    }

    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                              nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        if (error != nullptr) *error = Win32ErrorText("CreateFileW", GetLastError());
        return false;
    }
    std::string bytes;
    bytes.resize(static_cast<std::size_t>(size));
    std::size_t total = 0;
    while (total < bytes.size()) {
        const DWORD request = static_cast<DWORD>(
            (bytes.size() - total) > 0xFFFFFFFFull ? 0xFFFFFFFFll : (bytes.size() - total));
        DWORD read = 0;
        if (!ReadFile(file, bytes.data() + total, request, &read, nullptr)) {
            const DWORD code = GetLastError();
            CloseHandle(file);
            if (error != nullptr) *error = Win32ErrorText("ReadFile", code);
            return false;
        }
        if (read == 0) break;
        total += read;
    }
    CloseHandle(file);
    bytes.resize(total);
    if (contents != nullptr) *contents = std::move(bytes);
    return true;
}

bool WriteConfigFileAtomic(const std::wstring& path, const std::string& contents,
                           std::string* error) {
    if (error != nullptr) error->clear();
    std::error_code ec;
    const std::filesystem::path target(path);
    if (target.has_parent_path()) {
        std::filesystem::create_directories(target.parent_path(), ec);
        if (ec) {
            if (error != nullptr) {
                *error = "could not create the config directory: " + ec.message();
            }
            return false;
        }
    }

    const std::wstring temp = path + L".tmp";
    HANDLE file = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        if (error != nullptr) *error = Win32ErrorText("CreateFileW", GetLastError());
        return false;
    }
    std::size_t written = 0;
    bool ok = true;
    while (written < contents.size()) {
        const DWORD remaining = static_cast<DWORD>(contents.size() - written);
        DWORD chunk = 0;
        if (!WriteFile(file, contents.data() + written, remaining, &chunk, nullptr)) {
            if (error != nullptr) *error = Win32ErrorText("WriteFile", GetLastError());
            ok = false;
            break;
        }
        if (chunk == 0) {
            if (error != nullptr) *error = "WriteFile wrote no bytes";
            ok = false;
            break;
        }
        written += chunk;
    }
    if (ok && !FlushFileBuffers(file)) {
        if (error != nullptr) *error = Win32ErrorText("FlushFileBuffers", GetLastError());
        ok = false;
    }
    CloseHandle(file);
    if (!ok) {
        DeleteFileW(temp.c_str());
        return false;
    }

    bool replaced = false;
    if (g_replaceHook != nullptr) {
        replaced = g_replaceHook(temp, path, g_replaceContext);
        if (!replaced && error != nullptr) *error = "MoveFileExW failed (injected)";
    } else {
        replaced = MoveFileExW(temp.c_str(), path.c_str(),
                               MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
        if (!replaced && error != nullptr) {
            *error = Win32ErrorText("MoveFileExW", GetLastError());
        }
    }
    if (!replaced) {
        DeleteFileW(temp.c_str());
        return false;
    }
    return true;
}

void SetReplaceHookForTest(ReplaceHook hook, void* context) {
    g_replaceHook = hook;
    g_replaceContext = context;
}

}  // namespace store
}  // namespace ck2keybind
