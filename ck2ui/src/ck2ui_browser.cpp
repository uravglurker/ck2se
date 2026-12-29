// WebView2 browser thread and per-view composition/capture host. A single STA worker
// owns the environment, hidden host windows, composition controllers, WinRT visual
// trees and Windows.Graphics.Capture sessions; frames are published to shared slots
// for the D3D9 renderer. Nothing here runs at plugin load: Start is called when the
// host origin arrives and the runtime is needed.

#include "ck2ui_internal.h"

#include <windows.h>
#include <winternl.h>
#include <objbase.h>
#include <d3d11.h>
#include <dxgi.h>
#include <dispatcherqueue.h>
#include <wrl.h>
#include <windows.graphics.directx.direct3d11.interop.h>
#include <WebView2.h>

#include <winrt/base.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Graphics.Capture.h>
#include <winrt/Windows.Graphics.DirectX.h>
#include <winrt/Windows.Graphics.DirectX.Direct3D11.h>
#include <winrt/Windows.System.h>
#include <winrt/Windows.UI.Composition.h>

#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

namespace ck2ui::browser {
namespace {

using winrt::Windows::Graphics::Capture::Direct3D11CaptureFramePool;
using winrt::Windows::Graphics::Capture::GraphicsCaptureItem;
using winrt::Windows::Graphics::Capture::GraphicsCaptureSession;
using winrt::Windows::Graphics::DirectX::Direct3D11::IDirect3DDevice;
using winrt::Windows::Graphics::DirectX::DirectXPixelFormat;
using winrt::Windows::UI::Composition::Compositor;
using winrt::Windows::UI::Composition::ContainerVisual;

constexpr wchar_t kHostClassName[] = L"Ck2UiHiddenHost";

struct FrameSlot {
    std::mutex mutex;
    std::vector<std::uint8_t> pixels;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::uint64_t sequence = 0;
    bool has = false;
};

enum class CommandKind {
    Create,
    Show,
    Hide,
    Close,
    Navigate,
    Reload,
    Resize,
    Destroy,
    PageEvent,
    MouseInput,
    KeyInput,
    BlurPage,
};

struct Command {
    CommandKind kind = CommandKind::Create;
    ViewId view = nullptr;
    std::wstring url;
    std::uint64_t document = 0;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    double scale = 1.0;
    std::wstring origin;
    std::string modId;
    std::string viewId;
    bool keyboardCapture = false;
    std::string json;
    MouseKind mouseKind = MouseKind::Move;
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::uint32_t mouseData = 0;
    bool keyDown = false;
    std::uint32_t vk = 0;
    std::uint32_t scan = 0;
    bool extended = false;
    bool alt = false;
    bool repeat = false;
    std::wstring keyChars;
};

struct Worker;
struct BrowserView {
    ViewId id = nullptr;
    std::shared_ptr<FrameSlot> slot;
    std::uint32_t wantWidth = 320;   // physical pixels
    std::uint32_t wantHeight = 240;  // physical pixels
    double wantScale = 1.0;          // CSS pixel -> physical pixel
    std::uint32_t viewportWidth = 0;
    std::uint32_t viewportHeight = 0;
    double viewportScale = 0.0;
    bool wantVisible = false;
    bool failed = false;
    bool controllerReady = false;
    bool controllerVisible = false;
    std::uint64_t document = 0;
    std::uint64_t shownDocument = 0;
    std::uint64_t readyDocument = 0;
    std::wstring pendingUrl;
    std::wstring currentUrl;
    std::wstring bridgeScript;
    std::string originUtf8;
    std::string modIdUtf8;
    std::string viewIdUtf8;
    bool keyboardCapture = false;
    bool navigationDone = false;
    bool canceledNavigation = false;
    std::uint64_t pendingDocument = 0;
    std::vector<std::pair<std::uint64_t, std::string>> pendingEvents;
    std::unordered_set<std::string> loggedKeys;
    HWND window = nullptr;
    HWND inputWindow = nullptr;

    winrt::com_ptr<ICoreWebView2CompositionController> composition;
    winrt::com_ptr<ICoreWebView2Controller> controller;
    winrt::com_ptr<ICoreWebView2Controller3> controller3;
    winrt::com_ptr<ICoreWebView2> webview;
    Compositor compositor{nullptr};
    ContainerVisual rootVisual{nullptr};
    ContainerVisual webviewVisual{nullptr};
    GraphicsCaptureItem captureItem{nullptr};
    Direct3D11CaptureFramePool framePool{nullptr};
    GraphicsCaptureSession captureSession{nullptr};
    bool captureStarted = false;
    winrt::com_ptr<ID3D11Texture2D> staging;
    std::uint32_t stagingWidth = 0;
    std::uint32_t stagingHeight = 0;
    std::vector<std::uint8_t> copyBuffer;
    bool loggedFrameError = false;
    bool loggedFirstFrame = false;
};

struct Worker {
    std::wstring userDataDirectory;
    winrt::Windows::System::DispatcherQueueController queueController{nullptr};
    winrt::com_ptr<ID3D11Device> d3d11;
    winrt::com_ptr<ID3D11DeviceContext> context;
    IDirect3DDevice captureDevice{nullptr};
    winrt::com_ptr<ICoreWebView2Environment> environment;
    winrt::com_ptr<ICoreWebView2Environment3> environment3;
    bool environmentReady = false;
    bool environmentFailed = false;
    bool windowClassRegistered = false;
    std::unordered_map<ViewId, std::shared_ptr<BrowserView>> views;
};

std::mutex g_commandMutex;
std::deque<Command> g_commands;
HANDLE g_wakeEvent = nullptr;
std::atomic<bool> g_started{false};
std::atomic<bool> g_stopping{false};

std::mutex g_framesMutex;
std::unordered_map<ViewId, std::shared_ptr<FrameSlot>> g_frames;

std::string WideToUtf8(const wchar_t* text) {
    if (text == nullptr) return std::string();
    const int length = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
    if (length <= 1) return std::string();
    std::string out(static_cast<std::size_t>(length - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text, -1, out.data(), length, nullptr, nullptr);
    return out;
}

std::wstring Utf8ToWide(const std::string& text) {
    if (text.empty()) return std::wstring();
    const int length = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
    if (length <= 1) return std::wstring();
    std::wstring out(static_cast<std::size_t>(length - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, out.data(), length);
    return out;
}

std::wstring BuildBridgeScript(const std::string& origin, const std::string& modId,
                               const std::string& viewId, bool keyboardCapture) {
    const std::string originLit = nlohmann::json(origin).dump();
    const std::string modLit = nlohmann::json(modId).dump();
    const std::string viewLit = nlohmann::json(viewId).dump();
    const std::string script =
        R"JS((function () {
  "use strict";
  if (window.top !== window) return;
  if (window.ck2ui) return;
  var origin = )JS" +
        originLit + R"JS(;
  var modId = )JS" + modLit + R"JS(;
  var viewId = )JS" + viewLit + R"JS(;
  var keyboardCapture = )JS" + (keyboardCapture ? "true" : "false") + R"JS(;
  var prefix = origin + "/ui/" + modId + "/";
  if (location.origin !== origin || location.href.indexOf(prefix) !== 0) return;
  var eventNames = ["shown", "hidden", "focus", "blur", "keyboard", "rect", "message", "closing"];
  var listeners = Object.create(null);
  var pendingReplies = Object.create(null);
  var warned = Object.create(null);
  var nextRequest = 1;
  function post(obj) {
    try {
      if (window.chrome && window.chrome.webview) window.chrome.webview.postMessage(JSON.stringify(obj));
    } catch (e) {}
  }
  function warnOnce(key, text) {
    if (warned[key]) return;
    warned[key] = true;
    try { if (window.console && window.console.warn) window.console.warn(text); } catch (e) {}
  }
  function deliver(name, payload) {
    var list = listeners[name];
    if (!list) return;
    var copy = list.slice();
    for (var i = 0; i < copy.length; i++) {
      try { copy[i](payload); } catch (e) {}
    }
  }
  function request(op, extra) {
    return new Promise(function (resolve) {
      var rid = nextRequest++;
      pendingReplies[rid] = resolve;
      var msg = { ck2ui: 1, op: op, rid: rid };
      if (extra) {
        for (var key in extra) {
          if (Object.prototype.hasOwnProperty.call(extra, key)) msg[key] = extra[key];
        }
      }
      post(msg);
    });
  }
  function roundRect(value) {
    if (!value || typeof value !== "object") return null;
    var x = Number(value.x), y = Number(value.y);
    var width = Number(value.width), height = Number(value.height);
    if (!isFinite(x) || !isFinite(y) || !isFinite(width) || !isFinite(height)) return null;
    return { x: Math.round(x), y: Math.round(y), width: Math.round(width), height: Math.round(height) };
  }
  function editableElement(el) {
    if (!el || el.nodeType !== 1) return false;
    var tag = el.tagName;
    if (tag === "TEXTAREA" || tag === "SELECT" || tag === "INPUT") return true;
    if (el.isContentEditable) return true;
    return false;
  }
  var bridge = {
    apiVersion: 1,
    mod: modId,
    id: viewId,
    ready: function () { post({ ck2ui: 1, op: "ready" }); },
    show: function (id) {
      if (typeof id !== "string" || id.length === 0) return Promise.resolve(false);
      return request("show", { id: id });
    },
    hide: function () { return request("hide"); },
    close: function () { return request("close"); },
    focus: function () { return request("focus"); },
    blur: function () { return request("blur"); },
    releaseKeyboard: function () { return request("releaseKeyboard"); },
    getRect: function () { return request("getRect"); },
    setRect: function (rect) {
      var r = roundRect(rect);
      if (!r) return Promise.resolve(false);
      return request("setRect", r);
    },
    getState: function () { return request("getState"); },
    send: function (type, data) {
      if (typeof type !== "string" || type.length === 0 || type.length > 64) return false;
      var json;
      try { json = JSON.stringify(data === undefined ? null : data); } catch (e) { return false; }
      if (typeof json !== "string") json = "null";
      post({ ck2ui: 1, op: "send", type: type, json: json });
      return true;
    },
    on: function (eventName, handler) {
      if (eventNames.indexOf(eventName) < 0) {
        warnOnce("event:" + eventName, "ck2ui: unknown event " + eventName);
        return function () {};
      }
      if (typeof handler !== "function") return function () {};
      if (!listeners[eventName]) listeners[eventName] = [];
      listeners[eventName].push(handler);
      return function () { bridge.off(eventName, handler); };
    },
    off: function (eventName, handler) {
      var list = listeners[eventName];
      if (!list) return;
      var index = list.indexOf(handler);
      if (index >= 0) list.splice(index, 1);
    },
    openDevTools: function () { return request("openDevTools"); }
  };
  Object.defineProperty(window, "ck2ui", {
    value: Object.freeze(bridge), writable: false, configurable: false, enumerable: true
  });
  if (window.chrome && window.chrome.webview && window.chrome.webview.addEventListener) {
    window.chrome.webview.addEventListener("message", function (ev) {
      var msg = ev && ev.data;
      if (typeof msg === "string") {
        try { msg = JSON.parse(msg); } catch (e) { return; }
      }
      if (!msg || typeof msg !== "object") return;
      if (typeof msg.reply === "number") {
        var resolve = pendingReplies[msg.reply];
        if (resolve) {
          delete pendingReplies[msg.reply];
          try { resolve(msg.value); } catch (e) {}
        }
        return;
      }
      if (typeof msg.event === "string") deliver(msg.event, msg.payload === undefined ? {} : msg.payload);
    });
  }
  if (keyboardCapture) {
    document.addEventListener("focusin", function (ev) {
      post({ ck2ui: 1, op: "editable", focused: editableElement(ev && ev.target) });
    }, true);
    document.addEventListener("focusout", function () {
      setTimeout(function () {
        post({ ck2ui: 1, op: "editable", focused: editableElement(document.activeElement) });
      }, 0);
    }, true);
    document.addEventListener("keydown", function (ev) {
      if (ev && ev.key === "Escape" && editableElement(document.activeElement)) {
        post({ ck2ui: 1, op: "releaseKeyboard" });
      }
    }, false);
  }
})();
)JS";
    return Utf8ToWide(script);
}

