using System;
using System.Collections.Generic;
using System.IO;
using System.IO.Compression;

namespace Ck2Net.Host
{
    /// <summary>Managed DDS/TGA/BMP decoders and RGBA PNG encoder for the gfx asset route.</summary>
    internal static class ImageCodec
    {
        internal const int MaxSide = 8192;
        internal const long MaxPixels = 64_000_000L;

        internal static bool IsConvertibleExtension(string extension) =>
            extension.Equals(".dds", StringComparison.OrdinalIgnoreCase) ||
            extension.Equals(".tga", StringComparison.OrdinalIgnoreCase) ||
            extension.Equals(".bmp", StringComparison.OrdinalIgnoreCase);

        internal static bool TryConvertToPng(byte[] source, string extension, out byte[] png,
            out string error)
        {
            png = Array.Empty<byte>();
            try
            {
                int width;
                int height;
                byte[] rgba;
                if (extension.Equals(".dds", StringComparison.OrdinalIgnoreCase))
                {
                    if (!TryDecodeDds(source, out width, out height, out rgba, out error))
                        return false;
                }
                else if (extension.Equals(".tga", StringComparison.OrdinalIgnoreCase))
                {
                    if (!TryDecodeTga(source, out width, out height, out rgba, out error))
                        return false;
                }
                else if (extension.Equals(".bmp", StringComparison.OrdinalIgnoreCase))
                {
                    if (!TryDecodeBmp(source, out width, out height, out rgba, out error))
                        return false;
                }
                else
                {
                    error = "unsupported image extension";
                    return false;
                }
                png = EncodePng(rgba, width, height);
                return true;
            }
            catch (Exception)
            {
                error = "invalid image data";
                return false;
            }
        }

        private static bool TryValidateDimensions(long width, long height, out string error)
        {
            error = string.Empty;
            if (width <= 0 || height <= 0)
            {
                error = "image dimensions are zero";
                return false;
            }
            if (width > MaxSide || height > MaxSide)
            {
                error = "image dimensions exceed the " + MaxSide + " pixel side limit";
                return false;
            }
            if (width * height > MaxPixels)
            {
                error = "decoded image exceeds the 64 megapixel limit";
                return false;
            }
            return true;
        }

        private static uint ReadU32(byte[] source, int offset) =>
            (uint)(source[offset] | (source[offset + 1] << 8) | (source[offset + 2] << 16) |
                   (source[offset + 3] << 24));

        private static int ReadI32(byte[] source, int offset) =>
            (int)ReadU32(source, offset);

        private static ushort ReadU16(byte[] source, int offset) =>
            (ushort)(source[offset] | (source[offset + 1] << 8));

        // ---- DDS ----

        private enum DdsMode
        {
            Bc1,
            Bc2,
            Bc3,
            Masked,
            Rgba8,
            Bgra8,
            Bgrx8,
            Rgb565,
            Rgb5A1,
        }

