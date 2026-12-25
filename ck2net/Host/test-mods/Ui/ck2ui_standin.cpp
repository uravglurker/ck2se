// Test-only CK2UI ABI stand-in for the ck2net test host. Not shipped. It implements
// the flat C ABI in memory and exports control functions the harness uses to inspect
// recorded calls and fire native callbacks.
#include "ck2ui_abi.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

struct Ck2UiView {
    std::string modId;
    std::string viewId;
    uint64_t generation = 0;
    bool hasDocument = false;
    bool visible = false;
    bool alive = true;
};

namespace {

std::mutex g_mutex;
Ck2UiCallbacks g_callbacks{};
bool g_callbacksSet = false;
uint32_t g_availability = kCk2UiAvailability_Starting;
std::string g_lastError = "the standin runtime is starting";
int32_t g_clientWidth = 1920;
int32_t g_clientHeight = 1080;
uint32_t g_phase = kCk2UiGamePhase_InGame;
uint8_t g_devtools = 1;
std::string g_origin;
bool g_holdLockDuringCallback = false;
std::vector<Ck2UiView*> g_views;
std::vector<std::string> g_commands;

bool EnvFlag(const char* name) {
    const char* text = std::getenv(name);
    return text != nullptr && text[0] != '\0' && std::strcmp(text, "0") != 0;
}

uint32_t ConfiguredVersion() {
    const char* text = std::getenv("CK2UI_STANDIN_VERSION");
    if (text != nullptr && text[0] != '\0') {
        const int value = std::atoi(text);
        if (value > 0) return static_cast<uint32_t>(value);
    }
    return CK2UI_ABI_VERSION;
}

void RecordLocked(const std::string& command) { g_commands.push_back(command); }

Ck2UiView* FindViewLocked(const char* modId, const char* viewId) {
    if (modId == nullptr || viewId == nullptr) return nullptr;
    for (Ck2UiView* view : g_views) {
        if (view->alive && view->modId == modId && view->viewId == viewId) return view;
    }
    return nullptr;
}

bool ValidView(Ck2UiView* view) { return view != nullptr && view->alive; }

bool IsLoopbackOrigin(const char* origin) {
    if (origin == nullptr) return false;
    constexpr const char* kPrefix = "http://127.0.0.1:";
    constexpr size_t kPrefixLength = 17;
    if (std::strncmp(origin, kPrefix, kPrefixLength) != 0) return false;
    const char* port = origin + kPrefixLength;
    if (*port == '\0') return false;
    uint32_t value = 0;
    int digits = 0;
    while (*port != '\0') {
        if (*port < '0' || *port > '9' || digits >= 5) return false;
        value = value * 10u + static_cast<uint32_t>(*port - '0');
        ++digits;
        ++port;
    }
    return digits > 0 && value >= 1 && value <= 65535;
}

uint8_t CK2UI_CALL ApiSetCallbacks(const Ck2UiCallbacks* callbacks) {
    if (callbacks == nullptr || callbacks->version != CK2UI_CALLBACKS_VERSION ||
        callbacks->structSize < sizeof(Ck2UiCallbacks)) {
        return 0;
    }
    if (EnvFlag("CK2UI_STANDIN_REFUSE_CALLBACKS")) return 0;
    std::lock_guard<std::mutex> lock(g_mutex);
    g_callbacks = *callbacks;
    g_callbacksSet = true;
    return 1;
}

uint32_t CK2UI_CALL ApiAvailability(void) {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_availability;
}

const char* CK2UI_CALL ApiLastError(void) {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_lastError.c_str();
}

uint32_t CK2UI_CALL ApiPhase(void) {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_phase;
}

uint8_t CK2UI_CALL ApiDevToolsEnabled(void) {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_devtools;
}

Ck2UiSize CK2UI_CALL ApiClientArea(void) {
    std::lock_guard<std::mutex> lock(g_mutex);
    Ck2UiSize size{};
    size.width = g_clientWidth;
    size.height = g_clientHeight;
    return size;
}

uint8_t CK2UI_CALL ApiViewCreate(const char* modId, const char* viewId, Ck2UiView** outView) {
    if (outView != nullptr) *outView = nullptr;
    if (modId == nullptr || viewId == nullptr || modId[0] == '\0' || viewId[0] == '\0') return 0;
    std::lock_guard<std::mutex> lock(g_mutex);
    const std::string name = std::string(modId) + "/" + viewId;
    if (g_availability != kCk2UiAvailability_Available) {
        RecordLocked("viewcreate-refused:" + name);
        return 0;
    }
    if (FindViewLocked(modId, viewId) != nullptr) {
        RecordLocked("viewcreate-duplicate:" + name);
        return 0;
    }
    auto* view = new Ck2UiView();
    view->modId = modId;
    view->viewId = viewId;
    g_views.push_back(view);
    if (outView != nullptr) *outView = view;
    RecordLocked("viewcreate:" + name);
    return 1;
}

uint8_t CK2UI_CALL ApiViewConfigure(Ck2UiView* view, const Ck2UiViewConfig* config) {
    if (!ValidView(view) || config == nullptr || config->structSize < sizeof(Ck2UiViewConfig))
        return 0;
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!view->alive) return 0;
    char summary[768];
    const char* source = config->source != nullptr ? config->source : "";
    std::snprintf(summary, sizeof(summary),
        "configure:%s/%s:source=%s;rect=%d,%d,%d,%d;hasRect=%u;"
        "min=%d,%d;max=%d,%d;opacity=%g;z=%d;zMode=%u;hAnchor=%u;vAnchor=%u;"
        "flags=%u%u%u%u%u%u%u%u%u%u",
        view->modId.c_str(), view->viewId.c_str(), source,
        config->rect.x, config->rect.y, config->rect.width, config->rect.height,
        static_cast<unsigned>(config->hasRect),
        config->minWidth, config->minHeight, config->maxWidth, config->maxHeight,
        config->opacity, config->z, static_cast<unsigned>(config->zMode),
        static_cast<unsigned>(config->horizontalAnchor),
        static_cast<unsigned>(config->verticalAnchor),
        static_cast<unsigned>(config->resizable), static_cast<unsigned>(config->movable),
        static_cast<unsigned>(config->draggable), static_cast<unsigned>(config->tossable),
        static_cast<unsigned>(config->clickThrough), static_cast<unsigned>(config->bounceoff),
        static_cast<unsigned>(config->keyboardCapture), static_cast<unsigned>(config->pinned),
        static_cast<unsigned>(config->visibleOnStart), static_cast<unsigned>(config->audioEnabled));
    RecordLocked(summary);
    return 1;
}