void LogHresult(const char* what, HRESULT hr) {
    char hex[16];
    std::snprintf(hex, sizeof(hex), "0x%08lx", static_cast<unsigned long>(hr));
    Log(kLogLevel_Warn, "browser: %s failed (%s)", what, hex);
}

std::shared_ptr<FrameSlot> GetOrCreateSlot(ViewId view) {
    std::lock_guard<std::mutex> lock(g_framesMutex);
    auto it = g_frames.find(view);
    if (it != g_frames.end()) return it->second;
    auto slot = std::make_shared<FrameSlot>();
    g_frames[view] = slot;
    return slot;
}

std::shared_ptr<FrameSlot> FindSlot(ViewId view) {
    std::lock_guard<std::mutex> lock(g_framesMutex);
    auto it = g_frames.find(view);
    return it == g_frames.end() ? nullptr : it->second;
}

void PublishFrame(const std::shared_ptr<FrameSlot>& slot, std::vector<std::uint8_t>& buffer,
                  std::uint32_t width, std::uint32_t height) {
    if (!slot) return;
    std::lock_guard<std::mutex> lock(slot->mutex);
    slot->pixels.swap(buffer);
    slot->width = width;
    slot->height = height;
    ++slot->sequence;
    slot->has = true;
}

bool CheckSupportedWindows() {
    using RtlGetVersionFn = LONG(WINAPI*)(PRTL_OSVERSIONINFOW);
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    if (ntdll == nullptr) return true;
    auto fn = reinterpret_cast<RtlGetVersionFn>(GetProcAddress(ntdll, "RtlGetVersion"));
    if (fn == nullptr) return true;
    RTL_OSVERSIONINFOW info{};
    info.dwOSVersionInfoSize = sizeof(info);
    if (fn(&info) != 0) return true;
    return info.dwMajorVersion > 10 ||
           (info.dwMajorVersion == 10 && info.dwBuildNumber >= 19041);
}

void PostCommand(Command command) {
    {
        std::lock_guard<std::mutex> lock(g_commandMutex);
        g_commands.push_back(std::move(command));
    }
    HANDLE wake = g_wakeEvent;
    if (wake != nullptr) SetEvent(wake);
}

void StopCapture(BrowserView& view) {
    if (view.captureSession) {
        try {
            view.captureSession.Close();
        } catch (const winrt::hresult_error&) {
        }
        view.captureSession = nullptr;
    }
    if (view.framePool) {
        try {
            view.framePool.Close();
        } catch (const winrt::hresult_error&) {
        }
        view.framePool = nullptr;
    }
    view.captureStarted = false;
}

void ClearSlotForView(ViewId id) {
    auto slot = FindSlot(id);
    if (!slot) return;
    std::lock_guard<std::mutex> lock(slot->mutex);
    slot->has = false;
    slot->width = 0;
    slot->height = 0;
    std::vector<std::uint8_t>().swap(slot->pixels);
}

void FailView(BrowserView& view, const char* message) {
    if (view.failed) return;
    view.failed = true;
    view.wantVisible = false;
    view.navigationDone = false;
    view.pendingDocument = 0;
    view.pendingEvents.clear();
    StopCapture(view);
    if (view.controllerReady && view.controller) {
        try {
            view.controller->put_IsVisible(FALSE);
        } catch (const winrt::hresult_error&) {
        }
    }
    view.controllerVisible = false;
    engine::WorkerNotifyViewFailed(view.id, view.document, message);
}

void LogViewOnce(BrowserView& view, const std::string& key, const char* format, ...) {
    if (!view.loggedKeys.insert(key).second) return;
    char text[512];
    va_list args;
    va_start(args, format);
    const int written = std::vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    if (written < 0) return;
    text[sizeof(text) - 1] = '\0';
    Log(kLogLevel_Warn, "ui '%s/%s': %s",
        view.modIdUtf8.empty() ? "?" : view.modIdUtf8.c_str(),
        view.viewIdUtf8.empty() ? "?" : view.viewIdUtf8.c_str(), text);
}

void PostToPage(BrowserView& view, const std::string& json) {
    if (!view.webview) return;
    const std::wstring wide = Utf8ToWide(json);
    const HRESULT hr = view.webview->PostWebMessageAsJson(wide.c_str());
    if (FAILED(hr)) LogViewOnce(view, "post", "page message could not be posted (hr=0x%08lx)",
                                static_cast<unsigned long>(hr));
}

void QueueOrPostEvent(BrowserView& view, std::uint64_t document, const std::string& json) {
    const bool closing = json.find("\"event\":\"closing\"") != std::string::npos;
    const bool navReady = view.navigationDone && view.document == document;
    switch (PlanPageEvent(view.failed, view.webview != nullptr, navReady, closing)) {
        case PageEventAction::Drop:
            return;
        case PageEventAction::Post:
            PostToPage(view, json);
            return;
        case PageEventAction::Queue:
            if (view.pendingEvents.size() < 256) {
                view.pendingEvents.emplace_back(document, json);
            }
            return;
    }
}

void FlushPendingEvents(BrowserView& view) {
    if (view.pendingEvents.empty()) return;
    std::vector<std::pair<std::uint64_t, std::string>> pending;
    pending.swap(view.pendingEvents);
    for (const auto& event : pending) {
        if (event.first == view.document) PostToPage(view, event.second);
    }
}

