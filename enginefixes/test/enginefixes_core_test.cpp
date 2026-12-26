// Game-free core tests for EngineFixes: config defaults, tolerant parsing, DPI
// awareness policy, gui_scale math and the bounded config store read path.
#include "enginefixes_config.h"
#include "enginefixes_dpi.h"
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
    {
        ClearLogs();
        const Config config = ParseConfigText("{\"dpi_scale_percent\":125}", true, false);
        Check(config.dpiScalePercent == 125 && config.highDpi && config.resizableWindow &&
                  g_logs.empty(),
              "parse: dpi_scale_percent accepts an in-range integer without a warning");
    }
    {
        ClearLogs();
        const Config low = ParseConfigText("{\"dpi_scale_percent\":25}", true, false);
        const Config high = ParseConfigText("{\"dpi_scale_percent\":400}", true, false);
        Check(low.dpiScalePercent == 25 && high.dpiScalePercent == 400 && g_logs.empty(),
              "parse: dpi_scale_percent accepts both bounds 25 and 400");
    }
    {
        ClearLogs();
        const Config config = ParseConfigText("{\"dpi_scale_percent\":24}", true, false);
        Check(config.dpiScalePercent == 100 && CountLevelLogs(kLogWarn) == 1 &&
                  HasLog("dpi_scale_percent") && HasLog("25..400"),
              "parse: dpi_scale_percent below 25 uses 100 with one warning");
    }
    {
        ClearLogs();
        const Config config = ParseConfigText("{\"dpi_scale_percent\":401}", true, false);
        Check(config.dpiScalePercent == 100 && CountLevelLogs(kLogWarn) == 1 &&
                  HasLog("dpi_scale_percent") && HasLog("25..400"),
              "parse: dpi_scale_percent above 400 uses 100 with one warning");
    }
    {
        ClearLogs();
        const Config config = ParseConfigText("{\"dpi_scale_percent\":-50}", true, false);
        Check(config.dpiScalePercent == 100 && CountLevelLogs(kLogWarn) == 1 &&
                  HasLog("dpi_scale_percent"),
              "parse: a negative dpi_scale_percent uses 100 with one warning");
    }
    {
        ClearLogs();
        const Config config = ParseConfigText("{\"dpi_scale_percent\":125.5}", true, false);
        Check(config.dpiScalePercent == 100 && CountLevelLogs(kLogWarn) == 1 &&
                  HasLog("dpi_scale_percent") && HasLog("not an integer"),
              "parse: a non-integral dpi_scale_percent uses 100 with one warning");
    }
    {
        ClearLogs();
        const Config integralFloat =
            ParseConfigText("{\"dpi_scale_percent\":150.0}", true, false);
        Check(integralFloat.dpiScalePercent == 100 && CountLevelLogs(kLogWarn) == 1 &&
                  HasLog("not an integer"),
              "parse: a JSON float 150.0 is non-integral for dpi_scale_percent");
    }
    {
        ClearLogs();
        const Config text = ParseConfigText("{\"dpi_scale_percent\":\"150\"}", true, false);
        const Config boolean = ParseConfigText("{\"dpi_scale_percent\":true}", true, false);
        const Config huge =
            ParseConfigText("{\"dpi_scale_percent\":9999999999999999999}", true, false);
        Check(text.dpiScalePercent == 100 && boolean.dpiScalePercent == 100 &&
                  huge.dpiScalePercent == 100 && CountLevelLogs(kLogWarn) == 3 &&
                  HasLog("not an integer") && HasLog("25..400"),
              "parse: non-numeric and oversize dpi_scale_percent fall back with warnings");
    }
}

