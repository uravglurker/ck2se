// Pure view geometry, stacking and URL rules shared by the CK2UI engine and its
// game-free unit tests. No Windows, WebView2 or STL boundary types here.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ck2ui {

enum : std::uint32_t {
    kAvailabilityStarting = 0,
    kAvailabilityAvailable = 1,
    kAvailabilityUnavailable = 2,
};

enum : std::uint32_t {
    kZModeAuto = 0,
    kZModeHardcodedTop = 1,
    kZModeHardcodedBottom = 2,
};

enum : std::uint32_t {
    kAnchorNone = 0,
    kAnchorLeftOrTop = 1,
    kAnchorRightOrBottom = 2,
    kAnchorStretch = 3,
    kAnchorCenter = 4,
};

struct Rect {
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::int32_t width = 0;
    std::int32_t height = 0;
};

struct Size {
    std::int32_t width = 0;
    std::int32_t height = 0;
};

inline bool IsEmpty(const Rect& rect) { return rect.width <= 0 || rect.height <= 0; }
inline bool IsEmpty(const Size& size) { return size.width <= 0 || size.height <= 0; }
inline bool operator==(const Rect& a, const Rect& b) {
    return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height;
}
inline bool operator!=(const Rect& a, const Rect& b) { return !(a == b); }

int ClampInt(int value, int minimum, int maximum);
int FloorHalf(int value);

// The game's UI scale (Graphics gui_scale): one UI (CSS) pixel is `scale`
// backbuffer pixels. Values outside this band are treated as unavailable.
constexpr double kMinUiScale = 0.5;
constexpr double kMaxUiScale = 4.0;

// Logical view geometry to physical backbuffer pixels, and a physical backbuffer
// span back to the largest logical span it covers.
int ScaleToPhysical(int logical, double scale);
int ScaleToLogicalSpan(int physical, double scale);
Rect ScaleRectToPhysical(const Rect& rect, double scale);

// Size clamped to [minWidth..maxWidth] x [minHeight..maxHeight]; empty in, empty out.
Rect ClampSizeToBounds(const Rect& rect, int minWidth, int minHeight, int maxWidth,
                       int maxHeight);
// Size clamped, then position and size clamped to the client area when it is known.
Rect ClampRectToClient(const Rect& rect, const Size& client, int minWidth, int minHeight,
                       int maxWidth, int maxHeight);
// Centered 320 x 240 default inside a known client area, or empty before known.
Rect DefaultCenteredRect(const Size& client);

struct AnchorMargins {
    int left = 0;
    int right = 0;
    int top = 0;
    int bottom = 0;
};

struct AnchorSeedState {
    bool hasSeed = false;
    Rect seedRect{};
    AnchorMargins margins{};
    bool marginsReady = false;
};

// Captures edge margins from an explicit rect seed (size clamped to bounds).
AnchorMargins CaptureAnchorMargins(const Rect& seed, const Size& client,
                                   std::uint32_t horizontalAnchor,
                                   std::uint32_t verticalAnchor, int minWidth, int minHeight,
                                   int maxWidth, int maxHeight);

// Seeds anchors from an explicit rect. Margins are captured now when the client is
// known, otherwise the first EnsureAnchorMargins call captures them from seedRect.
AnchorSeedState MakeAnchorSeed(const Rect& requested, const Size& client,
                               std::uint32_t horizontalAnchor,
                               std::uint32_t verticalAnchor, int minWidth, int minHeight,
                               int maxWidth, int maxHeight);
bool EnsureAnchorMargins(AnchorSeedState& seed, const Size& client,
                         std::uint32_t horizontalAnchor, std::uint32_t verticalAnchor,
                         int minWidth, int minHeight, int maxWidth, int maxHeight);

// Pure capture policy shared by the browser host and tests: the controller must be
// visible before capture starts, and Hide/resize/visibility changes stop capture.
bool ShouldShowController(bool controllerReady, bool controllerVisible, bool wantVisible,
                          bool failed);
bool ShouldStartCapture(bool controllerReady, bool controllerVisible, bool wantVisible,
                        bool failed, bool captureItemReady, bool captureStarted);

// Computes the anchored rect for the new client size; caller clamps afterwards.
Rect ComputeAnchoredRect(const Rect& baseline, const Size& client,
                         std::uint32_t horizontalAnchor, std::uint32_t verticalAnchor,
                         int minWidth, int minHeight, int maxWidth, int maxHeight,
                         const AnchorMargins& margins);

struct StackEntry {
    std::uint64_t id = 0;
    std::uint32_t band = kZModeAuto;
    bool pinned = false;
    std::int32_t z = 0;
    std::uint64_t lastActiveSeq = 0;
    std::uint64_t createSeq = 0;
};

// Sorts bottom to top by (band, pinned, z or lastActiveSeq, createSeq).
void SortDrawOrder(std::vector<StackEntry>& entries);

bool RectContains(const Rect& rect, int x, int y);

struct HitView {
    std::uint64_t id = 0;
    StackEntry order{};
    Rect rect{};
    bool interactive = false;
};

// Returns the id of the topmost interactive view containing (x, y), or 0.
std::uint64_t HitTestTopmost(std::vector<HitView> views, int x, int y);

// Keyboard capture eligibility: interactive, visible, live document, KeyboardCapture enabled.
bool KeyboardEligible(bool alive, bool configured, bool visible, bool hasDocument,
                      bool clickThrough, bool keyboardCapture);

// Bridge message limits and JSON checks: type 1..64 chars, JSON value <= maxBytes.
bool IsValidMessageType(const std::string& type);
bool IsValidJsonText(const std::string& text, std::size_t maxBytes);

// Navigation and resource URL policy for the local loopback origin.
bool IsAllowedTopNavigation(const std::string& origin, const std::string& modId,
                            const std::string& uri);
bool IsAllowedFrameNavigation(const std::string& origin, const std::string& uri);
bool IsAllowedResourceUrl(const std::string& origin, const std::string& uri);

// Host->page event routing: queue until the controller/webview and navigation are
// ready; a failed view only accepts a best-effort closing notice when it still has a
// webview.
enum class PageEventAction {
    Drop,
    Queue,
    Post,
};
PageEventAction PlanPageEvent(bool failed, bool hasWebview, bool navigationDone,
                              bool closingEvent);

// Host listener origin validation: http://127.0.0.1:<1..65535> only.
bool IsLoopbackOrigin(const char* origin);

struct SourceResult {
    bool ok = false;
    std::string relative;
    std::string url;
    std::string reason;
};

// Validates a local source path (or an absolute URL already under the owning mod's UI
// root) and builds the served URL under the loopback origin.
SourceResult ResolveLocalSource(const std::string& origin, const std::string& modId,
                                const std::string& source);
bool IsSafeRelativeSource(const std::string& path);
std::string PercentEncodePath(const std::string& path);

}  // namespace ck2ui
