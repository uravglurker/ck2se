// Pure high-DPI policy helpers: gui_scale math, the DPI-awareness fallback
// order and the verified-awareness outcome policy. No Windows or engine
// dependencies so the core test drives them offline.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>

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

// The OS display scaling factor of a monitor (100% = 96 DPI, 150% = 144 DPI,
// 200% = 192 DPI). Invalid DPI values normalize to 96 (factor 1.0).
inline float DisplayScaleFactor(int dpi) {
    return static_cast<float>(NormalizeDpi(dpi)) / static_cast<float>(kDefaultDpi);
}

// Automatic UI scale is the effective gui_scale derived from the monitor's OS
// scaling; it needs both the process DPI awareness and the Graphics hook that
// high_dpi installs, and the auto_scale setting itself. With high_dpi=false the
// process stays vanilla and auto_scale is inactive; with auto_scale=false
// high_dpi still makes the process DPI aware and captures the game window but
// the user gui_scale is left untouched.
inline bool IsAutoScaleActive(bool highDpi, bool autoScale) { return highDpi && autoScale; }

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

// The launcher window is created at a fixed logical 1000x600 (not resizable)
// with a stack-local GraphicsSettings and no user gui_scale. Launcher scaling
// keeps that logical size and raises the render size and gui_scale by the OS
// display factor, clamped to the monitor work area, so the same layout is drawn
// at native pixels. A scale of 1.0 leaves the vanilla launcher untouched.
inline constexpr int kLauncherLogicalWidth = 1000;
inline constexpr int kLauncherLogicalHeight = 600;
inline constexpr float kLauncherMaxScaleDefault = 3.0f;

struct LauncherScaleResult {
    float scale = 1.0f;
    float raw = 1.0f;
    int dpi = kDefaultDpi;
    int percent = kDpiScalePercentDefault;
    int logicalWidth = kLauncherLogicalWidth;
    int logicalHeight = kLauncherLogicalHeight;
    int physicalWidth = kLauncherLogicalWidth;
    int physicalHeight = kLauncherLogicalHeight;
    int workWidth = 0;
    int workHeight = 0;
    bool maxClamped = false;
    bool fitClamped = false;
    bool apply = false;
};