void TestGuiScale() {
    {
        const GuiScaleResult r =
            ComputeGuiScale(1.0f, 96, 100, 1.0f, 3.0f, 1024, 720, 1920, 1080);
        Check(r.scale == 1.0f && r.dpi == 96 && !r.minClamped && !r.maxClamped &&
                  !r.capApplied && r.raw == 1.0f,
              "scale: 96 dpi, user 1.0 and percent 100 is the 1.0 identity");
    }
    {
        const GuiScaleResult r =
            ComputeGuiScale(1.0f, 120, 100, 1.0f, 3.0f, 1024, 720, 1920, 1080);
        Check(r.scale == 1.25f, "scale: 120 dpi gives 1.25");
    }
    {
        const GuiScaleResult r =
            ComputeGuiScale(1.0f, 144, 100, 1.0f, 3.0f, 1024, 720, 1920, 1080);
        Check(r.scale == 1.5f, "scale: 144 dpi gives 1.5");
    }
    {
        const GuiScaleResult r =
            ComputeGuiScale(1.0f, 192, 100, 1.0f, 3.0f, 1024, 720, 3840, 2160);
        Check(r.scale == 2.0f, "scale: 192 dpi gives 2.0 on a 4K desktop");
    }
    {
        const GuiScaleResult r =
            ComputeGuiScale(1.0f, 240, 100, 1.0f, 3.0f, 1024, 720, 3840, 2160);
        Check(r.scale == 2.5f, "scale: 240 dpi gives 2.5 on a 4K desktop");
    }
    {
        const GuiScaleResult r =
            ComputeGuiScale(1.5f, 120, 100, 1.0f, 3.0f, 1024, 720, 3840, 2160);
        Check(r.scale == 1.875f, "scale: user 1.5 at 120 dpi gives 1.875");
    }
    {
        const GuiScaleResult r =
            ComputeGuiScale(1.0f, 120, 125, 1.0f, 3.0f, 1024, 720, 3840, 2160);
        Check(r.scale == 1.563f,
              "scale: percent 125 composes with the DPI factor and rounds to 0.001");
    }
    {
        const GuiScaleResult r =
            ComputeGuiScale(1.0f, 144, 150, 1.0f, 3.0f, 1024, 720, 3840, 2160);
        Check(r.scale == 2.25f, "scale: percent 150 at 144 dpi gives 2.25");
    }
    {
        const GuiScaleResult r =
            ComputeGuiScale(1.0f, 192, 200, 1.0f, 3.0f, 1024, 720, 3840, 2160);
        Check(r.scale == 3.0f && r.maxClamped,
              "scale: percent 200 at 192 dpi clamps to gui_scale_max 3.0");
    }
    {
        const GuiScaleResult r =
            ComputeGuiScale(1.0f, 120, 50, 1.0f, 3.0f, 1024, 720, 1920, 1080);
        Check(r.scale == 1.0f && r.minClamped && r.raw == 0.625f,
              "scale: a low percent clamps up to gui_scale_min");
    }
    {
        const GuiScaleResult r =
            ComputeGuiScale(1.0f, 120, 0, 1.0f, 3.0f, 1024, 720, 1920, 1080);
        Check(r.scale == 1.0f && r.minClamped, "scale: percent 0 clamps to the minimum");
    }
    {
        const GuiScaleResult r =
            ComputeGuiScale(1.0f, 192, 100, 1.0f, 3.0f, 1024, 720, 1920, 1080);
        Check(r.scale == 1.5f && r.capApplied && !r.capHeldAtMin && r.logicalCap == 1.5f,
              "scale: 200% on 1920x1080 is capped to 1.5 by the 1024x720 logical floor");
    }
    {
        const GuiScaleResult r =
            ComputeGuiScale(1.0f, 144, 100, 1.0f, 3.0f, 1024, 720, 1280, 720);
        Check(r.scale == 1.0f && r.capApplied && r.logicalCap == 1.0f,
              "scale: the logical cap uses the smaller of the width and height ratios");
    }
    {
        const GuiScaleResult r =
            ComputeGuiScale(1.0f, 192, 100, 1.0f, 3.0f, 1024, 720, 800, 600);
        Check(r.scale == 1.0f && r.capApplied && r.capHeldAtMin,
              "scale: a render size below the floor holds the cap at gui_scale_min");
    }
    {
        const GuiScaleResult r =
            ComputeGuiScale(1.0f, 192, 100, 1.0f, 3.0f, 1024, 720, 0, 0);
        Check(r.scale == 2.0f && !r.capApplied,
              "scale: an unknown render size skips the logical cap");
    }
    {
        const GuiScaleResult r =
            ComputeGuiScale(1.0f, 0, 100, 1.0f, 3.0f, 1024, 720, 1920, 1080);
        Check(r.scale == 1.0f && r.dpi == 96, "scale: a zero DPI falls back to 96");
    }
    {
        const GuiScaleResult r =
            ComputeGuiScale(1.0f, -120, 100, 1.0f, 3.0f, 1024, 720, 1920, 1080);
        Check(r.scale == 1.0f && r.dpi == 96, "scale: a negative DPI falls back to 96");
    }
    {
        const GuiScaleResult r =
            ComputeGuiScale(1.0f, 10000, 100, 1.0f, 3.0f, 1024, 720, 1920, 1080);
        Check(r.scale == 1.0f && r.dpi == 96,
              "scale: an out-of-band DPI falls back to 96");
    }
    {
        const GuiScaleResult r =
            ComputeGuiScale(1.803f, 120, 100, 1.0f, 3.0f, 1024, 720, 3840, 2160);
        Check(r.scale == 2.254f && r.raw > 2.253f && r.raw < 2.255f,
              "scale: an inexact product rounds the effective scale to 0.001");
    }
    {
        const GuiScaleResult r =
            ComputeGuiScale(NAN, 120, 100, 1.0f, 3.0f, 1024, 720, 1920, 1080);
        Check(r.scale == 1.25f, "scale: a non-finite user scale falls back to 1.0");
    }
    {
        const GuiScaleResult r =
            ComputeGuiScale(1.0f, 120, 100, 2.0f, 1.0f, 1024, 720, 1920, 1080);
        Check(r.scale == 2.0f, "scale: a max below min collapses to the min bound");
    }
    {
        const GuiScaleResult r =
            ComputeGuiScale(1.0f, 192, 100, 1.0005f, 3.0f, 1024, 720, 1025, 5000);
        Check(r.capApplied && !r.capHeldAtMin && r.scale == 1.0005f &&
                  static_cast<double>(r.scale) <= static_cast<double>(r.logicalCap),
              "scale: a custom min off the 0.001 grid stays inside min and the cap");
    }
    {
        const GuiScaleResult r =
            ComputeGuiScale(1.0f, 192, 100, 1.0005f, 3.0f, 1024, 720, 900, 900);
        Check(r.capApplied && r.capHeldAtMin && r.scale == 1.0005f,
              "scale: a cap below a custom min holds the exact min without rounding up");
    }
    {
        Check(IsValidDpi(48) && IsValidDpi(960) && !IsValidDpi(47) && !IsValidDpi(961) &&
                  !IsValidDpi(0),
              "scale: the valid DPI band is 48..960");
        const DpiChoice window = ChooseDpi(144, 96);
        const DpiChoice monitor = ChooseDpi(0, 120);
        const DpiChoice fallback = ChooseDpi(0, 0);
        const DpiChoice truncated = ChooseDpi(-1, 10000);
        Check(window.dpi == 144 && window.source == DpiSource::Window &&
                  monitor.dpi == 120 && monitor.source == DpiSource::Monitor &&
                  fallback.dpi == 96 && fallback.source == DpiSource::Default &&
                  truncated.dpi == 96 && truncated.source == DpiSource::Default,
              "scale: DPI choice prefers the window, then the monitor, then 96");
    }
}

