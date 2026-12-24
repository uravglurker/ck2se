using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;

namespace PublicationGate;

internal static class SelfTest
{
    public static bool Run(TextWriter output, TextWriter error)
    {
        int passed = 0;
        int failed = 0;

        void Case(string name, Action test)
        {
            try
            {
                test();
                passed++;
            }
            catch (Exception ex)
            {
                failed++;
                error.WriteLine($"self-test FAIL {name}: {ex.Message}");
            }
        }

        Case("clean file stays clean", () =>
        {
            var result = Scan(
                "docs/sample.md",
                "namespace ck2se::g" + "ui {\n" +
                "# drawn from the .g" + "ui's own numbers\n" +
                "// the window is drawn by g" + "ui code; owned by g" + "ui subsystem\n" +
                "// label = \"" + "g" + "ui\"; g" + "uiButtonType; interface/x.g" + "ui\n" +
                "// the screenshot worker thread resamples the frame\n" +
                "// spawn a worker thread; notify the worker when the queue drains\n" +
                "// dispatch the worker to the next job; delegate a job to a worker thread\n" +
                "// a graphics card, a card game, a UI with a card layout and app+0x001 offsets\n" +
                "// layout check for out without a slash\n",
                PatternCatalog.All,
                Array.Empty<AllowlistEntry>());
            Equal(0, result.TotalHits, "clean file produced hits");
        });

        Case("work item id is reported", () =>
        {
            var result = Scan(
                "notes.txt",
                "see ck2-" + "abc.1 for details\n",
                PatternCatalog.All,
                Array.Empty<AllowlistEntry>());
            Equal(1, result.TotalHits, "work item id hit count");
            Equal("card-id", result.Hits[0].PatternId, "pattern id");
            Equal(1, result.Hits[0].Line, "line");
        });

        Case("machine path is reported", () =>
        {
            var result = Scan(
                "notes.txt",
                "root " + "C:" + "\\" + "Users\\" + "someone\n",
                PatternCatalog.All,
                Array.Empty<AllowlistEntry>());
            Equal("machine-path", result.Hits.Single().PatternId, "pattern id");
        });

        Case("machine name is reported", () =>
        {
            var result = Scan(
                "notes.txt",
                "host " + "g" + "29\n",
                PatternCatalog.All,
                Array.Empty<AllowlistEntry>());
            Equal("machine-name", result.Hits.Single().PatternId, "pattern id");
        });

        Case("owner name is reported", () =>
        {
            var result = Scan(
                "notes.txt",
                "Author: " + "g" + "ui\n",
                PatternCatalog.All,
                Array.Empty<AllowlistEntry>());
            Equal("owner-name", result.Hits.Single().PatternId, "pattern id");
        });

        Case("process terms are reported", () =>
        {
            var result = Scan(
                "notes.txt",
                "this " + "card carries the work for a worker " + "card\n",
                PatternCatalog.All,
                Array.Empty<AllowlistEntry>());
            Equal(1, result.Hits.Count(hit => hit.PatternId == "process-card"), "process-card hit count");
            Equal(1, result.Hits.Count(hit => hit.PatternId == "process-worker"), "process-worker hit count");
        });

        Case("allowlisted hit is suppressed", () =>
        {
            var allowlist = AllowlistParser.Parse(
                new[] { "card-id | docs/*.md | documented example" },
                KnownIds(),
                "test allowlist");
            var result = Scan(
                "docs/example.md",
                "see ck2-" + "abc\n",
                PatternCatalog.All,
                allowlist);
            Equal(0, result.TotalHits, "allowlisted hit count");
            Equal(1, result.TotalAllowed, "allowlisted total");
        });

        Case("decompiled markers are reported in artifacts", () =>
        {
            foreach (string marker in new[] { "FUN_1401E8E50", "FUN_0x1401E8E50", "_0x1401E8E50" })
            {
                var result = Scan(
                    "notes.md",
                    "marker " + marker + "\n",
                    PatternCatalog.Artifacts,
                    Array.Empty<AllowlistEntry>());
                Equal(1, result.TotalHits, "decompiled marker hit count for " + marker);
                Equal("decompiled-marker", result.Hits[0].PatternId, "pattern id for " + marker);
            }

            var clean = Scan(
                "notes.md",
                "plain prose without markers\n",
                PatternCatalog.Artifacts,
                Array.Empty<AllowlistEntry>());
            Equal(0, clean.TotalHits, "clean line hit count");
        });

        Case("allowlist entry needs a reason", () =>
        {
            Throws<FormatException>(() => AllowlistParser.Parse(
                new[] { "card-id | docs/*.md" },
                KnownIds(),
                "test allowlist"));
            Throws<FormatException>(() => AllowlistParser.Parse(
                new[] { "card-id | docs/*.md |   " },
                KnownIds(),
                "test allowlist"));
        });

        Case("unknown allowlist pattern is rejected", () =>
        {
            Throws<FormatException>(() => AllowlistParser.Parse(
                new[] { "no-such-pattern | docs/*.md | reason" },
                KnownIds(),
                "test allowlist"));
        });

        if (failed > 0)
        {
            error.WriteLine($"self-test: {failed} failed, {passed} passed");
            return false;
        }

        output.WriteLine($"self-test: {passed} cases passed");
        return true;
    }

    private static ScanResult Scan(
        string path,
        string text,
        IReadOnlyList<Pattern> patterns,
        IReadOnlyList<AllowlistEntry> allowlist)
    {
        var result = new ScanResult();
        Scanner.ScanText(path, text, patterns, allowlist, result);
        return result;
    }

    private static HashSet<string> KnownIds()
    {
        return new HashSet<string>(PatternCatalog.All.Select(pattern => pattern.Id), StringComparer.Ordinal);
    }

    private static void Equal<T>(T expected, T actual, string message)
    {
        if (!EqualityComparer<T>.Default.Equals(expected, actual))
        {
            throw new Exception($"{message}: expected {expected}, got {actual}");
        }
    }

    private static void Throws<T>(Action action) where T : Exception
    {
        try
        {
            action();
        }
        catch (T)
        {
            return;
        }

        throw new Exception($"expected {typeof(T).Name}");
    }
}