bool JsonNumberToInt(const nlohmann::json& value, std::int32_t& out) {
    if (!value.is_number()) return false;
    const double number = value.get<double>();
    if (!std::isfinite(number) || number < -2147483648.0 || number > 2147483647.0) return false;
    out = static_cast<std::int32_t>(std::floor(number + 0.5));
    return true;
}

void HandleBridgeMessage(Worker* worker, const std::shared_ptr<BrowserView>& view,
                         const std::string& text) {
    if (!worker || !view) return;
    if (text.size() > 256u * 1024u) {
        LogViewOnce(*view, "message:size", "bridge message exceeded the transport limit");
        return;
    }
    const auto parsed = nlohmann::json::parse(text, nullptr, false);
    if (parsed.is_discarded()) {
        LogViewOnce(*view, "message:json", "malformed bridge message JSON was rejected");
        return;
    }
    if (!parsed.is_object() || !parsed.contains("ck2ui") ||
        !parsed["ck2ui"].is_number_integer() || parsed["ck2ui"].get<int>() != 1) {
        LogViewOnce(*view, "message:envelope", "bridge message envelope was rejected");
        return;
    }
    const auto opIt = parsed.find("op");
    if (opIt == parsed.end() || !opIt->is_string()) {
        LogViewOnce(*view, "message:op", "bridge message has no operation");
        return;
    }
    const std::string op = opIt->get<std::string>();
    bool hasReply = false;
    std::int64_t replyId = 0;
    const auto ridIt = parsed.find("rid");
    if (ridIt != parsed.end() && ridIt->is_number_integer()) {
        hasReply = true;
        replyId = ridIt->get<std::int64_t>();
    }
    auto reply = [&](const nlohmann::json& value) {
        if (!hasReply) return;
        nlohmann::json message;
        message["ck2ui"] = 1;
        message["reply"] = replyId;
        message["value"] = value;
        PostToPage(*view, message.dump());
    };

    if (op == "ready") {
        engine::WorkerNotifyViewReady(view->id, view->document);
        return;
    }
    if (op == "send") {
        const auto typeIt = parsed.find("type");
        const auto jsonIt = parsed.find("json");
        if (typeIt == parsed.end() || !typeIt->is_string() || jsonIt == parsed.end() ||
            !jsonIt->is_string()) {
            LogViewOnce(*view, "message:send", "bridge send message is malformed");
            return;
        }
        const std::string type = typeIt->get<std::string>();
        const std::string json = jsonIt->get<std::string>();
        if (!IsValidMessageType(type) || type.size() + json.size() > 64u * 1024u ||
            !IsValidJsonText(json, 64u * 1024u)) {
            LogViewOnce(*view, "message:send-size",
                        "bridge send message was rejected (type or payload invalid/oversize)");
            return;
        }
        engine::WorkerNotifyViewMessage(view->id, view->document, type.c_str(), json.c_str());
        return;
    }
    if (op == "show") {
        const auto idIt = parsed.find("id");
        bool ok = false;
        if (idIt != parsed.end() && idIt->is_string()) {
            const std::string target = idIt->get<std::string>();
            ok = engine::PageRequestShow(view->id, view->document, target.c_str());
        } else {
            LogViewOnce(*view, "message:show", "bridge show message has a bad view id");
        }
        reply(ok);
        return;
    }
    if (op == "hide") {
        reply(engine::PageRequestHide(view->id, view->document));
        return;
    }
    if (op == "close") {
        const bool ok = engine::PageClose(view->id, view->document);
        reply(ok);
        return;
    }
    if (op == "focus") {
        reply(engine::PageFocus(view->id, view->document));
        return;
    }
    if (op == "blur") {
        reply(engine::PageBlur(view->id, view->document));
        return;
    }
    if (op == "releaseKeyboard") {
        const bool ok = engine::PageReleaseKeyboard(view->id, view->document);
        if (hasReply) reply(ok);
        return;
    }
    if (op == "getRect") {
        const auto value = nlohmann::json::parse(engine::PageRectJson(view->id, view->document),
                                                 nullptr, false);
        reply(value.is_discarded() ? nlohmann::json(nullptr) : value);
        return;
    }
    if (op == "getState") {
        const auto value = nlohmann::json::parse(engine::PageStateJson(view->id, view->document),
                                                 nullptr, false);
        reply(value.is_discarded() ? nlohmann::json(nullptr) : value);
        return;
    }
    if (op == "setRect") {
        std::int32_t x = 0, y = 0, width = 0, height = 0;
        const bool valid = parsed.contains("x") && parsed.contains("y") &&
                           parsed.contains("width") && parsed.contains("height") &&
                           JsonNumberToInt(parsed["x"], x) && JsonNumberToInt(parsed["y"], y) &&
                           JsonNumberToInt(parsed["width"], width) &&
                           JsonNumberToInt(parsed["height"], height);
        if (!valid) {
            LogViewOnce(*view, "message:setrect", "bridge setRect message has bad fields");
            reply(false);
            return;
        }
        const bool ok = engine::PageSetRect(view->id, view->document, x, y, width, height);
        reply(ok);
        return;
    }
    if (op == "openDevTools") {
        reply(false);
        return;
    }
    if (op == "editable") {
        const auto focusedIt = parsed.find("focused");
        if (focusedIt != parsed.end() && focusedIt->is_boolean()) {
            engine::PageSetEditable(view->id, view->document, focusedIt->get<bool>());
        } else {
            LogViewOnce(*view, "message:editable", "bridge editable message has bad fields");
        }
        return;
    }
    LogViewOnce(*view, "op:" + op, "unknown bridge operation was ignored");
    reply(false);
}

void UpdateVisibility(Worker& worker, const std::shared_ptr<BrowserView>& view, bool visible);
void StartCapture(Worker& worker, const std::shared_ptr<BrowserView>& view);

void OnFrameArrived(Worker* worker, std::weak_ptr<BrowserView> weak,
                    const Direct3D11CaptureFramePool& sender) {
    auto view = weak.lock();
    if (!view || worker == nullptr || view->failed) return;
    if (!worker->d3d11 || !worker->context) return;
    try {
        const auto frame = sender.TryGetNextFrame();
        if (!frame) return;
        const auto surface = frame.Surface();
        auto access = surface.as<Windows::Graphics::DirectX::Direct3D11::
                                    IDirect3DDxgiInterfaceAccess>();
        if (!access) {
            frame.Close();
            return;
        }
        winrt::com_ptr<ID3D11Texture2D> texture;
        const HRESULT interfaceHr =
            access->GetInterface(IID_PPV_ARGS(texture.put()));
        if (FAILED(interfaceHr) || !texture) {
            if (!view->loggedFrameError) {
                view->loggedFrameError = true;
                LogHresult("capture texture interface", interfaceHr);
            }
            frame.Close();
            return;
        }
        D3D11_TEXTURE2D_DESC desc{};
        texture->GetDesc(&desc);
        if (desc.Width == 0 || desc.Height == 0 || desc.Width > 16384 || desc.Height > 16384) {
            frame.Close();
            return;
        }
        if (!view->staging || view->stagingWidth != desc.Width ||
            view->stagingHeight != desc.Height) {
            view->staging = nullptr;
            D3D11_TEXTURE2D_DESC stagingDesc{};
            stagingDesc.Width = desc.Width;
            stagingDesc.Height = desc.Height;
            stagingDesc.MipLevels = 1;
            stagingDesc.ArraySize = 1;
            stagingDesc.Format = desc.Format;
            stagingDesc.SampleDesc.Count = 1;
            stagingDesc.Usage = D3D11_USAGE_STAGING;
            stagingDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
            winrt::com_ptr<ID3D11Texture2D> staging;
            const HRESULT createHr =
                worker->d3d11->CreateTexture2D(&stagingDesc, nullptr, staging.put());
            if (FAILED(createHr) || !staging) {
                if (!view->loggedFrameError) {
                    view->loggedFrameError = true;
                    LogHresult("capture staging texture", createHr);
                }
                frame.Close();
                return;
            }
            view->staging = staging;
            view->stagingWidth = desc.Width;
            view->stagingHeight = desc.Height;
        }
        worker->context->CopyResource(view->staging.get(), texture.get());
        D3D11_MAPPED_SUBRESOURCE mapped{};
        const HRESULT mapHr = worker->context->Map(view->staging.get(), 0, D3D11_MAP_READ, 0,
                                                   &mapped);
        if (FAILED(mapHr) || mapped.pData == nullptr) {
            if (!view->loggedFrameError) {
                view->loggedFrameError = true;
                LogHresult("capture staging map", mapHr);
            }
            frame.Close();
            return;
        }
        const std::size_t rowBytes = static_cast<std::size_t>(desc.Width) * 4u;
        view->copyBuffer.resize(rowBytes * static_cast<std::size_t>(desc.Height));
        const auto* source = static_cast<const std::uint8_t*>(mapped.pData);
        for (std::uint32_t y = 0; y < desc.Height; ++y) {
            std::memcpy(view->copyBuffer.data() + static_cast<std::size_t>(y) * rowBytes,
                        source + static_cast<std::size_t>(y) * mapped.RowPitch, rowBytes);
        }
        worker->context->Unmap(view->staging.get(), 0);
        frame.Close();

        PublishFrame(view->slot, view->copyBuffer, desc.Width, desc.Height);
        if (!view->loggedFirstFrame) {
            view->loggedFirstFrame = true;
            Log(kLogLevel_Info, "browser: first frame captured (%ux%u)", desc.Width, desc.Height);
        }
        if (view->wantVisible && view->shownDocument != view->document) {
            view->shownDocument = view->document;
            engine::WorkerNotifyViewShown(view->id, view->document);
        }
    } catch (const winrt::hresult_error& error) {
        if (!view->loggedFrameError) {
            view->loggedFrameError = true;
            LogHresult("capture frame handler", error.code());
        }
    }
}

