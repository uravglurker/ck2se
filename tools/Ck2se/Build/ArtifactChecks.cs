using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;

namespace Ck2se.Build;

public sealed partial class BuildContext
{
    private const long GameExeSize = 24236024;
    private const string GameExeHash = "a0cc8e92287ac900b0552f5cca20df5acedf4773244923a77b15bcdbe143b13d";

    private static readonly string[] PePaths =
    {
        "CK2SE.exe", "ck2se.dll", "plugins/ck2net.dll", "plugins/ck2ui.dll",
        "plugins/enginefixes.dll", "plugins/ck2keybind.dll",
    };

    private static readonly string[] ManagedPaths =
    {
        "plugins/managed/ck2net.api.dll", "plugins/managed/ck2net.host.dll",
        "mods/ck2options/ck2se/net/ck2options.dll",
    };

    private static readonly string[] TextExtensions = { ".md", ".json", ".h", ".html", ".js", ".css", ".svg" };
    private static readonly string[] TextBare = { "LICENSE", "NOTICE", "SHA256SUMS" };

    private static readonly (Regex Pattern, string Reason)[] TextRules =
    {
        (new Regex(@"\b(?:FUN|sub|DAT|LAB|PTR)_(?:0[xX])?[0-9a-fA-F]{6,}\b", RegexOptions.IgnoreCase | RegexOptions.CultureInvariant), "decompiled symbol name"),
        (new Regex(@"(?<![0-9A-Za-z])0[xX]14[0-9a-fA-F]{6,}\b", RegexOptions.IgnoreCase | RegexOptions.CultureInvariant), "binary address"),
    };

    private Dictionary<string, string> GetDistFileMap(string distDir)
    {
        var map = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        if (!Directory.Exists(distDir))
        {
            return map;
        }

        IEnumerable<string> files;
        try
        {
            files = Directory.EnumerateFiles(distDir, "*", SearchOption.AllDirectories);
        }
        catch (IOException)
        {
            return map;
        }
        catch (UnauthorizedAccessException)
        {
            return map;
        }

        foreach (string file in files)
        {
            string rel = Path.GetRelativePath(distDir, file).Replace('\\', '/');
            map[rel] = file;
        }

        return map;
    }

    private static void AssertDistMatchesLayout(IReadOnlyDictionary<string, string> map, string[] expected, string label)
    {
        var expectedSet = new HashSet<string>(expected, StringComparer.OrdinalIgnoreCase);
        string[] missing = expected.Where(rel => !map.ContainsKey(rel)).ToArray();
        string[] extra = PackagingRules.SortedOrdinal(map.Keys.Where(rel => !expectedSet.Contains(rel)));
        if (missing.Length > 0 || extra.Length > 0)
        {
            throw new BuildException(
                $"{label}: dist\\ does not match the release layout (build intermediates, logs and host-only files are " +
                $"never shipped). Missing: [{string.Join(", ", missing)}]. Unexpected: [{string.Join(", ", extra)}].");
        }
    }

