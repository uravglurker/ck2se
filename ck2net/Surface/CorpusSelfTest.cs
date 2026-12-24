using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.Json.Nodes;

namespace Ck2Net.Surface;

/// <summary>The committed corpus harness: one snapshot of one world, imported byte-for-byte under ck2net/test/corpus/.</summary>
internal static partial class CorpusSelfTest
{
    private const string FixtureName = "save-5a17f1c7e000";

    private const string PinnedBuildSha256 = "a0cc8e92287ac900b0552f5cca20df5acedf4773244923a77b15bcdbe143b13d";
    private const string PinnedAlSha256 = "5027da757a3eb9630755d9901039dea9898243012af3362a17f68411dc438328";
    private const long PinnedRuntime = 50529024;

    private static readonly string[] CensusKinds = { "character", "title", "province", "religion", "culture" };

    private static readonly string[] DeclaredSrc = { "object-read", "engine-dispatch" };

    // The two reasons a name is null, and which kinds may say which.
    private const string NameStates =
        "\"unreadable\" (the read failed) for any kind with a name, or \"no-title\" " +
        "(the record owns no CTitle) for a title only";

    private static readonly Dictionary<string, string> Registries = new Dictionary<string, string>(StringComparer.Ordinal)
    {
        ["character"] = "world+0x100[",
        ["province"] = "world+0x278[",
        ["title"] = "titlepool[",
        ["religion"] = "religions+0x28[",
        ["culture"] = "cultures:g",
    };

    private static readonly UTF8Encoding Utf8 = new UTF8Encoding(false);

    private static int _failures;

    internal static int Run()
    {
        string directory = Path.Combine(RepoRoot(), "ck2net", "test", "corpus", FixtureName);
        if (!Directory.Exists(directory))
        {
            Console.WriteLine("  FAIL  the committed corpus fixture is missing at " + directory);
            Console.WriteLine("corpus self-test: 1 failure(s)");
            return 1;
        }

        if (!TryRead(directory, out Corpus corpus, out string refusal))
        {
            Console.WriteLine("  FAIL  the committed corpus is refused: " + refusal);
            Console.WriteLine("corpus self-test: 1 failure(s)");
            return 1;
        }

        Console.WriteLine($"  corpus {FixtureName}: {corpus.Files.Count} files, {corpus.TotalRows} rows");
        NoteTitleShape(corpus);

        CheckFormat(directory);
        CheckBrokenHeader(directory);
        CheckBrokenHeaderEncoding(directory);
        CheckChecks(directory, corpus);
        CheckComplete(corpus);
        CheckProvenance(corpus);
        CheckFileHashes(corpus);
        CheckFileRows(corpus);
        CheckTotalRows(corpus);
        CheckUniqueIds(corpus);
        CheckProvinceIds(corpus);
        CheckReligionIds(corpus);
        CheckTitleIdentity(corpus);
        CheckTitleShapes(directory, corpus);
        CheckSrc(corpus);
        CheckLoc(corpus);
        CheckRowShape(corpus);
        CheckAnswersFamily(directory);
        CheckFixtureRules(directory, corpus);

        Console.WriteLine(_failures == 0
            ? "corpus self-test: ok"
            : $"corpus self-test: {_failures} failure(s)");
        return _failures == 0 ? 0 : 1;
    }

    /// <summary>The reader reads one format.</summary>
    private static void CheckFormat(string directory) =>
        CheckRefusal("a copy that says format 2 is refused", directory,
            "header.json format is 2, this reader reads format 1",
            copy => EditHeader(copy, header => header["format"] = 2));

    /// <summary>A header that does not parse is a refusal on one line, not a stack trace out of Main: the committed fixture is read through the same TryRead.</summary>
    private static void CheckBrokenHeader(string directory) =>
        CheckRefusal("a copy whose header.json is not JSON is refused", directory,
            "header.json is not JSON",
            copy => Write(copy, "header.json", "{\"format\":1,\n"));

