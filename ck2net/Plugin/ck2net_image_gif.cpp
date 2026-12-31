// GIF87a/GIF89a decoder: LZW frames composited onto the logical screen with the graphic
// control extension's disposal method, delay and transparency, so every returned frame is a
// full canvas ready to upload.
#include "ck2net_image_internal.h"

#include <algorithm>
#include <cstring>
#include <new>
#include <string>
#include <utility>
#include <vector>

namespace ck2net {
namespace image_internal {
namespace {

constexpr std::size_t kGifMaxPaletteEntries = 256;
constexpr std::size_t kGifMaxDictionary = 4096;
constexpr int kGifMaxCodeSize = 12;
constexpr int kGifMinCodeSize = 2;
constexpr int kGifMaxLzwMinCodeSize = 8;

std::uint16_t ReadU16(const std::uint8_t* data) {
    return static_cast<std::uint16_t>(data[0] | (static_cast<std::uint16_t>(data[1]) << 8));
}

// Reads the concatenated payload of a GIF sub-block chain, one byte at a time. A zero length
// byte ends the chain; running past the buffer before that marks the chain truncated.
class GifSubBlockReader {
public:
    GifSubBlockReader(const std::uint8_t* data, std::size_t size, std::size_t position)
        : data_(data), size_(size), pos_(position) {}

    bool NextByte(std::uint8_t* out) {
        if (ended_) return false;
        while (remaining_ == 0) {
            if (pos_ >= size_) {
                truncated_ = true;
                ended_ = true;
                return false;
            }
            remaining_ = data_[pos_++];
            if (remaining_ == 0) {
                ended_ = true;
                return false;
            }
        }
        if (pos_ >= size_) {
            truncated_ = true;
            ended_ = true;
            remaining_ = 0;
            return false;
        }
        *out = data_[pos_++];
        --remaining_;
        return true;
    }

    bool SkipToEnd() {
        std::uint8_t ignored = 0;
        while (!ended_ && NextByte(&ignored)) {
        }
        return !truncated_ && ended_;
    }

    std::size_t Position() const { return pos_; }
    bool Truncated() const { return truncated_; }

private:
    const std::uint8_t* data_;
    std::size_t size_;
    std::size_t pos_;
    std::size_t remaining_ = 0;
    bool ended_ = false;
    bool truncated_ = false;
};

class LzwCodeReader {
public:
    explicit LzwCodeReader(GifSubBlockReader* blocks) : blocks_(blocks) {}