void StartCapture(Worker& worker, const std::shared_ptr<BrowserView>& view) {
    if (!view || !view->captureItem || !worker.captureDevice) return;
    if (!ShouldStartCapture(view->controllerReady, view->controllerVisible, view->wantVisible,
                            view->failed, view->captureItem != nullptr, view->captureStarted)) {
        return;
    }
    try {
        const auto size = view->captureItem.Size();
        if (size.Width <= 0 || size.Height <= 0) return;
        view->framePool = Direct3D11CaptureFramePool::Create(
            worker.captureDevice, DirectXPixelFormat::B8G8R8A8UIntNormalized, 2, size);
        std::weak_ptr<BrowserView> weak = view;
        Worker* workerPtr = &worker;
        view->framePool.FrameArrived(
            [workerPtr, weak](const Direct3D11CaptureFramePool& sender,
                              const winrt::Windows::Foundation::IInspectable&) {
                OnFrameArrived(workerPtr, weak, sender);
            });
        view->captureSession = view->framePool.CreateCaptureSession(view->captureItem);
        view->captureSession.IsCursorCaptureEnabled(false);
        view->captureSession.StartCapture();
        view->captureStarted = true;
    } catch (const winrt::hresult_error& error) {
        LogHresult("start capture", error.code());
        StopCapture(*view);
    }
}

void UpdateVisibility(Worker& worker, const std::shared_ptr<BrowserView>& view, bool visible) {
    if (!view) return;
    if (!view->controllerReady || !view->controller || view->failed) {
        if (view->captureStarted) StopCapture(*view);
        return;
    }
    if (visible) {
        if (ShouldShowController(view->controllerReady, view->controllerVisible,
                                 view->wantVisible, view->failed)) {
            const HRESULT hr = view->controller->put_IsVisible(TRUE);
            if (FAILED(hr)) {
                LogHresult("controller IsVisible(true)", hr);
            } else {
                view->controllerVisible = true;
            }
        }
        // The controller must be visible before capture starts so the first frame is
        // painted content rather than a transparent pre-show frame.
        StartCapture(worker, view);
    } else {
        if (view->captureStarted) StopCapture(*view);
        if (view->controllerVisible) {
            const HRESULT hr = view->controller->put_IsVisible(FALSE);
            if (FAILED(hr)) LogHresult("controller IsVisible(false)", hr);
            view->controllerVisible = false;
        }
    }
}

void ApplyViewport(Worker& worker, const std::shared_ptr<BrowserView>& view, std::uint32_t width,
                   std::uint32_t height, double scale) {
    if (!view) return;
    if (width == 0) width = 1;
    if (height == 0) height = 1;
    if (!(scale > 0.0)) scale = 1.0;
    if (view->viewportWidth == width && view->viewportHeight == height &&
        view->viewportScale == scale && (view->window == nullptr || view->rootVisual != nullptr)) {
        return;
    }
    if (view->captureStarted) StopCapture(*view);
    view->viewportWidth = width;
    view->viewportHeight = height;
    view->viewportScale = scale;
    if (view->window != nullptr) {
        SetWindowPos(view->window, nullptr, -32000, -32000, static_cast<int>(width),
                     static_cast<int>(height), SWP_NOZORDER | SWP_NOACTIVATE);
    }
    if (view->rootVisual) {
        view->rootVisual.Size({static_cast<float>(width), static_cast<float>(height)});
    }
    if (view->controllerReady && view->controller) {
        if (view->controller3) {
            const HRESULT scaleHr = view->controller3->put_RasterizationScale(scale);
            if (FAILED(scaleHr)) LogHresult("controller put_RasterizationScale", scaleHr);
        }
        const HRESULT hr = view->controller->put_Bounds(
            {0, 0, static_cast<int>(width), static_cast<int>(height)});
        if (FAILED(hr)) LogHresult("controller put_Bounds", hr);
    }
    view->captureItem = nullptr;
    if (view->rootVisual) {
        try {
            view->captureItem = GraphicsCaptureItem::CreateFromVisual(view->rootVisual);
        } catch (const winrt::hresult_error& error) {
            LogHresult("capture item", error.code());
        }
    }
    if (view->controllerVisible && !view->failed) StartCapture(worker, view);
}

void OnEnvironmentCompleted(Worker* worker, HRESULT result, ICoreWebView2Environment* raw) {
    if (worker == nullptr) return;
    if (FAILED(result) || raw == nullptr) {
        worker->environmentFailed = true;
        char message[128];
        std::snprintf(message, sizeof(message),
                      "the WebView2 environment could not start (HRESULT 0x%08lx)",
                      static_cast<unsigned long>(result));
        engine::WorkerSetAvailability(kAvailabilityUnavailable, message);
        return;
    }
    worker->environment.attach(raw);
    worker->environment->AddRef();
    winrt::com_ptr<ICoreWebView2Environment3> environment3;
    const HRESULT queryHr = worker->environment->QueryInterface(IID_PPV_ARGS(environment3.put()));
    if (FAILED(queryHr) || !environment3) {
        worker->environmentFailed = true;
        engine::WorkerSetAvailability(
            kAvailabilityUnavailable,
            "the installed WebView2 Runtime does not support composition controllers");
        return;
    }
    worker->environment3 = environment3;
    worker->environmentReady = true;
    engine::WorkerSetAvailability(kAvailabilityAvailable, "");
}

