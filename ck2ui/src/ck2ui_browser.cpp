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
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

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
constexpr const wchar_t* kReadyScript = LR"JS(
(function () {
  if (window.__ck2uiReadyPosted) return;
  window.__ck2uiReadyPosted = true;
  function post() {
    try {
      if (window.chrome && window.chrome.webview) {
        window.chrome.webview.postMessage("ck2ui:ready");
      }
    } catch (e) {}
  }
  if (document.readyState === "complete" || document.readyState === "interactive") post();
  else document.addEventListener("DOMContentLoaded", post, { once: true });
})();
)JS";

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
};

struct Command {
    CommandKind kind = CommandKind::Create;
    ViewId view = nullptr;
    std::wstring url;
    std::uint64_t document = 0;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
};

struct Worker;
struct BrowserView {
    ViewId id = nullptr;
    std::shared_ptr<FrameSlot> slot;
    std::uint32_t wantWidth = 320;
    std::uint32_t wantHeight = 240;
    std::uint32_t viewportWidth = 0;
    std::uint32_t viewportHeight = 0;
    bool wantVisible = false;
    bool failed = false;
    bool controllerReady = false;
    bool controllerVisible = false;
    std::uint64_t document = 0;
    std::uint64_t shownDocument = 0;
    std::uint64_t readyDocument = 0;
    std::wstring pendingUrl;
    std::wstring currentUrl;
    HWND window = nullptr;

    winrt::com_ptr<ICoreWebView2CompositionController> composition;
    winrt::com_ptr<ICoreWebView2Controller> controller;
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
                   std::uint32_t height) {
    if (!view) return;
    if (width == 0) width = 1;
    if (height == 0) height = 1;
    if (view->viewportWidth == width && view->viewportHeight == height &&
        (view->window == nullptr || view->rootVisual != nullptr)) {
        return;
    }
    if (view->captureStarted) StopCapture(*view);
    view->viewportWidth = width;
    view->viewportHeight = height;
    if (view->window != nullptr) {
        SetWindowPos(view->window, nullptr, -32000, -32000, static_cast<int>(width),
                     static_cast<int>(height), SWP_NOZORDER | SWP_NOACTIVATE);
    }
    if (view->rootVisual) {
        view->rootVisual.Size({static_cast<float>(width), static_cast<float>(height)});
    }
    if (view->controllerReady && view->controller) {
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
    controller3->put_ShouldDetectMonitorScaleChanges(FALSE);
    controller3->put_RasterizationScale(1.0);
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
    const HRESULT scriptHr = view->webview->AddScriptToExecuteOnDocumentCreated(
        kReadyScript,
        Microsoft::WRL::Callback<ICoreWebView2AddScriptToExecuteOnDocumentCreatedCompletedHandler>(
            [](HRESULT result, LPCWSTR) -> HRESULT {
                if (FAILED(result)) LogHresult("ready script injection", result);
                return S_OK;
            })
            .Get());
    if (FAILED(scriptHr)) LogHresult("AddScriptToExecuteOnDocumentCreated", scriptHr);

    view->webview->add_WebMessageReceived(
        Microsoft::WRL::Callback<ICoreWebView2WebMessageReceivedEventHandler>(
            [weak](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* args) -> HRESULT {
                auto current = weak.lock();
                if (!current || args == nullptr) return S_OK;
                LPWSTR message = nullptr;
                if (FAILED(args->TryGetWebMessageAsString(&message)) || message == nullptr) {
                    return S_OK;
                }
                if (wcscmp(message, L"ck2ui:ready") == 0) {
                    if (current->readyDocument != current->document) {
                        current->readyDocument = current->document;
                        engine::WorkerNotifyViewReady(current->id, current->document);
                    }
                }
                ::CoTaskMemFree(message);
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
                    char message[128];
                    std::snprintf(message, sizeof(message),
                                  "WebView2 navigation failed (web error %d)",
                                  static_cast<int>(status));
                    FailView(*current, message);
                }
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
    ApplyViewport(*worker, view, view->wantWidth, view->wantHeight);
    if (!view->pendingUrl.empty()) {
        view->currentUrl = view->pendingUrl;
        const HRESULT navHr = view->webview->Navigate(view->currentUrl.c_str());
        if (FAILED(navHr)) {
            LogHresult("navigate", navHr);
            FailView(*view, "WebView2 navigation could not start");
            return;
        }
        view->pendingUrl.clear();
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
    view.pendingUrl.clear();
    view.currentUrl.clear();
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
            view->wantVisible = true;
            view->pendingUrl = command.url;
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
            if (view->controllerReady) {
                ApplyViewport(worker, view, view->wantWidth, view->wantHeight);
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
            view->document = command.document;
            view->shownDocument = 0;
            view->readyDocument = 0;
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
            if (view->controllerReady) {
                ApplyViewport(worker, view, view->wantWidth, view->wantHeight);
            }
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
            TranslateMessage(&message);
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
                     std::uint32_t height) {
    Command command;
    command.kind = CommandKind::Create;
    command.view = view;
    command.url = std::move(url);
    command.document = document;
    command.width = width;
    command.height = height;
    PostCommand(std::move(command));
}

void Show(ViewId view, std::uint32_t width, std::uint32_t height) {
    Command command;
    command.kind = CommandKind::Show;
    command.view = view;
    command.width = width;
    command.height = height;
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

void Resize(ViewId view, std::uint32_t width, std::uint32_t height) {
    Command command;
    command.kind = CommandKind::Resize;
    command.view = view;
    command.width = width;
    command.height = height;
    PostCommand(std::move(command));
}

void DestroyView(ViewId view) {
    Command command;
    command.kind = CommandKind::Destroy;
    command.view = view;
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
