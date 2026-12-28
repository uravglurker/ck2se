using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Text;
using System.Threading;

namespace Ck2se.Build;

public sealed partial class BuildContext
{
    private static string RequireTestDirectory(string raw, string message)
    {
        if (!Directory.Exists(raw))
        {
            throw new BuildException(message);
        }

        return Path.GetFullPath(raw);
    }

    private static void WriteLinesAscii(string path, IEnumerable<string> lines)
    {
        WriteAsciiFile(path, string.Join("\r\n", lines) + "\r\n");
    }

    private void AddFixtureModFolder(string modRoot, string name)
    {
        Directory.CreateDirectory(Path.Combine(modRoot, name, "ck2se", "plugins"));
    }

    private void AddFixtureDescriptor(string modRoot, string file, IEnumerable<string> lines)
    {
        WriteLinesAscii(Path.Combine(modRoot, file), lines);
    }

    private void AddSettingsMod(string modFixtureDll, string settingsMod, string folder, string file, string name, string path)
    {
        Directory.CreateDirectory(Path.Combine(settingsMod, folder, "ck2se", "plugins"));
        File.Copy(
            modFixtureDll,
            Path.Combine(settingsMod, folder, "ck2se", "plugins", "zmod_fixture.dll"),
            true);
        AddFixtureDescriptor(settingsMod, file, new[] { $"name = \"{name}\"", $"path = \"{path}\"" });
    }

