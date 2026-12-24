using System;
using System.Collections.Generic;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Text;

namespace Ck2se.Build;

public sealed partial class BuildContext
{
    private static void RemoveTree(string path)
    {
        if (Directory.Exists(path))
        {
            Directory.Delete(path, true);
        }
        else if (File.Exists(path))
        {
            File.Delete(path);
        }
    }

    public void CleanVerb()
    {
        string buildDir = PathOf("build");
        string distDir = PathOf("dist");
        if (DryRun)
        {
            WriteLine($"[build] dry-run: remove {buildDir} and {distDir}");
            if (All)
            {
                WriteLine("[build] dry-run: remove every bin/ and obj/ directory under the repository (except .git)");
            }

            return;
        }

        RemoveTree(buildDir);
        RemoveTree(distDir);
        if (All)
        {
            string[] targets;
            try
            {
                targets = Directory.EnumerateDirectories(RepoRoot, "*", SearchOption.AllDirectories).ToArray();
            }
            catch (IOException)
            {
                targets = Array.Empty<string>();
            }
            catch (UnauthorizedAccessException)
            {
                targets = Array.Empty<string>();
            }

            foreach (string dir in targets)
            {
                string name = Path.GetFileName(dir);
                if (!string.Equals(name, "bin", StringComparison.OrdinalIgnoreCase) &&
                    !string.Equals(name, "obj", StringComparison.OrdinalIgnoreCase))
                {
                    continue;
                }

                if (dir.IndexOf("\\.git\\", StringComparison.OrdinalIgnoreCase) >= 0 ||
                    dir.IndexOf("\\ck2al\\dist", StringComparison.OrdinalIgnoreCase) >= 0)
                {
                    continue;
                }

                try
                {
                    if (Directory.Exists(dir))
                    {
                        Directory.Delete(dir, true);
                    }
                }
                catch (IOException)
                {
                }
                catch (UnauthorizedAccessException)
                {
                }
            }

            WriteLine("[build] removed .NET bin/ and obj/ directories");
        }

        WriteLine($"[build] cleaned {buildDir}");
    }

    public string ResolveDeployInstallDir(string? gameExeDir)
    {
        string installArg = Options.InstallDir;
        if (string.IsNullOrEmpty(installArg))
        {
            string documents = DeployGuard.GetDocumentsDirectory();
            installArg = Path.Combine(documents, "Paradox Interactive", "Crusader Kings II", "ck2se");
        }

        return DeployGuard.AssertSafeDeployTarget(installArg, "--install-dir", gameExeDir);
    }

    public void DeployVerb()
    {
        string dist = PathOf("dist");
        if (!string.IsNullOrEmpty(GameExe))
        {
            if (!File.Exists(GameExe))
            {
                throw new BuildException(GameBuild.MissingGameExe(GameExe, "deploy guard"));
            }

            GameExeDir = Path.GetDirectoryName(DeployGuard.ResolveDeployPath(GameExe));
        }

        string installRoot = ResolveDeployInstallDir(GameExeDir);
        if (!Directory.Exists(dist))
        {
            throw new BuildException($"deploy: '{dist}' is missing. Run 'ck2se build' first.");
        }

        IReadOnlyList<DistEntry> layout = DistLayout.Build(RepoRoot, Config);
        List<DeployItem> items = DeployGuard.GetDeployItems(layout, dist, installRoot);
        WriteLine($"[build] deploy runtime -> {installRoot}");
        if (DryRun)
        {
            foreach (DeployItem item in items)
            {
                WriteLine($"[build] dry-run deploy: {item.Source} -> {item.Destination}");
            }

            WriteLine($"[build] dry-run deploy: {items.Count} file(s) would be placed; nothing was written.");
            return;
        }

        if (!Directory.Exists(installRoot))
        {
            Directory.CreateDirectory(installRoot);
        }

        foreach (DeployItem item in items)
        {
            string? parent = Path.GetDirectoryName(item.Destination);
            if (!string.IsNullOrEmpty(parent) && !Directory.Exists(parent))
            {
                Directory.CreateDirectory(parent);
            }

            File.Copy(item.Source, item.Destination, true);
            WriteLine($"[build] deploy: {item.Destination}");
        }

        WriteLine($"[build] deployed {items.Count} file(s).");
        string launcher = Path.Combine(installRoot, "CK2SE.exe");
        WriteLine($"[build] run: {launcher}   (add --game <CK2game.exe> if CK2 is not in the default Steam folder)");
    }

