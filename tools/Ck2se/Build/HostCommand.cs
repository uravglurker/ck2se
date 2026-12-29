using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Net;
using System.Net.Sockets;
using System.Text;
using System.Threading.Tasks;

namespace Ck2se.Build;

public sealed partial class BuildContext
{
    private sealed record HostFixture(string Name, string Project, string Assembly, string[] Extra, bool NoDeps);

    private HostFixture[] HostFixtures()
    {
        return new[]
        {
            new HostFixture("good", PathOf("ck2net", "Host", "test-mods", "Good", "Good.csproj"), "Good", Array.Empty<string>(), false),
            new HostFixture("bad", PathOf("ck2net", "Host", "test-mods", "Bad", "Bad.csproj"), "Bad", Array.Empty<string>(), false),
            new HostFixture("native", PathOf("ck2net", "Host", "test-mods", "Native", "Native.csproj"), "Native", new[] { "StandinWrapper.dll" }, false),
            new HostFixture("native-dup", PathOf("ck2net", "Host", "test-mods", "NativeDup", "NativeDup.csproj"), "NativeDup", new[] { "StandinWrapper.dll" }, true),
            new HostFixture("preserved", PathOf("ck2net", "Host", "test-mods", "Preserved", "Preserved.csproj"), "Preserved", Array.Empty<string>(), false),
            new HostFixture("roundtrip", PathOf("ck2net", "Host", "test-mods", "RoundTrip", "RoundTrip.csproj"), "RoundTrip", Array.Empty<string>(), false),
            new HostFixture("http", PathOf("ck2net", "Host", "test-mods", "Http", "Http.csproj"), "Http", Array.Empty<string>(), false),
            new HostFixture("httpdup", PathOf("ck2net", "Host", "test-mods", "HttpDup", "HttpDup.csproj"), "HttpDup", Array.Empty<string>(), false),
            new HostFixture("ui", PathOf("ck2net", "Host", "test-mods", "Ui", "Ui.csproj"), "Ui", Array.Empty<string>(), false),
            new HostFixture("keybind", PathOf("ck2net", "Host", "test-mods", "Keybind", "Keybind.csproj"), "Keybind", Array.Empty<string>(), false),
            new HostFixture("hearthlight", PathOf("samples", "Hearthlight", "Hearthlight.csproj"), "Hearthlight", Array.Empty<string>(), false),
            new HostFixture("ck2net_verify", PathOf("samples", "ck2net_verify", "ck2net_verify.csproj"), "ck2net_verify", Array.Empty<string>(), false),
        };
    }

    private static void WriteAsciiFile(string path, string content)
    {
        string? parent = Path.GetDirectoryName(path);
        if (!string.IsNullOrEmpty(parent))
        {
            Directory.CreateDirectory(parent);
        }

        File.WriteAllText(path, content, Encoding.ASCII);
    }

    private static void CopyFileChecked(string source, string destination, string missingMessage)
    {
        if (!File.Exists(source))
        {
            throw new BuildException(missingMessage);
        }

        string? parent = Path.GetDirectoryName(destination);
        if (!string.IsNullOrEmpty(parent))
        {
            Directory.CreateDirectory(parent);
        }

        File.Copy(source, destination, true);
    }

    private void CopyHostFixture(HostFixture fixture, string modsDir)
    {
        string source = Path.Combine(Path.GetDirectoryName(fixture.Project) ?? "", "bin", "Release", "net10.0");
        string target = Path.Combine(modsDir, fixture.Name);
        if (!Directory.Exists(source))
        {
            throw new BuildException($"mod output not found at '{source}'.");
        }

        if (Directory.Exists(target))
        {
            Directory.Delete(target, true);
        }

        Directory.CreateDirectory(target);
        foreach (string suffix in new[] { ".dll", ".pdb", ".deps.json", ".runtimeconfig.json" })
        {
            if (fixture.NoDeps && suffix == ".deps.json")
            {
                continue;
            }

            string file = fixture.Assembly + suffix;
            string path = Path.Combine(source, file);
            CopyFileChecked(path, Path.Combine(target, file), $"expected mod file '{path}' is missing.");
        }

        foreach (string file in fixture.Extra)
        {
            string path = Path.Combine(source, file);
            CopyFileChecked(path, Path.Combine(target, file), $"expected dependency '{path}' is missing.");
        }

        if (File.Exists(Path.Combine(target, "ck2net.api.dll")))
        {
            throw new BuildException($"fixture '{fixture.Name}' ships ck2net.api.dll; the host provides it.");
        }
    }

    private void CopyGoodHostFixture(string modsDir, string target, string[] extra)
    {
        string good = Path.Combine(modsDir, "good");
        if (Directory.Exists(target))
        {
            Directory.Delete(target, true);
        }

        Directory.CreateDirectory(target);
        foreach (string pattern in new[] { "*.dll", "*.deps.json", "*.runtimeconfig.json" })
        {
            foreach (string file in Directory.GetFiles(good, pattern, SearchOption.TopDirectoryOnly))
            {
                File.Copy(file, Path.Combine(target, Path.GetFileName(file)), true);
            }
        }

        foreach (string file in extra)
        {
            File.Copy(file, Path.Combine(target, Path.GetFileName(file)), true);
        }
    }