struct FakeDpiState {
    bool aware = false;
    bool contextSucceeds = true;
    bool monitorSucceeds = true;
    bool systemSucceeds = true;
    unsigned long lastErrorValue = 87;
    int isCalls = 0;
    int contextCalls = 0;
    int monitorCalls = 0;
    int systemCalls = 0;
    std::intptr_t lastContext = 0;
    int lastMonitor = 0;
};

FakeDpiState g_fakeDpi;

bool FakeIsDpiAware() {
    ++g_fakeDpi.isCalls;
    return g_fakeDpi.aware;
}
bool FakeSetDpiContext(std::intptr_t context) {
    ++g_fakeDpi.contextCalls;
    g_fakeDpi.lastContext = context;
    return g_fakeDpi.contextSucceeds && !g_fakeDpi.aware;
}
long FakeSetDpiAwareness(int awareness) {
    ++g_fakeDpi.monitorCalls;
    g_fakeDpi.lastMonitor = awareness;
    return (g_fakeDpi.monitorSucceeds && !g_fakeDpi.aware) ? 0 : 0x80070005L;
}
bool FakeSetSystemDpiAware() {
    ++g_fakeDpi.systemCalls;
    return g_fakeDpi.systemSucceeds && !g_fakeDpi.aware;
}
unsigned long FakeGetLastError() { return g_fakeDpi.lastErrorValue; }

DpiAwarenessApi MakeFakeDpiApi() {
    g_fakeDpi = FakeDpiState{};
    DpiAwarenessApi api;
    api.isProcessDpiAware = &FakeIsDpiAware;
    api.setProcessDpiAwarenessContext = &FakeSetDpiContext;
    api.setProcessDpiAwareness = &FakeSetDpiAwareness;
    api.setProcessDPIAware = &FakeSetSystemDpiAware;
    api.getLastError = &FakeGetLastError;
    return api;
}

