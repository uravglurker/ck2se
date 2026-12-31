// Image decode entry point, limits and the WIC PNG/JPEG path. GIF and WebP live in their own
// translation units behind ck2net_image_internal.h.
#include "ck2net_image_internal.h"

#include <windows.h>
#include <objbase.h>
#include <wincodec.h>

#include <cstring>
#include <cwchar>
#include <new>
#include <string>

namespace ck2net {

namespace {

constexpr std::size_t kPngSignatureSize = 8;
constexpr std::uint8_t kPngSignature[kPngSignatureSize] = {0x89, 0x50, 0x4E, 0x47,
                                                            0x0D, 0x0A, 0x1A, 0x0A};

template <typename T>
class ComPtr {
public:
    ComPtr() = default;
    ComPtr(const ComPtr&) = delete;
    ComPtr& operator=(const ComPtr&) = delete;
    ~ComPtr() {
        if (pointer != nullptr) pointer->Release();
    }

    T** Put() {
        if (pointer != nullptr) {
            pointer->Release();
            pointer = nullptr;
        }
        return &pointer;
    }

    T* Get() const { return pointer; }
    T* operator->() const { return pointer; }

private:
    T* pointer = nullptr;
};

class ComScope {
public:
    explicit ComScope(bool own) : own_(own) {}
    ~ComScope() {
        if (own_) CoUninitialize();
    }
    ComScope(const ComScope&) = delete;
    ComScope& operator=(const ComScope&) = delete;

private:
    bool own_;
};

ImageDecodeStatus MapHresult(HRESULT hr) {
    return hr == E_OUTOFMEMORY ? ImageDecodeStatus::OutOfMemory : ImageDecodeStatus::Malformed;
}

std::wstring LongPath(const wchar_t* path) {
    std::wstring value(path);
    if (value.size() >= MAX_PATH && value.compare(0, 4, L"\\\\?\\") != 0)
        return L"\\\\?\\" + value;
    return value;
}

bool ReadWholeFile(const wchar_t* path, std::vector<std::uint8_t>* bytes,
                   ImageDecodeStatus* status, std::string* error) {
    const std::wstring wide = LongPath(path);
    HANDLE file = CreateFileW(wide.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        image_internal::SetImageError(error, "cannot open image file");
        *status = ImageDecodeStatus::Malformed;
        return false;
    }
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(file, &size) || size.QuadPart < 0) {
        CloseHandle(file);
        image_internal::SetImageError(error, "cannot read image file size");
        *status = ImageDecodeStatus::Malformed;
        return false;
    }
    if (size.QuadPart > kImageMaxFileBytes) {
        CloseHandle(file);
        image_internal::SetImageError(error, "image file exceeds the 256 MiB file limit");
        *status = ImageDecodeStatus::LimitExceeded;
        return false;
    }
    bytes->resize(static_cast<std::size_t>(size.QuadPart));
    std::size_t offset = 0;
    while (offset < bytes->size()) {
        const DWORD chunk = static_cast<DWORD>(
            (bytes->size() - offset) > 0x7FFFFFFFu ? 0x7FFFFFFFu : (bytes->size() - offset));
        DWORD read = 0;
        if (!ReadFile(file, bytes->data() + offset, chunk, &read, nullptr) || read == 0) {
            CloseHandle(file);
            image_internal::SetImageError(error, "cannot read image file");
            *status = ImageDecodeStatus::Malformed;
            return false;
        }
        offset += read;
    }
    CloseHandle(file);
    return true;
}

}  // namespace

