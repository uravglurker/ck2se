using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Text;

namespace Ck2Net.Surface;

/// <summary>The descriptor rows the native host compiles from ck2net/gen/base/members.csv, read back in managed code: entity, flat member index.</summary>
internal sealed class MembersTable
{
    internal const int MaxSteps = 8;

    /// <summary>The access cell of a hand row: the body is the hand partial, never a path.</summary>
    internal const string AccessHand = "hand";

    // The terminal load's width, the native BaseValueType numbering (ck2net_base.h).
    internal const byte TypeI8 = 0;
    internal const byte TypeU8 = 1;
    internal const byte TypeI16 = 2;
    internal const byte TypeU16 = 3;
    internal const byte TypeI32 = 4;
    internal const byte TypeU32 = 5;
    internal const byte TypeI64 = 6;
    internal const byte TypeU64 = 7;
    internal const byte TypeF32 = 8;
    internal const byte TypePtr = 9;

    // The step kinds, the native BaseStepKind numbering (ck2net_base.h).
    internal const byte StepAdd = 0;
    internal const byte StepDeref = 1;
    internal const byte StepCall = 2;
    internal const byte StepLoad = 3;
    internal const byte StepMask = 4;
    internal const byte StepDateYear = 5;

    internal readonly struct Step
    {
        internal Step(byte kind, long operand, long call)
        {
            Kind = kind;
            Operand = operand;
            Call = call;
        }

        internal byte Kind { get; }

        internal long Operand { get; }

        internal long Call { get; }
    }

    /// <summary>One native or hand row, as the generated table carries it.</summary>
    internal sealed class Row
    {
        internal Row(int entity, string entityName, string name, int getWitness, string path, string access,
            string exemption)
        {
            Entity = entity;
            EntityName = entityName;
            Name = name;
            GetWitness = getWitness;
            Path = path;
            Access = access;
            Exemption = exemption;
            Steps = Array.Empty<Step>();
        }

        /// <summary>The generated entity id, the Base's row order in bases.csv.</summary>
        internal int Entity { get; }

        /// <summary>The Base's name, Character, for the log line.</summary>
        internal string EntityName { get; }

        internal string Name { get; }

        /// <summary>The flat generated member index, kPrestigeMilli; negative for a hand row.</summary>
        internal int Member { get; set; }

        internal int GetWitness { get; }

        internal string Path { get; }

        /// <summary>The access cell: hand when the hand partial answers the row.</summary>
        internal string Access { get; }

        /// <summary>The row's exemption code (engine-string, identity,...), or empty.</summary>
        internal string Exemption { get; }

        internal Step[] Steps { get; set; }

        internal byte Type { get; set; }

        /// <summary>A get=call row, or a malformed path: no memory read can answer it.</summary>
        internal string? UnwiredReason { get; set; }

        internal bool Wired => UnwiredReason is null;

        internal bool Hand => Access == AccessHand;

        internal string Label => EntityName + "." + Name;

        /// <summary>What the run file's path column holds for this row: the path a native row walks, or hand:&lt;exemption&gt;, so a diff of a hand row names the rule that answered it.</summary>
        internal string PathCell => Hand ? "hand:" + (Exemption.Length == 0 ? "-" : Exemption) : Path;
    }

    private readonly Row[] _rows;
    private readonly Row[] _handRows;
    private readonly Row[] _bagRows;
    private readonly Dictionary<string, int> _entities;

    private MembersTable(Row[] rows, Row[] handRows, Row[] bagRows, Dictionary<string, int> entities)
    {
        _rows = rows;
        _handRows = handRows;
        _bagRows = bagRows;
        _entities = entities;
    }

    internal int Count => _rows.Length;

    internal IReadOnlyList<Row> Rows => _rows;

    /// <summary>Every hand row of every Base, ordered by entity then name.</summary>
    internal IReadOnlyList<Row> HandRows => _handRows;

    /// <summary>Every addressed row whose getter is the script bag: the member has a memory path but the native table answers it through the bag.</summary>
    internal IReadOnlyList<Row> BagRows => _bagRows;

    /// <summary>The generated entity id of a Base name, or -1 when bases.csv has no such row.</summary>
    internal int EntityId(string baseName) =>
        _entities.TryGetValue(baseName, out int id) ? id : -1;