void CK2UI_CALL ApiViewDestroy(Ck2UiView* view) {
    if (view == nullptr) return;
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!view->alive) return;
    view->alive = false;
    RecordLocked("destroy:" + view->modId + "/" + view->viewId);
}

uint8_t CK2UI_CALL ApiViewShow(Ck2UiView* view) {
    if (!ValidView(view)) return 0;
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!view->alive) return 0;
    if (!view->hasDocument) {
        view->hasDocument = true;
        ++view->generation;
    }
    view->visible = true;
    RecordLocked("show:" + view->modId + "/" + view->viewId);
    return 1;
}

uint8_t CK2UI_CALL ApiViewHide(Ck2UiView* view) {
    if (!ValidView(view)) return 0;
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!view->alive || !view->hasDocument) return 0;
    view->visible = false;
    RecordLocked("hide:" + view->modId + "/" + view->viewId);
    return 1;
}

uint8_t CK2UI_CALL ApiViewClose(Ck2UiView* view) {
    if (!ValidView(view)) return 0;
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!view->alive) return 0;
    view->hasDocument = false;
    view->visible = false;
    RecordLocked("close:" + view->modId + "/" + view->viewId);
    return 1;
}

uint8_t CK2UI_CALL ApiViewReload(Ck2UiView* view) {
    if (!ValidView(view)) return 0;
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!view->alive || !view->hasDocument) return 0;
    ++view->generation;
    RecordLocked("reload:" + view->modId + "/" + view->viewId);
    return 1;
}

