// Pure EngineFixes edge-pan helpers: the map camera's edge bounding box and
// the focused-window focus gate, plus the client-pointer mapping decision.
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

// The camera's cursor edge test compares the pointer against four int32 fields
// at camera+0xac4..0xad0: left, top, right, bottom. FUN_140620170 (CK2AL id
// 11748) writes them once from Graphics+0x1d8/+0x1dc at view construction; the
// fields are exactly a 16-byte rect, anchored at 0,0 and sized to the render
// surface. The camera update (CK2AL id 11749) reads them every frame, so they
// must follow the live render size after a resize or UI rebuild.
struct EdgeBounds {
    int left = 0;
    int top = 0;
    int right = 0;
    int bottom = 0;
};

inline constexpr int kMaxEdgeExtent = 32768;

inline bool ComputeEdgeBounds(int renderWidth, int renderHeight, EdgeBounds* out) {
    if (out == nullptr) return false;
    if (renderWidth < 1 || renderHeight < 1 || renderWidth > kMaxEdgeExtent ||
        renderHeight > kMaxEdgeExtent) {
        return false;
    }
    out->left = 0;
    out->top = 0;
    out->right = renderWidth;
    out->bottom = renderHeight;
    return true;
}

// The engine's windowed mouse getter maps GetCursorPos through
// GetWindowRect(GetActiveWindow) with hard-coded border/caption offsets
// (`left + 4`, `caption + frame + top`). A maximized window's rect starts off
// the monitor (its resize border is outside the visible client), so the left
// screen edge maps to a positive client x and never reaches the 2 px left edge
// test. The plugin instead maps the hardware cursor through ScreenToClient on
// the game window whenever the engine's active-window cursor branch applies;
// every failure falls back to the original getter.
inline bool ShouldUseClientPointer(bool activeFlagSet, bool haveWindow, bool haveCursor,
                                   bool clientMapped) {
    return activeFlagSet && haveWindow && haveCursor && clientMapped;
}

}  // namespace enginefixes
