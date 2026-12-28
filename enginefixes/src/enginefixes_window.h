// Pure true-resize helpers: client size clamping, coalesced resize
// scheduling, and the render/logical/transform/viewport derivation the engine
// applies in Graphics::Init. No Windows or engine dependencies so the core test
// covers the math offline.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

namespace enginefixes {

// A monitor change is a refresh trigger when both the previously applied and
// the current monitor identity are known and differ. An unknown identity (empty
// name, e.g. no window handle yet or a failed query) never counts as a change.
inline bool IsMonitorChange(const std::string& applied, const std::string& current) {
    return !applied.empty() && !current.empty() && applied != current;
}

// Engine settings parse floor for a render size (1024x720).
inline constexpr int kMinRenderWidth = 1024;
inline constexpr int kMinRenderHeight = 720;

// The store window opener name of the main-menu Steam HTML promo browser
// window (interface/mainmenu_rtt.gui). The plugin suppresses that window so
// the menu stays static and the in-place frontend rebuild never races the
// browser's Steam callbacks.
inline constexpr char kPromoWindowName[] = "rtt_view";
inline constexpr std::size_t kPromoWindowNameLength = 8;

inline bool IsPromoWindowName(const char* text, std::size_t length) {
    return text != nullptr && length == kPromoWindowNameLength &&
           std::memcmp(text, kPromoWindowName, kPromoWindowNameLength) == 0;
}
// A size must be seen unchanged this many pump samples before it is applied.
inline constexpr int kResizeStableSamples = 2;

// Top-level window objects and the menu_settings (Options) controller. A
// window is a windowType object whose definition (class vtable
// base+0x10E0750 at window+0xc8) is instantiated with its embedded element at
// window+0x28, carrying the windowType element vtable base+0x10E7D80, and
// registered by element pointer in the store registry. The frontend build
// stores the menu_settings controller as controller-vector entry 3 (the entry
// is the controller's +0xcc8 subobject) and the controller opens one
// menu_settings window stored at controller+0x990; the build constructs the
// controller twice and overwrites the entry, so the first controller and its
// hidden window are orphaned in the store registry until that window is
// killed. Elements with the dying flag (>= 0x80) are freed by the manager
// walk.
inline constexpr std::uintptr_t kWindowDefinitionVtableRva = 0x10E0750;
inline constexpr std::uintptr_t kWindowElementVtableRva = 0x10E7D80;
inline constexpr std::size_t kMenuSettingsSubobjectOffset = 0xcc8;
inline constexpr std::size_t kMenuSettingsWindowOffset = 0x990;
inline constexpr unsigned char kElementDyingThreshold = 0x80;

inline bool IsWindowDefinitionVtable(std::uintptr_t moduleBase, std::uintptr_t vtable) {
    return moduleBase != 0 && vtable != 0 && vtable == moduleBase + kWindowDefinitionVtableRva;
}

inline bool IsWindowElementVtable(std::uintptr_t moduleBase, std::uintptr_t vtable) {
    return moduleBase != 0 && vtable != 0 && vtable == moduleBase + kWindowElementVtableRva;
}

inline bool IsDyingElementFlag(unsigned char flags) {
    return flags >= kElementDyingThreshold;
}

// In-game war icon box controller (idler+0xa79, FUN_140bf4270, vtable
// base+0x10D84A0). Its constructor opens the top-level waricon_box window via
// store+0x58 and stores it at controller+0x88; the per-tick refresh
// (FUN_140bf4bf0) opens one waricon window per war (the green warscore text)
// embedded in that box. Leave neither destroys the controller nor kills its
// windows, so the HUD rebuild kills the box window (the engine's own
// controller destructor FUN_140bf4490 kills the same window, which owns the
// embedded waricon entries) and clears the idler field.
inline constexpr std::uintptr_t kWarIconBoxVtableRva = 0x10D84A0;
inline constexpr std::size_t kWarIconBoxWindowOffset = 0x88;

inline bool IsWarIconBoxVtable(std::uintptr_t moduleBase, std::uintptr_t vtable) {
    return moduleBase != 0 && vtable != 0 && vtable == moduleBase + kWarIconBoxVtableRva;
}

// War overview window controller (FUN_140beea80, vtable base+0x10D84B0):
// each war icon entry in the box controller (entry stride 0x50) holds one at
// entry+0x10 while the war overview is open, and it stores its top-level
// waroverview window at controller+0x48. The box controller destructor frees
// the open overview controllers; the HUD rebuild kills the window instead.
inline constexpr std::uintptr_t kWarOverviewVtableRva = 0x10D84B0;
inline constexpr std::size_t kWarOverviewWindowOffset = 0x48;

inline bool IsWarOverviewVtable(std::uintptr_t moduleBase, std::uintptr_t vtable) {
    return moduleBase != 0 && vtable != 0 && vtable == moduleBase + kWarOverviewVtableRva;
}

// In-game alert icon controller (idler+0xce1, FUN_14013b5e0). Unlike the war
// icon controller it is constructed with the idler, not in the enter slot, so
// it and its open alerticon_window entries survive the in-game HUD rebuild.
// The controller holds 0x45 alert entries (stride 0x508) with the open
// alerticon_window at entry+0x28, the active count at controller+0x04, the
// horizontal start/step at +0x00/+0x08 and the per-row modulus the per-frame
// tick recomputes from the render width. The tick keeps repositioning the
// windows, but each window's draw object caches the render size from open time
// (object+0x148/+0x14a), so a persisted alerticon window stays at the old
// layout. The rebuild hides and kills the open alerticon windows and clears
// the active count so the next tick reopens the active alerts with draw
// objects built at the new logical/render size.
inline constexpr std::size_t kAlertControllerCountOffset = 0x04;
inline constexpr std::size_t kAlertControllerStepOffset = 0x08;
inline constexpr std::size_t kAlertEntryFirstWindow = 0x28;
inline constexpr std::size_t kAlertEntryStride = 0x508;
inline constexpr std::size_t kAlertEntryCount = 0x45;

inline bool IsValidAlertCount(int count) {
    return count >= 0 && static_cast<std::size_t>(count) <= kAlertEntryCount;
}

inline std::size_t AlertEntryWindowOffset(std::size_t index) {
    return kAlertEntryFirstWindow + index * kAlertEntryStride;
}

// In-game map icon context (app+0x208, vtable base+0x105A0C0). The renderer
// FUN_14093f070 walks the vector of map element objects at context+0x258/+0x260
// and opens map icon windows lazily through the store opener, keeping one
// window handle per icon category in the cells of DAT_140ff3550: the six
// unit_mapicon cells at element+0x438, +0x440, +0x450, +0x458, +0x460 and
// +0x498, the combat_mapicon cell +0x448 (FUN_1409499c0), the
// combat_incoming_icon cell +0x4a8 (opener FUN_14094bbf0 via FUN_140945420)
// and the trade_center_icon cell +0x4b0 (opener FUN_14094c980 via
// FUN_140945420). The windows survive leave/enter; each window draw object
// (window+0x870) caches the render size at +0x148/+0x14a from open time, so a
// resize leaves the icon offset from its anchor until the window is reopened
// with draw objects built at the new render size. The rebuild hides and kills
// the open windows and clears the element cells so the next render reopens
// them at the rebuilt layout.
inline constexpr std::uintptr_t kMapIconContextVtableRva = 0x105A0C0;
inline constexpr std::size_t kMapIconContextVectorBegin = 0x258;
inline constexpr std::size_t kMapIconContextVectorEnd = 0x260;
inline constexpr std::size_t kMapIconCellOffsets[] = {
    0x438, 0x440, 0x448, 0x450, 0x458, 0x460, 0x498, 0x4a8, 0x4b0};
inline constexpr std::size_t kMapIconCellCount =
    sizeof(kMapIconCellOffsets) / sizeof(kMapIconCellOffsets[0]);
inline constexpr std::size_t kMaxMapIconElements = 16384;

inline bool IsMapIconContextVtable(std::uintptr_t moduleBase, std::uintptr_t vtable) {
    return moduleBase != 0 && vtable != 0 &&
           vtable == moduleBase + kMapIconContextVtableRva;
}

inline std::size_t MapIconCellOffset(std::size_t index) {
    return kMapIconCellOffsets[index];
}

// In-game army formation (flank designer) windows. The unit-panel tick
// FUN_14066f180 lazily creates the combat controller (FUN_1403c1680) at
// idler+0x53f8; it owns two flank sub-controllers (FUN_1403c79a0 at +0x278 and
// FUN_1403c7b90 at +0x280, both FUN_140bc9290 objects) that each open a
// top-level flank_designer_window into the flank controller at +0x38 via
// FUN_140bcdd10. Leave never kills the old combat controller or its windows and
// enter clears idler+0x53f8, so an open flank_designer_window survives the
// rebuild with draw objects that cached the render/logical size from open
// time. The rebuild validates the combat and flank controllers, hides and
// kills each open flank_designer_window, clears the window handle at flank
// controller+0x38 and the sub-controller handles at combat controller+0x278 and
// +0x280 so the next open builds a fresh window at the rebuilt layout.
inline constexpr std::uintptr_t kCombatControllerVtableRva = 0x1022068;
inline constexpr std::uintptr_t kFlankControllerVtableRva = 0x10D69C8;
inline constexpr std::size_t kCombatFlankLeftOffset = 0x278;
inline constexpr std::size_t kCombatFlankRightOffset = 0x280;
inline constexpr std::size_t kFlankWindowOffset = 0x38;
inline constexpr std::size_t kCombatFlankOffsets[] = {kCombatFlankLeftOffset,
                                                      kCombatFlankRightOffset};
inline constexpr std::size_t kCombatFlankCount =
    sizeof(kCombatFlankOffsets) / sizeof(kCombatFlankOffsets[0]);

inline bool IsCombatControllerVtable(std::uintptr_t moduleBase, std::uintptr_t vtable) {
    return moduleBase != 0 && vtable != 0 && vtable == moduleBase + kCombatControllerVtableRva;
}

inline bool IsFlankControllerVtable(std::uintptr_t moduleBase, std::uintptr_t vtable) {
    return moduleBase != 0 && vtable != 0 && vtable == moduleBase + kFlankControllerVtableRva;
}

inline std::size_t CombatFlankOffset(std::size_t index) {
    return kCombatFlankOffsets[index];
}

// Persistent in-game windows owned by constructors that survive leave/enter.
// The idler constructor opens rightClickMenu once through the store named
// opener (vtable slot +0x50, no context) into idler+0x67b0 and hides it; it
// opens browser_window through the context opener (slot +0x58 with the idler
// window context at idler+0x57e8) into idler+0x53b8 and binds the back,
// forward, reload and close child buttons to delegates embedded in the idler.
// It also constructs the goto_box controller (vtable base+0x106B488) at
// idler+0x6758, which opens goto_box into controller+0x140 and binds the goto,
// cancel and goto_edit children plus the provinces state, and the ledger
// controller (base+0x106FE78) at idler+0x6978, whose window lives at
// controller+0x40 and binds prev, next and close. All of those windows cache
// the render/logical size at open time, and leave never kills them, so a
// resize must kill and reopen them and keep the owner handles valid (per-frame
// code dereferences the handles without a null check).
inline constexpr std::size_t kIdlerRightClickMenu = 0x67b0;
inline constexpr std::size_t kIdlerBrowserWindow = 0x53b8;
inline constexpr std::size_t kIdlerGotoBoxController = 0x6758;
inline constexpr std::size_t kIdlerLedgerController = 0x6978;
inline constexpr std::size_t kStoreNamedWindowOpenSlot = 0x50;
inline constexpr std::size_t kStoreContextWindowOpenSlot = 0x58;
inline constexpr std::size_t kWindowChildByNameSlot = 0x78;
inline constexpr std::size_t kWindowChildByKeySlot = 0x90;
inline constexpr std::size_t kWindowChildListSlot = 0x110;
inline constexpr std::size_t kButtonDelegateOffset = 0x60;
inline constexpr std::size_t kButtonDelegateBindSlot = 0x08;
inline constexpr std::size_t kGotoBoxWindowOffset = 0x140;
inline constexpr std::size_t kLedgerWindowOffset = 0x40;
inline constexpr std::size_t kLedgerReadyOffset = 0x51;
inline constexpr std::size_t kGotoBoxProvincesFlagsOffset = 0x1e9;
inline constexpr std::size_t kGotoBoxProvincesSubobject = 0x168;
inline constexpr std::uintptr_t kGotoBoxControllerVtableRva = 0x106B488;
inline constexpr std::uintptr_t kLedgerControllerVtableRva = 0x106FE78;

inline constexpr const char* kBrowserDelegateNames[] = {"back", "forward", "reload", "close"};
inline constexpr std::size_t kBrowserDelegateOffsets[] = {0x1448, 0x14e8, 0x1588, 0x1628};
inline constexpr std::size_t kBrowserDelegateCount =
    sizeof(kBrowserDelegateOffsets) / sizeof(kBrowserDelegateOffsets[0]);

inline constexpr const char* kGotoBoxDelegateNames[] = {"goto", "cancel", "goto_edit"};
inline constexpr std::size_t kGotoBoxDelegateSlots[] = {kWindowChildByNameSlot,
                                                        kWindowChildByNameSlot,
                                                        kWindowChildByKeySlot};
inline constexpr std::size_t kGotoBoxDelegateOffsets[] = {0x10, 0x68, 0xc0};
inline constexpr std::size_t kGotoBoxDelegateCount =
    sizeof(kGotoBoxDelegateOffsets) / sizeof(kGotoBoxDelegateOffsets[0]);

inline constexpr const char* kLedgerDelegateNames[] = {"prev", "next", "close"};
inline constexpr std::size_t kLedgerDelegateOffsets[] = {0x120, 0x178, 0x1d0};
inline constexpr std::size_t kLedgerDelegateCount =
    sizeof(kLedgerDelegateOffsets) / sizeof(kLedgerDelegateOffsets[0]);

inline bool IsGotoBoxControllerVtable(std::uintptr_t moduleBase, std::uintptr_t vtable) {
    return moduleBase != 0 && vtable != 0 && vtable == moduleBase + kGotoBoxControllerVtableRva;
}

inline bool IsLedgerControllerVtable(std::uintptr_t moduleBase, std::uintptr_t vtable) {
    return moduleBase != 0 && vtable != 0 && vtable == moduleBase + kLedgerControllerVtableRva;
}

// Unit-panel and reorg controllers are created by idler enter at idler+0x53f0
// and idler+0x53e8. Enter replaces both handles without destroying the old
// controllers or their windows. The unit-panel controller (vtable
// base+0x10D6C28) keeps its single_unitpanel/navy_window at +0x38 and three
// entry lists (heads +0x48/+0x78/+0x60, counts +0x58/+0x88/+0x70, nodes linked
// at +0x10 with the entry pointer at +0x00); each subunit entry (vtable
// base+0x10D69D8) owns a subunit_entry window at +0x38 opened with the idler
// window context. The reorg controller (vtable base+0x10D6C98) keeps its
// reorg_window/navy_window_reorg at +0x30. Leave never kills those windows, so
// the HUD rebuild kills them before leave and clears the handles so enter
// builds fresh controllers/windows at the new layout.
inline constexpr std::size_t kIdlerUnitPanelController = 0x53f0;
inline constexpr std::size_t kIdlerReorgController = 0x53e8;
inline constexpr std::uintptr_t kUnitPanelControllerVtableRva = 0x10D6C28;
inline constexpr std::uintptr_t kReorgControllerVtableRva = 0x10D6C98;
inline constexpr std::uintptr_t kSubunitEntryVtableRva = 0x10D69D8;
inline constexpr std::size_t kUnitPanelWindowOffset = 0x38;
inline constexpr std::size_t kReorgWindowOffset = 0x30;
inline constexpr std::size_t kSubunitEntryWindowOffset = 0x38;
inline constexpr std::size_t kUnitPanelEntryListHeads[] = {0x48, 0x78, 0x60};
inline constexpr std::size_t kUnitPanelEntryListCounts[] = {0x58, 0x88, 0x70};
inline constexpr std::size_t kUnitPanelEntryListCount =
    sizeof(kUnitPanelEntryListHeads) / sizeof(kUnitPanelEntryListHeads[0]);
inline constexpr std::size_t kUnitPanelEntryNodeNext = 0x10;
inline constexpr int kMaxUnitPanelEntries = 32;

inline bool IsUnitPanelControllerVtable(std::uintptr_t moduleBase, std::uintptr_t vtable) {
    return moduleBase != 0 && vtable != 0 && vtable == moduleBase + kUnitPanelControllerVtableRva;
}

inline bool IsReorgControllerVtable(std::uintptr_t moduleBase, std::uintptr_t vtable) {
    return moduleBase != 0 && vtable != 0 && vtable == moduleBase + kReorgControllerVtableRva;
}

inline bool IsSubunitEntryVtable(std::uintptr_t moduleBase, std::uintptr_t vtable) {
    return moduleBase != 0 && vtable != 0 && vtable == moduleBase + kSubunitEntryVtableRva;
}

inline bool IsValidUnitPanelEntryCount(int count) {
    return count >= 0 && count <= kMaxUnitPanelEntries;
}

inline std::size_t UnitPanelEntryListHead(std::size_t index) {
    return kUnitPanelEntryListHeads[index];
}

inline std::size_t UnitPanelEntryListCountOffset(std::size_t index) {
    return kUnitPanelEntryListCounts[index];
}

// The in-game Options (menu_settings) controller is created by idler enter
// (FUN_140725ee0) at idler+0x6710; its opened menu_settings window lives at
// controller+0x990 and the open handler FUN_14071d720 always opens a fresh
// window there. Leave destroys the controller and kills the window without
// hiding it first, and stale menu_settings windows from earlier builds persist
// in the store registry; the rebuild hides the live window before leave and
// kills the stale same-definition registry copies.
inline constexpr std::size_t kIdlerMenuSettingsController = 0x6710;
inline constexpr std::uintptr_t kInGameMenuSettingsControllerVtableRva = 0x1066168;

inline bool IsInGameMenuSettingsControllerVtable(std::uintptr_t moduleBase,
                                                 std::uintptr_t vtable) {
    return moduleBase != 0 && vtable != 0 &&
           vtable == moduleBase + kInGameMenuSettingsControllerVtableRva;
}

// Enter-owned controllers (domestic_* trees, council/diplomacy views,
// ancestry/history/succession/building views, etc.) are rebuilt by idler enter
// on every HUD rebuild, but the old controller windows are not killed by
// leave. The old copies are hidden and their definitions are shared with the
// fresh copies, so the rebuild snapshots the surviving store-registry windows
// before leave and, after enter, retires old windows whose definition was
// reopened fresh during the rebuild. Windows reachable through another retired
// window's subwindow vector (+0x780..+0x788, 0x28-byte entries with the child
// at +0x20) are killed by the parent window kill and are not killed twice.
// Bounds keep the walk and traversal fail-closed.
inline constexpr std::size_t kMaxRetiredWindows = 1024;
inline constexpr std::size_t kMaxRetiredWindowTreeNodes = 512;
// The special full-screen views (FamilyTree, RealmTree, DynastyTree,
// ChronicleDialog, EndGameDialog, focus_view, MessageWindow) derive from the
// window class with their own element and definition vtables while keeping the
// same +0x28 embedded element, +0xc8 definition and +0x780 subwindow layout.
inline constexpr std::uintptr_t kSpecialWindowElementVtableRva = 0x10599D0;
inline constexpr std::uintptr_t kSpecialWindowDefinitionVtableRva = 0x1059DC0;

inline bool IsValidRetiredWindowTreeCount(std::size_t count) {
    return count <= kMaxRetiredWindowTreeNodes;
}

inline bool IsRetiredWindowElementVtable(std::uintptr_t moduleBase, std::uintptr_t vtable) {
    if (moduleBase == 0 || vtable == 0) return false;
    return vtable == moduleBase + kWindowElementVtableRva ||
           vtable == moduleBase + kSpecialWindowElementVtableRva;
}

inline bool IsRetiredWindowClass(std::uintptr_t moduleBase, std::uintptr_t elementVtable,
                                 std::uintptr_t definitionVtable) {
    if (moduleBase == 0 || elementVtable == 0 || definitionVtable == 0) return false;
    return (elementVtable == moduleBase + kWindowElementVtableRva &&
            definitionVtable == moduleBase + kWindowDefinitionVtableRva) ||
           (elementVtable == moduleBase + kSpecialWindowElementVtableRva &&
            definitionVtable == moduleBase + kSpecialWindowDefinitionVtableRva);
}

inline const void* MenuSettingsControllerBase(const void* vectorEntry) {
    if (vectorEntry == nullptr) return nullptr;
    const auto address = reinterpret_cast<std::uintptr_t>(vectorEntry);
    if (address <= kMenuSettingsSubobjectOffset) return nullptr;
    return reinterpret_cast<const void*>(address - kMenuSettingsSubobjectOffset);
}

// Bitmap-font layout cache. Each loaded bitmapfont object (vtable
// base+0x10597A8, or the base class base+0x10E6288) stores the logical screen
// size as two ints at object+0x48, copied from Graphics+0x1e0 when the font is
// constructed, and registers a resource node at object+0x38 (node vtable
// base+0x1059880) in the Graphics+0x620 vector. The text draw
// (FUN_140CCDE10) uses that cached size for its 2D ortho scale and for
// screen-anchored centering, so a UI rebuild at a new logical size must
// refresh it or every text element stays laid out against the startup logical
// screen.
inline constexpr std::uintptr_t kFontRendererVtableRva = 0x10597A8;
inline constexpr std::uintptr_t kFontRendererBaseVtableRva = 0x10E6288;
inline constexpr std::uintptr_t kFontResourceNodeVtableRva = 0x1059880;
inline constexpr std::size_t kFontResourceNodeOffset = 0x38;
inline constexpr std::size_t kFontLogicalCacheOffset = 0x48;

// Packs the logical size the way Graphics+0x1e0 stores it: width in the low
// dword, height in the high dword.
inline std::uint64_t PackFontLogicalCache(int width, int height) {
    const std::uint32_t w = width > 0 ? static_cast<std::uint32_t>(width) : 0u;
    const std::uint32_t h = height > 0 ? static_cast<std::uint32_t>(height) : 0u;
    return (static_cast<std::uint64_t>(h) << 32) | static_cast<std::uint64_t>(w);
}

inline bool IsFontRendererVtable(std::uintptr_t moduleBase, std::uintptr_t vtable) {
    if (moduleBase == 0 || vtable == 0) return false;
    return vtable == moduleBase + kFontRendererVtableRva ||
           vtable == moduleBase + kFontRendererBaseVtableRva;
}

inline bool IsFontResourceNodeVtable(std::uintptr_t moduleBase, std::uintptr_t vtable) {
    return moduleBase != 0 && vtable != 0 && vtable == moduleBase + kFontResourceNodeVtableRva;
}

struct Size {
    int width = 0;
    int height = 0;
};

// Clamps a client size to the render floor; zero/negative (minimized) sizes
// report 0x0 and are not valid targets.
inline Size ClampRenderSize(int clientWidth, int clientHeight, int minWidth = kMinRenderWidth,
                            int minHeight = kMinRenderHeight) {
    Size out;
    if (clientWidth <= 0 || clientHeight <= 0) return out;
    out.width = clientWidth < minWidth ? minWidth : clientWidth;
    out.height = clientHeight < minHeight ? minHeight : clientHeight;
    return out;
}

// Coalesces client size samples from the pump into settled render targets.
// Zero/negative samples (minimized) are ignored, a changed target restarts the
// stability count, and a target that matches the applied target (size, DPI and
// monitor identity) or the last failed target is not offered again. A monitor
// move to a different monitor is a target change even when the client size and
// DPI are unchanged, so it settles and refreshes the UI like a resize.
struct ResizeCoordinator {
    bool seeded = false;
    int observedClientWidth = 0;
    int observedClientHeight = 0;
    int observedDpi = 0;
    std::string observedMonitor;
    int targetWidth = 0;
    int targetHeight = 0;
    int targetDpi = 0;
    std::string targetMonitor;
    int stableSamples = 0;
    bool hasApplied = false;
    int appliedWidth = 0;
    int appliedHeight = 0;
    int appliedDpi = 0;
    std::string appliedMonitor;
    bool hasFailed = false;
    int failedWidth = 0;
    int failedHeight = 0;
    int failedDpi = 0;
    std::string failedMonitor;

