#include "ck2ui_internal.h"

#include <windows.h>

#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include <nlohmann/json.hpp>
#include <vector>

namespace ck2ui {
namespace {

std::atomic<LogSink> g_logSink{nullptr};

}  // namespace

void SetLogSink(LogSink sink) { g_logSink.store(sink, std::memory_order_release); }

void Log(std::uint32_t level, const char* format, ...) {
    LogSink sink = g_logSink.load(std::memory_order_acquire);
    if (sink == nullptr || format == nullptr) return;
    char text[1024];
    va_list args;
    va_start(args, format);
    const int written = std::vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    if (written < 0) return;
    text[sizeof(text) - 1] = '\0';
    sink(level, text);
}

namespace engine {
namespace {

struct View;
struct GameEvent {
    enum class Kind {
        Availability,
        ClientArea,
        Shown,
        Ready,
        Message,
        Closed,
        Failed,
        Keyboard,
        Geometry,
        ViewRequest,
    };
    Kind kind = Kind::Shown;
    Ck2UiView* view = nullptr;
    std::uint64_t document = 0;
    std::uint32_t value = 0;
    std::int32_t width = 0;
    std::int32_t height = 0;
    Ck2UiRect rect{};
    std::string text;
    std::string json;
};

struct View {
    std::string modId;
    std::string viewId;
    std::string source = "index.html";
    bool alive = false;
    bool configured = false;
    bool visible = false;
    bool hasDocument = false;
    std::uint64_t document = 0;
    std::uint64_t readyEventDocument = 0;
    std::uint32_t state = kCk2UiViewState_Registered;

    Rect rect{};
    Rect requested{};
    bool hasExplicitRect = false;
    bool hasGeometrySeed = false;
    int minWidth = 32;
    int minHeight = 32;
    int maxWidth = 4096;
    int maxHeight = 4096;
    double opacity = 1.0;
    int z = 0;
    std::uint32_t zMode = kZModeAuto;
    std::uint32_t horizontalAnchor = kAnchorNone;
    std::uint32_t verticalAnchor = kAnchorNone;
    bool resizable = false;
    bool movable = false;
    bool draggable = false;
    bool tossable = false;
    bool clickThrough = false;
    bool bounceoff = false;
    bool keyboardCapture = true;
    bool pinned = false;
    bool visibleOnStart = false;
    bool audioEnabled = true;
    bool editableFocused = false;
    std::deque<std::pair<std::string, std::string>> pendingOutgoing;

    AnchorSeedState anchor{};
    bool pendingRuntimeAnchorCapture = false;