        private static bool TryDecodeDds(byte[] source, out int width, out int height,
            out byte[] rgba, out string error)
        {
            width = 0;
            height = 0;
            rgba = Array.Empty<byte>();
            error = string.Empty;
            if (source.Length < 128 || ReadU32(source, 0) != 0x20534444u)
            {
                error = "invalid DDS header";
                return false;
            }
            if (ReadU32(source, 4) != 124)
            {
                error = "invalid DDS header size";
                return false;
            }
            uint flags = ReadU32(source, 8);
            uint rawHeight = ReadU32(source, 12);
            uint rawWidth = ReadU32(source, 16);
            uint pitch = ReadU32(source, 20);
            if (rawWidth > int.MaxValue || rawHeight > int.MaxValue ||
                !TryValidateDimensions(rawWidth, rawHeight, out error))
                return false;
            width = (int)rawWidth;
            height = (int)rawHeight;
            uint fourCc = ReadU32(source, 84);
            uint rgbBitCount = ReadU32(source, 88);
            uint redMask = ReadU32(source, 92);
            uint greenMask = ReadU32(source, 96);
            uint blueMask = ReadU32(source, 100);
            uint alphaMask = ReadU32(source, 104);
            DdsMode mode;
            int dataOffset = 128;
            uint dxgiFormat = 0;
            if ((fourCc == 0x30315844u)) // "DX10"
            {
                if (source.Length < 148)
                {
                    error = "truncated DDS DX10 header";
                    return false;
                }
                dxgiFormat = ReadU32(source, 128);
                uint resourceDimension = ReadU32(source, 132);
                uint miscFlag = ReadU32(source, 136);
                uint arraySize = ReadU32(source, 140);
                if (resourceDimension != 3 || arraySize != 1 || (miscFlag & 0x4u) != 0)
                {
                    error = "unsupported DDS resource layout";
                    return false;
                }
                dataOffset = 148;
                switch (dxgiFormat)
                {
                    case 71:
                    case 72: mode = DdsMode.Bc1; break;
                    case 74:
                    case 75: mode = DdsMode.Bc2; break;
                    case 77:
                    case 78: mode = DdsMode.Bc3; break;
                    case 28:
                    case 29: mode = DdsMode.Rgba8; break;
                    case 87:
                    case 90: mode = DdsMode.Bgra8; break;
                    case 88:
                    case 93: mode = DdsMode.Bgrx8; break;
                    case 85: mode = DdsMode.Rgb565; break;
                    case 86: mode = DdsMode.Rgb5A1; break;
                    default:
                        error = "unsupported DDS DXGI format";
                        return false;
                }
            }
            else if (fourCc == 0x31545844u) // DXT1
            {
                mode = DdsMode.Bc1;
            }
            else if (fourCc == 0x33545844u) // DXT3
            {
                mode = DdsMode.Bc2;
            }
            else if (fourCc == 0x35545844u) // DXT5
            {
                mode = DdsMode.Bc3;
            }
            else if (fourCc == 0)
            {
                if (rgbBitCount != 8 && rgbBitCount != 16 && rgbBitCount != 24 &&
                    rgbBitCount != 32)
                {
                    error = "unsupported DDS uncompressed pixel size";
                    return false;
                }
                if (redMask == 0 || greenMask == 0 || blueMask == 0)
                {
                    error = "unsupported DDS pixel masks";
                    return false;
                }
                mode = DdsMode.Masked;
            }
            else
            {
                error = "unsupported DDS compression";
                return false;
            }

            if (mode == DdsMode.Bc1 || mode == DdsMode.Bc2 || mode == DdsMode.Bc3)
            {
                int blocksX = (width + 3) / 4;
                int blocksY = (height + 3) / 4;
                int blockBytes = mode == DdsMode.Bc1 ? 8 : 16;
                long needed = (long)blocksX * blocksY * blockBytes;
                if (dataOffset > source.Length || needed > source.Length - dataOffset)
                {
                    error = "truncated DDS pixel data";
                    return false;
                }
                rgba = new byte[width * height * 4];
                int offset = dataOffset;
                for (int blockY = 0; blockY < blocksY; blockY++)
                {
                    for (int blockX = 0; blockX < blocksX; blockX++)
                    {
                        DecodeDdsBlock(source, offset, mode, rgba, width, height, blockX * 4,
                            blockY * 4);
                        offset += blockBytes;
                    }
                }
                return true;
            }

            int pixelBytes = mode == DdsMode.Rgba8 || mode == DdsMode.Bgra8 ||
                mode == DdsMode.Bgrx8
                ? 4
                : mode == DdsMode.Rgb565 || mode == DdsMode.Rgb5A1
                    ? 2
                    : (int)((rgbBitCount + 7) / 8);
            int rowBytes = width * pixelBytes;
            long strideLong = rowBytes;
            if (mode == DdsMode.Masked && (flags & 0x8u) != 0 && pitch >= (uint)rowBytes)
                strideLong = pitch;
            if (strideLong <= 0 || dataOffset > source.Length ||
                strideLong * height > source.Length - dataOffset)
            {
                error = "truncated DDS pixel data";
                return false;
            }
            rgba = new byte[width * height * 4];
            int stride = (int)strideLong;
            for (int y = 0; y < height; y++)
            {
                int rowOffset = dataOffset + y * stride;
                int dstRow = y * width * 4;
                for (int x = 0; x < width; x++)
                {
                    int dst = dstRow + x * 4;
                    int pixelOffset = rowOffset + x * pixelBytes;
                    if (mode == DdsMode.Rgba8)
                    {
                        rgba[dst] = source[pixelOffset];
                        rgba[dst + 1] = source[pixelOffset + 1];
                        rgba[dst + 2] = source[pixelOffset + 2];
                        rgba[dst + 3] = source[pixelOffset + 3];
                    }
                    else if (mode == DdsMode.Bgra8)
                    {
                        rgba[dst] = source[pixelOffset + 2];
                        rgba[dst + 1] = source[pixelOffset + 1];
                        rgba[dst + 2] = source[pixelOffset];
                        rgba[dst + 3] = source[pixelOffset + 3];
                    }
                    else if (mode == DdsMode.Bgrx8)
                    {
                        rgba[dst] = source[pixelOffset + 2];
                        rgba[dst + 1] = source[pixelOffset + 1];
                        rgba[dst + 2] = source[pixelOffset];
                        rgba[dst + 3] = 255;
                    }
                    else if (mode == DdsMode.Rgb565)
                    {
                        uint value = ReadU16(source, pixelOffset);
                        Decode565((ushort)value, out byte r, out byte g, out byte b);
                        rgba[dst] = r;
                        rgba[dst + 1] = g;
                        rgba[dst + 2] = b;
                        rgba[dst + 3] = 255;
                    }
                    else if (mode == DdsMode.Rgb5A1)
                    {
                        uint value = ReadU16(source, pixelOffset);
                        ExpandBits(value, 0x7C00, out byte r);
                        ExpandBits(value, 0x03E0, out byte g);
                        ExpandBits(value, 0x001F, out byte b);
                        rgba[dst] = r;
                        rgba[dst + 1] = g;
                        rgba[dst + 2] = b;
                        rgba[dst + 3] = (value & 0x8000u) != 0 ? (byte)255 : (byte)0;
                    }
                    else
                    {
                        uint value = 0;
                        for (int index = 0; index < pixelBytes; index++)
                            value |= (uint)source[pixelOffset + index] << (index * 8);
                        rgba[dst] = ExtractMasked(value, redMask, 0);
                        rgba[dst + 1] = ExtractMasked(value, greenMask, 0);
                        rgba[dst + 2] = ExtractMasked(value, blueMask, 0);
                        rgba[dst + 3] = alphaMask == 0
                            ? (byte)255
                            : ExtractMasked(value, alphaMask, 0);
                    }
                }
            }
            return true;
        }

