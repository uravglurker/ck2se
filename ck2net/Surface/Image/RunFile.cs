using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Text;

namespace Ck2Net.Surface;

/// <summary>A run file, read back: the member block the pass ran against and the cells, streamed so a two-million-cell pass never sits in memory twice.</summary>
internal sealed class RunFile
{
    internal sealed class MemberSpec
    {
        internal MemberSpec(int entity, int index, string name, int witness, string path)
        {
            Entity = entity;
            Index = index;
            Name = name;
            Witness = witness;
            Path = path;
        }

        internal int Entity { get; }

        internal int Index { get; }

        internal string Name { get; }

        internal int Witness { get; }

        internal string Path { get; }

        internal string Label => Name;
    }

    /// <summary>One evaluated cell, as the file holds it.</summary>
    internal readonly struct Cell
    {
        internal Cell(char kind, int ord, long id, int member, int code, long value, long address, long range)
        {
            Kind = kind;
            Ord = ord;
            Id = id;
            Member = member;
            Code = code;
            Value = value;
            Address = address;
            Range = range;
        }

        internal char Kind { get; }

        internal int Ord { get; }

        internal long Id { get; }

        internal int Member { get; }

        internal int Code { get; }

        internal long Value { get; }

        internal long Address { get; }

        internal long Range { get; }

        /// <summary>The same cell's identity between two passes: kind, ordinal, id and member.</summary>
        internal bool SameCell(in Cell other) =>
            Kind == other.Kind && Ord == other.Ord && Id == other.Id && Member == other.Member;
    }

    /// <summary>Which capture a run came from: the world key, the module base and size, the manifest's identity-block hash and the dump's byte count.</summary>
    internal sealed class ImageIdentity : IEquatable<ImageIdentity>
    {
        internal string WorldKey = string.Empty;

        internal long ModuleBase;

        internal long ModuleSize;

        internal string IdentitySha256 = string.Empty;

        internal long DumpBytes;

        /// <summary>The dump's cheap content fingerprint (size + memory map + head/tail bytes).</summary>
        internal string DumpFingerprint = string.Empty;

        internal bool SameAs(ImageIdentity other) =>
            string.Equals(WorldKey, other.WorldKey, StringComparison.Ordinal) &&
            ModuleBase == other.ModuleBase &&
            ModuleSize == other.ModuleSize &&
            string.Equals(IdentitySha256, other.IdentitySha256, StringComparison.OrdinalIgnoreCase) &&
            DumpBytes == other.DumpBytes &&
            string.Equals(DumpFingerprint, other.DumpFingerprint, StringComparison.OrdinalIgnoreCase);

        public bool Equals(ImageIdentity? other) => other is not null && SameAs(other);

        public override bool Equals(object? obj) => obj is ImageIdentity other && SameAs(other);

        public override int GetHashCode() => HashCode.Combine(WorldKey, ModuleBase, IdentitySha256, DumpFingerprint);

        public override string ToString() =>
            "world " + WorldKey + ", module 0x" + ModuleBase.ToString("x", CultureInfo.InvariantCulture) +
            " (" + ModuleSize + " bytes), identity " + IdentitySha256 + ", dump " + DumpBytes + " bytes, fingerprint " + DumpFingerprint;
    }

    private readonly string _path;

    internal RunFile(string path)
    {
        _path = System.IO.Path.GetFullPath(path);
        if (!File.Exists(_path))
            throw new ImageException("the run file is not there: " + _path);
    }

    internal string FilePath => _path;

    /// <summary>The # kind and # total lines, verbatim: the pass's own counts.</summary>
    internal List<string> Summary()
    {
        var lines = new List<string>();
        using var reader = Open();
        while (reader.ReadLine() is { } line)
        {
            if (line.StartsWith("# kind ", StringComparison.Ordinal) || line.StartsWith("# total ", StringComparison.Ordinal))
                lines.Add(line);
        }
        return lines;
    }

    /// <summary>The member block: flat index -&gt; the row the pass ran.</summary>
    internal Dictionary<int, MemberSpec> Members()
    {
        var members = new Dictionary<int, MemberSpec>();
        using var reader = Open();
        while (reader.ReadLine() is { } line)
        {
            if (!line.StartsWith("# member ", StringComparison.Ordinal))
            {
                if (!line.StartsWith("#", StringComparison.Ordinal))
                    break; // the header is done
                continue;
            }

            string[] parts = line.Split(' ');
            if (parts.Length < 6)
                throw new ImageException("a member line is short: " + line);
            string path = parts.Length <= 6 ? string.Empty : string.Join(" ", parts[6..]);
            var spec = new MemberSpec(
                int.Parse(parts[2], CultureInfo.InvariantCulture),
                int.Parse(parts[3], CultureInfo.InvariantCulture),
                parts[5],
                int.Parse(parts[4], CultureInfo.InvariantCulture),
                path);
            members[spec.Index] = spec;
        }
        return members;
    }

