using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Text;
using Ck2Net.Api;

namespace Ck2Net.Surface;

internal sealed partial class ImageRunner
{
    internal ImageRunner(ImageHost host, ImageFile image, ImageManifest manifest)
    {
        _host = host;
        _image = image;
        _manifest = manifest;
    }

    /// <summary>What one kind's pass did, and the four cell counts, kept apart.</summary>
    internal sealed class KindResult
    {
        internal string Kind = string.Empty;

        /// <summary>Every row the kind was read against: native and hand.</summary>
        internal int BaseRows;

        /// <summary>How many of BaseRows the hand tier answered, not the walk.</summary>
        internal int HandRows;

        /// <summary>Hand rows of this Base the host has no implementation for: named once, not read.</summary>
        internal int HandUnavailable;

        internal long Entities;

        /// <summary>The registry walk refused before an entity was read.</summary>
        internal string? Refused;

        internal long Cells;

        internal long Values;

        internal long Zeros;

        internal long Empty;

        internal long Refusals;

        internal long Faults;

        /// <summary>The kind has no row at all: its identity is the walk's, and there is no address.</summary>
        internal bool IdentityOnly => BaseRows == 0;

        /// <summary>The census agreement, when the capture's corpus is on this machine.</summary>
        internal string? CensusNote;

        internal long CensusIdsEqual;

        internal long CensusIdsDivergent;

        /// <summary>What answered the id: a member's label, walk, or null when the census has none.</summary>
        internal string? CensusIdSource;

        /// <summary>The member row that answers this kind's id (Title.Id,...), or null.</summary>
        internal string? IdRow;

        internal long CensusNamesEqual;

        /// <summary>The census's null names - a title record with no title data - the row also answers empty.</summary>
        internal long CensusNamesNull;

        internal long CensusNamesDivergent;

        /// <summary>Per rank 0..5, how many title records answered it, and how many answered outside.</summary>
        internal long[]? RankHistogram;

        internal long RankOutOfRange;

        /// <summary>Why the rank the pass reported is not a validated tier, when it is not.</summary>
        internal string? RankSuspect;

        /// <summary>Every name row's answer, by walk ordinal, for the census comparison.</summary>
        internal readonly Dictionary<int, (long Id, string? Name, int Code)> Names = new();

        /// <summary>The id row's answer, by walk ordinal: the member's number, not the walk's.</summary>
        internal readonly Dictionary<int, long> IdAnswers = new();

        /// <summary>Every entity's own id, keyed by its walk ordinal: the census's ord lines up here.</summary>
        internal readonly Dictionary<int, long> Ids = new();

        /// <summary>The definition this kind reads, or null for the five registries.</summary>
        internal DefinitionKind? Definition;

        /// <summary>Definitions whose name string was read (code 1).</summary>
        internal long NamesRead;

        /// <summary>Definitions whose name string read empty: a real answer, not a failure.</summary>
        internal long NamesEmpty;

        /// <summary>Definitions whose name string or identity failed the reader's guards.</summary>
        internal long NamesRefused;

        /// <summary>The distinct names the kind's definitions answered.</summary>
        internal readonly HashSet<string> DefinitionNames = new(StringComparer.Ordinal);

        /// <summary>The distinct ordinals the kind's definitions carry (traits).</summary>
        internal readonly HashSet<long> DefinitionOrdinals = new();

        /// <summary>Per named row, the range of the scalar the walk read (definitions only).</summary>
        internal readonly Dictionary<string, RowShape> Shapes = new(StringComparer.Ordinal);

        /// <summary>The shape sentence the report prints: flags, enums, rows not shape-checked.</summary>
        internal string? DefinitionShape;

        /// <summary>The save reference file the comparison used, or why it did not.</summary>
        internal string? WitnessSource;

        /// <summary>The save's distinct references that this kind's identity set holds.</summary>
        internal long WitnessReferenced;