    std::uint64_t createSeq = 0;
    std::uint64_t lastActiveSeq = 0;
    // Logical viewport size and UI scale of the last viewport sent to the browser.
    std::uint32_t viewportWidth = 0;
    std::uint32_t viewportHeight = 0;
    double viewportScale = 0.0;
};

std::mutex g_mutex;
Ck2UiCallbacks g_callbacks{};
bool g_callbacksSet = false;
std::string g_origin;
std::uint32_t g_availability = kAvailabilityStarting;
std::deque<std::string> g_errorHistory{std::string("the web UI runtime is starting")};
std::wstring g_userDataDirectory;
std::unordered_map<Ck2UiView*, std::shared_ptr<View>> g_views;
std::deque<GameEvent> g_events;
std::uint64_t g_nextOrder = 0;
Size g_backbuffer{};  // physical backbuffer pixels, from Present
Size g_client{};      // logical client area: backbuffer / g_scale
double g_scale = 1.0; // game UI scale: backbuffer pixels per logical UI unit
bool g_runtimeStarted = false;
std::uint32_t g_activeViews = 0;
ViewId g_activeView = nullptr;
ViewId g_keyboardOwner = nullptr;

View* AsView(Ck2UiView* handle) { return reinterpret_cast<View*>(handle); }
Ck2UiView* AsHandle(View* view) { return reinterpret_cast<Ck2UiView*>(view); }

View* FindLocked(Ck2UiView* handle, bool requireAlive = true) {
    auto it = g_views.find(handle);
    if (it == g_views.end()) return nullptr;
    View* view = AsView(handle);
    if (requireAlive && !view->alive) return nullptr;
    return view;
}

void PushEventLocked(GameEvent event) { g_events.push_back(std::move(event)); }

void PushGeometryLocked(View& view, const Rect& rect, std::uint32_t source) {
    GameEvent event;
    event.kind = GameEvent::Kind::Geometry;
    event.view = AsHandle(&view);
    event.document = view.hasDocument ? view.document : 0;
    event.rect.x = rect.x;
    event.rect.y = rect.y;
    event.rect.width = rect.width;
    event.rect.height = rect.height;
    event.value = source;
    PushEventLocked(std::move(event));
}

std::string PageEventJson(const char* event, const nlohmann::json& payload) {
    nlohmann::json message;
    message["ck2ui"] = 1;
    message["event"] = event;
    message["payload"] = payload;
    return message.dump();
}

std::string MessageEventJson(const std::string& type, const std::string& jsonText) {
    const auto parsed = nlohmann::json::parse(jsonText, nullptr, false);
    if (parsed.is_discarded()) return std::string();
    nlohmann::json payload;
    payload["type"] = type;
    payload["data"] = parsed;
    return PageEventJson("message", payload);
}

void SendPageEventLocked(View& view, const char* event, const nlohmann::json& payload) {
    if (!view.hasDocument) return;
    browser::PostEvent(AsHandle(&view), view.document, PageEventJson(event, payload));
}

void SendRectEventLocked(View& view) {
    nlohmann::json rect;
    rect["x"] = view.rect.x;
    rect["y"] = view.rect.y;
    rect["width"] = view.rect.width;
    rect["height"] = view.rect.height;
    SendPageEventLocked(view, "rect", rect);
}

void QueueKeyboardChangedLocked(View& view, bool captured) {
    if (!view.hasDocument) return;
    GameEvent event;
    event.kind = GameEvent::Kind::Keyboard;
    event.view = AsHandle(&view);
    event.document = view.document;
    event.value = captured ? 1u : 0u;
    PushEventLocked(std::move(event));
    nlohmann::json payload;
    payload["captured"] = captured;
    SendPageEventLocked(view, "keyboard", payload);
}

void ClearActiveLocked() {
    if (g_activeView == nullptr) return;
    const ViewId id = g_activeView;
    g_activeView = nullptr;
    View* old = FindLocked(id, false);
    if (old != nullptr && old->hasDocument) {
        SendPageEventLocked(*old, "blur", nlohmann::json::object());
    }
}

void SetActiveLocked(View& view, bool bump) {
    const ViewId id = AsHandle(&view);
    if (g_activeView != id) {
        if (g_activeView != nullptr) {
            View* old = FindLocked(g_activeView, false);
            if (old != nullptr && old->hasDocument) {
                SendPageEventLocked(*old, "blur", nlohmann::json::object());
            }
        }
        g_activeView = id;
        if (view.hasDocument) SendPageEventLocked(view, "focus", nlohmann::json::object());
    }
    if (bump && view.zMode == kZModeAuto) view.lastActiveSeq = ++g_nextOrder;
}

void ReleaseKeyboardLocked() {
    if (g_keyboardOwner == nullptr) return;
    const ViewId id = g_keyboardOwner;
    g_keyboardOwner = nullptr;
    View* owner = FindLocked(id, false);
    if (owner == nullptr) return;
    owner->editableFocused = false;
    if (owner->hasDocument) {
        QueueKeyboardChangedLocked(*owner, false);
        browser::BlurPage(id, owner->document);
    }
}

void ClearActiveIfLocked(View& view) {
    if (g_activeView == AsHandle(&view)) ClearActiveLocked();
}

void ReleaseKeyboardIfOwnerLocked(View& view) {
    if (g_keyboardOwner == AsHandle(&view)) ReleaseKeyboardLocked();
}

void ClaimKeyboardLocked(View& view) {
    const ViewId id = AsHandle(&view);
    if (g_keyboardOwner == id) return;
    ReleaseKeyboardLocked();
    g_keyboardOwner = id;
    SetActiveLocked(view, true);
    QueueKeyboardChangedLocked(view, true);
}

bool IsInteractiveLocked(const View& view) {
    return view.alive && view.configured && view.visible && view.hasDocument &&
           !view.clickThrough;
}

bool ActiveAnchors(const View& view) {
    return view.horizontalAnchor != kAnchorNone || view.verticalAnchor != kAnchorNone;
}

bool EnvEnabled(const wchar_t* name) {
    wchar_t value[32] = {};
    const DWORD length = GetEnvironmentVariableW(name, value, static_cast<DWORD>(sizeof(value)));
    if (length == 0 || length >= sizeof(value)) return false;
    return !(length == 1 && value[0] == L'0');
}

std::wstring Utf8ToWide(const std::string& text) {
    if (text.empty()) return std::wstring();
    const int count =
        MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
    if (count <= 1) return std::wstring();
    std::wstring wide(static_cast<std::size_t>(count - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, wide.data(), count);
    return wide;
}

void ClearViewport(View& view) {
    view.viewportWidth = 0;
    view.viewportHeight = 0;
    view.viewportScale = 0.0;
}

std::uint32_t ViewportWidth(const View& view) {
    return view.rect.width > 0 ? static_cast<std::uint32_t>(view.rect.width) : 320u;
}

std::uint32_t ViewportHeight(const View& view) {
    return view.rect.height > 0 ? static_cast<std::uint32_t>(view.rect.height) : 240u;
}

std::uint32_t ViewportPhysicalWidth(std::uint32_t logicalWidth) {
    const int pixels = ScaleToPhysical(static_cast<int>(logicalWidth), g_scale);
    return pixels > 0 ? static_cast<std::uint32_t>(pixels) : 1u;
}

std::uint32_t ViewportPhysicalHeight(std::uint32_t logicalHeight) {
    const int pixels = ScaleToPhysical(static_cast<int>(logicalHeight), g_scale);
    return pixels > 0 ? static_cast<std::uint32_t>(pixels) : 1u;
}

bool ViewportChanged(const View& view, std::uint32_t logicalWidth, std::uint32_t logicalHeight) {
    return view.viewportWidth != logicalWidth || view.viewportHeight != logicalHeight ||
           view.viewportScale != g_scale;
}

void PushCurrentAvailabilityLocked() {
    GameEvent event;
    event.kind = GameEvent::Kind::Availability;
    event.value = g_availability;
    event.text = g_errorHistory.back();
    PushEventLocked(std::move(event));
}

void WorkerSetAvailabilityImpl(std::uint32_t availability, const std::string& error) {
    bool changed = false;
    std::string message = error;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        if (g_availability == availability && (availability == kAvailabilityAvailable ||
                                               g_errorHistory.back() == error)) {
            return;
        }
        g_availability = availability;
        if (availability == kAvailabilityAvailable) {
            message.clear();
            g_errorHistory.emplace_back("");
        } else {
            if (message.empty()) message = "the web UI runtime is not available";
            g_errorHistory.push_back(message);
        }
        PushCurrentAvailabilityLocked();
        changed = true;
    }
    if (changed) {
        if (availability == kAvailabilityAvailable) {
            Log(kLogLevel_Info, "runtime: WebView2 available");
        } else {
            Log(kLogLevel_Warn, "runtime: WebView2 unavailable - %s", message.c_str());
        }
    }
}

bool StartRuntime() {
    if (EnvEnabled(L"CK2UI_DISABLE_BROWSER")) {
        WorkerSetAvailabilityImpl(kAvailabilityUnavailable,
                                  "the web UI runtime is disabled by CK2UI_DISABLE_BROWSER");
        return true;
    }
    std::wstring userData;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        userData = g_userDataDirectory;
    }
    if (userData.empty()) userData = L"CK2UI\\WebView2";
    if (!browser::Start(userData)) {
        WorkerSetAvailabilityImpl(kAvailabilityUnavailable,
                                  "the WebView2 worker thread could not start");
        return false;
    }
    return true;
}

void ApplyExplicitGeometryLocked(View& view, const Rect& input, Rect* resultOut,
                                 bool* sizeChangedOut, std::uint32_t* sourceOut,
                                 std::uint32_t* newWidthOut, std::uint32_t* newHeightOut) {
    const bool sizeInvalid = input.width <= 0 || input.height <= 0;
    Rect requested = sizeInvalid ? Rect{} : ClampSizeToBounds(
        input, view.minWidth, view.minHeight, view.maxWidth, view.maxHeight);
    Rect result = sizeInvalid ? Rect{} : ClampRectToClient(
        requested, g_client, view.minWidth, view.minHeight, view.maxWidth, view.maxHeight);
    if (!sizeInvalid) {
        view.hasGeometrySeed = true;
        view.requested = requested;
        view.rect = result;
        if (ActiveAnchors(view)) {
            view.anchor = MakeAnchorSeed(requested, g_client, view.horizontalAnchor,
                                         view.verticalAnchor, view.minWidth, view.minHeight,
                                         view.maxWidth, view.maxHeight);
            view.pendingRuntimeAnchorCapture = false;
        }
    }
    const bool differs = sizeInvalid || result != input;
    if (resultOut != nullptr) *resultOut = result;
    if (sourceOut != nullptr) {
        *sourceOut = differs ? kCk2UiGeometrySource_Clamp : kCk2UiGeometrySource_Explicit;
    }
    if (sizeChangedOut != nullptr) *sizeChangedOut = false;
    if (newWidthOut != nullptr) *newWidthOut = ViewportWidth(view);
    if (newHeightOut != nullptr) *newHeightOut = ViewportHeight(view);
}

Rect BaseRectLocked(const View& view) {
    if (!IsEmpty(view.rect)) return view.rect;
    if (!IsEmpty(view.requested)) return view.requested;
    Rect rect{};
    rect.width = 320;
    rect.height = 240;
    return rect;
}

void DispatchEvent(const Ck2UiCallbacks& callbacks, const GameEvent& event) {
    try {
        switch (event.kind) {
            case GameEvent::Kind::Availability:
                if (callbacks.availabilityChanged != nullptr) {
                    callbacks.availabilityChanged(callbacks.user, event.value,
                                                  event.text.c_str());
                }
                break;
            case GameEvent::Kind::ClientArea:
                if (callbacks.clientAreaChanged != nullptr) {
                    Ck2UiSize size{};
                    size.width = event.width;
                    size.height = event.height;
                    callbacks.clientAreaChanged(callbacks.user, size);
                }
                break;
            case GameEvent::Kind::Shown:
                if (callbacks.viewShown != nullptr) {
                    callbacks.viewShown(callbacks.user, event.view, event.document);
                }
                break;
            case GameEvent::Kind::Ready:
                if (callbacks.viewReady != nullptr) {
                    callbacks.viewReady(callbacks.user, event.view, event.document);
                }
                break;
            case GameEvent::Kind::Message:
                if (callbacks.viewMessage != nullptr) {
                    callbacks.viewMessage(callbacks.user, event.view, event.document,
                                          event.text.c_str(), event.json.c_str());
                }
                break;
            case GameEvent::Kind::Closed:
                if (callbacks.viewClosed != nullptr) {
                    callbacks.viewClosed(callbacks.user, event.view, event.document, event.value);
                }
                break;
            case GameEvent::Kind::Failed:
                if (callbacks.viewFailed != nullptr) {
                    callbacks.viewFailed(callbacks.user, event.view, event.document,
                                         event.text.c_str());
                }
                break;
            case GameEvent::Kind::Keyboard:
                if (callbacks.viewKeyboardChanged != nullptr) {
                    callbacks.viewKeyboardChanged(callbacks.user, event.view, event.document,
                                                  static_cast<std::uint8_t>(event.value != 0));
                }
                break;
            case GameEvent::Kind::Geometry:
                if (callbacks.viewGeometryChanged != nullptr) {
                    callbacks.viewGeometryChanged(callbacks.user, event.view, event.document,
                                                  event.rect, event.value);
                }
                break;
            case GameEvent::Kind::ViewRequest:
                if (callbacks.viewRequest != nullptr) {
                    callbacks.viewRequest(callbacks.user, event.view, event.document,
                                          event.value);
                }
                break;
        }
    } catch (...) {
    }
}

}  // namespace

void SetUserDataDirectory(std::wstring directory) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_userDataDirectory = std::move(directory);
}