    /// <summary>A byte that is not UTF-8 fails in the decoder, which throws DecoderFallbackException - not a JsonException, so the catch around the parse does not see it.</summary>
    private static void CheckBrokenHeaderEncoding(string directory) =>
        CheckRefusal("a copy whose header.json is not UTF-8 is refused", directory,
            "header.json is not UTF-8",
            copy => File.WriteAllBytes(Path.Combine(copy, "header.json"),
                new byte[] { (byte)'{', (byte)'"', 0xFF, (byte)'"', (byte)':', (byte)'1', (byte)'}' }));

    /// <summary>The dump's own agreement checks.</summary>
    private static void CheckChecks(string directory, Corpus corpus)
    {
        CorpusFile? titles = corpus.Files.Find(file =>
            string.Equals(file.Kind, "title", StringComparison.Ordinal));
        long rows = titles?.HeaderRows ?? 0;

        Check(!corpus.Checks.ContainsKey(CorpusLoader.TitleIdWordsCheck),
            "the committed snapshot predates header checks: title id words are not checked, not passed");

        CheckRefusal("a copy whose title_id_words.agree is short of its rows is refused", directory,
            "checks.title_id_words.agree is " + (rows - 1) + ", census-title.jsonl is declared with " + rows,
            copy => EditHeader(copy, header => SetTitleCheck(header, rows, rows - 1)));

        string accepted = Copy(directory);
        try
        {
            EditHeader(accepted, header => SetTitleCheck(header, rows, rows));
            bool read = TryRead(accepted, out Corpus checkedCorpus, out string refusal);
            Check(read, "a copy whose title_id_words.agree is its row count is read" +
                (read ? string.Empty : " - " + refusal));
            Check(read && checkedCorpus.Checks.TryGetValue(CorpusLoader.TitleIdWordsCheck, out CorpusCheck? check) &&
                  check.Compared == rows && check.Agree == rows,
                "the reader carries the check it validated, compared and agreed");
        }
        finally
        {
            Discard(accepted);
        }
    }

    private static void SetTitleCheck(JsonObject header, long compared, long agree) =>
        header["checks"] = new JsonObject
        {
            [CorpusLoader.TitleIdWordsCheck] = new JsonObject
            {
                ["compared"] = compared,
                ["agree"] = agree,
            },
        };

    /// <summary>COMPLETE is the whole-corpus proof: it names the header's own sha256.</summary>
    private static void CheckComplete(Corpus corpus) =>
        CheckInvariant("COMPLETE names header.json's sha256", Complete, corpus,
            ("names another hash", dir => Write(dir, "COMPLETE", new string('0', 64) + "\n"),
                "COMPLETE names 000000000000"),
            ("deletes the marker", dir => File.Delete(Path.Combine(dir, "COMPLETE")),
                "COMPLETE is missing"));

    /// <summary>What the corpus is evidence of: the pinned build and dist, the runtime word, the save it was taken on, and the census family only.</summary>
    private static void CheckProvenance(Corpus corpus) =>
        CheckInvariant("the header pins the 3.3.3 build, the dist, the runtime and the save", Provenance, corpus,
            ("renames the save the folder is keyed by", dir => EditHeader(dir, header =>
                header["save"]!.AsObject()["sha256"] = "0123456789ab" + new string('0', 52)),
                "the save hash keys save-0123456789ab"));

    /// <summary>Every file, and only the declared files, hash to what the header says.</summary>
    private static void CheckFileHashes(Corpus corpus) =>
        CheckInvariant("every census file's sha256 matches header.json", FileHashes, corpus,
            ("changes a row's bytes", dir => Write(dir, "census-province.jsonl",
                File.ReadAllText(Path.Combine(dir, "census-province.jsonl"), Encoding.UTF8)
                    .Replace("\"ord\":1,", "\"ord\": 1,")),
                "census-province.jsonl hashes to"),
            ("adds a census file the header does not name", dir => Write(dir, "census-extra.jsonl", "{\"ord\":0}\n"),
                "census-extra.jsonl is on disk but header.json does not name it"));

