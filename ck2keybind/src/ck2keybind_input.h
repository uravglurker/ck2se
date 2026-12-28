// Pure game-free input front end for CK2KEYBIND: raw SDL event tracking, modifier
// folding, chord/descriptor resolution, matcher decisions, capture/menu gates, pan
// planning and keyboard-state views. The Windows/SDL hook glue lives in
// ck2keybind_hooks.cpp and ck2keybind_dispatch.cpp.
#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "ck2keybind_core.h"

namespace ck2keybind {

inline constexpr std::size_t kSdlScancodeCount = 512;

// Synthetic input limits and hold timing (pump ticks, never sleeps).
inline constexpr std::size_t kMaxInjectTextBytes = 1024;
inline constexpr std::size_t kMaxSyntheticHolds = 32;
inline constexpr std::uint32_t kSyntheticTapTicks = 2;
inline constexpr std::size_t kMaxMouseClicks = 8;
inline constexpr int kMaxMouseWheelDelta = 32;
inline constexpr std::size_t kMaxMouseEvents = 20;

inline constexpr std::uint32_t kSdlMouseMotionEvent = 0x400;
inline constexpr std::uint32_t kSdlMouseButtonDownEvent = 0x401;
inline constexpr std::uint32_t kSdlMouseButtonUpEvent = 0x402;
inline constexpr std::uint32_t kSdlMouseWheelEvent = 0x403;

// SDL button state bits (SDL_BUTTON_LMASK/MMASK/RMASK) and SDL button numbers.
inline constexpr std::uint8_t kMouseMaskLeft = 1;
inline constexpr std::uint8_t kMouseMaskMiddle = 2;
inline constexpr std::uint8_t kMouseMaskRight = 4;
inline constexpr std::uint8_t kSdlButtonLeft = 1;
inline constexpr std::uint8_t kSdlButtonMiddle = 2;
inline constexpr std::uint8_t kSdlButtonRight = 3;

struct MouseInjectRequest {
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::uint32_t action = 0;  // Ck2KeybindMouseAction: Move 0, Click 1, Down 2, Up 3, Wheel 4
    std::uint32_t button = 0;  // Ck2KeybindMouseButton: Left 0, Right 1, Middle 2
    std::uint32_t clicks = 1;
    std::int32_t delta = 0;
};

struct MouseEventSpec {
    std::uint32_t type = 0;
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::int32_t xrel = 0;
    std::int32_t yrel = 0;
    std::int32_t delta = 0;    // SDL wheel y (notches)
    std::uint8_t sdlButton = 0;
    std::uint8_t state = 0;    // 1 pressed, 0 released
    std::uint8_t clicks = 0;
    std::uint8_t buttonsMask = 0;
};

struct MouseEventPlan {
    MouseEventSpec events[kMaxMouseEvents];
    std::size_t count = 0;
    std::uint8_t heldAfter = 0;
};

// True/false and an error text for an invalid mouse action, button, clicks or delta.
bool ValidateMouseInject(const MouseInjectRequest& request, std::string* error);

std::uint8_t SdlButtonFromOrdinal(std::uint32_t button);
std::uint8_t MouseMaskFromOrdinal(std::uint32_t button);

// x,y are client/render pixels: [0,width) x [0,height).
bool MouseInRenderBounds(std::int32_t x, std::int32_t y, std::int32_t width, std::int32_t height);

// Builds the ordered SDL mouse events for one injection: a leading motion event at x,y
// (hover routing and the pump's double-click reset), then the action events. heldBefore is
// the simulated held-button mask; heldAfter is the resulting mask.
void PlanMouseEvents(const MouseInjectRequest& request, bool pointerActive,
                     std::int32_t previousX, std::int32_t previousY, std::uint8_t heldBefore,
                     MouseEventPlan* out);

struct SyntheticPointerState {
    bool active = false;
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::uint8_t held = 0;
    void Clear() {
        active = false;
        held = 0;
    }
};

// Resolves a synthetic key name: case-insensitive chord-vocabulary names (F10, ESCAPE,
// SPACE, LEFT, PAGE_UP, a-z, 0-9, MINUS, ...). A single letter names the physical key;
// modifiers are separate. False for empty, non-ASCII, unknown or over-long names.
bool InjectKeyNameToScancode(const std::string& name, std::uint32_t* out);

// True when the key emits SDL_TEXTINPUT under the modifier bits (kMod*), with the UTF-8
// text the event carries (US layout; Shift picks the shifted glyph; Ctrl/Alt/Gui emit no
// text, matching SDL).
bool InjectKeyText(std::uint32_t scancode, std::uint8_t modifiers, std::string* out);

// Splits UTF-8 into one string per Unicode codepoint. False for empty text, NUL or
// malformed UTF-8 (overlong, surrogate, truncated, out of range).
bool SplitUtf8Codepoints(const std::string& text, std::vector<std::string>* out);

// SDL2 SDL_Keymod bits (left/right folded) to chord modifier bits. Caps/Num lock
// bits are deliberately not mapped: they never form part of a chord.
std::uint8_t FoldSdlModifiers(std::uint16_t mod);
// Folds the seven/eight modifier scancodes (224..231) from a raw SDL state array.
std::uint8_t FoldStateModifiers(const std::uint8_t* keys);
bool IsModifierScancode(std::uint32_t scancode);

using CharToScancodeFn = std::uint32_t (*)(std::uint32_t keycode);

// Live control descriptor: int code at +0 and byte is_character at +4. The
// guiButton keeps the plain pair at +0x9C/+0xA0 and priority at +0xA4/+0xA8; the
// checkbox keeps the same pair shape at +0x124/+0x128 and +0x12C/+0x130.
struct KeyDescriptor {
    std::int32_t code = 0;
    std::uint8_t isCharacter = 0;
};

// Maps a live control descriptor to the chord it represents (named SDLK code or
// single character through the layout's char->scancode resolver). False when the
// descriptor is unbound or outside the chord vocabulary.
bool DescriptorToChord(const KeyDescriptor& descriptor, CharToScancodeFn charMap,
                       KeyChord* out);

// Resolves the element name a shortcut control is declared with. The live
// control keeps an MSVC std::string at +0x10, but window-child controls leave
// that copy empty and carry the .gui name on the definition object at +0x30
// (std::string at definition+0x10). Reads the live name first, then the
// definition name. False when neither holds a usable name.
bool ReadElementName(const void* control, char* out, std::size_t capacity);

// Case-insensitive GUI action lookup by live element name and property.
struct GuiNameMap {
    struct Entry {
        int shortcut = -1;
        int priority = -1;
    };
    std::map<std::string, Entry> byName;

