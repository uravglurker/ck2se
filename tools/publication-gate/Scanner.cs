using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;

namespace PublicationGate;

internal sealed record Hit(string Path, int Line, string PatternId, string MatchedText);

internal sealed class ScanResult
{
    public List<Hit> Hits { get; } = new();
    public Dictionary<string, int> Counts { get; } = new(StringComparer.Ordinal);
    public Dictionary<string, int> AllowedCounts { get; } = new(StringComparer.Ordinal);
    public int TotalHits { get; set; }
    public int TotalAllowed { get; set; }
    public int FilesChecked { get; set; }
    public int FilesSkippedBinary { get; set; }
}

internal static class GitFiles
{
    public static IReadOnlyList<string> TrackedFiles(string root)
    {
        var startInfo = new ProcessStartInfo("git")
        {
            RedirectStandardOutput = true,
            RedirectStandardError = true,
            UseShellExecute = false,
            CreateNoWindow = true,
            StandardOutputEncoding = Encoding.UTF8,
            StandardErrorEncoding = Encoding.UTF8,
        };
        startInfo.ArgumentList.Add("-C");
        startInfo.ArgumentList.Add(root);
        startInfo.ArgumentList.Add("ls-files");
        startInfo.ArgumentList.Add("-z");

        using Process? process = Process.Start(startInfo);
        if (process is null)
        {
            throw new InvalidOperationException("could not start git");
        }

        string stdout = process.StandardOutput.ReadToEnd();
        string stderr = process.StandardError.ReadToEnd();
        process.WaitForExit();
        if (process.ExitCode != 0)
        {
            throw new InvalidOperationException($"git ls-files failed in {root} (exit {process.ExitCode}): {stderr.Trim()}");
        }

        return stdout.Split('\0', StringSplitOptions.RemoveEmptyEntries)
            .Select(path => path.Replace('\\', '/'))
            .Distinct(StringComparer.Ordinal)
            .OrderBy(path => path, StringComparer.Ordinal)
            .ToList();
    }
}

internal static class Scanner
{
    private static readonly HashSet<string> BinaryExtensions = new(StringComparer.OrdinalIgnoreCase)
    {
        ".tga", ".png", ".jpg", ".jpeg", ".gif", ".ico", ".bmp", ".dds",
        ".bin", ".dll", ".exe", ".pdb", ".lib", ".obj", ".so", ".dylib",
        ".zip", ".7z", ".gz", ".pdf", ".db", ".class", ".pyc", ".ck2",
        ".woff", ".woff2", ".ttf", ".otf", ".wav", ".ogg", ".mp3", ".mp4",
    };

    public static ScanResult Scan(
        string root,
        string allowlistFullPath,
        IReadOnlyList<string> trackedFiles,
        IReadOnlyList<Pattern> patterns,
        IReadOnlyList<AllowlistEntry> allowlist)
    {
        var result = new ScanResult();
        string defaultAllowlist = Path.GetFullPath(Path.Combine(root, "tools", "publication-gate", "allowlist.txt"));
        string configuredAllowlist = Path.GetFullPath(allowlistFullPath);
        foreach (string relativePath in trackedFiles)
        {
            string fullPath = Path.GetFullPath(Path.Combine(root, relativePath.Replace('/', Path.DirectorySeparatorChar)));
            if (PathsEqual(fullPath, configuredAllowlist) || PathsEqual(fullPath, defaultAllowlist))
            {
                continue;
            }

            if (!File.Exists(fullPath))
            {
                continue;
            }

            if (BinaryExtensions.Contains(Path.GetExtension(relativePath)))
            {
                result.FilesSkippedBinary++;
                continue;
            }

            byte[] bytes = File.ReadAllBytes(fullPath);
            if (Array.IndexOf(bytes, (byte)0) >= 0)
            {
                result.FilesSkippedBinary++;
                continue;
            }

            result.FilesChecked++;
            string text = Encoding.UTF8.GetString(bytes);
            ScanText(relativePath, text, patterns, allowlist, result);
        }

        return result;
    }

