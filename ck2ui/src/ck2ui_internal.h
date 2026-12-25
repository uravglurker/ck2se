#pragma once

#include "ck2se_plugin_api.h"
#include "ck2ui_abi.h"
#include "ck2ui_core.h"

#include <cstdint>
#include <string>
#include <vector>

namespace ck2ui {

using ViewId = Ck2UiView*;
using LogSink = void (*)(std::uint32_t level, const char* text);

void SetLogSink(LogSink sink);
void Log(std::uint32_t level, const char* format, ...);

namespace engine {

void SetUserDataDirectory(std::wstring directory);
const std::wstring& UserDataDirectory();

bool SetOrigin(const char* origin);
std::uint8_t SetCallbacks(const Ck2UiCallbacks* callbacks);
std::uint32_t Availability();
const char* LastError();
std::uint32_t Phase();
std::uint8_t DevToolsEnabled();
Ck2UiSize ClientArea();

std::uint8_t ViewCreate(const char* modId, const char* viewId, Ck2UiView** outView);
std::uint8_t ViewConfigure(Ck2UiView* view, const Ck2UiViewConfig* config);
void ViewDestroy(Ck2UiView* view);
std::uint8_t ViewShow(Ck2UiView* view);
std::uint8_t ViewHide(Ck2UiView* view);
std::uint8_t ViewClose(Ck2UiView* view);
std::uint8_t ViewReload(Ck2UiView* view);
std::uint8_t ViewNavigate(Ck2UiView* view, const char* source);
std::uint8_t ViewSetRect(Ck2UiView* view, Ck2UiRect rect);
std::uint8_t ViewMoveTo(Ck2UiView* view, std::int32_t x, std::int32_t y);
std::uint8_t ViewResize(Ck2UiView* view, std::int32_t width, std::int32_t height);
std::uint8_t ViewSetAnchors(Ck2UiView* view, std::uint32_t horizontal, std::uint32_t vertical);
std::uint8_t ViewFocus(Ck2UiView* view);
std::uint8_t ViewReleaseKeyboard(Ck2UiView* view);
std::uint8_t ViewSend(Ck2UiView* view, const char* type, const char* json);
std::uint8_t ViewSetAudioEnabled(Ck2UiView* view, std::uint8_t enabled);
std::uint8_t ViewOpenDevTools(Ck2UiView* view);
std::uint8_t AllowRemoteOrigin(const char* modId, const char* origin);
std::uint8_t SetAudio(const char* modId, std::uint8_t muted, double volume);

// Browser worker notifications (any thread).
void WorkerSetAvailability(std::uint32_t availability, const char* error);
void WorkerNotifyViewShown(ViewId view, std::uint64_t document);
void WorkerNotifyViewReady(ViewId view, std::uint64_t document);
void WorkerNotifyViewFailed(ViewId view, std::uint64_t document, const char* error);

// Game-thread render/event pump.
struct RenderView {
    ViewId view = nullptr;
    Rect rect{};
    double opacity = 1.0;
};

void UpdateClientArea(std::int32_t width, std::int32_t height);
void PumpGameEvents();
bool AnyVisibleView();
bool IsViewAlive(ViewId view);
std::vector<RenderView> SnapshotRenderViews();

}  // namespace engine

namespace browser {

bool Start(const std::wstring& userDataDirectory);
void Stop();
void CreateDocument(ViewId view, std::wstring url, std::uint64_t document, std::uint32_t width,
                     std::uint32_t height);
void Show(ViewId view, std::uint32_t width, std::uint32_t height);
void Hide(ViewId view);
void CloseDocument(ViewId view);
void Navigate(ViewId view, std::wstring url, std::uint64_t document);
void Reload(ViewId view, std::wstring url, std::uint64_t document);
void Resize(ViewId view, std::uint32_t width, std::uint32_t height);
void DestroyView(ViewId view);
bool TakeLatestFrame(ViewId view, std::uint64_t* lastSequence, std::vector<std::uint8_t>& buffer,
                     std::uint32_t& width, std::uint32_t& height);
void ClearFrame(ViewId view);

}  // namespace browser

namespace render {

bool InstallPresentHook(PluginHandle plugin, const Ck2seTrampolineInterface* trampoline);
void Shutdown();

}  // namespace render

}  // namespace ck2ui