const std::wstring& UserDataDirectory() { return g_userDataDirectory; }

bool SetOrigin(const char* origin) {
    if (!IsLoopbackOrigin(origin)) return false;
    bool start = false;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_origin = origin;
        if (!g_runtimeStarted) {
            g_runtimeStarted = true;
            start = true;
        }
    }
    if (start) StartRuntime();
    return true;
}

std::uint8_t SetCallbacks(const Ck2UiCallbacks* callbacks) {
    if (callbacks == nullptr || callbacks->version != CK2UI_CALLBACKS_VERSION ||
        callbacks->structSize < sizeof(Ck2UiCallbacks)) {
        return 0;
    }
    std::lock_guard<std::mutex> lock(g_mutex);
    g_callbacks = *callbacks;
    g_callbacksSet = true;
    if (g_availability != kAvailabilityStarting) PushCurrentAvailabilityLocked();
    return 1;
}

std::uint32_t Availability() {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_availability;
}

const char* LastError() {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_errorHistory.back().c_str();
}

std::uint32_t Phase() { return kCk2UiGamePhase_Unknown; }

std::uint8_t DevToolsEnabled() { return 0; }

Ck2UiSize ClientArea() {
    std::lock_guard<std::mutex> lock(g_mutex);
    Ck2UiSize size{};
    size.width = g_client.width;
    size.height = g_client.height;
    return size;
}

std::uint8_t ViewCreate(const char* modId, const char* viewId, Ck2UiView** outView) {
    if (outView != nullptr) *outView = nullptr;
    if (modId == nullptr || viewId == nullptr || modId[0] == '\0' || viewId[0] == '\0' ||
        outView == nullptr) {
        return 0;
    }
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_availability != kAvailabilityAvailable) return 0;
    if (g_activeViews >= 64) return 0;
    for (const auto& pair : g_views) {
        if (pair.second->alive && pair.second->modId == modId &&
            pair.second->viewId == viewId) {
            return 0;
        }
    }
    auto view = std::make_shared<View>();
    view->modId = modId;
    view->viewId = viewId;
    view->alive = true;
    view->createSeq = ++g_nextOrder;
    view->lastActiveSeq = view->createSeq;
    Ck2UiView* handle = AsHandle(view.get());
    g_views[handle] = view;
    ++g_activeViews;
    *outView = handle;
    return 1;
}

std::uint8_t ViewConfigure(Ck2UiView* handle, const Ck2UiViewConfig* config) {
    if (handle == nullptr || config == nullptr || config->structSize < sizeof(Ck2UiViewConfig)) {
        return 0;
    }
    std::lock_guard<std::mutex> lock(g_mutex);
    View* view = FindLocked(handle);
    if (view == nullptr || view->configured) return 0;

    const std::string input =
        (config->source != nullptr && config->source[0] != '\0') ? config->source : "index.html";
    const SourceResult source = ResolveLocalSource(g_origin, view->modId, input);
    if (!source.ok) return 0;

    view->source = source.relative;
    view->minWidth = ClampInt(config->minWidth > 0 ? config->minWidth : 32, 32, 4096);
    view->minHeight = ClampInt(config->minHeight > 0 ? config->minHeight : 32, 32, 4096);
    view->maxWidth = ClampInt(config->maxWidth > 0 ? config->maxWidth : 4096, 32, 4096);
    view->maxHeight = ClampInt(config->maxHeight > 0 ? config->maxHeight : 4096, 32, 4096);
    if (view->maxWidth < view->minWidth) view->maxWidth = view->minWidth;
    if (view->maxHeight < view->minHeight) view->maxHeight = view->minHeight;

    double opacity = config->opacity;
    if (std::isnan(opacity)) opacity = 1.0;
    if (opacity < 0.0) opacity = 0.0;
    if (opacity > 1.0) opacity = 1.0;
    view->opacity = opacity;
    view->z = config->z;
    view->zMode = config->zMode <= kZModeHardcodedBottom ? config->zMode : kZModeAuto;
    view->horizontalAnchor =
        config->horizontalAnchor <= kAnchorCenter ? config->horizontalAnchor : kAnchorNone;
    view->verticalAnchor =
        config->verticalAnchor <= kAnchorCenter ? config->verticalAnchor : kAnchorNone;
    view->resizable = config->resizable != 0;
    view->movable = config->movable != 0;
    view->draggable = config->draggable != 0;
    view->tossable = config->tossable != 0;
    view->clickThrough = config->clickThrough != 0;
    view->bounceoff = config->bounceoff != 0;
    view->keyboardCapture = config->keyboardCapture != 0;
    view->pinned = config->pinned != 0;
    view->visibleOnStart = config->visibleOnStart != 0;
    view->audioEnabled = config->audioEnabled != 0;

    view->hasExplicitRect = config->hasRect != 0 && config->rect.width > 0 &&
                            config->rect.height > 0;
    view->anchor = AnchorSeedState{};
    view->pendingRuntimeAnchorCapture = false;
    if (view->hasExplicitRect) {
        Rect requested{config->rect.x, config->rect.y, config->rect.width, config->rect.height};
        view->requested = ClampSizeToBounds(requested, view->minWidth, view->minHeight,
                                            view->maxWidth, view->maxHeight);
        view->rect = ClampRectToClient(view->requested, g_client, view->minWidth,
                                       view->minHeight, view->maxWidth, view->maxHeight);
        view->hasGeometrySeed = true;
        if (ActiveAnchors(*view)) {
            view->anchor = MakeAnchorSeed(view->requested, g_client, view->horizontalAnchor,
                                          view->verticalAnchor, view->minWidth, view->minHeight,
                                          view->maxWidth, view->maxHeight);
        }
    } else {
        view->hasExplicitRect = false;
        view->hasGeometrySeed = false;
        if (!IsEmpty(g_client)) {
            const Rect centered = DefaultCenteredRect(g_client);
            view->requested = ClampSizeToBounds(centered, view->minWidth, view->minHeight,
                                               view->maxWidth, view->maxHeight);
            view->rect = ClampRectToClient(centered, g_client, view->minWidth, view->minHeight,
                                           view->maxWidth, view->maxHeight);
        } else {
            view->requested = Rect{};
            view->rect = Rect{};
        }
    }
    view->configured = true;
    view->state = kCk2UiViewState_Registered;
    return 1;
}