void OnCompositionControllerCompleted(Worker* worker, std::weak_ptr<BrowserView> weak,
                                      HRESULT result,
                                      ICoreWebView2CompositionController* rawController) {
    auto view = weak.lock();
    if (!view || worker == nullptr) return;
    if (FAILED(result) || rawController == nullptr) {
        char message[128];
        std::snprintf(message, sizeof(message),
                      "WebView2 composition controller failed (HRESULT 0x%08lx)",
                      static_cast<unsigned long>(result));
        FailView(*view, message);
        return;
    }
    view->composition.attach(rawController);
    view->composition->AddRef();
    HRESULT hr = view->composition->QueryInterface(IID_PPV_ARGS(view->controller.put()));
    if (FAILED(hr) || !view->controller) {
        FailView(*view, "WebView2 controller interface is unavailable");
        return;
    }
    hr = view->controller->get_CoreWebView2(view->webview.put());
    if (FAILED(hr) || !view->webview) {
        FailView(*view, "WebView2 core interface is unavailable");
        return;
    }
    try {
        view->compositor = Compositor();
        view->rootVisual = view->compositor.CreateContainerVisual();
        view->rootVisual.Size({static_cast<float>(view->wantWidth),
                               static_cast<float>(view->wantHeight)});
        view->rootVisual.IsVisible(true);
        view->webviewVisual = view->compositor.CreateContainerVisual();
        view->webviewVisual.RelativeSizeAdjustment({1.0f, 1.0f});
        view->rootVisual.Children().InsertAtTop(view->webviewVisual);
        hr = view->composition->put_RootVisualTarget(
            static_cast<IUnknown*>(winrt::get_abi(view->webviewVisual)));
        if (FAILED(hr)) {
            FailView(*view, "WebView2 root visual target was refused");
            return;
        }
    } catch (const winrt::hresult_error& error) {
        LogHresult("composition visual tree", error.code());
        FailView(*view, "the WebView2 composition visual tree could not be created");
        return;
    }

    winrt::com_ptr<ICoreWebView2Controller3> controller3;
    hr = view->controller->QueryInterface(IID_PPV_ARGS(controller3.put()));
    if (FAILED(hr) || !controller3) {
        FailView(*view, "WebView2 controller3 interface is unavailable");
        return;
    }
    view->controller3 = controller3;
    controller3->put_ShouldDetectMonitorScaleChanges(FALSE);
    controller3->put_RasterizationScale(view->wantScale);
    controller3->put_BoundsMode(COREWEBVIEW2_BOUNDS_MODE_USE_RAW_PIXELS);
    hr = controller3->put_DefaultBackgroundColor(COREWEBVIEW2_COLOR{0, 0, 0, 0});
    if (FAILED(hr)) LogHresult("controller transparent background", hr);
    view->controller->put_Bounds(
        {0, 0, static_cast<int>(view->wantWidth), static_cast<int>(view->wantHeight)});
    view->controller->put_IsVisible(FALSE);
    view->controllerVisible = false;

    winrt::com_ptr<ICoreWebView2Settings> settings;
    if (SUCCEEDED(view->webview->get_Settings(settings.put())) && settings) {
        settings->put_IsScriptEnabled(TRUE);
        settings->put_AreDefaultScriptDialogsEnabled(FALSE);
        settings->put_IsStatusBarEnabled(FALSE);
        settings->put_AreDefaultContextMenusEnabled(FALSE);
        settings->put_IsBuiltInErrorPageEnabled(FALSE);
    }

    EventRegistrationToken token{};
    if (view->bridgeScript.empty()) {
        view->bridgeScript = BuildBridgeScript(view->originUtf8, view->modIdUtf8,
                                               view->viewIdUtf8, view->keyboardCapture);
    }
    const HRESULT scriptHr = view->webview->AddScriptToExecuteOnDocumentCreated(
        view->bridgeScript.c_str(),
        Microsoft::WRL::Callback<ICoreWebView2AddScriptToExecuteOnDocumentCreatedCompletedHandler>(
            [](HRESULT result, LPCWSTR) -> HRESULT {
                if (FAILED(result)) LogHresult("bridge script injection", result);
                return S_OK;
            })
            .Get());
    if (FAILED(scriptHr)) LogHresult("AddScriptToExecuteOnDocumentCreated", scriptHr);

    view->webview->add_WebMessageReceived(
        Microsoft::WRL::Callback<ICoreWebView2WebMessageReceivedEventHandler>(
            [worker, weak](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* args)
                -> HRESULT {
                auto current = weak.lock();
                if (!current || args == nullptr) return S_OK;
                LPWSTR source = nullptr;
                if (SUCCEEDED(args->get_Source(&source)) && source != nullptr) {
                    const std::string sourceText = WideToUtf8(source);
                    ::CoTaskMemFree(source);
                    const std::string prefix =
                        current->originUtf8 + "/ui/" + current->modIdUtf8 + "/";
                    if (sourceText.compare(0, prefix.size(), prefix) != 0) {
                        LogViewOnce(*current, "message:source",
                                    "bridge message from an unexpected source was rejected");
                        return S_OK;
                    }
                }
                LPWSTR message = nullptr;
                if (FAILED(args->TryGetWebMessageAsString(&message)) || message == nullptr) {
                    return S_OK;
                }
                const std::string text = WideToUtf8(message);
                ::CoTaskMemFree(message);
                HandleBridgeMessage(worker, current, text);
                return S_OK;
            })
            .Get(),
        &token);

    view->webview->add_NavigationStarting(
        Microsoft::WRL::Callback<ICoreWebView2NavigationStartingEventHandler>(
            [weak](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* args) -> HRESULT {
                auto current = weak.lock();
                if (!current || args == nullptr) return S_OK;
                current->canceledNavigation = false;
                LPWSTR uri = nullptr;
                if (SUCCEEDED(args->get_Uri(&uri)) && uri != nullptr) {
                    const std::string text = WideToUtf8(uri);
                    ::CoTaskMemFree(uri);
                    if (!IsAllowedTopNavigation(current->originUtf8, current->modIdUtf8, text)) {
                        current->canceledNavigation = true;
                        args->put_Cancel(TRUE);
                        LogViewOnce(*current, "nav:blocked",
                                    "top-level navigation outside the mod UI root was blocked");
                    }
                }
                return S_OK;
            })
            .Get(),
        &token);

    view->webview->add_ContentLoading(
        Microsoft::WRL::Callback<ICoreWebView2ContentLoadingEventHandler>(
            [weak](ICoreWebView2*, ICoreWebView2ContentLoadingEventArgs*) -> HRESULT {
                auto current = weak.lock();
                if (!current) return S_OK;
                if (current->pendingDocument != 0) {
                    current->document = current->pendingDocument;
                    current->pendingDocument = 0;
                    current->shownDocument = 0;
                    current->readyDocument = 0;
                    current->navigationDone = false;
                }
                return S_OK;
            })
            .Get(),
        &token);

    view->webview->add_FrameNavigationStarting(
        Microsoft::WRL::Callback<ICoreWebView2NavigationStartingEventHandler>(
            [weak](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* args) -> HRESULT {
                auto current = weak.lock();
                if (!current || args == nullptr) return S_OK;
                LPWSTR uri = nullptr;
                if (SUCCEEDED(args->get_Uri(&uri)) && uri != nullptr) {
                    const std::string text = WideToUtf8(uri);
                    ::CoTaskMemFree(uri);
                    if (!IsAllowedFrameNavigation(current->originUtf8, text)) {
                        args->put_Cancel(TRUE);
                        LogViewOnce(*current, "frame:blocked",
                                    "frame navigation outside the local origin was blocked");
                    }
                }
                return S_OK;
            })
            .Get(),
        &token);

    view->webview->add_NewWindowRequested(
        Microsoft::WRL::Callback<ICoreWebView2NewWindowRequestedEventHandler>(
            [weak](ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs* args) -> HRESULT {
                auto current = weak.lock();
                if (!current || args == nullptr) return S_OK;
                args->put_Handled(TRUE);
                LogViewOnce(*current, "window:blocked", "new window request was blocked");
                return S_OK;
            })
            .Get(),
        &token);

    view->webview->AddWebResourceRequestedFilter(L"*", COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL);
    view->webview->add_WebResourceRequested(
        Microsoft::WRL::Callback<ICoreWebView2WebResourceRequestedEventHandler>(
            [worker, weak](ICoreWebView2*, ICoreWebView2WebResourceRequestedEventArgs* args)
                -> HRESULT {
                auto current = weak.lock();
                if (!current || args == nullptr) return S_OK;
                ICoreWebView2WebResourceRequest* request = nullptr;
                if (FAILED(args->get_Request(&request)) || request == nullptr) return S_OK;
                LPWSTR uri = nullptr;
                const bool hasUri = SUCCEEDED(request->get_Uri(&uri)) && uri != nullptr;
                const std::string text = hasUri ? WideToUtf8(uri) : std::string();
                if (uri != nullptr) ::CoTaskMemFree(uri);
                request->Release();
                if (!hasUri || IsAllowedResourceUrl(current->originUtf8, text)) return S_OK;
                if (worker != nullptr && worker->environment) {
                    ICoreWebView2WebResourceResponse* response = nullptr;
                    if (SUCCEEDED(worker->environment->CreateWebResourceResponse(
                            nullptr, 403, L"Blocked", L"Content-Type: text/plain", &response)) &&
                        response != nullptr) {
                        args->put_Response(response);
                        response->Release();
                    }
                }
                LogViewOnce(*current, "resource:blocked",
                            "resource outside the local origin was blocked");
                return S_OK;
            })
            .Get(),
        &token);

    view->webview->add_NavigationCompleted(
        Microsoft::WRL::Callback<ICoreWebView2NavigationCompletedEventHandler>(
            [weak](ICoreWebView2*, ICoreWebView2NavigationCompletedEventArgs* args) -> HRESULT {
                auto current = weak.lock();
                if (!current || args == nullptr) return S_OK;
                BOOL success = FALSE;
                COREWEBVIEW2_WEB_ERROR_STATUS status = COREWEBVIEW2_WEB_ERROR_STATUS_UNKNOWN;
                args->get_IsSuccess(&success);
                args->get_WebErrorStatus(&status);
                if (!success) {
                    if (current->canceledNavigation) {
                        current->canceledNavigation = false;
                        return S_OK;
                    }
                    if (current->pendingDocument != 0) {
                        current->document = current->pendingDocument;
                        current->pendingDocument = 0;
                        current->shownDocument = 0;
                        current->readyDocument = 0;
                    }
                    char message[128];
                    std::snprintf(message, sizeof(message),
                                  "WebView2 navigation failed (web error %d)",
                                  static_cast<int>(status));
                    FailView(*current, message);
                    return S_OK;
                }
                current->canceledNavigation = false;
                if (current->pendingDocument != 0) {
                    current->document = current->pendingDocument;
                    current->pendingDocument = 0;
                    current->shownDocument = 0;
                    current->readyDocument = 0;
                }
                current->navigationDone = true;
                FlushPendingEvents(*current);
                return S_OK;
            })
            .Get(),
        &token);

    view->webview->add_ProcessFailed(
        Microsoft::WRL::Callback<ICoreWebView2ProcessFailedEventHandler>(
            [weak](ICoreWebView2*, ICoreWebView2ProcessFailedEventArgs* args) -> HRESULT {
                auto current = weak.lock();
                if (!current) return S_OK;
                COREWEBVIEW2_PROCESS_FAILED_KIND kind =
                    COREWEBVIEW2_PROCESS_FAILED_KIND_BROWSER_PROCESS_EXITED;
                if (args != nullptr) args->get_ProcessFailedKind(&kind);
                (void)kind;
                FailView(*current, "the WebView2 browser process failed");
                return S_OK;
            })
            .Get(),
        &token);

    view->controllerReady = true;
    ApplyViewport(*worker, view, view->wantWidth, view->wantHeight, view->wantScale);
    if (!view->pendingUrl.empty()) {
        view->currentUrl = view->pendingUrl;
        const HRESULT navHr = view->webview->Navigate(view->currentUrl.c_str());
        if (FAILED(navHr)) {
            LogHresult("navigate", navHr);
            FailView(*view, "WebView2 navigation could not start");
            return;
        }
        view->pendingUrl.clear();
    } else {
        view->navigationDone = true;
        FlushPendingEvents(*view);
    }
    UpdateVisibility(*worker, view, view->wantVisible);
}