    // Static UI fixture tree: the loaded Http mod ships <mod>\ui files, a folder under mods\
    // that is not loaded proves unloaded mods are never served.
    private static void WriteUiFixtures(string modsDir)
    {
        string ui = Path.Combine(modsDir, "http", "ui");
        WriteAsciiFile(Path.Combine(ui, "index.html"),
            "<!DOCTYPE html>\n<html><body><h1>httptest-ui</h1></body></html>\n");
        WriteAsciiFile(Path.Combine(ui, "panel", "index.html"),
            "<!DOCTYPE html>\n<html><body><h1>httptest-panel</h1></body></html>\n");
        WriteAsciiFile(Path.Combine(ui, "assets", "app.js"), "var ui = \"httptest-js\";\n");
        WriteAsciiFile(Path.Combine(ui, "noindex", "keep.txt"), "httptest-noindex\n");
        WriteAsciiFile(Path.Combine(modsDir, "httpdup", "ui", "index.html"),
            "<!DOCTYPE html>\n<html><body><h1>httpdup-ui</h1></body></html>\n");

        var types = new (string Name, string Body)[]
        {
            ("page.html", "fixture-html"),
            ("style.css", "fixture-css"),
            ("app.mjs", "fixture-mjs"),
            ("data.json", "fixture-json"),
            ("icon.svg", "fixture-svg"),
            ("image.png", "fixture-png"),
            ("image.jpg", "fixture-jpg"),
            ("image.jpeg", "fixture-jpeg"),
            ("image.webp", "fixture-webp"),
            ("image.gif", "fixture-gif"),
            ("favicon.ico", "fixture-ico"),
            ("font.woff", "fixture-woff"),
            ("font.woff2", "fixture-woff2"),
            ("font.ttf", "fixture-ttf"),
            ("font.otf", "fixture-otf"),
            ("app.js.map", "fixture-map"),
            ("app.wasm", "fixture-wasm"),
            ("note.txt", "fixture-txt"),
            ("clip.wav", "fixture-wav"),
            ("clip.ogg", "fixture-ogg"),
            ("clip.mp3", "fixture-mp3"),
            ("blob.bin", "fixture-bin"),
        };
        foreach ((string name, string body) in types)
            WriteAsciiFile(Path.Combine(ui, "types", name), body + "\n");

        WriteAsciiFile(Path.Combine(modsDir, "disabled", "ui", "secret.txt"), "disabled-mod-secret\n");
    }

    // Synthetic asset roots: the loaded Http mod is the early mod, HttpDup the later overlay
    // winner, and the unloaded disabled folder must never shadow an active mod or game file.
    private static void WriteAssetFixtures(string modsDir)
    {
        string early = Path.Combine(modsDir, "http");
        WriteAsciiFile(Path.Combine(early, "gfx", "overlay.png"), "mod-early-overlay\n");
        WriteAsciiFile(Path.Combine(early, "gfx", "modone.png"), "mod-early-only\n");
        WriteAsciiFile(Path.Combine(early, "gfx", "precedence.png"), "mod-early-precedence\n");
        WriteAsciiFile(Path.Combine(early, "sound", "over.wav"), "mod-early-sound");
        WriteAsciiFile(Path.Combine(early, "sound", "early.wav"), "early-wav-data");
        WriteAsciiFile(Path.Combine(early, "music", "early.ogg"), "early-ogg");
        WriteAsciiFile(Path.Combine(early, "fonts", "modearly.woff"), "early-woff");
        WriteAsciiFile(Path.Combine(early, "gfx", "fonts", "modgfx.ttf"), "early-gfx-ttf");
        WriteAsciiFile(Path.Combine(early, "localisation", "over.txt"), "early-over-txt");
        WriteAsciiFile(Path.Combine(early, "common", "early.csv"), "early,csv");
        WriteAsciiFile(Path.Combine(early, "interface", "early.gui"), "early-gui");
        WriteAsciiFile(Path.Combine(early, "history", "early.yml"), "early-yml");
        WriteAsciiFile(Path.Combine(early, "map", "early.json"), "{\"early\":true}");

        string later = Path.Combine(modsDir, "httpdup");
        WriteAsciiFile(Path.Combine(later, "gfx", "overlay.png"), "mod-later-overlay\n");
        WriteAsciiFile(Path.Combine(later, "gfx", "modtwo.png"), "mod-later-only\n");
        WriteAsciiFile(Path.Combine(later, "sound", "over.wav"), "mod-later-sound");
        WriteAsciiFile(Path.Combine(later, "music", "over.ogg"), "mod-later-ogg");
        WriteAsciiFile(Path.Combine(later, "fonts", "modlater.woff2"), "later-woff2");
        WriteAsciiFile(Path.Combine(later, "localisation", "over.txt"), "later-over-txt");
        WriteAsciiFile(Path.Combine(later, "common", "over.csv"), "later,over");

        WriteAsciiFile(Path.Combine(modsDir, "disabled", "gfx", "disabled.png"), "disabled-png\n");
    }

    private void AssertManagedPayload(string managedDir)
    {
        foreach (string name in new[] { "ck2net.host.dll", "ck2net.host.deps.json", "ck2net.host.runtimeconfig.json", "ck2net.api.dll" })
        {
            string path = Path.Combine(managedDir, name);
            if (!File.Exists(path))
            {
                throw new BuildException($"managed payload incomplete: '{path}' is missing.");
            }
        }

        string runtimeConfig = Path.Combine(managedDir, "ck2net.host.runtimeconfig.json");
        if (File.ReadAllText(runtimeConfig).IndexOf("Microsoft.AspNetCore.App", StringComparison.Ordinal) < 0)
        {
            throw new BuildException($"managed runtimeconfig does not name Microsoft.AspNetCore.App: {runtimeConfig}");
        }
    }