void ViewDestroy(Ck2UiView* handle) {
    if (handle == nullptr) return;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        View* view = FindLocked(handle, false);
        if (view == nullptr || !view->alive) return;
        ReleaseKeyboardIfOwnerLocked(*view);
        ClearActiveIfLocked(*view);
        view->editableFocused = false;
        view->pendingOutgoing.clear();
        view->alive = false;
        view->visible = false;
        view->hasDocument = false;
        view->configured = false;
        view->rect = Rect{};
        ClearViewport(*view);
        if (g_activeViews > 0) --g_activeViews;
    }
    browser::DestroyView(handle);
    browser::ClearFrame(handle);
}

std::uint8_t ViewShow(Ck2UiView* handle) {
    if (handle == nullptr) return 0;
    std::wstring url;
    std::wstring originWide;
    bool browserShow = false;
    bool create = false;
    std::uint64_t document = 0;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    double scale = 1.0;
    bool keyboardCapture = false;
    std::string modId;
    std::string viewId;
    std::string shownJson;
    std::vector<std::string> queuedMessages;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        View* view = FindLocked(handle);
        if (view == nullptr || !view->configured) return 0;
        if (g_availability != kAvailabilityAvailable) return 0;
        if (view->hasDocument && view->visible) return 1;
        if (view->hasDocument && !view->visible) {
            view->visible = true;
            view->state = kCk2UiViewState_Shown;
            if (view->zMode == kZModeAuto) view->lastActiveSeq = ++g_nextOrder;
            browserShow = true;
            const std::uint32_t logicalWidth = ViewportWidth(*view);
            const std::uint32_t logicalHeight = ViewportHeight(*view);
            width = ViewportPhysicalWidth(logicalWidth);
            height = ViewportPhysicalHeight(logicalHeight);
            view->viewportWidth = logicalWidth;
            view->viewportHeight = logicalHeight;
            view->viewportScale = g_scale;
            scale = g_scale;
            document = view->document;
            shownJson = PageEventJson("shown", nlohmann::json::object());
            for (const auto& message : view->pendingOutgoing) {
                const std::string eventJson = MessageEventJson(message.first, message.second);
                if (!eventJson.empty()) queuedMessages.push_back(eventJson);
            }
            view->pendingOutgoing.clear();
        } else {
            const SourceResult source = ResolveLocalSource(g_origin, view->modId, view->source);
            if (!source.ok) return 0;
            url = Utf8ToWide(source.url);
            originWide = Utf8ToWide(g_origin);
            ++view->document;
            document = view->document;
            view->hasDocument = true;
            view->visible = true;
            view->state = kCk2UiViewState_Loading;
            view->readyEventDocument = 0;
            view->editableFocused = false;
            view->pendingOutgoing.clear();
            if (view->zMode == kZModeAuto) view->lastActiveSeq = ++g_nextOrder;
            const std::uint32_t logicalWidth = ViewportWidth(*view);
            const std::uint32_t logicalHeight = ViewportHeight(*view);
            width = ViewportPhysicalWidth(logicalWidth);
            height = ViewportPhysicalHeight(logicalHeight);
            view->viewportWidth = logicalWidth;
            view->viewportHeight = logicalHeight;
            view->viewportScale = g_scale;
            scale = g_scale;
            keyboardCapture = view->keyboardCapture && !view->clickThrough;
            modId = view->modId;
            viewId = view->viewId;
            shownJson = PageEventJson("shown", nlohmann::json::object());
            create = true;
        }
    }
    if (create) {
        browser::ClearFrame(handle);
        browser::CreateDocument(handle, std::move(url), document, width, height, scale,
                                std::move(originWide), std::move(modId), std::move(viewId),
                                keyboardCapture);
        browser::PostEvent(handle, document, shownJson);
    } else if (browserShow) {
        browser::Show(handle, width, height, scale);
        browser::PostEvent(handle, document, shownJson);
        for (const std::string& message : queuedMessages) {
            browser::PostEvent(handle, document, message);
        }
    }
    return 1;
}

std::uint8_t ViewHide(Ck2UiView* handle) {
    if (handle == nullptr) return 0;
    bool hasDocument = false;
    bool wasVisible = false;
    std::uint64_t document = 0;
    std::string hiddenJson;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        View* view = FindLocked(handle);
        if (view == nullptr || !view->configured) return 0;
        wasVisible = view->visible;
        hasDocument = view->hasDocument;
        if (wasVisible) {
            ReleaseKeyboardIfOwnerLocked(*view);
            ClearActiveIfLocked(*view);
            view->editableFocused = false;
            if (hasDocument) hiddenJson = PageEventJson("hidden", nlohmann::json::object());
        }
        view->visible = false;
        if (hasDocument) view->state = kCk2UiViewState_Hidden;
        document = view->document;
    }
    if (hasDocument) {
        browser::Hide(handle);
        if (wasVisible && !hiddenJson.empty()) browser::PostEvent(handle, document, hiddenJson);
    }
    return 1;
}

std::uint8_t ViewClose(Ck2UiView* handle) {
    if (handle == nullptr) return 0;
    bool closed = false;
    std::uint64_t document = 0;
    std::string closingJson;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        View* view = FindLocked(handle);
        if (view == nullptr || !view->configured) return 0;
        ReleaseKeyboardIfOwnerLocked(*view);
        ClearActiveIfLocked(*view);
        view->editableFocused = false;
        view->pendingOutgoing.clear();
        if (view->hasDocument) {
            document = view->document;
            closed = true;
            closingJson = PageEventJson("closing", nlohmann::json{{"reason", "mod"}});
            GameEvent event;
            event.kind = GameEvent::Kind::Closed;
            event.view = handle;
            event.document = document;
            event.value = kCk2UiCloseReason_ModRequest;
            PushEventLocked(std::move(event));
        }
        view->hasDocument = false;
        view->visible = false;
        view->readyEventDocument = 0;
        view->state = kCk2UiViewState_Closed;
        ClearViewport(*view);
    }
    if (closed) {
        if (!closingJson.empty()) browser::PostEvent(handle, document, closingJson);
        browser::CloseDocument(handle);
        browser::ClearFrame(handle);
    }
    return 1;
}

std::uint8_t ViewReload(Ck2UiView* handle) {
    if (handle == nullptr) return 0;
    std::wstring url;
    std::uint64_t document = 0;
    std::uint64_t oldDocument = 0;
    std::string closingJson;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        View* view = FindLocked(handle);
        if (view == nullptr || !view->configured || !view->hasDocument) return 0;
        const SourceResult source = ResolveLocalSource(g_origin, view->modId, view->source);
        if (!source.ok) return 0;
        url = Utf8ToWide(source.url);
        ReleaseKeyboardIfOwnerLocked(*view);
        view->editableFocused = false;
        view->pendingOutgoing.clear();
        oldDocument = view->document;
        closingJson = PageEventJson("closing", nlohmann::json{{"reason", "mod"}});
        ++view->document;
        document = view->document;
        view->readyEventDocument = 0;
    }
    browser::PostEvent(handle, oldDocument, closingJson);
    browser::ClearFrame(handle);
    browser::Reload(handle, std::move(url), document);
    return 1;
}