    private void AssertArtifactPayload(IReadOnlyDictionary<string, string> fileMap, string version, string label)
    {
        ArtifactRules.AssertArtifactPathRules(fileMap.Keys, label);
        string numericVersion = VersionRules.NumericPrefix(version);
        string ck2alPath = "ck2al-3-3-3-0.bin";
        string ck2alSource = PathOf("ck2al", "dist", "ck2al-3-3-3-0.bin");
        if (!fileMap.ContainsKey(ck2alPath))
        {
            throw new BuildException($"{label}: artifact '{ck2alPath}' is missing from the layout map.");
        }

        foreach (string required in new[]
                 {
                     "mods/ck2options/ck2se/net/ck2options.dll",
                     "mods/ck2options/ck2se/net/mod.json",
                     "mods/ck2options/ui/index.html",
                 })
        {
            if (!fileMap.ContainsKey(required))
            {
                throw new BuildException(
                    $"{label}: artifact '{required}' is missing; the bundled ck2options mod is not staged (run 'ck2se build').");
            }
        }

        if (!File.Exists(ck2alSource))
        {
            throw new BuildException($"{label}: tracked CK2AL source '{ck2alSource}' is missing; cannot validate '{ck2alPath}'.");
        }

        string expectedCk2al = PackagingRules.Sha256Hex(ck2alSource);
        string actualCk2al = PackagingRules.Sha256Hex(fileMap[ck2alPath]);
        if (!string.Equals(actualCk2al, expectedCk2al, StringComparison.Ordinal))
        {
            throw new BuildException(
                $"{label}: artifact '{ck2alPath}' SHA-256 {actualCk2al} does not match the tracked source '{ck2alSource}' ({expectedCk2al}); the address library binary is tampered or stale.");
        }

        foreach (string rel in PackagingRules.SortedOrdinal(fileMap.Keys))
        {
            string path = fileMap[rel];
            string leaf = rel.Split('/')[^1];
            string ext = Path.GetExtension(leaf).ToLowerInvariant();
            if (new FileInfo(path).Length == GameExeSize && string.Equals(PackagingRules.Sha256Hex(path), GameExeHash, StringComparison.Ordinal))
            {
                throw new BuildException($"{label}: '{rel}' matches the CK2 game executable fingerprint; game files are never shipped.");
            }

            if (TextExtensions.Contains(ext, StringComparer.OrdinalIgnoreCase) || TextBare.Contains(leaf, StringComparer.OrdinalIgnoreCase))
            {
                byte[] bytes = File.ReadAllBytes(path);
                string text = Encoding.UTF8.GetString(bytes);
                if (text.IndexOf('\0') >= 0)
                {
                    throw new BuildException($"{label}: text payload '{rel}' contains NUL bytes.");
                }

                foreach ((Regex pattern, string reason) in TextRules)
                {
                    Match match = pattern.Match(text);
                    if (match.Success)
                    {
                        throw new BuildException(
                            $"{label}: text payload '{rel}' contains {reason} '{match.Value}'; decompiled content is never shipped.");
                    }
                }

                continue;
            }

            if (PePaths.Contains(rel, StringComparer.OrdinalIgnoreCase) || ManagedPaths.Contains(rel, StringComparer.OrdinalIgnoreCase))
            {
                byte[] bytes = File.ReadAllBytes(path);
                if (bytes.Length < 2 || bytes[0] != 0x4D || bytes[1] != 0x5A)
                {
                    throw new BuildException($"{label}: artifact '{rel}' is not a PE executable or library.");
                }

                FileVersionInfo info = FileVersionInfo.GetVersionInfo(path);
                if (PePaths.Contains(rel, StringComparer.OrdinalIgnoreCase))
                {
                    if (!string.Equals(info.FileVersion ?? "", version, StringComparison.Ordinal) ||
                        !string.Equals(info.ProductVersion ?? "", version, StringComparison.Ordinal))
                    {
                        throw new BuildException(
                            $"{label}: native artifact '{rel}' version stamp is FileVersion '{info.FileVersion}', ProductVersion '{info.ProductVersion}'; expected '{version}'.");
                    }
                }
                else if (!(info.FileVersion ?? "").StartsWith(numericVersion, StringComparison.Ordinal) ||
                         !(info.ProductVersion ?? "").StartsWith(version, StringComparison.Ordinal))
                {
                    throw new BuildException(
                        $"{label}: managed artifact '{rel}' version stamp is FileVersion '{info.FileVersion}', ProductVersion '{info.ProductVersion}'; expected '{version}'.");
                }
            }
        }
    }