    private void HostBuild(bool clean, bool run)
    {
        string buildDir = PathOf("build", "bin", Config, "ck2net");
        string managedDir = Path.Combine(buildDir, "managed");
        string fixturesDir = PathOf("build", "ck2net-fixtures");
        string modsDir = Path.Combine(fixturesDir, "mods");
        WriteLine($"[ck2net] dotnet:  {Toolchain.DotnetExe}");
        WriteLine($"[ck2net] nethost: {Toolchain.HostPackNativeDir}");

        if (clean)
        {
            if (!DryRun)
            {
                RemoveTree(PathOf("build"));
            }

            InvokeCMakeConfigure();
            InvokeTool(
                $"native build: cmake --build --preset {Preset}",
                Toolchain.CMakeExe,
                new[] { "--build", "--preset", Preset, "--parallel" });
            if (!DryRun)
            {
                RemoveTree(buildDir);
            }
        }

        if (!DryRun)
        {
            Directory.CreateDirectory(buildDir);
            Directory.CreateDirectory(managedDir);
        }

        // Fixture and sample projects resolve Ck2Net.Api through CK2SE_DIR; point it at the
        // folder this build writes so a standalone run works on a clean checkout.
        Environment.SetEnvironmentVariable("CK2SE_DIR", managedDir);

        WriteLine("[ck2net] managed host");
        string hostFingerprint = ComputeTreeFingerprint(
            new[] { "ck2net/Host/Managed", "ck2net/Api" },
            null,
            new[] { "Directory.Build.props", "global.json", "VERSION" },
            "dotnet=" + Toolchain.DotnetVersion + ";config=" + Config);
        string[] hostOutputs =
        {
            Path.Combine(managedDir, "ck2net.host.dll"),
            Path.Combine(managedDir, "ck2net.api.dll"),
            Path.Combine(managedDir, "ck2net.host.deps.json"),
            Path.Combine(managedDir, "ck2net.host.runtimeconfig.json"),
        };
        if (!DryRun && TryUseStamp("ck2net-host-" + Config, hostFingerprint, hostOutputs))
        {
            WriteLine("[ck2net] managed host up to date; skipping dotnet build");
        }
        else
        {
            InvokeTool(
                "dotnet build ck2net managed host",
                Toolchain.DotnetExe,
                new[]
                {
                    "build", PathOf("ck2net", "Host", "Managed", "CK2NET.Host.csproj"),
                    "-c", "Release", "-o", managedDir, "--nologo",
                });
            if (!DryRun)
            {
                SaveStamp("ck2net-host-" + Config, hostFingerprint);
            }
        }

        WriteLine("[ck2net] native stand-in and harness");
        string nativeFingerprint = NativeFingerprint();
        string[] nativeTargetOutputs =
        {
            Path.Combine(buildDir, "test-host.exe"),
            Path.Combine(buildDir, "nethost.dll"),
            Path.Combine(managedDir, "ck2net_standin.dll"),
            Path.Combine(managedDir, "ck2ui_standin.dll"),
            Path.Combine(managedDir, "ck2ui_standin_nogetapi.dll"),
            Path.Combine(managedDir, "ck2keybind_standin.dll"),
            Path.Combine(managedDir, "ck2keybind_standin_nogetapi.dll"),
        };
        if (!DryRun && TryUseAnyStamp(
                new[] { "native-" + Config, "ck2net-native-targets-" + Config },
                nativeFingerprint, nativeTargetOutputs))
        {
            WriteLine("[ck2net] native stand-in and harness up to date; skipping cmake --build");
        }
        else
        {
            if (!clean && !File.Exists(PathOf("build", "CMakeCache.txt")))
            {
                InvokeCMakeConfigure();
            }

            InvokeTool(
                $"native build: cmake --build --preset {Preset} --target ck2net_standin --target ck2ui_standin --target ck2ui_standin_nogetapi --target ck2keybind_standin --target ck2keybind_standin_nogetapi --target test-host",
                Toolchain.CMakeExe,
                new[] { "--build", "--preset", Preset, "--parallel", "--target", "ck2net_standin", "--target", "ck2ui_standin", "--target", "ck2ui_standin_nogetapi", "--target", "ck2keybind_standin", "--target", "ck2keybind_standin_nogetapi", "--target", "test-host" });
            if (!DryRun)
            {
                SaveStamp("ck2net-native-targets-" + Config, nativeFingerprint);
            }
        }
        if (!DryRun && !File.Exists(Path.Combine(managedDir, "ck2net_standin.dll")))
        {
            throw new BuildException($"native stand-in build failed: ck2net_standin.dll is missing from '{managedDir}'.");
        }
        if (!DryRun && !File.Exists(Path.Combine(managedDir, "ck2ui_standin.dll")))
        {
            throw new BuildException($"native UI stand-in build failed: ck2ui_standin.dll is missing from '{managedDir}'.");
        }
        if (!DryRun && !File.Exists(Path.Combine(managedDir, "ck2ui_standin_nogetapi.dll")))
        {
            throw new BuildException($"native UI no-getapi stand-in build failed: ck2ui_standin_nogetapi.dll is missing from '{managedDir}'.");
        }
        if (!DryRun && !File.Exists(Path.Combine(managedDir, "ck2keybind_standin.dll")))
        {
            throw new BuildException($"native keybind stand-in build failed: ck2keybind_standin.dll is missing from '{managedDir}'.");
        }
        if (!DryRun && !File.Exists(Path.Combine(managedDir, "ck2keybind_standin_nogetapi.dll")))
        {
            throw new BuildException($"native keybind no-getapi stand-in build failed: ck2keybind_standin_nogetapi.dll is missing from '{managedDir}'.");
        }

        HostFixture[] fixtures = HostFixtures();
        WriteLine("[ck2net] test mods");
        string helperProject = PathOf("ck2net", "Host", "test-mods", "Helper", "Helper.csproj");
        string helperDll = PathOf("ck2net", "Host", "test-mods", "Helper", "bin", "Release", "net10.0", "Helper.dll");
        // Fixtures share Ck2Net.Api and StandinWrapper project references; build those once
        // before the parallel pass, which uses --no-dependencies, so two dotnet builds never
        // write the same project output at once.
        var sharedBuilds = new (string Label, string Project)[]
        {
            ("dotnet build ck2net api", PathOf("ck2net", "Api", "Ck2Net.Api.csproj")),
            ("dotnet build fixture standin wrapper", PathOf("ck2net", "Host", "test-mods", "StandinWrapper", "StandinWrapper.csproj")),
        };
        if (DryRun)
        {
            foreach ((string label, string project) in sharedBuilds)
            {
                InvokeTool(
                    label,
                    Toolchain.DotnetExe,
                    new[] { "build", project, "-c", "Release", "--nologo" });
            }

            foreach (HostFixture fixture in fixtures)
            {
                InvokeTool(
                    $"dotnet build fixture {fixture.Name}",
                    Toolchain.DotnetExe,
                    new[] { "build", fixture.Project, "-c", "Release", "--nologo", "--no-dependencies" });
            }

            InvokeTool(
                "dotnet build fixture helper",
                Toolchain.DotnetExe,
                new[] { "build", helperProject, "-c", "Release", "--nologo", "--no-dependencies" });
            WriteLine("[ck2net] dry-run: fixture copies, managed payload check and fixture runs skipped");
            return;
        }

        string fixturesFingerprint = ComputeTreeFingerprint(
            new[] { "ck2net/Host/test-mods", "samples/Hearthlight", "samples/ck2net_verify", "ck2net/Api" },
            null,
            new[] { "Directory.Build.props", "global.json", "VERSION" },
            "dotnet=" + Toolchain.DotnetVersion);
        var fixtureOutputs = new List<string> { helperDll };
        string helperDir = Path.GetDirectoryName(helperDll) ?? "";
        fixtureOutputs.Add(Path.Combine(helperDir, "Helper.pdb"));
        fixtureOutputs.Add(Path.Combine(helperDir, "Helper.deps.json"));
        foreach (HostFixture fixture in fixtures)
        {
            string outputDir = Path.Combine(Path.GetDirectoryName(fixture.Project) ?? "", "bin", "Release", "net10.0");
            foreach (string suffix in new[] { ".dll", ".pdb", ".deps.json", ".runtimeconfig.json" })
            {
                fixtureOutputs.Add(Path.Combine(outputDir, fixture.Assembly + suffix));
            }

            foreach (string extra in fixture.Extra)
            {
                fixtureOutputs.Add(Path.Combine(outputDir, extra));
                fixtureOutputs.Add(Path.Combine(outputDir, Path.ChangeExtension(extra, ".pdb")));
            }
        }

        if (!DryRun && TryUseStamp("ck2net-fixtures", fixturesFingerprint, fixtureOutputs.ToArray()))
        {
            WriteLine("[ck2net] test mods up to date; skipping dotnet build");
        }
        else
        {
            foreach ((string label, string project) in sharedBuilds)
            {
                (int code, string output) = RunCapturedTool(
                    Toolchain.DotnetExe,
                    new[] { "build", project, "-c", "Release", "--nologo" },
                    RepoRoot);
                PrintCapturedTool(label, code, output);
            }

            var fixtureBuilds = fixtures
                .Select(fixture => ($"dotnet build fixture {fixture.Name}", fixture.Project))
                .Append(("dotnet build fixture helper", helperProject))
                .ToArray();
            Task<(int Code, string Output)>[] fixtureTasks = fixtureBuilds
                .Select(build => Task.Run(() => RunCapturedTool(
                    Toolchain.DotnetExe,
                    new[] { "build", build.Item2, "-c", "Release", "--nologo", "--no-dependencies" },
                    RepoRoot)))
                .ToArray();
            Task.WaitAll(fixtureTasks);
            for (int i = 0; i < fixtureBuilds.Length; i++)
            {
                PrintCapturedTool(fixtureBuilds[i].Item1, fixtureTasks[i].Result.Code, fixtureTasks[i].Result.Output);
            }

            SaveStamp("ck2net-fixtures", fixturesFingerprint);
        }

        if (DryRun)
        {
            return;
        }

        string legacyMods = Path.Combine(buildDir, "mods");
        if (Directory.Exists(legacyMods))
        {
            Directory.Delete(legacyMods, true);
        }

        if (Directory.Exists(modsDir))
        {
            DeleteTreeSafe(modsDir);
        }

        Directory.CreateDirectory(modsDir);
        foreach (HostFixture fixture in fixtures)
        {
            CopyHostFixture(fixture, modsDir);
        }

        // The duplicate fixture carries its own copy of the native library. The loader must warn
        // and use the host's; with no .deps.json the mod's folder would otherwise be the probe.
        File.Copy(Path.Combine(managedDir, "ck2net_standin.dll"), Path.Combine(modsDir, "native-dup", "ck2net_standin.dll"), true);

        // Name the entry so the folder's native/helper dlls are not scanned as mod candidates,
        // exactly as a mod that ships a package must (docs/ck2net.md, The mod folder).
        WriteAsciiFile(Path.Combine(modsDir, "native", "mod.json"), "{ \"entry\": \"Native.dll\" }");
        WriteAsciiFile(Path.Combine(modsDir, "native-dup", "mod.json"), "{ \"entry\": \"NativeDup.dll\" }");

        if (!File.Exists(helperDll))
        {
            throw new BuildException($"expected helper assembly '{helperDll}' is missing.");
        }

        CopyGoodHostFixture(modsDir, Path.Combine(modsDir, "mixed"), new[] { helperDll });
        CopyGoodHostFixture(modsDir, Path.Combine(modsDir, "mixed-entry"), new[] { helperDll });
        CopyGoodHostFixture(modsDir, Path.Combine(modsDir, "dup"), Array.Empty<string>());
        WriteAsciiFile(Path.Combine(modsDir, "mixed-entry", "mod.json"), "{ \"entry\": \"Good.dll\" }");
        WriteUiFixtures(modsDir);
        WriteAssetFixtures(modsDir);

        AssertManagedPayload(managedDir);
        WriteLine($"[ck2net] built {Path.Combine(buildDir, "test-host.exe")}");

        if (run)
        {
            RunHostFixtures(buildDir, fixturesDir, managedDir);
        }
    }