void CloseBrowserView(BrowserView& view) {
    StopCapture(view);
    if (view.controllerReady && view.controller) {
        try {
            view.controller->put_IsVisible(FALSE);
            view.controller->Close();
        } catch (const winrt::hresult_error&) {
        }
    }
    view.controllerReady = false;
    view.controllerVisible = false;
    view.webview = nullptr;
    view.controller = nullptr;
    view.controller3 = nullptr;
    view.composition = nullptr;
    view.webviewVisual = nullptr;
    view.rootVisual = nullptr;
    view.compositor = nullptr;
    view.captureItem = nullptr;
    view.staging = nullptr;
    view.stagingWidth = 0;
    view.stagingHeight = 0;
    view.copyBuffer.clear();
    view.copyBuffer.shrink_to_fit();
    if (view.window != nullptr) {
        DestroyWindow(view.window);
        view.window = nullptr;
    }
    view.viewportWidth = 0;
    view.viewportHeight = 0;
    view.viewportScale = 0.0;
    view.pendingUrl.clear();
    view.currentUrl.clear();
    view.bridgeScript.clear();
    view.navigationDone = false;
    view.canceledNavigation = false;
    view.pendingDocument = 0;
    view.pendingEvents.clear();
    view.inputWindow = nullptr;
    ClearSlotForView(view.id);
}

