#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace ck2se {

inline constexpr std::size_t kMaxConfigBytes = 1024u * 1024u;

class PluginConfig {
public:
    PluginConfig();
    ~PluginConfig();
    PluginConfig(PluginConfig&&) noexcept;
    PluginConfig& operator=(PluginConfig&&) noexcept;

    PluginConfig(const PluginConfig&) = delete;
    PluginConfig& operator=(const PluginConfig&) = delete;

    bool IsLoaded() const noexcept;

// Dotted object paths with optional array indexes: example.model, models[0].name.
    bool GetString(const char* key, std::string& out) const;
    bool GetInt(const char* key, std::int64_t& out) const;
    bool GetBool(const char* key, bool& out) const;

    static bool Parse(const char* data, std::size_t size, PluginConfig& out,
                      std::string& error, std::size_t& errorOffset);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

enum class ConfigLoadStatus { Missing, Loaded, TooLarge, Unreadable, Invalid };

struct ConfigLoadResult {
    ConfigLoadStatus status = ConfigLoadStatus::Missing;
    std::wstring path;      // the full path actually used; empty when there is none
    std::string error;      // parser text for Invalid, else empty
    std::size_t errorOffset = 0;
    PluginConfig config;
};

ConfigLoadResult LoadPluginConfig(const std::wstring& dllPath,
                                  const std::wstring& userDirectory);

}  // namespace ck2se
