using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.Json.Nodes;

namespace Ck2Net.Surface;

internal static partial class CorpusSelfTest
{
    private static string RepoRoot()
    {
        var directory = new DirectoryInfo(AppContext.BaseDirectory);
        while (directory is not null)
        {
            if (File.Exists(Path.Combine(directory.FullName, "ck2net", "gen", "base", "members.csv")))
                return directory.FullName;
            directory = directory.Parent;
        }
        return AppContext.BaseDirectory;
    }

    /// <summary>The answers family is optional and is tied to the corpus by answers.COMPLETE, not by files[].</summary>
    private static void CheckAnswersFamily(string directory)
    {
        const string name = CorpusLoader.AnswersFileName;
        const string markerName = CorpusLoader.AnswersMarkerName;
        const string body =
            "{\"scope\":\"c:1\",\"tier\":\"bare\",\"side\":\"trigger\",\"key\":\"age\"," +
            "\"text\":\"age\",\"token\":10633,\"answer\":\"true\",\"repeat\":\"same\"," +
            "\"loc\":\"tier2:10633@c:1\",\"src\":\"engine-dispatch\"}\n" +
            "{\"scope\":\"-\",\"tier\":\"probe\",\"side\":\"trigger\",\"key\":null," +
            "\"text\":\"trait = genius\",\"token\":10025,\"answer\":\"refused\"," +
            "\"reason\":\"no-clause\",\"member\":\"HasTrait\",\"repeat\":\"same\"," +
            "\"loc\":\"probe:1@-\",\"src\":\"engine-dispatch\"}\n";
        string answersHash = CorpusLoader.Hash(Utf8.GetBytes(body));

        Check(!File.Exists(Path.Combine(directory, name)) &&
              !File.Exists(Path.Combine(directory, markerName)),
            "a corpus without the optional answers family is the committed shape");

        string copy = Copy(directory);
        try
        {
            string headerHash = CorpusLoader.Hash(File.ReadAllBytes(Path.Combine(copy, "header.json")));
            Write(copy, name, body);
            Write(copy, markerName,
                "{\"header_sha256\":\"" + headerHash + "\",\"answers\":{\"file\":\"answers.jsonl\"," +
                "\"rows\":2,\"sha256\":\"" + answersHash + "\"}}\n");

            if (!TryRead(copy, out Corpus corpus, out string refusal))
            {
                Check(false, "the reader accepts a corpus whose answers.COMPLETE names its header: " + refusal);
                return;
            }
            CorpusFile? file = corpus.Files.FirstOrDefault(f => f.Name == name);
            Check(file != null, "the reader lists answers.jsonl from answers.COMPLETE");
            Check(file != null && file.Kind == "answers", "answers.jsonl is read as the answers family");
            Check(file != null && file.Rows.Count == 2, "answers.jsonl is parsed row by row");
            Check(file != null && file.HeaderRows == 2 && file.ActualSha256 == file.HeaderSha256,
                "answers.jsonl's rows and hash are checked against the marker");

            Check(Complete(corpus).Count == 0 && FileHashes(corpus).Count == 0 &&
                  FileRows(corpus).Count == 0 && TotalRows(corpus).Count == 0,
                "the corpus's own rules still hold beside the optional family");

            File.Delete(Path.Combine(copy, name));
            if (!TryRead(copy, out Corpus missing, out string missingRefusal))
            {
                Check(false, "a corpus whose marked answers.jsonl is absent still loads for the rule: " +
                    missingRefusal);
                return;
            }
            List<string> bad = FileHashes(missing);
            Check(bad.Any(text => text.Contains(name, StringComparison.Ordinal) &&
                                  text.Contains("absent", StringComparison.Ordinal)),
                "a marker that names answers.jsonl without the file is refused");
        }
        finally
        {
            Discard(copy);
        }

        CheckRefusal("a copy whose answers.COMPLETE names another header is refused", directory,
            "answers.COMPLETE names header",
            copy =>
            {
                Write(copy, name, body);
                Write(copy, markerName,
                    "{\"header_sha256\":\"" + new string('0', 64) +
                    "\",\"answers\":{\"file\":\"answers.jsonl\",\"rows\":2,\"sha256\":\"" +
                    answersHash + "\"}}\n");
            });
    }

