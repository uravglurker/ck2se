using System;
using System.IO;
using System.Text;
using Ck2se.Build;

namespace Ck2se.BuildTests;

internal static class ConfigStoreTests
{
    public static void Register(TestRunner runner)
    {
        runner.Add("config: key aliases map to canonical keys and option names", () =>
        {
            Check.Equal("game.exe", UserConfig.CanonicalKey("game.exe"));
            Check.Equal("game.exe", UserConfig.CanonicalKey("gameExe"));
            Check.Equal("game.exe", UserConfig.CanonicalKey("game_exe"));
            Check.Equal("game.exe", UserConfig.CanonicalKey("game"));
            Check.Equal("mods.root", UserConfig.CanonicalKey("modsRoot"));
            Check.Equal("mods.root", UserConfig.CanonicalKey("mods-root"));
            Check.Equal("install.dir", UserConfig.CanonicalKey("installDir"));
            Check.Equal("vs.root", UserConfig.CanonicalKey("vsRoot"));
            Check.Equal("dotnet", UserConfig.CanonicalKey("dotnet"));
            Check.Equal("dotnet", UserConfig.CanonicalKey("dotnet.exe"));
            Check.Equal("cmake", UserConfig.CanonicalKey("cmake"));
            Check.Equal<string?>(null, UserConfig.CanonicalKey("preset"));
            Check.Equal<string?>(null, UserConfig.CanonicalKey("bogus"));

            var config = new UserConfig { GameExe = "g", InstallDir = "i", ModsRoot = "m", Dotnet = "d", CMake = "c", VsRoot = "v" };
            Check.Equal("g", config.Get("game"));
            Check.Equal("i", config.Get("install-dir"));
            Check.Equal("m", config.Get("mods-root"));
            Check.Equal("d", config.Get("dotnet"));
            Check.Equal("c", config.Get("cmake"));
            Check.Equal("v", config.Get("vs-root"));
            Check.Equal<string?>(null, config.Get("preset"));
            Check.Equal<string?>(null, new UserConfig().Get("game"));
        });

        runner.AddSerial("config: path resolves --config > CK2SE_CONFIG > default", () =>
        {
            string root = Temp.Dir("ck2se-cfg-");
            string? saved = Environment.GetEnvironmentVariable("CK2SE_CONFIG");
            try
            {
                string local = Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData);
                if (!string.IsNullOrEmpty(local))
                {
                    Check.Equal(Path.Combine(local, "CK2SE", "config.json"), ConfigStore.DefaultPath());
                }

                string flag = Path.Combine(root, "flag.json");
                string envPath = Path.Combine(root, "env.json");
                Environment.SetEnvironmentVariable("CK2SE_CONFIG", envPath);
                Check.Equal(Path.GetFullPath(flag), ConfigStore.ResolvePath(flag));
                Check.Equal(Path.GetFullPath(envPath), ConfigStore.ResolvePath(""));
                Check.Equal("--config", ConfigStore.DescribeSource(flag));
                Check.Equal("CK2SE_CONFIG", ConfigStore.DescribeSource(null));

                Environment.SetEnvironmentVariable("CK2SE_CONFIG", null);
                Check.Equal(ConfigStore.DefaultPath(), ConfigStore.ResolvePath(null));
                Check.Equal("default", ConfigStore.DescribeSource(null));
            }
            finally
            {
                Environment.SetEnvironmentVariable("CK2SE_CONFIG", saved);
                Directory.Delete(root, true);
            }
        });