uint8_t CK2UI_CALL ApiViewNavigate(Ck2UiView* view, const char* source) {
    if (!ValidView(view) || source == nullptr) return 0;
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!view->alive || !view->hasDocument) return 0;
    ++view->generation;
    RecordLocked("navigate:" + view->modId + "/" + view->viewId + ":" + source);
    return 1;
}

uint8_t CK2UI_CALL ApiViewSetRect(Ck2UiView* view, Ck2UiRect rect) {
    if (!ValidView(view)) return 0;
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!view->alive) return 0;
    char summary[160];
    std::snprintf(summary, sizeof(summary), "setrect:%s/%s:%d,%d,%d,%d",
        view->modId.c_str(), view->viewId.c_str(), rect.x, rect.y, rect.width, rect.height);
    RecordLocked(summary);
    return 1;
}

uint8_t CK2UI_CALL ApiViewMoveTo(Ck2UiView* view, int32_t x, int32_t y) {
    if (!ValidView(view)) return 0;
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!view->alive) return 0;
    RecordLocked("moveto:" + view->modId + "/" + view->viewId + ":" + std::to_string(x) + "," +
        std::to_string(y));
    return 1;
}

uint8_t CK2UI_CALL ApiViewResize(Ck2UiView* view, int32_t width, int32_t height) {
    if (!ValidView(view)) return 0;
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!view->alive) return 0;
    RecordLocked("resize:" + view->modId + "/" + view->viewId + ":" + std::to_string(width) +
        "," + std::to_string(height));
    return 1;
}

uint8_t CK2UI_CALL ApiViewSetAnchors(Ck2UiView* view, uint32_t horizontal, uint32_t vertical) {
    if (!ValidView(view)) return 0;
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!view->alive) return 0;
    RecordLocked("setanchors:" + view->modId + "/" + view->viewId + ":" +
        std::to_string(horizontal) + "," + std::to_string(vertical));
    return 1;
}

uint8_t CK2UI_CALL ApiViewFocus(Ck2UiView* view) {
    if (!ValidView(view)) return 0;
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!view->alive) return 0;
    RecordLocked("focus:" + view->modId + "/" + view->viewId);
    return 1;
}

uint8_t CK2UI_CALL ApiViewReleaseKeyboard(Ck2UiView* view) {
    if (!ValidView(view)) return 0;
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!view->alive) return 0;
    RecordLocked("releasekeyboard:" + view->modId + "/" + view->viewId);
    return 1;
}

uint8_t CK2UI_CALL ApiViewSend(Ck2UiView* view, const char* type, const char* json) {
    if (!ValidView(view) || type == nullptr || json == nullptr) return 0;
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!view->alive) return 0;
    RecordLocked("send:" + view->modId + "/" + view->viewId + ":" + type + ":" + json);
    return 1;
}

uint8_t CK2UI_CALL ApiViewSetAudioEnabled(Ck2UiView* view, uint8_t enabled) {
    if (!ValidView(view)) return 0;
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!view->alive) return 0;
    RecordLocked("audioenabled:" + view->modId + "/" + view->viewId + ":" +
        (enabled != 0 ? "1" : "0"));
    return 1;
}

uint8_t CK2UI_CALL ApiViewOpenDevTools(Ck2UiView* view) {
    if (!ValidView(view)) return 0;
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!view->alive) return 0;
    RecordLocked("devtools:" + view->modId + "/" + view->viewId);
    return 1;
}

uint8_t CK2UI_CALL ApiAllowRemoteOrigin(const char* modId, const char* origin) {
    if (modId == nullptr || origin == nullptr) return 0;
    std::lock_guard<std::mutex> lock(g_mutex);
    RecordLocked("origin:" + std::string(modId) + ":" + origin);
    return 1;
}

uint8_t CK2UI_CALL ApiSetAudio(const char* modId, uint8_t muted, double volume) {
    if (modId == nullptr) return 0;
    std::lock_guard<std::mutex> lock(g_mutex);
    char summary[160];
    std::snprintf(summary, sizeof(summary), "audio:%s:%u:%g", modId,
        static_cast<unsigned>(muted), volume);
    RecordLocked(summary);
    return 1;
}

