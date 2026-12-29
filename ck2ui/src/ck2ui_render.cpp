// D3D9 hooks and compositing: Present (CK2SE trampoline id 22318) resolves the game
// device, reports client area and patches the device's EndScene vtable slot. At
// EndScene the visible views draw bottom to top as premultiplied-alpha textured quads
// into the backbuffer.

#include "ck2ui_internal.h"

#include <windows.h>
#include <d3d9.h>

#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <unordered_map>
#include <vector>

namespace ck2ui::render {
namespace {

constexpr std::uint64_t kPresentHookId = 22318ull;
constexpr std::size_t kEndSceneVtableIndex = 0x150 / sizeof(void*);
constexpr std::size_t kMaxVtablePatches = 4;
constexpr DWORD kQuadFvf = D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1;

using PresentFn = void (*)(void*);
using EndSceneFn = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*);

struct Vertex {
    float x;
    float y;
    float z;
    float rhw;
    D3DCOLOR color;
    float u;
    float v;
};

struct VtablePatch {
    void** vtable = nullptr;
    EndSceneFn original = nullptr;
};

struct GpuView {
    IDirect3DTexture9* texture = nullptr;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::uint64_t lastSequence = 0;
    std::vector<std::uint8_t> uploadBuffer;
};

ck2se::HookHandle g_presentHook{};
std::atomic<PresentFn> g_presentOriginal{nullptr};
std::atomic<IDirect3DDevice9*> g_device{nullptr};
std::atomic<bool> g_loggedMissingTrampoline{false};
std::atomic<bool> g_loggedBackbuffer{false};
std::atomic<bool> g_loggedRenderTarget{false};
std::atomic<bool> g_loggedStateBlock{false};
std::atomic<bool> g_loggedDraw{false};
std::atomic<bool> g_loggedEndSceneOriginal{false};
std::atomic<bool> g_loggedFirstDraw{false};
std::atomic<bool> g_loggedNonCooperative{false};

SRWLOCK g_patchLock = SRWLOCK_INIT;
VtablePatch g_patches[kMaxVtablePatches];
std::size_t g_patchCount = 0;

IDirect3DDevice9* g_resourcesDevice = nullptr;
IDirect3DStateBlock9* g_stateBlock = nullptr;
std::unordered_map<ViewId, GpuView> g_gpu;
std::uint64_t g_frameSceneOrdinal = 0;
std::uint64_t g_lastFrameScenes = 0;

bool LogOnce(std::atomic<bool>& flag) {
    bool expected = false;
    return flag.compare_exchange_strong(expected, true, std::memory_order_relaxed);
}

HRESULT STDMETHODCALLTYPE EndSceneDetour(IDirect3DDevice9* device);

EndSceneFn LookupOriginal(IDirect3DDevice9* device) {
    if (device == nullptr) return nullptr;
    auto** vtable = *reinterpret_cast<void***>(device);
    if (vtable == nullptr) return nullptr;
    EndSceneFn original = nullptr;
    AcquireSRWLockShared(&g_patchLock);
    for (std::size_t i = 0; i < g_patchCount; ++i) {
        if (g_patches[i].vtable == vtable) {
            original = g_patches[i].original;
            break;
        }
    }
    ReleaseSRWLockShared(&g_patchLock);
    return original;
}

bool EnsurePatched(IDirect3DDevice9* device) {
    if (device == nullptr) return false;
    auto** vtable = *reinterpret_cast<void***>(device);
    if (vtable == nullptr) return false;
    void** slot = &vtable[kEndSceneVtableIndex];
    if (*slot == reinterpret_cast<void*>(&EndSceneDetour)) return true;

    bool patched = false;
    AcquireSRWLockExclusive(&g_patchLock);
    if (*slot != reinterpret_cast<void*>(&EndSceneDetour)) {
        std::size_t index = g_patchCount;
        for (std::size_t i = 0; i < g_patchCount; ++i) {
            if (g_patches[i].vtable == vtable) {
                index = i;
                break;
            }
        }
        void* current = *slot;
        if (index == g_patchCount) {
            if (g_patchCount >= kMaxVtablePatches) {
                ReleaseSRWLockExclusive(&g_patchLock);
                return false;
            }
            g_patches[g_patchCount].vtable = vtable;
            g_patches[g_patchCount].original = reinterpret_cast<EndSceneFn>(current);
            index = g_patchCount;
            ++g_patchCount;
        }
        DWORD oldProtect = 0;
        if (VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &oldProtect)) {
            *slot = reinterpret_cast<void*>(&EndSceneDetour);
            DWORD restored = 0;
            VirtualProtect(slot, sizeof(void*), oldProtect, &restored);
            patched = true;
        } else {
            ReleaseSRWLockExclusive(&g_patchLock);
            return false;
        }
    }
    ReleaseSRWLockExclusive(&g_patchLock);
    return patched || *slot == reinterpret_cast<void*>(&EndSceneDetour);
}

