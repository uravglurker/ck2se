// Native image decoders for the sprite pipeline: PNG, JPEG, GIF (all frames) and WebP (all
// frames) to straight (unassociated) RGBA8. Engine-free: WIC decodes PNG/JPEG and the
// vendored libwebp decoder covers still and animated WebP.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace ck2net {

constexpr int kImageMaxSide = 8192;
constexpr std::int64_t kImageMaxPixels = 64000000;
constexpr std::int64_t kImageMaxTotalPixels = 64000000;
constexpr std::size_t kImageMaxFrames = 4096;
constexpr std::int64_t kImageMaxFileBytes = 256 * 1024 * 1024;

// loopCount: kImageLoopNone when the container has no loop metadata (static images and GIFs
// without the NETSCAPE/ANIMEXTS extension), 0 loops forever, n > 0 is the repeat count.
constexpr int kImageLoopNone = -1;
constexpr int kImageLoopInfinite = 0;

enum class ImageFormat : int {
    Unknown = 0,
    Png = 1,
    Jpeg = 2,
    Gif = 3,
    WebP = 4,
};

enum class ImageDecodeStatus : int {
    Ok = 0,
    InvalidArgument = 1,
    UnsupportedFormat = 2,
    Malformed = 3,
    LimitExceeded = 4,
    OutOfMemory = 5,
};

struct ImageLimits {
    int maxSide = kImageMaxSide;
    std::int64_t maxPixels = kImageMaxPixels;
    std::int64_t maxTotalPixels = kImageMaxTotalPixels;
    std::size_t maxFrames = kImageMaxFrames;
};

// One animation frame as a full canvas of straight RGBA8, row-major, width * height * 4 bytes.
struct ImageFrame {
    std::vector<std::uint8_t> rgba;
    int delayMs = 0;
};

struct DecodedImage {
    int width = 0;
    int height = 0;
    int loopCount = kImageLoopNone;
    std::vector<ImageFrame> frames;
};

ImageFormat DetectImageFormat(const std::uint8_t* data, std::size_t size) noexcept;

// Decodes an in-memory image into out. Returns Ok or the first failing status and fills error
// (when non-null) with a short message. Never throws; out is left empty on failure.
ImageDecodeStatus DecodeImage(const std::uint8_t* data, std::size_t size, DecodedImage* out,
                              std::string* error = nullptr,
                              const ImageLimits* limits = nullptr) noexcept;

// Reads path and decodes it. Fails with LimitExceeded when the file exceeds kImageMaxFileBytes.
ImageDecodeStatus DecodeImageFile(const wchar_t* path, DecodedImage* out,
                                  std::string* error = nullptr,
                                  const ImageLimits* limits = nullptr) noexcept;

}  // namespace ck2net