        internal long WitnessMatched;

        internal long WitnessDivergent;

        /// <summary>Definitions with no save reference: expected for an uninstantiated definition.</summary>
        internal long WitnessUnreferenced;

        internal readonly List<string> WitnessExamples = new();
    }

    /// <summary>The range a named scalar row answered over one kind's definitions.</summary>
    internal sealed class RowShape
    {
        internal byte Type;

        internal long Count;

        internal long Min = long.MaxValue;

        internal long Max = long.MinValue;
    }

    internal sealed class RunResult
    {
        internal List<KindResult> Kinds = new();

        /// <summary>Why the whole definition read was refused before it ran (a build/CK2AL pair that is not this host's), or null.</summary>
        internal string? DefinitionRefusal;

        internal long Cells => Sum(result => result.Cells);

        internal long Values => Sum(result => result.Values);

        internal long Zeros => Sum(result => result.Zeros);

        internal long Empty => Sum(result => result.Empty);

        internal long Refusals => Sum(result => result.Refusals);

        internal long Faults => Sum(result => result.Faults);

        internal long EntityCount => Sum(result => result.Entities);

        /// <summary>Hand rows of the whole table the host has no implementation for.</summary>
        internal long HandUnavailable => Sum(result => result.HandUnavailable);

        private long Sum(Func<KindResult, long> pick)
        {
            long total = 0;
            foreach (KindResult kind in Kinds)
                total += pick(kind);
            return total;
        }
    }

    internal readonly struct Entity
    {
        internal Entity(int ord, long id, nint pointer)
        {
            Ord = ord;
            Id = id;
            Pointer = pointer;
        }

        /// <summary>The position in the registry walk, which is what a corpus row calls ord.</summary>
        internal int Ord { get; }

        /// <summary>The entity's own identity: a character id, a province id, a pool slot.</summary>
        internal long Id { get; }

        internal nint Pointer { get; }
    }

    /// <summary>Walks the five registries and evaluates every row of each kind on every entity, writing one line per cell to path.</summary>
    internal RunResult Run(string path)
    {
        var result = new RunResult();

        using (var stream = new FileStream(path, FileMode.Create, FileAccess.Write, FileShare.Read, 1 << 20))
        using (var writer = new StreamWriter(stream, new UTF8Encoding(false), 1 << 20))
        {
            writer.NewLine = "\n";
            WriteHeader(writer);
            WriteMembers(writer);

            foreach ((string kindName, string baseName, char letter) in Kinds)
                PassKind(writer, result, kindName, baseName, letter, null, null);

            result.DefinitionRefusal = DefinitionKind.IdentityRefusal(_manifest.BuildSha256, _manifest.Ck2alSha256);
            if (result.DefinitionRefusal is not null)
                writer.Write("# definition refused: " + result.DefinitionRefusal + "\n");
            foreach (DefinitionKind definition in DefinitionKind.All)
                PassKind(writer, result, definition.Kind, definition.Base, definition.Code, definition,
                    result.DefinitionRefusal);

            CompareCensus(result);
            CompareDefinitions(result);
            WriteTotals(writer, result);
        }

        return result;
    }