void CreateBrowserView(Worker& worker, const std::shared_ptr<BrowserView>& view) {
    if (view->failed) return;
    if (!worker.environment3) {
        FailView(*view, "the WebView2 environment is not ready");
        return;
    }
    if (!worker.windowClassRegistered) {
        WNDCLASSEXW cls{};
        cls.cbSize = sizeof(cls);
        cls.lpfnWndProc = DefWindowProcW;
        cls.hInstance = GetModuleHandleW(nullptr);
        cls.lpszClassName = kHostClassName;
        if (RegisterClassExW(&cls) == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
            FailView(*view, "the hidden browser window class could not be registered");
            return;
        }
        worker.windowClassRegistered = true;
    }
    const int width = static_cast<int>(view->wantWidth);
    const int height = static_cast<int>(view->wantHeight);
    HWND window = CreateWindowExW(0, kHostClassName, L"CK2UI", WS_POPUP, -32000, -32000, width,
                                  height, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (window == nullptr) {
        FailView(*view, "the hidden browser window could not be created");
        return;
    }
    view->window = window;
    std::weak_ptr<BrowserView> weak = view;
    Worker* workerPtr = &worker;
    const HRESULT hr = worker.environment3->CreateCoreWebView2CompositionController(
        window,
        Microsoft::WRL::Callback<
            ICoreWebView2CreateCoreWebView2CompositionControllerCompletedHandler>(
            [workerPtr, weak](HRESULT result, ICoreWebView2CompositionController* controller)
                -> HRESULT {
                OnCompositionControllerCompleted(workerPtr, weak, result, controller);
                return S_OK;
            })
            .Get());
    if (FAILED(hr)) {
        LogHresult("CreateCoreWebView2CompositionController", hr);
        FailView(*view, "WebView2 composition controller creation failed");
    }
}

void NavigateView(BrowserView& view, const std::wstring& url) {
    view.currentUrl = url;
    if (!view.controllerReady || !view.webview) {
        view.pendingUrl = url;
        return;
    }
    const HRESULT hr = view.webview->Navigate(url.c_str());
    if (FAILED(hr)) {
        LogHresult("navigate", hr);
        FailView(view, "WebView2 navigation could not start");
    }
}

HWND ResolveInputWindow(BrowserView& view) {
    if (view.inputWindow != nullptr && IsWindow(view.inputWindow)) return view.inputWindow;
    view.inputWindow = nullptr;
    if (view.window == nullptr) return nullptr;
    HWND child = GetWindow(view.window, GW_CHILD);
    while (child != nullptr) {
        wchar_t className[64] = {};
        if (GetClassNameW(child, className, 64) > 0 &&
            wcscmp(className, L"Chrome_WidgetWin_0") == 0) {
            view.inputWindow = child;
            break;
        }
        child = GetWindow(child, GW_HWNDNEXT);
    }
    return view.inputWindow;
}

void SendMouseToView(BrowserView& view, MouseKind kind, std::int32_t x, std::int32_t y,
                     std::uint32_t mouseData) {
    if (view.failed || !view.controllerReady || !view.composition || !view.controllerVisible) {
        return;
    }
    COREWEBVIEW2_MOUSE_EVENT_KIND eventKind = COREWEBVIEW2_MOUSE_EVENT_KIND_MOVE;
    COREWEBVIEW2_MOUSE_EVENT_VIRTUAL_KEYS virtualKeys =
        COREWEBVIEW2_MOUSE_EVENT_VIRTUAL_KEYS_NONE;
    UINT32 data = mouseData;
    POINT point{x, y};
    switch (kind) {
        case MouseKind::Move:
            eventKind = COREWEBVIEW2_MOUSE_EVENT_KIND_MOVE;
            break;
        case MouseKind::LeftDown:
            eventKind = COREWEBVIEW2_MOUSE_EVENT_KIND_LEFT_BUTTON_DOWN;
            virtualKeys = COREWEBVIEW2_MOUSE_EVENT_VIRTUAL_KEYS_LEFT_BUTTON;
            break;
        case MouseKind::LeftUp:
            eventKind = COREWEBVIEW2_MOUSE_EVENT_KIND_LEFT_BUTTON_UP;
            break;
        case MouseKind::RightDown:
            eventKind = COREWEBVIEW2_MOUSE_EVENT_KIND_RIGHT_BUTTON_DOWN;
            virtualKeys = COREWEBVIEW2_MOUSE_EVENT_VIRTUAL_KEYS_RIGHT_BUTTON;
            break;
        case MouseKind::RightUp:
            eventKind = COREWEBVIEW2_MOUSE_EVENT_KIND_RIGHT_BUTTON_UP;
            break;
        case MouseKind::MiddleDown:
            eventKind = COREWEBVIEW2_MOUSE_EVENT_KIND_MIDDLE_BUTTON_DOWN;
            virtualKeys = COREWEBVIEW2_MOUSE_EVENT_VIRTUAL_KEYS_MIDDLE_BUTTON;
            break;
        case MouseKind::MiddleUp:
            eventKind = COREWEBVIEW2_MOUSE_EVENT_KIND_MIDDLE_BUTTON_UP;
            break;
        case MouseKind::Wheel:
            eventKind = COREWEBVIEW2_MOUSE_EVENT_KIND_WHEEL;
            break;
        case MouseKind::Leave:
            eventKind = COREWEBVIEW2_MOUSE_EVENT_KIND_LEAVE;
            point.x = 0;
            point.y = 0;
            break;
    }
    const HRESULT hr = view.composition->SendMouseInput(eventKind, virtualKeys, data, point);
    if (FAILED(hr)) {
        LogViewOnce(view, "mouse", "SendMouseInput failed (hr=0x%08lx)",
                    static_cast<unsigned long>(hr));
    }
}

void SendKeyToView(BrowserView& view, const Command& command) {
    if (view.failed || !view.controllerReady || !view.controllerVisible) return;
    if (command.vk == 0) return;
    HWND inputWindow = ResolveInputWindow(view);
    if (inputWindow == nullptr) {
        LogViewOnce(view, "keywindow", "WebView2 input window was not found; key dropped");
        return;
    }
    LPARAM lParam = 1;
    lParam |= static_cast<LPARAM>(command.scan & 0xffu) << 16;
    if (command.extended) lParam |= 1 << 24;
    if (command.alt) lParam |= 1 << 29;
    if (!command.keyDown || command.repeat) lParam |= 1 << 30;
    if (!command.keyDown) lParam |= 1 << 31;
    PostMessageW(inputWindow, command.keyDown ? WM_KEYDOWN : WM_KEYUP,
                 static_cast<WPARAM>(command.vk), lParam);
    if (command.keyDown) {
        for (wchar_t ch : command.keyChars) {
            PostMessageW(inputWindow, WM_CHAR, static_cast<WPARAM>(ch), lParam);
        }
    }
}

void ProcessCommand(Worker& worker, Command& command) {
    switch (command.kind) {
        case CommandKind::Create: {
            auto existing = worker.views.find(command.view);
            if (existing != worker.views.end()) {
                CloseBrowserView(*existing->second);
                worker.views.erase(existing);
            }
            auto view = std::make_shared<BrowserView>();
            view->id = command.view;
            view->slot = GetOrCreateSlot(command.view);
            view->document = command.document;
            view->wantWidth = command.width > 0 ? command.width : 320;
            view->wantHeight = command.height > 0 ? command.height : 240;
            view->wantScale = command.scale > 0.0 ? command.scale : 1.0;
            view->wantVisible = true;
            view->pendingUrl = command.url;
            view->originUtf8 = WideToUtf8(command.origin.c_str());
            view->modIdUtf8 = command.modId;
            view->viewIdUtf8 = command.viewId;
            view->keyboardCapture = command.keyboardCapture;
            view->bridgeScript = BuildBridgeScript(view->originUtf8, view->modIdUtf8,
                                                   view->viewIdUtf8, view->keyboardCapture);
            view->navigationDone = false;
            view->pendingDocument = 0;
            view->pendingEvents.clear();
            worker.views[command.view] = view;
            CreateBrowserView(worker, view);
            break;
        }
        case CommandKind::Show: {
            auto it = worker.views.find(command.view);
            if (it == worker.views.end()) break;
            auto& view = it->second;
            view->wantVisible = true;
            if (command.width > 0) view->wantWidth = command.width;
            if (command.height > 0) view->wantHeight = command.height;
            if (command.scale > 0.0) view->wantScale = command.scale;
            if (view->controllerReady) {
                ApplyViewport(worker, view, view->wantWidth, view->wantHeight, view->wantScale);
                UpdateVisibility(worker, view, true);
            }
            break;
        }
        case CommandKind::Hide: {
            auto it = worker.views.find(command.view);
            if (it == worker.views.end()) break;
            it->second->wantVisible = false;
            UpdateVisibility(worker, it->second, false);
            break;
        }
        case CommandKind::Close:
        case CommandKind::Destroy: {
            auto it = worker.views.find(command.view);
            if (it == worker.views.end()) break;
            CloseBrowserView(*it->second);
            worker.views.erase(it);
            break;
        }
        case CommandKind::Navigate:
        case CommandKind::Reload: {
            auto it = worker.views.find(command.view);
            if (it == worker.views.end()) break;
            auto& view = it->second;
            view->failed = false;
            view->pendingDocument = command.document;
            view->shownDocument = 0;
            view->readyDocument = 0;
            view->navigationDone = false;
            view->canceledNavigation = false;
            view->pendingEvents.clear();
            ClearSlotForView(view->id);
            NavigateView(*view, command.url);
            break;
        }
        case CommandKind::Resize: {
            auto it = worker.views.find(command.view);
            if (it == worker.views.end()) break;
            auto& view = it->second;
            view->wantWidth = command.width > 0 ? command.width : 1;
            view->wantHeight = command.height > 0 ? command.height : 1;
            if (command.scale > 0.0) view->wantScale = command.scale;
            if (view->controllerReady) {
                ApplyViewport(worker, view, view->wantWidth, view->wantHeight, view->wantScale);
            }
            break;
        }
        case CommandKind::PageEvent: {
            auto it = worker.views.find(command.view);
            if (it == worker.views.end()) break;
            auto& view = it->second;
            if (view->document != command.document && view->pendingDocument != command.document) {
                break;
            }
            QueueOrPostEvent(*view, command.document, command.json);
            break;
        }
        case CommandKind::MouseInput: {
            auto it = worker.views.find(command.view);
            if (it == worker.views.end()) break;
            auto& view = it->second;
            if (view->document != command.document) break;
            SendMouseToView(*view, command.mouseKind, command.x, command.y, command.mouseData);
            break;
        }
        case CommandKind::KeyInput: {
            auto it = worker.views.find(command.view);
            if (it == worker.views.end()) break;
            auto& view = it->second;
            if (view->document != command.document) break;
            SendKeyToView(*view, command);
            break;
        }
        case CommandKind::BlurPage: {
            auto it = worker.views.find(command.view);
            if (it == worker.views.end()) break;
            auto& view = it->second;
            if (view->document != command.document || !view->webview) break;
            view->webview->ExecuteScript(
                L"if (document.activeElement && document.activeElement.blur) { "
                L"document.activeElement.blur(); }",
                nullptr);
            break;
        }
    }
}

void DrainCommands(Worker& worker) {
    for (;;) {
        Command command;
        {
            std::lock_guard<std::mutex> lock(g_commandMutex);
            if (g_commands.empty()) break;
            command = std::move(g_commands.front());
            g_commands.pop_front();
        }
        ProcessCommand(worker, command);
    }
}

void ShutdownWorker(Worker& worker) {
    for (auto& pair : worker.views) CloseBrowserView(*pair.second);
    worker.views.clear();
    worker.environment3 = nullptr;
    worker.environment = nullptr;
    worker.captureDevice = nullptr;
    worker.context = nullptr;
    worker.d3d11 = nullptr;
    worker.queueController = nullptr;
}

bool InitializeWorker(Worker& worker) {
    DispatcherQueueOptions options{};
    options.dwSize = sizeof(options);
    options.threadType = DQTYPE_THREAD_CURRENT;
    options.apartmentType = DQTAT_COM_STA;
    HRESULT hr = CreateDispatcherQueueController(
        options, reinterpret_cast<ABI::Windows::System::IDispatcherQueueController**>(
                     winrt::put_abi(worker.queueController)));
    if (FAILED(hr)) {
        LogHresult("CreateDispatcherQueueController", hr);
        engine::WorkerSetAvailability(kAvailabilityUnavailable,
                                      "the UI dispatcher could not start");
        return false;
    }

    const UINT creationFlags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
    const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0,
                                        D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0};
    D3D_FEATURE_LEVEL featureLevel = D3D_FEATURE_LEVEL_11_0;
    hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, creationFlags, levels,
                           ARRAYSIZE(levels), D3D11_SDK_VERSION,
                           reinterpret_cast<ID3D11Device**>(worker.d3d11.put()), &featureLevel,
                           reinterpret_cast<ID3D11DeviceContext**>(worker.context.put()));
    if (hr == E_INVALIDARG) {
        hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, creationFlags,
                               levels + 1, ARRAYSIZE(levels) - 1, D3D11_SDK_VERSION,
                               reinterpret_cast<ID3D11Device**>(worker.d3d11.put()),
                               &featureLevel,
                               reinterpret_cast<ID3D11DeviceContext**>(worker.context.put()));
    }
    if (FAILED(hr) || !worker.d3d11 || !worker.context) {
        LogHresult("D3D11CreateDevice", hr);
        engine::WorkerSetAvailability(kAvailabilityUnavailable,
                                      "the capture D3D11 device could not be created");
        return false;
    }
    winrt::com_ptr<ID3D10Multithread> multithread;
    if (SUCCEEDED(worker.d3d11->QueryInterface(IID_PPV_ARGS(multithread.put()))) && multithread) {
        multithread->SetMultithreadProtected(TRUE);
    }
    winrt::com_ptr<IDXGIDevice> dxgiDevice;
    hr = worker.d3d11->QueryInterface(IID_PPV_ARGS(dxgiDevice.put()));
    if (FAILED(hr) || !dxgiDevice) {
        LogHresult("IDXGIDevice", hr);
        engine::WorkerSetAvailability(kAvailabilityUnavailable,
                                      "the capture D3D11 device is not usable");
        return false;
    }
    ::IInspectable* rawDevice = nullptr;
    hr = CreateDirect3D11DeviceFromDXGIDevice(dxgiDevice.get(), &rawDevice);
    if (FAILED(hr) || rawDevice == nullptr) {
        LogHresult("CreateDirect3D11DeviceFromDXGIDevice", hr);
        engine::WorkerSetAvailability(kAvailabilityUnavailable,
                                      "the capture device interop failed");
        return false;
    }
    winrt::Windows::Foundation::IInspectable inspectable{rawDevice,
                                                         winrt::take_ownership_from_abi};
    worker.captureDevice = inspectable.as<IDirect3DDevice>();
    if (!worker.captureDevice) {
        engine::WorkerSetAvailability(kAvailabilityUnavailable,
                                      "the capture device projection failed");
        return false;
    }
    return true;
}

