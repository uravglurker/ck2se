// Flat C ABI entry points for CK2UI.dll. The table is append-only; behaviour lives in
// the engine, browser and renderer modules behind these wrappers.
#include "ck2ui_abi.h"
#include "ck2ui_internal.h"

namespace {

template <typename T, typename Fn>
T Guard(Fn&& fn, T fallback) {
    try {
        return fn();
    } catch (...) {
        return fallback;
    }
}

std::uint8_t CK2UI_CALL ApiSetCallbacks(const Ck2UiCallbacks* callbacks) {
    return Guard<std::uint8_t>([&] { return ck2ui::engine::SetCallbacks(callbacks); }, 0);
}

std::uint32_t CK2UI_CALL ApiAvailability(void) {
    return Guard<std::uint32_t>([] { return ck2ui::engine::Availability(); },
                                kCk2UiAvailability_Unavailable);
}

const char* CK2UI_CALL ApiLastError(void) {
    return Guard<const char*>([] { return ck2ui::engine::LastError(); },
                              "the web UI runtime state is unavailable");
}

std::uint32_t CK2UI_CALL ApiPhase(void) {
    return Guard<std::uint32_t>([] { return ck2ui::engine::Phase(); },
                                kCk2UiGamePhase_Unknown);
}

std::uint8_t CK2UI_CALL ApiDevToolsEnabled(void) {
    return Guard<std::uint8_t>([] { return ck2ui::engine::DevToolsEnabled(); }, 0);
}

Ck2UiSize CK2UI_CALL ApiClientArea(void) {
    return Guard<Ck2UiSize>([] { return ck2ui::engine::ClientArea(); }, Ck2UiSize{});
}

std::uint8_t CK2UI_CALL ApiViewCreate(const char* modId, const char* viewId,
                                      Ck2UiView** outView) {
    return Guard<std::uint8_t>(
        [&] { return ck2ui::engine::ViewCreate(modId, viewId, outView); }, 0);
}

std::uint8_t CK2UI_CALL ApiViewConfigure(Ck2UiView* view, const Ck2UiViewConfig* config) {
    return Guard<std::uint8_t>([&] { return ck2ui::engine::ViewConfigure(view, config); }, 0);
}

void CK2UI_CALL ApiViewDestroy(Ck2UiView* view) {
    try {
        ck2ui::engine::ViewDestroy(view);
    } catch (...) {
    }
}

std::uint8_t CK2UI_CALL ApiViewShow(Ck2UiView* view) {
    return Guard<std::uint8_t>([&] { return ck2ui::engine::ViewShow(view); }, 0);
}

std::uint8_t CK2UI_CALL ApiViewHide(Ck2UiView* view) {
    return Guard<std::uint8_t>([&] { return ck2ui::engine::ViewHide(view); }, 0);
}

std::uint8_t CK2UI_CALL ApiViewClose(Ck2UiView* view) {
    return Guard<std::uint8_t>([&] { return ck2ui::engine::ViewClose(view); }, 0);
}

std::uint8_t CK2UI_CALL ApiViewReload(Ck2UiView* view) {
    return Guard<std::uint8_t>([&] { return ck2ui::engine::ViewReload(view); }, 0);
}

std::uint8_t CK2UI_CALL ApiViewNavigate(Ck2UiView* view, const char* source) {
    return Guard<std::uint8_t>([&] { return ck2ui::engine::ViewNavigate(view, source); }, 0);
}

std::uint8_t CK2UI_CALL ApiViewSetRect(Ck2UiView* view, Ck2UiRect rect) {
    return Guard<std::uint8_t>([&] { return ck2ui::engine::ViewSetRect(view, rect); }, 0);
}

std::uint8_t CK2UI_CALL ApiViewMoveTo(Ck2UiView* view, std::int32_t x, std::int32_t y) {
    return Guard<std::uint8_t>([&] { return ck2ui::engine::ViewMoveTo(view, x, y); }, 0);
}

std::uint8_t CK2UI_CALL ApiViewResize(Ck2UiView* view, std::int32_t width, std::int32_t height) {
    return Guard<std::uint8_t>([&] { return ck2ui::engine::ViewResize(view, width, height); },
                               0);
}

std::uint8_t CK2UI_CALL ApiViewSetAnchors(Ck2UiView* view, std::uint32_t horizontal,
                                          std::uint32_t vertical) {
    return Guard<std::uint8_t>(
        [&] { return ck2ui::engine::ViewSetAnchors(view, horizontal, vertical); }, 0);
}

std::uint8_t CK2UI_CALL ApiViewFocus(Ck2UiView* view) {
    return Guard<std::uint8_t>([&] { return ck2ui::engine::ViewFocus(view); }, 0);
}

std::uint8_t CK2UI_CALL ApiViewReleaseKeyboard(Ck2UiView* view) {
    return Guard<std::uint8_t>([&] { return ck2ui::engine::ViewReleaseKeyboard(view); }, 0);
}

std::uint8_t CK2UI_CALL ApiViewSend(Ck2UiView* view, const char* type, const char* json) {
    return Guard<std::uint8_t>([&] { return ck2ui::engine::ViewSend(view, type, json); }, 0);
}

std::uint8_t CK2UI_CALL ApiViewSetAudioEnabled(Ck2UiView* view, std::uint8_t enabled) {
    return Guard<std::uint8_t>(
        [&] { return ck2ui::engine::ViewSetAudioEnabled(view, enabled); }, 0);
}

std::uint8_t CK2UI_CALL ApiViewOpenDevTools(Ck2UiView* view) {
    return Guard<std::uint8_t>([&] { return ck2ui::engine::ViewOpenDevTools(view); }, 0);
}

std::uint8_t CK2UI_CALL ApiAllowRemoteOrigin(const char* modId, const char* origin) {
    return Guard<std::uint8_t>(
        [&] { return ck2ui::engine::AllowRemoteOrigin(modId, origin); }, 0);
}

std::uint8_t CK2UI_CALL ApiSetAudio(const char* modId, std::uint8_t muted, double volume) {
    return Guard<std::uint8_t>(
        [&] { return ck2ui::engine::SetAudio(modId, muted, volume); }, 0);
}

std::uint8_t CK2UI_CALL ApiSetOrigin(const char* origin) {
    return Guard<std::uint8_t>(
        [&] { return static_cast<std::uint8_t>(ck2ui::engine::SetOrigin(origin) ? 1 : 0); },
        static_cast<std::uint8_t>(0));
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

CK2UI_API std::uint32_t CK2UI_CALL Ck2ui_AbiVersion(void) { return CK2UI_ABI_VERSION; }

CK2UI_API const Ck2UiApi* CK2UI_CALL Ck2ui_GetApi(void) { return &BuildApi(); }