std::uint8_t ViewNavigate(Ck2UiView* handle, const char* source) {
    if (handle == nullptr || source == nullptr || source[0] == '\0') return 0;
    std::wstring url;
    std::uint64_t document = 0;
    std::uint64_t oldDocument = 0;
    std::string closingJson;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        View* view = FindLocked(handle);
        if (view == nullptr || !view->configured || !view->hasDocument) return 0;
        const SourceResult resolved = ResolveLocalSource(g_origin, view->modId, source);
        if (!resolved.ok) return 0;
        view->source = resolved.relative;
        url = Utf8ToWide(resolved.url);
        ReleaseKeyboardIfOwnerLocked(*view);
        view->editableFocused = false;
        view->pendingOutgoing.clear();
        oldDocument = view->document;
        closingJson = PageEventJson("closing", nlohmann::json{{"reason", "mod"}});
        ++view->document;
        document = view->document;
        view->readyEventDocument = 0;
    }
    browser::PostEvent(handle, oldDocument, closingJson);
    browser::ClearFrame(handle);
    browser::Navigate(handle, std::move(url), document);
    return 1;
}

std::uint8_t ViewSetRect(Ck2UiView* handle, Ck2UiRect rect) {
    if (handle == nullptr) return 0;
    if (rect.width <= 0 || rect.height <= 0) return 0;
    bool resize = false;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::uint32_t physicalWidth = 0;
    std::uint32_t physicalHeight = 0;
    double scale = 1.0;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        View* view = FindLocked(handle);
        if (view == nullptr || !view->configured) return 0;
        const Rect oldRect = view->rect;
        const Rect input{rect.x, rect.y, rect.width, rect.height};
        Rect result{};
        std::uint32_t source = kCk2UiGeometrySource_Explicit;
        bool sizeChanged = false;
        ApplyExplicitGeometryLocked(*view, input, &result, &sizeChanged, &source, &width,
                                    &height);
        if (view->hasDocument && ViewportChanged(*view, width, height)) {
            view->viewportWidth = width;
            view->viewportHeight = height;
            view->viewportScale = g_scale;
            physicalWidth = ViewportPhysicalWidth(width);
            physicalHeight = ViewportPhysicalHeight(height);
            scale = g_scale;
            resize = true;
        }
        PushGeometryLocked(*view, result, source);
        if (view->rect != oldRect) SendRectEventLocked(*view);
    }
    if (resize) browser::Resize(handle, physicalWidth, physicalHeight, scale);
    return 1;
}

std::uint8_t ViewMoveTo(Ck2UiView* handle, std::int32_t x, std::int32_t y) {
    if (handle == nullptr) return 0;
    bool resize = false;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::uint32_t physicalWidth = 0;
    std::uint32_t physicalHeight = 0;
    double scale = 1.0;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        View* view = FindLocked(handle);
        if (view == nullptr || !view->configured) return 0;
        const Rect oldRect = view->rect;
        const Rect base = BaseRectLocked(*view);
        Rect input{};
        input.x = x;
        input.y = y;
        input.width = base.width > 0 ? base.width : 320;
        input.height = base.height > 0 ? base.height : 240;
        Rect result{};
        std::uint32_t source = kCk2UiGeometrySource_Explicit;
        bool sizeChanged = false;
        ApplyExplicitGeometryLocked(*view, input, &result, &sizeChanged, &source, &width,
                                    &height);
        if (view->hasDocument && ViewportChanged(*view, width, height)) {
            view->viewportWidth = width;
            view->viewportHeight = height;
            view->viewportScale = g_scale;
            physicalWidth = ViewportPhysicalWidth(width);
            physicalHeight = ViewportPhysicalHeight(height);
            scale = g_scale;
            resize = true;
        }
        PushGeometryLocked(*view, result, source);
        if (view->rect != oldRect) SendRectEventLocked(*view);
    }
    if (resize) browser::Resize(handle, physicalWidth, physicalHeight, scale);
    return 1;
}

std::uint8_t ViewResize(Ck2UiView* handle, std::int32_t widthValue, std::int32_t heightValue) {
    if (handle == nullptr || widthValue <= 0 || heightValue <= 0) return 0;
    bool resize = false;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::uint32_t physicalWidth = 0;
    std::uint32_t physicalHeight = 0;
    double scale = 1.0;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        View* view = FindLocked(handle);
        if (view == nullptr || !view->configured) return 0;
        const Rect oldRect = view->rect;
        const Rect base = BaseRectLocked(*view);
        Rect input{};
        input.x = base.x;
        input.y = base.y;
        input.width = widthValue;
        input.height = heightValue;
        Rect result{};
        std::uint32_t source = kCk2UiGeometrySource_Explicit;
        bool sizeChanged = false;
        ApplyExplicitGeometryLocked(*view, input, &result, &sizeChanged, &source, &width,
                                    &height);
        if (view->hasDocument && ViewportChanged(*view, width, height)) {
            view->viewportWidth = width;
            view->viewportHeight = height;
            view->viewportScale = g_scale;
            physicalWidth = ViewportPhysicalWidth(width);
            physicalHeight = ViewportPhysicalHeight(height);
            scale = g_scale;
            resize = true;
        }
        PushGeometryLocked(*view, result, source);
        if (view->rect != oldRect) SendRectEventLocked(*view);
    }
    if (resize) browser::Resize(handle, physicalWidth, physicalHeight, scale);
    return 1;
}

std::uint8_t ViewSetAnchors(Ck2UiView* handle, std::uint32_t horizontal, std::uint32_t vertical) {
    if (handle == nullptr) return 0;
    std::lock_guard<std::mutex> lock(g_mutex);
    View* view = FindLocked(handle);
    if (view == nullptr || !view->configured) return 0;
    view->horizontalAnchor = horizontal <= kAnchorCenter ? horizontal : kAnchorNone;
    view->verticalAnchor = vertical <= kAnchorCenter ? vertical : kAnchorNone;
    if (ActiveAnchors(*view)) {
        const Rect seedSource = !IsEmpty(view->rect)
                                    ? view->rect
                                    : !IsEmpty(view->requested)
                                          ? view->requested
                                          : DefaultCenteredRect(g_client);
        Rect seed = ClampSizeToBounds(seedSource, view->minWidth, view->minHeight, view->maxWidth,
                                      view->maxHeight);
        if (!IsEmpty(seed)) {
            view->anchor = MakeAnchorSeed(seed, g_client, view->horizontalAnchor,
                                          view->verticalAnchor, view->minWidth, view->minHeight,
                                          view->maxWidth, view->maxHeight);
            view->hasGeometrySeed = true;
            view->requested = seed;
            view->pendingRuntimeAnchorCapture = false;
        } else {
            view->anchor = AnchorSeedState{};
            view->pendingRuntimeAnchorCapture = true;
        }
    } else {
        view->anchor = AnchorSeedState{};
        view->pendingRuntimeAnchorCapture = false;
        if (!IsEmpty(view->rect)) view->requested = view->rect;
    }
    return 1;
}

std::uint8_t ViewFocus(Ck2UiView* handle) {
    if (handle == nullptr) return 0;
    std::lock_guard<std::mutex> lock(g_mutex);
    View* view = FindLocked(handle);
    if (view == nullptr || !view->configured || view->clickThrough) return 0;
    SetActiveLocked(*view, true);
    return 1;
}

std::uint8_t ViewReleaseKeyboard(Ck2UiView* handle) {
    if (handle == nullptr) return 0;
    std::lock_guard<std::mutex> lock(g_mutex);
    View* view = FindLocked(handle);
    if (view == nullptr || !view->configured) return 0;
    if (g_keyboardOwner == handle) ReleaseKeyboardLocked();
    return 1;
}

