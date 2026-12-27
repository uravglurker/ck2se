using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text.RegularExpressions;

namespace Ck2se.Build;

public sealed record DistEntry(string Path, string Source);

public static class DistLayout
{
    // The release/install layout: the single list of staged files under dist/ and the
    // source each one comes from. The release/install files sit at the extracted root (the
    // same files a user copies into the game folder); the three root documents ship
    // with the package. The include/ folder holds the public plugin ABI headers a
    // plugin author compiles against. The Hearthlight sample and the wasd_pan
    // example plugin are developer material and are not staged.
    public static IReadOnlyList<DistEntry> Build(string repoRoot, string config)
    {
        string bin = Path.Combine(repoRoot, "build", "bin", config);
        string managed = Path.Combine(bin, "ck2net", "managed");
        return new[]
        {
            new DistEntry("CK2SE.exe", Path.Combine(bin, "CK2SE.exe")),
            new DistEntry("CK2SE.dll", Path.Combine(bin, "CK2SE.dll")),
            new DistEntry("ck2al-3-3-3-0.bin", Path.Combine(repoRoot, "ck2al", "dist", "ck2al-3-3-3-0.bin")),
            new DistEntry("plugins/CK2NET.dll", Path.Combine(bin, "plugins", "CK2NET.dll")),
            new DistEntry("plugins/CK2UI.dll", Path.Combine(bin, "plugins", "CK2UI.dll")),
            new DistEntry("plugins/enginefixes.dll", Path.Combine(bin, "plugins", "enginefixes.dll")),
            new DistEntry("plugins/CK2KEYBIND.dll", Path.Combine(bin, "plugins", "CK2KEYBIND.dll")),
            new DistEntry("plugins/managed/Ck2Net.Api.dll", Path.Combine(managed, "Ck2Net.Api.dll")),
            new DistEntry("plugins/managed/CK2NET.Host.dll", Path.Combine(managed, "CK2NET.Host.dll")),
            new DistEntry("plugins/managed/CK2NET.Host.deps.json", Path.Combine(managed, "CK2NET.Host.deps.json")),
            new DistEntry("plugins/managed/CK2NET.Host.runtimeconfig.json", Path.Combine(managed, "CK2NET.Host.runtimeconfig.json")),
            new DistEntry("include/ck2se_plugin_api.h", Path.Combine(repoRoot, "ck2se", "include", "ck2se_plugin_api.h")),
            new DistEntry("include/ck2se_hook.h", Path.Combine(repoRoot, "ck2se", "include", "ck2se_hook.h")),
            new DistEntry("README.md", Path.Combine(repoRoot, "README.md")),
            new DistEntry("LICENSE", Path.Combine(repoRoot, "LICENSE")),
            new DistEntry("NOTICE", Path.Combine(repoRoot, "NOTICE")),
        };
    }
}

public static class LayoutRules
{
    private static readonly (Regex Pattern, string Reason)[] ShippableRules =
    {
        (new Regex(@"(^|/)(bin|obj|tests?|\.git|\.vs)(/|$)", RegexOptions.IgnoreCase | RegexOptions.CultureInvariant), "build or intermediate directory"),
        (new Regex(@"(^|/)\.", RegexOptions.IgnoreCase | RegexOptions.CultureInvariant), "hidden file or folder"),
        (new Regex(@"\.(pdb|log|ilk|idb|exp|lib|obj|o|a|iobj|ipdb|pch|tlog|lastbuildstate|tmp|bak|user|suo)$", RegexOptions.IgnoreCase | RegexOptions.CultureInvariant), "build intermediate or log"),
        (new Regex(@"(^|/)(test-host\.exe|nethost\.dll|ck2net_standin\.dll|Ck2Net\.Api\.deps\.json)$", RegexOptions.IgnoreCase | RegexOptions.CultureInvariant), "test harness or host-only file"),
    };

    // Fails when a release path looks like a build intermediate, log, test harness or
    // host-only file.
    public static void AssertShippablePaths(IEnumerable<string> paths, string label)
    {
        foreach (string rel in paths)
        {
            foreach ((Regex pattern, string reason) in ShippableRules)
            {
                if (pattern.IsMatch(rel))
                {
                    throw new BuildException(
                        $"{label}: refusing unshippable path '{rel}' ({reason}). The release layout holds product files only; " +
                        "build intermediates, logs, harnesses and host-only files stay under build\\.");
                }
            }
        }
    }
}

public static class ArtifactRules
{
    private static readonly (Regex Pattern, string Reason)[] Rules =
    {
        (new Regex(@"(^|/)CK2game\.exe$", RegexOptions.IgnoreCase | RegexOptions.CultureInvariant), "game executable"),
        (new Regex(@"(^|/)(out|ghidra|decomp|decompiled|analysis|corpus)(/|$)", RegexOptions.IgnoreCase | RegexOptions.CultureInvariant), "working tree or decompiled-content path"),
        (new Regex(@"(?i)(^|/)(ledger|function-index|globals|manifest)[^/]*\.(csv|json)$", RegexOptions.CultureInvariant), "internal generator data file"),
        (new Regex(@"(?i)\.(ck2|cks|dds|tga|gfx|gui|txt|pdb|log|lib|obj|ilk|exp|tmp|bak|zip|7z|pdf)$", RegexOptions.CultureInvariant), "prohibited file type"),
    };

    private static readonly string[] AllowedExtensions = { ".exe", ".dll", ".bin", ".json", ".md", ".h" };
    private static readonly string[] AllowedBare = { "LICENSE", "NOTICE", "SHA256SUMS" };

    public static void AssertArtifactPathRules(IEnumerable<string> paths, string label)
    {
        foreach (string rel in paths)
        {
            foreach ((Regex pattern, string reason) in Rules)
            {
                if (pattern.IsMatch(rel))
                {
                    throw new BuildException($"{label}: refusing artifact path '{rel}' ({reason}). The release package carries product files only.");
                }
            }

            string leaf = rel.Split('/')[^1];
            string ext = Path.GetExtension(leaf).ToLowerInvariant();
            if (ext.Length > 0)
            {
                if (!AllowedExtensions.Contains(ext, StringComparer.OrdinalIgnoreCase))
                {
                    throw new BuildException(
                        $"{label}: refusing artifact path '{rel}' (extension '{ext}' is not in the artifact allowlist: {string.Join(" ", AllowedExtensions)}).");
                }
            }
            else if (!AllowedBare.Contains(leaf, StringComparer.OrdinalIgnoreCase))
            {
                throw new BuildException(
                    $"{label}: refusing artifact path '{rel}' (extensionless files allowed: {string.Join(" ", AllowedBare)}).");
            }
        }
    }
}
