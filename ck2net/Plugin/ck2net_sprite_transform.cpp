// CK2NET sprite pipeline image stages: the transform slot and horizontal strip assembly.
// Engine-free (no game objects, no D3D): the worker runs them off the game thread and the
// plugin test links this translation unit directly.
#include "ck2net_sprite.h"

#include <cstdio>
#include <cstring>
#include <limits>

namespace ck2net {

namespace {

void SetError(std::string* error, const char* text) {
    if (error != nullptr) *error = text != nullptr ? text : "";
}

void SetErrorFmt(std::string* error, const char* format, int value) {
    if (error == nullptr) return;
    char text[128];
    std::snprintf(text, sizeof(text), format, value);
    *error = text;
}

}  // namespace

bool ApplySpriteTransform(DecodedImage* image, const SpriteOptions& options, std::string* error) {
    if (image == nullptr) {
        SetError(error, "the decoded image is null");
        return false;
    }
    if (options.transformKind != 0) {
        SetErrorFmt(error, "transformKind %d is not carried in this build", options.transformKind);
        return false;
    }
    return true;
}

bool BuildSpriteStrip(const DecodedImage& image, const SpriteOptions& options, SpriteStrip* out,
                      std::string* error) {
    if (out == nullptr) {
        SetError(error, "the strip output is null");
        return false;
    }
    *out = SpriteStrip{};
    const int frameWidth = image.width;
    const int frameHeight = image.height;
    const std::size_t frameCount = image.frames.size();
    if (frameWidth <= 0 || frameHeight <= 0 || frameCount == 0) {
        SetError(error, "the decoded image is empty");
        return false;
    }
    const std::size_t frameBytes = static_cast<std::size_t>(frameWidth) *
                                   static_cast<std::size_t>(frameHeight) * 4u;
    for (const ImageFrame& frame : image.frames) {
        if (frame.rgba.size() != frameBytes) {
            SetError(error, "a decoded frame does not match the image canvas size");
            return false;
        }
    }
    const unsigned long long stripWidth =
        static_cast<unsigned long long>(frameWidth) * static_cast<unsigned long long>(frameCount);
    const unsigned long long stripPixels = stripWidth * static_cast<unsigned long long>(frameHeight);
    if (stripWidth > static_cast<unsigned long long>(std::numeric_limits<int>::max()) ||
        stripPixels > std::numeric_limits<std::size_t>::max() / 4u) {
        SetError(error, "the strip dimensions overflow");
        return false;
    }
    out->frameWidth = frameWidth;
    out->frameHeight = frameHeight;
    out->frameCount = static_cast<int>(frameCount);
    out->width = static_cast<int>(stripWidth);
    out->height = frameHeight;
    out->rgba.assign(static_cast<std::size_t>(stripPixels) * 4u, 0);

    const std::size_t rowBytes = static_cast<std::size_t>(frameWidth) * 4u;
    const std::size_t stripRowBytes = static_cast<std::size_t>(stripWidth) * 4u;
    for (std::size_t index = 0; index < frameCount; ++index) {
        const std::vector<std::uint8_t>& source = image.frames[index].rgba;
        for (int y = 0; y < frameHeight; ++y) {
            std::uint8_t* destination = out->rgba.data() +
                                        static_cast<std::size_t>(y) * stripRowBytes +
                                        index * rowBytes;
            std::memcpy(destination, source.data() + static_cast<std::size_t>(y) * rowBytes,
                        rowBytes);
        }
    }
    if (frameCount == 1) return true;

    out->delays.resize(frameCount);
    for (std::size_t index = 0; index < frameCount; ++index) {
        int delayMs = image.frames[index].delayMs;
        if (delayMs <= 0) delayMs = 100;        // the GIF/WebP zero-delay convention
        else if (delayMs < 10) delayMs = 10;
        out->delays[index] = static_cast<float>(delayMs) / 1000.0f;
    }

    if ((options.flags & kSpriteFlagLoopCount) != 0 && options.loopCount < 0) {
        SetError(error, "the loop count is negative with the loop flag set");
        return false;
    }
    const int effective = (options.flags & kSpriteFlagLoopCount) != 0 ? options.loopCount
                                                                       : image.loopCount;
    if (effective < kImageLoopNone) {
        SetErrorFmt(error, "the loop count %d is invalid", effective);
        return false;
    }
    if (effective == kImageLoopNone) {
        out->totalPlays = 1;  // play once, then hold the last frame
        out->looping = false;
    } else if (effective == kImageLoopInfinite) {
        out->totalPlays = 0;  // forever
        out->looping = true;
    } else {
        const std::int64_t plays = static_cast<std::int64_t>(effective) + 1;
        if (plays > static_cast<std::int64_t>(std::numeric_limits<std::uint32_t>::max())) {
            SetError(error, "the loop count is too large");
            return false;
        }
        out->totalPlays = static_cast<std::uint32_t>(plays);
        out->looping = false;
    }
    return true;
}

}  // namespace ck2net
