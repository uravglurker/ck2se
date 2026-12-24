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
    /// <summary>ABI entry 39: the object's own id word, after the pool test that proves its shape.</summary>
    private HandAnswer TitleId(MembersTable.Row row, nint title)
    {
        if (title == 0)
            return new HandAnswer(-1, 0, null, 0);
        TitleLookup found = LookupTitle(row.Label, title, out HandAnswer? refused);
        if (refused is not null)
            return refused.Value;
        if (found.Shape == TitleShape.Record)
            return new HandAnswer(1, found.RecordId, null, (long)title + TitleRecordIdOffset);
        if (found.CtitleId < 0)
            return new HandAnswer(-1, 0, null, (long)title + TitleCtitleIdOffset);
        return new HandAnswer(1, found.CtitleId, null, (long)title + TitleCtitleIdOffset);
    }

    private enum TitleShape
    {
        Unknown = 0,
        Record = 1,
        Ctitle = 2,
    }

    /// <summary>What one title pointer is, and the CTitle that holds its data: the record's own id word (the slot it was looked up by), the CTitle's own id word (the title it is).</summary>
    private readonly record struct TitleLookup(TitleShape Shape, long RecordId, long CtitleId, long Ctitle);

    /// <summary>Which of the two title objects a pointer is, decided the way the native entries decide it (docs/ABI.md 21). 0x1409FE350#L17-L32</summary>
    private TitleLookup LookupTitle(string entry, nint title, out HandAnswer? refused)
    {
        refused = null;
        long pointer = (long)title;
        var found = new TitleLookup(TitleShape.Unknown, -1, -1, 0);
        if (pointer == 0)
            return found;

        if (!EmptyTitle(entry, out ulong empty))
        {
            refused = new HandAnswer(-1, 0, null, 0);
            return found;
        }
        if ((ulong)pointer == empty)
            return found with { Shape = TitleShape.Ctitle, Ctitle = pointer };

        if (!_image.TryReadU64(pointer, out ulong vtable, out _))
        {
            RefuseHand(entry, "the object at " + Hex(pointer) + " has no readable class word");
            refused = new HandAnswer(-1, 0, null, 0);
            return found;
        }

        if ((long)vtable == _manifest.ModuleBase + _titleRecordVtableOffset)
        {
            if (!_image.TryReadU32(pointer + TitleRecordIdOffset, out uint marker, out _) ||
                marker == ImageRunner.TitleMarkerFree)
            {
                RefuseHand(entry, "the record at " + Hex(pointer) + " carries the free id word");
                refused = new HandAnswer(-1, 0, null, 0);
                return found;
            }
            long id = marker & ImageRunner.TitleIdMask;
            if (!TitlePoolOwns(id, title, out string? why))
            {
                RefuseHand(entry, "the record at " + Hex(pointer) + ": " + why);
                refused = new HandAnswer(-1, 0, null, 0);
                return found;
            }
            long ctitle = 0;
            if (_image.TryReadU64(pointer + TitleRecordCtitleOffset, out ulong ctotal, out _))
                ctitle = (long)ctotal;
            long ctitleId = -1;
            if (ctitle != 0 && ctitle != (long)empty &&
                _image.TryReadU32(ctitle + TitleCtitleIdOffset, out uint titleWord, out _) &&
                titleWord != ImageRunner.TitleMarkerFree)
            {
                ctitleId = titleWord & ImageRunner.TitleIdMask;
            }
            return found with
            {
                Shape = TitleShape.Record, RecordId = id, Ctitle = ctitle, CtitleId = ctitleId,
            };
        }

        if ((long)vtable == _manifest.ModuleBase + _titleCtitleVtableOffset)
        {
            long ctitleId = -1;
            if (_image.TryReadU32(pointer + TitleCtitleIdOffset, out uint word, out _) &&
                word != ImageRunner.TitleMarkerFree)
            {
                long id = word & ImageRunner.TitleIdMask;
                if (ResolveSlot(id, out long slot) == id && slot != pointer &&
                    TitlePoolOwns(id, (nint)slot, out _) &&
                    _image.TryReadU64(slot + TitleRecordCtitleOffset, out ulong back, out _) &&
                    (long)back == pointer)
                {
                    ctitleId = id;
                }
            }
            return found with { Shape = TitleShape.Ctitle, Ctitle = pointer, CtitleId = ctitleId };
        }

        RefuseHand(entry, "the object at " + Hex(pointer) + " carries the class at " + Hex((long)vtable) +
            ", which is neither a title pool record (" + Hex(_manifest.ModuleBase + _titleRecordVtableOffset) +
            ") nor a CTitle (" + Hex(_manifest.ModuleBase + _titleCtitleVtableOffset) + ")");
        refused = new HandAnswer(-1, 0, null, 0);
        return found;
    }

    /// <summary>The slot an id names when the pool can read it: the id back and the address, or -1.</summary>
    private long ResolveSlot(long id, out long slot)
    {
        slot = -1;
        if (id < 0 || id >= _manifest.TitleCount)
            return -1;
        long block = id >> 10;
        if (block >= _manifest.TitleBlockCount)
            return -1;
        if (!_image.TryReadU64(_manifest.TitleBlocks + block * 8, out ulong blockBase, out _) ||
            blockBase == 0)
        {
            return -1;
        }
        slot = (long)blockBase + (id & 0x3ff) * ImageRunner.TitleSlotStride;
        return id;
    }

    /// <summary>The pool's ownership test for one id: the block is allocated, the slot is the record and the entry points back at it. 0x1409FE350#L17-L32</summary>
    private bool TitlePoolOwns(long id, nint title, out string? refusal)
    {
        refusal = null;
        if (ResolveSlot(id, out long slot) != id)
        {
            refusal = "id " + id + " names no slot this pool allocated (" + _manifest.TitleCount +
                " entries, " + _manifest.TitleBlockCount + " blocks)";
            return false;
        }
        if (slot != (long)title)
        {
            refusal = "id " + id + " names the slot at " + Hex(slot) + ", not this record " + Hex((long)title);
            return false;
        }
        long entry = _manifest.TitleEntries + id * ImageRunner.TitleEntryStride + ImageRunner.TitleEntrySlot;
        if (!_image.TryReadU64(entry, out ulong owner, out string why) || (long)owner != slot)
        {
            refusal = "the pool entry " + id + " " + (owner == 0 ? "is empty" : "points elsewhere") +
                ", so the pool does not own this record" + (why is null ? string.Empty : ": " + why);
            return false;
        }
        return true;
    }

    /// <summary>ABI entry 38: the name the title's CTitle holds, Windows-1252 decoded.</summary>
    private HandAnswer TitleName(MembersTable.Row row, nint title)
    {
        if (title == 0)
            return new HandAnswer(-1, 0, null, 0);
        TitleLookup found = LookupTitle(row.Label, title, out HandAnswer? refused);
        if (refused is not null)
            return refused.Value;

        long field = found.Ctitle + CtitleNameOffset;
        if (found.Ctitle == 0)
            return new HandAnswer(0, 0, null, (long)title + TitleRecordCtitleOffset);
        if (!EmptyTitle(row.Label, out ulong empty))
            return new HandAnswer(-1, 0, null, 0);
        if ((ulong)found.Ctitle == empty)
            return new HandAnswer(0, 0, null, found.Ctitle);

        int code = ReadEngineString(row, field, out string? name, out long size, out long address);
        return code == 1 ? new HandAnswer(1, size, name, address) : new HandAnswer(code, 0, null, address);
    }

    /// <summary>The empty CTitle, by value: the cell holds a pointer and a record's +0x30 is compared with that value, never with the cell address.</summary>
    private bool EmptyTitle(string entry, out ulong empty)
    {
        if (TryReadEmptyTitle(out empty))
            return true;
        RefuseHand(entry, "the empty-title cell at " + Hex(EmptyTitleCellAddress()) +
            " is unreadable or holds null, so no title name can be told from a no-title record");
        return false;
    }

    /// <summary>The empty CTitle by value: the cell holds a pointer, and a no-title record's +0x30 is that value.</summary>
    internal bool TryReadEmptyTitle(out ulong empty) =>
        _image.TryReadU64(EmptyTitleCellAddress(), out empty, out _) && empty != 0;

    /// <summary>The cell's address: process.empty_title.cell when the manifest carries it, else the cell resolved from its CK2AL id (202256) in the generated id table.</summary>
    private long EmptyTitleCellAddress()
    {
        if (_manifest.EmptyTitleCell is long cell)
            return cell;
        if (_said.Add("empty-title-pinned"))
        {
            Write(1, "ck2net image host: image.json has no empty_title cell - using CK2AL id " +
                EmptyTitleCellId + " at process 0x" +
                (_manifest.ModuleBase + _emptyTitleCellOffset).ToString("x", CultureInfo.InvariantCulture) +
                " (RVA 0x" + _emptyTitleCellOffset.ToString("x", CultureInfo.InvariantCulture) +
                ", build 3.3.3 " + DefinitionKind.ExpectedBuildSha256[..12] +
                "...); the next capture writes the cell into image.json");
        }
        return _manifest.ModuleBase + _emptyTitleCellOffset;
    }

    /// <summary>The tier of the title at its CTitle's +0x3f0, whichever object the pass holds: a record is followed to its +0x30, a CTitle is read where it is.</summary>
    private HandAnswer TitleRank(MembersTable.Row row, nint title)
    {
        if (title == 0)
            return new HandAnswer(-1, 0, null, 0);
        TitleLookup found = LookupTitle(row.Label, title, out HandAnswer? refused);
        if (refused is not null)
            return refused.Value;
        if (found.Ctitle == 0)
            return new HandAnswer(1, 0, null, (long)title + TitleRecordCtitleOffset);

        long at = found.Ctitle + TitleRankOffset;
        if (!_image.TryReadI32(at, out int rank, out string refusal))
            return RefuseHand(row, "the tier at " + Hex(at) + ": " + refusal);
        return new HandAnswer(1, rank, null, at);
    }

    /// <summary>ABI entry 56: a county's province id at CTitle+0x3e4, read only when the tier is County (2).</summary>
    private HandAnswer TitleProvince(MembersTable.Row row, nint title)
    {
        if (title == 0)
            return new HandAnswer(-1, 0, null, 0);
        TitleLookup found = LookupTitle(row.Label, title, out HandAnswer? refused);
        if (refused is not null)
            return refused.Value;
        if (found.Ctitle == 0)
            return new HandAnswer(1, 0, null, (long)title + TitleRecordCtitleOffset);

        long at = found.Ctitle + TitleRankOffset;
        if (!_image.TryReadI32(at, out int rank, out string rankRefusal))
            return RefuseHand(row, "the tier at " + Hex(at) + ": " + rankRefusal);
        if (rank != 2)
            return new HandAnswer(1, 0, null, at);

        long provinceAt = found.Ctitle + TitleProvinceOffset;
        if (!_image.TryReadU32(provinceAt, out uint word, out string refusal))
            return RefuseHand(row, "the province id at " + Hex(provinceAt) + ": " + refusal);
        return new HandAnswer(1, (long)(word & 0xffffu), null, provinceAt);
    }

    /// <summary>ABI entry 45: the holder character at CTitle+0x498.</summary>
    private HandAnswer TitleHolder(MembersTable.Row row, nint title)
    {
        if (title == 0)
            return new HandAnswer(-1, 0, null, 0);
        TitleLookup found = LookupTitle(row.Label, title, out HandAnswer? refused);
        if (refused is not null)
            return refused.Value;
        if (found.Ctitle == 0)
            return new HandAnswer(1, 0, null, (long)title + TitleRecordCtitleOffset);
        if (!EmptyTitle(row.Label, out ulong empty))
            return new HandAnswer(-1, 0, null, 0);
        if ((ulong)found.Ctitle == empty)
            return new HandAnswer(1, 0, null, found.Ctitle);

        long at = found.Ctitle + TitleHolderOffset;
        if (!_image.TryReadU64(at, out ulong holder, out string refusal))
            return RefuseHand(row, "the holder at " + Hex(at) + ": " + refusal);
        return new HandAnswer(1, (long)holder, null, at);
    }

    /// <summary>ABI entry 37: the pool record at that id, with the pool's own ownership test.</summary>
    private int TitleGet(int id, nint* outTitle)
    {
        if (outTitle == null)
            return 0;
        if (id < 0)
        {
            Refuse("TitleGet", "id " + id + " is negative");
            return 0;
        }
        if (ResolveSlot(id, out long slot) != id)
        {
            Refuse("TitleGet", "id " + id + " is past this pool's entry count or names a block it never grew");
            return 0;
        }
        if (!TitlePoolOwns(id, (nint)slot, out string? why))
        {
            Refuse("TitleGet", "id " + id + ": " + why);
            return 0;
        }
        if (!_image.TryReadU32(slot + TitleRecordIdOffset, out uint marker, out _) ||
            marker == ImageRunner.TitleMarkerFree)
        {
            Refuse("TitleGet", "id " + id + " names a slot the pool holds as free");
            return 0;
        }
        *outTitle = (nint)slot;
        return 1;
    }

    /// <summary>ABI entry 21: the tier at the title's CTitle's +0x3f0, either shape.</summary>
    private int TitleRank(nint title)
    {
        if (title == 0)
            return 0;
        TitleLookup found = LookupTitle("Title.Rank", title, out HandAnswer? refused);
        if (refused is not null)
            return 0;
        if (found.Ctitle == 0)
            return 0;
        if (!_image.TryReadI32(found.Ctitle + TitleRankOffset, out int rank, out string why))
        {
            Refuse("Title.Rank", "the tier at " + Hex(found.Ctitle + TitleRankOffset) + ": " + why);
            return 0;
        }
        return rank;
    }

    /// <summary>ABI entry 56: a county's province id at the CTitle's +0x3e4, 0 for another tier.</summary>
    private int TitleProvince(nint title)
    {
        if (title == 0)
            return 0;
        TitleLookup found = LookupTitle("Title.Province", title, out HandAnswer? refused);
        if (refused is not null)
            return 0;
        if (found.Ctitle == 0)
            return 0;
        if (!_image.TryReadI32(found.Ctitle + TitleRankOffset, out int rank, out string why))
        {
            Refuse("Title.Province", "the tier at " + Hex(found.Ctitle + TitleRankOffset) + ": " + why);
            return 0;
        }
        if (rank != 2)
            return 0;
        if (!_image.TryReadU32(found.Ctitle + TitleProvinceOffset, out uint word, out string refusal))
        {
            Refuse("Title.Province", "the province id at " + Hex(found.Ctitle + TitleProvinceOffset) + ": " + refusal);
            return 0;
        }
        return (int)(word & 0xffffu);
    }

    /// <summary>ABI entry 39: the object's own id word after the pool test that proves its shape.</summary>
    private int TitleId(nint title)
    {
        if (title == 0)
            return -1;
        TitleLookup found = LookupTitle("Title.Id", title, out HandAnswer? refused);
        if (refused is not null)
            return -1;
        if (found.Shape == TitleShape.Record)
            return (int)found.RecordId;
        return (int)found.CtitleId;
    }

    /// <summary>ABI entry 38: the UTF-8 name the title's CTitle holds, or -1 for no name.</summary>
    private int TitleName(nint title, byte* buffer, int capacity)
    {
        if (buffer == null || capacity <= 0)
            return -1;
        buffer[0] = 0;
        if (title == 0)
            return -1;
        TitleLookup found = LookupTitle("Title.Name", title, out HandAnswer? refused);
        if (refused is not null)
            return -1;
        if (found.Ctitle == 0)
            return -1;
        if (!EmptyTitle("Title.Name", out ulong empty))
            return -1;
        if ((ulong)found.Ctitle == empty)
            return -1;

        int code = ReadEngineString("Title.Name", found.Ctitle + CtitleNameOffset, out string? name,
            out _, out _);
        if (code != 1 || name is null)
            return -1;
        byte[] utf8 = Encoding.UTF8.GetBytes(name);
        int length = Math.Min(utf8.Length, capacity - 1);
        for (int index = 0; index < length; ++index)
            buffer[index] = utf8[index];
        buffer[length] = 0;
        return length;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int TitleRankEntry(nint title) => Current?.TitleRank(title) ?? 0;
    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int TitleProvinceEntry(nint title) => Current?.TitleProvince(title) ?? 0;

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int TitleGetEntry(int id, nint* outTitle)
    {
        if (outTitle != null) *outTitle = 0;
        return Current?.TitleGet(id, outTitle) ?? RefuseInt("TitleGet", "no host is bound");
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int TitleNameEntry(nint title, byte* buffer, int capacity)
    {
        try { return Current?.TitleName(title, buffer, capacity) ?? -1; }
        catch (Exception error) { Current?.Write(2, "Title.Name threw: " + error.Message); return -1; }
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int TitleIdEntry(nint title)
    {
        try { return Current?.TitleId(title) ?? -1; }
        catch (Exception error) { Current?.Write(2, "Title.Id threw: " + error.Message); return -1; }
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static nint TitleHolderEntry(nint title)
    {
        try { return Current?.TitleHolderPointer(title) ?? 0; }
        catch (Exception error) { Current?.Write(2, "Title.Holder threw: " + error.Message); return 0; }
    }

    /// <summary>ABI entry 45 over the image: the holder cell as a pointer.</summary>
    private nint TitleHolderPointer(nint title)
    {
        if (title == 0)
            return 0;
        TitleLookup found = LookupTitle("Title.Holder", title, out HandAnswer? refused);
        if (refused is not null || found.Ctitle == 0)
            return 0;
        if (!TryReadEmptyTitle(out ulong empty) || (ulong)found.Ctitle == empty)
            return 0;
        if (!_image.TryReadU64(found.Ctitle + TitleHolderOffset, out ulong holder, out _))
            return 0;
        return (nint)holder;
    }
}