namespace image_internal {

void SetImageError(std::string* error, const char* text) {
    if (error != nullptr) *error = text != nullptr ? text : "";
}

bool ValidateImageDimensions(int width, int height, const ImageLimits& limits,
                             std::string* error) {
    if (width <= 0 || height <= 0) {
        SetImageError(error, "image dimensions are zero");
        return false;
    }
    if (width > limits.maxSide || height > limits.maxSide) {
        SetImageError(error, "image dimensions exceed the pixel side limit");
        return false;
    }
    if (static_cast<std::int64_t>(width) * static_cast<std::int64_t>(height) > limits.maxPixels) {
        SetImageError(error, "decoded image exceeds the megapixel limit");
        return false;
    }
    return true;
}

bool ValidateNextImageFrame(int width, int height, const ImageLimits& limits,
                            std::size_t existingFrames, std::string* error) {
    if (existingFrames >= limits.maxFrames) {
        SetImageError(error, "animation exceeds the frame count limit");
        return false;
    }
    const std::int64_t framePixels =
        static_cast<std::int64_t>(width) * static_cast<std::int64_t>(height);
    const std::int64_t frameNumber = static_cast<std::int64_t>(existingFrames) + 1;
    if (framePixels > limits.maxTotalPixels / frameNumber) {
        SetImageError(error, "animation exceeds the total raw-pixel budget");
        return false;
    }
    return true;
}

ImageDecodeStatus DecodePngJpeg(const std::uint8_t* data, std::size_t size,
                                const ImageLimits& limits, DecodedImage* out, std::string* error) {
    if (size > 0xFFFFFFFFu) {
        SetImageError(error, "compressed image exceeds the WIC stream limit");
        return ImageDecodeStatus::LimitExceeded;
    }

    const HRESULT coHr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const bool ownsCom = SUCCEEDED(coHr);
    if (FAILED(coHr) && coHr != RPC_E_CHANGED_MODE) {
        SetImageError(error, "COM initialization failed");
        return ImageDecodeStatus::Malformed;
    }
    ComScope comScope(ownsCom);

    ComPtr<IWICImagingFactory> factory;
    HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_IWICImagingFactory,
                                  reinterpret_cast<void**>(factory.Put()));
    if (FAILED(hr) || factory.Get() == nullptr) {
        SetImageError(error, "WIC imaging factory unavailable");
        return MapHresult(hr);
    }

    ComPtr<IWICStream> stream;
    hr = factory->CreateStream(stream.Put());
    if (SUCCEEDED(hr)) {
        hr = stream->InitializeFromMemory(const_cast<BYTE*>(reinterpret_cast<const BYTE*>(data)),
                                          static_cast<DWORD>(size));
    }
    if (FAILED(hr)) {
        SetImageError(error, "WIC memory stream failed");
        return MapHresult(hr);
    }

    ComPtr<IWICBitmapDecoder> decoder;
    hr = factory->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnDemand,
                                          decoder.Put());
    if (FAILED(hr) || decoder.Get() == nullptr) {
        SetImageError(error, "invalid PNG or JPEG data");
        return MapHresult(hr);
    }

    ComPtr<IWICBitmapFrameDecode> frame;
    hr = decoder->GetFrame(0, frame.Put());
    if (FAILED(hr) || frame.Get() == nullptr) {
        SetImageError(error, "image has no decodable frame");
        return MapHresult(hr);
    }

    UINT width = 0;
    UINT height = 0;
    hr = frame->GetSize(&width, &height);
    if (FAILED(hr) || width == 0 || height == 0 || width > 0x7FFFFFFFu || height > 0x7FFFFFFFu) {
        SetImageError(error, "image dimensions are invalid");
        return FAILED(hr) ? MapHresult(hr) : ImageDecodeStatus::Malformed;
    }
    const int frameWidth = static_cast<int>(width);
    const int frameHeight = static_cast<int>(height);
    if (!ValidateImageDimensions(frameWidth, frameHeight, limits, error))
        return ImageDecodeStatus::LimitExceeded;
    if (!ValidateNextImageFrame(frameWidth, frameHeight, limits, 0, error))
        return ImageDecodeStatus::LimitExceeded;

    ComPtr<IWICFormatConverter> converter;
    hr = factory->CreateFormatConverter(converter.Put());
    if (FAILED(hr)) {
        SetImageError(error, "WIC format converter unavailable");
        return MapHresult(hr);
    }
    hr = converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone,
                               nullptr, 0, WICBitmapPaletteTypeCustom);
    if (FAILED(hr)) {
        SetImageError(error, "WIC RGBA conversion unsupported");
        return MapHresult(hr);
    }

    const std::size_t byteCount =
        static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4u;
    ImageFrame decoded;
    decoded.rgba.resize(byteCount);
    hr = converter->CopyPixels(nullptr, width * 4u, static_cast<UINT>(byteCount),
                               decoded.rgba.data());
    if (FAILED(hr)) {
        SetImageError(error, "image pixel decode failed");
        return MapHresult(hr);
    }
    decoded.delayMs = 0;

    out->width = frameWidth;
    out->height = frameHeight;
    out->loopCount = kImageLoopNone;
    out->frames.clear();
    out->frames.push_back(std::move(decoded));
    return ImageDecodeStatus::Ok;
}

}  // namespace image_internal

ImageFormat DetectImageFormat(const std::uint8_t* data, std::size_t size) noexcept {
    if (data == nullptr) return ImageFormat::Unknown;
    if (size >= kPngSignatureSize && std::memcmp(data, kPngSignature, kPngSignatureSize) == 0)
        return ImageFormat::Png;
    if (size >= 3 && data[0] == 0xFF && data[1] == 0xD8 && data[2] == 0xFF)
        return ImageFormat::Jpeg;
    if (size >= 6 && (std::memcmp(data, "GIF87a", 6) == 0 || std::memcmp(data, "GIF89a", 6) == 0))
        return ImageFormat::Gif;
    if (size >= 12 && std::memcmp(data, "RIFF", 4) == 0 && std::memcmp(data + 8, "WEBP", 4) == 0)
        return ImageFormat::WebP;
    return ImageFormat::Unknown;
}

