// Pure true-resize helpers: client size clamping, coalesced resize
// scheduling, and the render/logical/transform/viewport derivation the engine
// applies in Graphics::Init. No Windows or engine dependencies so the core test
// covers the math offline.
#pragma once

#include <cmath>
#include <cstdint>

namespace enginefixes {

// Engine settings parse floor for a render size (1024x720).
inline constexpr int kMinRenderWidth = 1024;
inline constexpr int kMinRenderHeight = 720;
// A size must be seen unchanged this many pump samples before it is applied.
inline constexpr int kResizeStableSamples = 2;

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
// stability count, and a target that matches the applied size or the last
// failed size is not offered again.
struct ResizeCoordinator {
    bool seeded = false;
    int observedClientWidth = 0;
    int observedClientHeight = 0;
    int targetWidth = 0;
    int targetHeight = 0;
    int stableSamples = 0;
    bool hasApplied = false;
    int appliedWidth = 0;
    int appliedHeight = 0;
    bool hasFailed = false;
    int failedWidth = 0;
    int failedHeight = 0;

    // Returns true when a non-zero client sample was accepted.
    bool Observe(int clientWidth, int clientHeight, int minWidth = kMinRenderWidth,
                 int minHeight = kMinRenderHeight) {
        const Size target = ClampRenderSize(clientWidth, clientHeight, minWidth, minHeight);
        if (target.width <= 0 || target.height <= 0) return false;
        observedClientWidth = clientWidth;
        observedClientHeight = clientHeight;
        if (!seeded) {
            seeded = true;
            targetWidth = target.width;
            targetHeight = target.height;
            stableSamples = 1;
            return true;
        }
        if (target.width == targetWidth && target.height == targetHeight) {
            if (stableSamples < 1000000) ++stableSamples;
            return true;
        }
        targetWidth = target.width;
        targetHeight = target.height;
        stableSamples = 1;
        if (hasFailed && (target.width != failedWidth || target.height != failedHeight)) {
            hasFailed = false;
        }
        return true;
    }

    // True when the latest target is stable and is neither the applied size nor
    // the size of a previous failed reset.
    bool Ready(int requiredSamples = kResizeStableSamples) const {
        if (!seeded || stableSamples < requiredSamples) return false;
        if (hasApplied && targetWidth == appliedWidth && targetHeight == appliedHeight) {
            return false;
        }
        if (hasFailed && targetWidth == failedWidth && targetHeight == failedHeight) {
            return false;
        }
        return true;
    }

    void MarkApplied(int width, int height) {
        hasApplied = true;
        appliedWidth = width;
        appliedHeight = height;
        hasFailed = false;
    }

    void MarkFailed(int width, int height) {
        hasFailed = true;
        failedWidth = width;
        failedHeight = height;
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

}  // namespace enginefixes