void LiftPatch(IDirect3DDevice9* device) {
    if (device == nullptr) return;
    auto** vtable = *reinterpret_cast<void***>(device);
    if (vtable == nullptr) return;
    void** slot = &vtable[kEndSceneVtableIndex];
    if (*slot != reinterpret_cast<void*>(&EndSceneDetour)) return;
    AcquireSRWLockExclusive(&g_patchLock);
    if (*slot == reinterpret_cast<void*>(&EndSceneDetour)) {
        for (std::size_t i = 0; i < g_patchCount; ++i) {
            if (g_patches[i].vtable != vtable) continue;
            DWORD oldProtect = 0;
            if (VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &oldProtect)) {
                *slot = reinterpret_cast<void*>(g_patches[i].original);
                DWORD restored = 0;
                VirtualProtect(slot, sizeof(void*), oldProtect, &restored);
            }
            break;
        }
    }
    ReleaseSRWLockExclusive(&g_patchLock);
}

void ReleaseGpuResources() {
    for (auto& pair : g_gpu) {
        if (pair.second.texture != nullptr) pair.second.texture->Release();
    }
    g_gpu.clear();
    if (g_stateBlock != nullptr) {
        g_stateBlock->Release();
        g_stateBlock = nullptr;
    }
    g_resourcesDevice = nullptr;
}

bool EnsureStateBlock(IDirect3DDevice9* device) {
    if (g_stateBlock != nullptr) return true;
    IDirect3DStateBlock9* block = nullptr;
    const HRESULT hr = device->CreateStateBlock(D3DSBT_ALL, &block);
    if (FAILED(hr) || block == nullptr) {
        if (block != nullptr) block->Release();
        if (LogOnce(g_loggedStateBlock)) {
            Log(kLogLevel_Warn, "render: CreateStateBlock failed (hr=0x%08lx)",
                static_cast<unsigned long>(hr));
        }
        return false;
    }
    g_stateBlock = block;
    return true;
}

bool UploadTexture(IDirect3DDevice9* device, GpuView& gpu, const std::uint8_t* pixels,
                   std::uint32_t width, std::uint32_t height) {
    if (pixels == nullptr || width == 0 || height == 0 || width > 16384 || height > 16384) {
        return false;
    }
    if (gpu.texture == nullptr || gpu.width != width || gpu.height != height) {
        if (gpu.texture != nullptr) {
            gpu.texture->Release();
            gpu.texture = nullptr;
        }
        IDirect3DTexture9* texture = nullptr;
        const HRESULT hr = device->CreateTexture(width, height, 1, D3DUSAGE_DYNAMIC,
                                                 D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &texture,
                                                 nullptr);
        if (FAILED(hr) || texture == nullptr) {
            if (texture != nullptr) texture->Release();
            if (LogOnce(g_loggedDraw)) {
                Log(kLogLevel_Warn,
                    "render: view texture %ux%u could not be created (hr=0x%08lx)", width, height,
                    static_cast<unsigned long>(hr));
            }
            return false;
        }
        gpu.texture = texture;
        gpu.width = width;
        gpu.height = height;
    }
    D3DLOCKED_RECT locked{};
    const HRESULT lockHr = gpu.texture->LockRect(0, &locked, nullptr, D3DLOCK_DISCARD);
    if (FAILED(lockHr) || locked.pBits == nullptr) {
        if (SUCCEEDED(lockHr)) gpu.texture->UnlockRect(0);
        gpu.texture->Release();
        gpu.texture = nullptr;
        gpu.width = 0;
        gpu.height = 0;
        if (LogOnce(g_loggedDraw)) {
            Log(kLogLevel_Warn, "render: view texture lock failed (hr=0x%08lx)",
                static_cast<unsigned long>(lockHr));
        }
        return false;
    }
    const std::size_t rowBytes = static_cast<std::size_t>(width) * 4u;
    for (std::uint32_t y = 0; y < height; ++y) {
        std::memcpy(static_cast<std::uint8_t*>(locked.pBits) +
                        static_cast<std::size_t>(y) * locked.Pitch,
                    pixels + static_cast<std::size_t>(y) * rowBytes, rowBytes);
    }
    gpu.texture->UnlockRect(0);
    return true;
}