    private sealed class FixtureGroup
    {
        public StringBuilder Text { get; } = new();
        public int Runs { get; set; }
        public string? Error { get; set; }
        public string WorkingDirectory { get; set; } = string.Empty;
    }

    // Hold every listener open until all ports are picked, so parallel fixture groups never
    // share a loopback port that the OS just handed back to the ephemeral pool.
    private static int[] PickFreeLoopbackPorts(int count)
    {
        var listeners = new List<TcpListener>(count);
        try
        {
            for (int i = 0; i < count; i++)
            {
                var listener = new TcpListener(IPAddress.Loopback, 0);
                listener.Start();
                listeners.Add(listener);
            }

            return listeners.Select(l => ((IPEndPoint)l.LocalEndpoint).Port).ToArray();
        }
        finally
        {
            foreach (TcpListener listener in listeners)
            {
                listener.Stop();
            }
        }
    }

    private static void DeleteTreeSafe(string path)
    {
        if (!Directory.Exists(path))
        {
            return;
        }

        foreach (string entry in Directory.EnumerateFileSystemEntries(path))
        {
            FileAttributes attributes = File.GetAttributes(entry);
            if ((attributes & FileAttributes.ReparsePoint) != 0)
            {
                if ((attributes & FileAttributes.Directory) != 0)
                {
                    Directory.Delete(entry);
                }
                else
                {
                    File.Delete(entry);
                }
            }
            else if ((attributes & FileAttributes.Directory) != 0)
            {
                DeleteTreeSafe(entry);
            }
            else
            {
                File.Delete(entry);
            }
        }

        Directory.Delete(path);
    }

