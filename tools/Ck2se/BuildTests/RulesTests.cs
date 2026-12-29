using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using Ck2se.Build;

namespace Ck2se.BuildTests;

internal static class DeployGuardTests
{
    public static void Register(TestRunner runner)
    {
        runner.Add("deploy: ResolveDeployPath returns a full path", () =>
        {
            string resolved = DeployGuard.ResolveDeployPath("some\\relative\\path");
            Check.True(Path.IsPathFullyQualified(resolved), "expected a fully qualified path");
            Check.True(resolved.EndsWith("some\\relative\\path", StringComparison.OrdinalIgnoreCase));
        });

        runner.Add("deploy: IsPathInside handles children, equality, siblings and case", () =>
        {
            string root = Temp.Dir("ck2se-guard-");
            try
            {
                string parent = Path.Combine(root, "parent");
                string child = Path.Combine(parent, "child");
                string sibling = Path.Combine(root, "parent2");
                Check.True(DeployGuard.IsPathInside(child, parent));
                Check.True(DeployGuard.IsPathInside(parent, parent));
                Check.False(DeployGuard.IsPathInside(sibling, parent));
                Check.False(DeployGuard.IsPathInside(parent, child));
                Check.True(DeployGuard.IsPathInside(child.ToUpperInvariant(), parent.ToLowerInvariant()));
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("deploy: target named settings.txt is refused", () =>
        {
            string root = Temp.Dir("ck2se-guard-");
            try
            {
                Check.Throws<BuildException>(
                    () => DeployGuard.AssertSafeDeployTarget(Path.Combine(root, "settings.txt"), "--install-dir", null),
                    "names settings.txt");
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("deploy: existing file target is refused", () =>
        {
            string root = Temp.Dir("ck2se-guard-");
            try
            {
                string file = Path.Combine(root, "existing-file");
                File.WriteAllText(file, "x");
                Check.Throws<BuildException>(
                    () => DeployGuard.AssertSafeDeployTarget(file, "--mods-root", null),
                    "is an existing file, not a folder");
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("deploy: target inside a game installation is refused", () =>
        {
            string root = Temp.Dir("ck2se-guard-");
            try
            {
                string game = Path.Combine(root, "game");
                Directory.CreateDirectory(game);
                File.WriteAllText(Path.Combine(game, "CK2game.exe"), "stub");
                Check.Throws<BuildException>(
                    () => DeployGuard.AssertSafeDeployTarget(game, "--install-dir", null),
                    "is inside the CK2 game installation");
                Check.Throws<BuildException>(
                    () => DeployGuard.AssertSafeDeployTarget(Path.Combine(game, "mods", "ck2se"), "--install-dir", null),
                    "is inside the CK2 game installation");
                string sibling = Path.Combine(root, "game2", "mods");
                string resolved = DeployGuard.AssertSafeDeployTarget(sibling, "--install-dir", null);
                Check.Equal(Path.GetFullPath(sibling), resolved);
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("deploy: explicit game executable folder is refused", () =>
        {
            string root = Temp.Dir("ck2se-guard-");
            try
            {
                string gameDir = Path.Combine(root, "game-dir");
                Directory.CreateDirectory(gameDir);
                Check.Throws<BuildException>(
                    () => DeployGuard.AssertSafeDeployTarget(Path.Combine(gameDir, "ck2se"), "--install-dir", gameDir),
                    "inside the CK2 game installation");
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("deploy: CK2 user folder holding settings.txt is refused", () =>
        {
            string root = Temp.Dir("ck2se-guard-");
            try
            {
                string user = Path.Combine(root, "user");
                Directory.CreateDirectory(user);
                File.WriteAllText(Path.Combine(user, "settings.txt"), "stub");
                Check.Throws<BuildException>(
                    () => DeployGuard.AssertSafeDeployTarget(user, "--mods-root", null),
                    "holds the CK2 settings.txt");
                string sub = DeployGuard.AssertSafeDeployTarget(Path.Combine(user, "mod"), "--mods-root", null);
                Check.Equal(Path.GetFullPath(Path.Combine(user, "mod")), sub);
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("deploy: layout maps the staged tree into the install root", () =>
        {
            string root = Temp.Dir("ck2se-layout-");
            try
            {
                string repo = Path.Combine(root, "repo");
                string dist = Path.Combine(repo, "dist");
                IReadOnlyList<DistEntry> layout = DistLayout.Build(repo, "Release");
                foreach (DistEntry entry in layout)
                {
                    string staged = Path.Combine(dist, entry.Path.Replace('/', '\\'));
                    Directory.CreateDirectory(Path.GetDirectoryName(staged)!);
                    File.WriteAllText(staged, "x");
                }

                string install = Path.Combine(root, "install");
                List<DeployItem> items = DeployGuard.GetDeployItems(layout, dist, install);
                Check.Equal(16, items.Count);
                Check.Equal(Path.Combine(install, "CK2SE.exe"), items[0].Destination);
                Check.Equal(Path.Combine(install, "ck2se.dll"), items[1].Destination);
                Check.Equal(Path.Combine(install, "ck2al-3-3-3-0.bin"), items[2].Destination);
                Check.Equal(Path.Combine(install, "plugins", "ck2net.dll"), items[3].Destination);
                Check.Equal(Path.Combine(install, "plugins", "ck2ui.dll"), items[4].Destination);
                Check.Equal(Path.Combine(install, "plugins", "enginefixes.dll"), items[5].Destination);
                Check.Equal(Path.Combine(install, "plugins", "ck2keybind.dll"), items[6].Destination);
                Check.Equal(Path.Combine(install, "plugins", "managed", "ck2net.api.dll"), items[7].Destination);
                Check.Equal(Path.Combine(install, "include", "ck2se_plugin_api.h"), items[11].Destination);
                Check.Equal(Path.Combine(install, "include", "ck2se_hook.h"), items[12].Destination);
                Check.Equal(Path.Combine(install, "README.md"), items[13].Destination);
                Check.Equal(Path.Combine(install, "LICENSE"), items[14].Destination);
                Check.Equal(Path.Combine(install, "NOTICE"), items[15].Destination);

                File.Delete(Path.Combine(dist, "ck2se.dll"));
                Check.Throws<BuildException>(
                    () => DeployGuard.GetDeployItems(layout, dist, install),
                    "staged file");
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("deploy: a settings.txt destination is refused", () =>
        {
            string root = Temp.Dir("ck2se-layout-");
            try
            {
                string dist = Path.Combine(root, "dist");
                Directory.CreateDirectory(dist);
                string source = Path.Combine(dist, "settings.txt");
                File.WriteAllText(source, "x");
                var layout = new[] { new DistEntry("settings.txt", source) };
                Check.Throws<BuildException>(
                    () => DeployGuard.GetDeployItems(layout, dist, Path.Combine(root, "install")),
                    "would write settings.txt");
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });
    }
}

internal static class LayoutRuleTests
{
    public static void Register(TestRunner runner)
    {
        string[] expectedPaths =
        {
            "CK2SE.exe",
            "ck2se.dll",
            "ck2al-3-3-3-0.bin",
            "plugins/ck2net.dll",
            "plugins/ck2ui.dll",
            "plugins/enginefixes.dll",
            "plugins/ck2keybind.dll",
            "plugins/managed/ck2net.api.dll",
            "plugins/managed/ck2net.host.dll",
            "plugins/managed/ck2net.host.deps.json",
            "plugins/managed/ck2net.host.runtimeconfig.json",
            "include/ck2se_plugin_api.h",
            "include/ck2se_hook.h",
            "README.md",
            "LICENSE",
            "NOTICE",
        };

        runner.Add("layout: 16 files at the archive root in order", () =>
        {
            string repo = Path.Combine("sample-root");
            IReadOnlyList<DistEntry> layout = DistLayout.Build(repo, "Release");
            Check.Equal(16, layout.Count);
            Check.Equal(string.Join("|", expectedPaths), string.Join("|", layout.Select(entry => entry.Path)));
            Check.Equal(Path.Combine(repo, "build", "bin", "Release", "CK2SE.exe"), layout[0].Source);
            Check.Equal(Path.Combine(repo, "ck2al", "dist", "ck2al-3-3-3-0.bin"), layout[2].Source);
            Check.Equal(Path.Combine(repo, "build", "bin", "Release", "plugins", "ck2ui.dll"), layout[4].Source);
            Check.Equal(Path.Combine(repo, "build", "bin", "Release", "plugins", "enginefixes.dll"), layout[5].Source);
            Check.Equal(Path.Combine(repo, "build", "bin", "Release", "plugins", "ck2keybind.dll"), layout[6].Source);
            Check.Equal(Path.Combine(repo, "build", "bin", "Release", "ck2net", "managed", "ck2net.api.dll"), layout[7].Source);
            Check.Equal(Path.Combine(repo, "ck2se", "include", "ck2se_plugin_api.h"), layout[11].Source);
            Check.Equal(Path.Combine(repo, "ck2se", "include", "ck2se_hook.h"), layout[12].Source);
            Check.Equal(Path.Combine(repo, "README.md"), layout[13].Source);
            Check.Equal(Path.Combine(repo, "NOTICE"), layout[15].Source);
        });

        runner.Add("layout: debug config only changes the native bin folder", () =>
        {
            string repo = Path.Combine("sample-root");
            IReadOnlyList<DistEntry> layout = DistLayout.Build(repo, "Debug");
            Check.Equal(Path.Combine(repo, "build", "bin", "Debug", "CK2SE.exe"), layout[0].Source);
            Check.Equal(Path.Combine(repo, "README.md"), layout[13].Source);
        });

        runner.Add("layout: bundled mod files sit under mods/<id>/ before include/", () =>
        {
            string root = Temp.Dir("ck2se-layout-mod-");
            try
            {
                string modRoot = Path.Combine(root, "build", "bin", "Release", "mods", "ck2options");
                Directory.CreateDirectory(Path.Combine(modRoot, "ck2se", "net"));
                Directory.CreateDirectory(Path.Combine(modRoot, "ui"));
                File.WriteAllText(Path.Combine(modRoot, "ui", "index.html"), "x");
                File.WriteAllText(Path.Combine(modRoot, "ck2se", "net", "mod.json"), "{}");

                IReadOnlyList<DistEntry> layout = DistLayout.Build(root, "Release");
                Check.Equal(18, layout.Count);
                Check.Equal("mods/ck2options/ck2se/net/mod.json", layout[11].Path);
                Check.Equal("mods/ck2options/ui/index.html", layout[12].Path);
                Check.Equal(Path.Combine(modRoot, "ck2se", "net", "mod.json"), layout[11].Source);
                Check.Equal("include/ck2se_plugin_api.h", layout[13].Path);
                Check.Equal("NOTICE", layout[17].Path);
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("layout: shippable path guard accepts the layout", () =>
        {
            LayoutRules.AssertShippablePaths(expectedPaths, "stage dist");
            LayoutRules.AssertShippablePaths(new[] { "plugins/managed/ck2net.api.dll", "SHA256SUMS" }, "stage dist");
        });

        runner.Add("layout: shippable path guard refuses intermediates and harnesses", () =>
        {
            string[] bad =
            {
                "bin/x.dll", "obj/x.dll", "plugins/bin/x.dll", "plugins/obj/x.dll",
                "tests/x.dll", "test/x.dll", ".git/x", ".vs/x", ".hidden", "plugins/.hidden",
                "x.pdb", "plugins/x.log", "plugins/x.ilk", "plugins/x.idb", "plugins/x.exp",
                "plugins/x.lib", "plugins/x.obj", "plugins/x.o", "plugins/x.a", "plugins/x.tmp",
                "plugins/x.bak", "plugins/x.user", "plugins/x.suo", "plugins/x.tlog",
                "test-host.exe", "plugins/nethost.dll", "plugins/ck2net_standin.dll",
                "plugins/managed/ck2net.api.deps.json",
            };
            foreach (string path in bad)
            {
                Check.Throws<BuildException>(() => LayoutRules.AssertShippablePaths(new[] { path }, "stage dist"), "refusing unshippable path");
            }
        });

        runner.Add("artifacts: path rules accept layout extensions and bare names", () =>
        {
            var paths = expectedPaths.Concat(new[] { "SHA256SUMS" }).ToArray();
            ArtifactRules.AssertArtifactPathRules(paths, "archive");
            ArtifactRules.AssertArtifactPathRules(new[] { "LICENSE", "NOTICE", "SHA256SUMS" }, "archive");
            ArtifactRules.AssertArtifactPathRules(new[] { "include/ck2se_plugin_api.h", "include/ck2se_hook.h" }, "archive");
        });

        runner.Add("artifacts: path rules refuse prohibited names and types", () =>
        {
            string outDir = "o" + "ut";
            string[] bad =
            {
                "CK2game.exe", "plugins/CK2game.exe",
                outDir + "/x.dll", "ghidra/x.dll", "plugins/decomp/x.dll", "decompiled/x.dll",
                "analysis/x.dll", "corpus/x.dll",
                "ledger.csv", "plugins/function-index-1.json", "plugins/globals.json", "plugins/manifest.csv",
                "localisation/x.txt", "x.ck2", "x.cks", "x.dds", "x.tga",
                "x.gfx", "x.gui", "x.pdb", "x.log", "x.lib",
                "x.obj", "x.ilk", "x.exp", "x.tmp", "x.bak",
                "x.zip", "x.7z", "x.pdf",
            };
            foreach (string path in bad)
            {
                Check.Throws<BuildException>(() => ArtifactRules.AssertArtifactPathRules(new[] { path }, "archive"), "refusing artifact path");
            }
        });

        runner.Add("artifacts: path rules refuse unknown extensions and extensionless names", () =>
        {
            Check.Throws<BuildException>(
                () => ArtifactRules.AssertArtifactPathRules(new[] { "data.xyz" }, "archive"),
                "is not in the artifact allowlist");
            Check.Throws<BuildException>(
                () => ArtifactRules.AssertArtifactPathRules(new[] { "README" }, "archive"),
                "extensionless files allowed");
        });

        runner.Add("artifacts: path rules refuse the dropped sample mod extensions", () =>
        {
            Check.Throws<BuildException>(
                () => ArtifactRules.AssertArtifactPathRules(new[] { "hearthlight.mod" }, "archive"),
                "is not in the artifact allowlist");
            Check.Throws<BuildException>(
                () => ArtifactRules.AssertArtifactPathRules(new[] { "hearthlight/localisation/hearthlight.csv" }, "archive"),
                "is not in the artifact allowlist");
        });
    }
}

internal static class NoticeTests
{
    private static string RepoRoot()
    {
        DirectoryInfo? dir = new DirectoryInfo(AppContext.BaseDirectory);
        while (dir is not null)
        {
            if (File.Exists(Path.Combine(dir.FullName, "ck2se.cmd")) &&
                Directory.Exists(Path.Combine(dir.FullName, "ck2se", "include")))
            {
                return dir.FullName;
            }

            dir = dir.Parent;
        }

        throw new Exception("cannot locate the CK2SE repository root from the test binary location");
    }

    private static string NormalizeSpace(string text)
    {
        var builder = new StringBuilder(text.Length);
        bool pending = false;
        foreach (char c in text)
        {
            if (char.IsWhiteSpace(c))
            {
                pending = builder.Length > 0;
                continue;
            }

            if (pending)
            {
                builder.Append(' ');
                pending = false;
            }

            builder.Append(c);
        }

        return builder.ToString();
    }

    public static void Register(TestRunner runner)
    {
        runner.Add("notice: third-party notices cover nlohmann/json and the WebView2 SDK", () =>
        {
            string repo = RepoRoot();
            string notice = NormalizeSpace(File.ReadAllText(Path.Combine(repo, "NOTICE")));
            Check.Contains(notice, "nlohmann/json (MIT License), Copyright (c) 2013-2022 Niels Lohmann.");
            Check.Contains(notice, "Microsoft WebView2 SDK (Microsoft.Web.WebView2");
            Check.Contains(notice, "Copyright (C) Microsoft Corporation. All rights reserved.");
            Check.Contains(
                notice,
                "Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the documentation and/or other materials provided with the distribution.");
            Check.Contains(notice, "THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS");

            Check.Contains(notice, "React DOM and Scheduler (MIT License), Copyright (c) Meta Platforms, Inc. and affiliates");
            Check.Contains(notice, "classnames (MIT License), Copyright (c) 2018 Jed Watson");

            string cmake = File.ReadAllText(Path.Combine(repo, "ck2ui", "CMakeLists.txt"));
            const string marker = "set(CK2UI_WEBVIEW2_VERSION \"";
            int start = cmake.IndexOf(marker, StringComparison.Ordinal);
            Check.True(start >= 0, "CK2UI_WEBVIEW2_VERSION not found in ck2ui/CMakeLists.txt");
            start += marker.Length;
            int end = cmake.IndexOf('"', start);
            Check.True(end > start, "CK2UI_WEBVIEW2_VERSION value not terminated");
            string version = cmake.Substring(start, end - start);
            Check.Contains(notice, $"Microsoft.Web.WebView2 {version}");

            string packageLicense = Path.Combine(repo, "build", "third_party", "webview2", version, "LICENSE.txt");
            if (File.Exists(packageLicense))
            {
                string license = NormalizeSpace(File.ReadAllText(packageLicense));
                Check.Contains(notice, license, "NOTICE must reproduce the WebView2 SDK LICENSE.txt");
            }
        });
    }
}

internal static class PackagingRuleTests
{
    public static void Register(TestRunner runner)
    {
        runner.Add("packaging: SortedOrdinal uses ordinal order", () =>
        {
            string[] sorted = PackagingRules.SortedOrdinal(new[] { "b", "A", "a", "B" });
            Check.Equal("A|B|a|b", string.Join("|", sorted));
        });

        runner.Add("packaging: 13 layout paths make 14 archive entries", () =>
        {
            string[] layout = Enumerable.Range(0, 13).Select(index => "file-" + index.ToString("00")).ToArray();
            string[] entries = PackagingRules.ArchiveEntries(layout);
            Check.Equal(14, entries.Length);
            Check.True(entries.Contains("SHA256SUMS"));
            Check.Equal("SHA256SUMS", entries[0]);
            Check.Equal("file-00", entries[1]);
            Check.Equal("file-12", entries[13]);
            Check.Equal(14, PackagingRules.ArchiveEntries(layout.Reverse()).Length);
        });

        runner.Add("packaging: SHA256SUMS format is sha256sum compatible LF", () =>
        {
            var hashes = new Dictionary<string, string>(StringComparer.Ordinal)
            {
                { "b", "22" },
                { "a", "11" },
            };
            string text = PackagingRules.FormatSha256Sums(hashes, new[] { "a", "b" });
            Check.Equal("11  a\n22  b\n", text);
            Check.False(text.Contains('\r'));
        });

        runner.Add("packaging: sidecar and archive prefix rules", () =>
        {
            Check.Equal("abc  ck2se-0.1.0.zip\n", PackagingRules.SidecarText("abc", "ck2se-0.1.0.zip"));
            Check.Equal("ck2se-0.1.0", PackagingRules.ZipPrefix("0.1.0"));
            Check.Equal("ck2se-0.1.0", PackagingRules.ZipPrefixFromArchivePath(Path.Combine("copy", "ck2se-0.1.0.zip"), "fallback"));
            Check.Equal("renamed", PackagingRules.ZipPrefixFromArchivePath("renamed.zip", "fallback"));
            Check.Equal("UPPER", PackagingRules.ZipPrefixFromArchivePath("UPPER.ZIP", "fallback"));
            Check.Equal("fallback", PackagingRules.ZipPrefixFromArchivePath("noext", "fallback"));
            Check.Equal("ck2se-0.2.0-rc1", PackagingRules.ZipPrefix("0.2.0-rc1"));
            Check.True(PackagingRules.IsPackageOutput("ck2se-0.2.0-rc1.zip", "0.2.0-rc1"));
            Check.False(PackagingRules.IsPackageOutput("ck2se-0.2.0.zip", "0.2.0-rc1"));
        });

        runner.Add("packaging: package output names are recognised", () =>
        {
            Check.True(PackagingRules.IsPackageOutput("ck2se-0.1.0.zip", "0.1.0"));
            Check.True(PackagingRules.IsPackageOutput("ck2se-0.1.0.zip.sha256", "0.1.0"));
            Check.False(PackagingRules.IsPackageOutput("README.md", "0.1.0"));
            Check.False(PackagingRules.IsPackageOutput("ck2se-0.2.0.zip", "0.1.0"));
        });

        runner.Add("packaging: SHA-256 hex is lowercase", () =>
        {
            using var stream = new MemoryStream(Encoding.ASCII.GetBytes("abc"));
            Check.Equal("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", PackagingRules.Sha256Hex(stream));
            string root = Temp.Dir("ck2se-sha-");
            try
            {
                string file = Path.Combine(root, "abc.txt");
                File.WriteAllText(file, "abc");
                Check.Equal("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", PackagingRules.Sha256Hex(file));
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });
    }
}
