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
void WorkerNotifyViewMessage(ViewId view, std::uint64_t document, const char* type,
                             const char* json);

// Page bridge requests (called from the browser worker thread).
bool PageRequestShow(ViewId from, std::uint64_t document, const char* targetViewId);
bool PageRequestHide(ViewId from, std::uint64_t document);
bool PageClose(ViewId from, std::uint64_t document);
bool PageFocus(ViewId from, std::uint64_t document);
bool PageBlur(ViewId from, std::uint64_t document);
bool PageReleaseKeyboard(ViewId from, std::uint64_t document);
bool PageSetRect(ViewId view, std::uint64_t document, std::int32_t x, std::int32_t y,
                 std::int32_t width, std::int32_t height);
bool PageSetEditable(ViewId view, std::uint64_t document, bool focused);
std::string PageStateJson(ViewId view, std::uint64_t document);
std::string PageRectJson(ViewId view, std::uint64_t document);

// Input hooks and routing (game thread). Pointer coordinates are physical
// backbuffer pixels (SDL client coordinates); view rects are logical UI units.
ViewId HitTestInteractive(std::int32_t x, std::int32_t y);
bool IsInteractiveView(ViewId view);
// Returns the view's rect in physical backbuffer pixels.
bool GetInteractiveViewInfo(ViewId view, Rect* rect, std::uint64_t* document);
void HandlePointerPress(ViewId target);
bool KeyboardCaptureActive();
ViewId KeyboardCaptureOwner();

// Game-thread render/event pump.
struct RenderView {
    ViewId view = nullptr;
    Rect rect{};  // physical backbuffer pixels
    double opacity = 1.0;
};

// Reports the backbuffer size (physical pixels) and the game UI scale
// (backbuffer pixels per logical UI unit; <= 0 keeps the current scale).
void UpdateDisplay(std::int32_t physicalWidth, std::int32_t physicalHeight, double scale);
void PumpGameEvents();
bool AnyVisibleView();
bool IsViewAlive(ViewId view);
std::vector<RenderView> SnapshotRenderViews();

}  // namespace engine

namespace browser {

bool Start(const std::wstring& userDataDirectory);
void Stop();
// Width and height are physical backbuffer pixels; scale is the WebView2
// rasterization scale (CSS pixel -> physical pixels).
void CreateDocument(ViewId view, std::wstring url, std::uint64_t document, std::uint32_t width,
                     std::uint32_t height, double scale, std::wstring origin, std::string modId,
                     std::string viewId, bool keyboardCapture);
void Show(ViewId view, std::uint32_t width, std::uint32_t height, double scale);
void Hide(ViewId view);
void CloseDocument(ViewId view);
void Navigate(ViewId view, std::wstring url, std::uint64_t document);
void Reload(ViewId view, std::wstring url, std::uint64_t document);
void Resize(ViewId view, std::uint32_t width, std::uint32_t height, double scale);
void DestroyView(ViewId view);
void PostEvent(ViewId view, std::uint64_t document, std::string json);
enum class MouseKind : std::uint32_t {
    Move = 0,
    LeftDown = 1,
    LeftUp = 2,
    RightDown = 3,
    RightUp = 4,
    MiddleDown = 5,
    MiddleUp = 6,
    Wheel = 7,
    Leave = 8,
};
void SendMouseInput(ViewId view, std::uint64_t document, MouseKind kind, std::int32_t x,
                    std::int32_t y, std::uint32_t mouseData);
void SendKeyInput(ViewId view, std::uint64_t document, bool down, std::uint32_t vk,
                  std::uint32_t scan, bool extended, bool alt, bool repeat, const wchar_t* chars,
                  int charCount);
void BlurPage(ViewId view, std::uint64_t document);
bool TakeLatestFrame(ViewId view, std::uint64_t* lastSequence, std::vector<std::uint8_t>& buffer,
                     std::uint32_t& width, std::uint32_t& height);
void ClearFrame(ViewId view);

}  // namespace browser

namespace render {

bool InstallPresentHook(PluginHandle plugin, const Ck2seTrampolineInterface* trampoline);
void Shutdown();

}  // namespace render

namespace input {

bool Install(PluginHandle plugin, const Ck2seTrampolineInterface* trampoline);
void Shutdown();

}  // namespace input

}  // namespace ck2ui