    /// <summary>The capture the run came from, read off the header.</summary>
    internal ImageIdentity Identity()
    {
        var identity = new ImageIdentity();
        using var reader = Open();
        while (reader.ReadLine() is { } line)
        {
            if (!line.StartsWith("# image ", StringComparison.Ordinal))
            {
                if (!line.StartsWith("#", StringComparison.Ordinal))
                    break;
                continue;
            }

            string[] parts = line.Split(' ');
            switch (parts.Length > 2 ? parts[2] : string.Empty)
            {
                case "world":
                    identity.WorldKey = parts.Length > 3 ? parts[3] : string.Empty;
                    break;
                case "module":
                    identity.ModuleBase = parts.Length > 3 ? ParseHex(parts[3]) : 0;
                    identity.ModuleSize = parts.Length > 4 && long.TryParse(parts[4], NumberStyles.Integer,
                        CultureInfo.InvariantCulture, out long size) ? size : 0;
                    break;
                case "identity":
                    identity.IdentitySha256 = parts.Length > 3 ? parts[3] : string.Empty;
                    break;
                case "dump":
                    identity.DumpBytes = parts.Length > 3 && long.TryParse(parts[3], NumberStyles.Integer,
                        CultureInfo.InvariantCulture, out long bytes) ? bytes : 0;
                    identity.DumpFingerprint = parts.Length > 4 ? parts[4] : string.Empty;
                    break;
            }
        }
        return identity;
    }

    private static long ParseHex(string text) =>
        text.Length > 1 && text[0] == '0' ? long.Parse(text[2..], NumberStyles.HexNumber, CultureInfo.InvariantCulture) : 0;

    /// <summary>Every cell, in file order.</summary>
    internal IEnumerable<Cell> Cells()
    {
        using var reader = Open();
        while (reader.ReadLine() is { } line)
        {
            if (line.Length == 0 || line[0] == '#')
                continue;
            yield return Parse(line);
        }
    }

    private static Cell Parse(string line)
    {
        ReadOnlySpan<char> text = line;
        int at = 0;
        char kind = text[0];
        at = text.IndexOf(',') + 1;
        int ord = ReadInt(text, ref at);
        long id = ReadLong(text, ref at);
        int member = ReadInt(text, ref at);
        int code = ReadInt(text, ref at);

        long value = 0;
        int next = text[at..].IndexOf(',');
        if (next < 0)
            throw new ImageException("a cell line has no address: " + line);
        ReadOnlySpan<char> valueText = text.Slice(at, next);
        if (valueText.Length != 1 || valueText[0] != '-')
            value = long.Parse(valueText, NumberStyles.Integer, CultureInfo.InvariantCulture);
        at += next + 1;

        next = text[at..].IndexOf(',');
        if (next < 0)
            throw new ImageException("a cell line has no range: " + line);
        long address = HexOrZero(text.Slice(at, next));
        at += next + 1;

        long range = HexOrZero(text[at..]);
        return new Cell(kind, ord, id, member, code, value, address, range);
    }

    private static int ReadInt(ReadOnlySpan<char> text, ref int at)
    {
        int next = text[at..].IndexOf(',');
        if (next < 0)
            throw new ImageException("a cell line is short near " + at);
        int value = int.Parse(text.Slice(at, next), NumberStyles.Integer, CultureInfo.InvariantCulture);
        at += next + 1;
        return value;
    }

    private static long ReadLong(ReadOnlySpan<char> text, ref int at)
    {
        int next = text[at..].IndexOf(',');
        if (next < 0)
            throw new ImageException("a cell line is short near " + at);
        long value = long.Parse(text.Slice(at, next), NumberStyles.Integer, CultureInfo.InvariantCulture);
        at += next + 1;
        return value;
    }

    private static long HexOrZero(ReadOnlySpan<char> text)
    {
        if (text.Length == 0 || text[0] != '0')
            return 0; // "-" for a cell with no address
        return long.Parse(text[2..], NumberStyles.HexNumber, CultureInfo.InvariantCulture);
    }

    private StreamReader Open() =>
        new(new FileStream(_path, FileMode.Open, FileAccess.Read, FileShare.Read, 1 << 20), Encoding.UTF8, false, 1 << 20);

    /// <summary>The kind's one-letter name the cell column carries, spelled out for a report.</summary>
    internal static string KindName(char kind) => kind switch
    {
        'c' => ImageRunner.KindCharacter,
        'p' => ImageRunner.KindProvince,
        't' => ImageRunner.KindTitle,
        'r' => ImageRunner.KindReligion,
        'u' => ImageRunner.KindCulture,
        'b' => "building",
        'l' => "law",
        'i' => "trait",
        'g' => "government",
        'm' => "religion_modifier",
        _ => "kind '" + kind + "'",
    };
}