        runner.Add("config: save and load round-trip with tolerant reading", () =>
        {
            string root = Temp.Dir("ck2se-cfg-");
            try
            {
                string path = Path.Combine(root, "nested", "config.json");
                Check.True(new UserConfig().IsEmpty);
                Check.True(ConfigStore.Load(path).IsEmpty, "missing file reads as an empty config");

                var config = new UserConfig
                {
                    GameExe = Path.Combine(root, "CK2game.exe"),
                    InstallDir = Path.Combine(root, "install"),
                    ModsRoot = Path.Combine(root, "mods"),
                    Dotnet = Path.Combine(root, "dotnet.exe"),
                    CMake = Path.Combine(root, "cmake.exe"),
                    VsRoot = Path.Combine(root, "vs"),
                };
                ConfigStore.Save(path, config);
                Check.True(File.Exists(path));
                string json = File.ReadAllText(path);
                Check.Contains(json, "\"version\": 1");
                Check.Contains(json, "\"gameExe\"");
                Check.Contains(json, "\"installDir\"");
                Check.Contains(json, "\"modsRoot\"");
                Check.Contains(json, "\"vsRoot\"");
                Check.False(json.Contains('\r'), "JSON uses LF line breaks");
                byte[] raw = File.ReadAllBytes(path);
                Check.True(raw.Length > 3 && raw[0] == (byte)'{' && !(raw[0] == 0xEF && raw[1] == 0xBB), "UTF-8 without BOM");

                UserConfig loaded = ConfigStore.Load(path);
                Check.Equal(config.GameExe, loaded.GameExe);
                Check.Equal(config.InstallDir, loaded.InstallDir);
                Check.Equal(config.ModsRoot, loaded.ModsRoot);
                Check.Equal(config.Dotnet, loaded.Dotnet);
                Check.Equal(config.CMake, loaded.CMake);
                Check.Equal(config.VsRoot, loaded.VsRoot);

                // Unknown keys are ignored; null and the JSON key spellings are accepted.
                File.WriteAllText(path,
                    "{\n  \"version\": 1,\n  \"gameExe\": \"g.exe\",\n  \"modsRoot\": null,\n  \"futureKey\": 42,\n  \"installDir\": \"i\"\n}\n");
                UserConfig tolerant = ConfigStore.Load(path);
                Check.Equal("g.exe", tolerant.GameExe);
                Check.Equal("i", tolerant.InstallDir);
                Check.Equal("", tolerant.ModsRoot);

                File.WriteAllText(path, "{\n  // comment\n  \"mods-root\": \"m\",\n}\n");
                Check.Equal("m", ConfigStore.Load(path).ModsRoot);

                File.WriteAllText(path, "{\"version\": 1}");
                ConfigStore.Save(path, new UserConfig());
                Check.False(File.Exists(path), "saving an empty config removes the file");
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("config: malformed or wrong-typed files fail actionably", () =>
        {
            string root = Temp.Dir("ck2se-cfg-");
            try
            {
                string path = Path.Combine(root, "config.json");
                File.WriteAllText(path, "{ not json");
                Check.Throws<BuildException>(() => ConfigStore.Load(path), "is not valid JSON");
                Check.Throws<BuildException>(() => ConfigStore.Load(path), "ck2se configure --reset");

                File.WriteAllText(path, "[]");
                Check.Throws<BuildException>(() => ConfigStore.Load(path), "must hold a JSON object");

                File.WriteAllText(path, "{\"gameExe\": 42}");
                Check.Throws<BuildException>(() => ConfigStore.Load(path), "must be a string path");
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("config: validation checks game.exe name, existence and build fingerprint", () =>
        {
            string root = Temp.Dir("ck2se-cfg-");
            try
            {
                string gameDir = Path.Combine(root, "game");
                Directory.CreateDirectory(gameDir);
                string exe = Path.Combine(gameDir, "CK2game.exe");
                File.WriteAllText(exe, "stub");
                string wrong = Path.Combine(gameDir, "crusader.exe");
                File.WriteAllText(wrong, "stub");

                Check.Throws<BuildException>(
                    () => ConfigValidation.Validate("game.exe", wrong, new UserConfig()),
                    "must name the game executable CK2game.exe");
                Check.Throws<BuildException>(
                    () => ConfigValidation.Validate("game.exe", Path.Combine(root, "nope", "CK2game.exe"), new UserConfig()),
                    "game.exe not found");
                Check.Throws<BuildException>(
                    () => ConfigValidation.Validate("game.exe", Path.Combine(root, "missing", "CK2game.exe"), new UserConfig()),
                    "24,236,024 bytes");
                Check.Throws<BuildException>(
                    () => ConfigValidation.Validate("game.exe", gameDir, new UserConfig()),
                    "must name the game executable CK2game.exe");

                ConfigValidationResult stub = ConfigValidation.Validate("game.exe", exe, new UserConfig());
                Check.Equal(Path.GetFullPath(exe), stub.Value);
                Check.True(stub.Message?.StartsWith("warning:", StringComparison.Ordinal) == true, "mismatched build warns");
                Check.Contains(stub.Message ?? "", "a0cc8e92287ac900b0552f5cca20df5acedf4773244923a77b15bcdbe143b13d");
                Check.Contains(stub.Message ?? "", "24,236,024 bytes");

                ConfigValidationResult cleared = ConfigValidation.Validate("game.exe", "", new UserConfig());
                Check.Equal("", cleared.Value);
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("config: validation guards deploy folders and toolchain paths", () =>
        {
            string root = Temp.Dir("ck2se-cfg-");
            try
            {
                string game = Path.Combine(root, "game");
                Directory.CreateDirectory(game);
                File.WriteAllText(Path.Combine(game, "CK2game.exe"), "stub");
                var context = new UserConfig { GameExe = Path.Combine(game, "CK2game.exe") };

                Check.Throws<BuildException>(
                    () => ConfigValidation.Validate("install.dir", Path.Combine(game, "ck2se"), context),
                    "inside the CK2 game installation");
                Check.Throws<BuildException>(
                    () => ConfigValidation.Validate("mods.root", Path.Combine(game, "mods"), new UserConfig { GameExe = context.GameExe }),
                    "invalid mods.root");
                Check.Throws<BuildException>(
                    () => ConfigValidation.Validate("mods.root", "relative\\mods", context),
                    "must be an absolute path");
                Check.Throws<BuildException>(
                    () => ConfigValidation.Validate("install.dir", context.GameExe, context),
                    "is an existing file");

                string userDir = Path.Combine(root, "user");
                Directory.CreateDirectory(userDir);
                File.WriteAllText(Path.Combine(userDir, "settings.txt"), "stub");
                Check.Throws<BuildException>(
                    () => ConfigValidation.Validate("mods.root", userDir, context),
                    "holds the CK2 settings.txt");

                string mods = Path.Combine(root, "mods");
                ConfigValidationResult ok = ConfigValidation.Validate("mods.root", mods, context);
                Check.Equal(Path.GetFullPath(mods), ok.Value);
                string install = Path.Combine(root, "install");
                Check.Equal(Path.GetFullPath(install), ConfigValidation.Validate("install.dir", install, context).Value);

                string dotnetDir = Path.Combine(root, "dotnet-dir");
                Directory.CreateDirectory(dotnetDir);
                Check.Throws<BuildException>(
                    () => ConfigValidation.Validate("dotnet", dotnetDir, context),
                    "dotnet executable not found");
                Check.Throws<BuildException>(
                    () => ConfigValidation.Validate("cmake", Path.Combine(root, "nope", "cmake.exe"), context),
                    "cmake executable not found");
                Check.Throws<BuildException>(
                    () => ConfigValidation.Validate("vs.root", Path.Combine(root, "novs"), context),
                    "Visual Studio install folder not found");

                string vs = Path.Combine(root, "vs");
                Directory.CreateDirectory(vs);
                Check.Throws<BuildException>(
                    () => ConfigValidation.Validate("vs.root", vs, context),
                    "no MSVC C++ toolset");
                Directory.CreateDirectory(Path.Combine(vs, "VC", "Tools", "MSVC"));
                Check.Equal(Path.GetFullPath(vs), ConfigValidation.Validate("vs.root", vs, context).Value);

                string dotnetExe = Path.Combine(root, "dotnet.exe");
                File.WriteAllText(dotnetExe, "stub");
                Check.Equal(Path.GetFullPath(dotnetExe), ConfigValidation.Validate("dotnet", dotnetExe, context).Value);
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("config: missing game.exe guidance names every source and fix", () =>
        {
            string missing = GameBuild.MissingGameExe("missing.exe", "test --game");
            Check.Contains(missing, "missing.exe");
            Check.Contains(missing, "test --game");
            Check.Contains(missing, "--game");
            Check.Contains(missing, "CK2_GAME_EXE");
            Check.Contains(missing, "configure --set game.exe=");
            Check.Contains(missing, "24,236,024 bytes");
            Check.False(missing.Contains("update the saved game.exe", StringComparison.OrdinalIgnoreCase),
                "missing-path guidance must not assume the saved config");

            string none = GameBuild.NoGameExe();
            Check.Contains(none, "--game");
            Check.Contains(none, "CK2_GAME_EXE");
            Check.Contains(none, "configure --set game.exe=<path>");
        });
    }
}

internal static class ConfigureCommandTests
{
    private static string RunConfigure(out string output, string configPath, TextReader? input, bool terminal, params string[] args)
    {
        var full = new System.Collections.Generic.List<string> { "configure", "--config", configPath };
        full.AddRange(args);
        CliOptions options = CliParser.Parse(full.ToArray()).Options;
        var writer = new StringWriter();
        ConfigureCommand.Run(options, input ?? TextReader.Null, writer, terminal);
        output = writer.ToString();
        return output;
    }

    private static string MakeStubGame(string root)
    {
        string gameDir = Path.Combine(root, "game");
        Directory.CreateDirectory(gameDir);
        string exe = Path.Combine(gameDir, "CK2game.exe");
        File.WriteAllText(exe, "stub");
        return exe;
    }

    public static void Register(TestRunner runner)
    {
        runner.Add("configure: --set validates, saves and --show reports saved vs default", () =>
        {
            string root = Temp.Dir("ck2se-configure-");
            try
            {
                string configPath = Path.Combine(root, "config.json");
                string exe = MakeStubGame(root);
                string mods = Path.Combine(root, "mods");
                string install = Path.Combine(root, "install");

                string output = RunConfigure(out _, configPath, null, false,
                    "--set", "game.exe=" + exe, "--set", "mods.root=" + mods, "--set", "installDir=" + install);
                Check.Contains(output, "game.exe = " + Path.GetFullPath(exe));
                Check.Contains(output, "warning:");
                Check.Contains(output, "saved config: " + Path.GetFullPath(configPath));
                Check.Contains(output, "mods.root = " + Path.GetFullPath(mods));
                Check.Contains(output, "install.dir = " + Path.GetFullPath(install));

                UserConfig saved = ConfigStore.Load(configPath);
                Check.Equal(Path.GetFullPath(exe), saved.GameExe);
                Check.Equal(Path.GetFullPath(mods), saved.ModsRoot);
                Check.Equal(Path.GetFullPath(install), saved.InstallDir);

                string shown = RunConfigure(out _, configPath, null, false, "--show");
                Check.Contains(shown, "config file: " + Path.GetFullPath(configPath));
                Check.Contains(shown, "exists");
                Check.Contains(shown, "game.exe     = " + Path.GetFullPath(exe) + "  (saved)");
                Check.Contains(shown, "mods.root    = " + Path.GetFullPath(mods) + "  (saved)");
                Check.Contains(shown, "install.dir  = " + Path.GetFullPath(install) + "  (saved)");
                Check.Contains(shown, "dotnet       = <unset>  (default:");
                Check.Contains(shown, "vs.root      = <unset>  (default:");
                Check.Contains(shown, "precedence: --flag > environment > saved config > discovery/default");

                string shownAfterSet = RunConfigure(out _, configPath, null, false, "--set", "mods.root=" + Path.Combine(root, "mods2"), "--show");
                Check.Contains(shownAfterSet, "mods.root    = " + Path.GetFullPath(Path.Combine(root, "mods2")) + "  (saved)");
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("configure: bad --set values save nothing and are actionable", () =>
        {
            string root = Temp.Dir("ck2se-configure-");
            try
            {
                string configPath = Path.Combine(root, "config.json");
                string mods = Path.Combine(root, "mods");
                RunConfigure(out _, configPath, null, false, "--set", "mods.root=" + mods);
                string before = File.ReadAllText(configPath);

                Check.Throws<BuildException>(
                    () => RunConfigure(out _, configPath, null, false,
                        "--set", "install.dir=" + Path.Combine(root, "install"),
                        "--set", "game.exe=" + Path.Combine(root, "missing", "CK2game.exe")),
                    "game.exe not found");
                Check.Equal(before, File.ReadAllText(configPath), "a failed --set batch must not change the file");

                Check.Throws<UsageException>(
                    () => RunConfigure(out _, configPath, null, false, "--set", "bogus=x"),
                    "unknown config key 'bogus'");
                Check.Throws<UsageException>(
                    () => RunConfigure(out _, configPath, null, false, "--set", "noequals"),
                    "needs key=value");
                Check.Throws<UsageException>(
                    () => RunConfigure(out _, configPath, null, false, "--reset", "--set", "mods.root=" + mods),
                    "cannot be combined");
                Check.Throws<UsageException>(
                    () => RunConfigure(out _, configPath, null, false),
                    "configure needs a terminal");

                // Clearing the last key removes the file.
                RunConfigure(out _, configPath, null, false, "--set", "mods.root=");
                Check.False(File.Exists(configPath));
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("configure: overlapping mods.root and install.dir are refused at save time", () =>
        {
            string root = Temp.Dir("ck2se-configure-");
            try
            {
                string shared = Path.Combine(root, "shared");
                string inner = Path.Combine(shared, "inner");
                Check.Throws<BuildException>(
                    () => ConfigValidation.Validate("install.dir", inner, new UserConfig { ModsRoot = shared }),
                    "overlaps the saved mods.root");
                Check.Throws<BuildException>(
                    () => ConfigValidation.Validate("mods.root", shared, new UserConfig { InstallDir = inner }),
                    "overlaps the saved install.dir");
                Check.Throws<BuildException>(
                    () => ConfigValidation.Validate("install.dir", shared, new UserConfig { ModsRoot = shared }),
                    "overlaps the saved mods.root");
                ConfigValidationResult separate = ConfigValidation.Validate(
                    "install.dir", Path.Combine(root, "install"), new UserConfig { ModsRoot = shared });
                Check.Equal(Path.GetFullPath(Path.Combine(root, "install")), separate.Value);

                string configPath = Path.Combine(root, "config.json");
                Check.Throws<BuildException>(
                    () => RunConfigure(out _, configPath, null, false,
                        "--set", "mods.root=" + shared, "--set", "install.dir=" + inner),
                    "overlaps the saved mods.root");
                Check.False(File.Exists(configPath), "a refused overlap must not write the config");

                // A config saved earlier is the other folder of a later --set.
                RunConfigure(out _, configPath, null, false, "--set", "install.dir=" + shared);
                string before = File.ReadAllText(configPath);
                Check.Throws<BuildException>(
                    () => RunConfigure(out _, configPath, null, false, "--set", "mods.root=" + inner),
                    "overlaps the saved install.dir");
                Check.Equal(before, File.ReadAllText(configPath));

                // Interactive prompt: the overlapping answer is refused and re-prompted.
                string interactiveConfig = Path.Combine(root, "interactive.json");
                string input = string.Join("\n",
                    "-",                 // game.exe: clear/skip explicitly
                    shared,              // mods.root
                    inner,               // install.dir: overlaps mods.root
                    Path.Combine(root, "install"), // accepted after the re-prompt
                    "", "", "",
                    "y") + "\n";
                string output = RunConfigure(out _, interactiveConfig, new StringReader(input), true, "--interactive");
                Check.Contains(output, "invalid install.dir");
                Check.Contains(output, "overlaps the saved mods.root");
                UserConfig interactive = ConfigStore.Load(interactiveConfig);
                Check.Equal(Path.GetFullPath(shared), interactive.ModsRoot);
                Check.Equal(Path.GetFullPath(Path.Combine(root, "install")), interactive.InstallDir);

                // --yes: a saved overlapping pair is repaired with a warning.
                string yesConfig = Path.Combine(root, "yes.json");
                File.WriteAllText(yesConfig, ConfigStore.Serialize(new UserConfig
                {
                    ModsRoot = shared,
                    InstallDir = inner,
                }));
                string yesOutput = RunConfigure(out _, yesConfig, null, false, "--yes");
                Check.Contains(yesOutput, "warning: saved install.dir");
                Check.Contains(yesOutput, "overlaps the saved mods.root");
                UserConfig repaired = ConfigStore.Load(yesConfig);
                Check.Equal(Path.GetFullPath(shared), repaired.ModsRoot);
                Check.Equal(ConfigDiscovery.DefaultInstallDir(), repaired.InstallDir);
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("configure: --dry-run validates and prints without writing", () =>
        {
            string root = Temp.Dir("ck2se-configure-");
            try
            {
                string configPath = Path.Combine(root, "config.json");
                string mods = Path.Combine(root, "mods");
                string install = Path.Combine(root, "install");

                string setOutput = RunConfigure(out _, configPath, null, false,
                    "--set", "mods.root=" + mods, "--set", "install.dir=" + install, "--dry-run");
                Check.Contains(setOutput, "dry-run configure: mods.root = " + Path.GetFullPath(mods));
                Check.Contains(setOutput, "would save config: " + Path.GetFullPath(configPath));
                Check.Contains(setOutput, "nothing was written");
                Check.False(File.Exists(configPath), "--set --dry-run must not write the config");

                string yesOutput = RunConfigure(out _, configPath, null, false, "--yes", "--dry-run");
                Check.Contains(yesOutput, "would save config: " + Path.GetFullPath(configPath));
                Check.Contains(yesOutput, "nothing was written");
                Check.False(File.Exists(configPath), "--yes --dry-run must not write the config");

                // An existing config stays untouched by a dry-run --set or --reset.
                RunConfigure(out _, configPath, null, false, "--set", "mods.root=" + mods);
                string before = File.ReadAllText(configPath);
                string existingOutput = RunConfigure(out _, configPath, null, false, "--set", "install.dir=" + install, "--dry-run");
                Check.Contains(existingOutput, "would save config");
                Check.Equal(before, File.ReadAllText(configPath));

                string resetOutput = RunConfigure(out _, configPath, null, false, "--reset", "--yes", "--dry-run");
                Check.Contains(resetOutput, "dry-run configure: would clear saved config: " + Path.GetFullPath(configPath));
                Check.Contains(resetOutput, "nothing was written");
                Check.Equal(before, File.ReadAllText(configPath), "--reset --dry-run must not delete the config");
                Check.Throws<UsageException>(
                    () => RunConfigure(out _, configPath, null, false, "--reset", "--dry-run"),
                    "pass --yes");

                // Validation still runs in dry-run.
                Check.Throws<BuildException>(
                    () => RunConfigure(out _, configPath, null, false,
                        "--set", "game.exe=" + Path.Combine(root, "missing", "CK2game.exe"), "--dry-run"),
                    "game.exe not found");

                // Interactive dry-run: prompts and summary run, nothing is written.
                string interactiveConfig = Path.Combine(root, "interactive.json");
                string exe = MakeStubGame(root);
                string input = string.Join("\n", exe, mods, install, "", "", "", "y") + "\n";
                string interactiveOutput = RunConfigure(out _, interactiveConfig, new StringReader(input), true,
                    "--interactive", "--dry-run");
                Check.Contains(interactiveOutput, "CK2 game executable (CK2game.exe)");
                Check.Contains(interactiveOutput, "would save config: " + Path.GetFullPath(interactiveConfig));
                Check.Contains(interactiveOutput, "nothing was written");
                Check.False(File.Exists(interactiveConfig), "interactive --dry-run must not write the config");
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("configure: --reset requires --yes when non-interactive and clears the file", () =>
        {
            string root = Temp.Dir("ck2se-configure-");
            try
            {
                string configPath = Path.Combine(root, "config.json");
                RunConfigure(out _, configPath, null, false, "--set", "mods.root=" + Path.Combine(root, "mods"));
                Check.True(File.Exists(configPath));

                Check.Throws<UsageException>(
                    () => RunConfigure(out _, configPath, null, false, "--reset"),
                    "pass --yes");
                Check.True(File.Exists(configPath));

                string output = RunConfigure(out _, configPath, null, false, "--reset", "--yes");
                Check.Contains(output, "cleared saved config: " + Path.GetFullPath(configPath));
                Check.False(File.Exists(configPath));

                string missing = RunConfigure(out _, configPath, null, false, "--reset", "--yes");
                Check.Contains(missing, "no saved config to clear");

                string shown = RunConfigure(out _, configPath, null, false, "--show");
                Check.Contains(shown, "not created yet");
                Check.Contains(shown, "mods.root    = <unset>");

                // Interactive reset asks first: 'n' keeps the file, 'y' removes it.
                RunConfigure(out _, configPath, null, false, "--set", "mods.root=" + Path.Combine(root, "mods"));
                string declined = RunConfigure(out _, configPath, new StringReader("n\n"), true, "--reset", "--interactive");
                Check.Contains(declined, "cancelled");
                Check.True(File.Exists(configPath));
                string confirmed = RunConfigure(out _, configPath, new StringReader("y\n"), true, "--reset", "--interactive");
                Check.Contains(confirmed, "cleared saved config");
                Check.False(File.Exists(configPath));
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("configure: --yes keeps valid saved values and falls back on unusable ones", () =>
        {
            string root = Temp.Dir("ck2se-configure-");
            try
            {
                string configPath = Path.Combine(root, "config.json");
                string exe = MakeStubGame(root);
                string mods = Path.Combine(root, "mods");
                string install = Path.Combine(root, "install");
                RunConfigure(out _, configPath, null, false,
                    "--set", "game.exe=" + exe, "--set", "mods.root=" + mods, "--set", "install.dir=" + install);

                string output = RunConfigure(out _, configPath, null, false, "--yes");
                Check.Contains(output, "saved config: " + Path.GetFullPath(configPath));
                UserConfig kept = ConfigStore.Load(configPath);
                Check.Equal(Path.GetFullPath(exe), kept.GameExe);
                Check.Equal(Path.GetFullPath(mods), kept.ModsRoot);
                Check.Equal(Path.GetFullPath(install), kept.InstallDir);

                // A saved mods.root inside the game installation (a stale or hand-edited
                // file) is no longer usable: --yes warns and falls back to the
                // Documents default.
                string gameDir = Path.GetDirectoryName(exe) ?? root;
                File.WriteAllText(configPath, ConfigStore.Serialize(new UserConfig
                {
                    GameExe = exe,
                    ModsRoot = Path.Combine(gameDir, "mods"),
                }));
                string fallbackOutput = RunConfigure(out _, configPath, null, false, "--yes");
                Check.Contains(fallbackOutput, "warning: saved mods.root");
                Check.Contains(fallbackOutput, "not usable");
                UserConfig repaired = ConfigStore.Load(configPath);
                Check.Equal(ConfigDiscovery.DefaultModsRoot(), repaired.ModsRoot);
                Check.Equal(Path.GetFullPath(exe), repaired.GameExe);
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("configure: interactive prompts accept, edit, re-prompt on invalid input and cancel", () =>
        {
            string root = Temp.Dir("ck2se-configure-");
            try
            {
                string configPath = Path.Combine(root, "config.json");
                string exe = MakeStubGame(root);
                string mods = Path.Combine(root, "mods");
                string install = Path.Combine(root, "install");

                string input = string.Join("\n",
                    exe,                 // game.exe
                    mods,                // mods.root
                    install,             // install.dir
                    "",                  // dotnet: keep auto-discovery
                    "",                  // cmake
                    "",                  // vs.root
                    "y") + "\n";
                string output = RunConfigure(out _, configPath, new StringReader(input), true, "--interactive");
                Check.Contains(output, "configure CK2SE on this machine");
                Check.Contains(output, "CK2 game executable (CK2game.exe)");
                Check.Contains(output, "saved config: " + Path.GetFullPath(configPath));
                UserConfig config = ConfigStore.Load(configPath);
                Check.Equal(Path.GetFullPath(exe), config.GameExe);
                Check.Equal(Path.GetFullPath(mods), config.ModsRoot);
                Check.Equal(Path.GetFullPath(install), config.InstallDir);
                Check.Equal("", config.Dotnet);

                // Invalid answer is rejected with a message and the prompt repeats.
                // '-' clears game.exe explicitly so the test does not depend on
                // whether CK2 is installed at the Steam default location.
                string retryConfig = Path.Combine(root, "config-retry.json");
                string retryInput = string.Join("\n",
                    "-",                 // game.exe: clear/skip explicitly
                    "relative\\mods",     // invalid: not absolute
                    Path.Combine(root, "mods-ok"),
                    "",                  // install.dir: accept Documents default
                    "", "", "",          // dotnet, cmake, vs.root: keep auto-discovery
                    "y") + "\n";
                string retryOutput = RunConfigure(out _, retryConfig, new StringReader(retryInput), true, "--interactive");
                Check.Contains(retryOutput, "invalid mods.root");
                Check.Contains(retryOutput, "must be an absolute path");
                UserConfig retried = ConfigStore.Load(retryConfig);
                Check.Equal(Path.GetFullPath(Path.Combine(root, "mods-ok")), retried.ModsRoot);
                Check.Equal("", retried.GameExe);
                Check.Equal(ConfigDiscovery.DefaultInstallDir(), retried.InstallDir);

                // '-': the answer 'n' cancels without writing; '-' clears a key.
                string cancelConfig = Path.Combine(root, "config-cancel.json");
                string cancelOutput = RunConfigure(out _, cancelConfig,
                    new StringReader("-" + "\n\n\n\n\n\nn\n"), true, "--interactive");
                Check.Contains(cancelOutput, "cancelled; nothing was saved");
                Check.False(File.Exists(cancelConfig));

                // Unexpected end of input never writes a partial config.
                Check.Throws<BuildException>(
                    () => RunConfigure(out _, configPath, new StringReader(""), true, "--interactive"),
                    "unexpected end of input");
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });
    }
}

internal static class ConfiguredDeployTests
{
    public static void Register(TestRunner runner)
    {
        runner.Add("deploy: saved install.dir is the deploy target; guards still apply", () =>
        {
            string root = Temp.Dir("ck2se-cfg-deploy-");
            try
            {
                string install = Path.Combine(root, "install");
                string mods = Path.Combine(root, "mods");
                var config = new UserConfig { InstallDir = install, ModsRoot = mods };
                CliOptions flags = CliParser.Parse(new[] { "deploy" }).Options;
                ResolvedOptions resolved = OptionResolver.Resolve(flags, environment: null, config, discovery: null, configPath: "cfg.json");
                var context = new BuildContext(root, resolved);
                string installRoot = context.ResolveDeployInstallDir(null);
                Check.Equal(Path.GetFullPath(install), installRoot);
                Check.False(Directory.Exists(install), "resolving targets writes nothing");
                Check.False(Directory.Exists(mods), "resolving targets writes nothing");

                string game = Path.Combine(root, "game");
                Directory.CreateDirectory(game);
                File.WriteAllText(Path.Combine(game, "CK2game.exe"), "stub");
                var unsafeConfig = new UserConfig { InstallDir = Path.Combine(game, "ck2se"), ModsRoot = mods };
                ResolvedOptions unsafeResolved = OptionResolver.Resolve(flags, environment: null, unsafeConfig, discovery: null);
                Check.Throws<BuildException>(
                    () => new BuildContext(root, unsafeResolved).ResolveDeployInstallDir(null),
                    "inside the CK2 game installation");

                string gameDir = Path.Combine(root, "game-dir");
                Directory.CreateDirectory(gameDir);
                var gameGuardConfig = new UserConfig { InstallDir = Path.Combine(gameDir, "ck2se"), ModsRoot = mods };
                ResolvedOptions gameGuardResolved = OptionResolver.Resolve(flags, environment: null, gameGuardConfig, discovery: null);
                Check.Throws<BuildException>(
                    () => new BuildContext(root, gameGuardResolved).ResolveDeployInstallDir(gameDir),
                    "inside the CK2 game installation");

                string userDir = Path.Combine(root, "user");
                Directory.CreateDirectory(userDir);
                File.WriteAllText(Path.Combine(userDir, "settings.txt"), "stub");
                var settingsConfig = new UserConfig { InstallDir = userDir, ModsRoot = mods };
                ResolvedOptions settingsResolved = OptionResolver.Resolve(flags, environment: null, settingsConfig, discovery: null);
                Check.Throws<BuildException>(
                    () => new BuildContext(root, settingsResolved).ResolveDeployInstallDir(null),
                    "holds the CK2 settings.txt");

                // Explicit flag and environment still win over the saved values.
                string envInstall = Path.Combine(root, "env-install");
                string flagInstall = Path.Combine(root, "flag-install");
                ResolvedOptions fromFlag = OptionResolver.Resolve(
                    CliParser.Parse(new[] { "deploy", "--install-dir", flagInstall }).Options,
                    new OptionLayer { InstallDir = envInstall },
                    config);
                Check.Equal(Path.GetFullPath(flagInstall), new BuildContext(root, fromFlag).ResolveDeployInstallDir(null));
                ResolvedOptions fromEnv = OptionResolver.Resolve(
                    CliParser.Parse(new[] { "deploy" }).Options,
                    new OptionLayer { InstallDir = envInstall },
                    config);
                Check.Equal(Path.GetFullPath(envInstall), new BuildContext(root, fromEnv).ResolveDeployInstallDir(null));
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("configured files: fresh --set config feeds build/test/deploy resolution", () =>
        {
            string root = Temp.Dir("ck2se-cfg-integ-");
            try
            {
                string configPath = Path.Combine(root, "config.json");
                string exe = Path.Combine(root, "game", "CK2game.exe");
                Directory.CreateDirectory(Path.GetDirectoryName(exe) ?? root);
                File.WriteAllText(exe, "stub");
                string mods = Path.Combine(root, "mods");
                string install = Path.Combine(root, "install");

                var writer = new StringWriter();
                ConfigureCommand.Run(
                    CliParser.Parse(new[]
                    {
                        "configure", "--config", configPath,
                        "--set", "game.exe=" + exe, "--set", "mods.root=" + mods, "--set", "install.dir=" + install,
                    }).Options,
                    TextReader.Null, writer, false);

                UserConfig config = ConfigStore.Load(configPath);
                ResolvedOptions test = OptionResolver.Resolve(
                    CliParser.Parse(new[] { "test", "--config", configPath }).Options,
                    environment: null,
                    config,
                    new OptionLayer { Preset = "release" },
                    configPath);
                Check.Equal(Path.GetFullPath(exe), test.Game);
                Check.False(test.GameRequested, "bare test stays game-free with game.exe configured");
                Check.Equal(Path.GetFullPath(mods), test.ModsRoot);

                ResolvedOptions tierB = OptionResolver.Resolve(
                    CliParser.Parse(new[] { "test", "--game", "--config", configPath }).Options,
                    environment: null,
                    config,
                    new OptionLayer { Preset = "release" },
                    configPath);
                Check.True(tierB.GameRequested);
                Check.Equal(Path.GetFullPath(exe), tierB.Game);

                ResolvedOptions deploy = OptionResolver.Resolve(
                    CliParser.Parse(new[] { "deploy", "--dry-run", "--config", configPath }).Options,
                    environment: null,
                    config,
                    new OptionLayer { Preset = "release" },
                    configPath);
                string installRoot = new BuildContext(root, deploy).ResolveDeployInstallDir(Path.GetDirectoryName(exe));
                Check.Equal(Path.GetFullPath(install), installRoot);
                Check.Equal(Path.GetFullPath(mods), deploy.ModsRoot);

                ResolvedOptions flagOverride = OptionResolver.Resolve(
                    CliParser.Parse(new[] { "deploy", "--mods-root", Path.Combine(root, "other-mods"), "--config", configPath }).Options,
                    environment: null,
                    config);
                Check.Equal(Path.GetFullPath(Path.Combine(root, "other-mods")), flagOverride.ModsRoot);
                Check.Equal(Path.GetFullPath(install), flagOverride.InstallDir);
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });
    }
}
