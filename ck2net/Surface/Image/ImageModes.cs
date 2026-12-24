using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Text;

namespace Ck2Net.Surface;

/// <summary>The offline host's command-line modes: a full pass over the image, a diff between two passes, and the save-expectation report.</summary>
internal static class ImageModes
{
    /// <summary>The open image, manifest and bound host, disposed together.</summary>
    internal sealed class Session : IDisposable
    {
        internal ImageFile Image = null!;

        internal ImageManifest Manifest = null!;

        internal ImageHost Host = null!;

        /// <summary>The wall time of the whole load: index, manifest checks, table bind.</summary>
        internal long LoadMilliseconds;

        public void Dispose() => Image.Dispose();
    }

    /// <summary>Loads the capture named by directory and binds the image host.</summary>
    internal static Session Open(string? directory)
    {
        string folder = ImagePaths.Resolve(directory);
        if (folder.Length == 0 || !File.Exists(Path.Combine(folder, "image.json")))
        {
            throw new ImageException(folder.Length == 0
                ? "no image capture configured (set CK2NET_IMAGE, or pass --image <dir>)"
                : "no image capture at " + folder);
        }

        var watch = Stopwatch.StartNew();
        var session = new Session { Manifest = ImageManifest.Load(folder) };
        session.Image = ImageFile.Load(session.Manifest.DumpPath, out long index);
        string? refusal = session.Manifest.Check(session.Image, new FileInfo(session.Manifest.DumpPath).Length);
        if (refusal is not null)
        {
            session.Dispose();
            throw new ImageException("the manifest does not agree with the image: " + refusal);
        }

        session.Host = new ImageHost(session.Image, session.Manifest);
        session.Host.Bind();
        session.LoadMilliseconds = watch.ElapsedMilliseconds;
        return session;
    }

    /// <summary>--run &lt;out.csv&gt; [image dir]: one full pass, written and counted.</summary>
    internal static int Run(string? output, string? directory)
    {
        if (string.IsNullOrEmpty(output))
        {
            Console.Error.WriteLine("usage: --run <out.csv> [image directory]");
            return 2;
        }

        using Session session = Open(directory);
        var runner = new ImageRunner(session.Host, session.Image, session.Manifest);
        var watch = Stopwatch.StartNew();
        ImageRunner.RunResult result = runner.Run(output!);
        long pass = watch.ElapsedMilliseconds;

        PrintPass(result, output!, pass, session.LoadMilliseconds, session.Host.Lines);
        return 0;
    }

