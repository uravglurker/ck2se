using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Text;

namespace Ck2Net.Surface;

/// <summary>The save as the expectation: every cell of a pass whose member the save-derived map covers, compared with what the game's own save carries for that entity.</summary>
internal static class ImageExpectation
{
    private const string MapPath = "ck2net/data/save-member-map.csv";

    private const int ExamplesPerMember = 5;

    internal enum Comparison
    {
        Exact,
        NonZero,
    }

    internal sealed class MemberExpectation
    {
        internal int Index;

        internal string Name = string.Empty;

        internal string SaveKey = string.Empty;

        internal Comparison Comparison;

        internal int MapLine;

        internal string Transform = string.Empty;

        internal string Evidence = string.Empty;

        internal long Covered;

        internal long Equal;

        internal long Divergent;

        internal long NoSaveRow;

        internal long NoAnswer;

        internal List<string> Examples = new();
    }

    internal sealed class KindCounts
    {
        internal char Kind;
        internal long Members;
        internal long Covered;
        internal long Equal;
        internal long Divergent;
        internal long NoSaveRow;
        internal long NoAnswer;
    }

    internal sealed class Result
    {
        internal List<MemberExpectation> Members = new();

        /// <summary>Per census kind: the members the map covers there and their cell counts.</summary>
        internal SortedDictionary<char, KindCounts> ByKind = new();

        internal List<string> NotCovered = new();

        /// <summary>Carried by the save but stored in another encoding: an id, a name, a list, a date.</summary>
        internal List<string> NotComparable = new();

        /// <summary>In the map, but the pass's table has no row for it: an engine call or a computed member.</summary>
        internal List<string> NotRead = new();

        /// <summary>The map's member rows (not its save-key rows): the four lists must sum to this.</summary>
        internal long MapMembers;

        internal string WitnessSource = string.Empty;

        internal long Covered => Sum(member => member.Covered);

        internal long Equal => Sum(member => member.Equal);

        internal long Divergent => Sum(member => member.Divergent);

        internal long NoSaveRow => Sum(member => member.NoSaveRow);

        internal long NoAnswer => Sum(member => member.NoAnswer);

        private long Sum(Func<MemberExpectation, long> pick)
        {
            long total = 0;
            foreach (MemberExpectation member in Members)
                total += pick(member);
            return total;
        }
    }

    internal static Result Run(string runPath, string? witnessPath) =>
        Run(runPath, witnessPath, null);