std::uint8_t ViewSend(Ck2UiView* handle, const char* type, const char* json) {
    if (handle == nullptr || type == nullptr || json == nullptr) return 0;
    const std::string typeText(type);
    const std::string jsonText(json);
    if (!IsValidMessageType(typeText)) return 0;
    if (typeText.size() + jsonText.size() > 64u * 1024u) return 0;
    const std::string eventJson = MessageEventJson(typeText, jsonText);
    if (eventJson.empty()) return 0;
    std::lock_guard<std::mutex> lock(g_mutex);
    View* view = FindLocked(handle);
    if (view == nullptr || !view->configured || !view->hasDocument) return 0;
    if (view->visible) {
        browser::PostEvent(handle, view->document, eventJson);
        return 1;
    }
    if (view->state != kCk2UiViewState_Hidden) return 0;
    if (view->pendingOutgoing.size() >= 128) return 0;
    view->pendingOutgoing.emplace_back(typeText, jsonText);
    return 1;
}

std::uint8_t ViewSetAudioEnabled(Ck2UiView* handle, std::uint8_t enabled) {
    if (handle == nullptr) return 0;
    std::lock_guard<std::mutex> lock(g_mutex);
    View* view = FindLocked(handle);
    if (view == nullptr || !view->configured) return 0;
    view->audioEnabled = enabled != 0;
    return 1;
}

std::uint8_t ViewOpenDevTools(Ck2UiView* handle) {
    (void)handle;
    return 0;
}

std::uint8_t AllowRemoteOrigin(const char* modId, const char* origin) {
    (void)modId;
    (void)origin;
    return 0;
}

std::uint8_t SetAudio(const char* modId, std::uint8_t muted, double volume) {
    (void)modId;
    (void)muted;
    (void)volume;
    return 0;
}

void WorkerSetAvailability(std::uint32_t availability, const char* error) {
    WorkerSetAvailabilityImpl(availability, error != nullptr ? error : "");
}

void WorkerNotifyViewShown(ViewId handle, std::uint64_t document) {
    std::lock_guard<std::mutex> lock(g_mutex);
    View* view = FindLocked(handle);
    if (view == nullptr || !view->hasDocument || view->document != document ||
        !view->visible) {
        return;
    }
    if (view->state == kCk2UiViewState_Loading) view->state = kCk2UiViewState_Shown;
    GameEvent event;
    event.kind = GameEvent::Kind::Shown;
    event.view = handle;
    event.document = document;
    PushEventLocked(std::move(event));
}

void WorkerNotifyViewReady(ViewId handle, std::uint64_t document) {
    std::lock_guard<std::mutex> lock(g_mutex);
    View* view = FindLocked(handle);
    if (view == nullptr || !view->hasDocument || view->document != document) return;
    if (view->readyEventDocument == document) return;
    view->readyEventDocument = document;
    GameEvent event;
    event.kind = GameEvent::Kind::Ready;
    event.view = handle;
    event.document = document;
    PushEventLocked(std::move(event));
}

void WorkerNotifyViewFailed(ViewId handle, std::uint64_t document, const char* error) {
    bool clearFrame = false;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        View* view = FindLocked(handle);
        if (view == nullptr || !view->hasDocument) return;
        if (document != 0 && view->document != document) return;
        SendPageEventLocked(*view, "closing", nlohmann::json{{"reason", "failed"}});
        ReleaseKeyboardIfOwnerLocked(*view);
        ClearActiveIfLocked(*view);
        view->editableFocused = false;
        view->pendingOutgoing.clear();
        view->hasDocument = false;
        view->visible = false;
        view->readyEventDocument = 0;
        view->state = kCk2UiViewState_RuntimeFailed;
        ClearViewport(*view);
        GameEvent event;
        event.kind = GameEvent::Kind::Failed;
        event.view = handle;
        event.document = document != 0 ? document : view->document;
        event.text = (error != nullptr && error[0] != '\0') ? error : "the web UI view failed";
        PushEventLocked(std::move(event));
        clearFrame = true;
    }
    if (clearFrame) browser::ClearFrame(handle);
}

void UpdateDisplay(std::int32_t physicalWidth, std::int32_t physicalHeight, double scale) {
    if (physicalWidth <= 0 || physicalHeight <= 0) return;
    struct ResizeRequest {
        ViewId view = nullptr;
        std::uint32_t width = 0;
        std::uint32_t height = 0;
        double scale = 1.0;
    };
    std::vector<ResizeRequest> resizes;
    std::vector<GameEvent> geometryEvents;
    bool scaleChanged = false;
    double newScale = 1.0;
    Size logical{};
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        const bool scaleUsable = std::isfinite(scale) && scale >= kMinUiScale &&
                                 scale <= kMaxUiScale;
        const double nextScale = scaleUsable ? scale : g_scale;
        const int logicalWidth = ScaleToLogicalSpan(physicalWidth, nextScale);
        const int logicalHeight = ScaleToLogicalSpan(physicalHeight, nextScale);
        if (logicalWidth <= 0 || logicalHeight <= 0) return;
        const Size client{logicalWidth, logicalHeight};
        if (g_backbuffer.width == physicalWidth && g_backbuffer.height == physicalHeight &&
            g_scale == nextScale && g_client.width == client.width &&
            g_client.height == client.height) {
            return;
        }
        scaleChanged = g_scale != nextScale;
        g_backbuffer.width = physicalWidth;
        g_backbuffer.height = physicalHeight;
        g_scale = nextScale;
        g_client = client;
        newScale = g_scale;
        logical = client;

        for (auto& pair : g_views) {
            View& view = *pair.second;
            if (!view.alive || !view.configured) continue;
            const Rect oldRect = view.rect;

            if (ActiveAnchors(view)) {
                if (!view.anchor.hasSeed && view.pendingRuntimeAnchorCapture) {
                    const Rect defaultSeed = ClampSizeToBounds(
                        DefaultCenteredRect(client), view.minWidth, view.minHeight,
                        view.maxWidth, view.maxHeight);
                    if (!IsEmpty(defaultSeed)) {
                        view.anchor.hasSeed = true;
                        view.anchor.seedRect = defaultSeed;
                        view.anchor.marginsReady = false;
                        view.hasGeometrySeed = true;
                        view.requested = defaultSeed;
                        view.pendingRuntimeAnchorCapture = false;
                    }
                }
                if (view.anchor.hasSeed) {
                    EnsureAnchorMargins(view.anchor, client, view.horizontalAnchor,
                                        view.verticalAnchor, view.minWidth, view.minHeight,
                                        view.maxWidth, view.maxHeight);
                    const Rect baseline = !IsEmpty(view.rect)
                                              ? view.rect
                                              : !IsEmpty(view.anchor.seedRect)
                                                    ? view.anchor.seedRect
                                                    : view.requested;
                    view.rect = ComputeAnchoredRect(
                        baseline, client, view.horizontalAnchor, view.verticalAnchor,
                        view.minWidth, view.minHeight, view.maxWidth, view.maxHeight,
                        view.anchor.margins);
                    view.requested = view.rect;
                    view.hasGeometrySeed = true;
                } else {
                    const Rect base = (view.hasExplicitRect || view.hasGeometrySeed)
                                          ? view.requested
                                          : DefaultCenteredRect(client);
                    view.rect = ClampRectToClient(base, client, view.minWidth, view.minHeight,
                                                  view.maxWidth, view.maxHeight);
                    view.requested = view.rect;
                }
            } else {
                const Rect base = (view.hasExplicitRect || view.hasGeometrySeed)
                                      ? view.requested
                                      : DefaultCenteredRect(client);
                view.rect = ClampRectToClient(base, client, view.minWidth, view.minHeight,
                                              view.maxWidth, view.maxHeight);
                view.requested = view.rect;
            }

            if (view.rect != oldRect) {
                GameEvent event;
                event.kind = GameEvent::Kind::Geometry;
                event.view = AsHandle(&view);
                event.document = view.hasDocument ? view.document : 0;
                event.rect.x = view.rect.x;
                event.rect.y = view.rect.y;
                event.rect.width = view.rect.width;
                event.rect.height = view.rect.height;
                event.value = kCk2UiGeometrySource_Clamp;
                geometryEvents.push_back(std::move(event));
                SendRectEventLocked(view);
            }
            const std::uint32_t newW = ViewportWidth(view);
            const std::uint32_t newH = ViewportHeight(view);
            if (view.hasDocument && ViewportChanged(view, newW, newH)) {
                view.viewportWidth = newW;
                view.viewportHeight = newH;
                view.viewportScale = g_scale;
                resizes.push_back({AsHandle(&view), ViewportPhysicalWidth(newW),
                                   ViewportPhysicalHeight(newH), g_scale});
            }
        }

        GameEvent area;
        area.kind = GameEvent::Kind::ClientArea;
        area.width = logicalWidth;
        area.height = logicalHeight;
        PushEventLocked(std::move(area));
        for (GameEvent& event : geometryEvents) PushEventLocked(std::move(event));
    }
    if (scaleChanged) {
        Log(kLogLevel_Info, "display: ui scale %.3f (backbuffer %dx%d, logical client %dx%d)",
            newScale, static_cast<int>(physicalWidth), static_cast<int>(physicalHeight),
            static_cast<int>(logical.width), static_cast<int>(logical.height));
    }
    for (const ResizeRequest& resize : resizes) {
        browser::Resize(resize.view, resize.width, resize.height, resize.scale);
    }
}

