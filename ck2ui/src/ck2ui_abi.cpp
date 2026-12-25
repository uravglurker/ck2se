// Stub backend for the flat CK2UI host ABI. The scaffold reports Unavailable and
// refuses every state-changing request; the browser, capture, compositing and input
// work arrives in later changes behind this same table.
#include "ck2ui_abi.h"

#include <cstring>
#include <mutex>
#include <string>

namespace {

std::mutex g_stateMutex;
Ck2UiCallbacks g_callbacks{};
bool g_callbacksRegistered = false;
std::string g_origin;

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
    std::lock_guard<std::mutex> lock(g_stateMutex);
    g_callbacks = *callbacks;
    g_callbacksRegistered = true;
    return 1;
}

uint32_t CK2UI_CALL ApiAvailability(void) { return kCk2UiAvailability_Unavailable; }

const char* CK2UI_CALL ApiLastError(void) {
    return "the CK2UI browser backend is unavailable in this build";
}

uint32_t CK2UI_CALL ApiPhase(void) { return kCk2UiGamePhase_Unknown; }

uint8_t CK2UI_CALL ApiDevToolsEnabled(void) { return 0; }

Ck2UiSize CK2UI_CALL ApiClientArea(void) {
    Ck2UiSize size{};
    return size;
}

uint8_t CK2UI_CALL ApiViewCreate(const char* modId, const char* viewId,
                                 Ck2UiView** outView) {
    (void)modId;
    (void)viewId;
    if (outView != nullptr) *outView = nullptr;
    return 0;
}

uint8_t CK2UI_CALL ApiViewConfigure(Ck2UiView* view, const Ck2UiViewConfig* config) {
    (void)view;
    (void)config;
    return 0;
}

void CK2UI_CALL ApiViewDestroy(Ck2UiView* view) { (void)view; }

uint8_t CK2UI_CALL ApiViewShow(Ck2UiView* view) {
    (void)view;
    return 0;
}

uint8_t CK2UI_CALL ApiViewHide(Ck2UiView* view) {
    (void)view;
    return 0;
}

uint8_t CK2UI_CALL ApiViewClose(Ck2UiView* view) {
    (void)view;
    return 0;
}

uint8_t CK2UI_CALL ApiViewReload(Ck2UiView* view) {
    (void)view;
    return 0;
}

uint8_t CK2UI_CALL ApiViewNavigate(Ck2UiView* view, const char* source) {
    (void)view;
    (void)source;
    return 0;
}

uint8_t CK2UI_CALL ApiViewSetRect(Ck2UiView* view, Ck2UiRect rect) {
    (void)view;
    (void)rect;
    return 0;
}

uint8_t CK2UI_CALL ApiViewMoveTo(Ck2UiView* view, int32_t x, int32_t y) {
    (void)view;
    (void)x;
    (void)y;
    return 0;
}

uint8_t CK2UI_CALL ApiViewResize(Ck2UiView* view, int32_t width, int32_t height) {
    (void)view;
    (void)width;
    (void)height;
    return 0;
}

uint8_t CK2UI_CALL ApiViewSetAnchors(Ck2UiView* view, uint32_t horizontal,
                                     uint32_t vertical) {
    (void)view;
    (void)horizontal;
    (void)vertical;
    return 0;
}

uint8_t CK2UI_CALL ApiViewFocus(Ck2UiView* view) {
    (void)view;
    return 0;
}

uint8_t CK2UI_CALL ApiViewReleaseKeyboard(Ck2UiView* view) {
    (void)view;
    return 0;
}

uint8_t CK2UI_CALL ApiViewSend(Ck2UiView* view, const char* type, const char* json) {
    (void)view;
    (void)type;
    (void)json;
    return 0;
}

uint8_t CK2UI_CALL ApiViewSetAudioEnabled(Ck2UiView* view, uint8_t enabled) {
    (void)view;
    (void)enabled;
    return 0;
}

uint8_t CK2UI_CALL ApiViewOpenDevTools(Ck2UiView* view) {
    (void)view;
    return 0;
}

uint8_t CK2UI_CALL ApiAllowRemoteOrigin(const char* modId, const char* origin) {
    (void)modId;
    (void)origin;
    return 0;
}

uint8_t CK2UI_CALL ApiSetAudio(const char* modId, uint8_t muted, double volume) {
    (void)modId;
    (void)muted;
    (void)volume;
    return 0;
}

uint8_t CK2UI_CALL ApiSetOrigin(const char* origin) {
    if (!IsLoopbackOrigin(origin)) return 0;
    std::lock_guard<std::mutex> lock(g_stateMutex);
    g_origin = origin;
    return 1;
}

const Ck2UiApi& BuildApi() {
    static const Ck2UiApi api = [] {
        Ck2UiApi table{};
        table.abiVersion = CK2UI_ABI_VERSION;
        table.structSize = sizeof(Ck2UiApi);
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
        return table;
    }();
    return api;
}

}  // namespace

CK2UI_API uint32_t CK2UI_CALL Ck2ui_AbiVersion(void) { return CK2UI_ABI_VERSION; }

CK2UI_API const Ck2UiApi* CK2UI_CALL Ck2ui_GetApi(void) { return &BuildApi(); }

// Keep the callback copy referenced so a future availability change can use it.
bool Ck2uiCallbacksRegistered() {
    std::lock_guard<std::mutex> lock(g_stateMutex);
    return g_callbacksRegistered;
}