        private static void DecodeDdsBlock(byte[] source, int offset, DdsMode mode, byte[] rgba,
            int width, int height, int originX, int originY)
        {
            int colorOffset = mode == DdsMode.Bc1 ? offset : offset + 8;
            int colorCount = mode == DdsMode.Bc1 && ReadU16(source, offset) <= ReadU16(source, offset + 2)
                ? 3
                : 4;
            Span<uint> colors = stackalloc uint[4];
            DecodeColorBlock(source, colorOffset, colorCount, colors);
            uint indices = ReadU32(source, colorOffset + 4);
            for (int py = 0; py < 4; py++)
            {
                int y = originY + py;
                for (int px = 0; px < 4; px++)
                {
                    int x = originX + px;
                    int pixelIndex = py * 4 + px;
                    int colorIndex = (int)((indices >> (pixelIndex * 2)) & 3u);
                    byte a = 255;
                    if (mode == DdsMode.Bc1)
                    {
                        if (colorCount == 3 && colorIndex == 3)
                            a = 0;
                    }
                    else if (mode == DdsMode.Bc2)
                    {
                        int nibble = (source[offset + pixelIndex / 2] >>
                                      ((pixelIndex % 2) * 4)) & 0xF;
                        a = (byte)(nibble * 17);
                    }
                    else
                    {
                        a = DecodeDdsAlpha(source, offset, pixelIndex);
                    }
                    if (x >= 0 && x < width && y >= 0 && y < height)
                    {
                        int dst = (y * width + x) * 4;
                        uint color = colors[colorIndex];
                        rgba[dst] = (byte)(color & 0xFF);
                        rgba[dst + 1] = (byte)((color >> 8) & 0xFF);
                        rgba[dst + 2] = (byte)((color >> 16) & 0xFF);
                        rgba[dst + 3] = a;
                    }
                }
            }
        }