    private static void CopyTree(string source, string destination)
    {
        DeleteTreeSafe(destination);
        Directory.CreateDirectory(destination);
        foreach (string dir in Directory.EnumerateDirectories(source, "*", SearchOption.AllDirectories))
        {
            if ((File.GetAttributes(dir) & FileAttributes.ReparsePoint) != 0)
            {
                continue;
            }

            Directory.CreateDirectory(Path.Combine(destination, Path.GetRelativePath(source, dir)));
        }

        foreach (string file in Directory.EnumerateFiles(source, "*", SearchOption.AllDirectories))
        {
            string parent = Path.GetDirectoryName(file) ?? string.Empty;
            if (parent.Length > 0 && (File.GetAttributes(parent) & FileAttributes.ReparsePoint) != 0)
            {
                continue;
            }

            string target = Path.Combine(destination, Path.GetRelativePath(source, file));
            Directory.CreateDirectory(Path.GetDirectoryName(target) ?? destination);
            File.Copy(file, target, true);
        }
    }

    private static void SyncCopyFile(string source, string destination)
    {
        FileInfo from = new(source);
        FileInfo to = new(destination);
        if (to.Exists && to.Length == from.Length && to.LastWriteTimeUtc == from.LastWriteTimeUtc)
        {
            return;
        }

        string? parent = Path.GetDirectoryName(destination);
        if (!string.IsNullOrEmpty(parent))
        {
            Directory.CreateDirectory(parent);
        }

        File.Copy(source, destination, true);
    }

    private void SyncDeleteIfUnlocked(string path, string rootDirectory)
    {
        try
        {
            if (File.Exists(path))
            {
                File.SetAttributes(path, FileAttributes.Normal);
                File.Delete(path);
            }
        }
        catch (Exception ex) when (ex is IOException || ex is UnauthorizedAccessException)
        {
            string processes = DescribeProcessesUsing(rootDirectory);
            string owner = processes.Length > 0 ? $" (process: {processes})" : "";
            throw new BuildException(
                $"could not remove stale file '{path}'{owner}; close the program using it and rerun: {ex.Message}");
        }
    }

    private (string Dir, string Harness, string Managed) PrepareHarnessSet(string root, string name, string buildDir, string managedDir)
    {
        string dir = Path.Combine(root, "harness-" + name);
        string managed = Path.Combine(dir, "managed");
        Directory.CreateDirectory(managed);
        SyncCopyFile(Path.Combine(buildDir, "test-host.exe"), Path.Combine(dir, "test-host.exe"));
        SyncCopyFile(Path.Combine(buildDir, "nethost.dll"), Path.Combine(dir, "nethost.dll"));
        foreach (string file in Directory.EnumerateFiles(managedDir, "*", SearchOption.TopDirectoryOnly))
        {
            SyncCopyFile(file, Path.Combine(managed, Path.GetFileName(file)));
        }

        return (dir, Path.Combine(dir, "test-host.exe"), managed);
    }

