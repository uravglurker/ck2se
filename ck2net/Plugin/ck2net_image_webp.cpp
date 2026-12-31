// WebP decoder backed by the vendored libwebp decoder and demuxer: still images decode with
// WebPDecodeRGBAInto, animations through WebPAnimDecoder (full composited canvas frames plus
// cumulative timestamps converted to per-frame delays).
#include "ck2net_image_internal.h"

#include "../../ck2se/third_party/libwebp/src/webp/decode.h"
#include "../../ck2se/third_party/libwebp/src/webp/demux.h"

#include <memory>
#include <new>
#include <string>
#include <utility>
#include <vector>

namespace ck2net {
namespace image_internal {
namespace {

struct AnimDecoderDeleter {
    void operator()(WebPAnimDecoder* decoder) const {
        if (decoder != nullptr) WebPAnimDecoderDelete(decoder);
    }
};

}  // namespace

ImageDecodeStatus DecodeWebP(const std::uint8_t* data, std::size_t size,
                             const ImageLimits& limits, DecodedImage* out, std::string* error) {
    WebPBitstreamFeatures features{};
    if (WebPGetFeatures(data, size, &features) != VP8_STATUS_OK) {
        SetImageError(error, "invalid WebP bitstream");
        return ImageDecodeStatus::Malformed;
    }
    if (features.width <= 0 || features.height <= 0) {
        SetImageError(error, "WebP dimensions are invalid");
        return ImageDecodeStatus::Malformed;
    }
    if (!ValidateImageDimensions(features.width, features.height, limits, error))
        return ImageDecodeStatus::LimitExceeded;

    if (!features.has_animation) {
        if (!ValidateNextImageFrame(features.width, features.height, limits, 0, error))
            return ImageDecodeStatus::LimitExceeded;
        const std::size_t byteCount =
            static_cast<std::size_t>(features.width) * static_cast<std::size_t>(features.height) * 4u;
        ImageFrame decoded;
        decoded.rgba.resize(byteCount);
        if (WebPDecodeRGBAInto(data, size, decoded.rgba.data(), byteCount,
                               features.width * 4) == nullptr) {
            SetImageError(error, "WebP pixel decode failed");
            return ImageDecodeStatus::Malformed;
        }
        decoded.delayMs = 0;
        out->width = features.width;
        out->height = features.height;
        out->loopCount = kImageLoopNone;
        out->frames.clear();
        out->frames.push_back(std::move(decoded));
        return ImageDecodeStatus::Ok;
    }

    WebPAnimDecoderOptions options{};
    if (!WebPAnimDecoderOptionsInit(&options)) {
        SetImageError(error, "WebP anim decoder options failed");
        return ImageDecodeStatus::Malformed;
    }
    options.color_mode = MODE_RGBA;
    options.use_threads = 0;

    WebPData payload{};
    payload.bytes = data;
    payload.size = size;
    std::unique_ptr<WebPAnimDecoder, AnimDecoderDeleter> decoder(
        WebPAnimDecoderNew(&payload, &options));
    if (!decoder) {
        SetImageError(error, "WebP animation decoder failed");
        return ImageDecodeStatus::Malformed;
    }

    WebPAnimInfo info{};
    if (!WebPAnimDecoderGetInfo(decoder.get(), &info) || info.canvas_width == 0 ||
        info.canvas_height == 0 || info.frame_count == 0) {
        SetImageError(error, "WebP animation info is invalid");
        return ImageDecodeStatus::Malformed;
    }
    if (info.canvas_width > 0x7FFFFFFFu || info.canvas_height > 0x7FFFFFFFu) {
        SetImageError(error, "WebP dimensions are invalid");
        return ImageDecodeStatus::Malformed;
    }
    const int canvasWidth = static_cast<int>(info.canvas_width);
    const int canvasHeight = static_cast<int>(info.canvas_height);
    if (!ValidateImageDimensions(canvasWidth, canvasHeight, limits, error))
        return ImageDecodeStatus::LimitExceeded;
    if (static_cast<std::size_t>(info.frame_count) > limits.maxFrames) {
        SetImageError(error, "animation exceeds the frame count limit");
        return ImageDecodeStatus::LimitExceeded;
    }
    const std::int64_t canvasPixels =
        static_cast<std::int64_t>(canvasWidth) * static_cast<std::int64_t>(canvasHeight);
    const std::int64_t frameCount = static_cast<std::int64_t>(info.frame_count);
    if (canvasPixels > limits.maxTotalPixels / frameCount) {
        SetImageError(error, "animation exceeds the total raw-pixel budget");
        return ImageDecodeStatus::LimitExceeded;
    }

    const std::size_t byteCount =
        static_cast<std::size_t>(canvasWidth) * static_cast<std::size_t>(canvasHeight) * 4u;
    out->frames.clear();
    out->frames.reserve(info.frame_count);
    int previousTimestamp = 0;
    while (WebPAnimDecoderHasMoreFrames(decoder.get())) {
        std::uint8_t* buffer = nullptr;
        int timestamp = 0;
        if (!WebPAnimDecoderGetNext(decoder.get(), &buffer, &timestamp) || buffer == nullptr) {
            SetImageError(error, "WebP animation frame decode failed");
            return ImageDecodeStatus::Malformed;
        }
        ImageFrame decoded;
        decoded.rgba.assign(buffer, buffer + byteCount);
        int delay = timestamp - previousTimestamp;
        if (delay < 0) delay = 0;
        decoded.delayMs = delay;
        previousTimestamp = timestamp;
        out->frames.push_back(std::move(decoded));
    }
    if (out->frames.size() != static_cast<std::size_t>(info.frame_count)) {
        SetImageError(error, "WebP animation frame count mismatch");
        return ImageDecodeStatus::Malformed;
    }

    out->width = canvasWidth;
    out->height = canvasHeight;
    out->loopCount =
        out->frames.size() > 1 ? static_cast<int>(info.loop_count) : kImageLoopNone;
    return ImageDecodeStatus::Ok;
}

}  // namespace image_internal
}  // namespace ck2net