ImageDecodeStatus DecodeImage(const std::uint8_t* data, std::size_t size, DecodedImage* out,
                              std::string* error, const ImageLimits* limits) noexcept {
    try {
        if (error != nullptr) error->clear();
        if (out == nullptr) {
            image_internal::SetImageError(error, "output image is null");
            return ImageDecodeStatus::InvalidArgument;
        }
        *out = DecodedImage{};
        if (data == nullptr) {
            image_internal::SetImageError(error, "image data is null");
            return ImageDecodeStatus::InvalidArgument;
        }
        if (size == 0) {
            image_internal::SetImageError(error, "image data is empty");
            return ImageDecodeStatus::Malformed;
        }

        const ImageLimits effective = limits != nullptr ? *limits : ImageLimits{};
        if (effective.maxSide <= 0 || effective.maxPixels <= 0 || effective.maxTotalPixels <= 0 ||
            effective.maxFrames == 0) {
            image_internal::SetImageError(error, "invalid image limits");
            return ImageDecodeStatus::InvalidArgument;
        }

        ImageDecodeStatus status = ImageDecodeStatus::UnsupportedFormat;
        switch (DetectImageFormat(data, size)) {
            case ImageFormat::Png:
            case ImageFormat::Jpeg:
                status = image_internal::DecodePngJpeg(data, size, effective, out, error);
                break;
            case ImageFormat::Gif:
                status = image_internal::DecodeGif(data, size, effective, out, error);
                break;
            case ImageFormat::WebP:
                status = image_internal::DecodeWebP(data, size, effective, out, error);
                break;
            default:
                image_internal::SetImageError(error, "unsupported image format");
                status = ImageDecodeStatus::UnsupportedFormat;
                break;
        }
        if (status != ImageDecodeStatus::Ok) *out = DecodedImage{};
        return status;
    } catch (const std::bad_alloc&) {
        if (out != nullptr) {
            out->frames.clear();
            out->width = 0;
            out->height = 0;
            out->loopCount = kImageLoopNone;
        }
        try {
            image_internal::SetImageError(error, "out of memory decoding image");
        } catch (...) {
        }
        return ImageDecodeStatus::OutOfMemory;
    } catch (...) {
        if (out != nullptr) {
            out->frames.clear();
            out->width = 0;
            out->height = 0;
            out->loopCount = kImageLoopNone;
        }
        try {
            image_internal::SetImageError(error, "image decoder failed");
        } catch (...) {
        }
        return ImageDecodeStatus::Malformed;
    }
}

ImageDecodeStatus DecodeImageFile(const wchar_t* path, DecodedImage* out, std::string* error,
                                  const ImageLimits* limits) noexcept {
    try {
        if (error != nullptr) error->clear();
        if (out == nullptr) {
            image_internal::SetImageError(error, "output image is null");
            return ImageDecodeStatus::InvalidArgument;
        }
        *out = DecodedImage{};
        if (path == nullptr || path[0] == L'\0') {
            image_internal::SetImageError(error, "image path is empty");
            return ImageDecodeStatus::InvalidArgument;
        }
        std::vector<std::uint8_t> bytes;
        ImageDecodeStatus status = ImageDecodeStatus::Ok;
        if (!ReadWholeFile(path, &bytes, &status, error)) return status;
        if (bytes.empty()) {
            image_internal::SetImageError(error, "image data is empty");
            return ImageDecodeStatus::Malformed;
        }
        return DecodeImage(bytes.data(), bytes.size(), out, error, limits);
    } catch (const std::bad_alloc&) {
        if (out != nullptr) {
            out->frames.clear();
            out->width = 0;
            out->height = 0;
            out->loopCount = kImageLoopNone;
        }
        try {
            image_internal::SetImageError(error, "out of memory reading image");
        } catch (...) {
        }
        return ImageDecodeStatus::OutOfMemory;
    } catch (...) {
        if (out != nullptr) {
            out->frames.clear();
            out->width = 0;
            out->height = 0;
            out->loopCount = kImageLoopNone;
        }
        try {
            image_internal::SetImageError(error, "image decode failed");
        } catch (...) {
        }
        return ImageDecodeStatus::Malformed;
    }
}

}  // namespace ck2net
