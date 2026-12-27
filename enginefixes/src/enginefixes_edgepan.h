// Pure EngineFixes edge-pan focus gate: decides whether the map camera's
// cursor edge pan must be suppressed on this frame from who owns the
// foreground window and the engine's window-active byte.
#pragma once

#include <cstdint>

namespace enginefixes {

// CK2 3.3.3 gates the camera's cursor edge pan on `window_active_flag` (CK2AL
// data id 202271). The SDL event pump sets that byte on SHOWN/MOVED/MAXIMIZED/
// RESTORED/RESIZED/FOCUS_GAINED and on mouse button down, and clears it only on
// FOCUS_LOST/MINIMIZED. A game window that never receives input focus (started
// in the background) gets no FOCUS_LOST, so the byte stays set and the camera
// update (CK2AL id 11749) reads the global cursor through GetCursorPos and pans
// while the game is unfocused. The SDL keyboard focus state is stale for the
// same reason (SDL 2.0.5 reports the game window as keyboard focused while
// another process owns the foreground), so the focus test is the foreground
// window's process only.
inline bool IsGameForeground(std::uint32_t foregroundProcessId, std::uint32_t gameProcessId) {
    return foregroundProcessId != 0 && foregroundProcessId == gameProcessId;
}

struct EdgePanGateDecision {
    bool clearActiveFlag = false;    // clear window_active_flag around the camera update
    bool restoreActiveFlag = false;  // write the saved byte back after the call
};

// Only clears an unfocused window's stale flag; a focused window runs the
// camera update vanilla and an already-clear byte needs no write.
inline EdgePanGateDecision DecideEdgePanGate(bool enabled, bool focused, bool activeFlagSet) {
    if (!enabled || focused || !activeFlagSet) return EdgePanGateDecision{};
    return EdgePanGateDecision{true, true};
}

}  // namespace enginefixes