    /// <summary>The four rules of the offline replay as tests: each rule holds on the committed corpus, and each corruption is proved red with a line naming the row that broke it.</summary>
    private static void CheckFixtureRules(string directory, Corpus corpus)
    {
        string bases = ManifestPath();

        Check(HeaderMatchesBuild(corpus).Count == 0,
            "rule 1: the header names the pinned 3.3.3 build, the dist and the runtime");
        CheckInvariant("rule 1: a header that names another build is refused", HeaderMatchesBuild, corpus,
            ("flips the build hash", dir => EditHeader(dir, header =>
                header["build"]!.AsObject()["sha256"] = "3b7d1f04" + new string('0', 56)),
                "build.sha256 is 3b7d1f040000..."));

        Check(Identity(corpus).Count == 0, "rule 2: ids and ordinals round-trip");
        CheckInvariant("rule 2: a swapped ordinal is refused", Identity, corpus,
            ("swaps two religion ordinals", SwapReligionOrds, "has id 2 at slot 3"));

        Check(Manifest(corpus, bases).Count == 0,
            "rule 3: every element kind the corpus holds exists in the manifest, and every " +
            "scope-link row has a corpus row");
        CheckManifestDangling(corpus, bases);
    }

    /// <summary>Rule 3's red case: a copy of the manifest with one producer row flipped to scope-link claims a runtime path for a kind the corpus does not hold.</summary>
    private static void CheckManifestDangling(Corpus corpus, string bases)
    {
        string folder = Path.Combine(Path.GetTempPath(), "ck2net-bases-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(folder);
        string copy = Path.Combine(folder, "bases.csv");
        try
        {
            string[] lines = File.ReadAllLines(bases, Encoding.UTF8);
            int at = Array.FindIndex(lines, line => line.StartsWith("dynasty,", StringComparison.Ordinal));
            if (at < 0)
            {
                Check(false, "bases.csv carries the dynasty row this check flips");
                return;
            }

            // entity,base,shape,engine_class,content_kind,save,save_evidence,size,id_offset,producer,...
            string[] cells = lines[at].Split(',');
            const int producer = 9;
            if (cells.Length <= producer)
            {
                Check(false, "bases.csv's dynasty row is too short to carry a producer cell");
                return;
            }
            cells[producer] = "scope-link";
            lines[at] = string.Join(",", cells);
            File.WriteAllLines(copy, lines, Utf8);

            CheckRefused("rule 3: a manifest row pointing at a kind the corpus does not hold is refused",
                Manifest(corpus, copy),
                "bases.csv#L" + (at + 1) + " (dynasty) claims a runtime path");
        }
        finally
        {
            Directory.Delete(folder, recursive: true);
        }
    }

    private static void SwapReligionOrds(string directory) =>
        RewriteRows(directory, "census-religion.jsonl", lines =>
        {
            long first = RowOrd(lines[2]);
            long second = RowOrd(lines[3]);
            lines[2] = EditRow(lines[2], row => row["ord"] = second);
            lines[3] = EditRow(lines[3], row => row["ord"] = first);
            return lines;
        });

    /// <summary>The offline replay behind --fixture: read one corpus directory (or its header.json) and hold it to the three rules that need no engine.</summary>
    internal static int RunFixture(string? target)
    {
        if (string.IsNullOrEmpty(target))
        {
            Console.Error.WriteLine(
                "usage: dotnet run --project ck2net/Surface -c Release -- --fixture <corpus-directory>");
            return 2;
        }

        string directory;
        if (Directory.Exists(target))
            directory = Path.GetFullPath(target);
        else if (File.Exists(target) &&
                 string.Equals(Path.GetFileName(target), "header.json", StringComparison.OrdinalIgnoreCase))
            directory = Path.GetDirectoryName(Path.GetFullPath(target))!;
        else
        {
            Console.Error.WriteLine("fixture: " + target + " is neither a corpus directory nor a header.json");
            return 2;
        }

        if (!TryRead(directory, out Corpus corpus, out string refusal))
        {
            Console.Error.WriteLine("oracle: refused " + Path.GetFileName(directory) + ": " + refusal);
            return 2;
        }

        Console.WriteLine($"fixture {Path.GetFileName(directory)}: {corpus.Files.Count} files, {corpus.TotalRows} rows");

        List<string> header = HeaderMatchesBuild(corpus);
        if (header.Count > 0)
        {
            Console.Error.WriteLine("oracle: refused " + Path.GetFileName(directory) + ": " + header[0]);
            return 2;
        }
        Console.WriteLine("  ok    rule 1: the header names the pinned build, dist and runtime");

        int failures = Emit("rule 2: ids and ordinals round-trip", Identity(corpus));
        failures += Emit("rule 3: the manifest and the corpus name the same element kinds",
            Manifest(corpus, ManifestPath()));

        Console.WriteLine(failures == 0 ? "fixture: ok" : "fixture: " + failures + " failure(s)");
        return failures == 0 ? 0 : 1;
    }

    private static int Emit(string rule, List<string> violations)
    {
        if (violations.Count == 0)
        {
            Console.WriteLine("  ok    " + rule);
            return 0;
        }

        foreach (string violation in violations)
            Console.WriteLine("  FAIL  " + rule + ": " + violation);
        return violations.Count;
    }

    /// <summary>One manifest row: its 1-based line for a refusal, and its named cells.</summary>
    private sealed class CsvRow
    {
        internal int Line;
        internal readonly Dictionary<string, string> Cells = new Dictionary<string, string>(StringComparer.Ordinal);

        internal string Get(string column) =>
            Cells.TryGetValue(column, out string? value) ? value : string.Empty;
    }

    private static List<CsvRow> ReadCsv(string path)
    {
        string[] lines = File.ReadAllLines(path, Encoding.UTF8);
        var rows = new List<CsvRow>();
        if (lines.Length == 0)
            return rows;

        string[] head = SplitCsv(lines[0]);
        for (int i = 1; i < lines.Length; i++)
        {
            if (lines[i].Trim().Length == 0)
                continue;
            string[] cells = SplitCsv(lines[i]);
            var row = new CsvRow { Line = i + 1 };
            for (int c = 0; c < head.Length && c < cells.Length; c++)
                row.Cells[head[c]] = cells[c];
            rows.Add(row);
        }
        return rows;
    }

    /// <summary>One CSV line's cells; every field that holds a comma is quoted.</summary>
    private static string[] SplitCsv(string line)
    {
        var cells = new List<string>();
        var cell = new StringBuilder();
        bool quoted = false;
        for (int i = 0; i < line.Length; i++)
        {
            char c = line[i];
            if (quoted)
            {
                if (c != '"')
                    cell.Append(c);
                else if (i + 1 < line.Length && line[i + 1] == '"')
                {
                    cell.Append('"');
                    i++;
                }
                else
                    quoted = false;
            }
            else if (c == '"')
                quoted = true;
            else if (c == ',')
            {
                cells.Add(cell.ToString());
                cell.Clear();
            }
            else
                cell.Append(c);
        }

        cells.Add(cell.ToString());
        return cells.ToArray();
    }

    private static void Check(bool condition, string what)
    {
        if (condition)
        {
            Console.WriteLine($"  ok    {what}");
            return;
        }

        _failures++;
        Console.WriteLine($"  FAIL  {what}");
    }
}