uint8_t CK2UI_CALL ApiSetOrigin(const char* origin) {
    if (!IsLoopbackOrigin(origin)) return 0;
    if (EnvFlag("CK2UI_STANDIN_REFUSE_ORIGIN")) return 0;
    std::lock_guard<std::mutex> lock(g_mutex);
    g_origin = origin;
    RecordLocked("setorigin:" + std::string(origin));
    return 1;
}

const Ck2UiApi& BuildApi() {
    static const Ck2UiApi api = [] {
        Ck2UiApi table{};
        table.abiVersion = ConfiguredVersion();
        table.structSize = sizeof(Ck2UiApi);
        const char* configuredSize = std::getenv("CK2UI_STANDIN_TABLE_SIZE");
        if (configuredSize != nullptr && configuredSize[0] != '\0') {
            const int size = std::atoi(configuredSize);
            if (size > 0) table.structSize = static_cast<uint32_t>(size);
        }
        table.SetCallbacks = &ApiSetCallbacks;
        table.Availability = &ApiAvailability;
        table.LastError = &ApiLastError;
        table.Phase = &ApiPhase;
        table.DevToolsEnabled = &ApiDevToolsEnabled;
        table.ClientArea = &ApiClientArea;
        table.ViewCreate = &ApiViewCreate;
        table.ViewConfigure = &ApiViewConfigure;
        table.ViewDestroy = &ApiViewDestroy;
        table.ViewShow = &ApiViewShow;
        table.ViewHide = &ApiViewHide;
        table.ViewClose = &ApiViewClose;
        table.ViewReload = &ApiViewReload;
        table.ViewNavigate = &ApiViewNavigate;
        table.ViewSetRect = &ApiViewSetRect;
        table.ViewMoveTo = &ApiViewMoveTo;
        table.ViewResize = &ApiViewResize;
        table.ViewSetAnchors = &ApiViewSetAnchors;
        table.ViewFocus = &ApiViewFocus;
        table.ViewReleaseKeyboard = &ApiViewReleaseKeyboard;
        table.ViewSend = &ApiViewSend;
        table.ViewSetAudioEnabled = &ApiViewSetAudioEnabled;
        table.ViewOpenDevTools = &ApiViewOpenDevTools;
        table.AllowRemoteOrigin = &ApiAllowRemoteOrigin;
        table.SetAudio = &ApiSetAudio;
        table.SetOrigin = &ApiSetOrigin;
        if (EnvFlag("CK2UI_STANDIN_NULL_ENTRY")) table.ViewFocus = nullptr;
        return table;
    }();
    return api;
}

Ck2UiView* ViewAt(int index) {
    if (index < 0 || static_cast<size_t>(index) >= g_views.size()) return nullptr;
    return g_views[static_cast<size_t>(index)];
}

}  // namespace

CK2UI_API uint32_t CK2UI_CALL Ck2ui_AbiVersion(void) { return ConfiguredVersion(); }

#ifndef CK2UI_STANDIN_NO_GETAPI
CK2UI_API const Ck2UiApi* CK2UI_CALL Ck2ui_GetApi(void) {
    if (EnvFlag("CK2UI_STANDIN_NULL_TABLE")) return nullptr;
    return &BuildApi();
}
#endif

extern "C" __declspec(dllexport) void __cdecl ck2ui_standin_reset(uint32_t availability,
                                                                   int32_t width,
                                                                   int32_t height) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_availability = availability;
    g_lastError = availability == kCk2UiAvailability_Available
        ? std::string()
        : std::string("the standin runtime is not available");
    g_clientWidth = width;
    g_clientHeight = height;
    g_phase = kCk2UiGamePhase_InGame;
    g_devtools = 1;
    g_origin.clear();
    g_holdLockDuringCallback = false;
    g_callbacks = Ck2UiCallbacks{};
    g_callbacksSet = false;
    g_commands.clear();
    g_views.clear();
}