    /// <summary>mapPath is the map to join with, for a harness that proves a wrong map is caught; null is the committed ck2net/data/save-member-map.csv. rows, when given.</summary>
    internal static Result Run(string runPath, string? witnessPath, string? mapPath, TextWriter? rows = null)
    {
        string path = mapPath ?? Path.Combine(ImagePaths.RepoRoot(), MapPath);
        string mapName = Path.GetFileName(path);
        var run = new RunFile(runPath);
        Dictionary<int, RunFile.MemberSpec> members = run.Members();
        List<MapRow> map = ReadMap(path);
        var result = new Result();
        var wanted = new HashSet<string>(StringComparer.Ordinal);
        var byIndex = new Dictionary<int, MemberExpectation>();
        foreach (MapRow row in map)
        {
            if (row.Member == "-" || row.Kind == "key")
                continue;
            ++result.MapMembers;

            if (row.Kind == "not-carried" || row.SaveKey.Length == 0)
            {
                result.NotCovered.Add(row.Member + " (the save does not carry it)");
                continue;
            }

            if (row.Kind != "carried")
            {
                result.NotComparable.Add(row.Member + " (" + row.Kind + ": " + row.Transform + ")");
                continue;
            }

            if (!Comparable(row.Transform, out Comparison comparison))
            {
                result.NotComparable.Add(row.Member + " (" + row.Transform + ")");
                continue;
            }

            RunFile.MemberSpec? spec = null;
            foreach (RunFile.MemberSpec candidate in members.Values)
            {
                if (Names(candidate, row))
                {
                    spec = candidate;
                    break;
                }
            }

            if (spec is null)
            {
                result.NotRead.Add(row.Member);
                continue;
            }

            if (byIndex.ContainsKey(spec.Index))
                throw new ImageException(mapName + "#L" + row.Line + ": " + spec.Label +
                    " is mapped twice (already at " + mapName + "#L" +
                    byIndex[spec.Index].MapLine + ")");

            var expectation = new MemberExpectation
            {
                Index = spec.Index,
                Name = spec.Label,
                SaveKey = row.SaveKey,
                Comparison = comparison,
                MapLine = row.Line,
                Transform = row.Transform,
                Evidence = row.Evidence,
            };
            byIndex[spec.Index] = expectation;
            result.Members.Add(expectation);
            wanted.Add(expectation.SaveKey);
        }

        result.Members.Sort((one, other) => one.Index.CompareTo(other.Index));
        result.NotCovered.Sort(StringComparer.Ordinal);
        result.NotComparable.Sort(StringComparer.Ordinal);
        result.NotRead.Sort(StringComparer.Ordinal);

        SaveWitness witness = SaveWitness.Open(witnessPath ?? ImagePaths.SaveWitness(), wanted);
        result.WitnessSource = witness.Source;
        rows?.WriteLine("kind,ord,id,member,verdict,image,save,map_line,save_line,evidence");
        void WriteRow(RunFile.Cell cell, MemberExpectation expectation, string verdict, string image,
            string save, int saveLine)
        {
            rows?.WriteLine(RunFile.KindName(cell.Kind) + "," + cell.Ord.ToString(CultureInfo.InvariantCulture) +
                "," + cell.Id.ToString(CultureInfo.InvariantCulture) + "," + expectation.Name + "," + verdict +
                "," + image + "," + save + "," + expectation.MapLine.ToString(CultureInfo.InvariantCulture) +
                "," + saveLine.ToString(CultureInfo.InvariantCulture) + "," + expectation.Evidence);
        }

        var seen = new HashSet<(int Member, char Kind)>();
        foreach (RunFile.Cell cell in run.Cells())
        {
            if (!byIndex.TryGetValue(cell.Member, out MemberExpectation? expectation))
                continue;
            if (!result.ByKind.TryGetValue(cell.Kind, out KindCounts? counts))
            {
                counts = new KindCounts { Kind = cell.Kind };
                result.ByKind[cell.Kind] = counts;
            }
            if (seen.Add((cell.Member, cell.Kind)))
                counts.Members++;

            if (cell.Code != 1)
            {
                // An empty answer (code 0) for a key the save also omits is consistent absence, not a
                // lost read: a null intermediate pointer (record+0xb0 for score) reads empty and the save
                // omits the zero key. Refusals and faults still count as no-answer.
                if (cell.Code == 0 && !witness.TryGet(cell.Id, expectation.SaveKey, out _, out _))
                {
                    expectation.NoSaveRow++;
                    counts.NoSaveRow++;
                    WriteRow(cell, expectation, "no-save-row", "0", "-", 0);
                    continue;
                }
                expectation.NoAnswer++;
                counts.NoAnswer++;
                WriteRow(cell, expectation, "no-answer", "-", "-", 0);
                continue;
            }

            if (!witness.TryGet(cell.Id, expectation.SaveKey, out long expected, out int saveLine))
            {
                expectation.NoSaveRow++;
                counts.NoSaveRow++;
                WriteRow(cell, expectation, "no-save-row", cell.Value.ToString(CultureInfo.InvariantCulture), "-", 0);
                continue;
            }

            expectation.Covered++;
            counts.Covered++;
            bool equal = expectation.Comparison == Comparison.NonZero
                ? (cell.Value != 0) == (expected != 0)
                : cell.Value == expected;
            WriteRow(cell, expectation, equal ? "equal" : "divergent",
                cell.Value.ToString(CultureInfo.InvariantCulture), expected.ToString(CultureInfo.InvariantCulture),
                saveLine);
            if (equal)
            {
                expectation.Equal++;
                counts.Equal++;
                continue;
            }

            expectation.Divergent++;
            counts.Divergent++;
            if (expectation.Examples.Count < ExamplesPerMember)
            {
                expectation.Examples.Add(
                    expectation.Name + " on " + RunFile.KindName(cell.Kind) + " " + cell.Id +
                    ": image " + cell.Value + ", save " + expected +
                    " (" + mapName + "#L" + expectation.MapLine +
                    (expectation.Evidence.Length == 0 ? string.Empty : ", evidence " + expectation.Evidence) +
                    ", save:L" + saveLine + ")");
            }
        }

        return result;
    }

