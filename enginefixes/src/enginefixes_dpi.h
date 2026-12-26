// Pure high-DPI policy helpers: gui_scale math and the DPI-awareness fallback
// order. No Windows or engine dependencies so the core test drives them offline.
#pragma once

#include <cmath>
#include <cstdint>

namespace enginefixes {

inline constexpr int kDefaultDpi = 96;
// Windows reports 0 on failure and real displays stay well inside this band.
inline constexpr int kMinValidDpi = 48;
inline constexpr int kMaxValidDpi = 960;
inline constexpr int kMinLogicalWidth = 1024;
inline constexpr int kMinLogicalHeight = 720;
inline constexpr int kDpiScalePercentDefault = 100;
inline constexpr int kDpiScalePercentMin = 25;
inline constexpr int kDpiScalePercentMax = 400;
inline constexpr int kDpiScaleRounding = 1000;

inline bool IsValidDpi(int dpi) { return dpi >= kMinValidDpi && dpi <= kMaxValidDpi; }

inline int NormalizeDpi(int dpi) { return IsValidDpi(dpi) ? dpi : kDefaultDpi; }

enum class DpiSource {
    Window,
    Monitor,
    Default,
};

struct DpiChoice {
    int dpi = kDefaultDpi;
    DpiSource source = DpiSource::Default;
};

// Picks the window DPI when usable, then the monitor DPI, then 96.
inline DpiChoice ChooseDpi(int windowDpi, int monitorDpi) {
    if (IsValidDpi(windowDpi)) return DpiChoice{windowDpi, DpiSource::Window};
    if (IsValidDpi(monitorDpi)) return DpiChoice{monitorDpi, DpiSource::Monitor};
    return DpiChoice{kDefaultDpi, DpiSource::Default};
}

struct GuiScaleResult {
    float scale = 1.0f;
    float user = 1.0f;
    int dpi = kDefaultDpi;
    int percent = kDpiScalePercentDefault;
    float raw = 1.0f;
    float minScale = 1.0f;
    float maxScale = 3.0f;
    float logicalCap = 0.0f;
    int renderWidth = 0;
    int renderHeight = 0;
    bool minClamped = false;
    bool maxClamped = false;
    bool capApplied = false;
    bool capHeldAtMin = false;
};

// Effective scale = clamp(user * dpi/96 * percent/100, minScale, maxScale),
// then capped so render/minLogical stays >= 1. The cap never drops below
// minScale; a render size of zero or less means unknown and skips the cap.
inline GuiScaleResult ComputeGuiScale(float user, int dpi, int percent, float minScale,
                                      float maxScale, int minLogicalWidth, int minLogicalHeight,
                                      int renderWidth, int renderHeight) {
    GuiScaleResult out;
    if (!std::isfinite(user) || user <= 0.0f) user = 1.0f;
    if (!std::isfinite(minScale) || minScale <= 0.0f) minScale = 1.0f;
    if (!std::isfinite(maxScale) || maxScale < minScale) maxScale = minScale;
    const int normalizedDpi = NormalizeDpi(dpi);

    out.user = user;
    out.dpi = normalizedDpi;
    out.percent = percent;
    out.minScale = minScale;
    out.maxScale = maxScale;
    out.renderWidth = renderWidth;
    out.renderHeight = renderHeight;

    const double combined = static_cast<double>(user) *
                            (static_cast<double>(normalizedDpi) / kDefaultDpi) *
                            (static_cast<double>(percent) / 100.0);
    out.raw = static_cast<float>(combined);

    double value = combined;
    if (value < minScale) {
        value = minScale;
        out.minClamped = true;
    }
    if (value > maxScale) {
        value = maxScale;
        out.maxClamped = true;
    }

    if (renderWidth > 0 && renderHeight > 0 && minLogicalWidth > 0 && minLogicalHeight > 0) {
        const double capWidth = static_cast<double>(renderWidth) / minLogicalWidth;
        const double capHeight = static_cast<double>(renderHeight) / minLogicalHeight;
        const double cap = capWidth < capHeight ? capWidth : capHeight;
        out.logicalCap = static_cast<float>(cap);
        if (value > cap) {
            out.capApplied = true;
            if (cap < minScale) {
                out.capHeldAtMin = true;
                value = minScale;
            } else {
                value = cap;
            }
        }
    }

    value = std::round(value * kDpiScaleRounding) / kDpiScaleRounding;
    double upperBound = maxScale;
    if (out.capApplied && !out.capHeldAtMin) {
        const double capFloor =
            std::floor(static_cast<double>(out.logicalCap) * kDpiScaleRounding) /
            kDpiScaleRounding;
        if (capFloor < upperBound) upperBound = capFloor;
    }
    if (upperBound < minScale) upperBound = minScale;
    if (value < minScale) value = minScale;
    if (value > upperBound) value = upperBound;
    if (out.capHeldAtMin) value = minScale;
    out.scale = static_cast<float>(value);
    return out;
}

// DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 is the pseudo-handle -4 and
// PROCESS_PER_MONITOR_DPI_AWARE is 2 in the Win32 headers.
inline constexpr std::intptr_t kDpiAwarenessContextPerMonitorV2 = -4;
inline constexpr int kProcessPerMonitorDpiAware = 2;

struct DpiAwarenessApi {
    bool (*isProcessDpiAware)() = nullptr;
    bool (*setProcessDpiAwarenessContext)(std::intptr_t context) = nullptr;
    long (*setProcessDpiAwareness)(int awareness) = nullptr;
    bool (*setProcessDPIAware)() = nullptr;
    unsigned long (*getLastError)() = nullptr;
};

enum class DpiAwarenessOutcome {
    AlreadyAware,
    PerMonitorV2,
    PerMonitor,
    System,
    Failed,
};

struct DpiAwarenessResult {
    DpiAwarenessOutcome outcome = DpiAwarenessOutcome::Failed;
    unsigned long contextError = 0;
    long monitorResult = 0;
    unsigned long systemError = 0;
    bool triedContext = false;
    bool triedMonitor = false;
    bool triedSystem = false;
};

// Tries every available awareness call in order (PMv2, then PM, then system)
// and stops at the first that succeeds; an already-aware process is untouched.
inline DpiAwarenessResult ApplyDpiAwareness(const DpiAwarenessApi& api) {
    DpiAwarenessResult result;
    if (api.isProcessDpiAware != nullptr && api.isProcessDpiAware()) {
        result.outcome = DpiAwarenessOutcome::AlreadyAware;
        return result;
    }
    if (api.setProcessDpiAwarenessContext != nullptr) {
        result.triedContext = true;
        if (api.setProcessDpiAwarenessContext(kDpiAwarenessContextPerMonitorV2)) {
            result.outcome = DpiAwarenessOutcome::PerMonitorV2;
            return result;
        }
        if (api.getLastError != nullptr) result.contextError = api.getLastError();
    }
    if (api.setProcessDpiAwareness != nullptr) {
        result.triedMonitor = true;
        result.monitorResult = api.setProcessDpiAwareness(kProcessPerMonitorDpiAware);
        if (result.monitorResult == 0) {
            result.outcome = DpiAwarenessOutcome::PerMonitor;
            return result;
        }
    }
    if (api.setProcessDPIAware != nullptr) {
        result.triedSystem = true;
        if (api.setProcessDPIAware()) {
            result.outcome = DpiAwarenessOutcome::System;
            return result;
        }
        if (api.getLastError != nullptr) result.systemError = api.getLastError();
    }
    result.outcome = DpiAwarenessOutcome::Failed;
    return result;
}

}  // namespace enginefixes
