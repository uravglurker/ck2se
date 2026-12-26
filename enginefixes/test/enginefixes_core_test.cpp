// Game-free core tests for EngineFixes: config defaults, tolerant parsing and the
// bounded config store read path.
#include "enginefixes_config.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace {

using namespace enginefixes;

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

struct LogEntry {
    std::uint32_t level = 0;
    std::string text;
};

std::vector<LogEntry> g_logs;

void TestLogSink(std::uint32_t level, const char* text) {
    if (text != nullptr) g_logs.push_back(LogEntry{level, text});
}

void ClearLogs() { g_logs.clear(); }

bool HasLog(const std::string& needle) {
    for (const LogEntry& entry : g_logs) {
        if (entry.text.find(needle) != std::string::npos) return true;
    }
    return false;
}

int CountLevelLogs(std::uint32_t level) {
    int count = 0;
    for (const LogEntry& entry : g_logs) {
        if (entry.level == level) ++count;
    }
    return count;
}

bool WriteFileText(const std::filesystem::path& path, const std::string& text) {
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    if (!file) return false;
    file.write(text.data(), static_cast<std::streamsize>(text.size()));
    return file.good();
}

void TestParse() {
    ClearLogs();
    {
        const Config config = ParseConfigText("", false, false);
        Check(config.highDpi && config.resizableWindow && g_logs.empty(),
              "parse: a missing config file is defaults without a warning");
    }
    {
        ClearLogs();
        const Config config =
            ParseConfigText("{\"version\":1,\"high_dpi\":false,\"resizable_window\":false}", true,
                            false);
        Check(!config.highDpi && !config.resizableWindow && g_logs.empty(),
              "parse: version 1 booleans override both defaults");
    }
    {
        ClearLogs();
        const Config config =
            ParseConfigText("{\"version\":1,\"high_dpi\":false,\"resizable_window\":true}", true,
                            false);
        Check(!config.highDpi && config.resizableWindow && g_logs.empty(),
              "parse: each flat key is independent");
    }
    {
        ClearLogs();
        const Config config = ParseConfigText(
            "{\"version\":1,\"high_dpi\":false,\"resizable_window\":true,\"future_key\":123}", true,
            false);
        Check(!config.highDpi && config.resizableWindow && g_logs.empty(),
              "parse: unknown keys are ignored without a warning");
    }
    {
        ClearLogs();
        const Config config = ParseConfigText(
            "\xEF\xBB\xBF{\r\n  \"version\": 1,\r\n  \"high_dpi\": false\r\n}\r\n", true, false);
        Check(!config.highDpi && config.resizableWindow && g_logs.empty(),
              "parse: UTF-8 BOM and CRLF newlines are accepted");
    }
    {
        ClearLogs();
        const Config config = ParseConfigText("{\"version\":1,\"high_dpi\":false,", true, false);
        Check(config.highDpi && config.resizableWindow && CountLevelLogs(kLogWarn) == 1 &&
                  HasLog("malformed JSON"),
              "parse: malformed JSON uses defaults with one warning naming the reason");
    }
    {
        ClearLogs();
        const Config config = ParseConfigText("[true]", true, false);
        Check(config.highDpi && config.resizableWindow && CountLevelLogs(kLogWarn) == 1 &&
                  HasLog("malformed JSON"),
              "parse: a non-object root is malformed JSON");
    }
    {
        ClearLogs();
        const Config config = ParseConfigText("{\"version\":1}", true, true);
        Check(config.highDpi && config.resizableWindow && CountLevelLogs(kLogWarn) == 1 &&
                  HasLog("64 KiB"),
              "parse: oversize content uses defaults with one warning naming the reason");
    }
    {
        ClearLogs();
        const Config config = ParseConfigText(
            "{\"version\":1,\"high_dpi\":\"off\",\"resizable_window\":false}", true, false);
        Check(config.highDpi && !config.resizableWindow && CountLevelLogs(kLogWarn) == 1 &&
                  HasLog("high_dpi"),
              "parse: a non-boolean value falls back to that key's default with one warning");
    }
    {
        ClearLogs();
        const Config config =
            ParseConfigText("{\"high_dpi\":1,\"resizable_window\":null}", true, false);
        Check(config.highDpi && config.resizableWindow && CountLevelLogs(kLogWarn) == 2 &&
                  HasLog("high_dpi") && HasLog("resizable_window"),
              "parse: each non-boolean key gets its own warning and default");
    }
}

