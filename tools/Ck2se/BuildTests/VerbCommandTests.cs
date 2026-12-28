using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Text;
using Ck2se.Build;

namespace Ck2se.BuildTests;

internal static class VerbCommandTests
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

    private static (int Code, string Output) RunCli(
        string exe,
        IReadOnlyList<string> arguments,
        string workingDirectory,
        IReadOnlyDictionary<string, string?> environment)
    {
        var startInfo = new ProcessStartInfo
        {
            FileName = exe,
            UseShellExecute = false,
            RedirectStandardOutput = true,
            RedirectStandardError = true,
            CreateNoWindow = true,
            StandardOutputEncoding = Encoding.UTF8,
            StandardErrorEncoding = Encoding.UTF8,
            WorkingDirectory = workingDirectory,
        };
        foreach (string argument in arguments)
        {
            startInfo.ArgumentList.Add(argument);
        }

        foreach (KeyValuePair<string, string?> entry in environment)
        {
            if (entry.Value is null)
            {
                startInfo.Environment.Remove(entry.Key);
            }
            else
            {
                startInfo.Environment[entry.Key] = entry.Value;
            }
        }

        using var process = new Process { StartInfo = startInfo };
        process.Start();
        var errorTask = process.StandardError.ReadToEndAsync();
        string stdout = process.StandardOutput.ReadToEnd();
        process.WaitForExit();
        return (process.ExitCode, stdout + errorTask.Result);
    }

    public static void Register(TestRunner runner)
    {
        runner.Add("parse: new-mod verb, positional path and flags", () =>
        {
            ParsedCommandLine line = CliParser.Parse(new[]
            {
                "new-mod", "C:\\work\\Example", "--id", "example", "--name", "Example Mod",
                "--mods-root", "mods", "--deploy", "--api-dir", "api", "--force", "--dotnet", "dotnet.exe",
            });
            Check.Equal(Verb.NewMod, line.Options.Verb);
            Check.Equal("Example Mod", line.Options.Name);
            Check.Equal("example", line.Options.Id);
            Check.Equal("C:\\work\\Example", line.Options.Path);
            Check.Equal("mods", line.Options.ModsRoot);
            Check.True(line.Options.Deploy);
            Check.Equal("api", line.Options.ApiDir);
            Check.True(line.Options.Force);
            Check.Equal("dotnet.exe", line.Options.Dotnet);
            Check.Equal(0, line.Options.Positionals.Count);

            ParsedCommandLine aliases = CliParser.Parse(new[]
            {
                "new-mod", ".\\Example", "-Name", "Example", "-Id", "ex", "-Deploy", "-Force", "-Ck2NetApiDir", "api2",
            });
            Check.Equal(Verb.NewMod, aliases.Options.Verb);
            Check.Equal(".\\Example", aliases.Options.Path);
            Check.Equal("Example", aliases.Options.Name);
            Check.Equal("ex", aliases.Options.Id);
            Check.True(aliases.Options.Deploy);
            Check.True(aliases.Options.Force);
            Check.Equal("api2", aliases.Options.ApiDir);

            ParsedCommandLine viaPath = CliParser.Parse(new[] { "new-mod", "--path", "C:\\work\\ViaPath" });
            Check.Equal("C:\\work\\ViaPath", viaPath.Options.Path);
            Check.Equal("", viaPath.Options.Name);

            Check.Throws<UsageException>(() => CliParser.Parse(new[] { "new-mod" }), "new-mod needs a project folder");
            Check.Throws<UsageException>(() => CliParser.Parse(new[] { "new-mod", "A", "B" }), "unexpected argument 'B'");
            Check.Throws<UsageException>(
                () => CliParser.Parse(new[] { "new-mod", "A", "--path", "B" }),
                "already given with --path");
        });

        runner.Add("parse: new-plugin verb, positional path and flags", () =>
        {
            ParsedCommandLine line = CliParser.Parse(new[]
            {
                "new-plugin", "D:\\Projects\\Example", "--id", "example_plugin", "--name", "Example Plugin",
                "--mods-root", "mods", "--ck2se", "C:\\ck2se", "--include-dir", "C:\\inc",
                "--vs-root", "C:\\vs", "--deploy", "--force", "--dry-run",
            });
            Check.Equal(Verb.NewPlugin, line.Options.Verb);
            Check.Equal("Example Plugin", line.Options.Name);
            Check.Equal("example_plugin", line.Options.Id);
            Check.Equal("D:\\Projects\\Example", line.Options.Path);
            Check.Equal("mods", line.Options.ModsRoot);
            Check.Equal("C:\\ck2se", line.Options.Ck2seDir);
            Check.Equal("C:\\inc", line.Options.IncludeDir);
            Check.Equal("C:\\vs", line.Options.VsRoot);
            Check.True(line.Options.Deploy);
            Check.True(line.Options.Force);
            Check.True(line.Options.DryRun);

            ParsedCommandLine aliases = CliParser.Parse(new[]
            {
                "new-plugin", "D:\\Projects\\Example", "--ck2se-dir", "C:\\ck2se", "--include-dir=C:\\inc", "--id=example_plugin",
            });
            Check.Equal(Verb.NewPlugin, aliases.Options.Verb);
            Check.Equal("D:\\Projects\\Example", aliases.Options.Path);
            Check.Equal("C:\\ck2se", aliases.Options.Ck2seDir);
            Check.Equal("C:\\inc", aliases.Options.IncludeDir);
            Check.Equal("example_plugin", aliases.Options.Id);
            Check.Equal(Verb.NewPlugin, CliParser.Parse(new[] { "newplugin", "C:\\work\\Example" }).Options.Verb);
            Check.Equal(
                "Example Plugin",
                CliParser.Parse(new[] { "new-plugin", "C:\\work\\Example", "--name", "Example Plugin" }).Options.Name);

            Check.Throws<UsageException>(() => CliParser.Parse(new[] { "new-plugin" }), "new-plugin needs a project folder");
            Check.Throws<UsageException>(() => CliParser.Parse(new[] { "new-plugin", "A", "B" }), "unexpected argument 'B'");
        });

        runner.Add("parse: host verb flags", () =>
        {
            ParsedCommandLine line = CliParser.Parse(new[]
            {
                "host", "--run", "--clean", "--preset", "debug", "--cmake", "cmake.exe", "--vs-root", "vs",
                "--dotnet", "dotnet.exe",
            });
            Check.Equal(Verb.Host, line.Options.Verb);
            Check.True(line.Options.Run);
            Check.True(line.Options.Clean);
            Check.Equal("debug", line.Options.Preset);
            Check.Equal("cmake.exe", line.Options.CMake);
            Check.Equal("vs", line.Options.VsRoot);
            Check.Equal("dotnet.exe", line.Options.Dotnet);

            ParsedCommandLine bare = CliParser.Parse(new[] { "host" });
            Check.Equal(Verb.Host, bare.Options.Verb);
            Check.False(bare.Options.Run);
            Check.False(bare.Options.Clean);
            Check.Equal<string?>(null, bare.Options.Preset);
        });

        runner.Add("parse: tamper-al modes and validation", () =>
        {
            Check.Equal("badsha", CliParser.Parse(new[] { "tamper-al" }).Options.Mode);
            foreach (string mode in new[] { "badsha", "badmagic", "badsize", "remove" })
            {
                Check.Equal(mode, CliParser.Parse(new[] { "tamper-al", "--mode", mode }).Options.Mode);
            }

            ParsedCommandLine upper = CliParser.Parse(new[] { "tamper-al", "--mode", "BADMAGIC", "--source", "s.bin", "--dest", "d.bin" });
            Check.Equal(Verb.TamperAl, upper.Options.Verb);
            Check.Equal("badmagic", upper.Options.Mode);
            Check.Equal("s.bin", upper.Options.Source);
            Check.Equal("d.bin", upper.Options.Dest);
            Check.Throws<UsageException>(
                () => CliParser.Parse(new[] { "tamper-al", "--mode", "nope" }),
                "invalid value 'nope' for --mode; expected badsha, badmagic, badsize or remove.");
        });

        runner.Add("parse: smoke options", () =>
        {
            ParsedCommandLine line = CliParser.Parse(new[]
            {
                "smoke", "--game", "C:\\g\\CK2game.exe", "--menu-wait-seconds", "60",
                "--shot", "shot.png", "--shot-mode", "screen", "--log-tail", "tail.txt", "--no-close",
            });
            Check.Equal(Verb.Smoke, line.Options.Verb);
            Check.Equal("C:\\g\\CK2game.exe", line.Options.Game);
            Check.True(line.Options.GameSpecified);
            Check.Equal(60, line.Options.MenuWaitSeconds);
            Check.Equal("shot.png", line.Options.Shot);
            Check.Equal("screen", line.Options.ShotMode);
            Check.Equal("tail.txt", line.Options.LogTail);
            Check.True(line.Options.NoClose);

            ParsedCommandLine bare = CliParser.Parse(new[] { "smoke" });
            Check.Equal(45, bare.Options.MenuWaitSeconds);
            Check.Equal("auto", bare.Options.ShotMode);
            Check.False(bare.Options.NoClose);
            foreach (string mode in new[] { "window", "screen", "auto" })
            {
                Check.Equal(mode, CliParser.Parse(new[] { "smoke", "--shot-mode", mode }).Options.ShotMode);
            }

            Check.Equal("window", CliParser.Parse(new[] { "smoke", "--shot-mode", "WINDOW" }).Options.ShotMode);
            Check.Throws<UsageException>(
                () => CliParser.Parse(new[] { "smoke", "--shot-mode", "nope" }),
                "invalid value 'nope' for --shot-mode; expected window, screen or auto.");
            Check.Throws<UsageException>(
                () => CliParser.Parse(new[] { "smoke", "--shot-mode" }),
                "--shot-mode needs a value.");
            Check.Throws<UsageException>(
                () => CliParser.Parse(new[] { "smoke", "--menu-wait-seconds", "abc" }),
                "non-negative integer");
            Check.Throws<UsageException>(
                () => CliParser.Parse(new[] { "smoke", "--menu-wait-seconds", "-1" }),
                "non-negative integer");
        });

        runner.Add("parse: check-loaded and wasd-read-table options", () =>
        {
            ParsedCommandLine check = CliParser.Parse(new[] { "check-loaded", "--game", "CK2game", "--log", "core.log" });
            Check.Equal(Verb.CheckLoaded, check.Options.Verb);
            Check.Equal("CK2game", check.Options.Game);
            Check.Equal("core.log", check.Options.Log);

            ParsedCommandLine wasd = CliParser.Parse(new[]
            {
                "wasd-read-table", "--game", "CK2game", "--table-rva", "0x1768810", "--flag-rva", "32",
            });
            Check.Equal(Verb.WasdReadTable, wasd.Options.Verb);
            Check.Equal("0x1768810", wasd.Options.TableRva);
            Check.Equal("32", wasd.Options.FlagRva);
        });

        runner.Add("parse: CTest helper verbs", () =>
        {
            ParsedCommandLine fixtures = CliParser.Parse(new[] { "plugin-fixtures", "--test-dir", "build\\tests" });
            Check.Equal(Verb.PluginFixtures, fixtures.Options.Verb);
            Check.Equal("build\\tests", fixtures.Options.TestDir);

            ParsedCommandLine launcher = CliParser.Parse(new[]
            {
                "launcher-process-test", "--test-dir", "build\\tests", "--mode", "refusal",
            });
            Check.Equal(Verb.LauncherProcessTest, launcher.Options.Verb);
            Check.Equal("build\\tests", launcher.Options.TestDir);
            Check.Equal("refusal", launcher.Options.Mode);

            Check.Throws<UsageException>(
                () => CliParser.Parse(new[] { "plugin-fixtures" }),
                "plugin-fixtures needs --test-dir <dir>.");
            Check.Throws<UsageException>(
                () => CliParser.Parse(new[] { "launcher-process-test", "--mode", "passthrough" }),
                "launcher-process-test needs --test-dir <dir>.");
            Check.Throws<UsageException>(
                () => CliParser.Parse(new[] { "launcher-process-test", "--test-dir", "d" }),
                "launcher-process-test needs --mode passthrough or refusal.");
            Check.Throws<UsageException>(
                () => CliParser.Parse(new[] { "launcher-process-test", "--test-dir", "d", "--mode", "other" }),
                "invalid value 'other' for --mode; expected passthrough or refusal.");
        });

        runner.Add("parse: start verb and forwarded game arguments", () =>
        {
            ParsedCommandLine line = CliParser.Parse(new[]
            {
                "start", "--preset", "debug", "--game", "C:\\g\\CK2game.exe", "--dry-run",
                "--", "-mod", "mymod", "--game", "ignored",
            });
            Check.Equal(Verb.Start, line.Options.Verb);
            Check.Equal("debug", line.Options.Preset);
            Check.Equal("C:\\g\\CK2game.exe", line.Options.Game);
            Check.True(line.Options.GameSpecified);
            Check.True(line.Options.DryRun);
            Check.Equal(4, line.Options.GameArguments.Count);
            Check.Equal("-mod", line.Options.GameArguments[0]);
            Check.Equal("mymod", line.Options.GameArguments[1]);
            Check.Equal("--game", line.Options.GameArguments[2]);
            Check.Equal("ignored", line.Options.GameArguments[3]);

            ParsedCommandLine plain = CliParser.Parse(new[] { "start" });
            Check.Equal(Verb.Start, plain.Options.Verb);
            Check.Equal(0, plain.Options.GameArguments.Count);
            Check.Equal(0, CliParser.Parse(new[] { "start", "--" }).Options.GameArguments.Count);
            Check.Throws<UsageException>(
                () => CliParser.Parse(new[] { "build", "--", "-mod", "mymod" }),
                "unexpected argument '-mod'");
            Check.Throws<UsageException>(
                () => CliParser.Parse(new[] { "start", "extra" }),
                "unexpected argument 'extra'");

            ParsedCommandLine timed = CliParser.Parse(new[] { "start", "--timestamps", "--", "-mod", "mymod" });
            Check.True(timed.Options.Timestamps);
            Check.Equal(2, timed.Options.GameArguments.Count);
            Check.Equal("-mod", timed.Options.GameArguments[0]);
            Check.Equal("mymod", timed.Options.GameArguments[1]);
            Check.True(CliParser.Parse(new[] { "start", "-ts" }).Options.Timestamps);
            Check.True(CliParser.Parse(new[] { "start", "--ts" }).Options.Timestamps);
            Check.False(CliParser.Parse(new[] { "start" }).Options.Timestamps);
        });

        runner.Add("start: launcher path and arguments", () =>
        {
            Check.Equal(
                Path.Combine("C:\\repo", "build", "bin", "Release", "CK2SE.exe"),
                StartRules.LauncherPath("C:\\repo", "Release"));
            Check.Equal(
                Path.Combine("C:\\repo", "build", "bin", "Debug", "CK2SE.exe"),
                StartRules.LauncherPath("C:\\repo", "Debug"));

            IReadOnlyList<string> none = StartRules.LauncherArguments("", Array.Empty<string>());
            Check.Equal(0, none.Count);
            IReadOnlyList<string> gameArgs = StartRules.LauncherArguments("", new[] { "-mod", "mymod" });
            Check.Equal(2, gameArgs.Count);
            Check.Equal("-mod", gameArgs[0]);
            Check.Equal("mymod", gameArgs[1]);
            IReadOnlyList<string> both = StartRules.LauncherArguments("C:\\g\\CK2game.exe", new[] { "-mod", "mymod" });
            Check.Equal(4, both.Count);
            Check.Equal("--game", both[0]);
            Check.Equal("C:\\g\\CK2game.exe", both[1]);
            Check.Equal("-mod", both[2]);
            Check.Equal("mymod", both[3]);
            Check.Equal(
                "C:\\repo\\build\\bin\\Release\\CK2SE.exe --game C:\\g\\CK2game.exe -mod mymod",
                StartRules.FormatCommand("C:\\repo\\build\\bin\\Release\\CK2SE.exe", both));

            IReadOnlyList<string> timed = StartRules.LauncherArguments(
                "C:\\g\\CK2game.exe", new[] { "-mod", "mymod" }, timestamps: true);
            Check.Equal(5, timed.Count);
            Check.Equal("--game", timed[0]);
            Check.Equal("C:\\g\\CK2game.exe", timed[1]);
            Check.Equal("--timestamps", timed[2]);
            Check.Equal("-mod", timed[3]);
            Check.Equal("mymod", timed[4]);
            Check.Equal(
                "C:\\repo\\build\\bin\\Release\\CK2SE.exe --game C:\\g\\CK2game.exe --timestamps -mod mymod",
                StartRules.FormatCommand("C:\\repo\\build\\bin\\Release\\CK2SE.exe", timed));
        });

        runner.Add("start: existing launcher is detected per configuration", () =>
        {
            string root = Temp.Dir("ck2se-start-present-");
            try
            {
                Check.False(StartRules.HasLauncher(root, "Release"));
                string bin = Path.Combine(root, "build", "bin", "Release");
                string launcher = StartRules.LauncherPath(root, "Release");
                Directory.CreateDirectory(Path.GetDirectoryName(launcher)!);
                File.WriteAllText(launcher, "");
                File.WriteAllText(Path.Combine(bin, "ck2se.dll"), "");
                File.WriteAllText(Path.Combine(bin, "ck2al-3-3-3-0.bin"), "");
                Check.False(StartRules.HasLauncher(root, "Release"));
                string managed = Path.Combine(bin, "plugins", "managed");
                Directory.CreateDirectory(managed);
                foreach (string name in new[]
                         {
                             "ck2net.api.dll", "ck2net.host.dll", "ck2net.host.deps.json",
                             "ck2net.host.runtimeconfig.json",
                         })
                {
                    File.WriteAllText(Path.Combine(managed, name), "");
                }

                Check.True(StartRules.HasLauncher(root, "Release"));
                Check.False(StartRules.HasLauncher(root, "Debug"));
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("start --dry-run: prints the built launcher and its arguments without launching", () =>
        {
            string repo = RepoRoot();
            string exe = Path.Combine(repo, "tools", "Ck2se", "Build", "bin", "Release", "net10.0", "ck2se.exe");
            if (!File.Exists(exe))
            {
                throw new Exception($"ck2se.exe not found at '{exe}'; run 'ck2se build' first.");
            }

            string root = Temp.Dir("ck2se-start-dry-");
            try
            {
                string emptyConfig = Path.Combine(root, "empty.json");
                (int Code, string Output) flagged = RunCli(
                    exe,
                    new[]
                    {
                        "start", "--dry-run", "--config", emptyConfig,
                        "--game", "C:\\Games\\CK2\\CK2game.exe", "--", "-mod", "mymod",
                    },
                    repo,
                    new Dictionary<string, string?> { ["CK2_GAME_EXE"] = null, ["CK2SE_PRESET"] = null });
                string releaseLauncher = Path.Combine(repo, "build", "bin", "Release", "CK2SE.exe");
                Check.True(flagged.Code == 0, "start --dry-run failed:\n" + flagged.Output);
                Check.Contains(
                    flagged.Output,
                    "dry-run start: launch " + releaseLauncher + " --game C:\\Games\\CK2\\CK2game.exe -mod mymod");
                Check.Contains(flagged.Output, "nothing was launched");
                if (File.Exists(releaseLauncher))
                {
                    Check.Contains(flagged.Output, "dry-run start: launcher present");
                    Check.False(
                        flagged.Output.Contains("dry-run: stage dist", StringComparison.Ordinal),
                        "start must skip the build when the launcher already exists");
                }
                else
                {
                    Check.Contains(flagged.Output, "dry-run: stage dist");
                }

                Check.False(flagged.Output.Contains("[build] start: ", StringComparison.Ordinal), "dry-run must not launch the launcher");

                string savedConfig = Path.Combine(root, "saved.json");
                Temp.Write(savedConfig, "{\"version\": 1, \"gameExe\": \"C:\\\\Saved\\\\CK2game.exe\"}\n");
                (int Code, string Output) debug = RunCli(
                    exe,
                    new[] { "start", "--dry-run", "--preset", "debug", "--config", savedConfig },
                    repo,
                    new Dictionary<string, string?> { ["CK2_GAME_EXE"] = null, ["CK2SE_PRESET"] = null });
                string debugLauncher = Path.Combine(repo, "build", "bin", "Debug", "CK2SE.exe");
                Check.True(debug.Code == 0, "start --preset debug --dry-run failed:\n" + debug.Output);
                Check.Contains(
                    debug.Output,
                    "dry-run start: launch " + debugLauncher + " --game C:\\Saved\\CK2game.exe");
                Check.False(debug.Output.Contains(" -mod ", StringComparison.Ordinal), "no game arguments were passed");

                (int Code, string Output) timed = RunCli(
                    exe,
                    new[]
                    {
                        "start", "--dry-run", "--timestamps", "--config", emptyConfig,
                        "--game", "C:\\Games\\CK2\\CK2game.exe",
                    },
                    repo,
                    new Dictionary<string, string?> { ["CK2_GAME_EXE"] = null, ["CK2SE_PRESET"] = null });
                Check.True(timed.Code == 0, "start --dry-run --timestamps failed:\n" + timed.Output);
                Check.Contains(
                    timed.Output,
                    "dry-run start: launch " + releaseLauncher + " --game C:\\Games\\CK2\\CK2game.exe --timestamps");
                Check.False(timed.Output.Contains(" -mod ", StringComparison.Ordinal), "no game arguments were passed with --timestamps");
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("parse: usage documents the new verbs", () =>
        {
            string usage = CliParser.Usage;
            Check.Contains(usage, "start       launch the launcher");
            Check.Contains(usage, "ck2se start -- -mod mymod");
            Check.Contains(usage, "new-mod <folder>");
            Check.Contains(usage, "new-plugin <folder>");
            Check.Contains(usage, "--name <name>");
            Check.Contains(usage, "plugin.cmd");
            Check.Contains(usage, "--ck2se <dir>");
            Check.Contains(usage, "--include-dir <dir>");
            Check.Contains(usage, "host        build the ck2net managed host");
            Check.Contains(usage, "smoke       Tier C live diagnostic");
            Check.Contains(usage, "tamper-al   Tier C live diagnostic");
            Check.Contains(usage, "check-loaded");
            Check.Contains(usage, "wasd-read-table");
            Check.Contains(usage, "plugin-fixtures");
            Check.Contains(usage, "launcher-process-test");
            Check.Contains(usage, "--id <id>");
            Check.Contains(usage, "--api-dir <dir>");
            Check.Contains(usage, "mod.cmd");
            Check.Contains(usage, "CK2SE_BUILD_CONFIG");
            Check.Contains(usage, "outside the repository");
            Check.Contains(usage, "--menu-wait-seconds <n>");
            Check.Contains(usage, "--shot-mode window|screen|auto");
            Check.Contains(usage, "--shot <path>");
            Check.Contains(usage, "--timestamps, -ts");
            Check.Contains(usage, "newest dated log tail under <CK2 user dir>\\ck2se\\logs");
            Check.Contains(usage, "check-loaded: log file (default: newest");
            Check.Contains(usage, "CK2SE-*.log under <CK2 user dir>\\ck2se\\logs");
            Check.False(usage.Contains("CK2SE.log", StringComparison.Ordinal));
        });

        runner.Add("new-mod: path-derived id, arbitrary name and project identifier", () =>
        {
            Check.Equal("example", NewModRules.DefaultId("Example"));
            Check.Equal("example_mod", NewModRules.DefaultId("Example_Mod"));
            Check.Equal("my_test_mod", NewModRules.DefaultIdFromPath("C:\\work\\my_test_mod"));
            Check.Equal("my_test_mod", NewModRules.DefaultIdFromPath("C:\\work\\My Test Mod"));
            Check.Equal("my_test_mod", NewModRules.DefaultId("my-test-mod"));
            Check.Equal("mod_123", NewModRules.DefaultId("123"));
            Check.Equal("mod", NewModRules.DefaultId("---"));
            Check.Equal("my_test_mod", NewModRules.DefaultNameFromPath("C:\\work\\my_test_mod"));
            NewModRules.ValidateName("Example");
            NewModRules.ValidateName("My Test Mod & Friends!");
            NewModRules.ValidateName("_A1");
            Check.Throws<BuildException>(() => NewModRules.ValidateName(""), "cannot be empty");
            Check.Throws<BuildException>(() => NewModRules.ValidateName("  "), "cannot be empty");
            Check.Throws<BuildException>(() => NewModRules.ValidateName("Bad\"Name"), "cannot contain");
            Check.Throws<BuildException>(() => NewModRules.ValidateName("Bad\\Name"), "cannot contain");
            Check.Equal("MyTestMod", NewModRules.ProjectName("My Test Mod"));
            Check.Equal("MyTestMod", NewModRules.ProjectName("my_test_mod"));
            Check.Equal("MyTestMod", NewModRules.ProjectName("MyTestMod"));
            Check.Equal("Mod", NewModRules.ProjectName("!!!"));
            Check.Equal("M2Fast", NewModRules.ProjectName("2Fast"));
            NewModRules.ValidateId("example_1");
            Check.Throws<BuildException>(() => NewModRules.ValidateId("Example"), "lowercase letters");
            Check.Throws<BuildException>(() => NewModRules.ValidateId("1example"), "lowercase letters");
            Check.Throws<BuildException>(() => NewModRules.ValidateId("ex-ample"), "lowercase letters");
        });

        runner.Add("new-mod: mod build config path, serialization and parse", () =>
        {
            Check.Equal("example.build.json", ModBuildConfigRules.FileName("example"));
            Check.Equal(
                Path.Combine("C:\\Local", "CK2SE", "example.build.json"),
                ModBuildConfigRules.DefaultPath("example", "C:\\Local"));
            Check.Throws<BuildException>(() => ModBuildConfigRules.DefaultPath("example", ""), "LOCALAPPDATA");
            Check.Equal(
                Path.GetFullPath("custom.json"),
                ModBuildConfigRules.ResolvePath("example", "custom.json"));
            Check.Equal("CK2SE_BUILD_CONFIG", ModBuildConfigRules.EnvironmentVariable);

            var config = new ModBuildConfig
            {
                ModId = "example",
                Ck2seDir = "C:\\src\\ck2se",
                ApiDir = "C:\\src\\ck2se\\build\\bin\\Release\\ck2net\\managed",
                ModsRoot = "C:\\mods\\Paradox Interactive\\Crusader Kings II\\mod",
                Dotnet = "C:\\Program Files\\dotnet\\dotnet.exe",
            };
            string json = ModBuildConfigRules.Serialize(config);
            Check.Contains(json, "\"version\": 1");
            Check.Contains(json, "\"modId\": \"example\"");
            Check.Contains(json, "C:\\\\src\\\\ck2se\\\\build\\\\bin\\\\Release\\\\ck2net\\\\managed");
            Check.Contains(json, "\"dotnet\": \"C:\\\\Program Files\\\\dotnet\\\\dotnet.exe\"");
            ModBuildConfig parsed = ModBuildConfigRules.Parse(json, "test");
            Check.Equal(config.ModId, parsed.ModId);
            Check.Equal(config.Ck2seDir, parsed.Ck2seDir);
            Check.Equal(config.ApiDir, parsed.ApiDir);
            Check.Equal(config.ModsRoot, parsed.ModsRoot);
            Check.Equal(config.Dotnet, parsed.Dotnet);

            ModBuildConfig minimal = ModBuildConfigRules.Parse("{\"apiDir\": \"a\", \"unknown\": 5}", "test");
            Check.Equal("a", minimal.ApiDir);
            Check.Equal("", minimal.ModsRoot);
            Check.Throws<BuildException>(() => ModBuildConfigRules.Parse("{", "test"), "not valid JSON");
            Check.Throws<BuildException>(() => ModBuildConfigRules.Parse("[]", "test"), "JSON object");
            Check.Throws<BuildException>(() => ModBuildConfigRules.Parse("{\"apiDir\": 1}", "test"), "must be a string path");

            var unicodeConfig = new ModBuildConfig
            {
                ModId = "example",
                Ck2seDir = "C:\\src\\ck2se",
                ApiDir = "C:\\src\\jo\u00E3o & R&D\\api",
                ModsRoot = "C:\\mods\\jo\u00E3o's & R&D",
                Dotnet = "C:\\Program Files\\dotnet\\dotnet.exe",
            };
            string unicodeJson = ModBuildConfigRules.Serialize(unicodeConfig);
            Check.Contains(unicodeJson, "jo\u00E3o & R&D");
            Check.False(unicodeJson.Contains("\\u00", StringComparison.Ordinal));
            Check.False(unicodeJson.Contains("\\u0026", StringComparison.Ordinal));
            ModBuildConfig unicodeParsed = ModBuildConfigRules.Parse(unicodeJson, "test");
            Check.Equal(unicodeConfig.ApiDir, unicodeParsed.ApiDir);
            Check.Equal(unicodeConfig.ModsRoot, unicodeParsed.ModsRoot);
            ModBuildConfig escaped = ModBuildConfigRules.Parse(
                "{\"apiDir\": \"jo\\u00E3o \\u0026 R&D\", \"modsRoot\": \"C:\\\\mods\\\\R\\u0026D\"}",
                "test");
            Check.Equal("jo\u00E3o & R&D", escaped.ApiDir);
            Check.Equal("C:\\mods\\R&D", escaped.ModsRoot);

            string root = Temp.Dir("ck2se-modcfg-");
            try
            {
                string path = Path.Combine(root, "nested", "example.build.json");
                Check.Equal("", ModBuildConfigRules.Load(path).ApiDir);
                ModBuildConfigRules.Save(path, config);
                ModBuildConfig loaded = ModBuildConfigRules.Load(path);
                Check.Equal(config.ApiDir, loaded.ApiDir);
                Check.Equal(config.ModsRoot, loaded.ModsRoot);
                Check.Equal(config.Ck2seDir, loaded.Ck2seDir);
                Check.Equal(config.Dotnet, loaded.Dotnet);
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("new-mod: output path resolution and missing project rejects file", () =>
        {
            string root = Temp.Dir("ck2se-newmod-path-");
            try
            {
                string external = Path.Combine(root, "external", "Demo");
                Check.Equal(external, NewModRules.ResolvePath(external));
                Check.Equal("", NewModRules.ResolveModsRoot("", ""));
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("new-mod: mods root resolution and output conflict", () =>
        {
            string relative = Path.Combine("some", "relative", "mods");
            Check.Equal(Path.GetFullPath(relative), NewModRules.ResolveModsRoot(relative, "C:\\Docs"));
            Check.Equal(
                Path.Combine("C:\\Docs", "Paradox Interactive", "Crusader Kings II", "mod"),
                NewModRules.ResolveModsRoot("", "C:\\Docs"));
            Check.Equal("", NewModRules.ResolveModsRoot("", ""));

            string root = Temp.Dir("ck2se-newmod-");
            try
            {
                string missing = Path.Combine(root, "missing");
                Check.False(NewModRules.HasOutputConflict(missing, false));
                string empty = Path.Combine(root, "empty");
                Directory.CreateDirectory(empty);
                Check.False(NewModRules.HasOutputConflict(empty, false));
                string full = Path.Combine(root, "full");
                Directory.CreateDirectory(full);
                File.WriteAllText(Path.Combine(full, "x.txt"), "x");
                Check.True(NewModRules.HasOutputConflict(full, false));
                Check.False(NewModRules.HasOutputConflict(full, true));

                NewModRules.ClearOutputDirectory(full);
                Check.False(File.Exists(Path.Combine(full, "x.txt")), "clear removes stale files");
                Directory.CreateDirectory(Path.Combine(full, ".git"));
                File.WriteAllText(Path.Combine(full, ".git", "HEAD"), "ref\n");
                File.WriteAllText(Path.Combine(full, "stale.cs"), "x\n");
                NewModRules.ClearOutputDirectory(full);
                Check.False(File.Exists(Path.Combine(full, "stale.cs")), "clear removes stale files again");
                Check.True(File.Exists(Path.Combine(full, ".git", "HEAD")), "clear keeps .git");
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("new-mod: dotnet argument builders and deploy file list", () =>
        {
            string[] newArgs = NewModRules.DotnetNewArgs("example", "MyTestMod", "My Test Mod", "example", "C:\\work\\Demo", false);
            Check.Equal("new", newArgs[0]);
            Check.Equal("ck2net", newArgs[1]);
            Check.Equal("-n", newArgs[2]);
            Check.Equal("example", newArgs[3]);
            Check.Equal("--id", newArgs[4]);
            Check.Equal("example", newArgs[5]);
            Check.Equal("--displayName", newArgs[6]);
            Check.Equal("My Test Mod", newArgs[7]);
            Check.Equal("--codeName", newArgs[8]);
            Check.Equal("MyTestMod", newArgs[9]);
            Check.Equal("-o", newArgs[10]);
            Check.Equal("C:\\work\\Demo", newArgs[11]);
            Check.Equal(12, newArgs.Length);
            string[] forced = NewModRules.DotnetNewArgs("example", "MyTestMod", "My Test Mod", "example", "C:\\work\\Demo", true);
            Check.Equal("--force", forced[forced.Length - 1]);

            string project = "C:\\work\\Demo\\Example.csproj";
            string[] buildArgs = NewModRules.DotnetBuildArgs(project, "C:\\api", "C:\\mods", false);
            Check.Equal("build", buildArgs[0]);
            Check.Equal(project, buildArgs[1]);
            Check.Equal("Release", buildArgs[3]);
            Check.Equal("-p:Ck2NetApiDir=C:\\api", buildArgs[5]);
            Check.Equal("-p:ModsRoot=C:\\mods", buildArgs[6]);
            Check.Equal(7, buildArgs.Length);
            Check.False(Array.IndexOf(buildArgs, "-p:DeployMod=true") >= 0);
            string[] noMods = NewModRules.DotnetBuildArgs(project, "C:\\api", "", true);
            Check.Equal(7, noMods.Length);
            Check.Equal("-p:Ck2NetApiDir=C:\\api", noMods[5]);
            Check.Equal("-p:DeployMod=true", noMods[6]);

            string[] deployed = NewModRules.ExpectedDeployedFiles("C:\\mods", "example", "Example");
            Check.Equal(6, deployed.Length);
            Check.Equal("C:\\mods\\example.mod", deployed[0]);
            Check.Equal("C:\\mods\\example\\descriptor.mod", deployed[1]);
            Check.Equal("C:\\mods\\example\\localisation\\Example.csv", deployed[2]);
            Check.Equal("C:\\mods\\example\\ck2se\\net\\Example.dll", deployed[3]);
            Check.Equal("C:\\mods\\example\\ck2se\\net\\Example.deps.json", deployed[4]);
            Check.Equal("C:\\mods\\example\\ck2se\\net\\mod.json", deployed[5]);
        });

        runner.Add("tamper-al: byte offsets and validation", () =>
        {
            byte[] source = new byte[102];
            source[0] = 0x01;
            source[42] = 0x0F;
            source[74] = 0x02;

            byte[] badSha = TamperAlRules.Tamper(source, "badsha");
            Check.Equal((byte)0xF0, badSha[42]);
            Check.Equal((byte)0x0F, source[42]);
            Check.Equal((byte)0x01, badSha[0]);

            byte[] badMagic = TamperAlRules.Tamper(source, "badmagic");
            Check.Equal((byte)'X', badMagic[0]);
            Check.Equal((byte)0x0F, badMagic[42]);

            byte[] badSize = TamperAlRules.Tamper(source, "badsize");
            Check.Equal((byte)0x03, badSize[74]);

            Check.Throws<BuildException>(
                () => TamperAlRules.Tamper(new byte[101], "badsha"),
                "source is shorter than the 102-byte header");
            Check.Throws<BuildException>(() => TamperAlRules.Tamper(source, "bogus"), "unknown tamper mode 'bogus'");
            Check.Throws<BuildException>(() => TamperAlRules.Tamper(source, "remove"), "remove");
        });

        runner.Add("tier c: dated core log resolution", () =>
        {
            string root = Temp.Dir("ck2se-tierc-logs-");
            try
            {
                string gameDir = Path.Combine(root, "game");
                Directory.CreateDirectory(gameDir);
                string gameExe = Path.Combine(gameDir, "CK2game.exe");
                File.WriteAllText(gameExe, "");
                string docs = Path.Combine(root, "Docs");
                string docsUserDir = Path.Combine(docs, "Paradox Interactive", "Crusader Kings II");

                Check.Equal(docsUserDir, TierCLogPaths.ResolveUserDirectory(gameExe, docs));
                Check.Equal(docsUserDir, TierCLogPaths.ResolveUserDirectory("CK2game", docs));

                string relativeUser = Path.Combine("relative", "user");
                File.WriteAllText(
                    Path.Combine(gameDir, "userdir.txt"),
                    "\uFEFF\"relative\\user\"\r\nignored\r\n");
                Check.Equal(Path.Combine(gameDir, relativeUser), TierCLogPaths.ResolveUserDirectory(gameExe, docs));

                string custom = Path.Combine(root, "custom user");
                File.WriteAllText(Path.Combine(gameDir, "userdir.txt"), custom + "\r\n");
                Check.Equal(custom, TierCLogPaths.ResolveUserDirectory(gameExe, docs));

                Check.Equal("D:\\Profile\\CK2", TierCLogPaths.ParseUserDirFile("  \"D:\\Profile\\CK2\"  \r\nignored\n"));
                Check.Equal("", TierCLogPaths.ParseUserDirFile(" \r\n "));
                Check.Equal(
                    Path.Combine(custom, "ck2se", "logs"),
                    TierCLogPaths.LogDirectoryForUserDir(custom));

                string local = Path.Combine(root, "Local");
                var dirs = TierCLogPaths.CandidateLogDirectories(custom, local);
                Check.Equal(2, dirs.Count);
                Check.Equal(Path.Combine(custom, "ck2se", "logs"), dirs[0]);
                Check.Equal(Path.Combine(local, "ck2se", "logs"), dirs[1]);
                Check.Equal(1, TierCLogPaths.CandidateLogDirectories(custom, custom).Count);

                Check.True(TierCLogPaths.IsCoreLogName("CK2SE-2026-12-28-120000.log"));
                Check.False(TierCLogPaths.IsCoreLogName("CK2SE-refused-2026-12-28-120000.log"));
                Check.False(TierCLogPaths.IsCoreLogName("other.log"));

                string logsDir = dirs[0];
                Directory.CreateDirectory(logsDir);
                string older = Path.Combine(logsDir, "CK2SE-2026-12-28-100000.log");
                string newer = Path.Combine(logsDir, "CK2SE-2026-12-28-110000.log");
                string refused = Path.Combine(logsDir, "CK2SE-refused-2026-12-28-120000.log");
                File.WriteAllText(older, "");
                File.WriteAllText(newer, "");
                File.WriteAllText(refused, "");
                File.SetLastWriteTimeUtc(older, new DateTime(2026, 12, 28, 10, 0, 0, DateTimeKind.Utc));
                File.SetLastWriteTimeUtc(newer, new DateTime(2026, 12, 28, 11, 0, 0, DateTimeKind.Utc));
                File.SetLastWriteTimeUtc(refused, new DateTime(2026, 12, 28, 12, 0, 0, DateTimeKind.Utc));
                Check.Equal(newer, TierCLogPaths.NewestCoreLog(dirs));
                Check.Equal(
                    older,
                    TierCLogPaths.NewestCoreLog(
                        dirs,
                        new HashSet<string>(new[] { newer }, StringComparer.OrdinalIgnoreCase)));
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("tier c: check-loaded --dry-run resolves the dated user-dir log", () =>
        {
            string repo = RepoRoot();
            string exe = Path.Combine(repo, "tools", "Ck2se", "Build", "bin", "Release", "net10.0", "ck2se.exe");
            if (!File.Exists(exe))
            {
                throw new Exception($"ck2se.exe not found at '{exe}'; run 'ck2se build' first.");
            }

            string root = Temp.Dir("ck2se-checkloaded-dry-");
            try
            {
                string gameDir = Path.Combine(root, "game");
                Directory.CreateDirectory(gameDir);
                string gameExe = Path.Combine(gameDir, "CK2game.exe");
                File.WriteAllText(gameExe, "");
                string userDir = Path.Combine(root, "user");
                File.WriteAllText(Path.Combine(gameDir, "userdir.txt"), userDir + "\r\n");
                string logsDir = Path.Combine(userDir, "ck2se", "logs");
                Directory.CreateDirectory(logsDir);
                string logFile = Path.Combine(logsDir, "CK2SE-2026-12-28-120000.log");
                File.WriteAllText(logFile, "[2026-12-28T12:00:00.000Z] INFO  log opened\r\n");
                string emptyConfig = Path.Combine(root, "empty.json");

                (int Code, string Output) run = RunCli(
                    exe,
                    new[] { "check-loaded", "--dry-run", "--config", emptyConfig, "--game", gameExe },
                    repo,
                    new Dictionary<string, string?> { ["CK2_GAME_EXE"] = null });
                Check.True(run.Code == 0, "check-loaded --dry-run failed:\n" + run.Output);
                Check.Contains(run.Output, "log " + logFile);
                Check.False(run.Output.Contains("dist\\CK2SE.log", StringComparison.Ordinal), "default log must not use dist\\CK2SE.log");
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("tier c: rva parsing", () =>
        {
            Check.Equal(TierCRules.DefaultTableRva, TierCRules.ParseRva("", TierCRules.DefaultTableRva, "--table-rva"));
            Check.Equal(0x17676A9L, TierCRules.ParseRva("0x17676A9", 0, "--flag-rva"));
            Check.Equal(123L, TierCRules.ParseRva("123", 0, "--table-rva"));
            Check.Throws<UsageException>(() => TierCRules.ParseRva("zz", 0, "--table-rva"), "needs a non-negative address");
            Check.Throws<UsageException>(() => TierCRules.ParseRva("-5", 0, "--table-rva"), "needs a non-negative address");
        });

        runner.Add("launcher-process: passthrough output assertions", () =>
        {
            string valid = "game C:\\x\\CK2game.exe args -mod=mod/GoodMod.mod -mod \"mod/Dup A.mod\"";
            LauncherProcessRules.AssertPassthrough(valid, "C:\\x\\CK2game.exe");
            Check.Throws<BuildException>(
                () => LauncherProcessRules.AssertPassthrough("args -mod=mod/GoodMod.mod -mod \"mod/Dup A.mod\"", "C:\\x\\CK2game.exe"),
                "launcher lost the game path");
            Check.Throws<BuildException>(
                () => LauncherProcessRules.AssertPassthrough("C:\\x\\CK2game.exe -mod \"mod/Dup A.mod\"", "C:\\x\\CK2game.exe"),
                "launcher did not forward");
            Check.Throws<BuildException>(
                () => LauncherProcessRules.AssertPassthrough("C:\\x\\CK2game.exe -mod=mod/GoodMod.mod", "C:\\x\\CK2game.exe"),
                "launcher did not quote");
            Check.Throws<BuildException>(
                () => LauncherProcessRules.AssertPassthrough("C:\\x\\CK2game.exe -mod \"mod/Dup A.mod\" -mod=mod/GoodMod.mod", "C:\\x\\CK2game.exe"),
                "launcher reordered");
        });

        runner.Add("launcher-process: refusal output assertions", () =>
        {
            string valid = "a game already running; find it with tasklist /FI \"IMAGENAME eq CK2game.exe\" (pid 1234)";
            LauncherProcessRules.AssertRefusal(valid, 14, 1234);
            Check.Throws<BuildException>(() => LauncherProcessRules.AssertRefusal(valid, 0, 1234), "was not refused (exit 0)");
            Check.Throws<BuildException>(
                () => LauncherProcessRules.AssertRefusal("tasklist /FI pid 1234", 14, 1234),
                "did not say what is already running");
            Check.Throws<BuildException>(
                () => LauncherProcessRules.AssertRefusal("already running pid 1234", 14, 1234),
                "did not say how to find the running process");
            Check.Throws<BuildException>(
                () => LauncherProcessRules.AssertRefusal("already running tasklist /FI pid 9999", 14, 1234),
                "did not name pid 1234");
        });
    }
}