    public void PluginFixturesVerb()
    {
        string build = RequireTestDirectory(Options.TestDir, $"test directory not found: '{Options.TestDir}'");
        string plugins = Path.Combine(build, "plugins");
        if (!Directory.Exists(plugins))
        {
            throw new BuildException($"fixture plugin directory not found: '{plugins}'");
        }

        // The fake mod tree starts clean; a stale tree would change the candidate counts.
        string modtest = Path.Combine(build, "modtest");
        if (Directory.Exists(modtest))
        {
            Directory.Delete(modtest, true);
        }

        foreach (string stale in new[]
                 {
                     Path.Combine(build, "userdir.txt"),
                     Path.Combine(plugins, "zconfig.json"),
                 })
        {
            if (File.Exists(stale))
            {
                File.Delete(stale);
            }
        }

        foreach (string staleDir in new[]
                 {
                     Path.Combine(build, "ck2se"),
                     Path.Combine(build, "plugin_abi_loguser"),
                 })
        {
            if (Directory.Exists(staleDir))
            {
                Directory.Delete(staleDir, true);
            }
        }

        foreach (string log in Directory.GetFiles(plugins, "*.log", SearchOption.TopDirectoryOnly))
        {
            File.Delete(log);
        }

        string userdir = Path.Combine(build, "userdir");
        if (Directory.Exists(userdir))
        {
            Directory.Delete(userdir, true);
        }

        // A file with the right extension and no PE header: the loader must reject it
        // with the Win32 error, not crash.
        WriteAsciiFile(Path.Combine(plugins, "broken-notadll.dll"), "this is not a PE image");

        string fakeUser = Path.Combine(modtest, "fakeuser");
        string fakeMod = Path.Combine(fakeUser, "mod");

        Directory.CreateDirectory(Path.Combine(modtest, "core", "plugins"));
        Directory.CreateDirectory(fakeMod);
        File.Copy(
            Path.Combine(plugins, "zabi_fixture.dll"),
            Path.Combine(modtest, "core", "plugins", "zabi_fixture.dll"),
            true);

        string fixtureDll = Path.Combine(build, "modplugins", "zmod_fixture.dll");

        // 1. A mod that ships a plugin in <mod>\ck2se\plugins.
        AddFixtureModFolder(fakeMod, "GoodMod");
        CopyFileChecked(fixtureDll, Path.Combine(fakeMod, "GoodMod", "ck2se", "plugins", "zmod_fixture.dll"), "fixture plugin missing");
        AddFixtureDescriptor(fakeMod, "GoodMod.mod", new[]
        {
            "name = \"Good Mod\"",
            "path = \"mod/GoodMod\"",
            "replace_path = \"history/provinces\"",
        });

        // 2. A mod with no ck2se folder: silently skipped.
        Directory.CreateDirectory(Path.Combine(fakeMod, "NoCk2se", "common"));
        WriteAsciiFile(Path.Combine(fakeMod, "NoCk2se", "common", "test.txt"), "no extender here");
        AddFixtureDescriptor(fakeMod, "NoCk2se.mod", new[]
        {
            "name = \"No CK2SE Folder\"",
            "path = \"mod/NoCk2se\"",
        });

        // 3. A descriptor whose path does not exist: warning, everyone else loads.
        AddFixtureDescriptor(fakeMod, "MissingPath.mod", new[]
        {
            "name = \"Missing Path Mod\"",
            "path = \"mod/NotThere\"",
        });

        // 4. A descriptor with no path at all: warning, no crash.
        AddFixtureDescriptor(fakeMod, "NoPath.mod", new[]
        {
            "name = \"No Path Mod\"",
            "user_dir = \"NoPath\"",
        });

        // 5. A non-PE file with a .dll name inside a mod: the existing rejection line.
        AddFixtureModFolder(fakeMod, "BadDll");
        CopyFileChecked(
            Path.Combine(plugins, "broken-notadll.dll"),
            Path.Combine(fakeMod, "BadDll", "ck2se", "plugins", "broken-notadll.dll"),
            "broken non-PE fixture missing");
        AddFixtureDescriptor(fakeMod, "BadDll.mod", new[]
        {
            "name = \"Bad DLL Mod\"",
            "path = \"mod/BadDll\"",
        });

        // 6. Two mods shipping the same DLL file name: both must load.
        foreach (string name in new[] { "DupA", "DupB" })
        {
            AddFixtureModFolder(fakeMod, name);
            CopyFileChecked(fixtureDll, Path.Combine(fakeMod, name, "ck2se", "plugins", "zmod_fixture.dll"), "fixture plugin missing");
        }

        AddFixtureDescriptor(fakeMod, "DupA.mod", new[] { "name = \"Dup A\"", "path = \"mod/DupA\"" });
        AddFixtureDescriptor(fakeMod, "DupB.mod", new[] { "name = \"Dup B\"", "path = \"mod/DupB\"" });

        // 7. Two descriptors naming one folder: its plugin loads once.
        AddFixtureDescriptor(fakeMod, "Zalias.mod", new[] { "name = \"Zalias\"", "path = \"mod/GoodMod\"" });

        // 8. An unpacked mod folder with no descriptor: not scanned, even with a plugin.
        AddFixtureModFolder(fakeMod, "UnpackedMod");
        CopyFileChecked(fixtureDll, Path.Combine(fakeMod, "UnpackedMod", "ck2se", "plugins", "zmod_fixture.dll"), "fixture plugin missing");

        // 9. BOM, CRLF, comments, a backslash path and a repeated key (last wins).
        AddFixtureModFolder(fakeMod, "EdgeFolder");
        CopyFileChecked(fixtureDll, Path.Combine(fakeMod, "EdgeFolder", "ck2se", "plugins", "zmod_fixture.dll"), "fixture plugin missing");
        string[] edgeLines =
        {
            "# hand-edited descriptor: BOM, CRLF, a comment, and a repeated key",
            "",
            "name = \"Edge Wrong\"",
            "path = \"mod\\EdgeFolder\"",
            "user_dir = \"EdgeFolder\"",
            "replace_path = \"history/provinces\"",
            "name = \"Edge Last\"",
        };
        string edgeText = string.Join("\r\n", edgeLines) + "\r\n";
        byte[] edgeBytes = Encoding.UTF8.GetBytes(edgeText);
        byte[] bomBytes = { 0xEF, 0xBB, 0xBF };
        using (var stream = new FileStream(Path.Combine(fakeMod, "Edge.mod"), FileMode.Create, FileAccess.Write))
        {
            stream.Write(bomBytes, 0, bomBytes.Length);
            stream.Write(edgeBytes, 0, edgeBytes.Length);
        }

        // 10. An absolute `path`: the folder lives outside mod\ and is still found.
        AddFixtureModFolder(fakeUser, "absolute\\AbsTarget");
        CopyFileChecked(fixtureDll, Path.Combine(fakeUser, "absolute", "AbsTarget", "ck2se", "plugins", "zmod_fixture.dll"), "fixture plugin missing");
        string absTarget = Path.Combine(fakeUser, "absolute", "AbsTarget").Replace('\\', '/');
        AddFixtureDescriptor(fakeMod, "AbsMod.mod", new[]
        {
            "name = \"Abs Mod\"",
            $"path = \"{absTarget}\"",
        });

        // 11. A relative path containing "..", which must normalise to a real folder.
        AddFixtureModFolder(fakeMod, "PathMod");
        CopyFileChecked(fixtureDll, Path.Combine(fakeMod, "PathMod", "ck2se", "plugins", "zmod_fixture.dll"), "fixture plugin missing");
        AddFixtureDescriptor(fakeMod, "PathMod.mod", new[]
        {
            "name = \"Path Mod\"",
            "path = \"mod/Unused/../PathMod\"",
        });

        // 12. A 0-byte descriptor: a warning, never a crash.
        File.WriteAllBytes(Path.Combine(fakeMod, "Empty.mod"), Array.Empty<byte>());

        // 13. A descriptor over the 1 MiB cap: refused by size, never parsed.
        File.WriteAllBytes(Path.Combine(fakeMod, "Oversized.mod"), new byte[1048577]);

        // --- the settings.txt enabled set --------------------------------------------
        string settingsUser = Path.Combine(modtest, "settingsuser");
        string settingsMod = Path.Combine(modtest, "settingsmods", "mod");
        Directory.CreateDirectory(settingsUser);
        Directory.CreateDirectory(settingsMod);

        string modFixture = Path.Combine(build, "modplugins", "zmod_fixture.dll");
        AddSettingsMod(modFixture, settingsMod, "GoodSettings", "Settings Good.mod", "Settings Good", "mod/GoodSettings");
        AddSettingsMod(modFixture, settingsMod, "Spaced Settings", "Settings Spaced.mod", "Spaced Settings", "mod/Spaced Settings");
        AddSettingsMod(modFixture, settingsMod, "DoubleSettings", "Settings Double.mod.mod", "Double Settings", "mod/DoubleSettings");
        AddSettingsMod(modFixture, settingsMod, "DisabledSettings", "Settings Off.mod", "Disabled Settings", "mod/DisabledSettings");
        AddFixtureDescriptor(settingsMod, "Settings Off Again.mod", new[]
        {
            "name = \"Duplicate Folder Settings\"",
            "path = \"mod/DisabledSettings\"",
        });

        // 14. A mod plugin that installs a hook and then refuses to load: the hook
        //     removal line must still name the plugin and the mod. Built into hookfail\
        //     so the ABI harness's own plugin counts stay untouched.
        AddFixtureModFolder(fakeMod, "HookFailMod");
        AddFixtureDescriptor(fakeMod, "HookFail.mod", new[]
        {
            "name = \"Hook Fail Mod\"",
            "path = \"mod/HookFailMod\"",
        });
        string hookFailSource = Path.Combine(build, "hookfail", "broken-hookthenfail.dll");
        if (!File.Exists(hookFailSource))
        {
            throw new BuildException($"hook-fail fixture not found at '{hookFailSource}' (build target broken-hookthenfail first)");
        }

        CopyFileChecked(
            hookFailSource,
            Path.Combine(fakeMod, "HookFailMod", "ck2se", "plugins", "broken-hookthenfail.dll"),
            $"hook-fail fixture not found at '{hookFailSource}' (build target broken-hookthenfail first)");

        // A mod shipping a second copy of the core plugin's declared name: the core
        // copy loads and the mod copy is refused.
        string dupModRoot = Path.Combine(modtest, "dupmods");
        string dupMod = Path.Combine(dupModRoot, "mod");
        AddFixtureModFolder(dupMod, "DupCore");
        CopyFileChecked(
            Path.Combine(plugins, "zabi_fixture.dll"),
            Path.Combine(dupMod, "DupCore", "ck2se", "plugins", "zabi_fixture.dll"),
            "duplicate-core fixture missing");
        AddFixtureDescriptor(dupMod, "DupCore.mod", new[]
        {
            "name = \"Dup Core Mod\"",
            "path = \"mod/DupCore\"",
        });
    }