    bool ReadCode(int codeSize, int* code) {
        if (codeSize <= 0 || codeSize > kGifMaxCodeSize) return false;
        while (bitCount_ < codeSize) {
            std::uint8_t byte = 0;
            if (!blocks_->NextByte(&byte)) return false;
            bits_ |= static_cast<std::uint32_t>(byte) << bitCount_;
            bitCount_ += 8;
        }
        *code = static_cast<int>(bits_ & ((1u << codeSize) - 1u));
        bits_ >>= codeSize;
        bitCount_ -= codeSize;
        return true;
    }

private:
    GifSubBlockReader* blocks_;
    std::uint32_t bits_ = 0;
    int bitCount_ = 0;
};

bool DecodeLzw(GifSubBlockReader* blocks, int minCodeSize, std::uint8_t* output,
               std::size_t outputCount) {
    if (minCodeSize < kGifMinCodeSize || minCodeSize > kGifMaxLzwMinCodeSize) return false;
    const int clearCode = 1 << minCodeSize;
    const int endCode = clearCode + 1;

    std::uint16_t prefix[kGifMaxDictionary] = {};
    std::uint8_t suffix[kGifMaxDictionary] = {};
    std::uint8_t stack[kGifMaxDictionary + 1] = {};

    LzwCodeReader reader(blocks);
    int codeSize = minCodeSize + 1;
    int nextCode = endCode + 1;
    int oldCode = -1;
    std::uint8_t firstChar = 0;
    std::size_t written = 0;

    for (;;) {
        int code = 0;
        if (!reader.ReadCode(codeSize, &code)) return false;
        if (code == clearCode) {
            codeSize = minCodeSize + 1;
            nextCode = endCode + 1;
            oldCode = -1;
            continue;
        }
        if (code == endCode) break;
        if (oldCode == -1) {
            if (code >= clearCode) return false;
            if (written < outputCount) output[written++] = static_cast<std::uint8_t>(code);
            oldCode = code;
            firstChar = static_cast<std::uint8_t>(code);
            if (written >= outputCount) break;
            continue;
        }

        const int inCode = code;
        int stackSize = 0;
        if (code == nextCode) {
            stack[stackSize++] = firstChar;
            code = oldCode;
        } else if (code > nextCode) {
            return false;
        }
        while (code >= clearCode) {
            if (code >= nextCode || stackSize >= kGifMaxDictionary) return false;
            stack[stackSize++] = suffix[code];
            code = prefix[code];
        }
        firstChar = static_cast<std::uint8_t>(code);
        if (stackSize >= kGifMaxDictionary) return false;
        stack[stackSize++] = firstChar;
        while (stackSize > 0) {
            if (written < outputCount) output[written++] = stack[--stackSize];
            else --stackSize;
        }
        if (nextCode < kGifMaxDictionary) {
            prefix[nextCode] = static_cast<std::uint16_t>(oldCode);
            suffix[nextCode] = firstChar;
            ++nextCode;
            if (nextCode == (1 << codeSize) && codeSize < kGifMaxCodeSize) ++codeSize;
        }
        oldCode = inCode;
        if (written >= outputCount) break;
    }
    if (written != outputCount) return false;
    return blocks->SkipToEnd();
}

bool SkipSubBlocks(const std::uint8_t* data, std::size_t size, std::size_t* position) {
    for (;;) {
        if (*position >= size) return false;
        const std::uint8_t length = data[(*position)++];
        if (length == 0) return true;
        if (*position + length > size) return false;
        *position += length;
    }
}

bool ReadPalette(const std::uint8_t* data, std::size_t size, std::size_t* position,
                 std::size_t entries, std::uint8_t palette[kGifMaxPaletteEntries][3]) {
    if (entries == 0 || entries > kGifMaxPaletteEntries) return false;
    if (*position + entries * 3u > size) return false;
    for (std::size_t index = 0; index < entries; ++index) {
        palette[index][0] = data[*position + index * 3u];
        palette[index][1] = data[*position + index * 3u + 1u];
        palette[index][2] = data[*position + index * 3u + 2u];
    }
    *position += entries * 3u;
    return true;
}

}  // namespace

ImageDecodeStatus DecodeGif(const std::uint8_t* data, std::size_t size,
                            const ImageLimits& limits, DecodedImage* out, std::string* error) {
    if (size < 13) {
        SetImageError(error, "truncated GIF header");
        return ImageDecodeStatus::Malformed;
    }
    if (std::memcmp(data, "GIF87a", 6) != 0 && std::memcmp(data, "GIF89a", 6) != 0) {
        SetImageError(error, "invalid GIF signature");
        return ImageDecodeStatus::Malformed;
    }

    const int screenWidth = ReadU16(data + 6);
    const int screenHeight = ReadU16(data + 8);
    if (screenWidth <= 0 || screenHeight <= 0) {
        SetImageError(error, "GIF dimensions are invalid");
        return ImageDecodeStatus::Malformed;
    }
    if (!ValidateImageDimensions(screenWidth, screenHeight, limits, error))
        return ImageDecodeStatus::LimitExceeded;

    const std::uint8_t screenPacked = data[10];
    std::uint8_t globalPalette[kGifMaxPaletteEntries][3] = {};
    std::size_t globalEntries = 0;
    std::size_t position = 13;
    if ((screenPacked & 0x80u) != 0) {
        globalEntries = static_cast<std::size_t>(1) << ((screenPacked & 0x07u) + 1u);
        if (!ReadPalette(data, size, &position, globalEntries, globalPalette)) {
            SetImageError(error, "truncated GIF color table");
            return ImageDecodeStatus::Malformed;
        }
    }

    const std::size_t canvasBytes =
        static_cast<std::size_t>(screenWidth) * static_cast<std::size_t>(screenHeight) * 4u;
    std::vector<std::uint8_t> canvas(canvasBytes, 0);
    std::vector<std::uint8_t> previousCanvas;

    bool hasControl = false;
    int disposal = 0;
    int delayCs = 0;
    bool transparent = false;
    int transparentIndex = 0;
    int loopCount = kImageLoopNone;

    while (position < size) {
        const std::uint8_t block = data[position++];
        if (block == 0x3B) break;
        if (block == 0x21) {
            if (position >= size) {
                SetImageError(error, "truncated GIF extension");
                return ImageDecodeStatus::Malformed;
            }
            const std::uint8_t label = data[position++];
            if (label == 0xF9) {
                if (position + 5 > size || data[position] != 4) {
                    SetImageError(error, "truncated GIF graphic control extension");
                    return ImageDecodeStatus::Malformed;
                }
                const std::uint8_t packed = data[position + 1];
                const int parsedDelay = ReadU16(data + position + 2);
                const int parsedIndex = data[position + 4];
                position += 5;
                if (position >= size || data[position++] != 0) {
                    SetImageError(error, "invalid GIF graphic control terminator");
                    return ImageDecodeStatus::Malformed;
                }
                disposal = (packed >> 2) & 0x07;
                if (disposal > 3) disposal = 0;
                delayCs = parsedDelay;
                transparent = (packed & 0x01u) != 0;
                transparentIndex = parsedIndex;
                hasControl = true;
            } else if (label == 0xFF) {
                const std::size_t blockStart = position;
                bool parsedLoop = false;
                if (position < size) {
                    const std::uint8_t firstLength = data[position];
                    if (firstLength == 11 && position + 1 + 11 <= size &&
                        (std::memcmp(data + position + 1, "NETSCAPE2.0", 11) == 0 ||
                         std::memcmp(data + position + 1, "ANIMEXTS1.0", 11) == 0)) {
                        std::size_t cursor = position + 1 + 11;
                        if (cursor >= size) {
                            SetImageError(error, "truncated GIF loop extension");
                            return ImageDecodeStatus::Malformed;
                        }
                        const std::uint8_t subLength = data[cursor++];
                        if (cursor + subLength > size) {
                            SetImageError(error, "truncated GIF loop extension");
                            return ImageDecodeStatus::Malformed;
                        }
                        if (subLength == 3 && data[cursor] == 1) {
                            loopCount = static_cast<int>(ReadU16(data + cursor + 1));
                            parsedLoop = true;
                        }
                        cursor += subLength;
                        while (cursor < size) {
                            const std::uint8_t tail = data[cursor++];
                            if (tail == 0) break;
                            if (cursor + tail > size) {
                                SetImageError(error, "truncated GIF loop extension");
                                return ImageDecodeStatus::Malformed;
                            }
                            cursor += tail;
                        }
                        position = cursor;
                    }
                }
                if (!parsedLoop) position = blockStart;
                if (!parsedLoop && !SkipSubBlocks(data, size, &position)) {
                    SetImageError(error, "truncated GIF extension");
                    return ImageDecodeStatus::Malformed;
                }
            } else {
                if (!SkipSubBlocks(data, size, &position)) {
                    SetImageError(error, "truncated GIF extension");
                    return ImageDecodeStatus::Malformed;
                }
            }
            continue;
        }
        if (block == 0x2C) {
            if (position + 9 > size) {
                SetImageError(error, "truncated GIF image descriptor");
                return ImageDecodeStatus::Malformed;
            }
            const int left = ReadU16(data + position);
            const int top = ReadU16(data + position + 2);
            const int frameWidth = ReadU16(data + position + 4);
            const int frameHeight = ReadU16(data + position + 6);
            const std::uint8_t imagePacked = data[position + 8];
            position += 9;
            if (frameWidth <= 0 || frameHeight <= 0) {
                SetImageError(error, "GIF frame dimensions are invalid");
                return ImageDecodeStatus::Malformed;
            }
            if (!ValidateImageDimensions(frameWidth, frameHeight, limits, error))
                return ImageDecodeStatus::LimitExceeded;
            // Frames that reach past the logical screen are clipped like a browser's
            // compositor; the origin is never negative, so only the right and bottom trim.
            const int drawWidth =
                left >= screenWidth ? 0 : std::min(frameWidth, screenWidth - left);
            const int drawHeight =
                top >= screenHeight ? 0 : std::min(frameHeight, screenHeight - top);

            const std::uint8_t (*palette)[3] = globalPalette;
            std::size_t paletteEntries = globalEntries;
            std::uint8_t localPalette[kGifMaxPaletteEntries][3] = {};
            if ((imagePacked & 0x80u) != 0) {
                const std::size_t entries = static_cast<std::size_t>(1)
                                            << ((imagePacked & 0x07u) + 1u);
                if (!ReadPalette(data, size, &position, entries, localPalette)) {
                    SetImageError(error, "truncated GIF local color table");
                    return ImageDecodeStatus::Malformed;
                }
                palette = localPalette;
                paletteEntries = entries;
            }
            if (paletteEntries == 0) {
                SetImageError(error, "GIF frame has no color table");
                return ImageDecodeStatus::Malformed;
            }
            if (position >= size) {
                SetImageError(error, "truncated GIF image data");
                return ImageDecodeStatus::Malformed;
            }
            const int minCodeSize = data[position++];
            if (!ValidateNextImageFrame(screenWidth, screenHeight, limits, out->frames.size(),
                                        error))
                return ImageDecodeStatus::LimitExceeded;

            const std::size_t framePixels =
                static_cast<std::size_t>(frameWidth) * static_cast<std::size_t>(frameHeight);
            std::vector<std::uint8_t> indices(framePixels, 0);
            GifSubBlockReader reader(data, size, position);
            if (!DecodeLzw(&reader, minCodeSize, indices.data(), framePixels)) {
                SetImageError(error, "invalid or truncated GIF image data");
                return ImageDecodeStatus::Malformed;
            }
            position = reader.Position();
            if (position > size) {
                SetImageError(error, "truncated GIF image data");
                return ImageDecodeStatus::Malformed;
            }

            const bool restorePrevious = hasControl ? disposal == 3 : false;
            if (restorePrevious) previousCanvas = canvas;

            for (int y = 0; y < drawHeight; ++y) {
                const std::size_t sourceRow =
                    static_cast<std::size_t>(y) * static_cast<std::size_t>(frameWidth);
                const std::size_t destRow =
                    (static_cast<std::size_t>(top + y) * static_cast<std::size_t>(screenWidth) +
                     static_cast<std::size_t>(left)) *
                    4u;
                for (int x = 0; x < drawWidth; ++x) {
                    const std::uint8_t index = indices[sourceRow + static_cast<std::size_t>(x)];
                    if (transparent && index == transparentIndex) continue;
                    // Out-of-range palette indexes render as transparent, matching browsers.
                    if (index >= paletteEntries) continue;
                    std::uint8_t* pixel = &canvas[destRow + static_cast<std::size_t>(x) * 4u];
                    pixel[0] = palette[index][0];
                    pixel[1] = palette[index][1];
                    pixel[2] = palette[index][2];
                    pixel[3] = 255;
                }
            }

            ImageFrame decoded;
            decoded.rgba = canvas;
            decoded.delayMs = delayCs * 10;
            out->frames.push_back(std::move(decoded));

            const int frameDisposal = hasControl ? disposal : 0;
            if (frameDisposal == 2 && drawWidth > 0 && drawHeight > 0) {
                for (int y = 0; y < drawHeight; ++y) {
                    const std::size_t row =
                        (static_cast<std::size_t>(top + y) *
                             static_cast<std::size_t>(screenWidth) +
                         static_cast<std::size_t>(left)) *
                        4u;
                    std::memset(&canvas[row], 0, static_cast<std::size_t>(drawWidth) * 4u);
                }
            } else if (frameDisposal == 3) {
                canvas = std::move(previousCanvas);
                previousCanvas.clear();
            }

            hasControl = false;
            disposal = 0;
            delayCs = 0;
            transparent = false;
            transparentIndex = 0;
            continue;
        }
        SetImageError(error, "unexpected GIF block");
        return ImageDecodeStatus::Malformed;
    }

    if (out->frames.empty()) {
        SetImageError(error, "GIF has no frames");
        return ImageDecodeStatus::Malformed;
    }

    out->width = screenWidth;
    out->height = screenHeight;
    out->loopCount = loopCount;
    return ImageDecodeStatus::Ok;
}

}  // namespace image_internal
}  // namespace ck2net