    /// <summary>Every entity id bases.csv declares, in its order.</summary>
    internal IReadOnlyDictionary<string, int> Entities => _entities;

    /// <summary>The rows of one entity, in member order.</summary>
    internal List<Row> RowsOf(int entity)
    {
        var rows = new List<Row>();
        foreach (Row row in _rows)
        {
            if (row.Entity == entity)
                rows.Add(row);
        }
        return rows;
    }

    /// <summary>The hand rows of one entity, in name order.</summary>
    internal List<Row> HandRowsOf(int entity)
    {
        var rows = new List<Row>();
        foreach (Row row in _handRows)
        {
            if (row.Entity == entity)
                rows.Add(row);
        }
        return rows;
    }

    /// <summary>The addressed bag rows of one entity, in name order.</summary>
    internal List<Row> BagRowsOf(int entity)
    {
        var rows = new List<Row>();
        foreach (Row row in _bagRows)
        {
            if (row.Entity == entity)
                rows.Add(row);
        }
        return rows;
    }

    /// <summary>The row the generated member index names, or null when the table has no such member.</summary>
    internal Row? RowAt(int member) =>
        member >= 0 && member < _rows.Length ? _rows[member] : null;

    /// <summary>The rows of a members.csv, with the entity ids of the bases.csv beside it.</summary>
    internal static MembersTable Load(string membersPath)
    {
        string basesPath = Path.Combine(Path.GetDirectoryName(Path.GetFullPath(membersPath))!, "bases.csv");
        if (!File.Exists(membersPath))
            throw new ImageException($"the member manifest is not there: {membersPath}");
        if (!File.Exists(basesPath))
            throw new ImageException($"the base manifest is not there: {basesPath}");

        List<string[]> bases = ParseCsv(File.ReadAllText(basesPath, Encoding.UTF8));
        var entityIds = new Dictionary<string, int>(StringComparer.Ordinal);
        for (int index = 1; index < bases.Count; ++index)
        {
            string[] row = bases[index];
            if (row.Length < 2 || row[1].Length == 0)
                continue;
            if (entityIds.ContainsKey(row[1]))
                throw new ImageException($"bases.csv names '{row[1]}' twice");
            entityIds[row[1]] = entityIds.Count;
        }
        if (entityIds.Count == 0)
            throw new ImageException($"bases.csv names no entity: {basesPath}");

        List<string[]> members = ParseCsv(File.ReadAllText(membersPath, Encoding.UTF8));
        Dictionary<string, int> columns = Header(members, membersPath);
        int Column(string name) =>
            columns.TryGetValue(name, out int index)
                ? index
                : throw new ImageException($"members.csv has no '{name}' column: {membersPath}");

        int entityColumn = Column("base");
        int memberColumn = Column("member");
        int getColumn = Column("get");
        int setColumn = Column("set");
        int accessColumn = Column("access");
        int statusColumn = Column("status");
        int witnessColumn = Column("get_witness");
        int pathColumn = Column("path");
        int exemptionColumn = columns.TryGetValue("exemption", out int exemptionAt) ? exemptionAt : -1;

        var rows = new List<Row>();
        var handRows = new List<Row>();
        var bagRows = new List<Row>();
        var names = new HashSet<string>(StringComparer.Ordinal);
        for (int index = 1; index < members.Count; ++index)
        {
            string[] cells = members[index];
            if (cells.Length <= pathColumn || cells[entityColumn].Length == 0)
                continue;

            string get = cells[getColumn];
            string set = cells[setColumn];
            string access = cells[accessColumn];
            bool hand = access == AccessHand;
            bool native = !hand && (get == "raw" || get == "call" || set == "raw" || set == "call") &&
                cells[statusColumn] != "inferred";
            bool bag = !hand && !native && (get == "bag" || set == "bag") &&
                cells[pathColumn].Length > 0 && cells[statusColumn] != "inferred";
            if (!native && !hand && !bag)
                continue;

            string entityName = cells[entityColumn];
            if (!entityIds.TryGetValue(entityName, out int entity))
                throw new ImageException($"members.csv names an entity bases.csv does not: '{entityName}'");
            string name = cells[memberColumn];
            if (!names.Add(entityName + "." + name))
                throw new ImageException($"members.csv names {entityName}.{name} twice");

            string exemption = exemptionColumn >= 0 && exemptionColumn < cells.Length ? cells[exemptionColumn] : string.Empty;
            if (hand)
            {
                handRows.Add(new Row(entity, entityName, name, 0, string.Empty, access, exemption));
                continue;
            }

            if (!int.TryParse(cells[witnessColumn], NumberStyles.Integer, CultureInfo.InvariantCulture, out int witness) ||
                witness <= 0)
                throw new ImageException($"{entityName}.{name}: get_witness is not a positive CK2AL id: '{cells[witnessColumn]}'");

            var row = new Row(entity, entityName, name, witness, cells[pathColumn], access, exemption);
            if (get == "call" && !bag)
                row.UnwiredReason = "get=call: the getter is an engine function, not a field";
            else
                ParsePath(row, cells[pathColumn]);
            if (bag)
                bagRows.Add(row);
            else
                rows.Add(row);
        }

        Row[] ordered = rows.ToArray();
        Array.Sort(ordered, (left, right) =>
        {
            int byEntity = left.Entity.CompareTo(right.Entity);
            return byEntity != 0 ? byEntity : string.CompareOrdinal(left.Name, right.Name);
        });
        for (int index = 0; index < ordered.Length; ++index)
            ordered[index].Member = index;

        Row[] handOrdered = handRows.ToArray();
        Array.Sort(handOrdered, (left, right) =>
        {
            int byEntity = left.Entity.CompareTo(right.Entity);
            return byEntity != 0 ? byEntity : string.CompareOrdinal(left.Name, right.Name);
        });
        for (int index = 0; index < handOrdered.Length; ++index)
            handOrdered[index].Member = -(index + 1);

        Row[] bagOrdered = bagRows.ToArray();
        Array.Sort(bagOrdered, (left, right) =>
        {
            int byEntity = left.Entity.CompareTo(right.Entity);
            return byEntity != 0 ? byEntity : string.CompareOrdinal(left.Name, right.Name);
        });
        for (int index = 0; index < bagOrdered.Length; ++index)
            bagOrdered[index].Member = ordered.Length + index;

        return new MembersTable(ordered, handOrdered, bagOrdered, entityIds);
    }