    public static void ScanText(
        string relativePath,
        string text,
        IReadOnlyList<Pattern> patterns,
        IReadOnlyList<AllowlistEntry> allowlist,
        ScanResult result)
    {
        int lineNumber = 0;
        using var reader = new StringReader(text);
        string? line;
        while ((line = reader.ReadLine()) is not null)
        {
            lineNumber++;
            foreach (Pattern pattern in patterns)
            {
                Match match = pattern.Regex.Match(line);
                if (!match.Success)
                {
                    continue;
                }

                if (IsAllowed(pattern.Id, relativePath, allowlist))
                {
                    Increment(result.AllowedCounts, pattern.Id);
                    result.TotalAllowed++;
                    continue;
                }

                result.Hits.Add(new Hit(relativePath, lineNumber, pattern.Id, TrimMatch(match.Value)));
                Increment(result.Counts, pattern.Id);
                result.TotalHits++;
            }
        }
    }

    private static bool IsAllowed(string patternId, string relativePath, IReadOnlyList<AllowlistEntry> allowlist)
    {
        foreach (AllowlistEntry entry in allowlist)
        {
            if (entry.PatternId == patternId && entry.PathRegex.IsMatch(relativePath))
            {
                return true;
            }
        }

        return false;
    }

    private static string TrimMatch(string value)
    {
        string collapsed = string.Join(" ", value.Split((char[]?)null, StringSplitOptions.RemoveEmptyEntries));
        return collapsed.Length <= 120 ? collapsed : collapsed[..117] + "...";
    }

    private static void Increment(Dictionary<string, int> counts, string patternId)
    {
        counts[patternId] = counts.TryGetValue(patternId, out int current) ? current + 1 : 1;
    }

    internal static bool IsBinaryPayload(string relativePath, byte[] bytes)
    {
        return BinaryExtensions.Contains(Path.GetExtension(relativePath)) || Array.IndexOf(bytes, (byte)0) >= 0;
    }

    private static bool PathsEqual(string left, string right)
    {
        StringComparison comparison = OperatingSystem.IsWindows() ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal;
        return string.Equals(left, right, comparison);
    }
}

internal static class ArtifactScanner
{
    public static ScanResult ScanPath(
        string artifactPath,
        IReadOnlyList<Pattern> patterns,
        IReadOnlyList<AllowlistEntry> allowlist)
    {
        var result = new ScanResult();
        string fullPath = Path.GetFullPath(artifactPath);
        if (Directory.Exists(fullPath))
        {
            string root = fullPath.TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar);
            var files = Directory.EnumerateFiles(root, "*", SearchOption.AllDirectories)
                .Select(file => file[(root.Length + 1)..].Replace('\\', '/'))
                .OrderBy(path => path, StringComparer.Ordinal)
                .ToList();
            foreach (string relativePath in files)
            {
                byte[] bytes = File.ReadAllBytes(Path.Combine(root, relativePath.Replace('/', Path.DirectorySeparatorChar)));
                ScanPayload(relativePath, bytes, patterns, allowlist, result);
            }

            return result;
        }

        if (!File.Exists(fullPath))
        {
            throw new InvalidOperationException($"artifact not found: {artifactPath}");
        }

        if (!string.Equals(Path.GetExtension(fullPath), ".zip", StringComparison.OrdinalIgnoreCase))
        {
            throw new InvalidOperationException($"artifact must be a directory or a .zip file: {artifactPath}");
        }

        using ZipArchive archive = ZipFile.OpenRead(fullPath);
        var entries = archive.Entries
            .Where(entry => !string.IsNullOrEmpty(entry.Name))
            .OrderBy(entry => entry.FullName, StringComparer.Ordinal)
            .ToList();
        foreach (ZipArchiveEntry entry in entries)
        {
            using var stream = entry.Open();
            using var buffer = new MemoryStream();
            stream.CopyTo(buffer);
            ScanPayload(entry.FullName, buffer.ToArray(), patterns, allowlist, result);
        }

        return result;
    }

    private static void ScanPayload(
        string relativePath,
        byte[] bytes,
        IReadOnlyList<Pattern> patterns,
        IReadOnlyList<AllowlistEntry> allowlist,
        ScanResult result)
    {
        if (Scanner.IsBinaryPayload(relativePath, bytes))
        {
            result.FilesSkippedBinary++;
            return;
        }

        result.FilesChecked++;
        Scanner.ScanText(relativePath, Encoding.UTF8.GetString(bytes), patterns, allowlist, result);
    }
}