    /// <summary>The map names a member by its Base (lower-case in that file) and its own name; the run names it by label, Character.Prestige.</summary>
    private static bool Names(RunFile.MemberSpec spec, MapRow row)
    {
        int dot = spec.Label.IndexOf('.', StringComparison.Ordinal);
        return dot > 0
            && spec.Label.AsSpan(0, dot).Equals(row.Entity, StringComparison.OrdinalIgnoreCase)
            && spec.Label.AsSpan(dot + 1).Equals(row.Member, StringComparison.Ordinal);
    }

    /// <summary>Is this transform's stored value the field itself? int32 thousandths, int64 Q15 and plain int are the field; presence flag is non-zero; an id, a name.</summary>
    private static bool Comparable(string transform, out Comparison comparison)
    {
        comparison = Comparison.Exact;
        if (transform.StartsWith("int32 thousandths", StringComparison.Ordinal))
            return true;
        if (transform.StartsWith("int64 Q15", StringComparison.Ordinal))
            return true;
        if (transform.StartsWith("plain int", StringComparison.Ordinal))
            return true;
        if (transform.StartsWith("presence flag", StringComparison.Ordinal))
        {
            comparison = Comparison.NonZero;
            return true;
        }
        return false;
    }

    internal static void Print(Result result, TextWriter output)
    {
        output.WriteLine("expect: the save witness is " + result.WitnessSource);
        foreach (MemberExpectation member in result.Members)
        {
            output.WriteLine("  " + member.Name + " (" + member.Index + ", key '" + member.SaveKey + "', " +
                member.Transform + "): covered " + member.Covered.ToString("n0", CultureInfo.InvariantCulture) +
                " equal " + member.Equal.ToString("n0", CultureInfo.InvariantCulture) +
                " divergent " + member.Divergent.ToString("n0", CultureInfo.InvariantCulture) +
                " no-save-row " + member.NoSaveRow.ToString("n0", CultureInfo.InvariantCulture) +
                " no-answer " + member.NoAnswer.ToString("n0", CultureInfo.InvariantCulture) +
                "  (save-member-map.csv#L" + member.MapLine + ")");
            foreach (string example in member.Examples)
                output.WriteLine("    divergent " + example);
        }

        if (result.NotCovered.Count > 0)
        {
            output.WriteLine("  not covered, the save does not carry them (" + result.NotCovered.Count + "):");
            foreach (string member in result.NotCovered)
                output.WriteLine("    " + member);
        }

        if (result.NotComparable.Count > 0)
        {
            output.WriteLine("  not comparable, the save stores another encoding (" + result.NotComparable.Count + "):");
            foreach (string member in result.NotComparable)
                output.WriteLine("    " + member);
        }

        if (result.NotRead.Count > 0)
        {
            output.WriteLine("  not read, the pass has no row for them (" + result.NotRead.Count +
                ") - an engine call or a computed member, the live pass's job:");
            foreach (string member in result.NotRead)
                output.WriteLine("    " + member);
        }

        foreach (KindCounts counts in result.ByKind.Values)
        {
            output.WriteLine("  kind " + RunFile.KindName(counts.Kind) + ": " +
                counts.Members + " member(s), covered " + counts.Covered.ToString("n0", CultureInfo.InvariantCulture) +
                ", equal " + counts.Equal.ToString("n0", CultureInfo.InvariantCulture) +
                ", divergent " + counts.Divergent.ToString("n0", CultureInfo.InvariantCulture) +
                ", no-save-row " + counts.NoSaveRow.ToString("n0", CultureInfo.InvariantCulture) +
                ", no-answer " + counts.NoAnswer.ToString("n0", CultureInfo.InvariantCulture));
        }

        output.WriteLine("expect: " + result.Members.Count + " of " +
            result.MapMembers.ToString("n0", CultureInfo.InvariantCulture) + " map member(s) compared over " +
            result.Covered.ToString("n0", CultureInfo.InvariantCulture) + " cell(s): " +
            result.Equal.ToString("n0", CultureInfo.InvariantCulture) + " equal, " +
            result.Divergent.ToString("n0", CultureInfo.InvariantCulture) + " divergent, " +
            result.NoSaveRow.ToString("n0", CultureInfo.InvariantCulture) + " with no save row, " +
            result.NoAnswer.ToString("n0", CultureInfo.InvariantCulture) + " with no image answer; " +
            result.NotCovered.Count + " the save does not carry, " +
            result.NotComparable.Count + " stored in another encoding or an alias, " +
            result.NotRead.Count + " the pass has no row for");
    }