    private static Dictionary<string, int> Header(List<string[]> rows, string path)
    {
        if (rows.Count == 0)
            throw new ImageException($"the manifest is empty: {path}");
        var columns = new Dictionary<string, int>(StringComparer.Ordinal);
        string[] header = rows[0];
        for (int index = 0; index < header.Length; ++index)
            columns[header[index]] = index;
        return columns;
    }

    /// <summary>One path, in the generator's grammar.</summary>
    private static void ParsePath(Row row, string text)
    {
        var steps = new List<Step>();
        int index = 0;
        bool terminal = false;
        bool masked = false;
        bool called = false;
        bool valueStep = false;
        try
        {
            while (index < text.Length)
            {
                if (masked)
                    throw new FormatException("a mask must end a path");
                if (terminal && text[index] != '&' && !text.AsSpan(index).StartsWith("%year"))
                    throw new FormatException("a terminal load must end the path");

                if (text.AsSpan(index).StartsWith("@0x"))
                {
                    int start = index + 3;
                    int end = start;
                    while (end < text.Length && Uri.IsHexDigit(text[end]))
                        end++;
                    if (end == start)
                        throw new FormatException("bad @ offset");
                    steps.Add(new Step(StepAdd, long.Parse(text.AsSpan(start, end - start), NumberStyles.HexNumber, CultureInfo.InvariantCulture), 0));
                    index = end;
                }
                else if (text.AsSpan(index).StartsWith("call:"))
                {
                    if (called)
                        throw new FormatException("a path may hold at most one call step");
                    int start = index + 5;
                    int end = start;
                    while (end < text.Length && text[end] >= '0' && text[end] <= '9')
                        end++;
                    if (end == start)
                        throw new FormatException("bad call step");
                    steps.Add(new Step(StepCall, 0, long.Parse(text.AsSpan(start, end - start), CultureInfo.InvariantCulture)));
                    called = true;
                    index = end;
                }
                else if (text[index] == '*')
                {
                    steps.Add(new Step(StepDeref, 0, 0));
                    index += 1;
                }
                else if (text[index] == ':')
                {
                    if (terminal)
                        throw new FormatException("a second terminal load");
                    int start = index + 1;
                    int end = start;
                    while (end < text.Length && char.IsAsciiLetterOrDigit(text[end]))
                        end++;
                    if (end == start)
                        throw new FormatException("empty terminal type");
                    row.Type = TypeOf(text[start..end]);
                    steps.Add(new Step(StepLoad, row.Type, 0));
                    terminal = true;
                    index = end;
                }
                else if (text[index] == '&')
                {
                    if (!terminal)
                        throw new FormatException("a mask before the terminal load");
                    if (valueStep)
                        throw new FormatException("a mask after a date year");
                    if (masked)
                        throw new FormatException("a second mask");
                    int start = index + 1;
                    int end = start;
                    bool hex = text.AsSpan(start).StartsWith("0x");
                    if (hex)
                        start += 2;
                    end = start;
                    while (end < text.Length && (hex ? Uri.IsHexDigit(text[end]) : text[end] >= '0' && text[end] <= '9'))
                        end++;
                    if (end == start)
                        throw new FormatException("a mask with no value");
                    long mask = hex
                        ? long.Parse(text.AsSpan(start, end - start), NumberStyles.HexNumber, CultureInfo.InvariantCulture)
                        : long.Parse(text.AsSpan(start, end - start), CultureInfo.InvariantCulture);
                    steps.Add(new Step(StepMask, mask, 0));
                    masked = true;
                    index = end;
                }
                else if (text.AsSpan(index).StartsWith("%year"))
                {
                    if (!terminal)
                        throw new FormatException("a date year before the terminal load");
                    if (valueStep)
                        throw new FormatException("a second value step");
                    steps.Add(new Step(StepDateYear, 0, 0));
                    valueStep = true;
                    index += 5;
                }
                else
                {
                    throw new FormatException($"unknown step at '{text[index..]}'");
                }
            }

            if (!terminal)
                throw new FormatException("the path has no terminal load");
            if (steps.Count > MaxSteps)
                throw new FormatException($"{steps.Count} steps, the cap is {MaxSteps}");
        }
        catch (FormatException error)
        {
            row.UnwiredReason = $"path '{text}' cannot be walked: {error.Message}";
            row.Steps = Array.Empty<Step>();
            return;
        }

        row.Steps = steps.ToArray();
    }