void DrawViewsImpl(IDirect3DDevice9* device) {
    IDirect3DSurface9* backbuffer = nullptr;
    HRESULT hr = device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &backbuffer);
    if (FAILED(hr) || backbuffer == nullptr) {
        if (backbuffer != nullptr) backbuffer->Release();
        if (LogOnce(g_loggedBackbuffer)) {
            Log(kLogLevel_Warn, "render: GetBackBuffer failed (hr=0x%08lx)",
                static_cast<unsigned long>(hr));
        }
        return;
    }
    D3DSURFACE_DESC desc{};
    hr = backbuffer->GetDesc(&desc);
    if (FAILED(hr) || desc.Width == 0 || desc.Height == 0 ||
        (desc.Format != D3DFMT_A8R8G8B8 && desc.Format != D3DFMT_X8R8G8B8)) {
        backbuffer->Release();
        if (LogOnce(g_loggedBackbuffer)) {
            Log(kLogLevel_Warn, "render: backbuffer format 0x%x is not supported",
                static_cast<unsigned>(desc.Format));
        }
        return;
    }
    IDirect3DSurface9* renderTarget = nullptr;
    if (SUCCEEDED(device->GetRenderTarget(0, &renderTarget)) && renderTarget != nullptr) {
        if (renderTarget != backbuffer) {
            renderTarget->Release();
            backbuffer->Release();
            if (LogOnce(g_loggedRenderTarget)) {
                Log(kLogLevel_Info,
                    "render: current render target is not the backbuffer; overlay skipped");
            }
            return;
        }
        renderTarget->Release();
    }
    backbuffer->Release();

    const std::uint64_t sceneOrdinal = ++g_frameSceneOrdinal;
    if (g_lastFrameScenes != 0 && sceneOrdinal != g_lastFrameScenes) return;

    if (g_resourcesDevice != device) {
        ReleaseGpuResources();
        g_resourcesDevice = device;
    }

    const std::vector<engine::RenderView> views = engine::SnapshotRenderViews();
    if (views.empty()) return;
    for (auto it = g_gpu.begin(); it != g_gpu.end();) {
        if (!engine::IsViewAlive(it->first)) {
            if (it->second.texture != nullptr) it->second.texture->Release();
            it = g_gpu.erase(it);
        } else {
            ++it;
        }
    }
    for (const engine::RenderView& view : views) {
        GpuView& gpu = g_gpu[view.view];
        std::uint32_t width = 0;
        std::uint32_t height = 0;
        if (browser::TakeLatestFrame(view.view, &gpu.lastSequence, gpu.uploadBuffer, width,
                                     height)) {
            UploadTexture(device, gpu, gpu.uploadBuffer.data(), width, height);
        }
    }

    const EndSceneFn endSceneOriginal = LookupOriginal(device);
    if (endSceneOriginal == nullptr) {
        if (LogOnce(g_loggedEndSceneOriginal)) {
            Log(kLogLevel_Error, "render: original EndScene is missing for the active device");
        }
        return;
    }
    if (!EnsureStateBlock(device)) return;
    hr = g_stateBlock->Capture();
    if (FAILED(hr)) {
        // A device Reset invalidates the state block; recreate it on the next frame.
        g_stateBlock->Release();
        g_stateBlock = nullptr;
        if (LogOnce(g_loggedStateBlock)) {
            Log(kLogLevel_Warn,
                "render: state block capture failed (hr=0x%08lx); recreating next frame",
                static_cast<unsigned long>(hr));
        }
        return;
    }
    hr = device->BeginScene();
    if (FAILED(hr)) {
        if (LogOnce(g_loggedStateBlock)) {
            Log(kLogLevel_Warn, "render: BeginScene failed (hr=0x%08lx)",
                static_cast<unsigned long>(hr));
        }
        g_stateBlock->Apply();
        return;
    }

    const UINT width = desc.Width;
    const UINT height = desc.Height;
    D3DVIEWPORT9 viewport{0, 0, width, height, 0.0f, 1.0f};
    device->SetViewport(&viewport);
    device->SetRenderState(D3DRS_ZENABLE, FALSE);
    device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    device->SetRenderState(D3DRS_LIGHTING, FALSE);
    device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
    device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    device->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
    device->SetRenderState(D3DRS_SEPARATEALPHABLENDENABLE, FALSE);
    device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
    device->SetRenderState(D3DRS_FOGENABLE, FALSE);
    device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
    device->SetRenderState(D3DRS_CLIPPING, FALSE);
    device->SetRenderState(D3DRS_COLORWRITEENABLE,
                           D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN |
                               D3DCOLORWRITEENABLE_BLUE | D3DCOLORWRITEENABLE_ALPHA);
    device->SetRenderState(D3DRS_SRGBWRITEENABLE, FALSE);
    device->SetVertexShader(nullptr);
    device->SetPixelShader(nullptr);
    device->SetFVF(kQuadFvf);
    device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    device->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
    device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    device->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
    for (DWORD stage = 1; stage < 8; ++stage) {
        device->SetTextureStageState(stage, D3DTSS_COLOROP, D3DTOP_DISABLE);
    }
    device->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    device->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
    device->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    device->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);

    bool drewAny = false;
    for (const engine::RenderView& view : views) {
        if (view.opacity <= 0.0) continue;
        auto it = g_gpu.find(view.view);
        if (it == g_gpu.end() || it->second.texture == nullptr) continue;
        const float left = static_cast<float>(view.rect.x);
        const float top = static_cast<float>(view.rect.y);
        const float right = left + static_cast<float>(view.rect.width);
        const float bottom = top + static_cast<float>(view.rect.height);
        if (right <= left || bottom <= top) continue;
        const double opacity = view.opacity > 1.0 ? 1.0 : view.opacity;
        const BYTE level = static_cast<BYTE>(opacity * 255.0 + 0.5);
        const D3DCOLOR color = D3DCOLOR_ARGB(level, level, level, level);
        const Vertex quad[4] = {
            {left, top, 0.0f, 1.0f, color, 0.0f, 0.0f},
            {right, top, 0.0f, 1.0f, color, 1.0f, 0.0f},
            {right, bottom, 0.0f, 1.0f, color, 1.0f, 1.0f},
            {left, bottom, 0.0f, 1.0f, color, 0.0f, 1.0f},
        };
        device->SetTexture(0, it->second.texture);
        const HRESULT drawHr = device->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, quad, sizeof(Vertex));
        if (FAILED(drawHr)) {
            if (LogOnce(g_loggedDraw)) {
                Log(kLogLevel_Warn, "render: DrawPrimitiveUP failed (hr=0x%08lx)",
                    static_cast<unsigned long>(drawHr));
            }
        } else {
            drewAny = true;
        }
    }
    const HRESULT endHr = endSceneOriginal(device);
    const HRESULT applyHr = g_stateBlock->Apply();
    if (FAILED(endHr)) {
        if (LogOnce(g_loggedDraw)) {
            Log(kLogLevel_Warn, "render: EndScene failed (hr=0x%08lx)",
                static_cast<unsigned long>(endHr));
        }
    }
    if (FAILED(applyHr)) {
        g_stateBlock->Release();
        g_stateBlock = nullptr;
        if (LogOnce(g_loggedDraw)) {
            Log(kLogLevel_Warn, "render: state block restore failed (hr=0x%08lx)",
                static_cast<unsigned long>(applyHr));
        }
    }
    if (drewAny && !g_loggedFirstDraw.exchange(true, std::memory_order_relaxed)) {
        Log(kLogLevel_Info, "render: first view frame drawn on %ux%u backbuffer", width, height);
    }
}

