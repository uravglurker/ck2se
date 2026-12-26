// Pure resizable-window helpers: no Windows or engine dependencies so the core
// test covers the stretch math offline.
#pragma once

#include <cmath>

namespace enginefixes {

// Tracks the window client size sampled once per pump frame. The first non-zero
// sample only seeds it, a zero sample (minimized) is ignored and repeated samples
// of the same size yield no change.
struct ResizeTracker {
    bool seeded = false;
    int width = 0;
    int height = 0;

    bool Update(int clientWidth, int clientHeight) {
        if (clientWidth <= 0 || clientHeight <= 0) return false;
        if (!seeded) {
            seeded = true;
            width = clientWidth;
            height = clientHeight;
            return false;
        }
        if (clientWidth == width && clientHeight == height) return false;
        width = clientWidth;
        height = clientHeight;
        return true;
    }

    void Reset() {
        seeded = false;
        width = 0;
        height = 0;
    }
};

// Maps one client-pixel coordinate axis into the fixed startup render space,
// rounded and clamped to the render bounds.
inline int RemapAxisToRender(int value, int clientExtent, int renderExtent) {
    const double scaled = static_cast<double>(value) *
                          (static_cast<double>(renderExtent) / static_cast<double>(clientExtent));
    long long rounded = std::llround(scaled);
    if (rounded < 0) rounded = 0;
    const long long last = static_cast<long long>(renderExtent) - 1;
    if (rounded > last) rounded = last;
    return static_cast<int>(rounded);
}

// Stretch mode: the window is a viewer for the fixed startup backbuffer, so the
// cursor position must follow the stretched image. A minimized window (zero client
// extent) or equal sizes leave the coordinates untouched.
inline void RemapMouseToRender(int* x, int* y, int clientWidth, int clientHeight,
                               int renderWidth, int renderHeight) {
    if (x == nullptr || y == nullptr) return;
    if (clientWidth <= 0 || clientHeight <= 0) return;
    if (renderWidth <= 0 || renderHeight <= 0) return;
    if (clientWidth == renderWidth && clientHeight == renderHeight) return;
    *x = RemapAxisToRender(*x, clientWidth, renderWidth);
    *y = RemapAxisToRender(*y, clientHeight, renderHeight);
}

}  // namespace enginefixes