    /// <summary>Each file's line count is the count the header claims, which is what a reader trusts.</summary>
    private static void CheckFileRows(Corpus corpus) =>
        CheckInvariant("every census file's row count matches header.json", FileRows, corpus,
            ("drops one row and re-signs", DropOneRow, "census-religion.jsonl holds"));

    /// <summary>The header's own arithmetic: total_rows is the sum of the file counts, and the world block's three counts are those same rows - a dump cannot claim a world it did not read.</summary>
    private static void CheckTotalRows(Corpus corpus) =>
        CheckInvariant("total_rows and the world counts add up", TotalRows, corpus,
            ("raises total_rows by one", dir => EditHeader(dir,
                header => header["total_rows"] = (CorpusLoader.Number(header, "total_rows") ?? 0) + 1),
                "total_rows is 29424"),
            ("raises world.characters by one", dir => EditHeader(dir, header =>
            {
                JsonObject world = header["world"] as JsonObject ?? throw new InvalidOperationException("no world block");
                world["characters"] = (CorpusLoader.Number(world, "characters") ?? 0) + 1;
            }), "world.characters is 19478"));

    /// <summary>One row per entity: an id repeated is either a duplicate row or a walk that read the same object twice.</summary>
    private static void CheckUniqueIds(Corpus corpus) =>
        CheckInvariant("ids are unique per kind (a culture's name is its identity)", UniqueIds, corpus,
            ("repeats a character id", RepeatACharacterId, "repeats character id"));

    /// <summary>A province's slot is its id: index 0 is reserved and the ids run 1..N with no gap.</summary>
    private static void CheckProvinceIds(Corpus corpus) =>
        CheckInvariant("province ids are dense 1..N and equal their slot", ProvinceIds, corpus,
            ("moves one province id out of range", dir => RewriteRows(directory: dir, "census-province.jsonl", lines =>
            {
                int at = IndexOfId(lines, 1000);
                return Replace(lines, at, EditRow(lines[at], row => row["id"] = 3000));
            }), "province id 1000 is missing"));

    /// <summary>A religion's ordinal indexes the flat list: ids run 0..N-1 with no gap.</summary>
    private static void CheckReligionIds(Corpus corpus) =>
        CheckInvariant("religion ids are dense 0..N-1 and equal their slot", ReligionIds, corpus,
            ("moves one religion id out of range", dir => RewriteRows(directory: dir, "census-religion.jsonl", lines =>
            {
                int at = IndexOfId(lines, 50);
                return Replace(lines, at, EditRow(lines[at], row => row["id"] = 150));
            }), "religion id 50 is missing"));

    /// <summary>A title's identity is its pool slot (ord): the index the pool walk emits, unique, non-negative and ascending, and not necessarily dense.</summary>
    private static void CheckTitleIdentity(Corpus corpus) =>
        CheckInvariant("title ords are the pool slots as written: unique, ascending, id = slot when read",
            TitleIdentity, corpus,
            ("repeats a title ordinal", dir => RewriteRows(directory: dir, "census-title.jsonl", lines =>
            {
                long ord = RowOrd(lines[1]);
                return Replace(lines, 0, EditRow(lines[0], row => row["ord"] = ord));
            }), "repeats title ordinal"),
            ("puts two title ords out of ascending order", dir => RewriteRows(directory: dir, "census-title.jsonl", lines =>
            {
                long first = RowOrd(lines[0]);
                long second = RowOrd(lines[1]);
                lines[0] = EditRow(lines[0], row => row["ord"] = second);
                lines[1] = EditRow(lines[1], row => row["ord"] = first);
                return lines;
            }), "ordinal 0 follows 1"),
            ("gives two titles the same readable id", dir => RewriteRows(directory: dir, "census-title.jsonl", lines =>
            {
                lines[0] = EditRow(lines[0], row => row["id"] = 77);
                lines[1] = EditRow(lines[1], row => row["id"] = 77);
                return lines;
            }), "repeats title id 77"),
            ("leaves one legacy id 0 in a dump that read its ids", dir => RewriteRows(directory: dir, "census-title.jsonl", lines =>
            {
                for (int i = 0; i < lines.Count; i++)
                {
                    long ord = RowOrd(lines[i]);
                    lines[i] = EditRow(lines[i], row => row["id"] = ord);
                }
                lines[77] = EditRow(lines[77], row => row["id"] = 0);
                return lines;
            }), "has id 0 at slot 77"));