void PumpGameEvents() {
    for (int pass = 0; pass < 8; ++pass) {
        std::deque<GameEvent> batch;
        Ck2UiCallbacks callbacks{};
        bool registered = false;
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            if (g_events.empty()) return;
            batch.swap(g_events);
            callbacks = g_callbacks;
            registered = g_callbacksSet;
        }
        if (!registered) continue;
        for (const GameEvent& event : batch) DispatchEvent(callbacks, event);
    }
}

bool AnyVisibleView() {
    std::lock_guard<std::mutex> lock(g_mutex);
    for (const auto& pair : g_views) {
        const View& view = *pair.second;
        if (view.alive && view.configured && view.visible && view.hasDocument) return true;
    }
    return false;
}

bool IsViewAlive(ViewId view) {
    if (view == nullptr) return false;
    std::lock_guard<std::mutex> lock(g_mutex);
    auto it = g_views.find(view);
    return it != g_views.end() && it->second->alive;
}

std::vector<RenderView> SnapshotRenderViews() {
    std::vector<RenderView> result;
    std::vector<StackEntry> stack;
    struct Entry {
        RenderView render;
        StackEntry order;
    };
    std::vector<Entry> entries;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        for (const auto& pair : g_views) {
            const View& view = *pair.second;
            if (!view.alive || !view.configured || !view.visible || !view.hasDocument) continue;
            if (IsEmpty(view.rect)) continue;
            Entry entry;
            entry.render.view = AsHandle(const_cast<View*>(&view));
            entry.render.rect = ScaleRectToPhysical(view.rect, g_scale);
            entry.render.opacity = view.opacity;
            entry.order.id = reinterpret_cast<std::uint64_t>(&view);
            entry.order.band = view.zMode;
            entry.order.pinned = view.pinned;
            entry.order.z = view.z;
            entry.order.lastActiveSeq = view.lastActiveSeq;
            entry.order.createSeq = view.createSeq;
            entries.push_back(entry);
        }
    }
    std::vector<StackEntry> ordering;
    ordering.reserve(entries.size());
    for (const Entry& entry : entries) ordering.push_back(entry.order);
    SortDrawOrder(ordering);
    result.reserve(entries.size());
    for (const StackEntry& order : ordering) {
        for (const Entry& entry : entries) {
            if (entry.order.id == order.id) {
                result.push_back(entry.render);
                break;
            }
        }
    }
    return result;
}

void WorkerNotifyViewMessage(ViewId handle, std::uint64_t document, const char* type,
                             const char* json) {
    if (type == nullptr || json == nullptr) return;
    std::lock_guard<std::mutex> lock(g_mutex);
    View* view = FindLocked(handle);
    if (view == nullptr || !view->hasDocument || view->document != document) return;
    const std::string typeText(type);
    const std::string jsonText(json);
    if (!IsValidMessageType(typeText) || !IsValidJsonText(jsonText, 64u * 1024u)) return;
    GameEvent event;
    event.kind = GameEvent::Kind::Message;
    event.view = handle;
    event.document = document;
    event.text = typeText;
    event.json = jsonText;
    PushEventLocked(std::move(event));
}

bool PageRequestShow(ViewId from, std::uint64_t document, const char* targetViewId) {
    if (targetViewId == nullptr || targetViewId[0] == '\0') return false;
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_callbacksSet || g_callbacks.viewRequest == nullptr) return false;
    View* source = FindLocked(from);
    if (source == nullptr || !source->configured || !source->hasDocument ||
        source->document != document) {
        return false;
    }
    View* target = nullptr;
    for (auto& pair : g_views) {
        View* candidate = pair.second.get();
        if (candidate->alive && candidate->modId == source->modId &&
            candidate->viewId == targetViewId) {
            target = candidate;
            break;
        }
    }
    if (target == nullptr || !target->configured) return false;
    GameEvent event;
    event.kind = GameEvent::Kind::ViewRequest;
    event.view = AsHandle(target);
    event.document = 0;
    event.value = kCk2UiViewRequest_Show;
    PushEventLocked(std::move(event));
    return true;
}

bool PageRequestHide(ViewId from, std::uint64_t document) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_callbacksSet || g_callbacks.viewRequest == nullptr) return false;
    View* view = FindLocked(from);
    if (view == nullptr || !view->configured || !view->hasDocument ||
        view->document != document) {
        return false;
    }
    GameEvent event;
    event.kind = GameEvent::Kind::ViewRequest;
    event.view = from;
    event.document = document;
    event.value = kCk2UiViewRequest_Hide;
    PushEventLocked(std::move(event));
    return true;
}

bool PageClose(ViewId from, std::uint64_t document) {
    std::uint64_t closeDocument = 0;
    std::string closingJson;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        View* view = FindLocked(from);
        if (view == nullptr || !view->configured || !view->hasDocument ||
            view->document != document) {
            return false;
        }
        closingJson = PageEventJson("closing", nlohmann::json{{"reason", "page"}});
        closeDocument = view->document;
        ReleaseKeyboardIfOwnerLocked(*view);
        ClearActiveIfLocked(*view);
        view->editableFocused = false;
        view->pendingOutgoing.clear();
        view->hasDocument = false;
        view->visible = false;
        view->readyEventDocument = 0;
        view->state = kCk2UiViewState_Closed;
        ClearViewport(*view);
        GameEvent event;
        event.kind = GameEvent::Kind::Closed;
        event.view = from;
        event.document = closeDocument;
        event.value = kCk2UiCloseReason_PageRequest;
        PushEventLocked(std::move(event));
    }
    browser::PostEvent(from, closeDocument, closingJson);
    browser::CloseDocument(from);
    browser::ClearFrame(from);
    return true;
}

