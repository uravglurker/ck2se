// The D3D9 side of POST /game/screenshot: the Present wrapper detour (CK2AL 22318,
// 0x140C4D7A0) and the backbuffer readback copied at Present entry, before the original
// Present runs. The readback is a GPU backbuffer copy, not a desktop capture, so the window
// does not need to be foreground or unoccluded while the game presents frames.
#include "ck2net_internal.h"
#include "ck2net_screenshot.h"

#include <d3d9.h>

#include <atomic>
#include <cstdlib>
#include <cstring>

namespace ck2net {

namespace {

using PresentFn = void (*)(void*);

std::atomic<PresentFn> g_presentOriginal{nullptr};
ck2se::HookHandle g_presentHook{};

void PluginLog(int level, const char* text) {
    ck2net_internal::Log(level, "%s", text != nullptr ? text : "");
}

void ObserveBackend(void* graphics, bool* rendererValid, bool* deviceCooperative) noexcept {
    if (rendererValid != nullptr) *rendererValid = false;
    if (deviceCooperative != nullptr) *deviceCooperative = false;
    if (graphics == nullptr) return;
    __try {
        void* gfx = *reinterpret_cast<void**>(static_cast<unsigned char*>(graphics) + 0x88);
        if (gfx == nullptr) return;
        void* device = *reinterpret_cast<void**>(static_cast<unsigned char*>(gfx) + 8);
        if (device == nullptr) return;
        if (rendererValid != nullptr) *rendererValid = true;
        if (deviceCooperative != nullptr)
            *deviceCooperative =
                *reinterpret_cast<unsigned char*>(static_cast<unsigned char*>(graphics) + 0x638) !=
                0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        if (rendererValid != nullptr) *rendererValid = false;
        if (deviceCooperative != nullptr) *deviceCooperative = false;
    }
}

struct CaptureAttemptLog {
    void* gfx = nullptr;
    void* device = nullptr;
    void* backbuffer = nullptr;
    UINT width = 0;
    UINT height = 0;
    unsigned format = 0;
    HRESULT readHr = 0;
    const char* stage = "entry";
    HRESULT stageHr = 0;
    int result = kScreenshotCaptureFailed;

    ~CaptureAttemptLog() {
        if (result == 0) {
            ck2net_internal::Log(0,
                                 "screenshot: capture gfx=%p device=%p bb=%p desc=%ux%u fmt=0x%x "
                                 "read_hr=0x%08lx",
                                 gfx, device, backbuffer, width, height, format,
                                 static_cast<unsigned long>(readHr));
        } else {
            ck2net_internal::Log(1,
                                 "screenshot: capture failed gfx=%p device=%p bb=%p desc=%ux%u "
                                 "fmt=0x%x stage=%s hr=0x%08lx",
                                 gfx, device, backbuffer, width, height, format, stage,
                                 static_cast<unsigned long>(stageHr));
        }
    }
};

int CaptureReadback(void* graphics, int* outWidth, int* outHeight,
                    unsigned char** outPixels) noexcept {
    CaptureAttemptLog attempt;
    if (graphics != nullptr) {
        attempt.gfx = *reinterpret_cast<void**>(static_cast<unsigned char*>(graphics) + 0x88);
        if (attempt.gfx != nullptr) {
            auto* device = *reinterpret_cast<IDirect3DDevice9**>(
                static_cast<unsigned char*>(attempt.gfx) + 8);
            attempt.device = static_cast<void*>(device);
        }
    }
    if (graphics == nullptr || attempt.gfx == nullptr || attempt.device == nullptr) {
        attempt.stage = "renderer pointers";
        attempt.result = kScreenshotPollDeviceLost;
        return attempt.result;
    }
    if (*reinterpret_cast<unsigned char*>(static_cast<unsigned char*>(graphics) + 0x638) == 0) {
        attempt.stage = "Graphics+0x638";
        attempt.result = kScreenshotPollDeviceLost;
        return attempt.result;
    }
    auto* device = static_cast<IDirect3DDevice9*>(attempt.device);

    IDirect3DSurface9* backbuffer = nullptr;
    HRESULT hr = device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &backbuffer);
    if (FAILED(hr) || backbuffer == nullptr) {
        attempt.stage = "GetBackBuffer";
        attempt.stageHr = hr;
        if (backbuffer != nullptr) backbuffer->Release();
        attempt.result = kScreenshotCaptureFailed;
        return attempt.result;
    }
    attempt.backbuffer = static_cast<void*>(backbuffer);
    D3DSURFACE_DESC desc{};
    hr = backbuffer->GetDesc(&desc);
    attempt.width = desc.Width;
    attempt.height = desc.Height;
    attempt.format = static_cast<unsigned>(desc.Format);
    if (FAILED(hr) || desc.Width == 0 || desc.Height == 0 || desc.Width > 16384 ||
        desc.Height > 16384 || desc.Format != D3DFMT_A8R8G8B8) {
        attempt.stage = "GetDesc";
        attempt.stageHr = hr;
        backbuffer->Release();
        attempt.result = kScreenshotCaptureFailed;
        return attempt.result;
    }

    IDirect3DSurface9* systemSurface = nullptr;
    hr = device->CreateOffscreenPlainSurface(desc.Width, desc.Height, D3DFMT_A8R8G8B8,
                                             D3DPOOL_SYSTEMMEM, &systemSurface, nullptr);
    if (FAILED(hr) || systemSurface == nullptr) {
        attempt.stage = "CreateOffscreenPlainSurface";
        attempt.stageHr = hr;
        backbuffer->Release();
        attempt.result = kScreenshotCaptureFailed;
        return attempt.result;
    }