    public void PackageStage()
    {
        string version = GetReleaseVersion();
        string dist = PathOf("dist");
        string prefix = $"ck2se-{version}";
        string zipName = prefix + ".zip";
        string zipPath = Path.Combine(dist, zipName);
        string sidecarPath = Path.Combine(dist, zipName + ".sha256");
        string[] expected = PackagingRules.SortedOrdinal(DistLayout.Build(RepoRoot, Config).Select(entry => entry.Path));
        LayoutRules.AssertShippablePaths(expected, "package");
        string[] entries = PackagingRules.ArchiveEntries(expected);
        if (DryRun)
        {
            WriteLine(
                $"[build] dry-run package: zip {zipPath} with top-level folder {prefix}/ and {entries.Length} entries " +
                $"({expected.Length} layout files plus SHA256SUMS), checksum sidecar {sidecarPath}");
            WriteLine("[build] dry-run package: artifact path rules, version stamps, archive verification and publication gate run for the package");
            foreach (string rel in entries)
            {
                WriteLine($"[build] dry-run package:   {prefix}/{rel}");
            }

            return;
        }

        Dictionary<string, string> actualMap = GetDistFileMap(dist);
        AssertDistMatchesLayout(actualMap, expected, "package");
        AssertArtifactPayload(actualMap, version, "package");
        var hashByPath = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        foreach (string rel in expected)
        {
            hashByPath[rel] = PackagingRules.Sha256Hex(actualMap[rel]);
        }

        string sumsText = PackagingRules.FormatSha256Sums(hashByPath, expected);
        byte[] sumsBytes = Encoding.ASCII.GetBytes(sumsText);

        if (File.Exists(zipPath))
        {
            File.Delete(zipPath);
        }

        // Deterministic archive: ordinal entry order and a fixed timestamp, so the
        // bytes change only when a shipped file changes.
        var fixedTime = new DateTimeOffset(2000, 1, 1, 0, 0, 0, TimeSpan.Zero);
        using (ZipArchive archive = ZipFile.Open(zipPath, ZipArchiveMode.Create))
        {
            foreach (string rel in entries)
            {
                byte[] bytes = rel == "SHA256SUMS" ? sumsBytes : File.ReadAllBytes(actualMap[rel]);
                ZipArchiveEntry entry = archive.CreateEntry($"{prefix}/{rel}", CompressionLevel.Optimal);
                entry.LastWriteTime = fixedTime;
                using Stream stream = entry.Open();
                stream.Write(bytes, 0, bytes.Length);
            }
        }

        string zipHash = PackagingRules.Sha256Hex(zipPath);
        string sidecarText = PackagingRules.SidecarText(zipHash, zipName);
        File.WriteAllText(sidecarPath, sidecarText, Encoding.ASCII);
        if (!string.Equals(File.ReadAllText(sidecarPath), sidecarText, StringComparison.Ordinal))
        {
            throw new BuildException($"package: checksum sidecar '{sidecarPath}' did not round-trip.");
        }

        // Reopen the archive, verify names, entry bytes, manifest and sidecar, then
        // scan the archive payload with the publication gate patterns.
        string[] names = AssertArtifactArchive(zipPath, prefix, version, actualMap, requireSidecar: true);
        InvokeArtifactPublicationGate(zipPath, "publication gate (artifact archive)");
        long size = new FileInfo(zipPath).Length;
        WriteLine($"[build] package: {zipPath} ({names.Length} entries, {size} bytes, sha256 {zipHash})");
        WriteLine($"[build] checksums: {sidecarPath}");
        WriteLine($"[build] checksums: {prefix}/SHA256SUMS inside the archive");
        foreach (string name in names)
        {
            WriteLine($"[build]   {name}");
        }
    }

    public void PackageVerb()
    {
        _ = GetReleaseVersion();
        BuildStage();
        PackageStage();
    }

    public void ReleaseVerb()
    {
        _ = GetReleaseVersion();
        BuildStage();
        TestStage();
        PackageStage();
    }

    public void VerifyArtifactsVerb()
    {
        string version = GetReleaseVersion();
        string dist = PathOf("dist");
        string[] expected = PackagingRules.SortedOrdinal(DistLayout.Build(RepoRoot, Config).Select(entry => entry.Path));
        LayoutRules.AssertShippablePaths(expected, "verify-artifacts");
        string zipPath = !string.IsNullOrEmpty(Options.Zip) ? Options.Zip : Path.Combine(dist, $"ck2se-{version}.zip");
        if (DryRun)
        {
            WriteLine($"[build] dry-run verify-artifacts: layout {expected.Length} files under {dist}");
            WriteLine($"[build] dry-run verify-artifacts: artifact path rules, content markers, version stamps and publication gate on {dist}");
            if (!string.IsNullOrEmpty(Options.Zip) || File.Exists(zipPath))
            {
                WriteLine($"[build] dry-run verify-artifacts: archive entries, SHA256SUMS and checksum sidecar for {zipPath}");
            }

            return;
        }

        if (!Directory.Exists(dist))
        {
            throw new BuildException($"verify-artifacts: '{dist}' is missing. Run 'ck2se build' or 'package' first.");
        }

        Dictionary<string, string> map = GetDistFileMap(dist);
        // The package outputs live beside the staged tree in dist\; drop the expected
        // archive and sidecar for the layout check so a finished package verifies.
        foreach (string packageOutput in new[] { $"ck2se-{version}.zip", $"ck2se-{version}.zip.sha256" })
        {
            map.Remove(packageOutput);
        }

        AssertDistMatchesLayout(map, expected, "verify-artifacts");
        AssertArtifactPayload(map, version, "verify-artifacts");
        if (!string.IsNullOrEmpty(Options.Zip) && !File.Exists(zipPath))
        {
            throw new BuildException($"verify-artifacts: archive '{zipPath}' not found.");
        }

        if (File.Exists(zipPath))
        {
            string prefix = $"ck2se-{version}";
            if (!string.IsNullOrEmpty(Options.Zip))
            {
                prefix = PackagingRules.ZipPrefixFromArchivePath(zipPath, prefix);
            }

            bool requireSidecar = string.IsNullOrEmpty(Options.Zip);
            string[] names = AssertArtifactArchive(zipPath, prefix, version, map, requireSidecar);
            InvokeArtifactPublicationGate(zipPath, "publication gate (artifact archive)");
            string zipHash = PackagingRules.Sha256Hex(zipPath);
            WriteLine($"[build] verify-artifacts: {zipPath} ({names.Length} entries, sha256 {zipHash})");
        }
        else
        {
            InvokeArtifactPublicationGate(dist, "publication gate (artifact tree)");
        }

        WriteLine($"[build] verify-artifacts: {expected.Length} layout file(s) and artifact checks ok");
    }