    /// <summary>A census row is a read off the engine's container, so its src is object-read; the closed set is asserted first, because a typo must not pass as a kind.</summary>
    private static void CheckSrc(Corpus corpus) =>
        CheckInvariant("every row's src is a declared value, and a census row is object-read", Src, corpus,
            ("writes an undeclared src", dir => RewriteRows(directory: dir, "census-character.jsonl", lines =>
                Replace(lines, 0, EditRow(lines[0], row => row["src"] = "hand-edit"))), "src hand-edit"),
            ("claims a census row came from engine dispatch", dir => RewriteRows(directory: dir, "census-character.jsonl", lines =>
                Replace(lines, 0, EditRow(lines[0], row => row["src"] = "engine-dispatch"))),
                "is a census row with src engine-dispatch"));

    /// <summary>Every row carries a locator that names its registry and the slot it was read from, so a broken row can be pointed at without a second file.</summary>
    private static void CheckLoc(Corpus corpus) =>
        CheckInvariant("every loc names its registry and the slot the row was read from", Loc, corpus,
            ("empties a loc", dir => RewriteRows(directory: dir, "census-religion.jsonl", lines =>
                Replace(lines, 0, EditRow(lines[0], row => row["loc"] = string.Empty))), "has an empty loc"),
            ("moves a loc's ordinal off the row", dir => RewriteRows(directory: dir, "census-title.jsonl", lines =>
                Replace(lines, 0, EditRow(lines[0], row => row["loc"] = "titlepool[" + (RowOrd(lines[0]) + 1) + "]"))),
                "names ordinal"));

    /// <summary>Reads a corpus directory, or returns the loader's one-line reason it is not one.</summary>
    private static bool TryRead(string directory, out Corpus corpus, out string refusal)
    {
        try
        {
            corpus = CorpusLoader.Read(directory);
            refusal = string.Empty;
            return true;
        }
        catch (CorpusException error)
        {
            corpus = new Corpus { Directory = directory };
            refusal = error.Message;
            return false;
        }
    }

    /// <summary>A temporary copy that keeps the fixture's own folder name: the world key is the folder.</summary>
    private static string Copy(string source)
    {
        string target = Path.Combine(Path.GetTempPath(),
            "ck2net-corpus-" + Guid.NewGuid().ToString("N"), Path.GetFileName(source));
        Directory.CreateDirectory(target);
        foreach (string path in Directory.EnumerateFiles(source))
            File.Copy(path, Path.Combine(target, Path.GetFileName(path)));
        return target;
    }

    /// <summary>The copy's parent is the unique directory Copy made, not a corpus.</summary>
    private static void Discard(string copy) =>
        Directory.Delete(Path.GetDirectoryName(copy)!, recursive: true);

    private static void DropOneRow(string directory)
    {
        const string name = "census-religion.jsonl";
        var lines = new List<string>(File.ReadAllLines(Path.Combine(directory, name), Encoding.UTF8));
        lines.RemoveAt(lines.Count - 1);
        Write(directory, name, string.Join("\n", lines) + "\n");
        Resign(directory, name);
    }

