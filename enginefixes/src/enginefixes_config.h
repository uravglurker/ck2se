// Pure EngineFixes config core: the version-1 JSON model, tolerant parser,
// config log sink and bounded read of <user dir>\ck2se\config\enginefixes.json.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include "enginefixes_dpi.h"

namespace enginefixes {

inline constexpr int kConfigVersion = 1;
inline constexpr std::size_t kMaxConfigBytes = 64u * 1024u;

enum : std::uint32_t {
    kLogInfo = 0,
    kLogWarn = 1,
    kLogError = 2,
};

using LogSink = void (*)(std::uint32_t level, const char* text);
void SetLogSink(LogSink sink);
void Log(std::uint32_t level, const char* format, ...);

struct Config {
    bool highDpi = true;
    bool autoScale = true;
    bool autoRefreshRate = true;
    int dpiScalePercent = kDpiScalePercentDefault;
    bool resizableWindow = true;
    bool windowRebuild = true;
    bool edgePanFocus = true;
    bool disableEdgePanning = false;
};

Config DefaultConfig();

// Missing files are defaults silently; oversize or malformed content falls back to
// defaults with one warning line. Unknown keys are ignored; a non-boolean value for
// a known boolean key uses that key's default with one warning, and a
// non-integral or out-of-range dpi_scale_percent (25..400) uses 100 likewise.
Config ParseConfigText(const std::string& text, bool exists, bool oversize);

namespace store {

std::wstring ConfigPathForUserDir(const std::wstring& userDir);
bool FileExists(const std::wstring& path);

bool ReadConfigFile(const std::wstring& path, std::string* contents, bool* exists,
                    bool* oversize, std::string* error);

std::string Utf8FromWide(const std::wstring& wide);
std::wstring WideFromUtf8(const std::string& text);

}  // namespace store

// Reads path through the bounded store and parses the payload; read failures warn and
// return defaults.
Config LoadConfig(const std::wstring& path);

}  // namespace enginefixes