    private sealed class MapRow
    {
        internal string Entity = string.Empty;

        internal string Member = string.Empty;

        internal string SaveKey = string.Empty;

        internal string Kind = string.Empty;

        internal string Transform = string.Empty;

        internal string Example = string.Empty;

        internal string Evidence = string.Empty;

        internal int Line;
    }

    private static List<MapRow> ReadMap(string path)
    {
        var rows = new List<MapRow>();
        List<string[]> cells = MembersTable.ParseCsv(File.ReadAllText(path, Encoding.UTF8));
        string[] header = cells[0];
        int entityColumn = Array.IndexOf(header, "entity");
        int memberColumn = Array.IndexOf(header, "member");
        int keyColumn = Array.IndexOf(header, "save_key");
        int kindColumn = Array.IndexOf(header, "kind");
        int transformColumn = Array.IndexOf(header, "transform");
        int exampleColumn = Array.IndexOf(header, "example");
        int evidenceColumn = Array.IndexOf(header, "evidence");
        if (entityColumn < 0 || memberColumn < 0 || keyColumn < 0 || kindColumn < 0 || transformColumn < 0 || exampleColumn < 0)
            throw new ImageException(MapPath + " has no member/save_key/kind/transform/example column");

        for (int index = 1; index < cells.Count; ++index)
        {
            string[] row = cells[index];
            if (row.Length <= transformColumn)
                continue;
            rows.Add(new MapRow
            {
                Entity = row[entityColumn],
                Member = row[memberColumn],
                SaveKey = row.Length > keyColumn ? row[keyColumn] : string.Empty,
                Kind = row[kindColumn],
                Transform = row[transformColumn],
                Example = row[exampleColumn],
                Evidence = evidenceColumn >= 0 && row.Length > evidenceColumn ? row[evidenceColumn] : string.Empty,
                Line = index + 1,
            });
        }
        return rows;
    }

    /// <summary>What the save carries for one (character, save key), or false when it carries nothing.</summary>
    private abstract class SaveWitness
    {
        internal abstract string Source { get; }

        internal abstract bool TryGet(long character, string saveKey, out long value, out int line);

        internal static SaveWitness Open(string path, ISet<string> wanted)
        {
            if (path.Length > 0 && File.Exists(path))
                return new Table(path, wanted);
            return new Examples();
        }

        /// <summary>The save's own per-character parse: character,save_key,raw,decoded,form,line.</summary>
        private sealed class Table : SaveWitness
        {
            private readonly Dictionary<string, Dictionary<long, (long Value, int Line)>> _rows = new(StringComparer.Ordinal);
            private readonly string _path;