    static bool DpiMatches(int target, int compared) {
        return target == 0 || compared == 0 || target == compared;
    }

    // An empty monitor identity on either side is unknown and matches.
    static bool MonitorMatches(const std::string& target, const std::string& compared) {
        return target.empty() || compared.empty() || target == compared;
    }

    // Returns true when a non-zero client sample was accepted. A non-zero dpi
    // change or a monitor identity change counts as a change of the target just
    // like a size change.
    bool Observe(int clientWidth, int clientHeight, int minWidth = kMinRenderWidth,
                 int minHeight = kMinRenderHeight, int dpi = 0,
                 const char* monitorName = nullptr) {
        const std::string monitor = monitorName != nullptr ? monitorName : "";
        const Size target = ClampRenderSize(clientWidth, clientHeight, minWidth, minHeight);
        if (target.width <= 0 || target.height <= 0) return false;
        const int normalizedDpi = dpi > 0 ? dpi : 0;
        observedClientWidth = clientWidth;
        observedClientHeight = clientHeight;
        if (normalizedDpi > 0) observedDpi = normalizedDpi;
        if (!monitor.empty()) observedMonitor = monitor;
        if (!seeded) {
            seeded = true;
            targetWidth = target.width;
            targetHeight = target.height;
            targetDpi = normalizedDpi;
            targetMonitor = monitor;
            stableSamples = 1;
            return true;
        }
        const bool sameSize = target.width == targetWidth && target.height == targetHeight;
        const bool sameDpi = normalizedDpi == 0 || targetDpi == 0 || normalizedDpi == targetDpi;
        const bool sameMonitor = MonitorMatches(targetMonitor, monitor);
        if (sameSize && sameDpi && sameMonitor) {
            if (normalizedDpi > 0 && targetDpi == 0) targetDpi = normalizedDpi;
            if (!monitor.empty() && targetMonitor.empty()) targetMonitor = monitor;
            if (stableSamples < 1000000) ++stableSamples;
            return true;
        }
        targetWidth = target.width;
        targetHeight = target.height;
        if (normalizedDpi > 0) targetDpi = normalizedDpi;
        if (!monitor.empty()) targetMonitor = monitor;
        stableSamples = 1;
        if (hasFailed && (target.width != failedWidth || target.height != failedHeight ||
                          (targetDpi != 0 && failedDpi != 0 && targetDpi != failedDpi) ||
                          IsMonitorChange(failedMonitor, targetMonitor))) {
            hasFailed = false;
        }
        return true;
    }