        private static void DecodeColorBlock(byte[] source, int offset, int colorCount,
            Span<uint> colors)
        {
            Decode565(ReadU16(source, offset), out byte r0, out byte g0, out byte b0);
            Decode565(ReadU16(source, offset + 2), out byte r1, out byte g1, out byte b1);
            colors[0] = (uint)(r0 | (g0 << 8) | (b0 << 16));
            colors[1] = (uint)(r1 | (g1 << 8) | (b1 << 16));
            if (colorCount == 3)
            {
                colors[2] = (uint)(((2 * r0 + r1) / 3) | (((2 * g0 + g1) / 3) << 8) |
                                   (((2 * b0 + b1) / 3) << 16));
                colors[3] = 0;
            }
            else
            {
                colors[2] = (uint)(((2 * r0 + r1) / 3) | (((2 * g0 + g1) / 3) << 8) |
                                   (((2 * b0 + b1) / 3) << 16));
                colors[3] = (uint)(((r0 + 2 * r1) / 3) | (((g0 + 2 * g1) / 3) << 8) |
                                   (((b0 + 2 * b1) / 3) << 16));
            }
        }

        private static byte DecodeDdsAlpha(byte[] source, int offset, int pixelIndex)
        {
            int a0 = source[offset];
            int a1 = source[offset + 1];
            ulong bits = 0;
            for (int index = 0; index < 6; index++)
                bits |= (ulong)source[offset + 2 + index] << (index * 8);
            int indexValue = (int)((bits >> (pixelIndex * 3)) & 7UL);
            if (indexValue == 0)
                return (byte)a0;
            if (indexValue == 1)
                return (byte)a1;
            if (a0 > a1)
            {
                return (byte)(((8 - indexValue) * a0 + (indexValue - 1) * a1) / 7);
            }
            if (indexValue == 6)
                return 0;
            if (indexValue == 7)
                return 255;
            return (byte)(((6 - indexValue) * a0 + (indexValue - 1) * a1) / 5);
        }

        private static void Decode565(ushort value, out byte r, out byte g, out byte b)
        {
            int rv = (value >> 11) & 0x1F;
            int gv = (value >> 5) & 0x3F;
            int bv = value & 0x1F;
            r = (byte)((rv << 3) | (rv >> 2));
            g = (byte)((gv << 2) | (gv >> 4));
            b = (byte)((bv << 3) | (bv >> 2));
        }

        private static void ExpandBits(uint value, uint mask, out byte channel)
        {
            channel = ExtractMasked(value, mask, 0);
        }

        private static byte ExtractMasked(uint value, uint mask, int fallback)
        {
            if (mask == 0)
                return (byte)fallback;
            int shift = 0;
            while (((mask >> shift) & 1u) == 0)
                shift++;
            uint field = (mask >> shift);
            uint component = (value & mask) >> shift;
            if (field == 0)
                return (byte)fallback;
            return (byte)((component * 255UL + field / 2) / field);
        }

        // ---- TGA ----

        private static bool TryDecodeTga(byte[] source, out int width, out int height,
            out byte[] rgba, out string error)
        {
            width = 0;
            height = 0;
            rgba = Array.Empty<byte>();
            error = string.Empty;
            if (source.Length < 18)
            {
                error = "invalid TGA header";
                return false;
            }
            int idLength = source[0];
            int colorMapType = source[1];
            int imageType = source[2];
            if (colorMapType != 0 || (imageType != 2 && imageType != 10))
            {
                error = "unsupported TGA image type";
                return false;
            }
            width = ReadU16(source, 12);
            height = ReadU16(source, 14);
            int pixelDepth = source[16];
            int descriptor = source[17];
            if (pixelDepth != 24 && pixelDepth != 32)
            {
                error = "unsupported TGA pixel depth";
                return false;
            }
            if (width <= 0 || height <= 0)
            {
                error = "TGA dimensions are zero";
                return false;
            }
            if (!TryValidateDimensions(width, height, out error))
                return false;
            int bytesPerPixel = pixelDepth / 8;
            int pixelCount = width * height;
            int offset = 18 + idLength;
            if (offset > source.Length)
            {
                error = "truncated TGA pixel data";
                return false;
            }
            if (imageType == 2)
            {
                long payload = (long)pixelCount * bytesPerPixel;
                if (payload > source.Length - offset)
                {
                    error = "truncated TGA pixel data";
                    return false;
                }
            }
            else if (!ValidateTgaRle(source, offset, pixelCount, bytesPerPixel, out error))
            {
                return false;
            }
            bool topOrigin = (descriptor & 0x20) != 0;
            bool rightOrigin = (descriptor & 0x10) != 0;
            rgba = new byte[pixelCount * 4];
            int pixelIndex = 0;
            if (imageType == 2)
            {
                for (; pixelIndex < pixelCount; pixelIndex++)
                {
                    WriteTgaPixel(source, offset + pixelIndex * bytesPerPixel, bytesPerPixel,
                        rgba, width, height, pixelIndex, topOrigin, rightOrigin);
                }
                return true;
            }

            while (pixelIndex < pixelCount)
            {
                if (offset >= source.Length)
                {
                    error = "truncated TGA RLE data";
                    return false;
                }
                int packet = source[offset++];
                int count = (packet & 0x7F) + 1;
                if (pixelIndex + count > pixelCount)
                {
                    error = "invalid TGA RLE packet";
                    return false;
                }
                if ((packet & 0x80) != 0)
                {
                    if (offset + bytesPerPixel > source.Length)
                    {
                        error = "truncated TGA RLE data";
                        return false;
                    }
                    int runOffset = offset;
                    offset += bytesPerPixel;
                    for (int repeat = 0; repeat < count; repeat++)
                    {
                        WriteTgaPixel(source, runOffset, bytesPerPixel, rgba, width, height,
                            pixelIndex++, topOrigin, rightOrigin);
                    }
                }
                else
                {
                    for (int repeat = 0; repeat < count; repeat++)
                    {
                        if (offset + bytesPerPixel > source.Length)
                        {
                            error = "truncated TGA RLE data";
                            return false;
                        }
                        WriteTgaPixel(source, offset, bytesPerPixel, rgba, width, height,
                            pixelIndex++, topOrigin, rightOrigin);
                        offset += bytesPerPixel;
                    }
                }
            }
            return true;
        }

