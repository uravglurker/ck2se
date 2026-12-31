// Shared helpers and format decoders behind ck2net_image.h. Internal to the plugin and its
// game-free test harness; the public entry point catches every exception.
#pragma once

#include "ck2net_image.h"

namespace ck2net::image_internal {

void SetImageError(std::string* error, const char* text);

bool ValidateImageDimensions(int width, int height, const ImageLimits& limits,
                             std::string* error);

// True when one more frame of width x height fits the frame count and total pixel budget.
bool ValidateNextImageFrame(int width, int height, const ImageLimits& limits,
                            std::size_t existingFrames, std::string* error);

ImageDecodeStatus DecodePngJpeg(const std::uint8_t* data, std::size_t size,
                                const ImageLimits& limits, DecodedImage* out, std::string* error);
ImageDecodeStatus DecodeGif(const std::uint8_t* data, std::size_t size,
                            const ImageLimits& limits, DecodedImage* out, std::string* error);
ImageDecodeStatus DecodeWebP(const std::uint8_t* data, std::size_t size,
                             const ImageLimits& limits, DecodedImage* out, std::string* error);

}  // namespace ck2net::image_internal