    // True when the latest target is stable and is neither the applied target
    // nor the target of a previous failed reset.
    bool Ready(int requiredSamples = kResizeStableSamples) const {
        if (!seeded || stableSamples < requiredSamples) return false;
        if (hasApplied && targetWidth == appliedWidth && targetHeight == appliedHeight &&
            DpiMatches(targetDpi, appliedDpi) && MonitorMatches(targetMonitor, appliedMonitor)) {
            return false;
        }
        if (hasFailed && targetWidth == failedWidth && targetHeight == failedHeight &&
            DpiMatches(targetDpi, failedDpi) && MonitorMatches(targetMonitor, failedMonitor)) {
            return false;
        }
        return true;
    }

    void MarkApplied(int width, int height, int dpi = 0,
                     const std::string& monitor = std::string()) {
        hasApplied = true;
        appliedWidth = width;
        appliedHeight = height;
        appliedDpi = dpi > 0 ? dpi : targetDpi;
        appliedMonitor = monitor.empty() ? targetMonitor : monitor;
        hasFailed = false;
    }

    void MarkFailed(int width, int height, int dpi = 0,
                    const std::string& monitor = std::string()) {
        hasFailed = true;
        failedWidth = width;
        failedHeight = height;
        failedDpi = dpi > 0 ? dpi : targetDpi;
        failedMonitor = monitor.empty() ? targetMonitor : monitor;
    }