extern "C" __declspec(dllexport) void __cdecl ck2ui_standin_set_phase(uint32_t phase) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_phase = phase;
}

extern "C" __declspec(dllexport) void __cdecl ck2ui_standin_set_devtools(uint8_t enabled) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_devtools = enabled;
}

extern "C" __declspec(dllexport) void __cdecl ck2ui_standin_set_hold_lock(uint8_t enabled) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_holdLockDuringCallback = enabled != 0;
}

extern "C" __declspec(dllexport) uint32_t __cdecl ck2ui_standin_availability(void) {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_availability;
}

extern "C" __declspec(dllexport) int __cdecl ck2ui_standin_command_count(void) {
    std::lock_guard<std::mutex> lock(g_mutex);
    return static_cast<int>(g_commands.size());
}

extern "C" __declspec(dllexport) int __cdecl ck2ui_standin_command(int index, char* buffer,
                                                                   int capacity) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (index < 0 || static_cast<size_t>(index) >= g_commands.size()) return -1;
    const std::string& command = g_commands[static_cast<size_t>(index)];
    const int length = static_cast<int>(command.size());
    if (buffer == nullptr || capacity <= length) return length;
    std::memcpy(buffer, command.data(), static_cast<size_t>(length));
    buffer[length] = '\0';
    return length;
}

extern "C" __declspec(dllexport) int __cdecl ck2ui_standin_view_count(void) {
    std::lock_guard<std::mutex> lock(g_mutex);
    return static_cast<int>(g_views.size());
}

extern "C" __declspec(dllexport) int __cdecl ck2ui_standin_find_view(const char* modId,
                                                                     const char* viewId) {
    std::lock_guard<std::mutex> lock(g_mutex);
    for (size_t index = 0; index < g_views.size(); ++index) {
        const Ck2UiView* view = g_views[index];
        if (view->alive && modId != nullptr && viewId != nullptr && view->modId == modId &&
            view->viewId == viewId)
            return static_cast<int>(index);
    }
    return -1;
}

extern "C" __declspec(dllexport) uint64_t __cdecl ck2ui_standin_view_document(int index) {
    std::lock_guard<std::mutex> lock(g_mutex);
    Ck2UiView* view = ViewAt(index);
    return view != nullptr ? view->generation : 0;
}

extern "C" __declspec(dllexport) void __cdecl ck2ui_standin_fire_availability(
    uint32_t availability, const char* lastError) {
    std::unique_lock<std::mutex> lock(g_mutex);
    g_availability = availability;
    g_lastError = lastError != nullptr ? lastError : "";
    Ck2UiCallbacks callbacks = g_callbacksSet ? g_callbacks : Ck2UiCallbacks{};
    const std::string error = g_lastError;
    if (!g_holdLockDuringCallback) lock.unlock();
    if (callbacks.availabilityChanged != nullptr)
        callbacks.availabilityChanged(callbacks.user, availability, error.c_str());
}

extern "C" __declspec(dllexport) void __cdecl ck2ui_standin_fire_client_area(int32_t width,
                                                                              int32_t height) {
    std::unique_lock<std::mutex> lock(g_mutex);
    g_clientWidth = width;
    g_clientHeight = height;
    Ck2UiCallbacks callbacks = g_callbacksSet ? g_callbacks : Ck2UiCallbacks{};
    if (!g_holdLockDuringCallback) lock.unlock();
    if (callbacks.clientAreaChanged != nullptr) {
        Ck2UiSize size{};
        size.width = width;
        size.height = height;
        callbacks.clientAreaChanged(callbacks.user, size);
    }
}

extern "C" __declspec(dllexport) void __cdecl ck2ui_standin_fire_shown(int index,
                                                                       uint64_t document) {
    std::unique_lock<std::mutex> lock(g_mutex);
    Ck2UiView* view = ViewAt(index);
    Ck2UiCallbacks callbacks = g_callbacksSet ? g_callbacks : Ck2UiCallbacks{};
    if (!g_holdLockDuringCallback) lock.unlock();
    if (view != nullptr && callbacks.viewShown != nullptr)
        callbacks.viewShown(callbacks.user, view, document);
}

