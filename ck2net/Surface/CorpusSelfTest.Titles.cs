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
    /// <summary>The shapes a title file may take, proved as whole corpora instead of as the single rule above.</summary>
    private static void CheckTitleShapes(string directory, Corpus fixture)
    {
        string read = Copy(directory);
        try
        {
            RewriteRows(read, "census-title.jsonl", lines =>
            {
                for (int i = 0; i < lines.Count; i++)
                {
                    long ord = RowOrd(lines[i]);
                    lines[i] = EditRow(lines[i], row => row["id"] = ord);
                }
                return lines;
            });
            List<string> violations = Violations(EveryRule, read);
            Check(violations.Count == 0,
                "a copy whose title ids are read (id = pool slot, slot 0 carrying 0) loads" + Detail(violations));
        }
        finally
        {
            Discard(read);
        }

        string preFix = Copy(directory);
        try
        {
            RewriteRows(preFix, "census-title.jsonl", lines =>
            {
                for (int i = 0; i < lines.Count; i++)
                {
                    lines[i] = EditRow(lines[i], row =>
                    {
                        row["id"] = 0;
                        row["name"] = null;
                        row["name_state"] = "unreadable";
                    });
                }
                return lines;
            });
            List<string> violations = Violations(EveryRule, preFix);
            Check(violations.Count == 0,
                "a copy in the first snapshot's shape (every title id 0, every name \"unreadable\") loads" +
                Detail(violations));
        }
        finally
        {
            Discard(preFix);
        }

        string noTitle = Copy(directory);
        try
        {
            const long unowned = 5;
            RewriteRows(noTitle, "census-title.jsonl", lines =>
            {
                for (int i = 0; i < lines.Count; i++)
                {
                    long ord = RowOrd(lines[i]);
                    lines[i] = EditRow(lines[i], row => row["id"] = ord);
                }
                int at = lines.FindIndex(line => RowOrd(line) == unowned);
                if (at < 0)
                    throw new InvalidOperationException("the fixture has no title at pool slot " + unowned);
                lines[at] = EditRow(lines[at], row =>
                {
                    row["name"] = null;
                    row["name_state"] = "no-title";
                });
                return lines;
            });
            List<string> violations = Violations(EveryRule, noTitle);
            Check(violations.Count == 0,
                "a copy whose title ids are read and one row says name_state \"no-title\" loads" + Detail(violations));
        }
        finally
        {
            Discard(noTitle);
        }

        string sparse = Copy(directory);
        try
        {
            long[] kept = { 0, 2, 5, 100, 7482 };
            List<string> lines = new List<string>(
                File.ReadAllLines(Path.Combine(sparse, "census-title.jsonl"), Encoding.UTF8));
            var rows = new List<string>(kept.Length);
            foreach (long ord in kept)
            {
                int at = lines.FindIndex(line => RowOrd(line) == ord);
                if (at < 0)
                    throw new InvalidOperationException("the fixture has no title at pool slot " + ord);
                rows.Add(EditRow(lines[at], row => row["id"] = ord));
            }
            Write(sparse, "census-title.jsonl", string.Join("\n", rows) + "\n");

            int fixtureTitles = Rows(fixture, "title").Count;
            EditHeader(sparse, header =>
            {
                header["total_rows"] =
                    (CorpusLoader.Number(header, "total_rows") ?? 0) - fixtureTitles + kept.Length;
                if (header["world"] is JsonObject world)
                    world["titles"] = kept.Length;
                if (header["files"] is JsonArray files)
                    foreach (JsonNode? node in files)
                        if (node is JsonObject entry && string.Equals(CorpusLoader.Text(entry, "name"),
                                "census-title.jsonl", StringComparison.Ordinal))
                            entry["rows"] = kept.Length;
            });
            Resign(sparse, "census-title.jsonl");

            List<string> violations = Violations(EveryRule, sparse);
            Check(violations.Count == 0,
                "a copy whose title ords are a sparse set of pool slots (0, 2, 5, 100, 7,482) loads" + Detail(violations));
        }
        finally
        {
            Discard(sparse);
        }
    }

    private static List<string> Src(Corpus corpus)
    {
        var bad = new List<string>();
        var declared = new HashSet<string>(DeclaredSrc, StringComparer.Ordinal);
        foreach (CorpusFile file in corpus.Files)
        {
            foreach (CorpusRow row in file.Rows)
            {
                if (row.Src is null)
                {
                    bad.Add(row.At + " carries no src");
                    continue;
                }
                if (!declared.Contains(row.Src))
                    bad.Add(row.At + " has src " + row.Src + ", not one of " + string.Join(", ", DeclaredSrc));
                else if (!string.Equals(row.Src, "object-read", StringComparison.Ordinal))
                    bad.Add(row.At + " is a census row with src " + row.Src + ": a census row is a read off the engine's container");
            }
        }
        return bad;
    }

    private static List<string> Loc(Corpus corpus)
    {
        var bad = new List<string>();
        foreach (CorpusFile file in corpus.Files)
        {
            if (!Registries.TryGetValue(file.Kind, out string? registry))
            {
                bad.Add(file.Name + " is a kind with no declared registry");
                continue;
            }
            foreach (CorpusRow row in file.Rows)
            {
                if (string.IsNullOrEmpty(row.Loc))
                {
                    bad.Add(row.At + " has an empty loc");
                    continue;
                }
                if (!row.Loc.StartsWith(registry, StringComparison.Ordinal) || !row.Loc.EndsWith("]", StringComparison.Ordinal))
                {
                    bad.Add(row.At + " loc " + row.Loc + " does not name the " + file.Kind + " registry " + registry + "...]");
                    continue;
                }
                string index = row.Loc[(row.Loc.LastIndexOf('[') + 1)..^1];
                if (!long.TryParse(index, NumberStyles.None, CultureInfo.InvariantCulture, out long slot))
                {
                    bad.Add(row.At + " loc " + row.Loc + " carries no numeric ordinal");
                    continue;
                }
                if (file.Kind == "culture")
                    continue;
                if (slot != row.Ord)
                    bad.Add(row.At + " loc " + row.Loc + " names ordinal " + slot + ", the row is at " + row.Ord);
            }
        }
        return bad;
    }

    private static List<string> RowShape(Corpus corpus)
    {
        var bad = new List<string>();
        foreach (CorpusFile file in corpus.Files)
        {
            bool named = file.Kind is "title" or "religion" or "culture";
            foreach (CorpusRow row in file.Rows)
            {
                if (!row.HasId)
                    bad.Add(row.At + " carries no id member: null is a fact, absent is not");
                if (!row.HasName)
                    bad.Add(row.At + " carries no name member");

                if (!named)
                {
                    if (row.Name is not null)
                        bad.Add(row.At + " is a " + file.Kind + " with a name; that kind has no name to read");
                    if (row.HasNameState)
                        bad.Add(row.At + " is a " + file.Kind + " with a name_state; that kind has no name to read");
                    continue;
                }

                if (row.HasNameState && !NameStateLegal(file.Kind, row.NameState))
                    bad.Add(row.At + " has name_state " + row.NameState + " on a " + file.Kind +
                        " row, which the dumper does not write: " + NameStates);
                if (row.Name is null && !row.HasNameState)
                    bad.Add(row.At + " has a null name and no name_state");
                if (row.Name is not null && row.HasNameState)
                    bad.Add(row.At + " has a name and a name_state");
            }
        }
        return bad;
    }

    /// <summary>The states the dumper can write, and nothing else: a typo is a defect, not a fact.</summary>
    private static bool NameStateLegal(string kind, string? state) =>
        string.Equals(state, "unreadable", StringComparison.Ordinal) ||
        (string.Equals(kind, "title", StringComparison.Ordinal) &&
            string.Equals(state, "no-title", StringComparison.Ordinal));

    /// <summary>What this snapshot happens to say about titles, reported and not asserted: the fixture is frozen by its file hash, so any change to these rows would fail CheckFileHashes.</summary>
    private static void NoteTitleShape(Corpus corpus)
    {
        List<CorpusRow> titles = Rows(corpus, "title");
        if (titles.Count == 0)
            return;
        bool read = titles.Any(row => row.Id is long id && id != 0);
        int unreadable = titles.Count(row =>
            row.HasNameState && string.Equals(row.NameState, "unreadable", StringComparison.Ordinal));
        int noTitle = titles.Count(row =>
            row.HasNameState && string.Equals(row.NameState, "no-title", StringComparison.Ordinal));
        long first = titles.Min(row => row.Ord);
        long last = titles.Max(row => row.Ord);
        string slots = "slots " + first + ".." + last +
            (first == 0 && last + 1 == titles.Count ? " (dense)" : " (with holes)");
        Console.WriteLine(read
            ? "  note  titles: this dump read title ids (" + titles.Count + " rows, id = pool slot), " +
                slots + ", " + unreadable + " say name_state \"unreadable\", " + noTitle + " \"no-title\""
            : "  note  titles: no title id was read in this dump (" + titles.Count +
                " rows, every id 0), " + slots + ", " + unreadable +
                " say name_state \"unreadable\", " + noTitle + " \"no-title\" - the fixture keeps the engine's bytes");
    }

    /// <summary>One invariant, proved twice: it holds on the committed corpus, and a temporary copy corrupted in the named way breaks it.</summary>
    private static void CheckInvariant(string what, Func<Corpus, List<string>> rule, Corpus fixture,
        params (string What, Action<string> Apply, string Named)[] corruptions)
    {
        List<string> held = rule(fixture);
        Check(held.Count == 0, what + Detail(held));

        foreach ((string describe, Action<string> apply, string named) in corruptions)
        {
            string copy = Copy(fixture.Directory);
            try
            {
                apply(copy);
                CheckRefused("refused on a copy that " + describe, Violations(rule, copy), named);
            }
            finally
            {
                Discard(copy);
            }
        }
    }

    /// <summary>A refusal the loader itself makes, before any row is read: no header, another format, a header that does not parse.</summary>
    private static void CheckRefusal(string what, string directory, string named, Action<string> apply)
    {
        string copy = Copy(directory);
        try
        {
            apply(copy);
            bool read = TryRead(copy, out Corpus _, out string refusal);
            Check(!read && refusal.Contains(named, StringComparison.Ordinal),
                what + (read ? " - the copy was read: nothing refused it" : " - " + refusal));
        }
        finally
        {
            Discard(copy);
        }
    }

    /// <summary>The check itself: at least one line, and one of them says what the rule has to say.</summary>
    private static void CheckRefused(string what, List<string> lines, string named) =>
        Check(lines.Any(line => line.Contains(named, StringComparison.Ordinal)), what + Detail(lines));

    /// <summary>What the copy says: the rule's own violations, or the loader's one-line refusal when the corruption stops the copy being a corpus at all.</summary>
    private static List<string> Violations(Func<Corpus, List<string>> rule, string copy) =>
        TryRead(copy, out Corpus corrupted, out string refusal)
            ? rule(corrupted)
            : new List<string> { refusal };
}