    // --- legacy native CMake driver ----------------------------------------------
    // Kept verbatim in behaviour for existing scripts that invoke the tool with the
    // original flags and no verb.

    private string FindCMakeLegacy()
    {
        if (!string.IsNullOrEmpty(Options.CMake))
        {
            if (!File.Exists(Options.CMake) && !Directory.Exists(Options.CMake))
            {
                throw new BuildException($"cmake not found at '{Options.CMake}'.");
            }

            return Path.GetFullPath(Options.CMake);
        }

        string? onPath = ToolchainDiscovery.FindOnPath("cmake.exe", "cmake.cmd", "cmake.bat");
        if (onPath is not null)
        {
            return onPath;
        }

        string? install = !string.IsNullOrEmpty(Options.VsRoot) ? Options.VsRoot : null;
        if (string.IsNullOrEmpty(install))
        {
            string programFilesX86 = Environment.GetEnvironmentVariable("ProgramFiles(x86)") ?? "";
            string vswhere = Path.Combine(programFilesX86, "Microsoft Visual Studio", "Installer", "vswhere.exe");
            if (File.Exists(vswhere))
            {
                (int _, string output) = ToolchainDiscovery.RunCaptureStdout(
                    vswhere,
                    new[]
                    {
                        "-latest", "-products", "*",
                        "-requires", "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
                        "-property", "installationPath",
                    });
                install = output
                    .Split(new[] { "\r\n", "\n" }, StringSplitOptions.None)
                    .Select(line => line.Trim())
                    .FirstOrDefault(line => line.Length > 0);
            }
        }

        if (!string.IsNullOrEmpty(install))
        {
            string candidate = Path.Combine(install, "Common7", "IDE", "CommonExtensions", "Microsoft", "CMake", "CMake", "bin", "cmake.exe");
            if (File.Exists(candidate))
            {
                return candidate;
            }
        }

        throw new BuildException("cmake not found on PATH or in a Visual Studio install. Pass --cmake <path> or --vs-root <Visual Studio install>.");
    }

    private static string FindCTestLegacy(string cmakeExe)
    {
        string sibling = Path.Combine(Path.GetDirectoryName(cmakeExe) ?? "", "ctest.exe");
        if (File.Exists(sibling))
        {
            return sibling;
        }

        string? onPath = ToolchainDiscovery.FindOnPath("ctest.exe", "ctest.cmd", "ctest.bat");
        if (onPath is not null)
        {
            return onPath;
        }

        throw new BuildException("ctest not found beside cmake or on PATH.");
    }

    public void InvokeLegacyNative()
    {
        Directory.SetCurrentDirectory(RepoRoot);
        string cmakeExe = FindCMakeLegacy();
        if (Options.Clean)
        {
            string build = PathOf("build");
            RemoveTree(build);
        }

        string cache = PathOf("build", "CMakeCache.txt");
        if (Options.Configure || !File.Exists(cache))
        {
            int code = RunDirect(cmakeExe, new[] { "--preset", "default" });
            if (code != 0)
            {
                throw new BuildException($"cmake configure failed with exit code {code}");
            }
        }

        if (!Options.Configure || Options.Targets.Count > 0)
        {
            var buildArgs = new List<string> { "--build", "--preset", Preset };
            foreach (string name in Options.Targets)
            {
                buildArgs.Add("--target");
                buildArgs.Add(name);
            }

            int code = RunDirect(cmakeExe, buildArgs);
            if (code != 0)
            {
                throw new BuildException($"cmake build failed with exit code {code}");
            }
        }

        if (Options.Test)
        {
            string ctestExe = FindCTestLegacy(cmakeExe);
            int code = RunDirect(ctestExe, new[] { "--preset", Preset });
            if (code != 0)
            {
                throw new BuildException($"ctest failed with exit code {code}");
            }
        }
    }
}