    /// <summary>One kind's whole pass: its rows, its registry walk, every cell, and - for a definition kind - the name of each definition and the range of every scalar row.</summary>
    private void PassKind(TextWriter writer, RunResult result, string kindName, string baseName,
        char kindCode, DefinitionKind? definition, string? definitionRefusal)
    {
        int entity = _host.Rows.EntityId(baseName);
        int unavailable = 0;
        List<MembersTable.Row> rows = entity < 0
            ? new List<MembersTable.Row>()
            : _host.RowsFor(entity, out unavailable);
        var kind = new KindResult
        {
            Kind = kindName,
            BaseRows = rows.Count,
            HandRows = rows.FindAll(row => row.Hand).Count,
            HandUnavailable = unavailable,
            Definition = definition,
        };
        if (baseName == "Title")
            kind.RankHistogram = new long[(int)TitleRank.Empire + 1];
        result.Kinds.Add(kind);

        if (definitionRefusal is not null)
            return;

        List<Entity> entities;
        string? refusal = definition is null
            ? Walk(kindName, out entities)
            : WalkDefinition(definition, out entities);
        if (refusal is not null)
        {
            kind.Refused = refusal;
            writer.Write("# registry " + kindName + " refused: " + refusal + "\n");
            return;
        }

        kind.Entities = entities.Count;
        foreach (Entity item in entities)
        {
            kind.Ids[item.Ord] = item.Id;
            if (definition is not null)
                ReadDefinition(kind, definition, item);
            foreach (MembersTable.Row row in rows)
            {
                int code = _host.ReadRow(row, item.Pointer, out long value, out string? text, out long address);
                kind.Cells++;
                switch (code)
                {
                    case 1:
                        kind.Values++;
                        if (value == 0)
                            kind.Zeros++;
                        if (definition is not null)
                            AccountShape(kind, row, value);
                        break;
                    case 0:
                        kind.Empty++;
                        break;
                    case -1:
                        kind.Refusals++;
                        break;
                    default:
                        kind.Faults++;
                        break;
                }

                Account(kind, row, item, code, value, text);
                WriteCell(writer, kindCode, item, row, code, value, address);
            }
        }

        if (definition is not null)
            NoteDefinition(kind);
        NoteRank(kind);
    }

    /// <summary>What one cell says beyond its code: a name row's answer and an id row's answer for the census comparison, and a title's rank for the ladder the enum names.</summary>
    private static void Account(KindResult kind, MembersTable.Row row, Entity item, int code, long value, string? text)
    {
        if (row.Label.EndsWith(".Name", StringComparison.Ordinal))
            kind.Names[item.Ord] = (item.Id, text, code);

        if (row.Label.EndsWith(".Id", StringComparison.Ordinal))
        {
            kind.IdRow = row.Label;
            if (code == 1)
                kind.IdAnswers[item.Ord] = value;
        }

        if (kind.RankHistogram is not null && row.Label == "Title.Rank" && code == 1)
        {
            if (value >= 0 && value < kind.RankHistogram.Length)
                kind.RankHistogram[(int)value]++;
            else
                kind.RankOutOfRange++;
        }
    }

    /// <summary>One definition's identity: its name std::string at the ctor's offset, and its ordinal where the object carries one (trait +0xe8c).</summary>
    private void ReadDefinition(KindResult kind, DefinitionKind definition, Entity item)
    {
        long pointer = (long)item.Pointer;
        int code = _host.ReadDefinitionName(definition.Kind + ".Name", pointer + definition.NameOffset,
            out string? name, out _, out _);
        if (code == 1)
        {
            kind.NamesRead++;
            if (string.IsNullOrEmpty(name))
                kind.NamesEmpty++;
            else
                kind.DefinitionNames.Add(name!);
        }
        else if (code == 0)
        {
            kind.NamesEmpty++;
        }
        else
        {
            kind.NamesRefused++;
        }

        if (definition.OrdinalOffset >= 0)
        {
            if (_image.TryReadU32(pointer + definition.OrdinalOffset, out uint ordinal, out _))
                kind.DefinitionOrdinals.Add(ordinal);
            else
                kind.NamesRefused++;
        }
    }

    /// <summary>The range a named scalar row answered over every definition of the kind.</summary>
    private static void AccountShape(KindResult kind, MembersTable.Row row, long value)
    {
        if (!kind.Shapes.TryGetValue(row.Label, out RowShape? shape))
        {
            shape = new RowShape { Type = row.Type };
            kind.Shapes[row.Label] = shape;
        }
        shape.Count++;
        if (value < shape.Min)
            shape.Min = value;
        if (value > shape.Max)
            shape.Max = value;
    }

