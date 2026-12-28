#include "config.h"

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <vector>

namespace {

int g_checks = 0;
int g_failures = 0;

void Check(bool condition, const char* description) {
    ++g_checks;
    if (condition) {
        std::printf("PASS %s\n", description);
    } else {
        ++g_failures;
        std::printf("FAIL %s\n", description);
    }
}

std::wstring ModuleDirectory() {
    std::vector<wchar_t> buffer(MAX_PATH);
    for (int attempt = 0; attempt < 8; ++attempt) {
        const DWORD length = GetModuleFileNameW(nullptr, buffer.data(),
                                                static_cast<DWORD>(buffer.size()));
        if (length > 0 && length < buffer.size()) {
            std::wstring path(buffer.data(), length);
            const std::size_t slash = path.find_last_of(L"\\/");
            return slash == std::wstring::npos ? std::wstring() : path.substr(0, slash);
        }
        buffer.resize(buffer.size() * 2);
    }
    return std::wstring();
}

bool WriteFile(const std::wstring& path, const std::string& text) {
    std::ofstream file(path.c_str(), std::ios::binary | std::ios::trunc);
    if (!file) return false;
    file.write(text.data(), static_cast<std::streamsize>(text.size()));
    return file.good();
}

bool MakeDirectory(const std::wstring& path) {
    std::error_code error;
    std::filesystem::create_directories(path, error);
    return !error;
}

void RemoveFile(const std::wstring& path) {
    std::error_code error;
    std::filesystem::remove(path, error);
}

bool ParseText(const std::string& text, ck2se::PluginConfig& config) {
    std::string error;
    std::size_t offset = 0;
    return ck2se::PluginConfig::Parse(text.data(), text.size(), config, error, offset);
}

void TestParseAndLookup() {
    std::printf("\n--- parse and lookup ---\n");
    const std::string text =
        "{"
        "\"example\":{\"model\":\"model-x\",\"max_tokens\":4096,\"stream\":true,\"ratio\":1.0,"
        "\"nothing\":null,\"huge\":9223372036854775808,\"negative\":-5},"
        "\"models\":[{\"name\":\"first\"},{\"name\":\"second\"}],"
        "\"Flag\":true,\"count\":7"
        "}";

    ck2se::PluginConfig config;
    Check(ParseText(text, config), "valid JSON parses");
    Check(config.IsLoaded(), "the parsed config reports loaded");

    std::string value;
    std::int64_t number = 0;
    bool flag = false;

    Check(config.GetString("example.model", value) && value == "model-x",
          "GetString reads a dotted object path");
    Check(config.GetInt("example.max_tokens", number) && number == 4096, "GetInt reads an integer");
    Check(config.GetInt("example.negative", number) && number == -5, "GetInt reads a negative integer");
    Check(config.GetInt("example.ratio", number) && number == 1,
          "GetInt accepts an integral float");
    Check(!config.GetInt("example.huge", number), "GetInt refuses an integer wider than int64");
    Check(config.GetBool("example.stream", flag) && flag, "GetBool reads a boolean");
    Check(config.GetString("example.stream", value) && value == "true",
          "GetString stringifies a boolean");
    Check(config.GetString("example.max_tokens", value) && value == "4096",
          "GetString stringifies a number");
    Check(config.GetString("models[0].name", value) && value == "first",
          "GetString follows an array index");
    Check(config.GetString("models[1].name", value) && value == "second",
          "GetString follows a later array index");
    Check(config.GetBool("Flag", flag) && flag, "object keys are case sensitive");
    Check(config.GetInt("count", number) && number == 7, "a top-level number reads");

    Check(!config.GetString("LLM.model", value), "a different case is a miss");
    Check(!config.GetString("example", value), "a key naming an object is a miss");
    Check(!config.GetString("models", value), "a key naming an array is a miss");
    Check(!config.GetString("example.nothing", value), "null does not stringify");
    Check(!config.GetString("models[2].name", value), "an out-of-range array index is a miss");
    Check(!config.GetBool("example.max_tokens", flag), "a number is not a boolean");
    Check(!config.GetInt("example.stream", number), "a boolean is not an integer");
    Check(!config.GetInt("example.model", number), "a string is not an integer");
    Check(!config.GetString("example.none", value), "an unknown key is a miss");
    Check(!config.GetString("", value), "an empty key is a miss");
    Check(!config.GetString("example..model", value), "an empty dotted segment is a miss");
    Check(!config.GetString("models[]", value), "an empty array index is a miss");
    Check(!config.GetString("models[x]", value), "a non-numeric array index is a miss");
}

void TestInvalidJson() {
    std::printf("\n--- invalid JSON ---\n");
    ck2se::PluginConfig config;
    std::string error;
    std::size_t offset = 0;
    const std::string text = "{\"example\": }";
    const bool parsed = ck2se::PluginConfig::Parse(text.data(), text.size(), config, error, offset);
    Check(!parsed, "invalid JSON is refused");
    Check(!config.IsLoaded(), "a refused parse leaves no config");
    Check(!error.empty(), "the parser's message is returned");
    Check(offset > 0 && offset <= text.size(), "the parser's byte offset is inside the file");

    std::string value;
    Check(!config.GetString("example.model", value), "every lookup misses after a failed parse");
}

void TestSearchOrder(const std::wstring& root) {
    std::printf("\n--- search order ---\n");
    const std::wstring plugins = root + L"\\plugins";
    const std::wstring user = root + L"\\user";
    const std::wstring userPlugins = user + L"\\ck2se\\config\\plugins";
    Check(MakeDirectory(plugins) && MakeDirectory(userPlugins), "test directories were created");

    const std::wstring dll = plugins + L"\\foo.dll";
    const std::wstring beside = plugins + L"\\foo.json";
    const std::wstring overridePath = userPlugins + L"\\foo.json";
    WriteFile(dll, "not a real dll");
    Check(WriteFile(beside, "{\"where\":\"beside\"}\n"), "the beside-DLL file was written");
    Check(WriteFile(overridePath, "{\"where\":\"user\"}\n"), "the user override was written");

    std::string value;
    ck2se::ConfigLoadResult loaded = ck2se::LoadPluginConfig(dll, user);
    Check(loaded.status == ck2se::ConfigLoadStatus::Loaded, "a config file is found");
    Check(loaded.path.find(L"user") != std::wstring::npos &&
              loaded.path.find(L"ck2se\\config\\plugins") != std::wstring::npos,
          "the user-directory file under ck2se\\config\\plugins is chosen first");
    Check(loaded.config.GetString("where", value) && value == "user",
          "the override's value is the one read");

    RemoveFile(overridePath);
    loaded = ck2se::LoadPluginConfig(dll, user);
    Check(loaded.status == ck2se::ConfigLoadStatus::Loaded &&
              loaded.path.find(L"plugins") != std::wstring::npos,
          "without the override the file beside the DLL is used");
    Check(loaded.config.GetString("where", value) && value == "beside",
          "the beside-DLL value is the one read");

    WriteFile(overridePath, "{\"where\":\"user\"}\n");
    loaded = ck2se::LoadPluginConfig(dll, std::wstring());
    Check(loaded.status == ck2se::ConfigLoadStatus::Loaded &&
              loaded.config.GetString("where", value) && value == "beside",
          "an empty user directory skips the override location");

    WriteFile(overridePath, "{\"where\": \n");
    loaded = ck2se::LoadPluginConfig(dll, user);
    Check(loaded.status == ck2se::ConfigLoadStatus::Invalid,
          "an invalid override is not replaced by the DLL's valid copy");
    Check(loaded.errorOffset > 0, "an invalid file carries the parser's offset");

    RemoveFile(overridePath);
    RemoveFile(beside);
    loaded = ck2se::LoadPluginConfig(dll, user);
    Check(loaded.status == ck2se::ConfigLoadStatus::Missing, "no file is Missing, not an error");
    Check(loaded.path.empty(), "a missing config names no path");
    Check(!loaded.config.GetString("where", value), "a missing config makes every lookup miss");
}

void TestSizeCap(const std::wstring& root) {
    std::printf("\n--- size cap ---\n");
    const std::wstring plugins = root + L"\\cap";
    Check(MakeDirectory(plugins), "the size-cap directory was created");
    const std::wstring dll = plugins + L"\\big.dll";
    const std::wstring file = plugins + L"\\big.json";
    WriteFile(dll, "not a real dll");

    std::string text = "{\"ok\":true}";
    text.resize(ck2se::kMaxConfigBytes + 1, ' ');
    Check(WriteFile(file, text), "a file over the cap was written");
    const ck2se::ConfigLoadResult loaded = ck2se::LoadPluginConfig(dll, std::wstring());
    Check(loaded.status == ck2se::ConfigLoadStatus::TooLarge,
          "a file over 1 MiB is refused by size");
    bool flag = false;
    Check(!loaded.config.GetBool("ok", flag), "a refused file makes every lookup miss");
}

}  // namespace

int main() {
    const std::wstring engineDirectory = ModuleDirectory();
    if (engineDirectory.empty()) {
        std::printf("FAIL cannot determine harness path\n");
        return 2;
    }
    const std::wstring root = engineDirectory + L"\\config_test";
    std::error_code error;
    std::filesystem::remove_all(root, error);
    if (!MakeDirectory(root)) {
        std::printf("FAIL cannot create %ls\n", root.c_str());
        return 2;
    }

    TestParseAndLookup();
    TestInvalidJson();
    TestSearchOrder(root);
    TestSizeCap(root);

    std::printf("\n%d/%d checks passed\n", g_checks - g_failures, g_checks);
    return g_failures == 0 ? 0 : 1;
}
