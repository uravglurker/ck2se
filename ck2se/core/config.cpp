#include "config.h"

#include <windows.h>

#include <cmath>
#include <cstdio>
#include <limits>
#include <vector>

#pragma warning(push, 0)
#include <nlohmann/json.hpp>
#pragma warning(pop)

namespace ck2se {
namespace {

struct KeyToken {
    std::string name;
    std::size_t index = 0;
    bool isIndex = false;
};

bool ParseKey(const char* key, std::vector<KeyToken>& tokens) {
    if (key == nullptr || key[0] == '\0') return false;
    const std::string text(key);
    std::size_t position = 0;
    while (position < text.size()) {
        if (text[position] == '[') {
            const std::size_t close = text.find(']', position + 1);
            if (close == std::string::npos || close == position + 1) return false;
            std::size_t index = 0;
            for (std::size_t at = position + 1; at < close; ++at) {
                const char digit = text[at];
                if (digit < '0' || digit > '9') return false;
                const std::size_t value = static_cast<std::size_t>(digit - '0');
                if (index > ((std::numeric_limits<std::size_t>::max)() - value) / 10) return false;
                index = index * 10 + value;
            }
            KeyToken token;
            token.index = index;
            token.isIndex = true;
            tokens.push_back(std::move(token));
            position = close + 1;
        } else {
            const std::size_t stop = text.find_first_of(".[", position);
            const std::size_t end = stop == std::string::npos ? text.size() : stop;
            if (end == position) return false;
            KeyToken token;
            token.name = text.substr(position, end - position);
            tokens.push_back(std::move(token));
            position = end;
        }

        if (position < text.size()) {
            if (text[position] == '.') {
                ++position;
                if (position == text.size()) return false;
            } else if (text[position] != '[') {
                return false;
            }
        }
    }
    return !tokens.empty();
}

const nlohmann::json* ResolveKey(const nlohmann::json& root, const char* key) {
    std::vector<KeyToken> tokens;
    if (!ParseKey(key, tokens)) return nullptr;

    const nlohmann::json* node = &root;
    for (const KeyToken& token : tokens) {
        if (token.isIndex) {
            if (!node->is_array() || token.index >= node->size()) return nullptr;
            node = &(*node)[token.index];
        } else {
            if (!node->is_object()) return nullptr;
            const auto found = node->find(token.name);
            if (found == node->end()) return nullptr;
            node = &*found;
        }
    }
    return node;
}

std::wstring JoinPath(const std::wstring& directory, const std::wstring& leaf) {
    if (directory.empty()) return leaf;
    if (leaf.empty()) return directory;
    std::wstring path = directory;
    if (path.back() != L'\\' && path.back() != L'/') path.push_back(L'\\');
    path += leaf;
    return path;
}

std::wstring LeafName(const std::wstring& path) {
    const std::size_t slash = path.find_last_of(L"\\/");
    return slash == std::wstring::npos ? path : path.substr(slash + 1);
}

std::wstring ParentDirectory(const std::wstring& path) {
    const std::size_t slash = path.find_last_of(L"\\/");
    if (slash == std::wstring::npos) return std::wstring();
    std::wstring parent = path.substr(0, slash);
    if (parent.size() == 2 && parent[1] == L':') return parent + L"\\";
    return parent;
}

std::wstring FileStem(const std::wstring& path) {
    std::wstring name = LeafName(path);
    const std::size_t dot = name.find_last_of(L'.');
    if (dot != std::wstring::npos) name.erase(dot);
    return name;
}

std::wstring FullPath(const std::wstring& path) {
    if (path.empty()) return path;
    const DWORD needed = GetFullPathNameW(path.c_str(), 0, nullptr, nullptr);
    if (needed == 0) return path;
    std::vector<wchar_t> buffer(static_cast<std::size_t>(needed) + 1, L'\0');
    const DWORD written =
        GetFullPathNameW(path.c_str(), static_cast<DWORD>(buffer.size()), buffer.data(), nullptr);
    if (written == 0 || written >= buffer.size()) return path;
    return std::wstring(buffer.data(), written);
}

bool FileExists(const std::wstring& path) {
    const DWORD attributes = GetFileAttributesW(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

ConfigLoadResult LoadConfigFile(const std::wstring& path) {
    ConfigLoadResult result;
    result.path = FullPath(path);

    FILE* file = nullptr;
    if (_wfopen_s(&file, result.path.c_str(), L"rb") != 0 || file == nullptr) {
        result.status = ConfigLoadStatus::Unreadable;
        return result;
    }

    if (_fseeki64(file, 0, SEEK_END) != 0) {
        std::fclose(file);
        result.status = ConfigLoadStatus::Unreadable;
        return result;
    }
    const __int64 size = _ftelli64(file);
    if (size < 0) {
        std::fclose(file);
        result.status = ConfigLoadStatus::Unreadable;
        return result;
    }
    if (static_cast<std::uint64_t>(size) > kMaxConfigBytes) {
        std::fclose(file);
        result.status = ConfigLoadStatus::TooLarge;
        return result;
    }
    if (_fseeki64(file, 0, SEEK_SET) != 0) {
        std::fclose(file);
        result.status = ConfigLoadStatus::Unreadable;
        return result;
    }

    std::string bytes(static_cast<std::size_t>(size), '\0');
    const std::size_t read = bytes.empty()
                                 ? 0
                                 : std::fread(bytes.data(), 1, bytes.size(), file);
    const bool readOk = read == bytes.size();
    std::fclose(file);
    if (!readOk) {
        result.status = ConfigLoadStatus::Unreadable;
        return result;
    }

    if (!PluginConfig::Parse(bytes.data(), bytes.size(), result.config, result.error,
                             result.errorOffset)) {
        result.status = ConfigLoadStatus::Invalid;
        return result;
    }
    result.status = ConfigLoadStatus::Loaded;
    return result;
}

}  // namespace

struct PluginConfig::Impl {
    nlohmann::json root;
    bool loaded = false;
};

PluginConfig::PluginConfig() : impl_(std::make_unique<Impl>()) {}
PluginConfig::~PluginConfig() = default;
PluginConfig::PluginConfig(PluginConfig&&) noexcept = default;
PluginConfig& PluginConfig::operator=(PluginConfig&&) noexcept = default;

bool PluginConfig::IsLoaded() const noexcept { return impl_ != nullptr && impl_->loaded; }

bool PluginConfig::GetString(const char* key, std::string& out) const {
    const nlohmann::json* node = impl_ != nullptr ? ResolveKey(impl_->root, key) : nullptr;
    if (node == nullptr) return false;
    if (node->is_string()) {
        out = node->get_ref<const std::string&>();
        return true;
    }
    if (node->is_number() || node->is_boolean()) {
        out = node->dump();
        return true;
    }
    return false;
}

bool PluginConfig::GetInt(const char* key, std::int64_t& out) const {
    const nlohmann::json* node = impl_ != nullptr ? ResolveKey(impl_->root, key) : nullptr;
    if (node == nullptr) return false;
    if (node->is_number_unsigned()) {
        const std::uint64_t value = node->get<std::uint64_t>();
        if (value > static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)())) {
            return false;
        }
        out = static_cast<std::int64_t>(value);
        return true;
    }
    if (node->is_number_integer()) {
        out = node->get<std::int64_t>();
        return true;
    }
    if (node->is_number_float()) {
        const double value = node->get<double>();
        constexpr double kLowBound = -9223372036854775808.0;
        constexpr double kHighBound = 9223372036854775808.0;
        if (!std::isfinite(value) || std::floor(value) != value || value < kLowBound ||
            value >= kHighBound) {
            return false;
        }
        out = static_cast<std::int64_t>(value);
        return true;
    }
    return false;
}

bool PluginConfig::GetBool(const char* key, bool& out) const {
    const nlohmann::json* node = impl_ != nullptr ? ResolveKey(impl_->root, key) : nullptr;
    if (node == nullptr || !node->is_boolean()) return false;
    out = node->get<bool>();
    return true;
}

bool PluginConfig::Parse(const char* data, std::size_t size, PluginConfig& out,
                         std::string& error, std::size_t& errorOffset) {
    out = PluginConfig{};
    error.clear();
    errorOffset = 0;
    static const char kEmptyInput = '\0';
    if (data == nullptr) {
        if (size != 0) {
            error = "no input";
            return false;
        }
        data = &kEmptyInput;
    }
    try {
        out.impl_->root = nlohmann::json::parse(data, data + size);
        out.impl_->loaded = true;
        return true;
    } catch (const nlohmann::json::parse_error& parseError) {
        out = PluginConfig{};
        error = parseError.what();
        errorOffset = parseError.byte;
        return false;
    } catch (const nlohmann::json::exception& other) {
        out = PluginConfig{};
        error = other.what();
        return false;
    }
}

ConfigLoadResult LoadPluginConfig(const std::wstring& dllPath,
                                  const std::wstring& userDirectory) {
    const std::wstring stem = FileStem(dllPath);
    if (stem.empty()) return ConfigLoadResult{};

    const std::wstring fileName = stem + L".json";
    if (!userDirectory.empty()) {
        const std::wstring overridePath = JoinPath(
            JoinPath(JoinPath(JoinPath(userDirectory, L"ck2se"), L"config"), L"plugins"),
            fileName);
        if (FileExists(overridePath)) return LoadConfigFile(overridePath);
    }

    const std::wstring besideDll = JoinPath(ParentDirectory(dllPath), fileName);
    if (FileExists(besideDll)) return LoadConfigFile(besideDll);
    return ConfigLoadResult{};
}

}  // namespace ck2se