    /// <summary>What the scalars can and cannot prove.</summary>
    private static void NoteDefinition(KindResult kind)
    {
        int u8 = 0;
        int flags = 0;
        int wide = 0;
        int other = 0;
        long enumMin = 0;
        long enumMax = 0;
        bool hasEnum = false;
        foreach ((string label, RowShape shape) in kind.Shapes)
        {
            if (shape.Count == 0)
                continue;
            if (shape.Type is MembersTable.TypeU8 or MembersTable.TypeI8)
            {
                u8++;
                if (shape.Min >= 0 && shape.Max <= 1)
                    flags++;
                else
                    wide++;
            }
            else
            {
                other++;
            }

            if (label == "Building.Holding")
            {
                hasEnum = true;
                enumMin = shape.Min;
                enumMax = shape.Max;
            }
        }

        var text = new StringBuilder();
        text.Append(flags).Append(" of ").Append(u8).Append(" u8 row(s) answered 0/1");
        if (wide > 0)
            text.Append("; ").Append(wide).Append(" u8 row(s) are wider, not flags");
        text.Append("; ");
        if (hasEnum)
        {
            text.Append("Holding ").Append(enumMin).Append("..").Append(enumMax)
                .Append(enumMin >= 0 && enumMax <= 8 ? " inside its 0..8 values" : " OUTSIDE its 0..8 values");
        }
        else
        {
            text.Append("no enum row");
        }
        text.Append("; ").Append(other)
            .Append(" typed row(s) have no enum and are range only; rows with no path (strings, lists, handles) are not shape-checked");
        kind.DefinitionShape = text.ToString();
    }

    /// <summary>A definition kind's registry: the module global at moduleBase + rva, the manager offset if the global holds a manager, then the iteration vector's begin and end.</summary>
    internal string? WalkDefinition(DefinitionKind definition, out List<Entity> entities)
    {
        entities = new List<Entity>();
        long anchor = definition.Anchor(_manifest.ModuleBase);
        if (anchor == 0)
        {
            string? tableProblem = Ck2alIds.TableProblem;
            if (tableProblem is not null)
                return tableProblem + " - the definition read is refused, not guessed";
            return "the module global " + definition.Symbol + " (CK2AL id " + definition.GlobalId +
                ") is not in this build's CK2AL table - refused, not guessed";
        }
        if (!_image.TryReadU64(anchor, out ulong global, out string why))
        {
            return "the module global " + definition.Symbol + " at " + Hex(anchor) +
                " is not in the image: " + why;
        }
        if (global == 0)
        {
            return "the module global " + definition.Symbol + " at " + Hex(anchor) +
                " is null: the registry was never created";
        }

        long registry = (long)global + definition.ManagerOffset;
        if (!_image.TryReadU64(registry + definition.BeginOffset, out ulong begin, out why) ||
            !_image.TryReadU64(registry + definition.EndOffset, out ulong end, out why))
        {
            return "the " + definition.Kind + " registry at " + Hex(registry) +
                " has no readable vector pair: " + why;
        }

        long span = (long)end - (long)begin;
        if (span < 0 || span % 8 != 0 || span > 8L * CapDefinitions)
        {
            return "the " + definition.Kind + " registry at " + Hex(registry) + " is " +
                Hex((long)begin) + "-" + Hex((long)end) + ", not a span of pointers";
        }

        for (long slot = (long)begin; slot < (long)end; slot += 8)
        {
            if (!_image.TryReadU64(slot, out ulong value, out why))
            {
                return "the " + definition.Kind + " registry slot at " + Hex(slot) +
                    " is unreadable: " + why;
            }
            if (value == 0)
                continue;

            long id = entities.Count;
            if (definition.OrdinalOffset >= 0 &&
                _image.TryReadU32((long)value + definition.OrdinalOffset, out uint ordinal, out _))
            {
                id = ordinal;
            }
            entities.Add(new Entity(entities.Count, id, (nint)(long)value));
        }
        return null;
    }

