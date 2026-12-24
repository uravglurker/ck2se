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
    private int Id(nint character) => Scalar(character, CharacterIdOffset, 4, "GetId") ?? 0;

    private int Age(nint character) => Scalar(character, CharacterAgeOffset, 2, "GetAge") ?? 0;

    private int Piety(nint character) => unchecked((int)(RecordScalar(character, RecordPietyOffset, 4, "GetPiety") ?? 0));

    private int Prestige(nint character) => unchecked((int)(RecordScalar(character, RecordPrestigeOffset, 4, "GetPrestige") ?? 0));

    private long Wealth(nint character)
    {
        long? wealth = RecordScalar(character, RecordWealthOffset, 8, "GetWealth");
        return wealth ?? 0;
    }

    /// <summary>The prisoner bit (record+0xd6c mask 0x20), read against the image like any other record field.</summary>
    private int Prisoner(nint character)
    {
        long? flags = RecordScalar(character, CharacterPrisonerOffset, 1, "Prisoner");
        return flags is null ? 0 : ((int)flags.Value & CharacterPrisonerBit) != 0 ? 1 : 0;
    }

    /// <summary>One field of the character itself.</summary>
    private int? Scalar(nint character, int offset, int width, string entry)
    {
        if (character == 0)
            return 0;
        long address = (long)character + offset;
        if (!ReadScalar(address, width, out long value, out string refusal))
        {
            Refuse(entry, "the field at 0x" + address.ToString("x") + ": " + refusal);
            return null;
        }
        return unchecked((int)value);
    }

    /// <summary>The field behind the character's record pointer at +0x28, or 0 when it is null.</summary>
    private long? RecordScalar(nint character, int offset, int width, string entry)
    {
        if (character == 0)
            return 0;
        long characterAddress = (long)character;
        if (!_image.TryReadU64(characterAddress + CharacterRecordOffset, out ulong record, out string refusal))
        {
            Refuse(entry, "the record pointer at 0x" + (characterAddress + CharacterRecordOffset).ToString("x") + ": " + refusal);
            return null;
        }
        if (record == 0)
            return 0;

        if (!ReadScalar((long)record + offset, width, out long value, out refusal))
        {
            Refuse(entry, "the record at 0x" + ((long)record).ToString("x") + ": " + refusal);
            return null;
        }
        return value;
    }

    private bool ReadScalar(long address, int width, out long value, out string refusal)
    {
        value = 0;
        switch (width)
        {
            case 1:
                if (!_image.TryRead(address, 1, out byte[]? one, out refusal)) return false;
                value = one![0];
                return true;
            case 2:
                if (!_image.TryRead(address, 2, out byte[]? two, out refusal)) return false;
                value = BitConverter.ToUInt16(two!, 0);
                return true;
            case 4:
                if (!_image.TryRead(address, 4, out byte[]? four, out refusal)) return false;
                value = BitConverter.ToInt32(four!, 0);
                return true;
            case 8:
                if (!_image.TryRead(address, 8, out byte[]? eight, out refusal)) return false;
                value = BitConverter.ToInt64(eight!, 0);
                return true;
            default:
                refusal = $"{width} is not a scalar width";
                return false;
        }
    }
}