void TestStore() {
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path root = fs::current_path() / L"enginefixes_core_test_tmp";
    fs::remove_all(root, ec);
    const fs::path userDir = root / L"user";
    const std::wstring configPath = store::ConfigPathForUserDir(userDir.wstring());
    const std::wstring expectedSuffix = L"ck2options\\enginefixes.json";
    Check(configPath.size() >= expectedSuffix.size() &&
              configPath.compare(configPath.size() - expectedSuffix.size(),
                                 expectedSuffix.size(), expectedSuffix) == 0,
          "store: config path ends in ck2options\\enginefixes.json");
    Check(store::ConfigPathForUserDir(userDir.wstring() + L"\\\\") == configPath,
          "store: trailing separators are trimmed from the user directory");

    SetLogSink(&TestLogSink);
    ClearLogs();
    std::string contents = "x";
    bool exists = true;
    bool oversize = true;
    std::string error = "x";
    Check(store::ReadConfigFile(configPath, &contents, &exists, &oversize, &error) &&
              !exists && !oversize && contents.empty() && error.empty(),
          "store: a missing config file is an empty config without an error");
    {
        const Config config = LoadConfig(configPath);
        Check(config.highDpi && config.resizableWindow && g_logs.empty(),
              "store: loading a missing file returns defaults silently");
    }

    fs::create_directories(userDir / L"ck2options", ec);
    const std::string valid = "{\"version\":1,\"high_dpi\":false,\"resizable_window\":true}\n";
    Check(WriteFileText(configPath, valid), "store: valid fixture written");
    contents.clear();
    exists = false;
    oversize = false;
    error.clear();
    Check(store::ReadConfigFile(configPath, &contents, &exists, &oversize, &error) &&
              exists && !oversize && contents == valid && error.empty(),
          "store: a config file reads back byte-for-byte");
    ClearLogs();
    {
        const Config config = LoadConfig(configPath);
        Check(!config.highDpi && config.resizableWindow && g_logs.empty(),
              "store: loading a valid file parses the feature states");
    }

    const std::string prefix = "{\"version\":1,\"high_dpi\":false}";
    const std::string padded = prefix + std::string(kMaxConfigBytes - prefix.size(), ' ');
    Check(padded.size() == kMaxConfigBytes, "store: exact-size fixture is 64 KiB");
    Check(WriteFileText(configPath, padded), "store: exact-size fixture written");
    ClearLogs();
    {
        const Config config = LoadConfig(configPath);
        Check(!config.highDpi && config.resizableWindow && g_logs.empty(),
              "store: a file exactly at 64 KiB is read and parsed");
    }

    const std::string big(kMaxConfigBytes + 1, ' ');
    Check(WriteFileText(configPath, big), "store: oversize fixture written");
    ClearLogs();
    std::string bigContents = "x";
    exists = false;
    oversize = false;
    error.clear();
    Check(store::ReadConfigFile(configPath, &bigContents, &exists, &oversize, &error) &&
              exists && oversize && bigContents.empty() && error.empty(),
          "store: a file above 64 KiB is reported oversize without reading it");
    {
        const Config config = LoadConfig(configPath);
        Check(config.highDpi && config.resizableWindow && CountLevelLogs(kLogWarn) == 1 &&
                  HasLog("64 KiB"),
              "store: loading an oversize file uses defaults with one warning");
    }

    Check(WriteFileText(configPath, "{not json"), "store: malformed fixture written");
    ClearLogs();
    {
        const Config config = LoadConfig(configPath);
        Check(config.highDpi && config.resizableWindow && CountLevelLogs(kLogWarn) == 1 &&
                  HasLog("malformed JSON"),
              "store: loading malformed JSON uses defaults with one warning");
    }

    const std::string withBom = std::string("\xEF\xBB\xBF", 3) + valid;
    Check(WriteFileText(configPath, withBom), "store: BOM fixture written");
    ClearLogs();
    {
        const Config config = LoadConfig(configPath);
        Check(!config.highDpi && config.resizableWindow && g_logs.empty(),
              "store: loading a BOM-prefixed file parses the feature states");
    }

    SetLogSink(nullptr);
    fs::remove_all(root, ec);
}

}  // namespace

int main() {
    SetLogSink(&TestLogSink);
    TestParse();
    TestStore();
    SetLogSink(nullptr);
    std::printf("%d check(s), %d failure(s)\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