    internal static void PrintPass(ImageRunner.RunResult result, string path, long passMilliseconds,
        long loadMilliseconds, IReadOnlyList<string>? log = null)
    {
        Console.WriteLine("  content the loaded mod set, not shipped content; " +
            "image.json's mods fingerprint is empty");
        if (result.DefinitionRefusal is not null)
            Console.WriteLine("  definition refused: " + result.DefinitionRefusal);

        foreach (ImageRunner.KindResult kind in result.Kinds)
        {
            Console.WriteLine(
                "  " + kind.Kind.PadRight(9) + " entities " + kind.Entities.ToString("n0", CultureInfo.InvariantCulture) +
                ", rows " + kind.BaseRows +
                (kind.HandRows > 0 ? " (hand " + kind.HandRows + ")" : string.Empty) +
                (kind.HandUnavailable > 0
                    ? ", " + kind.HandUnavailable.ToString("n0", CultureInfo.InvariantCulture) + " hand row(s) unavailable"
                    : string.Empty) +
                ", cells " + kind.Cells.ToString("n0", CultureInfo.InvariantCulture) +
                ", values " + kind.Values.ToString("n0", CultureInfo.InvariantCulture) +
                " (zeros " + kind.Zeros.ToString("n0", CultureInfo.InvariantCulture) + ")" +
                ", empty " + kind.Empty.ToString("n0", CultureInfo.InvariantCulture) +
                ", refused " + kind.Refusals.ToString("n0", CultureInfo.InvariantCulture) +
                ", faults " + kind.Faults.ToString("n0", CultureInfo.InvariantCulture) +
                (kind.Refused is null ? string.Empty : ", registry refused: " + kind.Refused) +
                (kind.IdentityOnly
                    ? ", no row: identity only (the walk's own id, no address to read)"
                    : string.Empty));

            if (kind.RankHistogram is not null)
            {
                var ranks = new StringBuilder("  " + kind.Kind.PadRight(9) + " rank");
                for (int rank = 0; rank < kind.RankHistogram.Length; ++rank)
                    ranks.Append(' ').Append(rank).Append(':').Append(kind.RankHistogram[rank].ToString("n0", CultureInfo.InvariantCulture));
                if (kind.RankOutOfRange > 0)
                    ranks.Append(" outside:").Append(kind.RankOutOfRange.ToString("n0", CultureInfo.InvariantCulture));
                Console.WriteLine(ranks.ToString());
                if (kind.RankSuspect is not null)
                    Console.WriteLine("  " + kind.Kind.PadRight(9) + " rank NOT a validated tier: " + kind.RankSuspect);
            }

            if (kind.Definition is not null && result.DefinitionRefusal is null)
            {
                Console.WriteLine("  " + kind.Kind.PadRight(9) + " definitions " +
                    kind.Entities.ToString("n0", CultureInfo.InvariantCulture) +
                    ", rows " + kind.BaseRows +
                    ", cells " + kind.Cells.ToString("n0", CultureInfo.InvariantCulture) +
                    ", refused " + kind.Refusals +
                    ", faults " + kind.Faults +
                    ", names " + kind.NamesRead.ToString("n0", CultureInfo.InvariantCulture) +
                    " (" + kind.DefinitionNames.Count.ToString("n0", CultureInfo.InvariantCulture) + " distinct, " +
                    kind.NamesEmpty.ToString("n0", CultureInfo.InvariantCulture) + " empty, " +
                    kind.NamesRefused.ToString("n0", CultureInfo.InvariantCulture) + " refused)");
                Console.WriteLine("  " + kind.Kind.PadRight(9) + " witness " + kind.Definition!.Witness +
                    ": " + kind.WitnessReferenced.ToString("n0", CultureInfo.InvariantCulture) + " referenced, " +
                    kind.WitnessMatched.ToString("n0", CultureInfo.InvariantCulture) + " matched, " +
                    kind.WitnessDivergent.ToString("n0", CultureInfo.InvariantCulture) + " divergent, " +
                    kind.WitnessUnreferenced.ToString("n0", CultureInfo.InvariantCulture) + " unreferenced" +
                    (kind.WitnessSource is null ? string.Empty : " (" + kind.WitnessSource + ")"));
                foreach (string example in kind.WitnessExamples)
                    Console.WriteLine("  " + kind.Kind.PadRight(9) + " divergent " + example);
                if (kind.DefinitionShape is not null)
                    Console.WriteLine("  " + kind.Kind.PadRight(9) + " shape " + kind.DefinitionShape);
            }

            if (kind.CensusNote is not null)
            {
                Console.WriteLine("  " + kind.Kind.PadRight(9) + " census not compared: " + kind.CensusNote);
                continue;
            }

            if (kind.CensusIdsEqual + kind.CensusIdsDivergent + kind.CensusNamesEqual +
                kind.CensusNamesNull + kind.CensusNamesDivergent == 0)
                continue;

            var line = new StringBuilder("  " + kind.Kind.PadRight(9) + " census: ");
            if (kind.CensusIdSource is null)
            {
                line.Append("no id in the census (a culture's name is its identity)");
            }
            else
            {
                line.Append(kind.CensusIdSource).Append(' ')
                    .Append(kind.CensusIdsEqual.ToString("n0", CultureInfo.InvariantCulture)).Append(" ids equal (")
                    .Append(kind.CensusIdsDivergent.ToString("n0", CultureInfo.InvariantCulture)).Append(" divergent)");
                if (kind.CensusIdSource == "walk")
                    line.Append(" from the walk, not a row");
            }
            line.Append(", ");
            if (kind.Names.Count == 0)
            {
                line.Append("no name row");
            }
            else
            {
                line.Append("names ").Append(kind.CensusNamesEqual.ToString("n0", CultureInfo.InvariantCulture))
                    .Append(" equal, ").Append(kind.CensusNamesNull.ToString("n0", CultureInfo.InvariantCulture))
                    .Append(" null, ").Append(kind.CensusNamesDivergent.ToString("n0", CultureInfo.InvariantCulture))
                    .Append(" divergent");
            }
            Console.WriteLine(line.ToString());
        }

        if (log is not null)
        {
            int shown = 0;
            foreach (string line in log)
            {
                if (shown++ >= 20)
                {
                    Console.WriteLine("  ... " + (log.Count - 20) + " more host line(s)");
                    break;
                }
                Console.WriteLine("  " + line);
            }
        }

        Console.WriteLine(
            "run: " + result.Cells.ToString("n0", CultureInfo.InvariantCulture) + " cells, " +
            result.Values.ToString("n0", CultureInfo.InvariantCulture) + " values (" +
            result.Zeros.ToString("n0", CultureInfo.InvariantCulture) + " zero), " +
            result.Empty.ToString("n0", CultureInfo.InvariantCulture) + " empty, " +
            result.Refusals.ToString("n0", CultureInfo.InvariantCulture) + " refused, " +
            result.Faults.ToString("n0", CultureInfo.InvariantCulture) + " faults, " +
            result.HandUnavailable.ToString("n0", CultureInfo.InvariantCulture) +
            " hand row(s) unavailable (not cells, not refusals); " +
            passMilliseconds + " ms pass, " + loadMilliseconds + " ms load; " + path);
    }

    /// <summary>--diff &lt;a.csv&gt; &lt;b.csv&gt;: what moved between two passes.</summary>
    internal static int Diff(string? left, string? right)
    {
        if (string.IsNullOrEmpty(left) || string.IsNullOrEmpty(right))
        {
            Console.Error.WriteLine("usage: --diff <a.csv> <b.csv>");
            return 2;
        }

        ImageDiff.Result result = ImageDiff.Compare(new RunFile(left!), new RunFile(right!));
        ImageDiff.Print(result, Console.Out);
        return 0;
    }

    /// <summary>--expect &lt;run.csv&gt; [witness.csv]: the pass against the save.</summary>
    internal static int Expect(string? run, string? witness)
    {
        if (string.IsNullOrEmpty(run))
        {
            Console.Error.WriteLine("usage: --expect <run.csv> [witness.csv]");
            return 2;
        }

        string? rowsPath = Environment.GetEnvironmentVariable("CK2NET_EXPECT_ROWS");
        if (string.IsNullOrEmpty(rowsPath))
        {
            ImageExpectation.Result summary = ImageExpectation.Run(run!, witness);
            ImageExpectation.Print(summary, Console.Out);
            return 0;
        }

        using var rows = new StreamWriter(rowsPath!, false, new UTF8Encoding(false)) { NewLine = "\n" };
        ImageExpectation.Result result = ImageExpectation.Run(run!, witness, null, rows);
        ImageExpectation.Print(result, Console.Out);
        Console.WriteLine("expect: one row per compared (character, member) in " + rowsPath);
        return 0;
    }
}