extern "C" __declspec(dllexport) void __cdecl ck2ui_standin_fire_ready(int index,
                                                                       uint64_t document) {
    std::unique_lock<std::mutex> lock(g_mutex);
    Ck2UiView* view = ViewAt(index);
    Ck2UiCallbacks callbacks = g_callbacksSet ? g_callbacks : Ck2UiCallbacks{};
    if (!g_holdLockDuringCallback) lock.unlock();
    if (view != nullptr && callbacks.viewReady != nullptr)
        callbacks.viewReady(callbacks.user, view, document);
}

extern "C" __declspec(dllexport) void __cdecl ck2ui_standin_fire_message(
    int index, uint64_t document, const char* type, const char* json) {
    std::unique_lock<std::mutex> lock(g_mutex);
    Ck2UiView* view = ViewAt(index);
    Ck2UiCallbacks callbacks = g_callbacksSet ? g_callbacks : Ck2UiCallbacks{};
    if (!g_holdLockDuringCallback) lock.unlock();
    if (view != nullptr && callbacks.viewMessage != nullptr)
        callbacks.viewMessage(callbacks.user, view, document, type, json);
}

extern "C" __declspec(dllexport) void __cdecl ck2ui_standin_fire_closed(
    int index, uint64_t document, uint32_t reason) {
    std::unique_lock<std::mutex> lock(g_mutex);
    Ck2UiView* view = ViewAt(index);
    if (view != nullptr) {
        view->hasDocument = false;
        view->visible = false;
    }
    Ck2UiCallbacks callbacks = g_callbacksSet ? g_callbacks : Ck2UiCallbacks{};
    if (!g_holdLockDuringCallback) lock.unlock();
    if (view != nullptr && callbacks.viewClosed != nullptr)
        callbacks.viewClosed(callbacks.user, view, document, reason);
}

extern "C" __declspec(dllexport) void __cdecl ck2ui_standin_fire_failed(
    int index, uint64_t document, const char* error) {
    std::unique_lock<std::mutex> lock(g_mutex);
    Ck2UiView* view = ViewAt(index);
    if (view != nullptr) {
        view->hasDocument = false;
        view->visible = false;
    }
    Ck2UiCallbacks callbacks = g_callbacksSet ? g_callbacks : Ck2UiCallbacks{};
    if (!g_holdLockDuringCallback) lock.unlock();
    if (view != nullptr && callbacks.viewFailed != nullptr)
        callbacks.viewFailed(callbacks.user, view, document, error);
}

extern "C" __declspec(dllexport) void __cdecl ck2ui_standin_fire_keyboard(
    int index, uint64_t document, uint8_t captured) {
    std::unique_lock<std::mutex> lock(g_mutex);
    Ck2UiView* view = ViewAt(index);
    Ck2UiCallbacks callbacks = g_callbacksSet ? g_callbacks : Ck2UiCallbacks{};
    if (!g_holdLockDuringCallback) lock.unlock();
    if (view != nullptr && callbacks.viewKeyboardChanged != nullptr)
        callbacks.viewKeyboardChanged(callbacks.user, view, document, captured);
}

extern "C" __declspec(dllexport) void __cdecl ck2ui_standin_fire_geometry(
    int index, uint64_t document, int32_t x, int32_t y, int32_t width, int32_t height,
    uint32_t source) {
    std::unique_lock<std::mutex> lock(g_mutex);
    Ck2UiView* view = ViewAt(index);
    Ck2UiCallbacks callbacks = g_callbacksSet ? g_callbacks : Ck2UiCallbacks{};
    if (!g_holdLockDuringCallback) lock.unlock();
    if (view != nullptr && callbacks.viewGeometryChanged != nullptr) {
        Ck2UiRect rect{};
        rect.x = x;
        rect.y = y;
        rect.width = width;
        rect.height = height;
        callbacks.viewGeometryChanged(callbacks.user, view, document, rect, source);
    }
}