    private (int Code, string Output) RunCapturedTool(
        string exe,
        IReadOnlyList<string> arguments,
        string workingDirectory,
        IReadOnlyDictionary<string, string?>? environment = null,
        string? logPath = null)
    {
        var startInfo = new ProcessStartInfo
        {
            FileName = exe,
            UseShellExecute = false,
            RedirectStandardOutput = true,
            RedirectStandardError = true,
            WorkingDirectory = workingDirectory,
            StandardOutputEncoding = Encoding.UTF8,
            StandardErrorEncoding = Encoding.UTF8,
        };
        foreach (string argument in arguments)
        {
            startInfo.ArgumentList.Add(argument);
        }

        if (environment != null)
        {
            foreach (KeyValuePair<string, string?> pair in environment)
            {
                if (pair.Value is null)
                {
                    startInfo.Environment.Remove(pair.Key);
                }
                else
                {
                    startInfo.Environment[pair.Key] = pair.Value;
                }
            }
        }

        using var process = new Process { StartInfo = startInfo };
        process.Start();
        Task<string> outputTask = process.StandardOutput.ReadToEndAsync();
        Task<string> errorTask = process.StandardError.ReadToEndAsync();
        process.WaitForExit();
        string output = outputTask.GetAwaiter().GetResult();
        string error = errorTask.GetAwaiter().GetResult();
        if (error.Length > 0)
        {
            if (output.Length > 0 && output[^1] != '\n')
            {
                output += "\n";
            }

            output += error;
        }

        if (logPath != null)
        {
            File.WriteAllText(logPath, output, new UTF8Encoding(false));
        }

        return (process.ExitCode, output);
    }

