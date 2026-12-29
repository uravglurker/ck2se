#include "ck2ui_core.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstddef>

#include <nlohmann/json.hpp>

namespace ck2ui {
namespace {

bool IsHexDigit(char c) {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

int HexValue(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return c - 'A' + 10;
}

bool ContainsBadPathChar(const std::string& text) {
    for (char c : text) {
        if (c == '\\' || c == ':' || c == '?' || c == '#' || c == '\0' || c == '\r' ||
            c == '\n') {
            return true;
        }
    }
    return false;
}

bool PercentDecode(const std::string& input, std::string* out) {
    out->clear();
    out->reserve(input.size());
    for (std::size_t i = 0; i < input.size(); ++i) {
        const char c = input[i];
        if (c != '%') {
            out->push_back(c);
            continue;
        }
        if (i + 2 >= input.size() || !IsHexDigit(input[i + 1]) || !IsHexDigit(input[i + 2])) {
            return false;
        }
        const int value = (HexValue(input[i + 1]) << 4) | HexValue(input[i + 2]);
        out->push_back(static_cast<char>(value));
        i += 2;
    }
    return true;
}

bool SegmentsSafe(const std::string& path) {
    bool any = false;
    std::size_t start = 0;
    while (start <= path.size()) {
        const std::size_t slash = path.find('/', start);
        const std::string segment =
            slash == std::string::npos ? path.substr(start) : path.substr(start, slash - start);
        if (segment.empty() || segment == "..") return false;
        if (segment != ".") any = true;
        if (slash == std::string::npos) break;
        start = slash + 1;
    }
    return any;
}

bool StartsWith(const std::string& text, const std::string& prefix) {
    return text.size() >= prefix.size() && text.compare(0, prefix.size(), prefix) == 0;
}

void AppendEncodedByte(std::string& out, unsigned char byte) {
    static const char kHex[] = "0123456789ABCDEF";
    out.push_back('%');
    out.push_back(kHex[byte >> 4]);
    out.push_back(kHex[byte & 15]);
}

}  // namespace

int ClampInt(int value, int minimum, int maximum) {
    if (value < minimum) return minimum;
    if (value > maximum) return maximum;
    return value;
}

int FloorHalf(int value) {
    if (value >= 0) return value / 2;
    return -((-value + 1) / 2);
}

int ScaleToPhysical(int logical, double scale) {
    if (logical <= 0 || !(scale > 0.0)) return logical > 0 ? 1 : 0;
    return static_cast<int>(std::lround(static_cast<double>(logical) * scale));
}

int ScaleToLogicalSpan(int physical, double scale) {
    if (physical <= 0 || !(scale > 0.0)) return 0;
    return static_cast<int>(std::floor(static_cast<double>(physical) / scale + 1e-6));
}

Rect ScaleRectToPhysical(const Rect& rect, double scale) {
    Rect out{};
    out.x = static_cast<int>(std::lround(static_cast<double>(rect.x) * scale));
    out.y = static_cast<int>(std::lround(static_cast<double>(rect.y) * scale));
    out.width = ScaleToPhysical(rect.width, scale);
    out.height = ScaleToPhysical(rect.height, scale);
    return out;
}

Rect ClampSizeToBounds(const Rect& rect, int minWidth, int minHeight, int maxWidth,
                       int maxHeight) {
    if (rect.width <= 0 || rect.height <= 0) return Rect{};
    Rect out = rect;
    out.width = ClampInt(rect.width, minWidth, maxWidth);
    out.height = ClampInt(rect.height, minHeight, maxHeight);
    return out;
}

Rect DefaultCenteredRect(const Size& client) {
    if (IsEmpty(client)) return Rect{};
    const int width = ClampInt(320, 0, client.width);
    const int height = ClampInt(240, 0, client.height);
    if (width <= 0 || height <= 0) return Rect{};
    Rect rect{};
    rect.width = width;
    rect.height = height;
    rect.x = ClampInt(FloorHalf(client.width - width), 0, client.width - width);
    rect.y = ClampInt(FloorHalf(client.height - height), 0, client.height - height);
    return rect;
}

Rect ClampRectToClient(const Rect& rect, const Size& client, int minWidth, int minHeight,
                       int maxWidth, int maxHeight) {
    Rect bounds = ClampSizeToBounds(rect, minWidth, minHeight, maxWidth, maxHeight);
    if (IsEmpty(bounds)) return Rect{};
    if (IsEmpty(client)) return bounds;
    const int width = ClampInt(bounds.width, 0, client.width);
    const int height = ClampInt(bounds.height, 0, client.height);
    if (width <= 0 || height <= 0) return Rect{};
    Rect out{};
    out.width = width;
    out.height = height;
    out.x = ClampInt(bounds.x, 0, client.width - width);
    out.y = ClampInt(bounds.y, 0, client.height - height);
    return out;
}

AnchorMargins CaptureAnchorMargins(const Rect& seed, const Size& client,
                                   std::uint32_t horizontalAnchor,
                                   std::uint32_t verticalAnchor, int minWidth, int minHeight,
                                   int maxWidth, int maxHeight) {
    AnchorMargins margins{};
    const Rect bounds = ClampSizeToBounds(seed, minWidth, minHeight, maxWidth, maxHeight);
    if (horizontalAnchor == kAnchorLeftOrTop || horizontalAnchor == kAnchorRightOrBottom ||
        horizontalAnchor == kAnchorStretch) {
        margins.left = std::max(0, bounds.x);
        margins.right = std::max(0, client.width - bounds.x - bounds.width);
    }
    if (verticalAnchor == kAnchorLeftOrTop || verticalAnchor == kAnchorRightOrBottom ||
        verticalAnchor == kAnchorStretch) {
        margins.top = std::max(0, bounds.y);
        margins.bottom = std::max(0, client.height - bounds.y - bounds.height);
    }
    return margins;
}

AnchorSeedState MakeAnchorSeed(const Rect& requested, const Size& client,
                               std::uint32_t horizontalAnchor,
                               std::uint32_t verticalAnchor, int minWidth, int minHeight,
                               int maxWidth, int maxHeight) {
    AnchorSeedState seed;
    seed.hasSeed = true;
    seed.seedRect = requested;
    seed.marginsReady = false;
    if (!IsEmpty(client)) {
        seed.margins = CaptureAnchorMargins(requested, client, horizontalAnchor, verticalAnchor,
                                            minWidth, minHeight, maxWidth, maxHeight);
        seed.marginsReady = true;
    }
    return seed;
}

bool EnsureAnchorMargins(AnchorSeedState& seed, const Size& client,
                         std::uint32_t horizontalAnchor, std::uint32_t verticalAnchor,
                         int minWidth, int minHeight, int maxWidth, int maxHeight) {
    if (!seed.hasSeed) return false;
    if (!seed.marginsReady && !IsEmpty(client)) {
        seed.margins = CaptureAnchorMargins(seed.seedRect, client, horizontalAnchor,
                                            verticalAnchor, minWidth, minHeight, maxWidth,
                                            maxHeight);
        seed.marginsReady = true;
    }
    return seed.marginsReady;
}

bool ShouldShowController(bool controllerReady, bool controllerVisible, bool wantVisible,
                          bool failed) {
    return controllerReady && wantVisible && !failed && !controllerVisible;
}

bool ShouldStartCapture(bool controllerReady, bool controllerVisible, bool wantVisible,
                        bool failed, bool captureItemReady, bool captureStarted) {
    return controllerReady && controllerVisible && wantVisible && !failed && captureItemReady &&
           !captureStarted;
}

Rect ComputeAnchoredRect(const Rect& baseline, const Size& client,
                         std::uint32_t horizontalAnchor, std::uint32_t verticalAnchor,
                         int minWidth, int minHeight, int maxWidth, int maxHeight,
                         const AnchorMargins& margins) {
    const int widthSeed = baseline.width > 0 ? baseline.width : maxWidth;
    const int heightSeed = baseline.height > 0 ? baseline.height : maxHeight;
    int width = ClampInt(widthSeed, minWidth, maxWidth);
    int height = ClampInt(heightSeed, minHeight, maxHeight);
    int x = baseline.x;
    int y = baseline.y;

    switch (horizontalAnchor) {
        case kAnchorNone:
            break;
        case kAnchorCenter:
            x = FloorHalf(client.width - width);
            break;
        case kAnchorLeftOrTop:
            x = margins.left;
            break;
        case kAnchorRightOrBottom:
            x = client.width - margins.right - width;
            break;
        case kAnchorStretch:
            width = ClampInt(std::max(0, client.width - margins.left - margins.right), minWidth,
                             maxWidth);
            x = margins.left;
            break;
        default:
            break;
    }

    switch (verticalAnchor) {
        case kAnchorNone:
            break;
        case kAnchorCenter:
            y = FloorHalf(client.height - height);
            break;
        case kAnchorLeftOrTop:
            y = margins.top;
            break;
        case kAnchorRightOrBottom:
            y = client.height - margins.bottom - height;
            break;
        case kAnchorStretch:
            height = ClampInt(std::max(0, client.height - margins.top - margins.bottom),
                              minHeight, maxHeight);
            y = margins.top;
            break;
        default:
            break;
    }

    Rect raw{};
    raw.x = x;
    raw.y = y;
    raw.width = width;
    raw.height = height;
    return ClampRectToClient(raw, client, minWidth, minHeight, maxWidth, maxHeight);
}

void SortDrawOrder(std::vector<StackEntry>& entries) {
    std::sort(entries.begin(), entries.end(), [](const StackEntry& a, const StackEntry& b) {
        auto band = [](std::uint32_t mode) {
            if (mode == kZModeHardcodedBottom) return 0;
            if (mode == kZModeHardcodedTop) return 2;
            return 1;
        };
        const int bandA = band(a.band);
        const int bandB = band(b.band);
        if (bandA != bandB) return bandA < bandB;
        const int pinnedA = a.pinned ? 1 : 0;
        const int pinnedB = b.pinned ? 1 : 0;
        if (pinnedA != pinnedB) return pinnedA < pinnedB;
        if (a.band == kZModeAuto) {
            if (a.lastActiveSeq != b.lastActiveSeq) return a.lastActiveSeq < b.lastActiveSeq;
        } else if (a.z != b.z) {
            return a.z < b.z;
        }
        return a.createSeq < b.createSeq;
    });
}

bool RectContains(const Rect& rect, int x, int y) {
    return rect.width > 0 && rect.height > 0 && x >= rect.x && y >= rect.y &&
           x < rect.x + rect.width && y < rect.y + rect.height;
}

std::uint64_t HitTestTopmost(std::vector<HitView> views, int x, int y) {
    std::vector<StackEntry> orders;
    orders.reserve(views.size());
    for (const HitView& view : views) orders.push_back(view.order);
    SortDrawOrder(orders);
    for (auto it = orders.rbegin(); it != orders.rend(); ++it) {
        for (const HitView& view : views) {
            if (view.order.id != it->id) continue;
            if (view.interactive && RectContains(view.rect, x, y)) return view.id;
            break;
        }
    }
    return 0;
}

bool KeyboardEligible(bool alive, bool configured, bool visible, bool hasDocument,
                      bool clickThrough, bool keyboardCapture) {
    return alive && configured && visible && hasDocument && !clickThrough && keyboardCapture;
}

bool IsValidMessageType(const std::string& type) {
    if (type.empty() || type.size() > 64) return false;
    for (unsigned char c : type) {
        if (c < 0x20 || c == 0x7f) return false;
    }
    return true;
}

bool IsValidJsonText(const std::string& text, std::size_t maxBytes) {
    if (text.size() > maxBytes) return false;
    const auto parsed = nlohmann::json::parse(text, nullptr, false);
    return !parsed.is_discarded();
}

bool IsAllowedTopNavigation(const std::string& origin, const std::string& modId,
                            const std::string& uri) {
    if (uri == "about:blank") return true;
    const std::string prefix = origin + "/ui/" + modId + "/";
    return uri.size() >= prefix.size() && uri.compare(0, prefix.size(), prefix) == 0;
}

bool IsAllowedFrameNavigation(const std::string& origin, const std::string& uri) {
    if (uri == "about:blank") return true;
    if (StartsWith(uri, "data:") || StartsWith(uri, "blob:")) return true;
    const std::string prefix = origin + "/";
    return StartsWith(uri, prefix);
}

bool IsAllowedResourceUrl(const std::string& origin, const std::string& uri) {
    if (StartsWith(uri, "data:") || StartsWith(uri, "blob:") || StartsWith(uri, "about:")) {
        return true;
    }
    const std::string prefix = origin + "/";
    return StartsWith(uri, prefix);
}

PageEventAction PlanPageEvent(bool failed, bool hasWebview, bool navigationDone,
                              bool closingEvent) {
    if (failed) {
        return (closingEvent && hasWebview) ? PageEventAction::Post : PageEventAction::Drop;
    }
    if (!hasWebview || !navigationDone) return PageEventAction::Queue;
    return PageEventAction::Post;
}

bool IsLoopbackOrigin(const char* origin) {
    if (origin == nullptr) return false;
    constexpr const char* kPrefix = "http://127.0.0.1:";
    constexpr std::size_t kPrefixLength = 17;
    if (std::char_traits<char>::length(origin) < kPrefixLength + 1) return false;
    for (std::size_t i = 0; i < kPrefixLength; ++i) {
        if (origin[i] != kPrefix[i]) return false;
    }
    const char* port = origin + kPrefixLength;
    if (*port == '\0') return false;
    std::uint32_t value = 0;
    int digits = 0;
    while (*port != '\0') {
        if (*port < '0' || *port > '9' || digits >= 5) return false;
        value = value * 10u + static_cast<std::uint32_t>(*port - '0');
        ++digits;
        ++port;
    }
    return digits > 0 && value >= 1 && value <= 65535;
}

bool IsSafeRelativeSource(const std::string& path) {
    if (path.empty()) return false;
    if (path[0] == '/' || path[0] == '\\') return false;
    if (ContainsBadPathChar(path)) return false;
    std::string decoded;
    if (!PercentDecode(path, &decoded)) return false;
    if (decoded.empty() || ContainsBadPathChar(decoded)) return false;
    return SegmentsSafe(path) && SegmentsSafe(decoded);
}

std::string PercentEncodePath(const std::string& path) {
    std::string out;
    out.reserve(path.size() + 16);
    for (std::size_t i = 0; i < path.size(); ++i) {
        const unsigned char byte = static_cast<unsigned char>(path[i]);
        const bool unreserved =
            (byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z') ||
            (byte >= '0' && byte <= '9') || byte == '-' || byte == '.' || byte == '_' ||
            byte == '~' || byte == '/';
        if (unreserved) {
            out.push_back(static_cast<char>(byte));
            continue;
        }
        if (byte == '%' && i + 2 < path.size() && IsHexDigit(path[i + 1]) &&
            IsHexDigit(path[i + 2])) {
            out.push_back('%');
            out.push_back(path[i + 1]);
            out.push_back(path[i + 2]);
            i += 2;
            continue;
        }
        AppendEncodedByte(out, byte);
    }
    return out;
}

SourceResult ResolveLocalSource(const std::string& origin, const std::string& modId,
                                const std::string& source) {
    SourceResult result;
    if (source.empty()) {
        result.reason = "the source is empty";
        return result;
    }
    std::string relative = source;
    if (source.find("://") != std::string::npos) {
        if (origin.empty()) {
            result.reason = "no listener origin is set";
            return result;
        }
        const std::string prefix = origin + "/ui/" + modId + "/";
        if (!StartsWith(source, prefix)) {
            result.reason = "the source is not under the mod's UI root";
            return result;
        }
        relative = source.substr(prefix.size());
    }
    if (!IsSafeRelativeSource(relative)) {
        result.reason = "the source is not a relative path under the mod's UI root";
        return result;
    }
    if (origin.empty()) {
        result.reason = "no listener origin is set";
        return result;
    }
    result.relative = relative;
    result.url = origin + "/ui/" + PercentEncodePath(modId) + "/" + PercentEncodePath(relative);
    result.ok = true;
    return result;
}

}  // namespace ck2ui
