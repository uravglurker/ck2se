using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;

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
                new[] { "--build", "--preset", Preset });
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
        InvokeTool(
            "dotnet build ck2net managed host",
            Toolchain.DotnetExe,
            new[]
            {
                "build", PathOf("ck2net", "Host", "Managed", "CK2NET.Host.csproj"),
                "-c", "Release", "-o", managedDir, "--nologo",
            });

        WriteLine("[ck2net] native stand-in and harness");
        if (!clean && !File.Exists(PathOf("build", "CMakeCache.txt")))
        {
            InvokeCMakeConfigure();
        }

        InvokeTool(
            $"native build: cmake --build --preset {Preset} --target ck2net_standin --target ck2ui_standin --target ck2ui_standin_nogetapi --target ck2keybind_standin --target ck2keybind_standin_nogetapi --target test-host",
            Toolchain.CMakeExe,
            new[] { "--build", "--preset", Preset, "--target", "ck2net_standin", "--target", "ck2ui_standin", "--target", "ck2ui_standin_nogetapi", "--target", "ck2keybind_standin", "--target", "ck2keybind_standin_nogetapi", "--target", "test-host" });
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
        foreach (HostFixture fixture in fixtures)
        {
            InvokeTool(
                $"dotnet build fixture {fixture.Name}",
                Toolchain.DotnetExe,
                new[] { "build", fixture.Project, "-c", "Release", "--nologo" });
        }

        string helperProject = PathOf("ck2net", "Host", "test-mods", "Helper", "Helper.csproj");
        InvokeTool(
            "dotnet build fixture helper",
            Toolchain.DotnetExe,
            new[] { "build", helperProject, "-c", "Release", "--nologo" });

        if (DryRun)
        {
            WriteLine("[ck2net] dry-run: fixture copies, managed payload check and fixture runs skipped");
            return;
        }

        string legacyMods = Path.Combine(buildDir, "mods");
        if (Directory.Exists(legacyMods))
        {
            Directory.Delete(legacyMods, true);
        }

        if (Directory.Exists(modsDir))
        {
            Directory.Delete(modsDir, true);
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

        string helperDll = PathOf("ck2net", "Host", "test-mods", "Helper", "bin", "Release", "net10.0", "Helper.dll");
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

    private void RunHostFixture(string harness, string workingDirectory, string[] args)
    {
        InvokeTool("test-host " + string.Join(" ", args), harness, args, workingDirectory);
    }

    private int RunUiFixtures(string harness, string fixturesDir, string managedDir)
    {
        string pluginPath = Path.Combine(managedDir, "ck2ui.dll");
        string uiStandin = Path.Combine(managedDir, "ck2ui_standin.dll");
        string uiNoGetApi = Path.Combine(managedDir, "ck2ui_standin_nogetapi.dll");
        string standin = Path.Combine(managedDir, "ck2net_standin.dll");
        string[] envNames =
        {
            "CK2NET_UI_PLUGIN", "CK2UI_STANDIN_VERSION", "CK2UI_STANDIN_TABLE_SIZE",
            "CK2UI_STANDIN_NULL_ENTRY", "CK2UI_STANDIN_NULL_TABLE",
            "CK2UI_STANDIN_REFUSE_ORIGIN", "CK2UI_STANDIN_REFUSE_CALLBACKS",
        };
        var savedEnv = new Dictionary<string, string?>(StringComparer.Ordinal);
        foreach (string name in envNames)
        {
            savedEnv[name] = Environment.GetEnvironmentVariable(name);
            Environment.SetEnvironmentVariable(name, null);
        }

        void ClearEnv()
        {
            foreach (string name in envNames)
            {
                Environment.SetEnvironmentVariable(name, null);
            }
        }

        int runs = 0;
        try
        {
            if (File.Exists(pluginPath))
            {
                File.Delete(pluginPath);
            }

            RunHostFixture(harness, fixturesDir, new[] { "--ui-missing", "mods\\ui" });
            runs += 1;

            File.Copy(standin, pluginPath, true);
            RunHostFixture(harness, fixturesDir, new[] { "--ui-bad-export", "mods\\ui" });
            runs += 1;

            File.Copy(uiStandin, pluginPath, true);
            Environment.SetEnvironmentVariable("CK2UI_STANDIN_VERSION", "2");
            RunHostFixture(harness, fixturesDir, new[] { "--ui-bad-version", "mods\\ui" });
            ClearEnv();
            runs += 1;

            Environment.SetEnvironmentVariable("CK2UI_STANDIN_TABLE_SIZE", "208");
            RunHostFixture(harness, fixturesDir, new[] { "--ui-bad-table", "mods\\ui" });
            ClearEnv();
            runs += 1;

            Environment.SetEnvironmentVariable("CK2UI_STANDIN_NULL_ENTRY", "1");
            RunHostFixture(harness, fixturesDir, new[] { "--ui-null-entry", "mods\\ui" });
            ClearEnv();
            runs += 1;

            Environment.SetEnvironmentVariable("CK2UI_STANDIN_NULL_TABLE", "1");
            RunHostFixture(harness, fixturesDir, new[] { "--ui-null-table", "mods\\ui" });
            ClearEnv();
            runs += 1;

            Environment.SetEnvironmentVariable("CK2UI_STANDIN_REFUSE_ORIGIN", "1");
            RunHostFixture(harness, fixturesDir, new[] { "--ui-refuse-origin", "mods\\ui" });
            ClearEnv();
            runs += 1;

            Environment.SetEnvironmentVariable("CK2UI_STANDIN_REFUSE_CALLBACKS", "1");
            RunHostFixture(harness, fixturesDir, new[] { "--ui-refuse-callbacks", "mods\\ui" });
            ClearEnv();
            runs += 1;

            File.Copy(uiNoGetApi, pluginPath, true);
            RunHostFixture(harness, fixturesDir, new[] { "--ui-missing-getapi", "mods\\ui" });
            runs += 1;

            File.Copy(uiStandin, pluginPath, true);
            RunHostFixture(harness, fixturesDir, new[] { "--ui-busy", "mods\\ui" });
            runs += 1;

            RunHostFixture(harness, fixturesDir, new[] { "--ui", "mods\\ui" });
            runs += 1;
            RunHostFixture(harness, fixturesDir, new[] { "--ui-available", "mods\\ui" });
            runs += 1;
        }
        finally
        {
            foreach (var pair in savedEnv)
            {
                Environment.SetEnvironmentVariable(pair.Key, pair.Value);
            }
            if (File.Exists(pluginPath))
            {
                File.Delete(pluginPath);
            }
        }
        return runs;
    }

    private int RunKeybindFixtures(string harness, string fixturesDir, string managedDir)
    {
        string pluginPath = Path.Combine(managedDir, "ck2keybind.dll");
        string keybindStandin = Path.Combine(managedDir, "ck2keybind_standin.dll");
        string keybindNoGetApi = Path.Combine(managedDir, "ck2keybind_standin_nogetapi.dll");
        string standin = Path.Combine(managedDir, "ck2net_standin.dll");
        string[] envNames =
        {
            "CK2NET_KEYBIND_PLUGIN", "CK2KEYBIND_STANDIN_VERSION", "CK2KEYBIND_STANDIN_TABLE_SIZE",
            "CK2KEYBIND_STANDIN_NULL_ENTRY", "CK2KEYBIND_STANDIN_NULL_TABLE",
            "CK2KEYBIND_STANDIN_REFUSE_CALLBACKS", "CK2KEYBIND_STANDIN_UNAVAILABLE",
            "CK2KEYBIND_STANDIN_CALLBACKS_VERSION",
        };
        var savedEnv = new Dictionary<string, string?>(StringComparer.Ordinal);
        foreach (string name in envNames)
        {
            savedEnv[name] = Environment.GetEnvironmentVariable(name);
            Environment.SetEnvironmentVariable(name, null);
        }

        void ClearEnv()
        {
            foreach (string name in envNames)
                Environment.SetEnvironmentVariable(name, null);
        }

        int runs = 0;
        try
        {
            if (File.Exists(pluginPath))
                File.Delete(pluginPath);

            RunHostFixture(harness, fixturesDir, new[] { "--keybind-missing", "mods\\keybind" });
            runs += 1;

            File.Copy(standin, pluginPath, true);
            RunHostFixture(harness, fixturesDir, new[] { "--keybind-bad-export", "mods\\keybind" });
            runs += 1;

            File.Copy(keybindStandin, pluginPath, true);
            Environment.SetEnvironmentVariable("CK2KEYBIND_STANDIN_VERSION", "2");
            RunHostFixture(harness, fixturesDir, new[] { "--keybind-bad-version", "mods\\keybind" });
            ClearEnv();
            runs += 1;

            Environment.SetEnvironmentVariable("CK2KEYBIND_STANDIN_TABLE_SIZE", "112");
            RunHostFixture(harness, fixturesDir, new[] { "--keybind-bad-table", "mods\\keybind" });
            ClearEnv();
            runs += 1;

            Environment.SetEnvironmentVariable("CK2KEYBIND_STANDIN_NULL_ENTRY", "1");
            RunHostFixture(harness, fixturesDir, new[] { "--keybind-null-entry", "mods\\keybind" });
            ClearEnv();
            runs += 1;

            Environment.SetEnvironmentVariable("CK2KEYBIND_STANDIN_NULL_TABLE", "1");
            RunHostFixture(harness, fixturesDir, new[] { "--keybind-null-table", "mods\\keybind" });
            ClearEnv();
            runs += 1;

            Environment.SetEnvironmentVariable("CK2KEYBIND_STANDIN_REFUSE_CALLBACKS", "1");
            RunHostFixture(harness, fixturesDir, new[] { "--keybind-refuse-callbacks", "mods\\keybind" });
            ClearEnv();
            runs += 1;

            Environment.SetEnvironmentVariable("CK2KEYBIND_STANDIN_CALLBACKS_VERSION", "1");
            RunHostFixture(harness, fixturesDir, new[] { "--keybind-callbacks-v1", "mods\\keybind" });
            ClearEnv();
            runs += 1;

            Environment.SetEnvironmentVariable("CK2KEYBIND_STANDIN_UNAVAILABLE", "1");
            RunHostFixture(harness, fixturesDir, new[] { "--keybind-unavailable", "mods\\keybind" });
            ClearEnv();
            runs += 1;

            File.Copy(keybindNoGetApi, pluginPath, true);
            RunHostFixture(harness, fixturesDir, new[] { "--keybind-missing-getapi", "mods\\keybind" });
            runs += 1;

            File.Copy(keybindStandin, pluginPath, true);
            Environment.SetEnvironmentVariable("CK2NET_KEYBIND_PLUGIN", null);
            RunHostFixture(harness, fixturesDir, new[] { "--keybind", "mods\\keybind" });
            runs += 1;

            File.Delete(pluginPath);
            Environment.SetEnvironmentVariable("CK2NET_KEYBIND_PLUGIN", keybindStandin);
            RunHostFixture(harness, fixturesDir, new[] { "--keybind-env", "mods\\keybind" });
            ClearEnv();
            runs += 1;
        }
        finally
        {
            foreach (var pair in savedEnv)
                Environment.SetEnvironmentVariable(pair.Key, pair.Value);
            if (File.Exists(pluginPath))
                File.Delete(pluginPath);
        }
        return runs;
    }

    private void RunHostFixtures(string buildDir, string fixturesDir, string managedDir)
    {
        AssertManagedPayload(managedDir);
        int fixtureRuns = 0;
        string harness = Path.Combine(buildDir, "test-host.exe");
        BeginOutputCapture();
        try
        {
            WriteLine("[ck2net] run: good, bad, then good+bad");
            RunHostFixture(harness, fixturesDir, new[] { "mods\\good" });
            RunHostFixture(harness, fixturesDir, new[] { "mods\\bad" });
            RunHostFixture(harness, fixturesDir, new[] { "mods\\good", "mods\\bad" });
            fixtureRuns += 3;

            WriteLine("[ck2net] run: helper assembly, mod.json entry, duplicate id");
            RunHostFixture(harness, fixturesDir, new[] { "mods\\mixed" });
            RunHostFixture(harness, fixturesDir, new[] { "mods\\mixed-entry" });
            RunHostFixture(harness, fixturesDir, new[] { "mods\\good", "mods\\dup" });
            fixtureRuns += 3;

            WriteLine("[ck2net] run: preserved event ids (namespace + ordinal through the managed surface)");
            RunHostFixture(harness, fixturesDir, new[] { "mods\\preserved" });
            fixtureRuns += 1;

            WriteLine("[ck2net] run: the hearthlight sample (its registrations reach the table)");
            string sampleLog = Path.Combine(Path.GetTempPath(), "hearthlight-host-run.log");
            int sampleCode = RunTee(harness, new[] { "mods\\hearthlight" }, fixturesDir, sampleLog);
            if (sampleCode != 0)
            {
                throw new BuildException($"test-host.exe mods\\hearthlight failed with exit code {sampleCode}.");
            }

            fixtureRuns += 1;

            WriteLine("[ck2net] sample witness: the sample's declarations against what its Configure registered");
            InvokeTool(
                "dotnet run Ck2Net.Surface --sample-witness",
                Toolchain.DotnetExe,
                new[]
                {
                    "run", "--project", PathOf("ck2net", "Surface", "Ck2Net.Surface.csproj"),
                    "-c", "Release", "--", "--sample-witness", PathOf("samples", "Hearthlight"), sampleLog,
                });

            WriteLine("[ck2net] run: event-target round trip across a fire");
            RunHostFixture(harness, fixturesDir, new[] { "mods\\roundtrip" });
            fixtureRuns += 1;

            WriteLine("[ck2net] run: native dependency, one host copy");
            RunHostFixture(harness, fixturesDir, new[] { "mods\\good", "mods\\native", "mods\\native-dup" });
            fixtureRuns += 1;

            WriteLine("[ck2net] run: HTTP host (default 127.0.0.1:1066, routes, duplicate, loopback, shutdown)");
            string? savedHttpPort = Environment.GetEnvironmentVariable("CK2NET_HTTP_PORT");
            try
            {
                Environment.SetEnvironmentVariable("CK2NET_HTTP_PORT", null);
                RunHostFixture(harness, fixturesDir, new[] { "--http", "mods\\http", "mods\\httpdup" });
                WriteLine("[ck2net] run: HTTP host fails closed when the port is already bound");
                RunHostFixture(harness, fixturesDir, new[] { "--http-busy" });
                fixtureRuns += 2;
            }
            finally
            {
                if (savedHttpPort is not null)
                {
                    Environment.SetEnvironmentVariable("CK2NET_HTTP_PORT", savedHttpPort);
                }
            }

            WriteLine("[ck2net] run: UI bridge (fallbacks, busy listener, starting, available)");
            fixtureRuns += RunUiFixtures(harness, fixturesDir, managedDir);

            WriteLine("[ck2net] run: keybind bridge (fallbacks, actions, capture, toggle, custom action)");
            fixtureRuns += RunKeybindFixtures(harness, fixturesDir, managedDir);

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
