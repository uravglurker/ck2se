using System;
using System.Collections.Generic;
using System.Globalization;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Text;
using Ck2Net.Api;

namespace Ck2Net.Surface;

/// <summary>The host, against an image instead of a process.</summary>
internal sealed unsafe partial class ImageHost
{
    private const int CharacterIdOffset = 0x14;
    private const int CharacterNameOffset = 0x38;
    private const int CharacterAgeOffset = 0x1ca;
    private const int CharacterRecordOffset = 0x28;
    private const int RecordPrestigeOffset = 0x1a4;
    private const int RecordPietyOffset = 0x1a8;
    private const int RecordWealthOffset = 0x1b4;
    private const int CharacterPrisonerOffset = 0xd6c;
    private const int CharacterPrisonerBit = 0x20;

    private const int TitleRecordIdOffset = 0x18;
    private const int TitleRecordCtitleOffset = 0x30;
    private const int TitleCtitleIdOffset = 0x3e0;
    private const int TitleRankOffset = 0x3f0;
    private const int TitleProvinceOffset = 0x3e4;
    private const int TitleHolderOffset = 0x498;
    private const int CtitleNameOffset = 0x10;

    private const long TitleRecordVtableId = 201202;
    private const long TitleCtitleVtableId = 201250;
    private const int CultureNameOffset = 0xc0;
    private const int ReligionNameOffset = 0x1e8;
    private const int ReligionOrdinalOffset = 0x100;
    private const int ReligionGroupOffset = 0x2f8;

    internal const long EmptyTitleCellId = 202256;

    private const int StringHeaderBytes = 0x20;
    private const ulong StringMaxBytes = 4096;
    private const ulong StringInlineCapacity = 0xf;

    private delegate HandAnswer HandRead(MembersTable.Row row, nint pointer);

    private readonly ImageFile _image;
    private readonly ImageManifest _manifest;
    private readonly Dictionary<string, HandRead> _hand;
    private readonly List<string> _lines = new();
    private readonly HashSet<string> _said = new(StringComparer.Ordinal);
    private readonly long _titleRecordVtableOffset;
    private readonly long _titleCtitleVtableOffset;
    private readonly long _emptyTitleCellOffset;
    private nint _table;

    internal ImageHost(ImageFile image, ImageManifest manifest, string? membersPath = null)
    {
        _image = image;
        _manifest = manifest;
        _titleRecordVtableOffset = Ck2alIds.Rva(TitleRecordVtableId);
        _titleCtitleVtableOffset = Ck2alIds.Rva(TitleCtitleVtableId);
        _emptyTitleCellOffset = Ck2alIds.Rva(EmptyTitleCellId);
        Rows = MembersTable.Load(membersPath ?? ImagePaths.MembersManifest);
        _hand = new Dictionary<string, HandRead>(StringComparer.Ordinal)
        {
            ["Title.Id"] = TitleId,
            ["Title.Name"] = TitleName,
            ["Title.Rank"] = TitleRank,
            ["Title.Holder"] = TitleHolder,
            ["Title.Province"] = TitleProvince,
            ["CultureInstance.Name"] = CultureName,
            ["ReligionInstance.Id"] = ReligionId,
            ["ReligionInstance.Name"] = ReligionName,
            ["ReligionInstance.Group"] = ReligionGroup,
        };
    }

    /// <summary>The empty-title cell's RVA from the CK2AL id table, for a caller that writes a manifest field without carrying a game address of its own.</summary>
    internal long EmptyTitleCellRva => _emptyTitleCellOffset;

    /// <summary>What one hand row answered: a cell code, its numeric value, and its name.</summary>
    internal readonly struct HandAnswer
    {
        internal HandAnswer(int code, long value, string? text, long address)
        {
            Code = code;
            Value = value;
            Text = text;
            Address = address;
        }

        internal int Code { get; }

        internal long Value { get; }

        /// <summary>The decoded name a name row answered, or null for a row that holds a number.</summary>
        internal string? Text { get; }

        internal long Address { get; }
    }