    private string[] AssertArtifactArchive(
        string zipPath,
        string prefix,
        string version,
        IReadOnlyDictionary<string, string>? expectedMap,
        bool requireSidecar)
    {
        string[] layout = DistLayout.Build(RepoRoot, Config).Select(entry => entry.Path).ToArray();
        string[] layoutSorted = PackagingRules.SortedOrdinal(layout);
        string[] entries = PackagingRules.ArchiveEntries(layoutSorted);
        string[] wanted = PackagingRules.SortedOrdinal(entries.Select(entry => $"{prefix}/{entry}"));
        ArtifactRules.AssertArtifactPathRules(entries, "archive");
        string zipHash = PackagingRules.Sha256Hex(zipPath);
        string[] names;
        var hashByPath = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        using (ZipArchive archive = ZipFile.OpenRead(zipPath))
        {
            names = PackagingRules.SortedOrdinal(archive.Entries.Select(entry => entry.FullName));
            string[] relativeNames = names
                .Select(name => name.StartsWith(prefix + "/", StringComparison.Ordinal) ? name.Substring(prefix.Length + 1) : name)
                .ToArray();
            ArtifactRules.AssertArtifactPathRules(relativeNames, "archive");
            if (!wanted.SequenceEqual(names, StringComparer.Ordinal))
            {
                throw new BuildException($"artifact archive: entries in '{zipPath}' do not match the release layout.");
            }

            foreach (string rel in layoutSorted)
            {
                ZipArchiveEntry? entry = archive.GetEntry($"{prefix}/{rel}");
                if (entry is null)
                {
                    throw new BuildException($"artifact archive: entry '{prefix}/{rel}' is missing.");
                }

                string digest;
                using (Stream stream = entry.Open())
                {
                    digest = PackagingRules.Sha256Hex(stream);
                }

                hashByPath[rel] = digest;
                if (expectedMap is not null && expectedMap.Count > 0)
                {
                    if (!expectedMap.TryGetValue(rel, out string? stagedPath))
                    {
                        throw new BuildException($"artifact archive: entry '{prefix}/{rel}' is not in the staged dist tree.");
                    }

                    string staged = PackagingRules.Sha256Hex(stagedPath);
                    if (!string.Equals(digest, staged, StringComparison.Ordinal))
                    {
                        throw new BuildException($"artifact archive: entry '{prefix}/{rel}' does not match the staged file.");
                    }
                }
            }

            const string ck2alRel = "ck2al-3-3-3-0.bin";
            string ck2alSource = PathOf("ck2al", "dist", "ck2al-3-3-3-0.bin");
            if (!File.Exists(ck2alSource))
            {
                throw new BuildException($"artifact archive: tracked CK2AL source '{ck2alSource}' is missing.");
            }

            string expectedCk2al = PackagingRules.Sha256Hex(ck2alSource);
            if (!string.Equals(hashByPath[ck2alRel], expectedCk2al, StringComparison.Ordinal))
            {
                throw new BuildException(
                    $"artifact archive: entry '{prefix}/{ck2alRel}' SHA-256 {hashByPath[ck2alRel]} does not match the tracked source '{ck2alSource}' ({expectedCk2al}).");
            }

            string expectedSums = PackagingRules.FormatSha256Sums(hashByPath, layoutSorted);
            ZipArchiveEntry? sumsEntry = archive.GetEntry($"{prefix}/SHA256SUMS");
            if (sumsEntry is null)
            {
                throw new BuildException($"artifact archive: entry '{prefix}/SHA256SUMS' is missing.");
            }

            string archivedSums;
            using (Stream stream = sumsEntry.Open())
            using (var reader = new StreamReader(stream, Encoding.ASCII))
            {
                archivedSums = reader.ReadToEnd();
            }

            if (!string.Equals(archivedSums, expectedSums, StringComparison.Ordinal))
            {
                throw new BuildException($"artifact archive: entry '{prefix}/SHA256SUMS' does not match the archive payload.");
            }
        }

        string sidecar = zipPath + ".sha256";
        if (requireSidecar && !File.Exists(sidecar))
        {
            throw new BuildException($"artifact archive: checksum sidecar '{sidecar}' is missing.");
        }

        if (File.Exists(sidecar))
        {
            string expectedSidecar = PackagingRules.SidecarText(zipHash, Path.GetFileName(zipPath));
            string actualSidecar = File.ReadAllText(sidecar);
            if (!string.Equals(actualSidecar, expectedSidecar, StringComparison.Ordinal))
            {
                throw new BuildException($"artifact archive: checksum sidecar '{sidecar}' does not match the archive.");
            }
        }

        return names;
    }

    private void InvokeArtifactPublicationGate(string artifactPath, string label)
    {
        string dotnetExe = HasToolchain ? Toolchain.DotnetExe : ToolchainDiscovery.FindDotnetExe(Options.Dotnet);
        string dll = HasToolchain
            ? Toolchain.PublicationDll
            : PathOf("tools", "publication-gate", "bin", "Release", "net10.0", "PublicationGate.dll");
        if (!File.Exists(dll))
        {
            throw new BuildException($"publication gate assembly not found at '{dll}'; run 'ck2se build' first.");
        }

        InvokeTool(
            label,
            dotnetExe,
            new[] { dll, "--root", RepoRoot, "--artifact", artifactPath },
            hint: "Artifact content check failed: remove prohibited content; see docs/releasing.md.");
    }
}
