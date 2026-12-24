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
    /// <summary>The name and name_state pair: a name that could not be read is null with the reason beside it, and a name that was read carries no state.</summary>
    private static void CheckRowShape(Corpus corpus) =>
        CheckInvariant("a null name carries name_state, a read name carries none", RowShape, corpus,
            ("blanks a religion name without a state", dir => RewriteRows(directory: dir, "census-religion.jsonl", lines =>
                Replace(lines, 0, EditRow(lines[0], row => row["name"] = null))), "has a null name and no name_state"),
            ("adds a state to a row that has a name", dir => RewriteRows(directory: dir, "census-religion.jsonl", lines =>
                Replace(lines, 1, EditRow(lines[1], row => row["name_state"] = "unreadable"))),
                "has a name and a name_state"),
            ("writes a name_state the dumper never writes", dir => RewriteRows(directory: dir, "census-title.jsonl", lines =>
                Replace(lines, 3, EditRow(lines[3], row =>
                {
                    row["name"] = null;
                    row["name_state"] = "missing";
                }))), "has name_state missing"),
            ("says no-title on a kind that has no title record", dir => RewriteRows(directory: dir, "census-religion.jsonl", lines =>
                Replace(lines, 0, EditRow(lines[0], row =>
                {
                    row["name"] = null;
                    row["name_state"] = "no-title";
                }))), "has name_state no-title"));

    private static List<string> Complete(Corpus corpus)
    {
        var bad = new List<string>();
        if (corpus.Complete.Length == 0)
            bad.Add("COMPLETE is missing");
        else if (!string.Equals(corpus.Complete, corpus.HeaderSha256, StringComparison.Ordinal))
            bad.Add("COMPLETE names " + Short(corpus.Complete) + ", header.json hashes to " + Short(corpus.HeaderSha256));
        return bad;
    }

    /// <summary>Rule 1 of the offline replay: the header names the build, the dist and the runtime this reader was built for.</summary>
    private static List<string> HeaderMatchesBuild(Corpus corpus)
    {
        var bad = new List<string>();
        JsonObject build = corpus.Header["build"] as JsonObject ?? new JsonObject();
        if (CorpusLoader.Number(build, "size") != 24236024)
            bad.Add("build.size is " + CorpusLoader.Number(build, "size") + ", the pinned 3.3.3 binary is 24236024");
        if (!string.Equals(CorpusLoader.Text(build, "sha256"), PinnedBuildSha256, StringComparison.Ordinal))
            bad.Add("build.sha256 is " + Short(CorpusLoader.Text(build, "sha256") ?? "missing") + ", not the pinned 3.3.3 binary");

        JsonObject al = corpus.Header["ck2al"] as JsonObject ?? new JsonObject();
        if (CorpusLoader.Number(al, "format") != 1)
            bad.Add("ck2al.format is " + (CorpusLoader.Number(al, "format")?.ToString() ?? "missing") + ", this reader reads dist format 1");
        if (!string.Equals(CorpusLoader.Text(al, "bin"), "ck2al-3-3-3-0.bin", StringComparison.Ordinal))
            bad.Add("ck2al.bin is " + (CorpusLoader.Text(al, "bin") ?? "missing") + ", not ck2al-3-3-3-0.bin");
        if (!string.Equals(CorpusLoader.Text(al, "sha256"), PinnedAlSha256, StringComparison.Ordinal))
            bad.Add("ck2al.sha256 is " + Short(CorpusLoader.Text(al, "sha256") ?? "missing") + ", not the pinned dist");

        if (CorpusLoader.Number(corpus.Header, "runtime") != PinnedRuntime)
            bad.Add("runtime is " + CorpusLoader.Number(corpus.Header, "runtime") + ", not 0x03030300");
        return bad;
    }

    private static List<string> Provenance(Corpus corpus)
    {
        var bad = new List<string>(HeaderMatchesBuild(corpus));

        JsonObject save = corpus.Header["save"] as JsonObject ?? new JsonObject();
        string sha256 = CorpusLoader.Text(save, "sha256") ?? string.Empty;
        if (string.IsNullOrEmpty(CorpusLoader.Text(save, "name")))
            bad.Add("save.name is empty: the header names no save");
        if (sha256.Length < 12)
            bad.Add("save.sha256 is " + Short(sha256) + ", too short to key a folder");
        else if (!string.Equals(Path.GetFileName(corpus.Directory), "save-" + sha256[..12], StringComparison.Ordinal))
            bad.Add("the folder is " + Path.GetFileName(corpus.Directory) + ", the save hash keys save-" + sha256[..12]);

        JsonObject mods = corpus.Header["mods"] as JsonObject ?? new JsonObject();
        if (mods["ordered"] is not JsonArray ordered)
            bad.Add("mods.ordered is missing");
        else if (ordered.Count != 0)
            bad.Add("mods.ordered lists " + ordered.Count + " mod(s); this snapshot was taken with none");

        foreach (string kind in CensusKinds)
            if (!corpus.Files.Any(file => string.Equals(file.Kind, kind, StringComparison.Ordinal)))
                bad.Add("no census-" + kind + ".jsonl is listed");
        foreach (CorpusFile file in corpus.Files)
            if (!CensusKinds.Contains(file.Kind, StringComparer.Ordinal) && file.Kind != "answers")
                bad.Add(file.Name + " is not a census file: this snapshot holds the census family only");
        return bad;
    }

    private static List<string> FileHashes(Corpus corpus)
    {
        var bad = new List<string>();
        foreach (CorpusFile file in corpus.Files)
        {
            if (!file.Present)
            {
                bad.Add(file.Name + " is declared by " + (string.Equals(file.Kind, "answers", StringComparison.Ordinal) ? "answers.COMPLETE" : "header.json") + " but absent");
                continue;
            }
            if (!string.Equals(file.ActualSha256, file.HeaderSha256, StringComparison.Ordinal))
                bad.Add(file.Name + " hashes to " + Short(file.ActualSha256) + ", header.json names " + Short(file.HeaderSha256));
        }
        foreach (string path in Directory.EnumerateFiles(corpus.Directory, "*.jsonl"))
        {
            string name = Path.GetFileName(path);
            if (string.Equals(name, CorpusLoader.AnswersFileName, StringComparison.Ordinal))
                continue;
            if (!corpus.Files.Any(file => string.Equals(file.Name, name, StringComparison.Ordinal)))
                bad.Add(name + " is on disk but header.json does not name it");
        }
        return bad;
    }

    private static List<string> FileRows(Corpus corpus)
    {
        var bad = new List<string>();
        foreach (CorpusFile file in corpus.Files)
        {
            if (!file.Present)
                continue;
            if (file.Rows.Count != file.HeaderRows)
                bad.Add(file.Name + " holds " + file.Rows.Count + " rows, header.json names " + file.HeaderRows);
        }
        return bad;
    }

    private static List<string> TotalRows(Corpus corpus)
    {
        var bad = new List<string>();
        List<CorpusFile> declared = corpus.Files
            .Where(file => !string.Equals(file.Kind, "answers", StringComparison.Ordinal))
            .ToList();
        long claimed = declared.Sum(file => file.HeaderRows);
        long onDisk = declared.Where(file => file.Present).Sum(file => (long)file.Rows.Count);
        if (corpus.TotalRows != claimed)
            bad.Add("total_rows is " + corpus.TotalRows + ", the file counts add up to " + claimed);
        if (corpus.TotalRows != onDisk)
            bad.Add("total_rows is " + corpus.TotalRows + ", the files hold " + onDisk + " rows");

        JsonObject world = corpus.Header["world"] as JsonObject ?? new JsonObject();
        WorldCount(bad, world, "characters", Rows(corpus, "character").Count);
        WorldCount(bad, world, "provinces", Rows(corpus, "province").Count);
        WorldCount(bad, world, "titles", Rows(corpus, "title").Count);
        return bad;
    }

    private static void WorldCount(List<string> bad, JsonObject world, string member, int rows)
    {
        long? claimed = CorpusLoader.Number(world, member);
        if (claimed != rows)
            bad.Add("world." + member + " is " + claimed + ", the census holds " + rows + " rows");
    }

    private static List<string> UniqueIds(Corpus corpus)
    {
        var bad = new List<string>();
        foreach (string kind in new[] { "character", "province", "religion" })
        {
            var seen = new HashSet<long>();
            foreach (CorpusRow row in Rows(corpus, kind))
            {
                if (row.Id is not long id)
                {
                    bad.Add(row.At + " has no id");
                    continue;
                }
                if (!seen.Add(id))
                    bad.Add(row.At + " repeats " + kind + " id " + id);
            }
        }

        var names = new HashSet<string>(StringComparer.Ordinal);
        foreach (CorpusRow row in Rows(corpus, "culture"))
        {
            if (string.IsNullOrEmpty(row.Name))
            {
                bad.Add(row.At + " has no culture name");
                continue;
            }
            if (!names.Add(row.Name))
                bad.Add(row.At + " repeats culture name " + row.Name);
        }
        return bad;
    }

    private static List<string> ProvinceIds(Corpus corpus)
    {
        List<CorpusRow> rows = Rows(corpus, "province");
        var bad = new List<string>();
        var ids = new HashSet<long>();
        foreach (CorpusRow row in rows)
        {
            if (row.Id is not long id)
            {
                bad.Add(row.At + " has no id");
                continue;
            }
            ids.Add(id);
            if (id != row.Ord)
                bad.Add(row.At + " has id " + id + " at slot " + row.Ord);
        }
        for (long expected = 1; expected <= rows.Count; expected++)
            if (!ids.Contains(expected))
                bad.Add("province id " + expected + " is missing from 1.." + rows.Count);
        return bad;
    }

    private static List<string> ReligionIds(Corpus corpus)
    {
        List<CorpusRow> rows = Rows(corpus, "religion");
        var bad = new List<string>();
        var ids = new HashSet<long>();
        foreach (CorpusRow row in rows)
        {
            if (row.Id is not long id)
            {
                bad.Add(row.At + " has no id");
                continue;
            }
            ids.Add(id);
            if (id != row.Ord)
                bad.Add(row.At + " has id " + id + " at slot " + row.Ord);
        }
        for (long expected = 0; expected < rows.Count; expected++)
            if (!ids.Contains(expected))
                bad.Add("religion id " + expected + " is missing from 0.." + (rows.Count - 1));
        return bad;
    }

    private static List<string> TitleIdentity(Corpus corpus)
    {
        List<CorpusRow> rows = Rows(corpus, "title");
        var bad = new List<string>();
        var ords = new HashSet<long>();
        long previous = -1;
        foreach (CorpusRow row in rows)
        {
            if (row.Ord < 0)
            {
                bad.Add(row.At + " has negative ordinal " + row.Ord + ": a pool slot is an index");
                continue;
            }
            if (!ords.Add(row.Ord))
            {
                bad.Add(row.At + " repeats title ordinal " + row.Ord);
                continue;
            }
            if (row.Ord <= previous)
                bad.Add(row.At + " ordinal " + row.Ord + " follows " + previous +
                    ": the walk emits pool slots ascending, so a corpus in another order is not its output");
            previous = row.Ord;
        }

        var ids = new HashSet<long>();
        bool read = false;
        foreach (CorpusRow row in rows)
        {
            if (row.Id is not long id)
            {
                bad.Add(row.At + " carries no id member");
                continue;
            }
            if (id != 0)
                read = true;
        }
        if (!read)
            return bad;

        foreach (CorpusRow row in rows)
        {
            if (row.Id is not long id)
                continue;
            if (!ids.Add(id))
                bad.Add(row.At + " repeats title id " + id);
            if (id != row.Ord)
                bad.Add(row.At + " has id " + id + " at slot " + row.Ord +
                    ": a title's id is its pool slot, block*0x400 + slot");
        }
        return bad;
    }

    /// <summary>Rule 2 of the offline replay: every identity a row carries round-trips.</summary>
    private static List<string> Identity(Corpus corpus) =>
        UniqueIds(corpus)
            .Concat(ProvinceIds(corpus))
            .Concat(ReligionIds(corpus))
            .Concat(TitleIdentity(corpus))
            .Concat(Loc(corpus))
            .ToList();

    /// <summary>The manifest this checkout ships: one row per base element kind (ck2net/gen/base).</summary>
    private static string ManifestPath() =>
        Path.Combine(RepoRoot(), "ck2net", "gen", "base", "bases.csv");

    /// <summary>Rule 3 of the offline replay: the corpus and the base manifest name the same element kinds.</summary>
    private static List<string> Manifest(Corpus corpus, string basesPath)
    {
        var bad = new List<string>();
        if (!File.Exists(basesPath))
        {
            bad.Add("the base manifest is missing at " + basesPath);
            return bad;
        }

        List<CsvRow> rows = ReadCsv(basesPath);
        var declared = new HashSet<string>(rows.Select(row => row.Get("entity")), StringComparer.Ordinal);

        foreach (CorpusFile file in corpus.Files)
        {
            if (string.Equals(file.Kind, "answers", StringComparison.Ordinal))
                continue;
            if (!declared.Contains(file.Kind))
                bad.Add("corpus kind " + file.Kind + " has no row in ck2net/gen/base/bases.csv");
        }

        foreach (CsvRow row in rows)
        {
            if (!string.Equals(row.Get("producer"), "scope-link", StringComparison.Ordinal))
                continue;
            string entity = row.Get("entity");
            string kind = CorpusKindOf(entity);
            if (Rows(corpus, kind).Count == 0)
                bad.Add("bases.csv#L" + row.Line + " (" + entity + ") claims a runtime path, " +
                    "but the corpus has no " + kind + " rows");
        }

        string membersPath = Path.Combine(Path.GetDirectoryName(basesPath)!, "members.csv");
        if (File.Exists(membersPath))
        {
            var corpusKinds = new HashSet<string>(
                corpus.Files.Where(file => !string.Equals(file.Kind, "answers", StringComparison.Ordinal))
                    .Select(file => file.Kind), StringComparer.Ordinal);
            foreach (CsvRow row in ReadCsv(membersPath))
            {
                string path = row.Get("path");
                if (path.Length == 0)
                    continue;
                string entity = row.Get("entity");
                if (!declared.Contains(entity))
                    bad.Add("members.csv#L" + row.Line + " (" + entity + " " + row.Get("member") +
                        ") claims runtime path " + path + " for a kind no base declares");
                else if (corpusKinds.Contains(entity) && Rows(corpus, entity).Count == 0)
                    bad.Add("members.csv#L" + row.Line + " (" + entity + " " + row.Get("member") +
                        ") claims a runtime path, but the corpus has no " + entity + " rows");
            }
        }

        return bad;
    }

    /// <summary>A live handle's manifest entity is the registry the census kind reads.</summary>
    private static string CorpusKindOf(string entity) => entity switch
    {
        "culture_instance" => "culture",
        "religion_instance" => "religion",
        _ => entity,
    };

    /// <summary>Every rule this suite checks, as one list: the whole-corpus proof for a copy that is meant to be legal, rather than a single rule read in isolation.</summary>
    private static List<string> EveryRule(Corpus corpus) =>
        Complete(corpus)
            .Concat(Provenance(corpus))
            .Concat(FileHashes(corpus))
            .Concat(FileRows(corpus))
            .Concat(TotalRows(corpus))
            .Concat(Identity(corpus))
            .Concat(Src(corpus))
            .Concat(RowShape(corpus))
            .Concat(Manifest(corpus, ManifestPath()))
            .ToList();
}