bool PageFocus(ViewId from, std::uint64_t document) {
    std::lock_guard<std::mutex> lock(g_mutex);
    View* view = FindLocked(from);
    if (view == nullptr || !view->configured || !view->hasDocument ||
        view->document != document || view->clickThrough) {
        return false;
    }
    SetActiveLocked(*view, true);
    return true;
}

bool PageBlur(ViewId from, std::uint64_t document) {
    std::lock_guard<std::mutex> lock(g_mutex);
    View* view = FindLocked(from);
    if (view == nullptr || !view->configured || !view->hasDocument ||
        view->document != document) {
        return false;
    }
    if (g_activeView == from) ClearActiveLocked();
    return true;
}

bool PageReleaseKeyboard(ViewId from, std::uint64_t document) {
    std::lock_guard<std::mutex> lock(g_mutex);
    View* view = FindLocked(from);
    if (view == nullptr || !view->configured || !view->hasDocument ||
        view->document != document) {
        return false;
    }
    if (g_keyboardOwner == from) ReleaseKeyboardLocked();
    return true;
}

bool PageSetRect(ViewId handle, std::uint64_t document, std::int32_t x, std::int32_t y,
                 std::int32_t width, std::int32_t height) {
    if (width <= 0 || height <= 0) return false;
    bool resize = false;
    std::uint32_t newWidth = 0;
    std::uint32_t newHeight = 0;
    std::uint32_t physicalWidth = 0;
    std::uint32_t physicalHeight = 0;
    double scale = 1.0;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        View* view = FindLocked(handle);
        if (view == nullptr || !view->configured || !view->hasDocument ||
            view->document != document || !view->visible) {
            return false;
        }
        const Rect oldRect = view->rect;
        const Rect input{x, y, width, height};
        Rect result{};
        std::uint32_t source = kCk2UiGeometrySource_Explicit;
        bool sizeChanged = false;
        ApplyExplicitGeometryLocked(*view, input, &result, &sizeChanged, &source, &newWidth,
                                    &newHeight);
        if (ViewportChanged(*view, newWidth, newHeight)) {
            view->viewportWidth = newWidth;
            view->viewportHeight = newHeight;
            view->viewportScale = g_scale;
            physicalWidth = ViewportPhysicalWidth(newWidth);
            physicalHeight = ViewportPhysicalHeight(newHeight);
            scale = g_scale;
            resize = true;
        }
        PushGeometryLocked(*view, result, source);
        if (view->rect != oldRect) SendRectEventLocked(*view);
    }
    if (resize) browser::Resize(handle, physicalWidth, physicalHeight, scale);
    return true;
}

bool PageSetEditable(ViewId handle, std::uint64_t document, bool focused) {
    std::lock_guard<std::mutex> lock(g_mutex);
    View* view = FindLocked(handle);
    if (view == nullptr || !view->configured || !view->hasDocument ||
        view->document != document) {
        return false;
    }
    view->editableFocused = focused;
    if (focused) {
        if (KeyboardEligible(view->alive, view->configured, view->visible, view->hasDocument,
                             view->clickThrough, view->keyboardCapture)) {
            ClaimKeyboardLocked(*view);
        }
    } else if (g_keyboardOwner == handle) {
        ReleaseKeyboardLocked();
    }
    return true;
}

std::string PageStateJson(ViewId handle, std::uint64_t document) {
    std::lock_guard<std::mutex> lock(g_mutex);
    View* view = FindLocked(handle);
    if (view == nullptr || !view->configured || !view->hasDocument ||
        view->document != document) {
        return "null";
    }
    nlohmann::json state;
    state["shown"] = view->visible;
    state["active"] = g_activeView == handle;
    state["keyboard"] = g_keyboardOwner == handle;
    state["editable"] = view->editableFocused;
    state["rect"] = nlohmann::json{{"x", view->rect.x},
                                   {"y", view->rect.y},
                                   {"width", view->rect.width},
                                   {"height", view->rect.height}};
    if (view->zMode == kZModeHardcodedTop) {
        state["zMode"] = "top";
    } else if (view->zMode == kZModeHardcodedBottom) {
        state["zMode"] = "bottom";
    } else {
        state["zMode"] = "auto";
    }
    state["z"] = view->z;
    return state.dump();
}

std::string PageRectJson(ViewId handle, std::uint64_t document) {
    std::lock_guard<std::mutex> lock(g_mutex);
    View* view = FindLocked(handle);
    if (view == nullptr || !view->configured || !view->hasDocument ||
        view->document != document) {
        return "null";
    }
    nlohmann::json rect;
    rect["x"] = view->rect.x;
    rect["y"] = view->rect.y;
    rect["width"] = view->rect.width;
    rect["height"] = view->rect.height;
    return rect.dump();
}

ViewId HitTestInteractive(std::int32_t x, std::int32_t y) {
    std::lock_guard<std::mutex> lock(g_mutex);
    std::vector<HitView> views;
    for (auto& pair : g_views) {
        View& view = *pair.second;
        if (!view.alive || !view.configured || !view.visible || !view.hasDocument) continue;
        if (IsEmpty(view.rect)) continue;
        HitView entry;
        const std::uint64_t id = reinterpret_cast<std::uint64_t>(AsHandle(&view));
        entry.id = id;
        entry.order.id = id;
        entry.order.band = view.zMode;
        entry.order.pinned = view.pinned;
        entry.order.z = view.z;
        entry.order.lastActiveSeq = view.lastActiveSeq;
        entry.order.createSeq = view.createSeq;
        entry.rect = ScaleRectToPhysical(view.rect, g_scale);
        entry.interactive = !view.clickThrough;
        views.push_back(entry);
    }
    const std::uint64_t hit = HitTestTopmost(std::move(views), x, y);
    return hit == 0 ? nullptr : reinterpret_cast<ViewId>(static_cast<std::uintptr_t>(hit));
}

bool IsInteractiveView(ViewId view) {
    if (view == nullptr) return false;
    std::lock_guard<std::mutex> lock(g_mutex);
    View* data = FindLocked(view);
    return data != nullptr && IsInteractiveLocked(*data);
}

bool GetInteractiveViewInfo(ViewId view, Rect* rect, std::uint64_t* document) {
    if (view == nullptr) return false;
    std::lock_guard<std::mutex> lock(g_mutex);
    View* data = FindLocked(view);
    if (data == nullptr || !IsInteractiveLocked(*data)) return false;
    if (rect != nullptr) *rect = ScaleRectToPhysical(data->rect, g_scale);
    if (document != nullptr) *document = data->document;
    return true;
}

void HandlePointerPress(ViewId target) {
    std::lock_guard<std::mutex> lock(g_mutex);
    View* targetView = nullptr;
    if (target != nullptr) {
        targetView = FindLocked(target);
        if (targetView == nullptr || !IsInteractiveLocked(*targetView)) targetView = nullptr;
    }
    const ViewId targetId = targetView != nullptr ? target : nullptr;
    if (g_keyboardOwner != nullptr && g_keyboardOwner != targetId) ReleaseKeyboardLocked();
    if (targetView != nullptr) {
        SetActiveLocked(*targetView, true);
    } else {
        ClearActiveLocked();
    }
}

bool KeyboardCaptureActive() {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_keyboardOwner != nullptr;
}

ViewId KeyboardCaptureOwner() {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_keyboardOwner;
}

}  // namespace engine
}  // namespace ck2ui
