// Game-free core tests for EngineFixes: config defaults, tolerant parsing and the
// bounded config store read path.
#include "enginefixes_config.h"
#include "enginefixes_window.h"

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
        Check(!config.highDpi && !config.resizableWindow && config.windowMouseRemap &&
                  g_logs.empty(),
              "parse: version 1 booleans override both defaults");
    }
    {
        ClearLogs();
        const Config config = ParseConfigText(
            "{\"version\":1,\"resizable_window\":true,\"window_mouse_remap\":false}", true,
            false);
        Check(config.resizableWindow && !config.windowMouseRemap && g_logs.empty(),
              "parse: window_mouse_remap=false is read independently");
    }
    {
        ClearLogs();
        const Config config = ParseConfigText("{\"window_mouse_remap\":1}", true, false);
        Check(config.windowMouseRemap && CountLevelLogs(kLogWarn) == 1 &&
                  HasLog("window_mouse_remap"),
              "parse: non-boolean window_mouse_remap falls back to true with one warning");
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
        Check(config.highDpi && !config.resizableWindow && config.windowMouseRemap &&
                  CountLevelLogs(kLogWarn) == 1 && HasLog("high_dpi"),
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

void TestMouseRemap() {
    {
        int x = 123;
        int y = 456;
        RemapMouseToRender(&x, &y, 1920, 1080, 1920, 1080);
        Check(x == 123 && y == 456, "remap: equal client and render sizes are identity");
    }
    {
        int x = 960;
        int y = 540;
        RemapMouseToRender(&x, &y, 1920, 1080, 1024, 720);
        Check(x == 512 && y == 360,
              "remap: a larger client window maps down into the render size");
    }
    {
        int x = 256;
        int y = 180;
        RemapMouseToRender(&x, &y, 512, 360, 1024, 720);
        Check(x == 512 && y == 360,
              "remap: a smaller client window maps up into the render size");
    }
    {
        int x = 1;
        int y = 1;
        RemapMouseToRender(&x, &y, 2, 2, 3, 3);
        Check(x == 2 && y == 2, "remap: half pixels round away from zero");
    }
    {
        int x = 1;
        int y = 2;
        RemapMouseToRender(&x, &y, 3, 3, 4, 4);
        Check(x == 1 && y == 3, "remap: fractions round to the nearest pixel");
    }
    {
        int x = 1919;
        int y = 1079;
        RemapMouseToRender(&x, &y, 1920, 1080, 1024, 720);
        Check(x == 1023 && y == 719, "remap: the far edge clamps to render extent minus one");
    }
    {
        int x = 5000;
        int y = 5000;
        RemapMouseToRender(&x, &y, 1000, 1000, 1024, 720);
        Check(x == 1023 && y == 719, "remap: coordinates beyond the render size clamp");
    }
    {
        int x = -40;
        int y = -1;
        RemapMouseToRender(&x, &y, 1920, 1080, 1024, 720);
        Check(x == 0 && y == 0, "remap: negative coordinates clamp to zero");
    }
    {
        int x = 300;
        int y = 200;
        RemapMouseToRender(&x, &y, 0, 0, 1024, 720);
        Check(x == 300 && y == 200, "remap: a minimized window (0x0 client) leaves input alone");
    }
    {
        int x = 300;
        int y = 200;
        RemapMouseToRender(&x, &y, 800, 0, 1024, 720);
        Check(x == 300 && y == 200, "remap: a zero client extent leaves both axes alone");
    }
    {
        int x = 300;
        int y = 200;
        RemapMouseToRender(&x, &y, 800, 600, 0, 720);
        Check(x == 300 && y == 200, "remap: a zero render extent leaves input alone");
    }
    {
        int x = 800;
        int y = 600;
        RemapMouseToRender(&x, &y, 800, 600, 800, 720);
        Check(x == 800 - 1 && y == 720 - 1,
              "remap: one differing axis clamps both axes to the render bounds");
    }
    {
        int x = 234;
        int y = 0;
        RemapMouseToRender(&x, &y, 1920, 1080, 1024, 720);
        Check(x == 125,
              "remap: client to render composes with a 1.25 gui_scale element at pixel 125");
    }
    {
        RemapMouseToRender(nullptr, nullptr, 1920, 1080, 1024, 720);
        Check(true, "remap: null coordinate pointers are ignored");
    }
}

void TestResizeTracker() {
    {
        ResizeTracker tracker;
        Check(!tracker.Update(1280, 720),
              "tracker: the first non-zero sample only seeds the tracker");
        Check(tracker.seeded && tracker.width == 1280 && tracker.height == 720,
              "tracker: the seeded size is stored");
    }
    {
        ResizeTracker tracker;
        Check(!tracker.Update(0, 0), "tracker: a zero sample before seeding is ignored");
        Check(!tracker.seeded, "tracker: a zero sample does not seed the tracker");
        Check(!tracker.Update(1280, 720), "tracker: the first real sample still only seeds");
        Check(!tracker.Update(1280, 720),
              "tracker: repeated samples of the same size are coalesced");
        Check(tracker.Update(1600, 900), "tracker: a new size is reported once");
        Check(!tracker.Update(1600, 900), "tracker: the new size is not reported twice");
        Check(!tracker.Update(0, 900),
              "tracker: a zero width (minimized) is ignored and keeps the last size");
        Check(tracker.width == 1600 && tracker.height == 900,
              "tracker: ignored zero samples leave the stored size untouched");
        Check(tracker.Update(1280, 720),
              "tracker: returning to an earlier size counts as a change");
        tracker.Reset();
        Check(!tracker.seeded && tracker.width == 0 && tracker.height == 0,
              "tracker: reset clears the stored size");
        Check(!tracker.Update(1024, 720), "tracker: the first sample after reset seeds again");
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
    TestMouseRemap();
    TestResizeTracker();
    TestStore();
    SetLogSink(nullptr);
    std::printf("%d check(s), %d failure(s)\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