    void Build(const Core& core);
    bool Contains(const char* elementName) const;
    int Find(const char* elementName, const char* property) const;
};

struct MatcherDecision {
    bool match = false;
    KeyDescriptor synthetic{};
    int actionIndex = -1;
};

enum class MatcherMode {
    kPassOriginal = 0,
    kSuppress = 1,
    kCarrier = 2,
};

// Chooses what a matcher detour does before any chord comparison: mouse and hover
// events always reach the original matcher; raw key events never reach a table
// control; the carrier reaches table controls only; the open menu blocks keys.
MatcherMode DecideMatcherMode(bool carrierActive, bool eventIsKey, bool tableControl,
                              bool menuOpen);

// Decides whether a table control's action matches the pending carrier chord.
// With an override the action's override is compared; without one the control's
// own descriptor-derived chord is compared. Pass 1 (guiButton priority pass)
// only considers the priority descriptor; pass 0 considers plain then priority.
// The checkbox matcher has no pass flag and uses the plain-then-priority order.
MatcherDecision DecideCarrierMatch(const Core& core, const GuiNameMap& names,
                                   const char* elementName, const KeyDescriptor& plain,
                                   const KeyDescriptor& priority, const KeyChord& pending,
                                   bool priorityPass, bool checkbox,
                                   CharToScancodeFn charMap);

// Effective chord for an engine (or custom) action: override when present, else
// the parsed default chord. False when the action is unbound.
bool EngineActionChord(const Core& core, int actionIndex, KeyChord* out);

enum class RawEventKind {
    KeyDown = 0,
    KeyUp = 1,
    TextInput = 2,
    TextEditing = 3,
};

struct RawKeyEvent {
    RawEventKind kind = RawEventKind::KeyDown;
    std::uint32_t scancode = 0;
    std::uint16_t mod = 0;
    bool repeat = false;
};

struct EventOutcome {
    bool swallow = false;
    bool pushCarrier = false;
    KeyChord carrierChord{};
    DispatchPrimary primary = DispatchPrimary::Unclaimed;
};

enum PanDirection : int {
    kPanUp = 0,
    kPanDown = 1,
    kPanLeft = 2,
    kPanRight = 3,
    kPanDirections = 4,
};

inline constexpr const char* kPanActionIds[kPanDirections] = {
    "engine.camera.up", "engine.camera.down", "engine.camera.left", "engine.camera.right"};

// Arrow scancodes/syms for the four directions (SDL_SCANCODE_UP/DOWN/LEFT/RIGHT).
inline constexpr std::uint32_t kArrowScancode[kPanDirections] = {82, 81, 80, 79};
inline constexpr std::int32_t kArrowSym[kPanDirections] = {
    0x40000052,  // SDLK_UP
    0x40000051,  // SDLK_DOWN
    0x40000050,  // SDLK_LEFT
    0x4000004F,  // SDLK_RIGHT
};

inline bool IsPanArrowScancode(std::uint32_t scancode) {
    for (int d = 0; d < kPanDirections; ++d) {
        if (kArrowScancode[d] == scancode) return true;
    }
    return false;
}

struct PanEvent {
    bool down = false;
    int direction = 0;
};

struct PanPlan {
    PanEvent events[kPanDirections];
    std::size_t count = 0;
};

struct SyntheticRelease {
    std::uint32_t scancode = 0;
    std::uint8_t modifiers = 0;
};

enum class CarrierDispatch {
    kNormal = 0,
    kCarrierWithChord = 1,
    kCarrierStale = 2,
};

struct FrontEndCounters {
    std::uint64_t keyDown = 0;
    std::uint64_t keyUp = 0;
    std::uint64_t text = 0;
    std::uint64_t swallowed = 0;
    std::uint64_t menuSwallowed = 0;
    std::uint64_t textSwallowed = 0;
    std::uint64_t claimed = 0;
    std::uint64_t repeatIgnored = 0;
    std::uint64_t toggle = 0;
    std::uint64_t capture = 0;
    std::uint64_t gui = 0;
    std::uint64_t carriers = 0;
    std::uint64_t custom = 0;
    std::uint64_t engineTaps = 0;
    std::uint64_t panDown = 0;
    std::uint64_t panUp = 0;
    std::uint64_t carrierDispatches = 0;
    std::uint64_t carrierStaleDrops = 0;
};

class InputFrontEnd {
  public:
    InputFrontEnd() = default;
    explicit InputFrontEnd(Core* core) : core_(core) {}

