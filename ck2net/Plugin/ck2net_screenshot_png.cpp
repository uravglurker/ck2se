// WIC PNG writer for POST /game/screenshot: encode into a temp file in the target directory,
// then replace the target with one MoveFileExW so an existing screenshot is never truncated.
#include "ck2net_screenshot.h"

#include <windows.h>
#include <objbase.h>
#include <wincodec.h>

#include <atomic>
#include <cstdio>
#include <cwchar>
#include <string>

namespace ck2net {

namespace {

std::atomic<int> g_failNextEncode{0};
volatile LONG g_tempSequence = 0;

template <typename T>
class ComPtr {
public:
    ComPtr() = default;
    ComPtr(const ComPtr&) = delete;
    ComPtr& operator=(const ComPtr&) = delete;
    ~ComPtr() { Reset(); }

    T** Put() {
        Reset();
        return &m_pointer;
    }

    T* Get() const { return m_pointer; }

    T* operator->() const { return m_pointer; }

    void Reset() {
        if (m_pointer != nullptr) {
            m_pointer->Release();
            m_pointer = nullptr;
        }
    }

private:
    T* m_pointer = nullptr;
};

std::wstring LongPath(const wchar_t* path) {
    std::wstring value(path);
    if (value.size() >= MAX_PATH && value.compare(0, 4, L"\\\\?\\") != 0)
        return L"\\\\?\\" + value;
    return value;
}

}  // namespace

void ScreenshotTestSetFailNextEncode(int enable) noexcept {
    g_failNextEncode.store(enable != 0 ? 1 : 0, std::memory_order_release);
}

int WriteScreenshotPngAtomic(const wchar_t* target, int width, int height,
                             const unsigned char* bgra, unsigned long long* bytesOut,
                             long* hrOut, unsigned long* errorOut) noexcept {
    if (bytesOut != nullptr) *bytesOut = 0;
    if (hrOut != nullptr) *hrOut = 0;
    if (errorOut != nullptr) *errorOut = 0;
    if (target == nullptr || target[0] == L'\0' || width <= 0 || height <= 0 || bgra == nullptr)
        return 1;

    if (g_failNextEncode.exchange(0, std::memory_order_acq_rel) != 0) {
        if (hrOut != nullptr) *hrOut = static_cast<long>(E_FAIL);
        return 1;
    }

    const unsigned long long totalBytes =
        static_cast<unsigned long long>(width) * 4ull * static_cast<unsigned long long>(height);
    if (totalBytes > 0xFFFFFFFFull) {
        if (hrOut != nullptr) *hrOut = static_cast<long>(E_OUTOFMEMORY);
        return 1;
    }

    wchar_t rawTemp[kScreenshotWideMax + 64] = {};
    const unsigned long pid = static_cast<unsigned long>(GetCurrentProcessId());
    const unsigned long long tick = GetTickCount64();
    const unsigned long sequence =
        static_cast<unsigned long>(InterlockedIncrement(&g_tempSequence));
    if (swprintf_s(rawTemp, L"%ls.tmp-%lu-%llu-%lu", target, pid, tick, sequence) < 0) {
        if (hrOut != nullptr) *hrOut = static_cast<long>(E_FAIL);
        return 1;
    }
    const std::wstring tempPath = LongPath(rawTemp);
    const std::wstring targetPath = LongPath(target);

    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (FAILED(hr)) {
        if (hrOut != nullptr) *hrOut = static_cast<long>(hr);
        return 1;
    }

    int result = 0;
    {
        ComPtr<IWICImagingFactory> factory;
        hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                              IID_IWICImagingFactory,
                              reinterpret_cast<void**>(factory.Put()));
        if (SUCCEEDED(hr)) {
            ComPtr<IWICStream> stream;
            hr = factory->CreateStream(stream.Put());
            if (SUCCEEDED(hr))
                hr = stream->InitializeFromFilename(tempPath.c_str(), GENERIC_WRITE);
            ComPtr<IWICBitmapEncoder> encoder;
            if (SUCCEEDED(hr))
                hr = factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, encoder.Put());
            if (SUCCEEDED(hr)) hr = encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache);
            ComPtr<IWICBitmapFrameEncode> frame;
            if (SUCCEEDED(hr)) hr = encoder->CreateNewFrame(frame.Put(), nullptr);
            if (SUCCEEDED(hr)) hr = frame->Initialize(nullptr);
            if (SUCCEEDED(hr))
                hr = frame->SetSize(static_cast<UINT>(width), static_cast<UINT>(height));
            WICPixelFormatGUID pixelFormat = GUID_WICPixelFormat32bppBGRA;
            if (SUCCEEDED(hr)) hr = frame->SetPixelFormat(&pixelFormat);
            if (SUCCEEDED(hr) && !IsEqualGUID(pixelFormat, GUID_WICPixelFormat32bppBGRA))
                hr = static_cast<HRESULT>(E_FAIL);
            if (SUCCEEDED(hr))
                hr = frame->WritePixels(static_cast<UINT>(height), static_cast<UINT>(width) * 4u,
                                        static_cast<UINT>(totalBytes),
                                        const_cast<BYTE*>(bgra));
            if (SUCCEEDED(hr)) hr = frame->Commit();
            if (SUCCEEDED(hr)) hr = encoder->Commit();
        }
        if (FAILED(hr)) {
            if (hrOut != nullptr) *hrOut = static_cast<long>(hr);
            result = 1;
        }
    }
    CoUninitialize();

    if (result != 0) {
        DeleteFileW(tempPath.c_str());
        return 1;
    }

    if (!MoveFileExW(tempPath.c_str(), targetPath.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        const unsigned long error = GetLastError();
        if (errorOut != nullptr) *errorOut = error;
        if (hrOut != nullptr) *hrOut = static_cast<long>(HRESULT_FROM_WIN32(error));
        DeleteFileW(tempPath.c_str());
        return 2;
    }

    WIN32_FILE_ATTRIBUTE_DATA data{};
    if (bytesOut != nullptr &&
        GetFileAttributesExW(targetPath.c_str(), GetFileExInfoStandard, &data)) {
        *bytesOut = (static_cast<unsigned long long>(data.nFileSizeHigh) << 32) |
                    static_cast<unsigned long long>(data.nFileSizeLow);
    }
    return 0;
}

}  // namespace ck2net
