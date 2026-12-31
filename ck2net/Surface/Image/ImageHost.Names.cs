using System;
using System.Collections.Generic;
using System.Globalization;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Text;
using Ck2Net.Api;

namespace Ck2Net.Surface;

internal sealed unsafe partial class ImageHost
{
    /// <summary>ABI entry 206: the character's name std::string at character+0x38, Windows-1252 decoded to UTF-8, cut at a character boundary.</summary>
    private int CharacterName(nint character, byte* buffer, int capacity)
    {
        if (buffer != null && capacity > 0) buffer[0] = 0;
        if (buffer == null || capacity <= 0) return -1;
        if (character == 0) return 0;
        int code = ReadEngineString("Character.Name", (long)character + CharacterNameOffset,
            out string? name, out _, out _);
        if (code != 1 || name is null) return -1;
        int room = capacity - 1;
        int used = 0;
        foreach (Rune rune in name.EnumerateRunes())
        {
            int length = rune.Utf8SequenceLength;
            if (used + length > room) break;
            used += rune.EncodeToUtf8(new Span<byte>(buffer + used, length));
        }
        buffer[used] = 0;
        return used;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int CharacterNameEntry(nint character, byte* buffer, int capacity)
    {
        try { return Current?.CharacterName(character, buffer, capacity) ?? -1; }
        catch (Exception error) { Current?.Write(2, "CharacterName threw: " + error.Message); return -1; }
    }

    /// <summary>ABI entry 35: the culture's name at culture+0xc0.</summary>
    private HandAnswer CultureName(MembersTable.Row row, nint culture)
    {
        int code = ReadEngineString(row, (long)culture + CultureNameOffset, out string? name, out long size, out long address);
        return code == 1 ? new HandAnswer(1, size, name, address) : new HandAnswer(code, 0, null, address);
    }

    /// <summary>ABI entry 32 (kind 0): the religion's name at religion+0x1e8.</summary>
    private HandAnswer ReligionName(MembersTable.Row row, nint religion)
    {
        int code = ReadEngineString(row, (long)religion + ReligionNameOffset, out string? name, out long size, out long address);
        return code == 1 ? new HandAnswer(1, size, name, address) : new HandAnswer(code, 0, null, address);
    }

    /// <summary>ABI entry 31: the registry ordinal at religion+0x100, answered only when the registry holds this same object at that index.</summary>
    private HandAnswer ReligionId(MembersTable.Row row, nint religion)
    {
        long at = (long)religion + ReligionOrdinalOffset;
        if (!_image.TryReadI32(at, out int ordinal, out string refusal))
            return RefuseHand(row, "the ordinal at " + Hex(at) + ": " + refusal);
        if (ordinal < 0)
            return RefuseHand(row, "the ordinal at " + Hex(at) + " is " + ordinal);
        long slot = _manifest.ReligionsBegin + (long)ordinal * 8;
        if (slot + 8 > _manifest.ReligionsEnd)
            return RefuseHand(row, "ordinal " + ordinal + " is past the religion registry " +
                Hex(_manifest.ReligionsBegin) + "-" + Hex(_manifest.ReligionsEnd));
        if (!_image.TryReadU64(slot, out ulong held, out refusal))
            return RefuseHand(row, "the registry slot " + ordinal + " at " + Hex(slot) + ": " + refusal);
        if ((long)held != (long)religion)
            return RefuseHand(row, "the registry holds " + Hex((long)held) + " at slot " + ordinal +
                ", not this religion " + Hex((long)religion));
        return new HandAnswer(1, ordinal, null, at);
    }

    /// <summary>ABI entry 31's third output: the group object at religion+0x2f8, as a handle.</summary>
    private HandAnswer ReligionGroup(MembersTable.Row row, nint religion)
    {
        long at = (long)religion + ReligionGroupOffset;
        if (!_image.TryReadU64(at, out ulong group, out string refusal))
            return RefuseHand(row, "the group at " + Hex(at) + ": " + refusal);
        if (group == 0)
            return new HandAnswer(0, 0, null, at);
        return new HandAnswer(1, (long)group, null, at);
    }

    /// <summary>One engine std::string: the census reader's guards, then Windows-1252 to UTF-8.</summary>
    private int ReadEngineString(MembersTable.Row row, long field, out string? name, out long size, out long address) =>
        ReadEngineString(row.Label, field, out name, out size, out address);

    /// <summary>A definition's name std::string, read with the same guards as the hand tier's names.</summary>
    internal int ReadDefinitionName(string label, long field, out string? name, out long size, out long address) =>
        ReadEngineString(label, field, out name, out size, out address);

    private int ReadEngineString(string label, long field, out string? name, out long size, out long address)
    {
        name = null;
        size = 0;
        address = field;
        if (!_image.TryRead(field, StringHeaderBytes, out byte[]? header, out string refusal))
        {
            Refuse("BaseRead", label + ": the string header at " + Hex(field) + ": " + refusal);
            return -1;
        }

        ulong stored = BitConverter.ToUInt64(header!, 0x10);
        ulong capacity = BitConverter.ToUInt64(header!, 0x18);
        if (capacity < StringInlineCapacity || capacity > StringMaxBytes || stored > capacity)
        {
            Refuse("BaseRead", label + ": the string at " + Hex(field) + " has size " + stored +
                " in capacity " + capacity + ", which is not an engine string");
            return -1;
        }

        long data = field;
        if (capacity > StringInlineCapacity)
        {
            ulong heap = BitConverter.ToUInt64(header!, 0);
            if (heap == 0 || (heap & 7) != 0)
            {
                Refuse("BaseRead", label + ": the string at " + Hex(field) + " names the heap buffer " +
                    Hex((long)heap) + ", which is not an aligned pointer");
                return -1;
            }
            data = (long)heap;
        }

        byte[] raw;
        if (stored == 0)
        {
            raw = Array.Empty<byte>();
        }
        else if (!_image.TryRead(data, (int)stored, out byte[]? bytes, out refusal))
        {
            Refuse("BaseRead", label + ": the string bytes at " + Hex(data) + ": " + refusal);
            return -1;
        }
        else
        {
            raw = bytes!;
        }

        if (!TryDecode1252(raw, out string decoded, out int undefinedByte))
        {
            Refuse("BaseRead", label + ": byte 0x" + undefinedByte.ToString("x2", CultureInfo.InvariantCulture) +
                " in the string at " + Hex(data) + " is not a Windows-1252 character");
            return -1;
        }

        name = decoded;
        size = (long)stored;
        address = data;
        return 1;
    }

    /// <summary>Windows-1252 as the shipped font fixes it (game:gfx/fonts/vic_22.fnt, charset "ANSI"): the five undefined bytes (0x81, 0x8d, 0x8f, 0x90, 0x9d) are refused, not substituted.</summary>
    private static bool TryDecode1252(byte[] raw, out string text, out int undefined)
    {
        undefined = 0;
        var decoded = new StringBuilder(raw.Length);
        foreach (byte value in raw)
        {
            if (value == 0)
                break; // the engine's C strings stop at the first nul, as DecodeTitleName does
            if (value >= 0x80 && value <= 0x9f)
            {
                char mapped = CodePage1252[value - 0x80];
                if (mapped == '\0')
                {
                    undefined = value;
                    text = string.Empty;
                    return false;
                }
                decoded.Append(mapped);
                continue;
            }
            decoded.Append((char)value);
        }
        text = decoded.ToString();
        return true;
    }

    private static readonly char[] CodePage1252 =
    {
        '\u20ac', '\0', '\u201a', '\u0192', '\u201e', '\u2026', '\u2020', '\u2021',
        '\u02c6', '\u2030', '\u0160', '\u2039', '\u0152', '\0', '\u017d', '\0',
        '\0', '\u2018', '\u2019', '\u201c', '\u201d', '\u2022', '\u2013', '\u2014',
        '\u02dc', '\u2122', '\u0161', '\u203a', '\u0153', '\0', '\u017e', '\u0178',
    };
}
