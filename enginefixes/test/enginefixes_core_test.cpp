// Game-free core tests for EngineFixes: config defaults, tolerant parsing, DPI
// awareness policy, gui_scale math and the bounded config store read path.
#include "enginefixes_config.h"
#include "enginefixes_dpi.h"
#include "enginefixes_edgepan.h"
#include "enginefixes_refresh.h"
#include "enginefixes_window.h"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <limits>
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
        Check(config.highDpi && config.resizableWindow && config.windowRebuild &&
                  config.edgePanFocus && !config.disableEdgePanning && g_logs.empty(),
              "parse: a missing config file is defaults without a warning");
    }
    {
        ClearLogs();
        const Config config =
            ParseConfigText("{\"version\":1,\"high_dpi\":false,\"resizable_window\":false}", true,
                            false);
        Check(!config.highDpi && !config.resizableWindow && config.windowRebuild &&
                  g_logs.empty(),
              "parse: version 1 booleans override both defaults");
    }
    {
        ClearLogs();
        const Config config = ParseConfigText("{\"window_rebuild\":false}", true, false);
        Check(!config.windowRebuild && config.highDpi && config.resizableWindow &&
                  g_logs.empty(),
              "parse: window_rebuild=false disables the rebuild without touching other keys");
    }
    {
        ClearLogs();
        const Config config = ParseConfigText("{\"window_rebuild\":1}", true, false);
        Check(config.windowRebuild && CountLevelLogs(kLogWarn) == 1 &&
                  HasLog("window_rebuild"),
              "parse: non-boolean window_rebuild falls back to true with one warning");
    }
    {
        ClearLogs();
        const Config config = ParseConfigText(
            "{\"high_dpi\":true,\"resizable_window\":true,\"window_rebuild\":false}", true,
            false);
        Check(config.highDpi && config.resizableWindow && !config.windowRebuild && g_logs.empty(),
              "parse: window_rebuild is independent of resizable_window");
    }
    {
        ClearLogs();
        const Config config = ParseConfigText("{\"edge_pan_focus\":false}", true, false);
        Check(!config.edgePanFocus && config.highDpi && config.autoScale &&
                  config.resizableWindow && config.windowRebuild && g_logs.empty(),
              "parse: edge_pan_focus=false disables the gate without touching other keys");
    }
    {
        ClearLogs();
        const Config def = ParseConfigText("", false, false);
        const Config off = ParseConfigText("{\"auto_scale\":false}", true, false);
        Check(def.autoScale && !off.autoScale && off.highDpi && off.resizableWindow &&
                  off.windowRebuild && off.edgePanFocus && g_logs.empty(),
              "parse: auto_scale defaults true and false disables only itself");
    }
    {
        ClearLogs();
        const Config config =
            ParseConfigText("{\"high_dpi\":false,\"auto_scale\":true,\"resizable_window\":false}",
                            true, false);
        Check(!config.highDpi && config.autoScale && !config.resizableWindow && g_logs.empty(),
              "parse: auto_scale is independent of high_dpi and resizable_window");
    }
    {
        ClearLogs();
        const Config config = ParseConfigText("{\"auto_scale\":\"off\"}", true, false);
        Check(config.autoScale && CountLevelLogs(kLogWarn) == 1 && HasLog("auto_scale") &&
                  HasLog("using default true"),
              "parse: non-boolean auto_scale falls back to true with one warning");
    }
    {
        ClearLogs();
        const Config config = ParseConfigText("{\"auto_scale\":0}", true, false);
        Check(config.autoScale && CountLevelLogs(kLogWarn) == 1 && HasLog("auto_scale"),
              "parse: numeric auto_scale is not a boolean and uses the default");
    }
    {
        ClearLogs();
        const Config config = ParseConfigText("{\"edge_pan_focus\":1}", true, false);
        Check(config.edgePanFocus && CountLevelLogs(kLogWarn) == 1 &&
                  HasLog("edge_pan_focus"),
              "parse: non-boolean edge_pan_focus falls back to true with one warning");
    }
    {
        ClearLogs();
        const Config config = ParseConfigText(
            "{\"high_dpi\":false,\"resizable_window\":false,\"edge_pan_focus\":false}", true,
            false);
        Check(!config.highDpi && !config.resizableWindow && !config.edgePanFocus &&
                  g_logs.empty(),
              "parse: edge_pan_focus is independent of the other feature keys");
    }
    {
        ClearLogs();
        const Config config = ParseConfigText("{\"edge_pan_focus\":true}", true, false);
        Check(config.edgePanFocus && !config.disableEdgePanning && g_logs.empty(),
              "parse: disable_edge_panning defaults false when absent");
    }
    {
        ClearLogs();
        const Config config = ParseConfigText("{\"disable_edge_panning\":true}", true, false);
        Check(config.disableEdgePanning && config.edgePanFocus && config.highDpi &&
                  config.autoScale && config.resizableWindow && config.windowRebuild &&
                  g_logs.empty(),
              "parse: disable_edge_panning=true disables edge panning without touching other "
              "keys");
    }
    {
        ClearLogs();
        const Config config = ParseConfigText("{\"disable_edge_panning\":false}", true, false);
        Check(!config.disableEdgePanning && config.edgePanFocus && g_logs.empty(),
              "parse: disable_edge_panning=false keeps edge panning enabled without a warning");
    }
    {
        ClearLogs();
        const Config config = ParseConfigText("{\"disable_edge_panning\":1}", true, false);
        Check(!config.disableEdgePanning && CountLevelLogs(kLogWarn) == 1 &&
                  HasLog("disable_edge_panning") && HasLog("using default false"),
              "parse: non-boolean disable_edge_panning falls back to false with one warning");
    }
    {
        ClearLogs();
        const Config config = ParseConfigText(
            "{\"disable_edge_panning\":true,\"edge_pan_focus\":false,\"high_dpi\":false}", true,
            false);
        Check(config.disableEdgePanning && !config.edgePanFocus && !config.highDpi &&
                  g_logs.empty(),
              "parse: disable_edge_panning is independent of edge_pan_focus and high_dpi");
    }
    {
        ClearLogs();
        // Main-menu promo window name matcher: exact 8-byte rtt_view only.
        Check(enginefixes::IsPromoWindowName("rtt_view", 8),
              "promo name: rtt_view of length 8 matches");
        Check(!enginefixes::IsPromoWindowName("rtt_view", 7) &&
                  !enginefixes::IsPromoWindowName("rtt_view2", 9) &&
                  !enginefixes::IsPromoWindowName("mainmenu", 8) &&
                  !enginefixes::IsPromoWindowName("RTT_VIEW", 8) &&
                  !enginefixes::IsPromoWindowName(nullptr, 8),
              "promo name: other names, lengths, case, null and other windows do not match");

        const Config config = ParseConfigText("{\"window_mouse_remap\":false}", true, false);
        Check(config.highDpi && config.resizableWindow && g_logs.empty(),
              "parse: the removed window_mouse_remap key is ignored without a warning");
    }
    {
        // Bitmap-font layout cache packing and vtable recognition.
        const std::uint64_t packed = enginefixes::PackFontLogicalCache(1706, 923);
        Check(packed == 0x0000039B000006AAull &&
                  (packed & 0xffffffffull) == 1706ull && (packed >> 32) == 923ull,
              "font cache: logical size packs width in the low dword and height in the high "
              "dword like Graphics+0x1e0");
        Check(enginefixes::PackFontLogicalCache(0, -5) == 0 &&
                  enginefixes::PackFontLogicalCache(-1, 720) == 0x000002D000000000ull,
              "font cache: non-positive dimensions are clamped to zero");
        const std::uintptr_t base = 0x140000000ull;
        Check(enginefixes::IsFontRendererVtable(base, base + 0x10597A8) &&
                  enginefixes::IsFontRendererVtable(base, base + 0x10E6288) &&
                  !enginefixes::IsFontRendererVtable(base, base + 0x10597A9) &&
                  !enginefixes::IsFontRendererVtable(base, 0) &&
                  !enginefixes::IsFontRendererVtable(0, base + 0x10597A8),
              "font cache: only the pinned bitmapfont renderer vtables match");
        Check(enginefixes::IsFontResourceNodeVtable(base, base + 0x1059880) &&
                  !enginefixes::IsFontResourceNodeVtable(base, base + 0x1059881) &&
                  !enginefixes::IsFontResourceNodeVtable(base, 0) &&
                  !enginefixes::IsFontResourceNodeVtable(0, base + 0x1059880),
              "font cache: only the pinned bitmapfont resource-node vtable matches");
    }
    {
        // Window element/definition vtable recognition and the menu_settings
        // controller entry adjustment.
        const std::uintptr_t base = 0x140000000ull;
        Check(enginefixes::IsWindowElementVtable(base, base + 0x10E7D80) &&
                  !enginefixes::IsWindowElementVtable(base, base + 0x10E0750) &&
                  !enginefixes::IsWindowElementVtable(base, base + 0x10E7D81) &&
                  !enginefixes::IsWindowElementVtable(base, 0) &&
                  !enginefixes::IsWindowElementVtable(0, base + 0x10E7D80),
              "menu_settings: only the pinned windowType element vtable matches");
        Check(enginefixes::IsWindowDefinitionVtable(base, base + 0x10E0750) &&
                  !enginefixes::IsWindowDefinitionVtable(base, base + 0x10E7D80) &&
                  !enginefixes::IsWindowDefinitionVtable(base, 0) &&
                  !enginefixes::IsWindowDefinitionVtable(0, base + 0x10E0750),
              "menu_settings: only the pinned window definition vtable matches");
        Check(enginefixes::IsWarIconBoxVtable(base, base + 0x10D84A0) &&
                  !enginefixes::IsWarIconBoxVtable(base, base + 0x10D84A8) &&
                  !enginefixes::IsWarIconBoxVtable(base, base + 0x10E0750) &&
                  !enginefixes::IsWarIconBoxVtable(base, 0) &&
                  !enginefixes::IsWarIconBoxVtable(0, base + 0x10D84A0),
              "war icons: only the pinned war icon box controller vtable matches");
        Check(enginefixes::IsWarOverviewVtable(base, base + 0x10D84B0) &&
                  !enginefixes::IsWarOverviewVtable(base, base + 0x10D84B8) &&
                  !enginefixes::IsWarOverviewVtable(base, base + 0x10D84A0) &&
                  !enginefixes::IsWarOverviewVtable(base, 0) &&
                  !enginefixes::IsWarOverviewVtable(0, base + 0x10D84B0),
              "war icons: only the pinned war overview controller vtable matches");
        Check(enginefixes::IsValidAlertCount(0) && enginefixes::IsValidAlertCount(1) &&
                  enginefixes::IsValidAlertCount(
                      static_cast<int>(enginefixes::kAlertEntryCount)) &&
                  !enginefixes::IsValidAlertCount(-1) &&
                  !enginefixes::IsValidAlertCount(
                      static_cast<int>(enginefixes::kAlertEntryCount) + 1) &&
                  enginefixes::AlertEntryWindowOffset(0) == 0x28 &&
                  enginefixes::AlertEntryWindowOffset(1) == 0x530 &&
                  enginefixes::AlertEntryWindowOffset(
                      enginefixes::kAlertEntryCount - 1) ==
                      0x28 + (enginefixes::kAlertEntryCount - 1) * 0x508 &&
                  enginefixes::kAlertControllerCountOffset == 0x04 &&
                  enginefixes::kAlertControllerStepOffset == 0x08,
              "alert icons: the alert count bound and entry window offsets match the controller "
              "layout");
        Check(enginefixes::IsMapIconContextVtable(base, base + 0x105A0C0) &&
                  !enginefixes::IsMapIconContextVtable(base, base + 0x105A0C8) &&
                  !enginefixes::IsMapIconContextVtable(base, base + 0x10E7D80) &&
                  !enginefixes::IsMapIconContextVtable(base, 0) &&
                  !enginefixes::IsMapIconContextVtable(0, base + 0x105A0C0) &&
                  enginefixes::kMapIconContextVectorBegin == 0x258 &&
                  enginefixes::kMapIconContextVectorEnd == 0x260 &&
                  enginefixes::kMapIconCellCount == 9 &&
                  enginefixes::MapIconCellOffset(0) == 0x438 &&
                  enginefixes::MapIconCellOffset(1) == 0x440 &&
                  enginefixes::MapIconCellOffset(2) == 0x448 &&
                  enginefixes::MapIconCellOffset(3) == 0x450 &&
                  enginefixes::MapIconCellOffset(4) == 0x458 &&
                  enginefixes::MapIconCellOffset(5) == 0x460 &&
                  enginefixes::MapIconCellOffset(6) == 0x498 &&
                  enginefixes::MapIconCellOffset(7) == 0x4a8 &&
                  enginefixes::MapIconCellOffset(8) == 0x4b0 &&
                  enginefixes::kMaxMapIconElements == 16384,
              "map icons: only the pinned map icon context vtable matches and the cell offsets "
              "are the six unit_mapicon cells plus combat_mapicon, combat_incoming_icon and "
              "trade_center_icon");
        Check(enginefixes::IsCombatControllerVtable(base, base + 0x1022068) &&
                  !enginefixes::IsCombatControllerVtable(base, base + 0x1022070) &&
                  !enginefixes::IsCombatControllerVtable(base, base + 0x10D69C8) &&
                  !enginefixes::IsCombatControllerVtable(base, 0) &&
                  !enginefixes::IsCombatControllerVtable(0, base + 0x1022068) &&
                  enginefixes::IsFlankControllerVtable(base, base + 0x10D69C8) &&
                  !enginefixes::IsFlankControllerVtable(base, base + 0x10D69D0) &&
                  !enginefixes::IsFlankControllerVtable(base, base + 0x1022068) &&
                  !enginefixes::IsFlankControllerVtable(base, 0) &&
                  !enginefixes::IsFlankControllerVtable(0, base + 0x10D69C8) &&
                  enginefixes::kCombatControllerVtableRva == 0x1022068 &&
                  enginefixes::kFlankControllerVtableRva == 0x10D69C8 &&
                  enginefixes::kCombatFlankLeftOffset == 0x278 &&
                  enginefixes::kCombatFlankRightOffset == 0x280 &&
                  enginefixes::kFlankWindowOffset == 0x38 &&
                  enginefixes::kCombatFlankCount == 2 &&
                  enginefixes::CombatFlankOffset(0) == 0x278 &&
                  enginefixes::CombatFlankOffset(1) == 0x280,
              "flank designer: only the pinned combat and flank controller vtables match and "
              "the sub-controller and window offsets match the controller layout");
        Check(enginefixes::IsGotoBoxControllerVtable(base, base + 0x106B488) &&
                  !enginefixes::IsGotoBoxControllerVtable(base, base + 0x106B490) &&
                  !enginefixes::IsGotoBoxControllerVtable(base, base + 0x106FE78) &&
                  !enginefixes::IsGotoBoxControllerVtable(base, 0) &&
                  !enginefixes::IsGotoBoxControllerVtable(0, base + 0x106B488) &&
                  enginefixes::IsLedgerControllerVtable(base, base + 0x106FE78) &&
                  !enginefixes::IsLedgerControllerVtable(base, base + 0x106FE80) &&
                  !enginefixes::IsLedgerControllerVtable(base, base + 0x106B488) &&
                  !enginefixes::IsLedgerControllerVtable(base, 0) &&
                  !enginefixes::IsLedgerControllerVtable(0, base + 0x106FE78) &&
                  enginefixes::kIdlerRightClickMenu == 0x67b0 &&
                  enginefixes::kIdlerBrowserWindow == 0x53b8 &&
                  enginefixes::kIdlerGotoBoxController == 0x6758 &&
                  enginefixes::kIdlerLedgerController == 0x6978 &&
                  enginefixes::kGotoBoxControllerVtableRva == 0x106B488 &&
                  enginefixes::kLedgerControllerVtableRva == 0x106FE78 &&
                  enginefixes::kGotoBoxWindowOffset == 0x140 &&
                  enginefixes::kLedgerWindowOffset == 0x40 &&
                  enginefixes::kStoreNamedWindowOpenSlot == 0x50 &&
                  enginefixes::kStoreContextWindowOpenSlot == 0x58 &&
                  enginefixes::kWindowChildByNameSlot == 0x78 &&
                  enginefixes::kWindowChildByKeySlot == 0x90 &&
                  enginefixes::kWindowChildListSlot == 0x110 &&
                  enginefixes::kButtonDelegateOffset == 0x60 &&
                  enginefixes::kButtonDelegateBindSlot == 0x08 &&
                  enginefixes::kBrowserDelegateCount == 4 &&
                  enginefixes::kBrowserDelegateOffsets[0] == 0x1448 &&
                  enginefixes::kBrowserDelegateOffsets[1] == 0x14e8 &&
                  enginefixes::kBrowserDelegateOffsets[2] == 0x1588 &&
                  enginefixes::kBrowserDelegateOffsets[3] == 0x1628 &&
                  enginefixes::kGotoBoxDelegateCount == 3 &&
                  enginefixes::kGotoBoxDelegateOffsets[0] == 0x10 &&
                  enginefixes::kGotoBoxDelegateOffsets[1] == 0x68 &&
                  enginefixes::kGotoBoxDelegateOffsets[2] == 0xc0 &&
                  enginefixes::kGotoBoxDelegateSlots[0] == 0x78 &&
                  enginefixes::kGotoBoxDelegateSlots[1] == 0x78 &&
                  enginefixes::kGotoBoxDelegateSlots[2] == 0x90 &&
                  enginefixes::kLedgerDelegateCount == 3 &&
                  enginefixes::kLedgerDelegateOffsets[0] == 0x120 &&
                  enginefixes::kLedgerDelegateOffsets[1] == 0x178 &&
                  enginefixes::kLedgerDelegateOffsets[2] == 0x1d0,
              "persistent in-game windows: the goto_box and ledger controller vtables, owner "
              "offsets and delegate layouts match the engine");
        Check(enginefixes::IsUnitPanelControllerVtable(base, base + 0x10D6C28) &&
                  !enginefixes::IsUnitPanelControllerVtable(base, base + 0x10D6C30) &&
                  !enginefixes::IsUnitPanelControllerVtable(base, base + 0x10D6C98) &&
                  !enginefixes::IsUnitPanelControllerVtable(base, 0) &&
                  !enginefixes::IsUnitPanelControllerVtable(0, base + 0x10D6C28) &&
                  enginefixes::IsReorgControllerVtable(base, base + 0x10D6C98) &&
                  !enginefixes::IsReorgControllerVtable(base, base + 0x10D6CA0) &&
                  !enginefixes::IsReorgControllerVtable(base, base + 0x10D6C28) &&
                  !enginefixes::IsReorgControllerVtable(base, 0) &&
                  !enginefixes::IsReorgControllerVtable(0, base + 0x10D6C98) &&
                  enginefixes::IsSubunitEntryVtable(base, base + 0x10D69D8) &&
                  !enginefixes::IsSubunitEntryVtable(base, base + 0x10D69E0) &&
                  !enginefixes::IsSubunitEntryVtable(base, base + 0x10D6C98) &&
                  !enginefixes::IsSubunitEntryVtable(base, 0) &&
                  !enginefixes::IsSubunitEntryVtable(0, base + 0x10D69D8) &&
                  enginefixes::kIdlerUnitPanelController == 0x53f0 &&
                  enginefixes::kIdlerReorgController == 0x53e8 &&
                  enginefixes::kUnitPanelControllerVtableRva == 0x10D6C28 &&
                  enginefixes::kReorgControllerVtableRva == 0x10D6C98 &&
                  enginefixes::kSubunitEntryVtableRva == 0x10D69D8 &&
                  enginefixes::kUnitPanelWindowOffset == 0x38 &&
                  enginefixes::kReorgWindowOffset == 0x30 &&
                  enginefixes::kSubunitEntryWindowOffset == 0x38 &&
                  enginefixes::kUnitPanelEntryListCount == 3 &&
                  enginefixes::UnitPanelEntryListHead(0) == 0x48 &&
                  enginefixes::UnitPanelEntryListHead(1) == 0x78 &&
                  enginefixes::UnitPanelEntryListHead(2) == 0x60 &&
                  enginefixes::UnitPanelEntryListCountOffset(0) == 0x58 &&
                  enginefixes::UnitPanelEntryListCountOffset(1) == 0x88 &&
                  enginefixes::UnitPanelEntryListCountOffset(2) == 0x70 &&
                  enginefixes::kUnitPanelEntryNodeNext == 0x10 &&
                  enginefixes::IsValidUnitPanelEntryCount(0) &&
                  enginefixes::IsValidUnitPanelEntryCount(enginefixes::kMaxUnitPanelEntries) &&
                  !enginefixes::IsValidUnitPanelEntryCount(-1) &&
                  !enginefixes::IsValidUnitPanelEntryCount(enginefixes::kMaxUnitPanelEntries + 1) &&
                  enginefixes::kIdlerMenuSettingsController == 0x6710 &&
                  enginefixes::kInGameMenuSettingsControllerVtableRva == 0x1066168 &&
                  enginefixes::IsInGameMenuSettingsControllerVtable(base, base + 0x1066168) &&
                  !enginefixes::IsInGameMenuSettingsControllerVtable(base, base + 0x1066170) &&
                  !enginefixes::IsInGameMenuSettingsControllerVtable(base, 0) &&
                  !enginefixes::IsInGameMenuSettingsControllerVtable(0, base + 0x1066168) &&
                  enginefixes::kMenuSettingsWindowOffset == 0x990,
              "unit-panel/reorg: only the pinned controller and subunit entry vtables match and "
              "the entry list heads/counts and window offsets match the controller layout");
        Check(!enginefixes::IsDyingElementFlag(0x00) &&
                  !enginefixes::IsDyingElementFlag(0x7f) &&
                  enginefixes::IsDyingElementFlag(0x80) &&
                  enginefixes::IsDyingElementFlag(0x84) &&
                  enginefixes::IsDyingElementFlag(0xff),
              "menu_settings: element flags of 0x80 and above are dying");
        Check(enginefixes::kMaxRetiredWindows == 1024 &&
                  enginefixes::kMaxRetiredWindowTreeNodes == 512 &&
                  enginefixes::IsValidRetiredWindowTreeCount(0) &&
                  enginefixes::IsValidRetiredWindowTreeCount(
                      enginefixes::kMaxRetiredWindowTreeNodes) &&
                  !enginefixes::IsValidRetiredWindowTreeCount(
                      enginefixes::kMaxRetiredWindowTreeNodes + 1) &&
                  enginefixes::kSpecialWindowElementVtableRva == 0x10599D0 &&
                  enginefixes::kSpecialWindowDefinitionVtableRva == 0x1059DC0 &&
                  enginefixes::IsRetiredWindowElementVtable(base, base + 0x10E7D80) &&
                  enginefixes::IsRetiredWindowElementVtable(base, base + 0x10599D0) &&
                  !enginefixes::IsRetiredWindowElementVtable(base, base + 0x1059DC0) &&
                  !enginefixes::IsRetiredWindowElementVtable(base, 0) &&
                  enginefixes::IsRetiredWindowClass(base, base + 0x10E7D80,
                                                    base + 0x10E0750) &&
                  enginefixes::IsRetiredWindowClass(base, base + 0x10599D0,
                                                    base + 0x1059DC0) &&
                  !enginefixes::IsRetiredWindowClass(base, base + 0x10E7D80,
                                                     base + 0x1059DC0) &&
                  !enginefixes::IsRetiredWindowClass(base, base + 0x10599D0,
                                                     base + 0x10E0750) &&
                  !enginefixes::IsRetiredWindowClass(base, 0, base + 0x10E0750),
              "old-generation cleanup: the retirement bounds, window classes and subwindow "
              "tree bound match the bounded registry walk");
        const std::uintptr_t controller = 0x000001A000001000ull;
        const void* entry =
            reinterpret_cast<const void*>(controller + enginefixes::kMenuSettingsSubobjectOffset);
        Check(enginefixes::MenuSettingsControllerBase(entry) ==
                      reinterpret_cast<const void*>(controller) &&
                  enginefixes::MenuSettingsControllerBase(nullptr) == nullptr &&
                  enginefixes::MenuSettingsControllerBase(reinterpret_cast<const void*>(0x800)) ==
                      nullptr,
              "menu_settings: the vector entry points to the controller's +0xcc8 subobject");
    }
    {
        ClearLogs();
        const Config config = ParseConfigText("{\"resizable_window\":1}", true, false);
        Check(config.resizableWindow && CountLevelLogs(kLogWarn) == 1 &&
                  HasLog("resizable_window"),
              "parse: non-boolean resizable_window falls back to true with one warning");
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
    {
        ClearLogs();
        const Config config = ParseConfigText("{\"dpi_scale_percent\":125}", true, false);
        Check(config.dpiScalePercent == 125 && config.highDpi && config.resizableWindow &&
                  config.windowRebuild && g_logs.empty(),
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
    {
        ClearLogs();
        const Config def = ParseConfigText("", false, false);
        const Config off = ParseConfigText("{\"auto_refresh_rate\":false}", true, false);
        Check(def.autoRefreshRate && !off.autoRefreshRate && off.highDpi && off.autoScale &&
                  off.resizableWindow && off.windowRebuild && off.edgePanFocus && g_logs.empty(),
              "parse: auto_refresh_rate defaults true and false disables only itself");
    }
    {
        ClearLogs();
        const Config config = ParseConfigText(
            "{\"high_dpi\":false,\"auto_scale\":false,\"auto_refresh_rate\":true,"
            "\"resizable_window\":false}",
            true, false);
        Check(!config.highDpi && !config.autoScale && config.autoRefreshRate &&
                  !config.resizableWindow && config.windowRebuild && g_logs.empty(),
              "parse: auto_refresh_rate is independent of high_dpi, auto_scale and "
              "resizable_window");
    }
    {
        ClearLogs();
        const Config config = ParseConfigText("{\"auto_refresh_rate\":\"off\"}", true, false);
        Check(config.autoRefreshRate && CountLevelLogs(kLogWarn) == 1 &&
                  HasLog("auto_refresh_rate") && HasLog("using default true"),
              "parse: non-boolean auto_refresh_rate falls back to true with one warning");
    }
    {
        ClearLogs();
        const Config config = ParseConfigText("{\"auto_refresh_rate\":0}", true, false);
        Check(config.autoRefreshRate && CountLevelLogs(kLogWarn) == 1 &&
                  HasLog("auto_refresh_rate"),
              "parse: numeric auto_refresh_rate is not a boolean and uses the default");
    }
    {
        ClearLogs();
        const Config config = ParseConfigText(
            "{\"version\":1,\"high_dpi\":false,\"auto_scale\":false,"
            "\"auto_refresh_rate\":false,\"dpi_scale_percent\":150,"
            "\"resizable_window\":false,\"window_rebuild\":false,"
            "\"edge_pan_focus\":false,\"disable_edge_panning\":false,\"future_key\":true}",
            true, false);
        Check(!config.highDpi && !config.autoScale && !config.autoRefreshRate &&
                  config.dpiScalePercent == 150 && !config.resizableWindow &&
                  !config.windowRebuild && !config.edgePanFocus &&
                  !config.disableEdgePanning && g_logs.empty(),
              "parse: an explicit all-off config disables every feature flag with no warning");
    }
}

void TestRefreshRateHelpers() {
    Check(!IsValidRefreshRate(0) && IsValidRefreshRate(1) && IsValidRefreshRate(60) &&
              IsValidRefreshRate(1000) && !IsValidRefreshRate(1001) &&
              !IsValidRefreshRate(-60),
          "refresh: the valid rate range is 1..1000 Hz");
    Check(RefreshRateFromRational(59973, 1000) == 60 &&
              RefreshRateFromRational(164991, 1000) == 165 &&
              RefreshRateFromRational(60, 1) == 60 &&
              RefreshRateFromRational(59940, 1000) == 60 &&
              RefreshRateFromRational(23976, 1001) == 24 &&
              RefreshRateFromRational(144000, 1000) == 144 &&
              RefreshRateFromRational(24000, 1001) == 24,
          "refresh: rationals round to the nearest whole Hz");
    Check(RefreshRateFromRational(0, 1000) == 0 && RefreshRateFromRational(60000, 0) == 0 &&
              RefreshRateFromRational(1200, 1) == 0 && RefreshRateFromRational(1001, 1) == 0 &&
              RefreshRateFromRational(1000000, 1) == 0 && RefreshRateFromRational(1, 3) == 0,
          "refresh: empty, out-of-range and sub-half-Hz rationals are unusable");
    {
        const RefreshCandidate candidates[] = {
            {164991, 1000, RefreshSource::QueryDisplayConfigPath},
            {59973, 1000, RefreshSource::QueryDisplayConfigMode},
        };
        const RefreshSelection selected = SelectRefreshRate(candidates, 2);
        Check(selected.valid() && selected.hz == 165 && selected.numerator == 164991 &&
                  selected.denominator == 1000 &&
                  selected.source == RefreshSource::QueryDisplayConfigPath,
              "refresh: selection takes the first valid candidate (path rational first)");
    }
    {
        const RefreshCandidate candidates[] = {
            {0, 0, RefreshSource::QueryDisplayConfigPath},
            {59973, 1000, RefreshSource::QueryDisplayConfigMode},
            {165, 1, RefreshSource::EnumDisplay},
        };
        const RefreshSelection selected = SelectRefreshRate(candidates, 3);
        Check(selected.valid() && selected.hz == 60 &&
                  selected.source == RefreshSource::QueryDisplayConfigMode,
              "refresh: an unusable path rational falls through to the target mode vSync");
    }
    {
        const RefreshCandidate candidates[] = {
            {0, 0, RefreshSource::QueryDisplayConfigPath},
            {0, 0, RefreshSource::QueryDisplayConfigMode},
            RefreshCandidateFromHz(165, RefreshSource::EnumDisplay),
        };
        const RefreshSelection selected = SelectRefreshRate(candidates, 3);
        Check(selected.valid() && selected.hz == 165 && selected.numerator == 165 &&
                  selected.denominator == 1 &&
                  selected.source == RefreshSource::EnumDisplay,
              "refresh: the EnumDisplaySettings current-mode integer is the fallback");
    }
    {
        const RefreshCandidate candidates[] = {
            {0, 0, RefreshSource::QueryDisplayConfigPath},
            {0, 0, RefreshSource::QueryDisplayConfigMode},
        };
        const RefreshSelection selected = SelectRefreshRate(candidates, 2);
        Check(!selected.valid() && selected.hz == 0 && selected.source == RefreshSource::None,
              "refresh: all-invalid candidates select nothing");
        const RefreshSelection none = SelectRefreshRate(nullptr, 0);
        Check(!none.valid(), "refresh: a null candidate list selects nothing");
        const RefreshCandidate zero = RefreshCandidateFromHz(0, RefreshSource::Override);
        Check(zero.numerator == 0 && zero.denominator == 0,
              "refresh: a non-positive integer override has an empty rational");
    }
    Check(std::string(RefreshSourceName(RefreshSource::QueryDisplayConfigPath)) ==
                  "QueryDisplayConfig(path)" &&
              std::string(RefreshSourceName(RefreshSource::QueryDisplayConfigMode)) ==
                  "QueryDisplayConfig(mode)" &&
              std::string(RefreshSourceName(RefreshSource::EnumDisplay)) ==
                  "EnumDisplaySettings" &&
              std::string(RefreshSourceName(RefreshSource::Override)) == "override" &&
              std::string(RefreshSourceName(RefreshSource::None)) == "none",
          "refresh: source names identify the reading origin");
    Check(DecideRefreshApply(false, true, false, true) == RefreshApplyDecision::Off &&
              !RefreshApplyWritesSetting(RefreshApplyDecision::Off),
          "refresh: auto_refresh_rate=false never applies");
    Check(DecideRefreshApply(true, false, false, true) == RefreshApplyDecision::NoReading &&
              DecideRefreshApply(true, false, true, false) == RefreshApplyDecision::NoReading &&
              !RefreshApplyWritesSetting(RefreshApplyDecision::NoReading),
          "refresh: an unusable reading is a refusal in every mode");
    Check(DecideRefreshApply(true, true, false, false) == RefreshApplyDecision::ApplyWindowed &&
              RefreshApplyWritesSetting(RefreshApplyDecision::ApplyWindowed),
          "refresh: windowed applies a valid rate without a mode-list check");
    Check(DecideRefreshApply(true, true, true, true) == RefreshApplyDecision::ApplyFullscreen &&
              RefreshApplyWritesSetting(RefreshApplyDecision::ApplyFullscreen),
          "refresh: fullscreen applies a valid rate when the resolution lists it");
    Check(DecideRefreshApply(true, true, true, false) ==
                  RefreshApplyDecision::UnsupportedFullscreenMode &&
              !RefreshApplyWritesSetting(RefreshApplyDecision::UnsupportedFullscreenMode),
          "refresh: fullscreen refuses a rate the resolution does not list");
    Check(DecideRuntimeRefresh(false, false, true, false, 0, 0) ==
                  RefreshRuntimeDecision::NoReading &&
              DecideRuntimeRefresh(false, true, true, false, 0, 0) ==
                  RefreshRuntimeDecision::NoReading,
          "refresh: a runtime call without a valid reading does nothing");
    Check(DecideRuntimeRefresh(true, false, false, true, 60, 165) ==
                  RefreshRuntimeDecision::Apply &&
              DecideRuntimeRefresh(true, false, false, false, 0, 165) ==
                  RefreshRuntimeDecision::Apply,
          "refresh: windowed and borderless runtime calls follow a valid monitor rate");
    Check(DecideRuntimeRefresh(true, true, false, false, 0, 165) ==
                  RefreshRuntimeDecision::UnsupportedFullscreenMode &&
              DecideRuntimeRefresh(true, true, false, true, 120, 120) ==
                  RefreshRuntimeDecision::UnsupportedFullscreenMode,
          "refresh: a fullscreen rate the configured resolution does not list is refused");
    Check(DecideRuntimeRefresh(true, true, true, true, 120, 165) ==
                  RefreshRuntimeDecision::KeepFullscreenValue &&
              DecideRuntimeRefresh(true, true, true, true, 165, 120) ==
                  RefreshRuntimeDecision::KeepFullscreenValue,
          "refresh: a fullscreen runtime call keeps a valid setting that differs from the "
          "monitor reading");
    Check(DecideRuntimeRefresh(true, true, true, true, 165, 165) ==
                  RefreshRuntimeDecision::Apply &&
              DecideRuntimeRefresh(true, true, true, false, 0, 165) ==
                  RefreshRuntimeDecision::Apply,
          "refresh: a fullscreen runtime call applies only when the setting is unset or "
          "matches the monitor");
    {
        const RefreshPostInitDecision windowed =
            DecideRefreshAfterGraphicsInit(false, 0, 165);
        Check(windowed.writeDesired && !windowed.keepEngineValue,
              "refresh: windowed re-applies the rate the engine zeroed during init");
        const RefreshPostInitDecision windowedStale =
            DecideRefreshAfterGraphicsInit(false, 120, 165);
        Check(windowedStale.writeDesired,
              "refresh: windowed re-applies the rate over any post-init value");
        const RefreshPostInitDecision fullscreenSame =
            DecideRefreshAfterGraphicsInit(true, 165, 165);
        Check(!fullscreenSame.writeDesired && fullscreenSame.keepEngineValue,
              "refresh: fullscreen keeps the engine's resolved rate when it matches");
        const RefreshPostInitDecision fullscreenOther =
            DecideRefreshAfterGraphicsInit(true, 120, 165);
        Check(!fullscreenOther.writeDesired && fullscreenOther.keepEngineValue,
              "refresh: fullscreen keeps a different non-zero rate the engine resolved");
        const RefreshPostInitDecision fullscreenZero =
            DecideRefreshAfterGraphicsInit(true, 0, 165);
        Check(fullscreenZero.writeDesired && !fullscreenZero.keepEngineValue,
              "refresh: fullscreen re-applies the rate when the engine left zero");
        const RefreshPostInitDecision invalid =
            DecideRefreshAfterGraphicsInit(false, 0, 0);
        Check(!invalid.writeDesired && !invalid.keepEngineValue,
              "refresh: an invalid desired rate is never written back");
    }
    Check(kRefreshPollMs == 1000 && kMinValidRefreshRate == 1 && kMaxValidRefreshRate == 1000,
          "refresh: poll interval and range constants are pinned");
}

void TestLauncherScale() {
    {
        const LauncherScaleResult r =
            ComputeLauncherScale(96, 100, kLauncherMaxScaleDefault, 1000, 600, 3840, 2096);
        Check(r.scale == 1.0f && r.physicalWidth == 1000 && r.physicalHeight == 600 &&
                  !r.apply && !r.maxClamped && !r.fitClamped,
              "launcher scale: 96 dpi percent 100 leaves the 1000x600 launcher vanilla");
    }
    {
        const LauncherScaleResult r =
            ComputeLauncherScale(192, 100, kLauncherMaxScaleDefault, 1000, 600, 3840, 2096);
        Check(r.scale == 2.0f && r.raw == 2.0f && r.physicalWidth == 2000 &&
                  r.physicalHeight == 1200 && r.apply && !r.maxClamped && !r.fitClamped,
              "launcher scale: 192 dpi scales the launcher to 2000x1200 at 2.0");
    }
    {
        const LauncherScaleResult r =
            ComputeLauncherScale(120, 100, kLauncherMaxScaleDefault, 1000, 600, 3840, 2096);
        Check(r.scale == 1.25f && r.physicalWidth == 1250 && r.physicalHeight == 750 && r.apply,
              "launcher scale: 120 dpi gives 1250x750 at 1.25");
    }
    {
        const LauncherScaleResult r =
            ComputeLauncherScale(144, 100, kLauncherMaxScaleDefault, 1000, 600, 3840, 2096);
        Check(r.scale == 1.5f && r.physicalWidth == 1500 && r.physicalHeight == 900 && r.apply,
              "launcher scale: 144 dpi gives 1500x900 at 1.5");
    }
    {
        const LauncherScaleResult r =
            ComputeLauncherScale(192, 150, kLauncherMaxScaleDefault, 1000, 600, 3840, 2096);
        Check(r.scale == 3.0f && r.physicalWidth == 3000 && r.physicalHeight == 1800 &&
                  r.apply && !r.maxClamped,
              "launcher scale: 192 dpi with percent 150 reaches the 3.0 maximum");
    }
    {
        const LauncherScaleResult r =
            ComputeLauncherScale(192, 125, kLauncherMaxScaleDefault, 1000, 600, 3840, 2096);
        Check(r.raw == 2.5f && r.scale == 2.5f && r.percent == 125 &&
                  r.physicalWidth == 2500 && r.physicalHeight == 1500 && r.apply &&
                  !r.maxClamped && !r.fitClamped,
              "launcher scale: 192 dpi with dpi_scale_percent 125 gives 2.5 (2500x1500)");
    }
    {
        const LauncherScaleResult low =
            ComputeLauncherScale(192, 25, kLauncherMaxScaleDefault, 1000, 600, 3840, 2096);
        const LauncherScaleResult high =
            ComputeLauncherScale(96, 400, kLauncherMaxScaleDefault, 1000, 600, 3840, 2096);
        Check(low.raw == 0.5f && low.scale == 1.0f && !low.apply &&
                  high.raw == 4.0f && high.scale == 3.0f && high.maxClamped &&
                  high.physicalWidth == 3000 && high.physicalHeight == 1800,
              "launcher scale: percent 25 stays at 1.0 and percent 400 clamps to 3.0");
    }
    {
        const LauncherScaleResult r =
            ComputeLauncherScale(240, 200, kLauncherMaxScaleDefault, 1000, 600, 3840, 2096);
        Check(r.scale == 3.0f && r.maxClamped && r.physicalWidth == 3000 &&
                  r.physicalHeight == 1800 && r.apply,
              "launcher scale: a raw factor above the maximum clamps to 3.0");
    }
    {
        const LauncherScaleResult r =
            ComputeLauncherScale(192, 100, 2.0f, 1000, 600, 3840, 2096);
        Check(r.scale == 2.0f && !r.maxClamped && r.physicalWidth == 2000,
              "launcher scale: the GraphicsSettings gui_scale_max bounds the scale");
    }
    {
        const LauncherScaleResult r =
            ComputeLauncherScale(192, 100, kLauncherMaxScaleDefault, 1000, 600, 1920, 1040);
        Check(r.fitClamped && r.scale == 1.733f && r.physicalWidth == 1733 &&
                  r.physicalHeight == 1040 && r.apply,
              "launcher scale: a work area smaller than 2000x1200 caps the scale to fit");
    }
    {
        const LauncherScaleResult r =
            ComputeLauncherScale(192, 100, kLauncherMaxScaleDefault, 1000, 600, 1366, 728);
        Check(r.fitClamped && r.scale == 1.213f && r.physicalWidth == 1213 &&
                  r.physicalHeight == 728 && r.apply,
              "launcher scale: a 1366x728 work area caps the launcher to 1213x728");
    }
    {
        const LauncherScaleResult r =
            ComputeLauncherScale(192, 100, kLauncherMaxScaleDefault, 1000, 600, 800, 500);
        Check(r.scale == 1.0f && r.physicalWidth == 1000 && r.physicalHeight == 600 &&
                  !r.apply && r.fitClamped,
              "launcher scale: a work area below 1000x600 leaves the launcher vanilla");
    }
    {
        const LauncherScaleResult r =
            ComputeLauncherScale(192, 25, kLauncherMaxScaleDefault, 1000, 600, 3840, 2096);
        Check(r.scale == 1.0f && !r.apply && r.physicalWidth == 1000 && r.physicalHeight == 600,
              "launcher scale: a low percent never shrinks the launcher below 1.0");
    }
    {
        const LauncherScaleResult r =
            ComputeLauncherScale(0, 100, kLauncherMaxScaleDefault, 1000, 600, 3840, 2096);
        Check(r.dpi == 96 && r.scale == 1.0f && !r.apply,
              "launcher scale: an invalid DPI normalizes to 96 and stays vanilla");
    }
    {
        const LauncherScaleResult r =
            ComputeLauncherScale(192, 0, kLauncherMaxScaleDefault, 1000, 600, 3840, 2096);
        Check(r.percent == 100 && r.scale == 2.0f && r.apply,
              "launcher scale: a non-positive percent falls back to 100");
    }
    {
        const LauncherScaleResult r =
            ComputeLauncherScale(192, 100, 0.5f, 1000, 600, 3840, 2096);
        Check(r.scale == 1.0f && !r.apply,
              "launcher scale: an invalid max scale is treated as 1.0 (vanilla)");
    }
    {
        const LauncherScaleResult r =
            ComputeLauncherScale(192, 100, kLauncherMaxScaleDefault, 0, 0, 0, 0);
        Check(r.logicalWidth == 1000 && r.logicalHeight == 600 && r.scale == 2.0f &&
                  r.physicalWidth == 2000 && r.physicalHeight == 1200 && r.apply,
              "launcher scale: missing logical/work sizes use 1000x600 and skip the fit cap");
    }
}

void TestAutoScaleDecision() {
    Check(IsAutoScaleActive(true, true),
          "auto_scale: high_dpi=on and auto_scale=on is the active combination");
    Check(!IsAutoScaleActive(false, true),
          "auto_scale: high_dpi=off leaves auto_scale inactive over vanilla scale");
    Check(!IsAutoScaleActive(true, false),
          "auto_scale: auto_scale=off leaves the user scale untouched with high_dpi=on");
    Check(!IsAutoScaleActive(false, false),
          "auto_scale: both off is inactive");
    Check(DisplayScaleFactor(96) == 1.0f && DisplayScaleFactor(120) == 1.25f &&
              DisplayScaleFactor(144) == 1.5f && DisplayScaleFactor(192) == 2.0f &&
              DisplayScaleFactor(240) == 2.5f,
          "auto_scale: the monitor OS scaling factor is DPI/96");
    Check(DisplayScaleFactor(0) == 1.0f && DisplayScaleFactor(-144) == 1.0f &&
              DisplayScaleFactor(10000) == 1.0f,
          "auto_scale: an invalid DPI normalizes to 96 and factor 1.0");
    {
        // The same window size on the two host monitors: 2560x1080 at the
        // primary's 192 DPI (200%) is capped to 1.5 by the 1024x720 floor; at
        // the secondary's 96 DPI (100%) the pure monitor factor is 1.0.
        const GuiScaleResult primary =
            ComputeGuiScale(1.0f, 192, 100, 1.0f, 3.0f, 1024, 720, 2560, 1080);
        const GuiScaleResult secondary =
            ComputeGuiScale(1.0f, 96, 100, 1.0f, 3.0f, 1024, 720, 2560, 1080);
        Check(primary.scale == 1.5f && primary.capApplied &&
                  secondary.scale == 1.0f && !secondary.capApplied,
              "auto_scale: monitor scaling derives 1.5 (floor-capped) at 192 DPI and 1.0 at "
              "96 DPI for the same window");
    }
    {
        // Move to the 3440x1385 secondary at 96 DPI: 1.0. Move back to the
        // primary at 192 DPI at 3440x1385: 2.0 is capped to ~1.923 by the
        // 1024x720 logical floor.
        const GuiScaleResult secondary =
            ComputeGuiScale(1.0f, 96, 100, 1.0f, 3.0f, 1024, 720, 3440, 1385);
        const GuiScaleResult back =
            ComputeGuiScale(1.0f, 192, 100, 1.0f, 3.0f, 1024, 720, 3440, 1385);
        Check(secondary.scale == 1.0f && back.capApplied && back.scale >= 1.923f &&
                  back.scale <= 1.924f,
              "auto_scale: moving back applies the primary monitor's 200% scaling with the "
              "floor cap");
    }
    {
        // user and dpi_scale_percent still compose with the monitor factor.
        const GuiScaleResult user =
            ComputeGuiScale(1.25f, 144, 100, 1.0f, 3.0f, 1024, 720, 3840, 2160);
        const GuiScaleResult percent =
            ComputeGuiScale(1.0f, 144, 150, 1.0f, 3.0f, 1024, 720, 3840, 2160);
        Check(user.scale == 1.875f && percent.scale == 2.25f,
              "auto_scale: the user slider and dpi_scale_percent multiply the monitor factor");
    }
    {
        // Worked example: 192 DPI (200%) with dpi_scale_percent 125 gives
        // 1.0 * 2.0 * 1.25 = 2.5.
        const GuiScaleResult example =
            ComputeGuiScale(1.0f, 192, 125, 1.0f, 3.0f, 1024, 720, 3840, 2160);
        Check(example.raw == 2.5f && example.scale == 2.5f && example.percent == 125 &&
                  !example.capApplied && !example.maxClamped,
              "auto_scale: 192 dpi with dpi_scale_percent 125 gives 2.5");
        // The manual percent multiplies the OS factor on every monitor: the
        // same 125% window is 1.25 at 96 DPI and 2.5 at 192 DPI (monitor move).
        const GuiScaleResult at96 =
            ComputeGuiScale(1.0f, 96, 125, 1.0f, 3.0f, 1024, 720, 3840, 2160);
        const GuiScaleResult at192 =
            ComputeGuiScale(1.0f, 192, 125, 1.0f, 3.0f, 1024, 720, 3840, 2160);
        Check(at96.scale == 1.25f && at192.scale == 2.5f && !at192.capApplied,
              "auto_scale: dpi_scale_percent multiplies each monitor's factor across a move");
        // Boundaries 25..400 and composition with the user slider.
        const GuiScaleResult low =
            ComputeGuiScale(1.0f, 192, 25, 1.0f, 3.0f, 1024, 720, 3840, 2160);
        const GuiScaleResult high =
            ComputeGuiScale(1.0f, 96, 400, 1.0f, 3.0f, 1024, 720, 3840, 2160);
        const GuiScaleResult combined =
            ComputeGuiScale(1.2f, 192, 125, 1.0f, 3.0f, 1024, 720, 3840, 2160);
        Check(low.raw == 0.5f && low.scale == 1.0f && low.minClamped &&
                  high.raw == 4.0f && high.scale == 3.0f && high.maxClamped &&
                  combined.raw == 3.0f && combined.scale == 3.0f,
              "auto_scale: the percent bounds 25 and 400 clamp and compose with the user "
              "slider");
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
        const GuiScaleResult r =
            ComputeGuiScale(1.0f, 144, 100, 1.0f, 3.0f, 1024, 720, 3440, 1080);
        Check(r.scale == 1.5f && !r.capApplied && r.renderWidth == 3440 &&
                  r.renderHeight == 1080,
              "scale: a monitor move to 144 dpi at 3440x1080 gives 1.5 without the floor cap");
    }
    {
        const GuiScaleResult r =
            ComputeGuiScale(1.0f, 192, 100, 1.0f, 3.0f, 1024, 720, 2560, 1080);
        Check(r.scale == 1.5f && r.capApplied && !r.capHeldAtMin && r.logicalCap == 1.5f,
              "scale: a monitor move to 192 dpi at 2560x1080 is capped to 1.5 by the floor");
    }
    {
        const GuiScaleResult r =
            ComputeGuiScale(1.25f, 144, 100, 1.0f, 3.0f, 1024, 720, 2560, 1440);
        Check(r.scale == 1.875f && !r.capApplied,
              "scale: 144 dpi with user 1.25 at 2560x1440 gives 1.875");
    }
    {
        const GuiScaleResult r =
            ComputeGuiScale(1.0f, 192, 100, 1.0f, 3.0f, 1024, 720, 3440, 1440);
        Check(r.scale == 2.0f && !r.capApplied && r.logicalCap == 2.0f,
              "scale: 192 dpi at 3440x1440 fits the 2.0 scale under the floor cap");
    }
    {
        const GuiScaleResult r =
            ComputeGuiScale(1.0f, 96, 100, 1.0f, 3.0f, 1024, 720, 2560, 1440);
        Check(r.scale == 1.0f && !r.capApplied,
              "scale: a move back to 96 dpi recomputes the 1.0 identity");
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

struct FakeActualState {
    bool processOk = true;
    int processAwareness = 2;
    bool contextOk = true;
    int contextAwareness = 2;
    bool contextV2 = true;
    bool isAware = true;
};

FakeActualState g_fakeActual;

long FakeGetProcessDpiAwareness(void*, int* awareness) {
    if (!g_fakeActual.processOk) return 0x80004005L;
    if (awareness != nullptr) *awareness = g_fakeActual.processAwareness;
    return 0;
}
void* FakeGetThreadDpiContext() { return reinterpret_cast<void*>(static_cast<std::intptr_t>(0x1234)); }
int FakeGetAwarenessFromContext(void*) {
    return g_fakeActual.contextOk ? g_fakeActual.contextAwareness : -1;
}
int FakeAreDpiContextsEqual(void*, void* reference) {
    const auto expected = reinterpret_cast<std::intptr_t>(reference);
    return (g_fakeActual.contextV2 && expected == kDpiAwarenessContextPerMonitorV2) ? 1 : 0;
}
bool FakeIsProcessDpiAwareLegacy() { return g_fakeActual.isAware; }

DpiAwarenessQueryApi MakeFakeQueryApi() {
    g_fakeActual = FakeActualState{};
    DpiAwarenessQueryApi api;
    api.getProcessDpiAwareness = &FakeGetProcessDpiAwareness;
    api.getThreadDpiAwarenessContext = &FakeGetThreadDpiContext;
    api.getAwarenessFromDpiAwarenessContext = &FakeGetAwarenessFromContext;
    api.areDpiAwarenessContextsEqual = &FakeAreDpiContextsEqual;
    api.isProcessDpiAware = &FakeIsProcessDpiAwareLegacy;
    return api;
}

DpiActualAwareness MakeActual(bool processOk, int processAwareness, bool contextOk,
                              int contextAwareness, bool contextV2) {
    DpiActualAwareness actual;
    actual.processQueryOk = processOk;
    actual.processAwareness = processAwareness;
    actual.contextQueried = contextOk;
    actual.contextAwareness = contextAwareness;
    actual.contextPerMonitorV2 = contextV2;
    actual.isProcessDpiAwareQueried = true;
    actual.isProcessDpiAware = processAwareness >= 1;
    actual.queried = processOk || contextOk;
    if (processOk) {
        actual.aware = processAwareness >= 1;
    } else if (contextOk) {
        actual.aware = contextAwareness >= 1;
    }
    return actual;
}

DpiAwarenessResult MakeAttempt(DpiAwarenessOutcome outcome) {
    DpiAwarenessResult attempt;
    attempt.outcome = outcome;
    attempt.triedContext = true;
    attempt.triedMonitor = outcome == DpiAwarenessOutcome::PerMonitor ||
                           outcome == DpiAwarenessOutcome::System ||
                           outcome == DpiAwarenessOutcome::Failed;
    attempt.triedSystem = outcome == DpiAwarenessOutcome::System ||
                          outcome == DpiAwarenessOutcome::Failed;
    attempt.contextError = 5;
    attempt.monitorResult = 0x80070005L;
    attempt.systemError = 5;
    return attempt;
}

void TestDpiVerification() {
    {
        DpiAwarenessQueryApi api = MakeFakeQueryApi();
        const DpiActualAwareness actual = QueryActualDpiAwareness(api);
        Check(actual.queried && actual.aware && actual.processQueryOk &&
                  actual.processAwareness == 2 && actual.contextQueried &&
                  actual.contextAwareness == 2 && actual.contextPerMonitorV2 &&
                  actual.isProcessDpiAwareQueried && actual.isProcessDpiAware,
              "verify: actual query reads process, thread context and the legacy check");
    }
    {
        DpiAwarenessQueryApi api = MakeFakeQueryApi();
        g_fakeActual.processOk = false;
        const DpiActualAwareness actual = QueryActualDpiAwareness(api);
        Check(actual.queried && actual.aware && !actual.processQueryOk &&
                  actual.contextQueried && actual.contextPerMonitorV2,
              "verify: the thread context query verifies when the process query fails");
    }
    {
        DpiAwarenessQueryApi api = MakeFakeQueryApi();
        g_fakeActual.processAwareness = 0;
        g_fakeActual.contextAwareness = 0;
        g_fakeActual.contextV2 = false;
        g_fakeActual.isAware = true;
        const DpiActualAwareness actual = QueryActualDpiAwareness(api);
        Check(actual.queried && !actual.aware && actual.processAwareness == 0 &&
                  actual.isProcessDpiAware,
              "verify: the real query wins over a legacy IsProcessDPIAware true");
    }
    {
        DpiAwarenessQueryApi api{};
        api.isProcessDpiAware = &FakeIsProcessDpiAwareLegacy;
        g_fakeActual = FakeActualState{};
        const DpiActualAwareness actual = QueryActualDpiAwareness(api);
        Check(!actual.queried && !actual.aware && actual.isProcessDpiAwareQueried &&
                  actual.isProcessDpiAware,
              "verify: the legacy check alone never counts as verification");
    }

    {
        const DpiActualAwareness pmv2 = MakeActual(true, 2, true, 2, true);
        Check(DecideDpiAwarenessOutcome(
                  MakeAttempt(DpiAwarenessOutcome::PerMonitorV2), pmv2, false) ==
                  DpiAwarenessDecision::PerMonitorV2Verified,
              "decide: PMv2 applied and verified by process and v2 context is verified");
    }
    {
        const DpiActualAwareness aware = MakeActual(true, 2, true, 2, false);
        const DpiActualAwareness system = MakeActual(true, 1, true, 1, false);
        Check(DecideDpiAwarenessOutcome(
                  MakeAttempt(DpiAwarenessOutcome::PerMonitorV2), aware, false) ==
                      DpiAwarenessDecision::VerifiedAware &&
                  DecideDpiAwarenessOutcome(
                      MakeAttempt(DpiAwarenessOutcome::System), system, false) ==
                      DpiAwarenessDecision::VerifiedAware,
              "decide: aware after a call without v2 confirmation is verified general awareness");
    }
    {
        const DpiActualAwareness unqueried = MakeActual(false, -1, false, -1, false);
        Check(!unqueried.queried &&
                  DecideDpiAwarenessOutcome(
                      MakeAttempt(DpiAwarenessOutcome::PerMonitorV2), unqueried, false) ==
                      DpiAwarenessDecision::AppliedUnverified &&
                  DecideDpiAwarenessOutcome(
                      MakeAttempt(DpiAwarenessOutcome::Failed), unqueried, false) ==
                      DpiAwarenessDecision::Failed,
              "decide: a success without an actual query is applied-but-unverified");
    }
    {
        const DpiActualAwareness unaware = MakeActual(true, 0, true, 0, false);
        Check(DecideDpiAwarenessOutcome(
                  MakeAttempt(DpiAwarenessOutcome::System), unaware, true) ==
                      DpiAwarenessDecision::BlockedByCompatLayer &&
                  DecideDpiAwarenessOutcome(
                      MakeAttempt(DpiAwarenessOutcome::System), unaware, false) ==
                      DpiAwarenessDecision::BlockedUnaware &&
                  DecideDpiAwarenessOutcome(
                      MakeAttempt(DpiAwarenessOutcome::Failed), unaware, false) ==
                      DpiAwarenessDecision::BlockedUnaware,
              "decide: a process still unaware is blocked, naming the compat layer when found");
    }
    {
        const DpiActualAwareness aware = MakeActual(true, 2, true, 2, true);
        Check(DecideDpiAwarenessOutcome(
                  MakeAttempt(DpiAwarenessOutcome::AlreadyAware), aware, false) ==
                      DpiAwarenessDecision::AlreadyAware &&
                  DecideDpiAwarenessOutcome(
                      MakeAttempt(DpiAwarenessOutcome::AlreadyAware), aware, true) ==
                      DpiAwarenessDecision::AlreadyAware,
              "decide: an already-aware process reports already aware");
    }
    {
        const DpiActualAwareness unaware = MakeActual(true, 0, true, 0, false);
        Check(DecideDpiAwarenessOutcome(
                  MakeAttempt(DpiAwarenessOutcome::AlreadyAware), unaware, true) ==
                      DpiAwarenessDecision::BlockedByCompatLayer &&
                  DecideDpiAwarenessOutcome(
                      MakeAttempt(DpiAwarenessOutcome::AlreadyAware), unaware, false) ==
                      DpiAwarenessDecision::BlockedUnaware,
              "decide: an already-aware claim overrides nothing when the actual query is unaware");
    }

    Check(CompatFlagsDisableHighDpi("~ DPIUNAWARE") &&
              CompatFlagsDisableHighDpi("~ dpiunaware") &&
              CompatFlagsDisableHighDpi("~ DPI UNAWARE") &&
              CompatFlagsDisableHighDpi("~ GDIDPISCALING DPIUNAWARE") &&
              CompatFlagsDisableHighDpi("DPIUNAWAREGDISCALED"),
          "compat: every DPIUNAWARE flag spelling is detected");
    Check(!CompatFlagsDisableHighDpi("~ HIGHDPIAWARE") &&
              !CompatFlagsDisableHighDpi("HIGHDPIAWARE ") &&
              !CompatFlagsDisableHighDpi("RUNASADMIN") && !CompatFlagsDisableHighDpi("") &&
              !CompatFlagsDisableHighDpi("~ WIN8RTM"),
          "compat: HIGHDPIAWARE and unrelated flags are not a blocking override");
    {
        const CompatLayerEntry entries[] = {
            {"C:\\Games\\Other.exe", "~ DPIUNAWARE"},
            {"c:/games/ck2/common/ck2/ck2game.exe", "~ DPIUNAWARE"},
            {"C:\\Games\\CK2\\common\\CK2\\CK2GAME.EXE",
             "HIGHDPIAWARE"},
        };
        const CompatLayerMatch match = FindDpiCompatOverride(
            "C:\\Games\\CK2\\common\\CK2\\CK2game.exe", entries, 3);
        Check(match.found && match.imagePath.find("games") != std::string::npos &&
                  match.flags == "~ DPIUNAWARE",
              "compat: the override matches the full exe path case-insensitively with slash "
              "normalization");
        const CompatLayerMatch noMatch = FindDpiCompatOverride(
            "C:\\Games\\CK2\\common\\CK2\\CK2game.exe", entries, 1);
        Check(!noMatch.found, "compat: an override for another executable does not match");
        const CompatLayerEntry onlyHigh[] = {
            {"C:\\Games\\CK2\\common\\CK2\\CK2game.exe",
             "~ HIGHDPIAWARE"},
        };
        Check(!FindDpiCompatOverride(
                   "C:\\Games\\CK2\\common\\CK2\\CK2game.exe",
                   onlyHigh, 1)
                   .found,
              "compat: a HIGHDPIAWARE entry is not reported as a blocking override");
        Check(!FindDpiCompatOverride("C:\\Games\\Other\\CK2game.exe", nullptr, 0).found,
              "compat: an empty layer list never matches");
    }

    {
        DpiAwarenessLogInput input;
        input.attempt = MakeAttempt(DpiAwarenessOutcome::PerMonitorV2);
        input.actual = MakeActual(true, 2, true, 2, true);
        input.exeName = "CK2game.exe";
        const DpiAwarenessLog log = BuildDpiAwarenessLog(input);
        Check(log.level == kDpiLogInfo &&
                  log.decision == DpiAwarenessDecision::PerMonitorV2Verified &&
                  log.text.find("per-monitor v2 awareness ok via "
                                "SetProcessDpiAwarenessContext(PER_MONITOR_AWARE_V2) - verified") !=
                      std::string::npos &&
                  log.text.find("GetProcessDpiAwareness=2") != std::string::npos &&
                  log.text.find("thread_context=2 (per-monitor v2)") != std::string::npos,
              "log: PMv2 verified line states the verified actual awareness");
    }
    {
        DpiAwarenessLogInput input;
        input.attempt = MakeAttempt(DpiAwarenessOutcome::PerMonitorV2);
        input.actual = MakeActual(false, -1, false, -1, false);
        const DpiAwarenessLog log = BuildDpiAwarenessLog(input);
        Check(log.level == kDpiLogWarn &&
                  log.decision == DpiAwarenessDecision::AppliedUnverified &&
                  log.text.find("could not be queried") != std::string::npos &&
                  log.text.find("applied but unverified") != std::string::npos,
              "log: applied-but-unverified is a warning that does not claim success");
    }
    {
        DpiAwarenessLogInput input;
        input.attempt = MakeAttempt(DpiAwarenessOutcome::System);
        input.actual = MakeActual(true, 0, true, 0, false);
        input.compat.found = true;
        input.compat.imagePath =
            "C:\\Games\\CK2\\common\\CK2\\CK2game.exe";
        input.compat.flags = "~ DPIUNAWARE";
        input.compat.location =
            "HKCU\\Software\\Microsoft\\Windows NT\\CurrentVersion\\AppCompatFlags\\Layers";
        input.exeName = "CK2game.exe";
        const DpiAwarenessLog log = BuildDpiAwarenessLog(input);
        Check(log.level == kDpiLogWarn &&
                  log.decision == DpiAwarenessDecision::BlockedByCompatLayer &&
                  log.text.find("still DPI unaware") != std::string::npos &&
                  log.text.find("found DPI compatibility override \"~ DPIUNAWARE\"") !=
                      std::string::npos &&
                  log.text.find("AppCompatFlags\\Layers") != std::string::npos &&
                  log.text.find("Disable display scaling on high DPI settings") !=
                      std::string::npos &&
                  log.text.find("Properties -> Compatibility -> Change high DPI settings") !=
                      std::string::npos &&
                  log.text.find("high-DPI mode is inactive until then") != std::string::npos,
              "log: blocked by compat layer warns with the override and the fix");
    }
    {
        DpiAwarenessLogInput input;
        input.attempt = MakeAttempt(DpiAwarenessOutcome::System);
        input.actual = MakeActual(true, 0, true, 0, false);
        input.exeName = "CK2game.exe";
        const DpiAwarenessLog log = BuildDpiAwarenessLog(input);
        Check(log.level == kDpiLogWarn &&
                  log.decision == DpiAwarenessDecision::BlockedUnaware &&
                  log.text.find("no DPI compatibility override was found") !=
                      std::string::npos &&
                  log.text.find("Disable display scaling on high DPI settings") !=
                      std::string::npos &&
                  log.text.find("high-DPI mode is inactive until then") != std::string::npos,
              "log: an unaware process without a detected override warns with the generic fix");
    }
    {
        DpiAwarenessLogInput input;
        input.attempt = MakeAttempt(DpiAwarenessOutcome::AlreadyAware);
        input.actual = MakeActual(true, 2, true, 2, true);
        const DpiAwarenessLog log = BuildDpiAwarenessLog(input);
        Check(log.level == kDpiLogInfo &&
                  log.decision == DpiAwarenessDecision::AlreadyAware &&
                  log.text.find("dpi: process is already DPI aware") != std::string::npos &&
                  log.text.find("awareness ok") == std::string::npos,
              "log: already-aware keeps the existing line shape with actual details");
    }
    {
        DpiAwarenessLogInput input;
        input.attempt = MakeAttempt(DpiAwarenessOutcome::PerMonitorV2);
        input.actual = MakeActual(true, 2, true, 2, false);
        const DpiAwarenessLog log = BuildDpiAwarenessLog(input);
        Check(log.level == kDpiLogInfo &&
                  log.decision == DpiAwarenessDecision::VerifiedAware &&
                  log.text.find("SetProcessDpiAwarenessContext(PER_MONITOR_AWARE_V2) reported "
                                "success") != std::string::npos &&
                  log.text.find("not confirmed as per-monitor v2") != std::string::npos &&
                  log.text.find("no awareness call succeeded") == std::string::npos &&
                  log.text.find("failed win32") == std::string::npos &&
                  log.text.find("GetProcessDpiAwareness=2") != std::string::npos,
              "log: a successful PMv2 call without v2 context confirmation is reported "
              "truthfully as verified awareness");
    }
    {
        DpiAwarenessLogInput input;
        input.attempt = MakeAttempt(DpiAwarenessOutcome::System);
        input.actual = MakeActual(true, 1, true, 1, false);
        const DpiAwarenessLog log = BuildDpiAwarenessLog(input);
        Check(log.level == kDpiLogInfo &&
                  log.decision == DpiAwarenessDecision::VerifiedAware &&
                  log.text.find("system awareness ok via SetProcessDPIAware - verified") !=
                      std::string::npos &&
                  log.text.find("(actual: GetProcessDpiAwareness=1") != std::string::npos,
              "log: the system fallback verified line reports the verified actual awareness");
    }
    {
        DpiAwarenessLogInput input;
        input.attempt = MakeAttempt(DpiAwarenessOutcome::Failed);
        input.actual = MakeActual(true, 0, true, 0, false);
        const DpiAwarenessLog log = BuildDpiAwarenessLog(input);
        Check(log.level == kDpiLogWarn &&
                  log.decision == DpiAwarenessDecision::BlockedUnaware &&
                  log.text.find("no awareness call succeeded") != std::string::npos &&
                  log.text.find("high-DPI mode is inactive until then") != std::string::npos,
              "log: blocked outcome from failed calls reports the actual unaware state");
    }
    {
        DpiAwarenessLogInput input;
        input.attempt = MakeAttempt(DpiAwarenessOutcome::Failed);
        input.actual = MakeActual(false, -1, false, -1, false);
        const DpiAwarenessLog log = BuildDpiAwarenessLog(input);
        Check(log.level == kDpiLogWarn && log.decision == DpiAwarenessDecision::Failed &&
                  log.text.find("no awareness call succeeded") != std::string::npos &&
                  log.text.find("continuing without a change") != std::string::npos,
              "log: unverified failed calls keep the failure warning");
    }
}

void TestResizeClamp() {
    {
        const Size size = ClampRenderSize(1280, 720);
        Check(size.width == 1280 && size.height == 720,
              "clamp: a size above the floor passes through");
    }
    {
        const Size size = ClampRenderSize(800, 600);
        Check(size.width == 1024 && size.height == 720,
              "clamp: a size below 1024x720 clamps up to the floor");
    }
    {
        const Size size = ClampRenderSize(1920, 500);
        Check(size.width == 1920 && size.height == 720,
              "clamp: width and height clamp independently");
    }
    {
        const Size size = ClampRenderSize(0, 720);
        Check(size.width == 0 && size.height == 0,
              "clamp: a zero client extent (minimized) has no target");
    }
    {
        const Size size = ClampRenderSize(-10, -20);
        Check(size.width == 0 && size.height == 0,
              "clamp: negative client extents have no target");
    }
    {
        const Size size = ClampRenderSize(640, 480, 0, 0);
        Check(size.width == 640 && size.height == 480,
              "clamp: a zero floor leaves the size unchanged");
    }
}

void TestResizeCoordinator() {
    {
        ResizeCoordinator coordinator;
        Check(!coordinator.Ready(), "coordinator: an empty coordinator has no ready target");
        Check(!coordinator.Observe(0, 0),
              "coordinator: a zero sample before seeding is ignored");
        Check(!coordinator.seeded && !coordinator.Ready(),
              "coordinator: a zero sample does not seed the coordinator");
        Check(coordinator.Observe(1280, 720),
              "coordinator: the first non-zero sample seeds the coordinator");
        Check(coordinator.seeded && coordinator.targetWidth == 1280 &&
                  coordinator.targetHeight == 720 && !coordinator.Ready(),
              "coordinator: the seed sample needs a second stable sample");
        Check(coordinator.Observe(1280, 720) && coordinator.Ready(),
              "coordinator: a repeated sample makes the target ready");
        coordinator.MarkApplied(1280, 720);
        Check(!coordinator.Ready(),
              "coordinator: the applied target is not offered again");
    }
    {
        ResizeCoordinator coordinator;
        coordinator.Observe(1280, 720);
        coordinator.Observe(1280, 720);
        Check(coordinator.Ready(), "coordinator: a stable target is ready");
        coordinator.Observe(1600, 900);
        Check(!coordinator.Ready() && coordinator.stableSamples == 1 &&
                  coordinator.targetWidth == 1600 && coordinator.targetHeight == 900,
              "coordinator: a new size restarts the stability count");
        Check(coordinator.Observe(1600, 900) && coordinator.Ready(),
              "coordinator: the new size is ready after the second sample");
        Check(!coordinator.Observe(0, 900) && coordinator.targetWidth == 1600 &&
                  coordinator.targetHeight == 900,
              "coordinator: a zero width sample is ignored and keeps the target");
        Check(coordinator.targetWidth == 1600 && coordinator.targetHeight == 900,
              "coordinator: an ignored sample leaves the target unchanged");
    }
    {
        ResizeCoordinator coordinator;
        coordinator.Observe(800, 600);
        coordinator.Observe(800, 600);
        Check(coordinator.targetWidth == 1024 && coordinator.targetHeight == 720 &&
                  coordinator.Ready(),
              "coordinator: a below-floor target clamps to 1024x720");
        coordinator.Observe(900, 650);
        Check(coordinator.Ready() && coordinator.targetWidth == 1024 &&
                  coordinator.targetHeight == 720,
              "coordinator: client changes inside the clamped floor keep the same target");
        coordinator.MarkApplied(1024, 720);
        Check(!coordinator.Ready(),
              "coordinator: the clamped target is not offered again");
        coordinator.Observe(1280, 720);
        coordinator.Observe(1280, 720);
        Check(coordinator.Ready(),
              "coordinator: leaving the clamped floor produces a new ready target");
    }
    {
        ResizeCoordinator coordinator;
        coordinator.Observe(1280, 720);
        coordinator.Observe(1280, 720);
        coordinator.MarkFailed(1280, 720);
        Check(!coordinator.Ready(), "coordinator: a failed target is not retried");
        coordinator.Observe(1280, 720);
        Check(!coordinator.Ready(), "coordinator: stable samples do not retry a failed target");
        coordinator.Observe(1600, 900);
        coordinator.Observe(1600, 900);
        Check(coordinator.Ready() && !coordinator.hasFailed,
              "coordinator: a different size clears the failure mark and is ready");
        coordinator.MarkApplied(1600, 900);
        coordinator.Observe(1280, 720);
        coordinator.Observe(1280, 720);
        Check(coordinator.Ready() && coordinator.targetWidth == 1280,
              "coordinator: a size change back to an old size is a new target");
    }
    {
        ResizeCoordinator coordinator;
        coordinator.Observe(1280, 720);
        coordinator.Observe(1280, 720);
        coordinator.MarkApplied(1280, 720);
        coordinator.MarkFailed(1920, 1080);
        coordinator.Reset();
        Check(!coordinator.seeded && !coordinator.hasApplied && !coordinator.hasFailed &&
                  coordinator.targetWidth == 0 && coordinator.stableSamples == 0,
              "coordinator: reset clears the observed, applied and failed state");
        coordinator.Observe(1280, 720);
        Check(!coordinator.Ready(),
              "coordinator: the first sample after reset only seeds again");
    }
}

void TestResizeCoordinatorDpi() {
    ResizeCoordinator coordinator;
    coordinator.Observe(2560, 1080, kMinRenderWidth, kMinRenderHeight, 96);
    coordinator.Observe(2560, 1080, kMinRenderWidth, kMinRenderHeight, 96);
    Check(coordinator.Ready() && coordinator.targetDpi == 96,
          "dpi coordinator: a seeded dpi target settles like a size target");
    coordinator.MarkApplied(2560, 1080, 96);
    Check(!coordinator.Ready(),
          "dpi coordinator: an applied size+dpi target is not offered again");
    Check(coordinator.Observe(2560, 1080, kMinRenderWidth, kMinRenderHeight, 144) &&
              !coordinator.Ready() && coordinator.targetDpi == 144 &&
              coordinator.stableSamples == 1,
          "dpi coordinator: a dpi change at the same size restarts the stability count");
    Check(coordinator.Observe(2560, 1080, kMinRenderWidth, kMinRenderHeight, 144) &&
              coordinator.Ready(),
          "dpi coordinator: the same size at the new dpi becomes ready");
    coordinator.MarkApplied(2560, 1080, 144);
    Check(!coordinator.Ready(), "dpi coordinator: the new dpi target is marked applied");
    coordinator.Observe(2560, 1080, kMinRenderWidth, kMinRenderHeight, 96);
    coordinator.Observe(2560, 1080, kMinRenderWidth, kMinRenderHeight, 96);
    Check(coordinator.Ready() && coordinator.targetDpi == 96,
          "dpi coordinator: moving back to 96 dpi is a new target");
    coordinator.MarkApplied(2560, 1080, 96);
    Check(!coordinator.Ready(), "dpi coordinator: the restored dpi target is applied");
    Check(!coordinator.Revalidate(true, 2560, 1080, kMinRenderWidth, kMinRenderHeight, 192) &&
              coordinator.targetDpi == 192 && coordinator.stableSamples == 1 &&
              !coordinator.Ready(),
          "dpi coordinator: a dpi change at apply time restarts the target");
    coordinator.Observe(2560, 1080, kMinRenderWidth, kMinRenderHeight, 192);
    Check(coordinator.Ready() &&
              coordinator.Revalidate(true, 2560, 1080, kMinRenderWidth, kMinRenderHeight, 192),
          "dpi coordinator: the settled dpi validates at apply time");
    coordinator.MarkFailed(2560, 1080, 192);
    Check(!coordinator.Ready(), "dpi coordinator: a failed size+dpi target is not retried");
    coordinator.Observe(2560, 1080, kMinRenderWidth, kMinRenderHeight, 96);
    coordinator.Observe(2560, 1080, kMinRenderWidth, kMinRenderHeight, 96);
    Check(!coordinator.hasFailed && coordinator.targetDpi == 96 &&
              !coordinator.Ready() && coordinator.stableSamples == 2,
          "dpi coordinator: a dpi change away from the failed target clears the failure and "
          "settles on the restored dpi");
}

void TestResizeCoordinatorMonitor() {
    Check(IsMonitorChange("\\\\.\\DISPLAY1", "\\\\.\\DISPLAY2") &&
              !IsMonitorChange("\\\\.\\DISPLAY1", "\\\\.\\DISPLAY1") &&
              !IsMonitorChange("", "\\\\.\\DISPLAY2") &&
              !IsMonitorChange("\\\\.\\DISPLAY1", "") &&
              !IsMonitorChange("", ""),
          "monitor: a change needs two known, different monitor identities");
    {
        ResizeCoordinator coordinator;
        coordinator.Observe(2560, 1080, kMinRenderWidth, kMinRenderHeight, 192, "\\\\.\\DISPLAY1");
        coordinator.Observe(2560, 1080, kMinRenderWidth, kMinRenderHeight, 192, "\\\\.\\DISPLAY1");
        Check(coordinator.Ready() && coordinator.targetMonitor == "\\\\.\\DISPLAY1",
              "monitor coordinator: a seeded monitor target settles like a size target");
        coordinator.MarkApplied(2560, 1080, 192);
        Check(coordinator.appliedMonitor == "\\\\.\\DISPLAY1",
              "monitor coordinator: MarkApplied records the settle monitor");
        Check(!coordinator.Ready(),
              "monitor coordinator: an applied monitor target is not offered again");
        coordinator.Observe(2560, 1080, kMinRenderWidth, kMinRenderHeight, 192, "\\\\.\\DISPLAY1");
        Check(!coordinator.Ready(),
              "monitor coordinator: same monitor, size and dpi stays a no-op");
    }
    {
        ResizeCoordinator coordinator;
        coordinator.Observe(2560, 1080, kMinRenderWidth, kMinRenderHeight, 96, "\\\\.\\DISPLAY2");
        coordinator.Observe(2560, 1080, kMinRenderWidth, kMinRenderHeight, 96, "\\\\.\\DISPLAY2");
        coordinator.MarkApplied(2560, 1080, 96, "\\\\.\\DISPLAY2");
        Check(coordinator.Observe(2560, 1080, kMinRenderWidth, kMinRenderHeight, 96,
                                  "\\\\.\\DISPLAY1") &&
                  !coordinator.Ready() && coordinator.stableSamples == 1 &&
                  coordinator.targetMonitor == "\\\\.\\DISPLAY1",
              "monitor coordinator: a move with unchanged size and dpi restarts the count");
        coordinator.Observe(2560, 1080, kMinRenderWidth, kMinRenderHeight, 96, "\\\\.\\DISPLAY1");
        Check(coordinator.Ready(),
              "monitor coordinator: the moved monitor becomes ready after the second sample");
        coordinator.MarkApplied(2560, 1080, 96);
        Check(!coordinator.Ready(),
              "monitor coordinator: the moved monitor target is marked applied");
        coordinator.Observe(2560, 1080, kMinRenderWidth, kMinRenderHeight, 96, "\\\\.\\DISPLAY2");
        coordinator.Observe(2560, 1080, kMinRenderWidth, kMinRenderHeight, 96, "\\\\.\\DISPLAY2");
        Check(coordinator.Ready() && coordinator.targetMonitor == "\\\\.\\DISPLAY2",
              "monitor coordinator: moving back is a new target");
        coordinator.MarkApplied(2560, 1080, 96);
        Check(!coordinator.Ready(),
              "monitor coordinator: repeatedly moving back is safe and does not re-offer");
    }
    {
        ResizeCoordinator coordinator;
        coordinator.Observe(2560, 1080, kMinRenderWidth, kMinRenderHeight, 192, "\\\\.\\DISPLAY1");
        coordinator.Observe(2560, 1080, kMinRenderWidth, kMinRenderHeight, 192, "\\\\.\\DISPLAY1");
        coordinator.MarkApplied(2560, 1080, 192);
        Check(coordinator.Observe(2560, 1080, kMinRenderWidth, kMinRenderHeight, 192, nullptr) &&
                  !coordinator.Ready() && coordinator.stableSamples == 3 &&
                  coordinator.targetMonitor == "\\\\.\\DISPLAY1",
              "monitor coordinator: an unknown monitor sample keeps the target and count");
    }
    {
        // Failure state is per monitor too: the failed target is not retried,
        // moving to another monitor clears the failure mark.
        ResizeCoordinator coordinator;
        coordinator.Observe(2560, 1080, kMinRenderWidth, kMinRenderHeight, 96, "\\\\.\\DISPLAY1");
        coordinator.Observe(2560, 1080, kMinRenderWidth, kMinRenderHeight, 96, "\\\\.\\DISPLAY1");
        coordinator.MarkFailed(2560, 1080, 96);
        Check(!coordinator.Ready() && coordinator.failedMonitor == "\\\\.\\DISPLAY1",
              "monitor coordinator: a failed target is not retried on the same monitor");
        coordinator.Observe(2560, 1080, kMinRenderWidth, kMinRenderHeight, 96, "\\\\.\\DISPLAY2");
        coordinator.Observe(2560, 1080, kMinRenderWidth, kMinRenderHeight, 96, "\\\\.\\DISPLAY2");
        Check(coordinator.Ready() && !coordinator.hasFailed,
              "monitor coordinator: a move to another monitor clears the failure and settles");
    }
    {
        // Revalidate catches a move between the pump sample and the apply.
        ResizeCoordinator coordinator;
        coordinator.Observe(2560, 1080, kMinRenderWidth, kMinRenderHeight, 96, "\\\\.\\DISPLAY1");
        coordinator.Observe(2560, 1080, kMinRenderWidth, kMinRenderHeight, 96, "\\\\.\\DISPLAY1");
        Check(!coordinator.Revalidate(true, 2560, 1080, kMinRenderWidth, kMinRenderHeight, 96,
                                      "\\\\.\\DISPLAY2") &&
                  coordinator.stableSamples == 1 &&
                  coordinator.targetMonitor == "\\\\.\\DISPLAY2" && !coordinator.Ready(),
              "monitor coordinator: a monitor move at apply time restarts the target");
        coordinator.Observe(2560, 1080, kMinRenderWidth, kMinRenderHeight, 96, "\\\\.\\DISPLAY2");
        Check(coordinator.Revalidate(true, 2560, 1080, kMinRenderWidth, kMinRenderHeight, 96,
                                     "\\\\.\\DISPLAY2") &&
                  coordinator.Ready(),
              "monitor coordinator: the settled moved monitor validates at apply time");
        Check(coordinator.Revalidate(true, 2560, 1080, kMinRenderWidth, kMinRenderHeight, 96,
                                     nullptr),
              "monitor coordinator: an unknown monitor at apply time does not block the "
              "settled target");
    }
}

void TestResizeLayout() {
    {
        const ResizeLayout layout = ComputeResizeLayout(1920, 1080, 1.0f);
        Check(layout.valid && layout.renderWidth == 1920 && layout.renderHeight == 1080 &&
                  layout.logicalWidth == 1920 && layout.logicalHeight == 1080 &&
                  layout.offsetX == 0.0f && layout.offsetY == 0.0f,
              "layout: scale 1 keeps logical equal to render with zero offsets");
    }
    {
        const ResizeLayout layout = ComputeResizeLayout(1920, 1080, 1.25f);
        Check(layout.valid && layout.logicalWidth == 1536 && layout.logicalHeight == 864 &&
                  layout.offsetX == 192.0f && layout.offsetY == -108.0f,
              "layout: scale 1.25 derives the logical size and both translation offsets");
    }
    {
        const ResizeLayout layout = ComputeResizeLayout(3840, 2160, 2.0f);
        Check(layout.valid && layout.logicalWidth == 1920 && layout.logicalHeight == 1080 &&
                  layout.offsetX == 960.0f && layout.offsetY == -540.0f,
              "layout: scale 2 on a 4K render size halves the logical size");
    }
    {
        const ResizeLayout layout = ComputeResizeLayout(1366, 768, 1.25f);
        Check(layout.valid && layout.logicalWidth == 1092 && layout.logicalHeight == 614 &&
                  layout.offsetX == 137.0f && layout.offsetY == -77.0f,
              "layout: truncation matches the engine's (int)(render/scale) division");
    }
    {
        const ResizeLayout layout = ComputeResizeLayout(1024, 720, 1.0f);
        Check(layout.valid && layout.logicalWidth == 1024 && layout.logicalHeight == 720 &&
                  layout.offsetX == 0.0f && layout.offsetY == 0.0f,
              "layout: the 1024x720 floor is a valid layout");
    }
    {
        const ResizeLayout zeroScale = ComputeResizeLayout(1920, 1080, 0.0f);
        const ResizeLayout negativeScale = ComputeResizeLayout(1920, 1080, -1.0f);
        const ResizeLayout nanScale = ComputeResizeLayout(1920, 1080, NAN);
        Check(!zeroScale.valid && !negativeScale.valid && !nanScale.valid,
              "layout: a zero, negative or non-finite scale is invalid");
    }
    {
        const ResizeLayout zeroWidth = ComputeResizeLayout(0, 1080, 1.0f);
        const ResizeLayout zeroHeight = ComputeResizeLayout(1920, 0, 1.0f);
        const ResizeLayout hugeScale = ComputeResizeLayout(1024, 720, 2000.0f);
        Check(!zeroWidth.valid && !zeroHeight.valid && !hugeScale.valid,
              "layout: a non-positive render size or a zero logical size is invalid");
    }
    {
        const ResizeLayout layout = ComputeResizeLayout(3440, 1080, 1.5f);
        Check(layout.valid && layout.logicalWidth == 2293 && layout.logicalHeight == 720 &&
                  layout.offsetX == 573.5f && layout.offsetY == -180.0f,
              "layout: scale 1.5 at the 32:10 aspect derives the exact logical/offsets");
    }
    {
        const ResizeLayout layout = ComputeResizeLayout(2560, 1440, 1.5f);
        Check(layout.valid && layout.logicalWidth == 1706 && layout.logicalHeight == 960 &&
                  layout.offsetX == 427.0f && layout.offsetY == -240.0f,
              "layout: scale 1.5 at 16:9 derives the exact logical/offsets");
    }
    {
        const ResizeLayout layout = ComputeResizeLayout(2880, 1620, 1.5f);
        Check(layout.valid && layout.logicalWidth == 1920 && layout.logicalHeight == 1080 &&
                  layout.offsetX == 480.0f && layout.offsetY == -270.0f,
              "layout: scale 1.5 at 2880x1620 gives a 1920x1080 logical layout");
    }
    {
        const GuiScaleResult scaled =
            ComputeGuiScale(1.0f, 192, 100, 1.0f, 3.0f, 1024, 720, 2560, 1080);
        const ResizeLayout layout = ComputeResizeLayout(2560, 1080, scaled.scale);
        Check(scaled.scale == 1.5f && layout.valid && layout.logicalWidth == 1706 &&
                  layout.logicalHeight == 720 && layout.logicalWidth >= 1024 &&
                  layout.logicalHeight >= 720,
              "layout: the DPI recomputed scale keeps the logical floor at 2560x1080");
    }
}

void TestResizeRevalidate() {
    {
        ResizeCoordinator coordinator;
        coordinator.Observe(1000, 600);
        coordinator.Observe(1000, 600);
        Check(coordinator.Ready() && coordinator.targetWidth == 1024 &&
                  coordinator.targetHeight == 720,
              "revalidate: a settled launcher sample is a 1024x720 target");
        Check(!coordinator.Revalidate(false, 2560, 1080),
              "revalidate: a different window discards the pending target");
        Check(!coordinator.Ready() && coordinator.seeded && coordinator.stableSamples == 1 &&
                  coordinator.targetWidth == 2560 && coordinator.targetHeight == 1080 &&
                  coordinator.observedClientWidth == 2560,
              "revalidate: the new window seeds from its own size");
        coordinator.Observe(2560, 1080);
        Check(coordinator.Ready(),
              "revalidate: the new window target settles over the pump samples");
    }
    {
        ResizeCoordinator coordinator;
        coordinator.Observe(2560, 1080);
        coordinator.Observe(2560, 1080);
        Check(coordinator.Revalidate(true, 2560, 1080) && coordinator.Ready() &&
                  coordinator.stableSamples == 2,
              "revalidate: the same window and size keeps the sample count");
        Check(!coordinator.Revalidate(true, 1600, 900),
              "revalidate: a client size change at apply time restarts the target");
        Check(coordinator.targetWidth == 1600 && coordinator.stableSamples == 1 &&
                  !coordinator.Ready(),
              "revalidate: the changed size needs fresh samples");
        Check(!coordinator.Revalidate(true, 0, 0),
              "revalidate: a zero client size is refused");
        Check(coordinator.targetWidth == 1600 && coordinator.stableSamples == 1,
              "revalidate: a zero sample does not advance the target");
        coordinator.Observe(1600, 900);
        Check(coordinator.Ready() && coordinator.Revalidate(true, 1600, 900),
              "revalidate: the settled size validates");
    }
    {
        ResizeCoordinator coordinator;
        Check(!coordinator.Revalidate(false, 0, 0) && !coordinator.seeded && !coordinator.Ready(),
              "revalidate: a zero-size new window has no target");
        Check(!coordinator.Revalidate(true, 1280, 720) && !coordinator.Ready(),
              "revalidate: an unseeded coordinator is never ready after a same-window check");
        coordinator.Observe(1280, 720);
        coordinator.Observe(1280, 720);
        Check(coordinator.Revalidate(true, 1280, 720) && coordinator.Ready(),
              "revalidate: seeded samples settle");
    }
    {
        ResizeCoordinator coordinator;
        coordinator.Observe(800, 600);
        coordinator.Observe(800, 600);
        Check(coordinator.Ready() && coordinator.targetWidth == 1024 &&
                  coordinator.targetHeight == 720,
              "revalidate: floor clamp applies to revalidated targets");
        Check(!coordinator.Revalidate(true, 640, 480),
              "revalidate: a below-floor size change restarts the target");
        Check(coordinator.targetWidth == 1024 && coordinator.targetHeight == 720 &&
                  coordinator.stableSamples == 1,
              "revalidate: the clamped target stays 1024x720 with fresh samples");
    }
}

void TestViewReflow() {
    {
        const ViewRect r = ScaleViewRect(ViewRect{0, 0, 1024, 720}, 1024, 720, 2560, 1080);
        Check(r.x == 0 && r.y == 0 && r.width == 2560 && r.height == 1080,
              "view: a full-screen view maps to the full new render size");
    }
    {
        const ViewRect r = ScaleViewRect(ViewRect{0, 0, 1024, 720}, 2560, 1080, 1600, 900);
        Check(r.width == 640 && r.height == 600,
              "view: a sub-rect maps proportionally (rounded)");
    }
    {
        const ViewRect r = ScaleViewRect(ViewRect{10, 20, 800, 600}, 1600, 900, 3200, 1800);
        Check(r.x == 20 && r.y == 40 && r.width == 1600 && r.height == 1200,
              "view: offset and extent both scale by the render ratio");
    }
    {
        const ViewRect r = ScaleViewRect(ViewRect{0, 0, 2560, 1080}, 2560, 1080, 3440, 1385);
        Check(r.width == 3440 && r.height == 1385,
              "view: maximize 2560x1080 -> 3440x1385 covers the new frame");
        const ViewRect back = ScaleViewRect(r, 3440, 1385, 2560, 1080);
        Check(back.width == 2560 && back.height == 1080,
              "view: restore maps the view back to 2560x1080");
    }
    {
        const ViewRect r = ScaleViewRect(ViewRect{0, 0, 2560, 1080}, 2560, 1080, 200, 100);
        Check(r.width >= 1 && r.height >= 1, "view: a tiny target keeps a 1px extent");
        const ViewRect inv = ScaleViewRect(ViewRect{0, 0, 2560, 1080}, 0, 1080, 2560, 1080);
        Check(inv.width == 0 && inv.height == 0 && inv.x == 0 && inv.y == 0,
              "view: a zero old render size has no reflow");
    }
    {
        Check(ComputeViewAspect(2560, 1080) == 2560.0f / 1080.0f,
              "view: aspect is render width over height");
        Check(ComputeViewAspect(0, 1080) == 0.0f && ComputeViewAspect(2560, 0) == 0.0f,
              "view: an invalid render size has no aspect");
    }
    {
        const float wide = ComputeViewAspect(2560, 1080);
        const float narrow = ComputeViewAspect(1439, 1155);
        const CameraAspectUpdate down = ComputeCameraAspectUpdate(1439, 1155, wide);
        Check(down.valid && down.changed && down.aspect == narrow,
              "camera aspect: 21:9 -> 4:3 updates the stored aspect");
        const CameraAspectUpdate up = ComputeCameraAspectUpdate(2560, 1080, narrow);
        Check(up.valid && up.changed && up.aspect == wide,
              "camera aspect: 4:3 -> 21:9 updates the stored aspect");
        const CameraAspectUpdate same = ComputeCameraAspectUpdate(2560, 1080, wide);
        Check(same.valid && !same.changed && same.aspect == wide,
              "camera aspect: an unchanged render size needs no update");
        const CameraAspectUpdate scaled = ComputeCameraAspectUpdate(1280, 540, wide);
        Check(scaled.valid && !scaled.changed && scaled.aspect == wide,
              "camera aspect: a same-aspect resize needs no update");
        const CameraAspectUpdate invalid = ComputeCameraAspectUpdate(0, 1080, wide);
        Check(!invalid.valid && !invalid.changed,
              "camera aspect: an invalid render size leaves the aspect untouched");
        const CameraAspectUpdate nan =
            ComputeCameraAspectUpdate(2560, 1080, std::numeric_limits<float>::quiet_NaN());
        Check(nan.valid && nan.changed && nan.aspect == wide,
              "camera aspect: a non-finite stored aspect is repaired");
    }
}

void TestTransformAndViewport() {
    {
        const ResizeLayout layout = ComputeResizeLayout(1920, 1080, 1.25f);
        const TransformBlock block = BuildTransformBlock(layout, 1.25f);
        bool constantsOk = true;
        for (int i = 0; i < 32; ++i) {
            float expected = 0.0f;
            if (i == 0 || i == 5 || i == 10 || i == 15 || i == 26 || i == 31) expected = 1.0f;
            if (i == 16 || i == 21) expected = 1.25f;
            if (i == 3) expected = layout.offsetX;
            if (i == 7) expected = layout.offsetY;
            if (block.values[i] != expected) constantsOk = false;
        }
        Check(constantsOk && block.values[3] == 192.0f && block.values[7] == -108.0f,
              "transform: the 32 floats are the translation matrix plus diag(scale, scale, 1, 1)");
    }
    {
        const ResizeLayout layout = ComputeResizeLayout(1024, 720, 1.0f);
        const TransformBlock block = BuildTransformBlock(layout, 1.0f);
        Check(block.values[0] == 1.0f && block.values[5] == 1.0f && block.values[10] == 1.0f &&
                  block.values[15] == 1.0f && block.values[16] == 1.0f &&
                  block.values[21] == 1.0f && block.values[26] == 1.0f &&
                  block.values[31] == 1.0f && block.values[3] == 0.0f && block.values[7] == 0.0f,
              "transform: scale 1 and zero offsets produce the identity matrices");
    }
    {
        const ViewportFields fields = BuildViewportFields(1600, 900);
        Check(fields.object[0] == 900u && fields.object[1] == 1600u &&
                  fields.object[2] == 0x3f800000u && fields.object[3] == 0u &&
                  fields.object[4] == 0u && fields.object[5] == 0u,
              "viewport: the Graphics+0x608 object stores height, width, 1.0f and zeroes");
        Check(fields.renderer[0] == 0u && fields.renderer[1] == 0u &&
                  fields.renderer[2] == 1600u && fields.renderer[3] == 900u &&
                  fields.renderer[4] == 0u && fields.renderer[5] == 0x3f800000u,
              "viewport: the renderer rect is X=0, Y=0, W, H, MinZ=0, MaxZ=1.0f");
    }
    {
        const ViewportFields invalid = BuildViewportFields(0, 720);
        Check(invalid.renderer[2] == 0u && invalid.renderer[3] == 0u &&
                  invalid.object[0] == 0u && invalid.object[1] == 0u,
              "viewport: a non-positive size produces an empty viewport");
    }
}

void TestStore() {
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path root = fs::current_path() / L"enginefixes_core_test_tmp";
    fs::remove_all(root, ec);
    const fs::path userDir = root / L"user";
    const std::wstring configPath = store::ConfigPathForUserDir(userDir.wstring());
    const std::wstring expectedSuffix = L"ck2se\\config\\enginefixes.json";
    Check(configPath.size() >= expectedSuffix.size() &&
              configPath.compare(configPath.size() - expectedSuffix.size(),
                                 expectedSuffix.size(), expectedSuffix) == 0,
          "store: config path ends in ck2se\\config\\enginefixes.json");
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

    fs::create_directories(userDir / L"ck2se" / L"config", ec);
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

void TestEdgePanGate() {
    Check(!IsGameForeground(0, 1234), "edge pan: no foreground window counts as unfocused");
    Check(IsGameForeground(1234, 1234), "edge pan: the game process foreground is focused");
    Check(!IsGameForeground(999, 1234), "edge pan: a foreign foreground process is unfocused");
    Check(!IsGameForeground(1234, 0), "edge pan: a zero game process id is never focused");
    {
        const EdgePanGateDecision d = DecideEdgePanGate(true, false, true);
        Check(d.suppressEdges && !d.setActiveFlag && !d.restoreActiveFlag,
              "edge pan: unfocused with the engine flag set suppresses the edge rect and keeps "
              "the flag set for keyboard pan");
    }
    {
        const EdgePanGateDecision d = DecideEdgePanGate(true, true, true);
        Check(!d.suppressEdges && !d.setActiveFlag && !d.restoreActiveFlag,
              "edge pan: a focused window runs the vanilla camera update untouched");
    }
    {
        const EdgePanGateDecision d = DecideEdgePanGate(false, false, true);
        Check(!d.suppressEdges && !d.setActiveFlag && !d.restoreActiveFlag,
              "edge pan: the gate disabled leaves the camera update untouched");
    }
    {
        const EdgePanGateDecision d = DecideEdgePanGate(true, false, false);
        Check(d.suppressEdges && d.setActiveFlag && d.restoreActiveFlag,
              "edge pan: an unfocused clear flag is raised for the call and restored so "
              "keyboard pan still applies");
    }
    {
        const EdgePanGateDecision d = DecideEdgePanGate(true, true, false);
        Check(!d.suppressEdges && !d.setActiveFlag && !d.restoreActiveFlag,
              "edge pan: a focused window with a clear flag stays untouched");
    }
    {
        // disable_edge_panning: cursor edge pan is suppressed in every state,
        // focused or unfocused, with the focus gate on or off; the flag stays
        // set for keyboard pan and is raised/restored only when clear.
        const EdgePanGateDecision focusedSet = DecideEdgePanGate(true, true, true, true);
        Check(focusedSet.suppressEdges && !focusedSet.setActiveFlag &&
                  !focusedSet.restoreActiveFlag,
              "edge pan: disable_edge_panning suppresses a focused window with the flag set "
              "and keeps the flag for keyboard pan");
        const EdgePanGateDecision focusedClear = DecideEdgePanGate(true, true, false, true);
        Check(focusedClear.suppressEdges && focusedClear.setActiveFlag &&
                  focusedClear.restoreActiveFlag,
              "edge pan: disable_edge_panning suppresses a focused window with a clear flag "
              "and raises/restores it for keyboard pan");
        const EdgePanGateDecision unfocusedSet = DecideEdgePanGate(true, false, true, true);
        Check(unfocusedSet.suppressEdges && !unfocusedSet.setActiveFlag &&
                  !unfocusedSet.restoreActiveFlag,
              "edge pan: disable_edge_panning suppresses an unfocused window with the flag set");
        const EdgePanGateDecision unfocusedClear = DecideEdgePanGate(true, false, false, true);
        Check(unfocusedClear.suppressEdges && unfocusedClear.setActiveFlag &&
                  unfocusedClear.restoreActiveFlag,
              "edge pan: disable_edge_panning suppresses an unfocused window with a clear flag "
              "and raises/restores it for keyboard pan");
        const EdgePanGateDecision gateOff = DecideEdgePanGate(false, true, true, true);
        Check(gateOff.suppressEdges && !gateOff.setActiveFlag && !gateOff.restoreActiveFlag,
              "edge pan: disable_edge_panning suppresses even when edge_pan_focus is off");
        const EdgePanGateDecision gateOffUnfocused =
            DecideEdgePanGate(false, false, false, true);
        Check(gateOffUnfocused.suppressEdges && gateOffUnfocused.setActiveFlag &&
                  gateOffUnfocused.restoreActiveFlag,
              "edge pan: disable_edge_panning with edge_pan_focus off still suppresses and "
              "keeps keyboard pan");
        const EdgePanGateDecision disabledVanilla = DecideEdgePanGate(false, true, true, false);
        Check(!disabledVanilla.suppressEdges,
              "edge pan: disable_edge_panning=false with edge_pan_focus off stays untouched");
    }
}

void TestEdgePanBounds() {
    EdgeBounds bounds;
    Check(ComputeEdgeBounds(3840, 2051, &bounds) && bounds.left == 0 && bounds.top == 0 &&
              bounds.right == 3840 && bounds.bottom == 2051,
          "edge pan bounds: render size maps to a 0,0-anchored edge rect");
    Check(!ComputeEdgeBounds(0, 720, &bounds) && !ComputeEdgeBounds(1024, -1, &bounds),
          "edge pan bounds: non-positive extents are refused");
    Check(!ComputeEdgeBounds(enginefixes::kMaxEdgeExtent + 1, 720, &bounds) &&
              !ComputeEdgeBounds(1024, enginefixes::kMaxEdgeExtent + 1, &bounds),
          "edge pan bounds: implausibly large extents are refused");
    Check(!ComputeEdgeBounds(1024, 768, nullptr),
          "edge pan bounds: a null output is refused");
    Check(ComputeEdgeBounds(1, 1, &bounds) && bounds.right == 1 && bounds.bottom == 1,
          "edge pan bounds: a one-pixel extent is accepted");
    {
        const EdgeBounds wide = SuppressedEdgeBounds();
        Check(wide.left == -kEdgeSuppressExtent && wide.top == -kEdgeSuppressExtent &&
                  wide.right == kEdgeSuppressExtent && wide.bottom == kEdgeSuppressExtent,
              "edge pan bounds: the suppressed rect puts every edge test out of reach");
        Check(!(0 < wide.left + 2) && !(wide.right - 2 < 0) && !(0 < wide.top + 2) &&
                  !(wide.bottom - 2 < 0),
              "edge pan bounds: zero and mid-screen pointers cannot hit a suppressed edge");
    }
    Check(ShouldUseClientPointer(true, true, true, true),
          "edge pan pointer: an active window with mapped cursor uses client coordinates");
    Check(!ShouldUseClientPointer(false, true, true, true),
          "edge pan pointer: a clear active flag keeps the original getter path");
    Check(!ShouldUseClientPointer(true, false, true, true) &&
              !ShouldUseClientPointer(true, true, false, true) &&
              !ShouldUseClientPointer(true, true, true, false),
          "edge pan pointer: any missing window, cursor or mapping falls back");
}

int main() {
    SetLogSink(&TestLogSink);
    TestParse();
    TestAutoScaleDecision();
    TestRefreshRateHelpers();
    TestGuiScale();
    TestLauncherScale();
    TestEdgePanGate();
    TestEdgePanBounds();
    TestDpiAwareness();
    TestDpiVerification();
    TestResizeClamp();
    TestResizeCoordinator();
    TestResizeCoordinatorDpi();
    TestResizeCoordinatorMonitor();
    TestResizeRevalidate();
    TestResizeLayout();
    TestViewReflow();
    TestTransformAndViewport();
    TestStore();
    SetLogSink(nullptr);
    std::printf("%d check(s), %d failure(s)\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