    // Re-checks the live client size, DPI and monitor at apply time without
    // advancing the pump-driven stability count. A different window (launcher
    // -> game) resets the coordinator and seeds it from the new window; a
    // sample that moved since the last pump sample restarts the stability
    // count. Every case where the sample moved returns false so a pending
    // target sampled from another window, monitor, size or DPI is never
    // applied.
    bool Revalidate(bool sameWindow, int clientWidth, int clientHeight,
                    int minWidth = kMinRenderWidth, int minHeight = kMinRenderHeight,
                    int dpi = 0, const char* monitorName = nullptr) {
        const std::string monitor = monitorName != nullptr ? monitorName : "";
        const int normalizedDpi = dpi > 0 ? dpi : 0;
        if (!sameWindow) {
            Reset();
            Observe(clientWidth, clientHeight, minWidth, minHeight, normalizedDpi,
                    monitorName);
            return false;
        }
        if (clientWidth <= 0 || clientHeight <= 0) return false;
        if (!seeded) {
            Observe(clientWidth, clientHeight, minWidth, minHeight, normalizedDpi,
                    monitorName);
            return false;
        }
        const bool dpiMoved = normalizedDpi > 0 && observedDpi != normalizedDpi;
        const bool monitorMoved = IsMonitorChange(observedMonitor, monitor);
        if (clientWidth != observedClientWidth || clientHeight != observedClientHeight ||
            dpiMoved || monitorMoved) {
            Observe(clientWidth, clientHeight, minWidth, minHeight, normalizedDpi,
                    monitorName);
            stableSamples = 1;
            return false;
        }
        if (!monitor.empty()) {
            observedMonitor = monitor;
            if (targetMonitor.empty()) targetMonitor = monitor;
        }
        return true;
    }