    private static byte TypeOf(string name) => name switch
    {
        "i8" => TypeI8,
        "u8" => TypeU8,
        "i16" => TypeI16,
        "u16" => TypeU16,
        "i32" => TypeI32,
        "u32" => TypeU32,
        "i64" => TypeI64,
        "u64" => TypeU64,
        "f32" => TypeF32,
        "ptr" => TypePtr,
        "enum" => TypeI32,
        _ => throw new FormatException($"unknown terminal type ':{name}'"),
    };

    /// <summary>The CSV the manifests are written in: quoted cells with commas and doubled quotes.</summary>
    internal static List<string[]> ParseCsv(string text)
    {
        var rows = new List<string[]>();
        var cells = new List<string>();
        var cell = new StringBuilder();
        bool quoted = false;
        for (int index = 0; index < text.Length; ++index)
        {
            char ch = text[index];
            if (quoted)
            {
                if (ch == '"')
                {
                    if (index + 1 < text.Length && text[index + 1] == '"')
                    {
                        cell.Append('"');
                        index++;
                    }
                    else
                    {
                        quoted = false;
                    }
                }
                else
                {
                    cell.Append(ch);
                }
                continue;
            }

            switch (ch)
            {
                case '"':
                    quoted = true;
                    break;
                case ',':
                    cells.Add(cell.ToString());
                    cell.Clear();
                    break;
                case '\r':
                    break;
                case '\n':
                    cells.Add(cell.ToString());
                    cell.Clear();
                    rows.Add(cells.ToArray());
                    cells.Clear();
                    break;
                default:
                    cell.Append(ch);
                    break;
            }
        }

        if (cell.Length > 0 || cells.Count > 0)
        {
            cells.Add(cell.ToString());
            rows.Add(cells.ToArray());
        }
        return rows;
    }
}
