#include "enginefixes_config.h"

#include <windows.h>

#include <cstdarg>
#include <cstdio>
#include <string>
#include <utility>

#include <nlohmann/json.hpp>

namespace enginefixes {
namespace {

LogSink g_logSink = nullptr;

}  // namespace

void SetLogSink(LogSink sink) { g_logSink = sink; }

void Log(std::uint32_t level, const char* format, ...) {
    if (g_logSink == nullptr || format == nullptr) return;
    char text[2048];
    va_list args;
    va_start(args, format);
    const int written = std::vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    if (written < 0) return;
    text[sizeof(text) - 1] = '\0';
    g_logSink(level, text);
}

Config DefaultConfig() { return Config{}; }

Config ParseConfigText(const std::string& text, bool exists, bool oversize) {
    Config config;
    if (!exists) return config;
    if (oversize) {
        Log(kLogWarn, "enginefixes: config is larger than 64 KiB; using defaults");
        return config;
    }

    std::string body = text;
    if (body.size() >= 3 && static_cast<unsigned char>(body[0]) == 0xEF &&
        static_cast<unsigned char>(body[1]) == 0xBB &&
        static_cast<unsigned char>(body[2]) == 0xBF) {
        body.erase(0, 3);
    }

    const nlohmann::json root = nlohmann::json::parse(body, nullptr, false);
    if (root.is_discarded() || !root.is_object()) {
        Log(kLogWarn, "enginefixes: malformed JSON; using defaults");
        return config;
    }

    const auto readBool = [&root](const char* key, bool* out) {
        if (!root.contains(key)) return;
        const nlohmann::json& value = root[key];
        if (value.is_boolean()) {
            *out = value.get<bool>();
            return;
        }
        Log(kLogWarn, "enginefixes: '%s' is not a boolean; using default %s", key,
            *out ? "true" : "false");
    };

    const auto readPercent = [&root](const char* key, int* out, int minValue, int maxValue) {
        if (!root.contains(key)) return;
        const nlohmann::json& value = root[key];
        if (value.is_number_integer()) {
            long long parsed = 0;
            if (value.is_number_unsigned()) {
                const unsigned long long raw = value.get<unsigned long long>();
                parsed = raw > static_cast<unsigned long long>(maxValue)
                             ? static_cast<long long>(maxValue) + 1
                             : static_cast<long long>(raw);
            } else {
                parsed = value.get<long long>();
            }
            if (parsed >= minValue && parsed <= maxValue) {
                *out = static_cast<int>(parsed);
                return;
            }
            Log(kLogWarn, "enginefixes: '%s' is outside %d..%d; using default %d", key,
                minValue, maxValue, *out);
            return;
        }
        Log(kLogWarn, "enginefixes: '%s' is not an integer; using default %d", key, *out);
    };

    readBool("high_dpi", &config.highDpi);
    readBool("auto_scale", &config.autoScale);
    readBool("auto_refresh_rate", &config.autoRefreshRate);
    readPercent("dpi_scale_percent", &config.dpiScalePercent, kDpiScalePercentMin,
                kDpiScalePercentMax);
    readBool("resizable_window", &config.resizableWindow);
    readBool("window_rebuild", &config.windowRebuild);
    readBool("edge_pan_focus", &config.edgePanFocus);
    readBool("disable_edge_panning", &config.disableEdgePanning);
    return config;
}

namespace store {

std::wstring ConfigPathForUserDir(const std::wstring& userDir) {
    std::wstring base = userDir;
    while (!base.empty() && (base.back() == L'\\' || base.back() == L'/')) base.pop_back();
    if (base.empty()) return L"ck2se\\config\\enginefixes.json";
    return base + L"\\ck2se\\config\\enginefixes.json";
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
        if (error != nullptr) {
            *error = "GetFileAttributesExW failed (win32 " + std::to_string(code) + ")";
        }
        return false;
    }
    if (exists != nullptr) *exists = true;
    if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
        if (error != nullptr) *error = "enginefixes.json path is a directory";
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
        if (error != nullptr) {
            *error = "CreateFileW failed (win32 " + std::to_string(GetLastError()) + ")";
        }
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
            if (error != nullptr) {
                *error = "ReadFile failed (win32 " + std::to_string(code) + ")";
            }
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

}  // namespace store

Config LoadConfig(const std::wstring& path) {
    std::string contents;
    bool exists = false;
    bool oversize = false;
    std::string error;
    if (!store::ReadConfigFile(path, &contents, &exists, &oversize, &error)) {
        Log(kLogWarn, "enginefixes: could not read the config (%s); using defaults",
            error.empty() ? "read failed" : error.c_str());
        return DefaultConfig();
    }
    return ParseConfigText(contents, exists, oversize);
}

}  // namespace enginefixes