            internal Table(string path, ISet<string> wanted)
            {
                _path = path;
                using var stream = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.Read, 1 << 20);
                using var reader = new StreamReader(stream, Encoding.UTF8, false, 1 << 20);
                reader.ReadLine(); // header
                while (reader.ReadLine() is { } line)
                {
                    int first = line.IndexOf(',');
                    int second = first < 0 ? -1 : line.IndexOf(',', first + 1);
                    if (second < 0)
                        continue;
                    if (!long.TryParse(line.AsSpan(0, first), NumberStyles.Integer, CultureInfo.InvariantCulture, out long character))
                        continue;
                    string key = line[(first + 1)..second];
                    if (!wanted.Contains(key))
                        continue;
                    if (!_rows.TryGetValue(key, out Dictionary<long, (long, int)>? byCharacter))
                    {
                        byCharacter = new Dictionary<long, (long, int)>();
                        _rows[key] = byCharacter;
                    }

                    List<string[]> cells = MembersTable.ParseCsv(line);
                    if (cells.Count != 1 || cells[0].Length < 6)
                        continue;
                    if (!long.TryParse(cells[0][3], NumberStyles.Integer, CultureInfo.InvariantCulture, out long decoded))
                        continue;
                    if (!int.TryParse(cells[0][5], NumberStyles.Integer, CultureInfo.InvariantCulture, out int lineNumber))
                        lineNumber = 0;
                    byCharacter[character] = (decoded, lineNumber);
                }
            }

            internal override string Source => "the per-character save witness " + Path.GetFileName(_path) + " (the save parsed per character)";

            internal override bool TryGet(long character, string saveKey, out long value, out int line)
            {
                value = 0;
                line = 0;
                if (!_rows.TryGetValue(saveKey, out Dictionary<long, (long Value, int Line)>? byCharacter))
                    return false;
                if (!byCharacter.TryGetValue(character, out (long Value, int Line) row))
                    return false;
                value = row.Value;
                line = row.Line;
                return true;
            }
        }

        /// <summary>The map's example column: one character, the committed witness, for any machine.</summary>
        private sealed class Examples : SaveWitness
        {
            private readonly Dictionary<string, (long Value, int Line)> _values = new(StringComparer.Ordinal);

            internal Examples()
            {
                string path = Path.Combine(ImagePaths.RepoRoot(), MapPath);
                List<string[]> cells = MembersTable.ParseCsv(File.ReadAllText(path, Encoding.UTF8));
                string[] header = cells[0];
                int keyColumn = Array.IndexOf(header, "save_key");
                int kindColumn = Array.IndexOf(header, "kind");
                int exampleColumn = Array.IndexOf(header, "example");
                for (int index = 1; index < cells.Count; ++index)
                {
                    string[] row = cells[index];
                    if (row.Length <= exampleColumn || row[kindColumn] != "carried")
                        continue;
                    const string prefix = "606060: ";
                    if (!row[exampleColumn].StartsWith(prefix, StringComparison.Ordinal))
                        continue;
                    int arrow = row[exampleColumn].IndexOf(" -> ", prefix.Length, StringComparison.Ordinal);
                    int end = arrow < 0 ? -1 : row[exampleColumn].IndexOf(" (", arrow, StringComparison.Ordinal);
                    if (arrow < 0 || end < 0)
                        continue;
                    int locator = row[exampleColumn].IndexOf('L', end);
                    int line = locator < 0
                        ? 0
                        : int.TryParse(row[exampleColumn].AsSpan(locator + 1), NumberStyles.Integer, CultureInfo.InvariantCulture, out int parsed) ? parsed : 0;
                    if (!long.TryParse(row[exampleColumn].AsSpan(arrow + 4, end - arrow - 4), NumberStyles.Integer, CultureInfo.InvariantCulture, out long value))
                        continue;
                    _values[row[keyColumn]] = (value, line);
                }
            }

            internal override string Source => "save-member-map.csv's example column (character 606060 only)";

            internal override bool TryGet(long character, string saveKey, out long value, out int line)
            {
                value = 0;
                line = 0;
                if (character != 606060)
                    return false;
                if (!_values.TryGetValue(saveKey, out (long Value, int Line) row))
                    return false;
                value = row.Value;
                line = row.Line;
                return true;
            }
        }
    }
}