    void Reset(Core* core);

    // Processes one raw SDL event (already filtered for injected events by the glue).
    EventOutcome ProcessEvent(const RawKeyEvent& event);

    // Per-frame pan planner against the real SDL key state.
    PanPlan PlanPan(const std::uint8_t* realKeys, bool menuOpen);

    // Builds the 512-byte SDL_GetKeyboardState view: zeros while the menu is open,
    // hidden claimed/toggle scancodes cleared, active pan arrows presented held.
    void BuildView(const std::uint8_t* realKeys, bool menuOpen, std::uint8_t* outView) const;
    // Real SDL state plus synthetic held keys and their modifier scancodes, without
    // consumed hiding or pan arrows; fed to the pan planner so engine_hold chords
    // (for example camera W/A/S/D) see synthetic holds too.
    void MergeSyntheticState(const std::uint8_t* realKeys, std::uint8_t* outState) const;

    void OnMenuOpenChanged(bool open);

    void QueueCarrier(const KeyChord& chord);
    // Called from SDL_PollEvent when an injected carrier KEYDOWN is polled: the
    // pump enqueues that GUI key event into the root queue, drained by 22700 -> 22702.
    void OnInjectedCarrierPolled();
    // Called at 22702 entry. A carrier-looking key event (type 1, code 0x45,
    // is_character 0) with a polled injection consumes one queued carrier and
    // pops the matching pending chord; the chord stays active only until
    // EndDispatch. A real F12 press (no injected carrier pending) is kNormal.
    CarrierDispatch BeginDispatch(bool looksLikeCarrier);
    void EndDispatch();
    // Drops carriers that never reached 22702 (for example a queue cleared
    // between the pump poll and the view tick).
    void ExpireStaleCarriers();
    void DropQueuedCarrierBack();
    bool HasActiveCarrier() const { return activeCarrier_; }
    KeyChord ActiveCarrierChord() const { return activeCarrierChord_; }
    std::size_t PendingCarrierCount() const { return pendingCarriers_.size(); }
    std::size_t QueuedCarrierCount() const { return queuedCarrierKeyDowns_; }