    /// <summary>Whether the rank the pass read is a ladder or one flat answer.</summary>
    private static void NoteRank(KindResult kind)
    {
        if (kind.RankHistogram is null)
            return;
        long titled = 0;
        int buckets = 0;
        int answer = 0;
        for (int rank = 1; rank < kind.RankHistogram.Length; ++rank)
        {
            if (kind.RankHistogram[rank] == 0)
                continue;
            buckets++;
            answer = rank;
            titled += kind.RankHistogram[rank];
        }
        if (buckets == 1 && titled > 0)
        {
            kind.RankSuspect = "every one of the " + titled.ToString("n0", CultureInfo.InvariantCulture) +
                " titled records answers " + answer +
                " - not a ladder: entry 21 reads the CTitle's +0x3f0 on either title shape, " +
                "but this capture holds no title named as a county or above, so the " +
                "ladder is unmeasured";
        }
    }

    /// <summary>The header names the image, not only the table: a run of another dump is another pass, and a diff must refuse to read it as an offset edit.</summary>
    private void WriteHeader(TextWriter writer)
    {
        writer.Write("# ck2net image run v1\n");
        writer.Write("# image world " + _manifest.WorldKey + "\n");
        writer.Write("# image module " + Hex(_manifest.ModuleBase) + " " + _manifest.ModuleSize + "\n");
        writer.Write("# image identity " + _manifest.IdentitySha256 + "\n");
        writer.Write("# image dump " + _manifest.DumpBytes + " " + _image.Fingerprint() + "\n");
        writer.Write("# content the loaded mod set, not shipped content: the definition counts are against the " +
            "mods the capture loaded; image.json's mods fingerprint is " +
            "empty, so the manifest cannot name that set\n");
        writer.Write("# one cell per entity and raw row: kind,ord,id,member,code,value,address,range\n");
        writer.Write("# code 1 value, 0 empty handle, -1 refused (named in the host log), -2 fault; value '-' unless 1\n");
    }

    /// <summary>The Base whose rows a kind takes, for the harness that counts them per kind.</summary>
    internal static string BaseOf(string kind)
    {
        foreach ((string name, string basis, char _) in Kinds)
        {
            if (name == kind)
                return basis;
        }
        foreach (DefinitionKind definition in DefinitionKind.All)
        {
            if (definition.Kind == kind)
                return definition.Base;
        }
        throw new ArgumentOutOfRangeException(nameof(kind), kind, "no such kind");
    }

    /// <summary>The one-character code a kind's cells carry, for the harness that checks they differ.</summary>
    internal static char CodeOf(string kind)
    {
        foreach ((string name, string _, char code) in Kinds)
        {
            if (name == kind)
                return code;
        }
        foreach (DefinitionKind definition in DefinitionKind.All)
        {
            if (definition.Kind == kind)
                return definition.Code;
        }
        throw new ArgumentOutOfRangeException(nameof(kind), kind, "no such kind");
    }

    /// <summary>The table the pass ran against, so a diff can name the row that moved without being told which members.csv either pass used: entity, flat index, member name, get witness.</summary>
    private void WriteMembers(TextWriter writer)
    {
        foreach (MembersTable.Row row in _host.Rows.Rows)
            WriteMember(writer, row);
        foreach (MembersTable.Row row in _host.Rows.HandRows)
        {
            if (_host.Serves(row))
                WriteMember(writer, row);
        }
        foreach (MembersTable.Row row in _host.Rows.BagRows)
            WriteMember(writer, row);
    }

    private static void WriteMember(TextWriter writer, MembersTable.Row row) =>
        writer.Write("# member " + row.Entity + " " + row.Member + " " + row.GetWitness + " " + row.Label +
            " " + row.PathCell + "\n");
}