    private void RunHostFixtures(string buildDir, string fixturesDir, string managedDir)
    {
        AssertManagedPayload(managedDir);
        string harnessRoot = PathOf("build", "ck2net-fixtures");
        var sets = new Dictionary<string, (string Dir, string Harness, string Managed)>(StringComparer.Ordinal);
        foreach (string name in new[] { "simple", "http", "ui", "keybind" })
        {
            sets[name] = PrepareHarnessSet(harnessRoot, name, buildDir, managedDir);
        }

        string sampleLog = Path.Combine(Path.GetTempPath(), "hearthlight-host-run.log");
        string verifyLog = Path.Combine(Path.GetTempPath(), "ck2net-verify-host-run.log");

        void Step(FixtureGroup group, string label, string exe, string[] args,
            Dictionary<string, string?>? environment = null, string? logPath = null,
            bool fixtureRun = true)
        {
            if (group.Error != null)
            {
                return;
            }

            string workingDirectory = group.WorkingDirectory.Length > 0 ? group.WorkingDirectory : fixturesDir;
            (int code, string output) = RunCapturedTool(exe, args, workingDirectory, environment, logPath);
            group.Text.Append("[build] ").Append(label).Append('\n').Append(output);
            if (output.Length > 0 && output[^1] != '\n')
            {
                group.Text.Append('\n');
            }

            if (code != 0)
            {
                group.Error = $"{label} failed with exit code {code}.";
                return;
            }

            if (fixtureRun)
            {
                group.Runs += 1;
            }
        }

        void HostStep(FixtureGroup group, string harness, string[] args,
            Dictionary<string, string?>? environment = null, bool fixtureRun = true)
        {
            Step(group, "test-host " + string.Join(" ", args), harness, args, environment, null, fixtureRun);
        }

        FixtureGroup RunSimple(int port)
        {
            var group = new FixtureGroup();
            string harness = sets["simple"].Harness;
            var simpleEnv = new Dictionary<string, string?>(StringComparer.Ordinal)
            {
                ["CK2NET_HTTP_PORT"] = port.ToString(CultureInfo.InvariantCulture),
            };
            group.Text.Append("[ck2net] run: good, bad, then good+bad\n");
            HostStep(group, harness, new[] { "mods\\good" }, simpleEnv);
            HostStep(group, harness, new[] { "mods\\bad" }, simpleEnv);
            HostStep(group, harness, new[] { "mods\\good", "mods\\bad" }, simpleEnv);

            group.Text.Append("[ck2net] run: helper assembly, mod.json entry, duplicate id\n");
            HostStep(group, harness, new[] { "mods\\mixed" }, simpleEnv);
            HostStep(group, harness, new[] { "mods\\mixed-entry" }, simpleEnv);
            HostStep(group, harness, new[] { "mods\\good", "mods\\dup" }, simpleEnv);

            group.Text.Append("[ck2net] run: preserved event ids (namespace + ordinal through the managed surface)\n");
            HostStep(group, harness, new[] { "mods\\preserved" }, simpleEnv);

            group.Text.Append("[ck2net] run: the hearthlight sample (its registrations reach the table)\n");
            Step(group, "test-host mods\\hearthlight", harness, new[] { "mods\\hearthlight" }, simpleEnv, sampleLog);

            group.Text.Append("[ck2net] sample witness: the sample's declarations against what its Configure registered\n");
            Step(group, "dotnet Ck2Net.Surface --sample-witness", Toolchain.DotnetExe,
                new[] { Toolchain.SurfaceDll, "--sample-witness", PathOf("samples", "Hearthlight"), sampleLog },
                null, null, false);

            group.Text.Append("[ck2net] run: the ck2net_verify sample (probe registry, routes and script keys)\n");
            Step(group, "test-host mods\\ck2net_verify", harness,
                new[] { "mods\\ck2net_verify" }, simpleEnv, verifyLog);

            group.Text.Append("[ck2net] sample witness: the ck2net_verify declarations against what its Configure registered\n");
            Step(group, "dotnet Ck2Net.Surface --sample-witness ck2net_verify", Toolchain.DotnetExe,
                new[] { Toolchain.SurfaceDll, "--sample-witness", PathOf("samples", "ck2net_verify"), verifyLog },
                null, null, false);

            group.Text.Append("[ck2net] run: event-target round trip across a fire\n");
            HostStep(group, harness, new[] { "mods\\roundtrip" }, simpleEnv);

            group.Text.Append("[ck2net] run: native dependency, one host copy\n");
            HostStep(group, harness, new[] { "mods\\good", "mods\\native", "mods\\native-dup" }, simpleEnv);
            return group;
        }

        FixtureGroup RunHttp(int port)
        {
            string httpDir = sets["http"].Dir;
            string httpMods = Path.Combine(httpDir, "mods");
            CopyTree(Path.Combine(fixturesDir, "mods", "http"), Path.Combine(httpMods, "http"));
            CopyTree(Path.Combine(fixturesDir, "mods", "httpdup"), Path.Combine(httpMods, "httpdup"));
            var group = new FixtureGroup { WorkingDirectory = httpDir };
            string harness = sets["http"].Harness;
            var portEnv = new Dictionary<string, string?>(StringComparer.Ordinal)
            {
                ["CK2NET_HTTP_PORT"] = port.ToString(CultureInfo.InvariantCulture),
            };
            var noPort = new Dictionary<string, string?>(StringComparer.Ordinal) { ["CK2NET_HTTP_PORT"] = null };
            group.Text.Append("[ck2net] run: HTTP host (loopback port, routes, duplicate, loopback, shutdown)\n");
            HostStep(group, harness, new[] { "--http", "mods\\http", "mods\\httpdup" }, portEnv);
            group.Text.Append("[ck2net] run: HTTP host fails closed when the port is already bound\n");
            HostStep(group, harness, new[] { "--http-busy" }, noPort);
            return group;
        }

        FixtureGroup RunUi(int port)
        {
            var group = new FixtureGroup();
            string harness = sets["ui"].Harness;
            string managed = sets["ui"].Managed;
            string pluginPath = Path.Combine(managed, "ck2ui.dll");
            string uiStandin = Path.Combine(managed, "ck2ui_standin.dll");
            string uiNoGetApi = Path.Combine(managed, "ck2ui_standin_nogetapi.dll");
            string standin = Path.Combine(managed, "ck2net_standin.dll");
            string[] envNames =
            {
                "CK2NET_UI_PLUGIN", "CK2UI_STANDIN_VERSION", "CK2UI_STANDIN_TABLE_SIZE",
                "CK2UI_STANDIN_NULL_ENTRY", "CK2UI_STANDIN_NULL_TABLE",
                "CK2UI_STANDIN_REFUSE_ORIGIN", "CK2UI_STANDIN_REFUSE_CALLBACKS",
            };

            Dictionary<string, string?> UiEnv(params (string Name, string Value)[] pairs)
            {
                var env = new Dictionary<string, string?>(StringComparer.Ordinal);
                foreach (string name in envNames)
                {
                    env[name] = null;
                }

                foreach ((string name, string value) in pairs)
                {
                    env[name] = value;
                }

                env["CK2NET_HTTP_PORT"] = port.ToString(CultureInfo.InvariantCulture);
                return env;
            }

            try
            {
                if (File.Exists(pluginPath))
                {
                    File.Delete(pluginPath);
                }

                HostStep(group, harness, new[] { "--ui-missing", "mods\\ui" }, UiEnv());

                File.Copy(standin, pluginPath, true);
                HostStep(group, harness, new[] { "--ui-bad-export", "mods\\ui" }, UiEnv());

                File.Copy(uiStandin, pluginPath, true);
                HostStep(group, harness, new[] { "--ui-bad-version", "mods\\ui" },
                    UiEnv(("CK2UI_STANDIN_VERSION", "2")));

                HostStep(group, harness, new[] { "--ui-bad-table", "mods\\ui" },
                    UiEnv(("CK2UI_STANDIN_TABLE_SIZE", "208")));

                HostStep(group, harness, new[] { "--ui-null-entry", "mods\\ui" },
                    UiEnv(("CK2UI_STANDIN_NULL_ENTRY", "1")));

                HostStep(group, harness, new[] { "--ui-null-table", "mods\\ui" },
                    UiEnv(("CK2UI_STANDIN_NULL_TABLE", "1")));

                HostStep(group, harness, new[] { "--ui-refuse-origin", "mods\\ui" },
                    UiEnv(("CK2UI_STANDIN_REFUSE_ORIGIN", "1")));

                HostStep(group, harness, new[] { "--ui-refuse-callbacks", "mods\\ui" },
                    UiEnv(("CK2UI_STANDIN_REFUSE_CALLBACKS", "1")));

                File.Copy(uiNoGetApi, pluginPath, true);
                HostStep(group, harness, new[] { "--ui-missing-getapi", "mods\\ui" }, UiEnv());

                File.Copy(uiStandin, pluginPath, true);
                HostStep(group, harness, new[] { "--ui-busy", "mods\\ui" }, UiEnv());
                HostStep(group, harness, new[] { "--ui", "mods\\ui" }, UiEnv());
                HostStep(group, harness, new[] { "--ui-available", "mods\\ui" }, UiEnv());
            }
            finally
            {
                if (File.Exists(pluginPath))
                {
                    File.Delete(pluginPath);
                }
            }

            return group;
        }

        FixtureGroup RunKeybind(int port)
        {
            var group = new FixtureGroup();
            string harness = sets["keybind"].Harness;
            string managed = sets["keybind"].Managed;
            string pluginPath = Path.Combine(managed, "ck2keybind.dll");
            string keybindStandin = Path.Combine(managed, "ck2keybind_standin.dll");
            string keybindNoGetApi = Path.Combine(managed, "ck2keybind_standin_nogetapi.dll");
            string standin = Path.Combine(managed, "ck2net_standin.dll");
            string[] envNames =
            {
                "CK2NET_KEYBIND_PLUGIN", "CK2KEYBIND_STANDIN_VERSION", "CK2KEYBIND_STANDIN_TABLE_SIZE",
                "CK2KEYBIND_STANDIN_NULL_ENTRY", "CK2KEYBIND_STANDIN_NULL_TABLE",
                "CK2KEYBIND_STANDIN_REFUSE_CALLBACKS", "CK2KEYBIND_STANDIN_UNAVAILABLE",
                "CK2KEYBIND_STANDIN_CALLBACKS_VERSION",
            };

            Dictionary<string, string?> KbEnv(params (string Name, string Value)[] pairs)
            {
                var env = new Dictionary<string, string?>(StringComparer.Ordinal);
                foreach (string name in envNames)
                {
                    env[name] = null;
                }

                foreach ((string name, string value) in pairs)
                {
                    env[name] = value;
                }

                env["CK2NET_HTTP_PORT"] = port.ToString(CultureInfo.InvariantCulture);
                return env;
            }

            try
            {
                if (File.Exists(pluginPath))
                {
                    File.Delete(pluginPath);
                }

                HostStep(group, harness, new[] { "--keybind-missing", "mods\\keybind" }, KbEnv());

                File.Copy(standin, pluginPath, true);
                HostStep(group, harness, new[] { "--keybind-bad-export", "mods\\keybind" }, KbEnv());

                File.Copy(keybindStandin, pluginPath, true);
                HostStep(group, harness, new[] { "--keybind-bad-version", "mods\\keybind" },
                    KbEnv(("CK2KEYBIND_STANDIN_VERSION", "2")));

                HostStep(group, harness, new[] { "--keybind-bad-table", "mods\\keybind" },
                    KbEnv(("CK2KEYBIND_STANDIN_TABLE_SIZE", "112")));

                HostStep(group, harness, new[] { "--keybind-null-entry", "mods\\keybind" },
                    KbEnv(("CK2KEYBIND_STANDIN_NULL_ENTRY", "1")));

                HostStep(group, harness, new[] { "--keybind-null-table", "mods\\keybind" },
                    KbEnv(("CK2KEYBIND_STANDIN_NULL_TABLE", "1")));

                HostStep(group, harness, new[] { "--keybind-refuse-callbacks", "mods\\keybind" },
                    KbEnv(("CK2KEYBIND_STANDIN_REFUSE_CALLBACKS", "1")));

                HostStep(group, harness, new[] { "--keybind-callbacks-v1", "mods\\keybind" },
                    KbEnv(("CK2KEYBIND_STANDIN_CALLBACKS_VERSION", "1")));

                HostStep(group, harness, new[] { "--keybind-unavailable", "mods\\keybind" },
                    KbEnv(("CK2KEYBIND_STANDIN_UNAVAILABLE", "1")));

                File.Copy(keybindNoGetApi, pluginPath, true);
                HostStep(group, harness, new[] { "--keybind-missing-getapi", "mods\\keybind" }, KbEnv());

                File.Copy(keybindStandin, pluginPath, true);
                HostStep(group, harness, new[] { "--keybind", "mods\\keybind" }, KbEnv());

                File.Delete(pluginPath);
                HostStep(group, harness, new[] { "--keybind-env", "mods\\keybind" },
                    KbEnv(("CK2NET_KEYBIND_PLUGIN", keybindStandin)));
            }
            finally
            {
                if (File.Exists(pluginPath))
                {
                    File.Delete(pluginPath);
                }
            }

            return group;
        }

        int[] ports = PickFreeLoopbackPorts(4);
        Task<FixtureGroup> simpleTask = Task.Run(() => RunSimple(ports[0]));
        Task<FixtureGroup> httpTask = Task.Run(() => RunHttp(ports[1]));
        Task<FixtureGroup> uiTask = Task.Run(() => RunUi(ports[2]));
        Task<FixtureGroup> keybindTask = Task.Run(() => RunKeybind(ports[3]));
        Task.WaitAll(simpleTask, httpTask, uiTask, keybindTask);

        FixtureGroup[] groups = { simpleTask.Result, httpTask.Result, uiTask.Result, keybindTask.Result };
        int fixtureRuns = 0;
        BeginOutputCapture();
        try
        {
            foreach (FixtureGroup group in groups)
            {
                string text = group.Text.ToString();
                foreach (string line in text.Split('\n'))
                {
                    WriteLine(line);
                }

                fixtureRuns += group.Runs;
            }

            foreach (FixtureGroup group in groups)
            {
                if (group.Error != null)
                {
                    throw new BuildException(group.Error);
                }
            }

            WriteLine($"[ck2net] test-host fixtures: {fixtureRuns} run(s) passed");
        }
        finally
        {
            EndOutputCapture();
        }
    }

    public void HostVerb()
    {
        InitializeToolchain();
        InvokeStep(
            Options.Run ? "ck2net host build and test-host fixtures" : "ck2net host build",
            () => HostBuild(Options.Clean, Options.Run));
    }
}