    private static string ReadTextShared(string path)
    {
        if (!File.Exists(path))
        {
            return "";
        }

        using var stream = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite);
        using var reader = new StreamReader(stream, Encoding.UTF8);
        return reader.ReadToEnd();
    }

    public void LauncherProcessTestVerb()
    {
        string build = RequireTestDirectory(Options.TestDir, $"test directory not found: '{Options.TestDir}'");
        string plugins = Path.Combine(build, "plugins");
        string launcherExe = Path.Combine(build, "ck2se-launcher-test.exe");
        string fixtureDll = Path.Combine(plugins, "zabi_fixture.dll");
        foreach (string required in new[] { launcherExe, fixtureDll })
        {
            if (!File.Exists(required))
            {
                throw new BuildException($"launcher process check input not found: '{required}'");
            }
        }

        string scratch = Path.Combine(build, "launchertest");
        Directory.CreateDirectory(scratch);

        if (Options.Mode == "passthrough")
        {
            // A copy of the ABI harness as the launcher's "game": --dry-run only inspects
            // the PE headers and never executes it.
            string fakeDir = Path.Combine(scratch, "fakegame");
            Directory.CreateDirectory(fakeDir);
            string fakeGame = Path.Combine(fakeDir, "CK2game.exe");
            File.Copy(Path.Combine(build, "plugin_abi_test.exe"), fakeGame, true);

            (int code, string launcherOut) = ToolchainDiscovery.RunCaptureMerged(
                launcherExe,
                new[]
                {
                    "--dry-run", "--game", fakeGame, "--dll", fixtureDll,
                    "-mod=mod/GoodMod.mod", "-mod", "mod/Dup A.mod",
                });
            if (code != 0)
            {
                throw new BuildException($"launcher dry run failed (exit {code}):\n{launcherOut}");
            }

            LauncherProcessRules.AssertPassthrough(launcherOut, fakeGame);
            Console.Out.WriteLine("launcher: unknown arguments reach the game, in order, quoted - OK");
            return;
        }

        // End to end through the real process enumeration: the sleeper is copied to
        // CK2game.exe under the test tree (never the game install) and started. The
        // launcher must find it by image path and refuse, naming the pid and the
        // tasklist command; nothing is launched or injected.
        string liveDir = Path.Combine(scratch, "livegame");
        Directory.CreateDirectory(liveDir);
        string liveGame = Path.Combine(liveDir, "CK2game.exe");
        File.Copy(Path.Combine(build, "sleeper.exe"), liveGame, true);
        var sleeper = new Process
        {
            StartInfo = new ProcessStartInfo
            {
                FileName = liveGame,
                WorkingDirectory = liveDir,
                UseShellExecute = false,
                CreateNoWindow = true,
            },
        };
        try
        {
            sleeper.Start();
            bool alive = false;
            for (int i = 0; i < 50; i++)
            {
                try
                {
                    using Process? check = Process.GetProcessById(sleeper.Id);
                    if (check is not null && !check.HasExited)
                    {
                        alive = true;
                        break;
                    }
                }
                catch (ArgumentException)
                {
                }
                catch (InvalidOperationException)
                {
                }

                Thread.Sleep(100);
            }

            if (!alive)
            {
                throw new BuildException("sleeper fixture did not stay alive");
            }

            (int liveCode, string liveDry) = ToolchainDiscovery.RunCaptureMerged(
                launcherExe,
                new[] { "--dry-run", "--game", liveGame, "--dll", fixtureDll });
            if (liveCode != 0)
            {
                throw new BuildException($"launcher dry run with a live game failed (exit {liveCode}):\n{liveDry}");
            }

            if (!liveDry.Contains("would refuse", StringComparison.Ordinal))
            {
                throw new BuildException($"launcher did not notice the running game in dry run:\n{liveDry}");
            }

            (int refuseCode, string refuseOut) = ToolchainDiscovery.RunCaptureMerged(
                launcherExe,
                new[] { "--no-messagebox", "--game", liveGame, "--dll", fixtureDll });
            LauncherProcessRules.AssertRefusal(refuseOut, refuseCode, sleeper.Id);
            Console.Out.WriteLine("launcher: a game already running for this install is refused (exit 14) - OK");
        }
        finally
        {
            try
            {
                if (!sleeper.HasExited)
                {
                    sleeper.Kill();
                    sleeper.WaitForExit(3000);
                }
            }
            catch (InvalidOperationException)
            {
            }
            catch (System.ComponentModel.Win32Exception)
            {
            }

            sleeper.Dispose();
        }
    }
}