        private static bool ValidateTgaRle(byte[] source, int offset, int pixelCount,
            int bytesPerPixel, out string error)
        {
            error = string.Empty;
            int cursor = offset;
            int pixels = 0;
            while (pixels < pixelCount)
            {
                if (cursor >= source.Length)
                {
                    error = "truncated TGA RLE data";
                    return false;
                }
                int packet = source[cursor++];
                int count = (packet & 0x7F) + 1;
                if (pixels + count > pixelCount)
                {
                    error = "invalid TGA RLE packet";
                    return false;
                }
                if ((packet & 0x80) != 0)
                {
                    if (source.Length - cursor < bytesPerPixel)
                    {
                        error = "truncated TGA RLE data";
                        return false;
                    }
                    cursor += bytesPerPixel;
                }
                else
                {
                    long bytes = (long)count * bytesPerPixel;
                    if (bytes > source.Length - cursor)
                    {
                        error = "truncated TGA RLE data";
                        return false;
                    }
                    cursor += (int)bytes;
                }
                pixels += count;
            }
            return true;
        }

        private static void WriteTgaPixel(byte[] source, int offset, int bytesPerPixel,
            byte[] rgba, int width, int height, int pixelIndex, bool topOrigin, bool rightOrigin)
        {
            int row = pixelIndex / width;
            int column = pixelIndex % width;
            int destinationRow = topOrigin ? row : height - 1 - row;
            int destinationColumn = rightOrigin ? width - 1 - column : column;
            int dst = (destinationRow * width + destinationColumn) * 4;
            rgba[dst] = source[offset + 2];
            rgba[dst + 1] = source[offset + 1];
            rgba[dst + 2] = source[offset];
            rgba[dst + 3] = bytesPerPixel == 4 ? source[offset + 3] : (byte)255;
        }

        // ---- BMP ----

