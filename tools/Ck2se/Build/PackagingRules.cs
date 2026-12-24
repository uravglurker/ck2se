using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Security.Cryptography;
using System.Text;

namespace Ck2se.Build;

public static class PackagingRules
{
    public static string[] SortedOrdinal(IEnumerable<string> items)
    {
        string[] copy = items.ToArray();
        Array.Sort(copy, StringComparer.Ordinal);
        return copy;
    }

    public static string[] ArchiveEntries(IEnumerable<string> layoutPaths)
    {
        return SortedOrdinal(layoutPaths.Concat(new[] { "SHA256SUMS" }));
    }

    public static string FormatSha256Sums(IReadOnlyDictionary<string, string> hashByPath, IEnumerable<string> sortedLayoutPaths)
    {
        var builder = new StringBuilder();
        foreach (string rel in sortedLayoutPaths)
        {
            builder.Append(hashByPath[rel]);
            builder.Append("  ");
            builder.Append(rel);
            builder.Append('\n');
        }

        return builder.ToString();
    }

    public static string SidecarText(string zipHash, string zipName)
    {
        return zipHash + "  " + zipName + "\n";
    }

    public static string ZipPrefix(string version)
    {
        return "ck2se-" + version;
    }

    public static string ZipPrefixFromArchivePath(string zipPath, string defaultPrefix)
    {
        string leaf = Path.GetFileName(zipPath);
        if (leaf.EndsWith(".zip", StringComparison.OrdinalIgnoreCase))
        {
            return leaf.Substring(0, leaf.Length - 4);
        }

        return defaultPrefix;
    }

    public static bool IsPackageOutput(string relativePath, string version)
    {
        return string.Equals(relativePath, $"ck2se-{version}.zip", StringComparison.OrdinalIgnoreCase) ||
               string.Equals(relativePath, $"ck2se-{version}.zip.sha256", StringComparison.OrdinalIgnoreCase);
    }

    public static string Sha256Hex(string path)
    {
        using FileStream stream = File.OpenRead(path);
        return Sha256Hex(stream);
    }

    public static string Sha256Hex(Stream stream)
    {
        byte[] hash = SHA256.HashData(stream);
        return Convert.ToHexString(hash).ToLowerInvariant();
    }
}