    /// <summary>The one host the table's function pointers reach, the way the native side has one.</summary>
    internal static ImageHost? Current { get; private set; }

    /// <summary>The descriptor rows behind BaseRead.</summary>
    internal MembersTable Rows { get; set; }

    /// <summary>Every line the table's Log entry wrote, in order: the refusals the harness asserts.</summary>
    internal IReadOnlyList<string> Lines => _lines;

    /// <summary>The table this host filled, once Bind has run.</summary>
    internal nint Table => _table;

    internal int CharactersScanned { get; private set; }

    /// <summary>Fills the table, binds it into Ck2NetRuntime and answers the table's address.</summary>
    internal nint Bind()
    {
        Current = this;
        if (_table == 0)
            _table = (nint)NativeMemory.Alloc((nuint)sizeof(Ck2NetRuntime.Table));

        var table = default(Ck2NetRuntime.Table);
        FillGeneratedTable(ref table);

        *(Ck2NetRuntime.Table*)_table = table;

        for (int offset = 8; offset < sizeof(Ck2NetRuntime.Table); offset += 8)
        {
            if (*(nint*)((byte*)_table + offset) == 0)
                throw new ImageException($"the table entry at +0x{offset:x} was left unfilled");
        }

        int bound = Ck2NetRuntime.Rebind(_table);
        if (bound != Ck2NetRuntime.BindOk)
            throw new ImageException($"Ck2NetRuntime refused the image table ({bound}); the ABI is {Ck2NetRuntime.Version} and its size {Ck2NetRuntime.SizeOfTable}");
        return _table;
    }

    /// <summary>The character object with this id: the manifest's character registry is a CCharacter** span, and a character's id is its +0x14.</summary>
    internal bool TryResolveCharacter(int id, out nint pointer, out string refusal)
    {
        pointer = 0;
        refusal = string.Empty;
        long begin = _manifest.CharactersBegin;
        long end = _manifest.CharactersEnd;
        if (end <= begin || (end - begin) % 8 != 0)
        {
            refusal = $"the manifest's character registry is 0x{begin:x}-0x{end:x}, not a span of pointers";
            return false;
        }

        CharactersScanned = 0;
        int unreadable = 0;
        for (long slot = begin; slot < end; slot += 8)
        {
            if (!_image.TryReadU64(slot, out ulong value, out _))
            {
                unreadable++;
                continue;
            }
            if (value == 0)
                continue;

            long character = (long)value;
            CharactersScanned++;
            if (!_image.TryReadU32(character + CharacterIdOffset, out uint candidate, out _))
            {
                unreadable++;
                continue;
            }
            if (candidate == (uint)id)
            {
                pointer = (nint)character;
                return true;
            }
        }

        refusal = $"no character carries id {id} in the character registry (0x{begin:x}-0x{end:x}); " +
            $"{CharactersScanned} characters read, {unreadable} slots not in the image";
        return false;
    }

    internal void Write(int level, string text) =>
        _lines.Add((level switch { 0 => "info ", 1 => "warn ", _ => "error " }) + text);

    /// <summary>One line per distinct refusal, the way the native entries keep theirs bounded.</summary>
    private void Refuse(string entry, string why)
    {
        string key = entry + "\n" + why;
        if (!_said.Add(key))
            return;
        Write(1, $"ck2net image host: {entry} is not served from an image: {why}");
    }

    private static string Text(byte* utf8, int length) =>
        utf8 == null || length <= 0 ? string.Empty : Encoding.UTF8.GetString(utf8, length);

    private static string Hex(long value) => ImageRunner.Hex(value);

    private static byte RefuseByte(string entry, string why)
    {
        Current?.Refuse(entry, why);
        return 0;
    }

    private static int RefuseInt(string entry, string why)
    {
        Current?.Refuse(entry, why);
        return 0;
    }

    private static nint RefuseHandle(string entry, string why)
    {
        Current?.Refuse(entry, why);
        return 0;
    }

    private static void RefuseVoid(string entry, string why)
    {
        Current?.Refuse(entry, why);
    }
}