        private static bool TryDecodeBmp(byte[] source, out int width, out int height,
            out byte[] rgba, out string error)
        {
            width = 0;
            height = 0;
            rgba = Array.Empty<byte>();
            error = string.Empty;
            if (source.Length < 54 || source[0] != 'B' || source[1] != 'M')
            {
                error = "invalid BMP header";
                return false;
            }
            uint dataOffsetValue = ReadU32(source, 10);
            uint dibSize = ReadU32(source, 14);
            if (dibSize < 40 || dibSize > (uint)(source.Length - 14))
            {
                error = "invalid BMP info header";
                return false;
            }
            long dibEnd = 14L + dibSize;
            if ((long)dataOffsetValue < dibEnd || dataOffsetValue > (uint)source.Length)
            {
                error = "invalid BMP pixel offset";
                return false;
            }
            int dataOffset = (int)dataOffsetValue;
            width = ReadI32(source, 18);
            int rawHeight = ReadI32(source, 22);
            int planes = ReadU16(source, 26);
            int bitCount = ReadU16(source, 28);
            uint compression = ReadU32(source, 30);
            if (width <= 0 || rawHeight == 0 || rawHeight == int.MinValue || planes != 1 ||
                (bitCount != 8 && bitCount != 16 && bitCount != 24 && bitCount != 32) ||
                (compression != 0 && compression != 3) ||
                (compression == 3 && bitCount != 16 && bitCount != 32))
            {
                error = "unsupported BMP pixel format";
                return false;
            }
            bool topDown = rawHeight < 0;
            height = topDown ? -rawHeight : rawHeight;
            if (!TryValidateDimensions(width, height, out error))
                return false;
            int pixelBytes = bitCount / 8;
            long strideLong = ((long)width * bitCount + 31) / 32 * 4;
            if (strideLong <= 0 || strideLong > int.MaxValue ||
                strideLong * height > source.Length - dataOffset)
            {
                error = "truncated BMP pixel data";
                return false;
            }
            int stride = (int)strideLong;
            uint redMask = 0;
            uint greenMask = 0;
            uint blueMask = 0;
            uint alphaMask = 0;
            bool bitFields = compression == 3;
            if (bitFields)
            {
                const int maskOffset = 14 + 40;
                if (source.Length < maskOffset + 12)
                {
                    error = "truncated BMP masks";
                    return false;
                }
                redMask = ReadU32(source, maskOffset);
                greenMask = ReadU32(source, maskOffset + 4);
                blueMask = ReadU32(source, maskOffset + 8);
                if (dibSize >= 56)
                {
                    if (source.Length < maskOffset + 16)
                    {
                        error = "truncated BMP masks";
                        return false;
                    }
                    alphaMask = ReadU32(source, maskOffset + 12);
                }
                uint limit = bitCount == 32 ? 0xFFFFFFFFu : 0xFFFFu;
                uint combined = redMask | greenMask | blueMask | alphaMask;
                if (redMask == 0 || greenMask == 0 || blueMask == 0 ||
                    (combined & ~limit) != 0 || (redMask & greenMask) != 0 ||
                    (redMask & blueMask) != 0 || (greenMask & blueMask) != 0 ||
                    (alphaMask & (redMask | greenMask | blueMask)) != 0)
                {
                    error = "unsupported BMP bitfield masks";
                    return false;
                }
            }
            else if (bitCount == 16)
            {
                redMask = 0x7C00;
                greenMask = 0x03E0;
                blueMask = 0x001F;
            }

            byte[] palette = Array.Empty<byte>();
            if (bitCount == 8)
            {
                uint usedColors = ReadU32(source, 14 + 32);
                int paletteEntries = usedColors != 0 && usedColors < 256 ? (int)usedColors : 256;
                long paletteOffset = 14L + dibSize;
                long paletteBytes = (long)paletteEntries * 4;
                if (paletteOffset + paletteBytes > dataOffset ||
                    paletteOffset + paletteBytes > source.Length)
                {
                    error = "invalid BMP palette";
                    return false;
                }
                int paletteStart = (int)paletteOffset;
                palette = new byte[paletteEntries * 3];
                for (int index = 0; index < paletteEntries; index++)
                {
                    palette[index * 3] = source[paletteStart + index * 4 + 2];
                    palette[index * 3 + 1] = source[paletteStart + index * 4 + 1];
                    palette[index * 3 + 2] = source[paletteStart + index * 4];
                }
            }

            rgba = new byte[width * height * 4];
            bool anyAlpha = false;
            for (int row = 0; row < height; row++)
            {
                int destinationRow = topDown ? row : height - 1 - row;
                int rowOffset = dataOffset + row * stride;
                for (int x = 0; x < width; x++)
                {
                    int dst = (destinationRow * width + x) * 4;
                    int pixelOffset = rowOffset + x * pixelBytes;
                    if (bitCount == 8)
                    {
                        int paletteIndex = source[pixelOffset];
                        if (paletteIndex * 3 + 2 >= palette.Length)
                        {
                            error = "BMP palette index out of range";
                            return false;
                        }
                        rgba[dst] = palette[paletteIndex * 3];
                        rgba[dst + 1] = palette[paletteIndex * 3 + 1];
                        rgba[dst + 2] = palette[paletteIndex * 3 + 2];
                        rgba[dst + 3] = 255;
                    }
                    else if (bitCount == 24)
                    {
                        rgba[dst] = source[pixelOffset + 2];
                        rgba[dst + 1] = source[pixelOffset + 1];
                        rgba[dst + 2] = source[pixelOffset];
                        rgba[dst + 3] = 255;
                    }
                    else if (bitCount == 32 && !bitFields)
                    {
                        rgba[dst] = source[pixelOffset + 2];
                        rgba[dst + 1] = source[pixelOffset + 1];
                        rgba[dst + 2] = source[pixelOffset];
                        byte alpha = source[pixelOffset + 3];
                        if (alpha != 0)
                            anyAlpha = true;
                        rgba[dst + 3] = alpha;
                    }
                    else
                    {
                        uint value = bitCount == 32 ? ReadU32(source, pixelOffset)
                                                    : ReadU16(source, pixelOffset);
                        rgba[dst] = ExtractMasked(value, redMask, 0);
                        rgba[dst + 1] = ExtractMasked(value, greenMask, 0);
                        rgba[dst + 2] = ExtractMasked(value, blueMask, 0);
                        rgba[dst + 3] = alphaMask == 0
                            ? (byte)255
                            : ExtractMasked(value, alphaMask, 0);
                    }
                }
            }
            if (bitCount == 32 && !bitFields && !anyAlpha)
            {
                for (int offset = 3; offset < rgba.Length; offset += 4)
                    rgba[offset] = 255;
            }
            return true;
        }