    private static void RepeatACharacterId(string directory) =>
        RewriteRows(directory, "census-character.jsonl", lines =>
        {
            long id = RowId(lines[1]);
            return Replace(lines, 0, EditRow(lines[0], row => row["id"] = id));
        });

    /// <summary>Rewrites a row file and re-signs the copy: header.json's hash for that file and COMPLETE are recomputed, so the only thing still wrong is the rule under test.</summary>
    private static void RewriteRows(string directory, string name, Func<List<string>, List<string>> edit)
    {
        string path = Path.Combine(directory, name);
        var lines = new List<string>(File.ReadAllLines(path, Encoding.UTF8));
        Write(directory, name, string.Join("\n", edit(lines)) + "\n");
        Resign(directory, name);
    }

    private static void Resign(string directory, string name)
    {
        JsonObject header = LoadHeader(directory);
        if (header["files"] is JsonArray files)
        {
            foreach (JsonNode? node in files)
            {
                if (node is JsonObject entry &&
                    string.Equals(CorpusLoader.Text(entry, "name"), name, StringComparison.Ordinal))
                {
                    entry["sha256"] = CorpusLoader.Hash(File.ReadAllBytes(Path.Combine(directory, name)));
                }
            }
        }
        SaveHeader(directory, header);
    }

    private static void EditHeader(string directory, Action<JsonObject> edit)
    {
        JsonObject header = LoadHeader(directory);
        edit(header);
        SaveHeader(directory, header);
    }

    private static JsonObject LoadHeader(string directory) =>
        JsonNode.Parse(File.ReadAllText(Path.Combine(directory, "header.json"), Encoding.UTF8)) as JsonObject ??
        throw new InvalidOperationException("header.json is not an object");

    private static void SaveHeader(string directory, JsonObject header)
    {
        string path = Path.Combine(directory, "header.json");
        Write(directory, "header.json", header.ToJsonString());
        Write(directory, "COMPLETE", CorpusLoader.Hash(File.ReadAllBytes(path)) + "\n");
    }

    private static string EditRow(string line, Action<JsonObject> edit)
    {
        JsonObject row = JsonNode.Parse(line) as JsonObject ??
            throw new InvalidOperationException("a row is not an object: " + line);
        edit(row);
        return row.ToJsonString();
    }

    private static long RowId(string line)
    {
        JsonObject row = JsonNode.Parse(line) as JsonObject ??
            throw new InvalidOperationException("a row is not an object: " + line);
        return CorpusLoader.Number(row, "id") ?? throw new InvalidOperationException("a row carries no id: " + line);
    }

    private static long RowOrd(string line)
    {
        JsonObject row = JsonNode.Parse(line) as JsonObject ??
            throw new InvalidOperationException("a row is not an object: " + line);
        return CorpusLoader.Number(row, "ord") ?? throw new InvalidOperationException("a row carries no ord: " + line);
    }

    private static int IndexOfId(List<string> lines, long id)
    {
        int at = lines.FindIndex(line => RowId(line) == id);
        if (at < 0)
            throw new InvalidOperationException("no row carries id " + id);
        return at;
    }

    private static List<string> Replace(List<string> lines, int at, string line)
    {
        lines[at] = line;
        return lines;
    }

    private static void Write(string directory, string name, string text) =>
        File.WriteAllText(Path.Combine(directory, name), text, Utf8);

    private static List<CorpusRow> Rows(Corpus corpus, string kind)
    {
        foreach (CorpusFile file in corpus.Files)
            if (string.Equals(file.Kind, kind, StringComparison.Ordinal))
                return file.Rows;
        return new List<CorpusRow>();
    }

    private static string Short(string hash) => hash.Length <= 12 ? hash : hash[..12] + "...";

    private static string Detail(List<string> violations) =>
        violations.Count == 0 ? string.Empty : " - " + string.Join("; ", violations.Take(3));
}
