using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;

namespace PublicationGate;

internal static class Program
{
    private const string DefaultAllowlistRelative = "tools/publication-gate/allowlist.txt";

    public static int Main(string[] args)
    {
        string? rootArgument = null;
        string? allowlistArgument = null;
        string? artifactArgument = null;
        bool selfTest = false;
        for (int i = 0; i < args.Length; i++)
        {
            switch (args[i])
            {
                case "--root":
                    if (i + 1 >= args.Length)
                    {
                        return Usage("--root needs a directory");
                    }

                    rootArgument = args[++i];
                    break;
                case "--allowlist":
                    if (i + 1 >= args.Length)
                    {
                        return Usage("--allowlist needs a file");
                    }

                    allowlistArgument = args[++i];
                    break;
                case "--artifact":
                    if (i + 1 >= args.Length)
                    {
                        return Usage("--artifact needs a directory or a .zip file");
                    }

                    artifactArgument = args[++i];
                    break;
                case "--self-test":
                    selfTest = true;
                    break;
                case "--help":
                case "-h":
                    Console.WriteLine("usage: publication-gate [--root <dir>] [--allowlist <file>] [--artifact <dir|zip>] [--self-test]");
                    return 0;
                default:
                    return Usage($"unknown argument: {args[i]}");
            }
        }

        if (selfTest)
        {
            return SelfTest.Run(Console.Out, Console.Error) ? 0 : 1;
        }

        string root;
        try
        {
            root = Path.GetFullPath(rootArgument ?? ".");
        }
        catch (Exception ex) when (ex is ArgumentException or NotSupportedException or PathTooLongException)
        {
            return Usage($"invalid root: {ex.Message}");
        }

        if (!Directory.Exists(root))
        {
            return Usage($"root directory not found: {root}");
        }

        string allowlistPath;
        try
        {
            string defaultAllowlist = Path.Combine(root, DefaultAllowlistRelative.Replace('/', Path.DirectorySeparatorChar));
            allowlistPath = Path.GetFullPath(allowlistArgument ?? defaultAllowlist);
        }
        catch (Exception ex) when (ex is ArgumentException or NotSupportedException or PathTooLongException)
        {
            return Usage($"invalid allowlist path: {ex.Message}");
        }

        IReadOnlyList<Pattern> patterns = artifactArgument is not null
            ? PatternCatalog.All.Concat(PatternCatalog.Artifacts).ToList()
            : PatternCatalog.All;
        var knownIds = new HashSet<string>(patterns.Select(pattern => pattern.Id), StringComparer.Ordinal);
        IReadOnlyList<AllowlistEntry> allowlist;
        try
        {
            if (!File.Exists(allowlistPath))
            {
                Console.Error.WriteLine($"publication gate: allowlist not found: {allowlistPath}");
                return 2;
            }

            allowlist = AllowlistParser.Parse(File.ReadLines(allowlistPath), knownIds, allowlistPath);
        }
        catch (FormatException ex)
        {
            Console.Error.WriteLine($"publication gate: {ex.Message}");
            return 2;
        }

        ScanResult result;
        string checkedScope;
        if (artifactArgument is not null)
        {
            try
            {
                result = ArtifactScanner.ScanPath(artifactArgument, patterns, allowlist);
            }
            catch (Exception ex) when (ex is InvalidOperationException or IOException or UnauthorizedAccessException)
            {
                Console.Error.WriteLine($"publication gate: {ex.Message}");
                return 2;
            }

            checkedScope = "artifact files";
        }
        else
        {
            IReadOnlyList<string> trackedFiles;
            try
            {
                trackedFiles = GitFiles.TrackedFiles(root);
            }
            catch (Exception ex) when (ex is InvalidOperationException or System.ComponentModel.Win32Exception or IOException)
            {
                Console.Error.WriteLine($"publication gate: {ex.Message}");
                return 2;
            }

            result = Scanner.Scan(root, allowlistPath, trackedFiles, patterns, allowlist);
            checkedScope = "tracked files";
        }

        foreach (Hit hit in result.Hits)
        {
            Console.WriteLine($"{hit.Path}:{hit.Line}:{hit.PatternId}: {hit.MatchedText}");
        }

        Console.WriteLine("Summary:");
        foreach (Pattern pattern in patterns)
        {
            int hits = result.Counts.TryGetValue(pattern.Id, out int counted) ? counted : 0;
            int allowed = result.AllowedCounts.TryGetValue(pattern.Id, out int suppressed) ? suppressed : 0;
            string suffix = allowed > 0 ? $" ({allowed} allowlisted)" : "";
            Console.WriteLine($"  {pattern.Id}: {hits}{suffix}");
        }

        Console.WriteLine($"Total: {result.TotalHits} unallowlisted hit(s), {result.TotalAllowed} allowlisted ({result.FilesChecked} {checkedScope} checked, {result.FilesSkippedBinary} binary skipped).");
        return result.TotalHits > 0 ? 1 : 0;
    }

    private static int Usage(string message)
    {
        Console.Error.WriteLine($"publication gate: {message}");
        Console.Error.WriteLine("usage: publication-gate [--root <dir>] [--allowlist <file>] [--artifact <dir|zip>] [--self-test]");
        return 2;
    }
}