        // ---- PNG ----

        private static readonly uint[] CrcTable = BuildCrcTable();

        private static uint[] BuildCrcTable()
        {
            uint[] table = new uint[256];
            for (uint index = 0; index < table.Length; index++)
            {
                uint value = index;
                for (int bit = 0; bit < 8; bit++)
                    value = (value & 1) != 0 ? 0xEDB88320u ^ (value >> 1) : value >> 1;
                table[index] = value;
            }
            return table;
        }

        private static uint Crc32(byte[] data, int offset, int length, uint crc = 0xFFFFFFFFu)
        {
            for (int index = 0; index < length; index++)
                crc = CrcTable[(crc ^ data[offset + index]) & 0xFF] ^ (crc >> 8);
            return crc;
        }

        private static void WriteU32BigEndian(Stream stream, uint value)
        {
            stream.WriteByte((byte)(value >> 24));
            stream.WriteByte((byte)(value >> 16));
            stream.WriteByte((byte)(value >> 8));
            stream.WriteByte((byte)value);
        }

        private static void WriteChunk(Stream stream, string type, byte[] data)
        {
            WriteU32BigEndian(stream, (uint)data.Length);
            byte[] typeBytes = System.Text.Encoding.ASCII.GetBytes(type);
            stream.Write(typeBytes, 0, typeBytes.Length);
            stream.Write(data, 0, data.Length);
            uint crc = Crc32(typeBytes, 0, typeBytes.Length);
            crc = Crc32(data, 0, data.Length, crc) ^ 0xFFFFFFFFu;
            WriteU32BigEndian(stream, crc);
        }

        private static byte[] EncodePng(byte[] rgba, int width, int height)
        {
            using var output = new MemoryStream();
            output.Write(new byte[] { 0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A },
                0, 8);
            var header = new byte[13];
            header[0] = (byte)(width >> 24);
            header[1] = (byte)(width >> 16);
            header[2] = (byte)(width >> 8);
            header[3] = (byte)width;
            header[4] = (byte)(height >> 24);
            header[5] = (byte)(height >> 16);
            header[6] = (byte)(height >> 8);
            header[7] = (byte)height;
            header[8] = 8;
            header[9] = 6;
            header[10] = 0;
            header[11] = 0;
            header[12] = 0;
            WriteChunk(output, "IHDR", header);

            using var compressed = new MemoryStream();
            using (var zlib = new ZLibStream(compressed, CompressionLevel.Optimal, leaveOpen: true))
            {
                int rowLength = width * 4;
                var row = new byte[1 + rowLength];
                row[0] = 0;
                for (int y = 0; y < height; y++)
                {
                    Buffer.BlockCopy(rgba, y * rowLength, row, 1, rowLength);
                    zlib.Write(row, 0, row.Length);
                }
            }
            WriteChunk(output, "IDAT", compressed.ToArray());
            WriteChunk(output, "IEND", Array.Empty<byte>());
            return output.ToArray();
        }
    }
}