    void Reset() { *this = ResizeCoordinator{}; }
};

// Derives the render/logical sizes and translation offsets exactly as
// Graphics::Init does: logical = (int)(render / scale), and the transform
// offsets are (renderWidth - logicalWidth) * 0.5 and
// (logicalHeight - renderHeight) * 0.5.
struct ResizeLayout {
    bool valid = false;
    int renderWidth = 0;
    int renderHeight = 0;
    int logicalWidth = 0;
    int logicalHeight = 0;
    float offsetX = 0.0f;
    float offsetY = 0.0f;
};

inline ResizeLayout ComputeResizeLayout(int renderWidth, int renderHeight, float scale) {
    ResizeLayout out;
    if (renderWidth <= 0 || renderHeight <= 0) return out;
    if (!std::isfinite(scale) || scale <= 0.0f) return out;
    out.renderWidth = renderWidth;
    out.renderHeight = renderHeight;
    out.logicalWidth = static_cast<int>(static_cast<float>(renderWidth) / scale);
    out.logicalHeight = static_cast<int>(static_cast<float>(renderHeight) / scale);
    if (out.logicalWidth <= 0 || out.logicalHeight <= 0) return ResizeLayout{};
    out.offsetX = static_cast<float>(renderWidth - out.logicalWidth) * 0.5f;
    out.offsetY = static_cast<float>(out.logicalHeight - renderHeight) * 0.5f;
    out.valid = true;
    return out;
}

// The 32 floats written at Graphics+0x1ec..+0x268: the view translation matrix
// (offsets in row 1 columns 3/4 of the DirectX row-major layout) followed by
// the projection scale matrix diag(scale, scale, 1, 1).
struct TransformBlock {
    float values[32] = {};
};

inline TransformBlock BuildTransformBlock(const ResizeLayout& layout, float scale) {
    TransformBlock out{};
    out.values[0] = 1.0f;
    out.values[3] = layout.offsetX;
    out.values[5] = 1.0f;
    out.values[7] = layout.offsetY;
    out.values[10] = 1.0f;
    out.values[15] = 1.0f;
    out.values[16] = scale;
    out.values[21] = scale;
    out.values[26] = 1.0f;
    out.values[31] = 1.0f;
    return out;
}

// Viewport fields built from the new render size: the six dwords in the
// Graphics+0x608 viewport object (+0x00..+0x14) and the D3DVIEWPORT9 layout
// copied to the renderer (+0x70..+0x84). Raw 32-bit words keep the float bit
// pattern exact.
struct ViewportFields {
    std::uint32_t object[6] = {};
    std::uint32_t renderer[6] = {};
};

inline ViewportFields BuildViewportFields(int width, int height) {
    ViewportFields out{};
    if (width <= 0 || height <= 0) return out;
    out.object[0] = static_cast<std::uint32_t>(height);
    out.object[1] = static_cast<std::uint32_t>(width);
    out.object[2] = 0x3f800000u;
    out.renderer[2] = static_cast<std::uint32_t>(width);
    out.renderer[3] = static_cast<std::uint32_t>(height);
    out.renderer[5] = 0x3f800000u;
    return out;
}

// A registered render view's pixel rect (the first six dwords of the 0x418
// view object: height, width, MaxZ bits, MinZ bits, x, y). The engine builds
// it from the Graphics render size when a screen creates its view and never
// rescales it, so the plugin maps it to the new render size.
struct ViewRect {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
};

inline int ScaleViewExtent(int value, int oldExtent, int newExtent) {
    if (value <= 0 || oldExtent <= 0 || newExtent <= 0) return 0;
    const long long scaled =
        (static_cast<long long>(value) * newExtent + oldExtent / 2) / oldExtent;
    return scaled < 1 ? 1 : static_cast<int>(scaled);
}

// Maps a view rect from the old render size to the new render size. A view
// covering the full old render rect covers the full new render rect; sub-rects
// keep their proportion and offset.
inline ViewRect ScaleViewRect(const ViewRect& rect, int oldRenderWidth, int oldRenderHeight,
                              int newRenderWidth, int newRenderHeight) {
    ViewRect out;
    if (oldRenderWidth <= 0 || oldRenderHeight <= 0 || newRenderWidth <= 0 ||
        newRenderHeight <= 0) {
        return out;
    }
    out.width = ScaleViewExtent(rect.width, oldRenderWidth, newRenderWidth);
    out.height = ScaleViewExtent(rect.height, oldRenderHeight, newRenderHeight);
    const long long scaledX = static_cast<long long>(rect.x) * newRenderWidth / oldRenderWidth;
    const long long scaledY = static_cast<long long>(rect.y) * newRenderHeight / oldRenderHeight;
    out.x = scaledX < 0 ? 0 : static_cast<int>(scaledX);
    out.y = scaledY < 0 ? 0 : static_cast<int>(scaledY);
    return out;
}

// Every engine view creator passes renderWidth/renderHeight as the camera
// aspect stored at view+0x1a0, and the per-frame camera update rebuilds the
// projection from it.
inline float ComputeViewAspect(int renderWidth, int renderHeight) {
    if (renderWidth <= 0 || renderHeight <= 0) return 0.0f;
    return static_cast<float>(renderWidth) / static_cast<float>(renderHeight);
}

// A camera controller's embedded base camera keeps the aspect it projects
// with; the engine copies that camera into the live view every frame, so the
// controller aspect and its projection matrix must follow the render size.
struct CameraAspectUpdate {
    bool valid = false;
    bool changed = false;
    float aspect = 0.0f;
};

inline CameraAspectUpdate ComputeCameraAspectUpdate(int renderWidth, int renderHeight,
                                                    float currentAspect) {
    CameraAspectUpdate out;
    const float aspect = ComputeViewAspect(renderWidth, renderHeight);
    if (!(aspect > 0.0f) || !std::isfinite(aspect)) return out;
    out.valid = true;
    out.aspect = aspect;
    out.changed = !(std::isfinite(currentAspect) && currentAspect == aspect);
    return out;
}

}  // namespace enginefixes