// Launcher effective scale = clamp(dpi/96 * percent/100, 1.0, maxScale),
// rounded down to 0.001 and further capped so the physical window fits the
// work area (a fit cap below 1.0 leaves the launcher vanilla). The physical
// size is round(logical * scale). A work area of zero or less skips the fit.
inline LauncherScaleResult ComputeLauncherScale(int dpi, int percent, float maxScale,
                                                 int logicalWidth, int logicalHeight,
                                                 int workWidth, int workHeight) {
    LauncherScaleResult out;
    if (logicalWidth <= 0 || logicalHeight <= 0) {
        logicalWidth = kLauncherLogicalWidth;
        logicalHeight = kLauncherLogicalHeight;
    }
    if (percent <= 0) percent = kDpiScalePercentDefault;
    if (!std::isfinite(maxScale) || maxScale < 1.0f) maxScale = 1.0f;
    out.dpi = NormalizeDpi(dpi);
    out.percent = percent;
    out.logicalWidth = logicalWidth;
    out.logicalHeight = logicalHeight;
    out.physicalWidth = logicalWidth;
    out.physicalHeight = logicalHeight;
    out.workWidth = workWidth;
    out.workHeight = workHeight;

    const double combined = (static_cast<double>(out.dpi) / kDefaultDpi) *
                            (static_cast<double>(percent) / 100.0);
    out.raw = static_cast<float>(combined);
    double value = combined;
    if (value < 1.0) value = 1.0;
    if (value > maxScale) {
        value = maxScale;
        out.maxClamped = true;
    }
    if (workWidth > 0 && workHeight > 0) {
        const double fitWidth = static_cast<double>(workWidth) / logicalWidth;
        const double fitHeight = static_cast<double>(workHeight) / logicalHeight;
        const double fit = fitWidth < fitHeight ? fitWidth : fitHeight;
        if (value > fit) {
            value = fit;
            out.fitClamped = true;
        }
    }
    value = std::floor(value * kDpiScaleRounding) / kDpiScaleRounding;
    if (value < 1.0) value = 1.0;
    out.scale = static_cast<float>(value);
    if (out.scale <= 1.0f) return out;

    int width = static_cast<int>(std::lround(static_cast<double>(logicalWidth) * value));
    int height = static_cast<int>(std::lround(static_cast<double>(logicalHeight) * value));
    if (width < 1) width = 1;
    if (height < 1) height = 1;
    if (workWidth > 0 && workHeight > 0) {
        if (width > workWidth) width = workWidth;
        if (height > workHeight) height = workHeight;
    }
    out.physicalWidth = width;
    out.physicalHeight = height;
    out.apply = width != logicalWidth || height != logicalHeight;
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

// Real awareness after the attempt. Values mirror the Windows enums:
// awareness 0 unaware, 1 system, 2 per-monitor; -1 means the query failed.
struct DpiAwarenessQueryApi {
    long (*getProcessDpiAwareness)(void* process, int* awareness) = nullptr;
    void* (*getThreadDpiAwarenessContext)() = nullptr;
    int (*getAwarenessFromDpiAwarenessContext)(void* context) = nullptr;
    int (*areDpiAwarenessContextsEqual)(void* context, void* reference) = nullptr;
    bool (*isProcessDpiAware)() = nullptr;
};

struct DpiActualAwareness {
    bool queried = false;
    bool aware = false;
    bool processQueryOk = false;
    int processAwareness = -1;
    bool contextQueried = false;
    int contextAwareness = -1;
    bool contextPerMonitorV2 = false;
    bool isProcessDpiAwareQueried = false;
    bool isProcessDpiAware = false;
};

inline DpiActualAwareness QueryActualDpiAwareness(const DpiAwarenessQueryApi& api) {
    DpiActualAwareness out;
    if (api.getProcessDpiAwareness != nullptr) {
        int awareness = -1;
        void* const currentProcess = reinterpret_cast<void*>(static_cast<std::intptr_t>(-1));
        if (api.getProcessDpiAwareness(currentProcess, &awareness) == 0 && awareness >= 0 &&
            awareness <= 2) {
            out.processQueryOk = true;
            out.processAwareness = awareness;
        }
    }
    if (api.getThreadDpiAwarenessContext != nullptr &&
        api.getAwarenessFromDpiAwarenessContext != nullptr) {
        void* const context = api.getThreadDpiAwarenessContext();
        if (context != nullptr) {
            const int awareness = api.getAwarenessFromDpiAwarenessContext(context);
            if (awareness >= 0 && awareness <= 2) {
                out.contextQueried = true;
                out.contextAwareness = awareness;
                if (api.areDpiAwarenessContextsEqual != nullptr) {
                    void* const v2 = reinterpret_cast<void*>(
                        static_cast<std::intptr_t>(kDpiAwarenessContextPerMonitorV2));
                    out.contextPerMonitorV2 =
                        api.areDpiAwarenessContextsEqual(context, v2) != 0;
                }
            }
        }
    }
    if (api.isProcessDpiAware != nullptr) {
        out.isProcessDpiAwareQueried = true;
        out.isProcessDpiAware = api.isProcessDpiAware();
    }
    // Only the process/thread awareness query can verify awareness; the legacy
    // IsProcessDPIAware answer is logged but never trusted as verification.
    out.queried = out.processQueryOk || out.contextQueried;
    if (out.processQueryOk) {
        out.aware = out.processAwareness >= 1;
    } else if (out.contextQueried) {
        out.aware = out.contextAwareness >= 1;
    }
    return out;
}

// AppCompatFlags\Layers entries: the value name is the full image path and the
// data is a space-separated flag string such as "~ DPIUNAWARE".
struct CompatLayerEntry {
    std::string imagePath;
    std::string flags;
};

struct CompatLayerMatch {
    bool found = false;
    std::string imagePath;
    std::string flags;
    std::string location;
};

inline char AsciiUpper(char c) {
    return (c >= 'a' && c <= 'z') ? static_cast<char>(c - 'a' + 'A') : c;
}

inline std::string NormalizeCompatPath(const std::string& path) {
    std::string out;
    out.reserve(path.size());
    for (char c : path) {
        if (c == '\0') break;
        if (c == '/') c = '\\';
        out.push_back(AsciiUpper(c));
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

inline bool CompatFlagsDisableHighDpi(const std::string& flags) {
    std::string upper;
    upper.reserve(flags.size());
    for (char c : flags) {
        if (c == '\0') break;
        upper.push_back(AsciiUpper(c));
    }
    std::size_t i = 0;
    while (i < upper.size()) {
        while (i < upper.size() && (upper[i] == ' ' || upper[i] == '\t')) ++i;
        const std::size_t start = i;
        while (i < upper.size() && upper[i] != ' ' && upper[i] != '\t') ++i;
        if (i == start) break;
        const std::string token = upper.substr(start, i - start);
        if (token.rfind("DPIUNAWARE", 0) == 0) return true;
        if (token == "DPI") {
            std::size_t next = i;
            while (next < upper.size() && (upper[next] == ' ' || upper[next] == '\t')) ++next;
            const std::size_t nextStart = next;
            while (next < upper.size() && upper[next] != ' ' && upper[next] != '\t') ++next;
            if (next > nextStart &&
                upper.compare(nextStart, next - nextStart, "UNAWARE") == 0) {
                return true;
            }
        }
    }
    return false;
}

inline CompatLayerMatch FindDpiCompatOverride(const std::string& exePath,
                                              const CompatLayerEntry* entries,
                                              std::size_t count) {
    CompatLayerMatch match;
    if (exePath.empty() || entries == nullptr) return match;
    const std::string normalizedExe = NormalizeCompatPath(exePath);
    if (normalizedExe.empty()) return match;
    for (std::size_t i = 0; i < count; ++i) {
        if (NormalizeCompatPath(entries[i].imagePath) != normalizedExe) continue;
        if (!CompatFlagsDisableHighDpi(entries[i].flags)) continue;
        match.found = true;
        match.imagePath = entries[i].imagePath;
        match.flags = entries[i].flags;
        break;
    }
    return match;
}

enum class DpiAwarenessDecision {
    AlreadyAware,
    PerMonitorV2Verified,
    VerifiedAware,
    AppliedUnverified,
    BlockedByCompatLayer,
    BlockedUnaware,
    Failed,
};

inline DpiAwarenessDecision DecideDpiAwarenessOutcome(const DpiAwarenessResult& attempt,
                                                      const DpiActualAwareness& actual,
                                                      bool compatOverrideFound) {
    const bool unaware = actual.queried && !actual.aware;
    if (attempt.outcome == DpiAwarenessOutcome::AlreadyAware) {
        if (unaware) {
            return compatOverrideFound ? DpiAwarenessDecision::BlockedByCompatLayer
                                       : DpiAwarenessDecision::BlockedUnaware;
        }
        return DpiAwarenessDecision::AlreadyAware;
    }
    if (!actual.queried) {
        if (attempt.outcome == DpiAwarenessOutcome::Failed) {
            return DpiAwarenessDecision::Failed;
        }
        return DpiAwarenessDecision::AppliedUnverified;
    }
    if (unaware) {
        return compatOverrideFound ? DpiAwarenessDecision::BlockedByCompatLayer
                                   : DpiAwarenessDecision::BlockedUnaware;
    }
    if (attempt.outcome == DpiAwarenessOutcome::PerMonitorV2 && actual.contextPerMonitorV2) {
        return DpiAwarenessDecision::PerMonitorV2Verified;
    }
    return DpiAwarenessDecision::VerifiedAware;
}

inline constexpr int kDpiLogInfo = 0;
inline constexpr int kDpiLogWarn = 1;

struct DpiAwarenessLog {
    int level = kDpiLogInfo;
    DpiAwarenessDecision decision = DpiAwarenessDecision::Failed;
    std::string text;
};

struct DpiAwarenessLogInput {
    DpiAwarenessResult attempt;
    DpiActualAwareness actual;
    CompatLayerMatch compat;
    std::string exeName;
};

inline std::string FormatDpiActual(const DpiActualAwareness& actual) {
    char process[24];
    if (actual.processQueryOk) {
        std::snprintf(process, sizeof(process), "%d", actual.processAwareness);
    } else {
        std::snprintf(process, sizeof(process), "unavailable");
    }
    char context[40];
    if (actual.contextQueried) {
        std::snprintf(context, sizeof(context), "%d%s", actual.contextAwareness,
                      actual.contextPerMonitorV2 ? " (per-monitor v2)" : "");
    } else {
        std::snprintf(context, sizeof(context), "unavailable");
    }
    char system[8];
    if (actual.isProcessDpiAwareQueried) {
        std::snprintf(system, sizeof(system), "%d", actual.isProcessDpiAware ? 1 : 0);
    } else {
        std::snprintf(system, sizeof(system), "?");
    }
    char out[200];
    std::snprintf(out, sizeof(out),
                  "GetProcessDpiAwareness=%s, thread_context=%s, IsProcessDPIAware=%s", process,
                  context, system);
    return out;
}

inline DpiAwarenessLog BuildDpiAwarenessLog(const DpiAwarenessLogInput& input) {
    DpiAwarenessLog log;
    const DpiAwarenessResult& attempt = input.attempt;
    const DpiActualAwareness& actual = input.actual;
    log.decision =
        DecideDpiAwarenessOutcome(attempt, actual, input.compat.found);

    char contextDetail[48];
    if (attempt.triedContext) {
        std::snprintf(contextDetail, sizeof(contextDetail), "failed win32 %lu",
                      attempt.contextError);
    } else {
        std::snprintf(contextDetail, sizeof(contextDetail), "unavailable");
    }
    char monitorDetail[48];
    if (attempt.triedMonitor) {
        std::snprintf(monitorDetail, sizeof(monitorDetail), "failed hr 0x%08lX",
                      static_cast<unsigned long>(attempt.monitorResult));
    } else {
        std::snprintf(monitorDetail, sizeof(monitorDetail), "unavailable");
    }
    char systemDetail[48];
    if (attempt.triedSystem) {
        std::snprintf(systemDetail, sizeof(systemDetail), "failed win32 %lu",
                      attempt.systemError);
    } else {
        std::snprintf(systemDetail, sizeof(systemDetail), "unavailable");
    }
    const std::string actualText = FormatDpiActual(actual);
    const std::string exe =
        input.exeName.empty() ? std::string("CK2game.exe") : input.exeName;

    const char* summary = "no awareness call succeeded";
    switch (attempt.outcome) {
        case DpiAwarenessOutcome::PerMonitorV2:
            summary = "SetProcessDpiAwarenessContext(PER_MONITOR_AWARE_V2) reported success";
            break;
        case DpiAwarenessOutcome::PerMonitor:
            summary = "SetProcessDpiAwareness reported success";
            break;
        case DpiAwarenessOutcome::System:
            summary = "SetProcessDPIAware reported success";
            break;
        case DpiAwarenessOutcome::AlreadyAware:
            summary = "no awareness call made";
            break;
        case DpiAwarenessOutcome::Failed:
        default:
            summary = "no awareness call succeeded";
            break;
    }

    char buffer[1536];
    switch (log.decision) {
        case DpiAwarenessDecision::AlreadyAware:
            log.level = kDpiLogInfo;
            std::snprintf(buffer, sizeof(buffer),
                          "dpi: process is already DPI aware - no awareness call made "
                          "(actual: %s)",
                          actualText.c_str());
            break;
        case DpiAwarenessDecision::PerMonitorV2Verified:
            log.level = kDpiLogInfo;
            std::snprintf(buffer, sizeof(buffer),
                          "dpi: per-monitor v2 awareness ok via "
                          "SetProcessDpiAwarenessContext(PER_MONITOR_AWARE_V2) - verified "
                          "(actual: %s)",
                          actualText.c_str());
            break;
        case DpiAwarenessDecision::VerifiedAware:
            log.level = kDpiLogInfo;
            if (attempt.outcome == DpiAwarenessOutcome::PerMonitor) {
                std::snprintf(buffer, sizeof(buffer),
                              "dpi: SetProcessDpiAwarenessContext(PER_MONITOR_AWARE_V2) %s - "
                              "per-monitor awareness ok via SetProcessDpiAwareness - verified "
                              "(actual: %s)",
                              contextDetail, actualText.c_str());
            } else if (attempt.outcome == DpiAwarenessOutcome::System) {
                std::snprintf(buffer, sizeof(buffer),
                              "dpi: SetProcessDpiAwarenessContext(PER_MONITOR_AWARE_V2) %s and "
                              "SetProcessDpiAwareness(PER_MONITOR_DPI_AWARE) %s - system "
                              "awareness ok via SetProcessDPIAware - verified (actual: %s)",
                              contextDetail, monitorDetail, actualText.c_str());
            } else if (attempt.outcome == DpiAwarenessOutcome::PerMonitorV2) {
                std::snprintf(buffer, sizeof(buffer),
                              "dpi: SetProcessDpiAwarenessContext(PER_MONITOR_AWARE_V2) reported "
                              "success but the thread context is not confirmed as per-monitor v2 "
                              "- the process is DPI aware anyway (actual: %s)",
                              actualText.c_str());
            } else {
                std::snprintf(buffer, sizeof(buffer),
                              "dpi: no awareness call succeeded (SetProcessDpiAwarenessContext "
                              "%s, SetProcessDpiAwareness %s, SetProcessDPIAware %s) - the "
                              "process is DPI aware anyway (actual: %s)",
                              contextDetail, monitorDetail, systemDetail, actualText.c_str());
            }
            break;
        case DpiAwarenessDecision::AppliedUnverified:
            log.level = kDpiLogWarn;
            if (attempt.outcome == DpiAwarenessOutcome::PerMonitor) {
                std::snprintf(buffer, sizeof(buffer),
                              "dpi: SetProcessDpiAwareness(PER_MONITOR_DPI_AWARE) reported "
                              "success but the actual process awareness could not be queried "
                              "(actual: %s) - treating awareness as applied but unverified",
                              actualText.c_str());
            } else if (attempt.outcome == DpiAwarenessOutcome::System) {
                std::snprintf(buffer, sizeof(buffer),
                              "dpi: SetProcessDPIAware reported success but the actual process "
                              "awareness could not be queried (actual: %s) - treating awareness "
                              "as applied but unverified",
                              actualText.c_str());
            } else {
                std::snprintf(buffer, sizeof(buffer),
                              "dpi: SetProcessDpiAwarenessContext(PER_MONITOR_AWARE_V2) reported "
                              "success but the actual process awareness could not be queried "
                              "(actual: %s) - treating awareness as applied but unverified",
                              actualText.c_str());
            }
            break;
        case DpiAwarenessDecision::BlockedByCompatLayer: {
            log.level = kDpiLogWarn;
            const std::string location =
                input.compat.location.empty()
                    ? std::string("HKCU\\Software\\Microsoft\\Windows NT\\CurrentVersion\\"
                                  "AppCompatFlags\\Layers")
                    : input.compat.location;
            std::snprintf(buffer, sizeof(buffer),
                          "dpi: process is still DPI unaware (actual: %s) after the awareness "
                          "attempt (%s) - found DPI compatibility override \"%s\" for %s in "
                          "%s; clear \"Disable display scaling on high DPI settings\" in %s "
                          "Properties -> Compatibility -> Change high DPI settings and restart "
                          "the game - high-DPI mode is inactive until then",
                          actualText.c_str(), summary, input.compat.flags.c_str(), exe.c_str(),
                          location.c_str(), exe.c_str());
            break;
        }
        case DpiAwarenessDecision::BlockedUnaware:
            log.level = kDpiLogWarn;
            std::snprintf(buffer, sizeof(buffer),
                          "dpi: process is still DPI unaware (actual: %s) after the awareness "
                          "attempt (%s) - no DPI compatibility override was found for %s in "
                          "HKCU or HKLM\\Software\\Microsoft\\Windows NT\\CurrentVersion\\"
                          "AppCompatFlags\\Layers; clear \"Disable display scaling on high DPI "
                          "settings\" in %s Properties -> Compatibility -> Change high DPI "
                          "settings and restart the game - high-DPI mode is inactive until then",
                          actualText.c_str(), summary, exe.c_str(), exe.c_str());
            break;
        case DpiAwarenessDecision::Failed:
        default:
            log.level = kDpiLogWarn;
            std::snprintf(buffer, sizeof(buffer),
                          "dpi: no awareness call succeeded (SetProcessDpiAwarenessContext %s, "
                          "SetProcessDpiAwareness %s, SetProcessDPIAware %s) - continuing without "
                          "a change (actual: %s)%s",
                          contextDetail, monitorDetail, systemDetail, actualText.c_str(),
                          (actual.queried && !actual.aware)
                              ? " - high-DPI mode is inactive until awareness applies"
                              : "");
            break;
    }
    buffer[sizeof(buffer) - 1] = '\0';
    log.text = buffer;
    return log;
}

}  // namespace enginefixes