void StartEnvironment(Worker& worker) {
    Worker* workerPtr = &worker;
    const HRESULT hr = CreateCoreWebView2EnvironmentWithOptions(
        nullptr, worker.userDataDirectory.c_str(), nullptr,
        Microsoft::WRL::Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
            [workerPtr](HRESULT result, ICoreWebView2Environment* environment) -> HRESULT {
                OnEnvironmentCompleted(workerPtr, result, environment);
                return S_OK;
            })
            .Get());
    if (FAILED(hr)) {
        LogHresult("CreateCoreWebView2EnvironmentWithOptions", hr);
        worker.environmentFailed = true;
        engine::WorkerSetAvailability(kAvailabilityUnavailable,
                                      "the WebView2 environment could not be created");
    }
}

bool IsInputWindowHwnd(Worker& worker, HWND hwnd) {
    if (hwnd == nullptr) return false;
    for (const auto& pair : worker.views) {
        if (pair.second && pair.second->inputWindow == hwnd) return true;
    }
    return false;
}

DWORD WINAPI ThreadProc(LPVOID parameter) {
    auto* worker = static_cast<Worker*>(parameter);
    try {
        winrt::init_apartment(winrt::apartment_type::single_threaded);
    } catch (...) {
        engine::WorkerSetAvailability(kAvailabilityUnavailable,
                                      "the WebView2 STA thread could not initialize");
        return 0;
    }
    if (!CheckSupportedWindows()) {
        engine::WorkerSetAvailability(
            kAvailabilityUnavailable,
            "Windows 10 version 2004 (build 19041) or later is required for the web UI");
        return 0;
    }
    LPWSTR version = nullptr;
    const HRESULT versionHr = GetAvailableCoreWebView2BrowserVersionString(nullptr, &version);
    if (FAILED(versionHr) || version == nullptr || version[0] == L'\0') {
        if (version != nullptr) CoTaskMemFree(version);
        engine::WorkerSetAvailability(
            kAvailabilityUnavailable,
            "the WebView2 Runtime is not installed (Windows 10 2004+ or Windows 11 with the "
            "WebView2 Runtime is required)");
        return 0;
    }
    const std::string versionText = WideToUtf8(version);
    CoTaskMemFree(version);
    Log(kLogLevel_Info, "browser: WebView2 Runtime %s detected", versionText.c_str());

    if (!InitializeWorker(*worker)) {
        ShutdownWorker(*worker);
        return 0;
    }
    StartEnvironment(*worker);

    while (!g_stopping.load(std::memory_order_acquire)) {
        MSG message;
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            if (!IsInputWindowHwnd(*worker, message.hwnd)) TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        DrainCommands(*worker);
        if (worker->environmentFailed) break;
        HANDLE wake = g_wakeEvent;
        if (wake == nullptr) break;
        const DWORD wait = MsgWaitForMultipleObjectsEx(1, &wake, 10, QS_ALLINPUT,
                                                       MWMO_INPUTAVAILABLE);
        if (wait == WAIT_OBJECT_0) ResetEvent(wake);
    }
    ShutdownWorker(*worker);
    return 0;
}

}  // namespace

bool Start(const std::wstring& userDataDirectory) {
    bool expected = false;
    if (!g_started.compare_exchange_strong(expected, true)) return true;
    HANDLE wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (wake == nullptr) {
        g_started.store(false);
        return false;
    }
    g_wakeEvent = wake;
    g_stopping.store(false);
    auto* worker = new Worker();
    worker->userDataDirectory = userDataDirectory;
    HANDLE thread = CreateThread(nullptr, 0, &ThreadProc, worker, 0, nullptr);
    if (thread == nullptr) {
        g_wakeEvent = nullptr;
        CloseHandle(wake);
        delete worker;
        g_started.store(false);
        return false;
    }
    CloseHandle(thread);
    return true;
}

void Stop() {
    g_stopping.store(true);
    HANDLE wake = g_wakeEvent;
    if (wake != nullptr) SetEvent(wake);
}

void CreateDocument(ViewId view, std::wstring url, std::uint64_t document, std::uint32_t width,
                     std::uint32_t height, double scale, std::wstring origin, std::string modId,
                     std::string viewId, bool keyboardCapture) {
    Command command;
    command.kind = CommandKind::Create;
    command.view = view;
    command.url = std::move(url);
    command.document = document;
    command.width = width;
    command.height = height;
    command.scale = scale;
    command.origin = std::move(origin);
    command.modId = std::move(modId);
    command.viewId = std::move(viewId);
    command.keyboardCapture = keyboardCapture;
    PostCommand(std::move(command));
}

void Show(ViewId view, std::uint32_t width, std::uint32_t height, double scale) {
    Command command;
    command.kind = CommandKind::Show;
    command.view = view;
    command.width = width;
    command.height = height;
    command.scale = scale;
    PostCommand(std::move(command));
}

void Hide(ViewId view) {
    Command command;
    command.kind = CommandKind::Hide;
    command.view = view;
    PostCommand(std::move(command));
}

void CloseDocument(ViewId view) {
    Command command;
    command.kind = CommandKind::Close;
    command.view = view;
    PostCommand(std::move(command));
}

void Navigate(ViewId view, std::wstring url, std::uint64_t document) {
    Command command;
    command.kind = CommandKind::Navigate;
    command.view = view;
    command.url = std::move(url);
    command.document = document;
    PostCommand(std::move(command));
}

void Reload(ViewId view, std::wstring url, std::uint64_t document) {
    Command command;
    command.kind = CommandKind::Reload;
    command.view = view;
    command.url = std::move(url);
    command.document = document;
    PostCommand(std::move(command));
}

void Resize(ViewId view, std::uint32_t width, std::uint32_t height, double scale) {
    Command command;
    command.kind = CommandKind::Resize;
    command.view = view;
    command.width = width;
    command.height = height;
    command.scale = scale;
    PostCommand(std::move(command));
}

void DestroyView(ViewId view) {
    Command command;
    command.kind = CommandKind::Destroy;
    command.view = view;
    PostCommand(std::move(command));
}

void PostEvent(ViewId view, std::uint64_t document, std::string json) {
    Command command;
    command.kind = CommandKind::PageEvent;
    command.view = view;
    command.document = document;
    command.json = std::move(json);
    PostCommand(std::move(command));
}

void SendMouseInput(ViewId view, std::uint64_t document, MouseKind kind, std::int32_t x,
                    std::int32_t y, std::uint32_t mouseData) {
    Command command;
    command.kind = CommandKind::MouseInput;
    command.view = view;
    command.document = document;
    command.mouseKind = kind;
    command.x = x;
    command.y = y;
    command.mouseData = mouseData;
    PostCommand(std::move(command));
}

void SendKeyInput(ViewId view, std::uint64_t document, bool down, std::uint32_t vk,
                  std::uint32_t scan, bool extended, bool alt, bool repeat, const wchar_t* chars,
                  int charCount) {
    Command command;
    command.kind = CommandKind::KeyInput;
    command.view = view;
    command.document = document;
    command.keyDown = down;
    command.vk = vk;
    command.scan = scan;
    command.extended = extended;
    command.alt = alt;
    command.repeat = repeat;
    if (chars != nullptr && charCount > 0) {
        command.keyChars.assign(chars, chars + charCount);
    }
    PostCommand(std::move(command));
}

void BlurPage(ViewId view, std::uint64_t document) {
    Command command;
    command.kind = CommandKind::BlurPage;
    command.view = view;
    command.document = document;
    PostCommand(std::move(command));
}

bool TakeLatestFrame(ViewId view, std::uint64_t* lastSequence, std::vector<std::uint8_t>& buffer,
                     std::uint32_t& width, std::uint32_t& height) {
    if (lastSequence == nullptr) return false;
    auto slot = FindSlot(view);
    if (!slot) return false;
    std::lock_guard<std::mutex> lock(slot->mutex);
    if (!slot->has || slot->sequence <= *lastSequence) return false;
    buffer.swap(slot->pixels);
    width = slot->width;
    height = slot->height;
    *lastSequence = slot->sequence;
    slot->has = false;
    return true;
}

void ClearFrame(ViewId view) {
    auto slot = FindSlot(view);
    if (!slot) return;
    std::lock_guard<std::mutex> lock(slot->mutex);
    slot->has = false;
    slot->width = 0;
    slot->height = 0;
    std::vector<std::uint8_t>().swap(slot->pixels);
}

}  // namespace ck2ui::browser
