// Pure keybind core shared by the CK2KEYBIND plugin and its game-free tests:
// chord grammar, action table model, binding overrides, conflict computation,
// JSON persistence model, custom action registry, capture and dispatch state.
#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "ck2keybind_abi.h"
#include "ck2keybind_action_table.h"

namespace ck2keybind {

enum : std::uint32_t {
    kLogInfo = 0,
    kLogWarn = 1,
    kLogError = 2,
};

using LogSink = void (*)(std::uint32_t level, const char* text);

void SetLogSink(LogSink sink);
void Log(std::uint32_t level, const char* format, ...);

enum ModifierBits : std::uint8_t {
    kModCtrl = 1u << 0,
    kModAlt = 1u << 1,
    kModShift = 1u << 2,
    kModGui = 1u << 3,
};

struct KeyChord {
    std::uint32_t scancode = 0;
    std::uint8_t modifiers = 0;

    bool IsEmpty() const { return scancode == 0 && modifiers == 0; }
    bool operator==(const KeyChord& other) const {
        return scancode == other.scancode && modifiers == other.modifiers;
    }
    bool operator!=(const KeyChord& other) const { return !(*this == other); }
};

struct ParseResult {
    std::uint32_t result = kCk2KeybindResult_Ok;
    KeyChord chord{};
    std::string canonical;
    std::string error;
};

// Max chord text length in bytes accepted by ParseChord (canonical chords are far shorter).
inline constexpr std::size_t kMaxChordBytes = 48;
inline constexpr std::size_t kMaxConfigBytes = 64u * 1024u;
inline constexpr const char* kDefaultToggleChord = "F10";
inline constexpr std::size_t kMaxCustomActions = 64;
inline constexpr std::size_t kMaxActionIdBytes = 63;
inline constexpr std::size_t kMaxLabelBytes = 95;

const char* KeyNameForScancode(std::uint32_t scancode);
bool ScancodeForKeyName(const std::string& name, std::uint32_t* out);

// Parses and validates a canonical chord string. "" is a valid unbound chord.
ParseResult ParseChord(const std::string& text);
// Formats a non-empty, supported chord with no GUI modifier in canonical order.
std::string FormatChord(const KeyChord& chord);
// Validates a composed chord (scancode vocabulary and modifier rules).
std::uint32_t ValidateChord(const KeyChord& chord, std::string* error);

struct ActionRecord {
    std::string id;
    std::string group;
    std::string label;
    std::string defaultChord;
    std::string property;
    std::string source;
    std::uint32_t kind = kCk2KeybindKind_Gui;
    bool divergent = false;
    std::uint16_t declarationCount = 0;
    std::uint16_t firstDeclaration = 0;
    std::uint16_t groupPathCount = 0;
    std::uint16_t firstGroupPath = 0;
    bool hasOverride = false;
    KeyChord overrideChord{};
    std::string overrideChordText;
};

struct ConflictGroup {
    std::string chord;
    std::vector<std::string> actionIds;
};

enum class DispatchPrimary {
    Unclaimed = 0,
    Toggle = 1,
    MenuSwallowed = 2,
    Capture = 3,
    Engine = 4,
    Custom = 5,
    Gui = 6,
};

struct DispatchOutcome {
    bool consumed = false;
    bool toggle = false;
    bool toggleUnconsumed = false;
    bool repeatIgnored = false;
    bool swallowed = false;
    bool captureHandled = false;
    bool needsCarrier = false;
    std::uint32_t captureResult = kCk2KeybindCapture_Chosen;
    DispatchPrimary primary = DispatchPrimary::Unclaimed;
    std::vector<std::string> engineActionIds;
    std::vector<std::string> customActionIds;
    std::vector<std::string> guiActionIds;
};

class Core {
  public:
    Core();

    std::size_t ActionCount() const { return actions_.size(); }
    const ActionRecord& ActionAt(std::size_t index) const { return actions_[index]; }
    int FindAction(const std::string& id) const;
    std::string CurrentChordString(std::size_t index) const;
    std::string EffectiveDeclarationChordString(std::size_t actionIndex,
                                               std::size_t declarationIndex) const;
    std::size_t DeclarationCount(std::size_t actionIndex) const;
    const action_table::Declaration& DeclarationAt(std::size_t actionIndex,
                                                    std::size_t declarationIndex) const;
    std::vector<std::string> GroupPaths(std::size_t actionIndex) const;
    bool IsOverride(std::size_t index) const { return actions_[index].hasOverride; }
    std::vector<ConflictGroup> Conflicts() const;
    void FillActionInfo(std::size_t index, Ck2KeybindActionInfo* out) const;

    std::uint32_t SetChord(const std::string& actionId, const std::string& chord,
                           std::string* error);
    std::uint32_t ResetChord(const std::string& actionId, std::string* error);
    std::uint32_t ResetAll(std::string* error);

    const std::string& ToggleChordString() const { return toggleChordText_; }
    KeyChord ToggleChordValue() const { return toggleChord_; }

    std::string SerializeConfig() const;
    // Loads a version-1 keybinds.json payload. Missing files produce defaults
    // silently; oversize, malformed or future-version payloads are awaited by tests.
    void LoadConfigText(const std::string& text, bool exists, bool oversize,
                        bool* leaveFileUntouched);

    bool SetCallbacks(const Ck2KeybindCallbacks* callbacks);
    bool CallbacksReadyForCustom() const;
    void NotifyBindingsChanged();

    std::uint8_t MenuOpen() const { return menuOpen_ ? 1 : 0; }
    std::uint8_t SetMenuOpen(bool open);
    bool Capturing() const { return !capturingActionId_.empty(); }
    const std::string& CapturingActionId() const { return capturingActionId_; }
    std::uint32_t BeginCapture(const std::string& actionId, std::string* error);
    void CancelCapture();
    std::uint32_t CaptureChord(const KeyChord& chord, std::string* error, bool* finished);

    DispatchOutcome DispatchKeyDown(const KeyChord& chord, bool repeat, std::string* error);

    std::uint32_t RegisterCustomAction(const std::string& id, const std::string& modId,
                                       const std::string& label, const std::string& defaultChord,
                                       std::string* error);

    const std::map<std::string, std::string>& Overrides() const { return overrides_; }

  private:
    bool ActionMatchesChord(std::size_t index, const KeyChord& chord) const;
    void ApplyOverride(std::size_t index, const std::string& canonical);
    void ClearOverride(std::size_t index);
    std::string FirstOwner(const std::string& id) const;

    std::vector<ActionRecord> actions_;
    std::map<std::string, std::string> overrides_;
    KeyChord toggleChord_{};
    std::string toggleChordText_;
    bool menuOpen_ = false;
    std::string capturingActionId_;
    bool toggleNoCallbackLogged_ = false;
    Ck2KeybindCallbacks callbacks_{};
};

}  // namespace ck2keybind