void DrawViews(IDirect3DDevice9* device) {
    try {
        DrawViewsImpl(device);
    } catch (...) {
        static std::atomic<bool> logged{false};
        if (LogOnce(logged)) {
            Log(kLogLevel_Error, "render: exception inside the view draw; frame skipped");
        }
    }
}

HRESULT STDMETHODCALLTYPE EndSceneDetourImpl(IDirect3DDevice9* device) {
    if (device == nullptr) return D3DERR_INVALIDCALL;
    const EndSceneFn original = LookupOriginal(device);
    if (original == nullptr) {
        if (LogOnce(g_loggedEndSceneOriginal)) {
            Log(kLogLevel_Error, "render: original EndScene is missing at the detour; failing closed");
        }
        return D3DERR_INVALIDCALL;
    }
    const HRESULT hr = original(device);
    if (SUCCEEDED(hr) && device == g_device.load(std::memory_order_acquire) &&
        engine::AnyVisibleView()) {
        __try {
            DrawViews(device);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            if (LogOnce(g_loggedDraw)) {
                Log(kLogLevel_Warn, "render: an exception occurred inside the view draw");
            }
        }
    }
    return hr;
}

HRESULT STDMETHODCALLTYPE EndSceneDetour(IDirect3DDevice9* device) {
    try {
        return EndSceneDetourImpl(device);
    } catch (...) {
        static std::atomic<bool> logged{false};
        if (LogOnce(logged)) {
            Log(kLogLevel_Error, "render: exception in the EndScene detour; scene unchanged");
        }
        return D3DERR_INVALIDCALL;
    }
}