void TestDpiAwareness() {
    {
        DpiAwarenessApi api = MakeFakeDpiApi();
        g_fakeDpi.aware = true;
        const DpiAwarenessResult r = ApplyDpiAwareness(api);
        Check(r.outcome == DpiAwarenessOutcome::AlreadyAware && g_fakeDpi.isCalls == 1 &&
                  g_fakeDpi.contextCalls == 0 && g_fakeDpi.monitorCalls == 0 &&
                  g_fakeDpi.systemCalls == 0,
              "dpi: an already-aware process makes no awareness call");
    }
    {
        DpiAwarenessApi api = MakeFakeDpiApi();
        const DpiAwarenessResult r = ApplyDpiAwareness(api);
        Check(r.outcome == DpiAwarenessOutcome::PerMonitorV2 && r.triedContext &&
                  g_fakeDpi.lastContext == -4 && g_fakeDpi.monitorCalls == 0 &&
                  g_fakeDpi.systemCalls == 0,
              "dpi: PMv2 is tried first with DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2");
    }
    {
        DpiAwarenessApi api = MakeFakeDpiApi();
        g_fakeDpi.contextSucceeds = false;
        g_fakeDpi.lastErrorValue = 5;
        const DpiAwarenessResult r = ApplyDpiAwareness(api);
        Check(r.outcome == DpiAwarenessOutcome::PerMonitor && r.triedContext &&
                  r.triedMonitor && r.contextError == 5 && g_fakeDpi.lastMonitor == 2 &&
                  g_fakeDpi.systemCalls == 0,
              "dpi: a failed PMv2 call falls back to SetProcessDpiAwareness(PM)");
    }
    {
        DpiAwarenessApi api = MakeFakeDpiApi();
        g_fakeDpi.contextSucceeds = false;
        g_fakeDpi.monitorSucceeds = false;
        g_fakeDpi.lastErrorValue = 87;
        const DpiAwarenessResult r = ApplyDpiAwareness(api);
        Check(r.outcome == DpiAwarenessOutcome::System && r.triedContext &&
                  r.triedMonitor && r.triedSystem &&
                  r.monitorResult == 0x80070005L && g_fakeDpi.systemCalls == 1,
              "dpi: failed PMv2 and PM calls fall back to SetProcessDPIAware");
    }
    {
        DpiAwarenessApi api = MakeFakeDpiApi();
        g_fakeDpi.contextSucceeds = false;
        g_fakeDpi.monitorSucceeds = false;
        g_fakeDpi.systemSucceeds = false;
        g_fakeDpi.lastErrorValue = 5;
        const DpiAwarenessResult r = ApplyDpiAwareness(api);
        Check(r.outcome == DpiAwarenessOutcome::Failed && r.triedContext && r.triedMonitor &&
                  r.triedSystem && r.contextError == 5 && r.systemError == 5 &&
                  r.monitorResult == 0x80070005L,
              "dpi: when every call fails the outcome is Failed with each error kept");
    }
    {
        DpiAwarenessApi api{};
        const DpiAwarenessResult r = ApplyDpiAwareness(api);
        Check(r.outcome == DpiAwarenessOutcome::Failed && !r.triedContext &&
                  !r.triedMonitor && !r.triedSystem,
              "dpi: missing function pointers are skipped and fail closed");
    }
    {
        DpiAwarenessApi api{};
        api.setProcessDPIAware = &FakeSetSystemDpiAware;
        g_fakeDpi = FakeDpiState{};
        const DpiAwarenessResult r = ApplyDpiAwareness(api);
        Check(r.outcome == DpiAwarenessOutcome::System && !r.triedContext &&
                  !r.triedMonitor && r.triedSystem,
              "dpi: only an available call is attempted");
    }
    {
        DpiAwarenessApi api = MakeFakeDpiApi();
        api.isProcessDpiAware = nullptr;
        const DpiAwarenessResult r = ApplyDpiAwareness(api);
        Check(r.outcome == DpiAwarenessOutcome::PerMonitorV2 && g_fakeDpi.isCalls == 0,
              "dpi: a missing IsProcessDPIAware still tries the awareness calls");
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
    TestGuiScale();
    TestDpiAwareness();
    TestMouseRemap();
    TestResizeTracker();
    TestStore();
    SetLogSink(nullptr);
    std::printf("%d check(s), %d failure(s)\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