    hr = device->GetRenderTargetData(backbuffer, systemSurface);
    HRESULT readHr = hr;
    if (FAILED(hr)) {
        IDirect3DSurface9* resolved = nullptr;
        HRESULT resolveHr =
            device->CreateRenderTarget(desc.Width, desc.Height, D3DFMT_A8R8G8B8,
                                       D3DMULTISAMPLE_NONE, 0, TRUE, &resolved, nullptr);
        if (SUCCEEDED(resolveHr) && resolved != nullptr) {
            resolveHr = device->StretchRect(backbuffer, nullptr, resolved, nullptr, D3DTEXF_NONE);
            if (SUCCEEDED(resolveHr))
                resolveHr = device->GetRenderTargetData(resolved, systemSurface);
            readHr = resolveHr;
            resolved->Release();
            if (SUCCEEDED(resolveHr)) hr = resolveHr;
        } else {
            readHr = resolveHr;
        }
    }
    attempt.readHr = readHr;
    if (FAILED(hr)) {
        attempt.stage = "GetRenderTargetData";
        attempt.stageHr = readHr;
        systemSurface->Release();
        backbuffer->Release();
        attempt.result = kScreenshotCaptureFailed;
        return attempt.result;
    }

    D3DLOCKED_RECT locked{};
    hr = systemSurface->LockRect(&locked, nullptr, D3DLOCK_READONLY);
    if (FAILED(hr) || locked.pBits == nullptr) {
        attempt.stage = "LockRect";
        attempt.stageHr = hr;
        systemSurface->Release();
        backbuffer->Release();
        attempt.result = kScreenshotCaptureFailed;
        return attempt.result;
    }
    const std::size_t rowBytes = static_cast<std::size_t>(desc.Width) * 4u;
    auto* pixels =
        static_cast<unsigned char*>(std::malloc(rowBytes * static_cast<std::size_t>(desc.Height)));
    if (pixels == nullptr) {
        attempt.stage = "pixel buffer";
        systemSurface->UnlockRect();
        systemSurface->Release();
        backbuffer->Release();
        attempt.result = kScreenshotCaptureFailed;
        return attempt.result;
    }
    const auto* bits = static_cast<const unsigned char*>(locked.pBits);
    for (UINT row = 0; row < desc.Height; ++row) {
        std::memcpy(pixels + static_cast<std::size_t>(row) * rowBytes,
                    bits + static_cast<long long>(row) * static_cast<long long>(locked.Pitch),
                    rowBytes);
    }
    systemSurface->UnlockRect();
    systemSurface->Release();
    backbuffer->Release();
    *outWidth = static_cast<int>(desc.Width);
    *outHeight = static_cast<int>(desc.Height);
    *outPixels = pixels;
    attempt.result = 0;
    return 0;
}

int CaptureBackend(void* graphics, int* width, int* height, unsigned char** bgra) noexcept {
    int code = kScreenshotCaptureFailed;
    __try {
        code = CaptureReadback(graphics, width, height, bgra);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        code = kScreenshotCaptureFailed;
        ck2net_internal::Log(1, "screenshot: capture failed: the readback faulted");
    }
    return code;
}

const ScreenshotBackend g_d3dBackend{&ObserveBackend, &CaptureBackend};

void PresentDetour(void* graphics) {
    ScreenshotOnPresent(graphics);
    PresentFn original = g_presentOriginal.load(std::memory_order_acquire);
    if (original == nullptr) {
        // InstallByID stores the trampoline on the game thread before Load returns and Present
        // runs on that same thread, so this is unreachable at a real Present; fail closed with
        // one line rather than silently skipping Present or calling the target directly.
        static LONG said = 0;
        if (InterlockedCompareExchange(&said, 1, 0) == 0) {
            ck2net_internal::Log(2,
                                 "screenshot: Present trampoline missing at detour entry - "
                                 "refusing to call the target directly");
        }
        return;
    }
    original(graphics);
}

}  // namespace

void InstallScreenshotD3d() noexcept {
    SetScreenshotLogHandler(&PluginLog);
    ScreenshotSetBackend(&g_d3dBackend);

    std::uintptr_t present = 0;
    if (!ck2net_internal::ResolveId(kIdPresent,
                                    "the Present wrapper (POST /game/screenshot)", present)) {
        ck2net_internal::Log(1, "the Present wrapper did not resolve: POST /game/screenshot "
                                 "answers 503 until it does");
        return;
    }
    if (!ck2net_internal::g_trampoline->InstallByID(
            ck2net_internal::g_handle, kIdPresent, reinterpret_cast<void*>(&PresentDetour),
            &g_presentHook)) {
        ck2net_internal::Log(1, "detour at id %llu (0x140c4d7a0) was refused - POST "
                                 "/game/screenshot answers 503",
                             static_cast<unsigned long long>(kIdPresent));
        return;
    }
    g_presentOriginal.store(ck2se::hook_original<PresentFn>(g_presentHook),
                            std::memory_order_release);
    ck2net_internal::Log(0,
                         "detour installed: present 0x%llx (id %llu), trampoline %p; "
                         "POST /game/screenshot captures the backbuffer at Present entry",
                         static_cast<unsigned long long>(present),
                         static_cast<unsigned long long>(kIdPresent), g_presentHook.trampoline);
}

}  // namespace ck2net