// Game's live UI scale (Graphics::gui_scale), the same field enginefixes bakes
// from the display DPI: one logical UI pixel is this many backbuffer pixels.
constexpr std::size_t kGraphicsGuiScale = 0x1e8;

double ReadGraphicsUiScale(const void* graphics) {
    if (graphics == nullptr) return 0.0;
    __try {
        const float scale = *reinterpret_cast<const float*>(
            static_cast<const unsigned char*>(graphics) + kGraphicsGuiScale);
        if (std::isfinite(scale) && scale >= static_cast<float>(kMinUiScale) &&
            scale <= static_cast<float>(kMaxUiScale)) {
            return static_cast<double>(scale);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    return 0.0;
}

void UpdateDisplayFromDevice(IDirect3DDevice9* device, const void* graphics) {
    if (device == nullptr) return;
    IDirect3DSurface9* backbuffer = nullptr;
    const HRESULT hr = device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &backbuffer);
    if (FAILED(hr) || backbuffer == nullptr) {
        if (backbuffer != nullptr) backbuffer->Release();
        return;
    }
    D3DSURFACE_DESC desc{};
    const HRESULT descHr = backbuffer->GetDesc(&desc);
    backbuffer->Release();
    if (SUCCEEDED(descHr) && desc.Width > 0 && desc.Height > 0) {
        engine::UpdateDisplay(static_cast<std::int32_t>(desc.Width),
                              static_cast<std::int32_t>(desc.Height),
                              ReadGraphicsUiScale(graphics));
    }
}

bool ResolveGraphicsDevice(void* graphics, IDirect3DDevice9** outDevice, int* outReason) {
    *outDevice = nullptr;
    *outReason = 0;
    if (graphics == nullptr) return false;
    auto* bytes = static_cast<unsigned char*>(graphics);
    void* renderer = *reinterpret_cast<void**>(bytes + 0x88);
    if (renderer == nullptr) return false;
    auto* device = *reinterpret_cast<IDirect3DDevice9**>(
        static_cast<unsigned char*>(renderer) + 8);
    if (device == nullptr) return false;
    if (*reinterpret_cast<unsigned char*>(bytes + 0x638) == 0) {
        *outReason = 1;
        return false;
    }
    *outDevice = device;
    return true;
}

void PresentDetourImpl(void* graphics) {
    engine::PumpGameEvents();
    if (g_frameSceneOrdinal > 0) g_lastFrameScenes = g_frameSceneOrdinal;
    g_frameSceneOrdinal = 0;
    const bool anyVisible = engine::AnyVisibleView();
    if (graphics == nullptr) {
        if (anyVisible) {
            static std::atomic<bool> logged{false};
            if (LogOnce(logged)) {
                Log(kLogLevel_Warn, "render: Present graphics pointer is null");
            }
        }
    } else {
        __try {
            IDirect3DDevice9* device = nullptr;
            int reason = 0;
            if (ResolveGraphicsDevice(graphics, &device, &reason)) {
                g_device.store(device, std::memory_order_release);
                UpdateDisplayFromDevice(device, graphics);
                engine::PumpGameEvents();
                if (anyVisible || engine::AnyVisibleView()) {
                    EnsurePatched(device);
                } else {
                    LiftPatch(device);
                }
            } else if (reason == 1 && LogOnce(g_loggedNonCooperative)) {
                Log(kLogLevel_Warn,
                    "render: graphics device is not cooperative; the view draw stays inactive");
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            static std::atomic<bool> logged{false};
            if (LogOnce(logged)) {
                Log(kLogLevel_Warn, "render: an exception occurred while resolving the device");
            }
        }
    }
    PresentFn original = g_presentOriginal.load(std::memory_order_acquire);
    if (original == nullptr) {
        if (!g_loggedMissingTrampoline.exchange(true, std::memory_order_relaxed)) {
            Log(kLogLevel_Error, "render: Present trampoline is missing; refusing to call the target");
        }
        return;
    }
    original(graphics);
}

void PresentDetour(void* graphics) {
    try {
        PresentDetourImpl(graphics);
    } catch (...) {
        static std::atomic<bool> logged{false};
        if (LogOnce(logged)) {
            Log(kLogLevel_Error, "render: exception in the Present detour; calling the trampoline");
        }
        PresentFn original = g_presentOriginal.load(std::memory_order_acquire);
        if (original != nullptr) original(graphics);
    }
}

}  // namespace

bool InstallPresentHook(PluginHandle plugin, const Ck2seTrampolineInterface* trampoline) {
    if (trampoline == nullptr || trampoline->interfaceVersion < kInterfaceVersion_Trampoline ||
        trampoline->InstallByID == nullptr) {
        return false;
    }
    if (!trampoline->InstallByID(plugin, kPresentHookId,
                                 reinterpret_cast<void*>(&PresentDetour), &g_presentHook)) {
        return false;
    }
    g_presentOriginal.store(ck2se::hook_original<PresentFn>(g_presentHook),
                            std::memory_order_release);
    return g_presentOriginal.load(std::memory_order_acquire) != nullptr;
}

void Shutdown() {
    for (std::size_t i = 0; i < kMaxVtablePatches; ++i) {
        if (i >= g_patchCount || g_patches[i].vtable == nullptr) break;
        void** slot = &g_patches[i].vtable[kEndSceneVtableIndex];
        if (*slot == reinterpret_cast<void*>(&EndSceneDetour)) {
            DWORD oldProtect = 0;
            if (VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &oldProtect)) {
                *slot = reinterpret_cast<void*>(g_patches[i].original);
                DWORD restored = 0;
                VirtualProtect(slot, sizeof(void*), oldProtect, &restored);
            }
        }
    }
    ReleaseGpuResources();
    browser::Stop();
}

}  // namespace ck2ui::render