    bool IsKeyHidden(std::uint32_t scancode) const;
    bool PanActive(int direction) const;
    const FrontEndCounters& Counters() const { return counters_; }

    bool ConsumeScreenshotTap();
    bool ConsumeMapExportTap();
    bool HasScreenshotTap() const { return screenshotTap_; }
    bool HasMapExportTap() const { return mapTap_; }

    // Synthetic key holds injected through the ABI: presented held in the keyboard state
    // view and, for a tap, released on a later pump tick. False when the hold table is full.
    bool SyntheticKeyDown(std::uint32_t scancode, std::uint8_t modifiers, bool tap);
    // Removes a synthetic hold; fills modifiersOut with the held modifiers when present.
    bool SyntheticKeyUp(std::uint32_t scancode, std::uint8_t* modifiersOut);
    // Advances the pump-tick clock and returns tap holds due for their KEYUP event.
    void AdvanceSyntheticTick(std::vector<SyntheticRelease>* releases);
    bool IsSyntheticHeld(std::uint32_t scancode) const;
    bool SyntheticHoldModifiers(std::uint32_t scancode, std::uint8_t* modifiersOut) const;
    std::uint8_t SyntheticModifiers() const;
    std::size_t SyntheticHeldCount() const { return syntheticHolds_.size(); }

  private:
    void LogOnce(const std::string& line, std::uint32_t level = kLogInfo);
    void LogActionLine(const std::string& line, std::uint32_t level = kLogInfo);

    Core* core_ = nullptr;
    bool consumedKeys_[kSdlScancodeCount] = {};
    std::uint32_t lastKeyDownScancode_ = 0;
    bool lastKeyDownClaimed_ = false;
    bool screenshotTap_ = false;
    bool mapTap_ = false;
    std::deque<KeyChord> pendingCarriers_;
    std::size_t queuedCarrierKeyDowns_ = 0;
    std::size_t staleCarrierDrops_ = 0;
    bool activeCarrier_ = false;
    KeyChord activeCarrierChord_{};
    bool panActive_[kPanDirections] = {};
    std::uint32_t panBase_[kPanDirections] = {};
    struct SyntheticHold {
        std::uint32_t scancode = 0;
        std::uint8_t modifiers = 0;
        bool tap = false;
        std::uint32_t ticksLeft = 0;
    };
    std::vector<SyntheticHold> syntheticHolds_;
    FrontEndCounters counters_{};
    std::set<std::string> loggedLines_;
};

}  // namespace ck2keybind
