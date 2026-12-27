// Pure refresh-rate helpers: rational conversion, candidate selection, rate
// range validation and the apply/post-init decisions. No Windows or engine
// dependencies so the core test drives them offline.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace enginefixes {

inline constexpr int kMinValidRefreshRate = 1;
inline constexpr int kMaxValidRefreshRate = 1000;
// The pump re-reads the window monitor's rate at most this often so a display
// mode change on the same monitor is picked up without querying every frame.
inline constexpr int kRefreshPollMs = 1000;

inline bool IsValidRefreshRate(int hz) {
    return hz >= kMinValidRefreshRate && hz <= kMaxValidRefreshRate;
}

// Converts a DISPLAYCONFIG_RATIONAL-style numerator/denominator to the nearest
// whole Hz (for example 59973/1000 -> 60 and 164991/1000 -> 165). Returns 0 when
// the rational is empty or the rounded rate falls outside 1..1000 Hz.
inline int RefreshRateFromRational(std::uint32_t numerator, std::uint32_t denominator) {
    if (numerator == 0 || denominator == 0) return 0;
    const double hz = static_cast<double>(numerator) / static_cast<double>(denominator);
    if (!std::isfinite(hz)) return 0;
    if (hz < 0.5 || hz > static_cast<double>(kMaxValidRefreshRate) + 0.499) return 0;
    const int rounded = static_cast<int>(hz + 0.5);
    return IsValidRefreshRate(rounded) ? rounded : 0;
}

enum class RefreshSource {
    None,
    QueryDisplayConfigPath,
    QueryDisplayConfigMode,
    EnumDisplay,
    Override,
};

inline const char* RefreshSourceName(RefreshSource source) {
    switch (source) {
        case RefreshSource::QueryDisplayConfigPath:
            return "QueryDisplayConfig(path)";
        case RefreshSource::QueryDisplayConfigMode:
            return "QueryDisplayConfig(mode)";
        case RefreshSource::EnumDisplay:
            return "EnumDisplaySettings";
        case RefreshSource::Override:
            return "override";
        case RefreshSource::None:
        default:
            return "none";
    }
}

struct RefreshCandidate {
    std::uint32_t numerator = 0;
    std::uint32_t denominator = 0;
    RefreshSource source = RefreshSource::None;
};

struct RefreshSelection {
    int hz = 0;
    std::uint32_t numerator = 0;
    std::uint32_t denominator = 0;
    RefreshSource source = RefreshSource::None;

    bool valid() const { return IsValidRefreshRate(hz); }
};

// First valid candidate in the given priority order wins (the plugin passes the
// active path refresh rational, then the target mode vSync rational, then the
// EnumDisplaySettings integer, then the test override when set).
inline RefreshSelection SelectRefreshRate(const RefreshCandidate* candidates, std::size_t count) {
    RefreshSelection out;
    if (candidates == nullptr) return out;
    for (std::size_t i = 0; i < count; ++i) {
        const int hz =
            RefreshRateFromRational(candidates[i].numerator, candidates[i].denominator);
        if (IsValidRefreshRate(hz)) {
            out.hz = hz;
            out.numerator = candidates[i].numerator;
            out.denominator = candidates[i].denominator;
            out.source = candidates[i].source;
            return out;
        }
    }
    return out;
}

// An integer-Hz source (EnumDisplaySettingsEx, test override) as a rational
// candidate (numerator = hz, denominator = 1).
inline RefreshCandidate RefreshCandidateFromHz(int hz, RefreshSource source) {
    RefreshCandidate candidate;
    if (hz > 0) {
        candidate.numerator = static_cast<std::uint32_t>(hz);
        candidate.denominator = 1;
    }
    candidate.source = source;
    return candidate;
}

enum class RefreshApplyDecision {
    Off,
    NoReading,
    UnsupportedFullscreenMode,
    ApplyWindowed,
    ApplyFullscreen,
};

// Windowed and borderless never hand the setting to D3D9 device creation, so
// any valid monitor rate is applied. Fullscreen passes it on as
// D3DPRESENT_PARAMETERS.FullScreen_RefreshRateInHz, so the rate only applies
// when the monitor lists the configured resolution at that rate; otherwise the
// user value is left untouched instead of risking the engine's desktop
// fallback.
inline RefreshApplyDecision DecideRefreshApply(bool autoRefreshRate, bool haveValidRate,
                                               bool fullscreen,
                                               bool fullscreenModeSupported) {
    if (!autoRefreshRate) return RefreshApplyDecision::Off;
    if (!haveValidRate) return RefreshApplyDecision::NoReading;
    if (fullscreen && !fullscreenModeSupported) {
        return RefreshApplyDecision::UnsupportedFullscreenMode;
    }
    return fullscreen ? RefreshApplyDecision::ApplyFullscreen
                      : RefreshApplyDecision::ApplyWindowed;
}

inline bool RefreshApplyWritesSetting(RefreshApplyDecision decision) {
    return decision == RefreshApplyDecision::ApplyWindowed ||
           decision == RefreshApplyDecision::ApplyFullscreen;
}

enum class RefreshRuntimeDecision {
    NoReading,
    UnsupportedFullscreenMode,
    KeepFullscreenValue,
    Apply,
};

// Runtime (settle / pump poll) decision. Windowed and borderless follow any
// valid monitor rate. Fullscreen applies the same mode-list gate as boot and
// never overwrites a valid fullscreen setting that differs from the monitor
// reading: in fullscreen settings+0x54 is the device mode Graphics::Init
// resolved (including a rate the boot mode-list check refused and the engine
// then resolved itself), so the running device mode is kept.
inline RefreshRuntimeDecision DecideRuntimeRefresh(bool haveValidRate, bool fullscreen,
                                                   bool fullscreenModeSupported,
                                                   bool hasValidCurrentSetting,
                                                   int currentSettingHz, int readingHz) {
    if (!haveValidRate) return RefreshRuntimeDecision::NoReading;
    if (fullscreen) {
        if (!fullscreenModeSupported) return RefreshRuntimeDecision::UnsupportedFullscreenMode;
        if (hasValidCurrentSetting && currentSettingHz != readingHz) {
            return RefreshRuntimeDecision::KeepFullscreenValue;
        }
    }
    return RefreshRuntimeDecision::Apply;
}

// Graphics::Init ends by writing the effective refresh into settings+0x54: 0 in
// windowed/borderless (the present parameters leave Refresh at 0) and the
// resolved fullscreen rate. After the constructor returns the plugin re-applies
// the desired rate only when the engine left 0; a non-zero fullscreen value the
// engine resolved is kept (it is the mode the device actually uses).
struct RefreshPostInitDecision {
    bool writeDesired = false;
    bool keepEngineValue = false;
};

inline RefreshPostInitDecision DecideRefreshAfterGraphicsInit(bool fullscreen, int engineValue,
                                                              int desiredHz) {
    RefreshPostInitDecision out;
    if (!IsValidRefreshRate(desiredHz)) return out;
    if (!fullscreen) {
        out.writeDesired = true;
        return out;
    }
    if (IsValidRefreshRate(engineValue)) {
        out.keepEngineValue = true;
        return out;
    }
    out.writeDesired = true;
    return out;
}

}  // namespace enginefixes
