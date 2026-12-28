using System;
using Ck2se.Build;

namespace Ck2se.BuildTests;

internal static class CliParsingTests
{
    public static void Register(TestRunner runner)
    {
        runner.Add("parse: bare invocation shows help", () =>
        {
            ParsedCommandLine line = CliParser.Parse(Array.Empty<string>());
            Check.True(line.ShowHelp);
            Check.False(line.ShowVersion);
            Check.True(CliParser.Parse(new[] { "" }).ShowHelp);
        });

        runner.Add("parse: options without a verb default to all with release preset", () =>
        {
            ParsedCommandLine line = CliParser.Parse(new[] { "--dry-run" });
            Check.Equal(Verb.All, line.Options.Verb);
            Check.Equal<string?>(null, line.Options.Preset);
            Check.True(line.Options.DryRun);
        });

        runner.Add("parse: verbs are case-insensitive and trimmed", () =>
        {
            ParsedCommandLine line = CliParser.Parse(new[] { "  TeSt " });
            Check.Equal(Verb.Test, line.Options.Verb);
            Check.Equal("  TeSt ", line.Options.VerbText);
        });

        runner.Add("parse: every verb maps", () =>
        {
            Check.Equal(Verb.Configure, CliParser.Parse(new[] { "configure" }).Options.Verb);
            Check.Equal(Verb.CMakeConfigure, CliParser.Parse(new[] { "cmake-configure" }).Options.Verb);
            Check.Equal(Verb.CMakeConfigure, CliParser.Parse(new[] { "CMakeConfigure" }).Options.Verb);
            Check.Equal(Verb.Build, CliParser.Parse(new[] { "build" }).Options.Verb);
            Check.Equal(Verb.All, CliParser.Parse(new[] { "all" }).Options.Verb);
            Check.Equal(Verb.Clean, CliParser.Parse(new[] { "clean" }).Options.Verb);
            Check.Equal(Verb.Deploy, CliParser.Parse(new[] { "deploy" }).Options.Verb);
            Check.Equal(Verb.Package, CliParser.Parse(new[] { "package" }).Options.Verb);
            Check.Equal(Verb.Release, CliParser.Parse(new[] { "release" }).Options.Verb);
            Check.Equal(Verb.VerifyArtifacts, CliParser.Parse(new[] { "verify-artifacts" }).Options.Verb);
            Check.Equal(Verb.NewMod, CliParser.Parse(new[] { "new-mod", "x" }).Options.Verb);
            Check.Equal(Verb.NewPlugin, CliParser.Parse(new[] { "new-plugin", "x" }).Options.Verb);
            Check.Equal(Verb.Start, CliParser.Parse(new[] { "start" }).Options.Verb);
        });

        runner.Add("parse: configure options", () =>
        {
            ParsedCommandLine line = CliParser.Parse(new[]
            {
                "configure", "--show", "--set", "game.exe=g.exe", "--set", "mods.root=m",
                "--reset", "--yes", "--interactive", "--config", "cfg.json",
            });
            Check.Equal(Verb.Configure, line.Options.Verb);
            Check.True(line.Options.ShowConfig);
            Check.Equal(2, line.Options.Set.Count);
            Check.Equal("game.exe=g.exe", line.Options.Set[0]);
            Check.Equal("mods.root=m", line.Options.Set[1]);
            Check.True(line.Options.Reset);
            Check.True(line.Options.Yes);
            Check.True(line.Options.Interactive);
            Check.Equal("cfg.json", line.Options.ConfigPath);
            Check.Equal("cfg.json", CliParser.Parse(new[] { "configure", "-Config", "cfg.json" }).Options.ConfigPath);
            Check.Equal("a=b", CliParser.Parse(new[] { "configure", "--set=a=b" }).Options.Set[0]);
        });

        runner.Add("parse: --game takes an optional value", () =>
        {
            ParsedCommandLine valued = CliParser.Parse(new[] { "test", "--game", "game.exe" });
            Check.True(valued.Options.GameSpecified);
            Check.Equal("game.exe", valued.Options.Game);

            ParsedCommandLine inline = CliParser.Parse(new[] { "test", "--game=game.exe" });
            Check.True(inline.Options.GameSpecified);
            Check.Equal("game.exe", inline.Options.Game);

            ParsedCommandLine bare = CliParser.Parse(new[] { "test", "--game" });
            Check.True(bare.Options.GameSpecified);
            Check.Equal("", bare.Options.Game);

            ParsedCommandLine beforeOption = CliParser.Parse(new[] { "test", "--game", "--dry-run" });
            Check.True(beforeOption.Options.GameSpecified);
            Check.Equal("", beforeOption.Options.Game);
            Check.True(beforeOption.Options.DryRun);

            ParsedCommandLine absent = CliParser.Parse(new[] { "test" });
            Check.False(absent.Options.GameSpecified);
            Check.Equal("", absent.Options.Game);
        });

        runner.Add("parse: usage documents configure, cmake-configure and precedence", () =>
        {
            string usage = CliParser.Usage;
            Check.Contains(usage, "configure   set up this machine once");
            Check.Contains(usage, "cmake-configure");
            Check.Contains(usage, "--config <path>");
            Check.Contains(usage, "--set <key>=<value>");
            Check.Contains(usage, "--reset");
            Check.Contains(usage, "CK2SE_CONFIG");
            Check.Contains(usage, "explicit CLI flag > environment > saved config >");
            Check.Contains(usage, "--game [CK2game.exe]");
        });

        runner.Add("parse: start --timestamps and -ts", () =>
        {
            ParsedCommandLine longForm = CliParser.Parse(new[] { "start", "--timestamps", "--", "-mod", "mymod" });
            Check.True(longForm.Options.Timestamps);
            Check.Equal(2, longForm.Options.GameArguments.Count);
            Check.Equal("-mod", longForm.Options.GameArguments[0]);
            Check.Equal("mymod", longForm.Options.GameArguments[1]);
            Check.True(CliParser.Parse(new[] { "start", "-ts" }).Options.Timestamps);
            Check.False(CliParser.Parse(new[] { "start" }).Options.Timestamps);
        });

        runner.Add("parse: help forms", () =>
        {
            Check.True(CliParser.Parse(new[] { "--help" }).ShowHelp);
            Check.True(CliParser.Parse(new[] { "-h" }).ShowHelp);
            Check.True(CliParser.Parse(new[] { "help" }).ShowHelp);
            Check.True(CliParser.Parse(new[] { "build", "--help" }).ShowHelp);
        });

        runner.Add("parse: bare version prints, valued version overrides", () =>
        {
            ParsedCommandLine bare = CliParser.Parse(new[] { "--version" });
            Check.True(bare.ShowVersion);
            ParsedCommandLine valued = CliParser.Parse(new[] { "release", "--version", "0.2.0" });
            Check.False(valued.ShowVersion);
            Check.Equal("0.2.0", valued.Options.Version);
            ParsedCommandLine inline = CliParser.Parse(new[] { "verify-artifacts", "--version=0.3.0" });
            Check.Equal("0.3.0", inline.Options.Version);
            Check.Throws<UsageException>(() => CliParser.Parse(new[] { "release", "--version" }), "--version needs a value");
        });

        runner.Add("parse: options and repeatable target", () =>
        {
            ParsedCommandLine line = CliParser.Parse(new[]
            {
                "test", "--preset", "DEBUG", "--target", "a", "--target", "b",
                "--cmake", "cmake.exe", "--vs-root", "vs", "--dotnet", "dotnet.exe",
                "--game", "game.exe", "--install-dir", "i", "--mods-root", "m",
                "--zip", "a.zip", "--dry-run", "--include-known-failures",
            });
            Check.Equal(Verb.Test, line.Options.Verb);
            Check.Equal<string?>("debug", line.Options.Preset);
            Check.Equal(2, line.Options.Targets.Count);
            Check.Equal("a", line.Options.Targets[0]);
            Check.Equal("b", line.Options.Targets[1]);
            Check.Equal("cmake.exe", line.Options.CMake);
            Check.Equal("vs", line.Options.VsRoot);
            Check.Equal("dotnet.exe", line.Options.Dotnet);
            Check.Equal("game.exe", line.Options.Game);
            Check.Equal("i", line.Options.InstallDir);
            Check.Equal("m", line.Options.ModsRoot);
            Check.Equal("a.zip", line.Options.Zip);
            Check.True(line.Options.DryRun);
            Check.True(line.Options.IncludeKnownFailures);
            Check.True(CliParser.Parse(new[] { "test", "--known-failures" }).Options.IncludeKnownFailures);
            Check.True(CliParser.Parse(new[] { "test", "-IncludeKnownFailures" }).Options.IncludeKnownFailures);
        });

        runner.Add("parse: PowerShell-style aliases", () =>
        {
            ParsedCommandLine line = CliParser.Parse(new[]
            {
                "deploy", "-DryRun", "-InstallDir", "i", "-ModsRoot", "m", "-GameExe", "g.exe",
            });
            Check.Equal(Verb.Deploy, line.Options.Verb);
            Check.True(line.Options.DryRun);
            Check.Equal("i", line.Options.InstallDir);
            Check.Equal("m", line.Options.ModsRoot);
            Check.Equal("g.exe", line.Options.Game);
        });

        runner.Add("parse: legacy switches without a verb select the native driver", () =>
        {
            Check.Equal(Verb.Legacy, CliParser.Parse(new[] { "-Preset", "debug" }).Options.Verb);
            Check.Equal(Verb.Legacy, CliParser.Parse(new[] { "-Clean" }).Options.Verb);
            Check.Equal(Verb.Legacy, CliParser.Parse(new[] { "--target", "x" }).Options.Verb);
            Check.Equal(Verb.Legacy, CliParser.Parse(new[] { "--configure" }).Options.Verb);
            Check.Equal(Verb.Legacy, CliParser.Parse(new[] { "--test", "--preset", "release" }).Options.Verb);
            Check.Equal(Verb.All, CliParser.Parse(new[] { "--dry-run" }).Options.Verb);
            Check.Equal(Verb.Build, CliParser.Parse(new[] { "build", "--clean" }).Options.Verb);
            Check.True(CliParser.Parse(new[] { "build", "--clean" }).Options.Clean);
        });

        runner.Add("parse: usage errors", () =>
        {
            Check.Throws<UsageException>(() => CliParser.Parse(new[] { "--bogus" }), "unknown option '--bogus'");
            Check.Throws<UsageException>(() => CliParser.Parse(new[] { "bogus" }), "unknown verb 'bogus'");
            Check.Throws<UsageException>(() => CliParser.Parse(new[] { "test", "extra" }), "unexpected argument 'extra'");
            Check.Throws<UsageException>(() => CliParser.Parse(new[] { "test", "--preset" }), "needs a value");
            Check.Throws<UsageException>(() => CliParser.Parse(new[] { "test", "--preset", "fast" }), "invalid value 'fast'");
        });

        runner.Add("parse: unknown verb prints usage", () =>
        {
            try
            {
                CliParser.Parse(new[] { "nope" });
                throw new Exception("expected UsageException");
            }
            catch (UsageException ex)
            {
                Check.True(ex.PrintUsage);
            }
        });
    }
}

internal static class OptionResolverTests
{
    private sealed class Config : IConfigLayer
    {
        private readonly System.Collections.Generic.Dictionary<string, string> _values;

        public Config(params (string Key, string Value)[] values)
        {
            _values = new System.Collections.Generic.Dictionary<string, string>(StringComparer.Ordinal);
            foreach ((string key, string value) in values)
            {
                _values[key] = value;
            }
        }

        public string? Get(string key)
        {
            return _values.TryGetValue(key, out string? value) ? value : null;
        }
    }

    private static CliOptions Flags(params string[] args)
    {
        return CliParser.Parse(args).Options;
    }

    public static void Register(TestRunner runner)
    {
        runner.Add("options: precedence flags > environment > config > discovery", () =>
        {
            OptionLayer env = new OptionLayer
            {
                Preset = "debug",
                InstallDir = "env-install",
                ModsRoot = "env-mods",
                Dotnet = "env-dotnet",
                CMake = "env-cmake",
                VsRoot = "env-vs",
                Game = "env-game",
            };
            Config config = new Config(
                ("preset", "debug"),
                ("install-dir", "cfg-install"),
                ("mods-root", "cfg-mods"),
                ("dotnet", "cfg-dotnet"),
                ("cmake", "cfg-cmake"),
                ("vs-root", "cfg-vs"),
                ("game", "cfg-game"));
            OptionLayer discovery = new OptionLayer
            {
                Preset = "release",
                InstallDir = "dis-install",
                ModsRoot = "dis-mods",
                Dotnet = "dis-dotnet",
                CMake = "dis-cmake",
                VsRoot = "dis-vs",
                Game = "dis-game",
            };

            ResolvedOptions allFlags = OptionResolver.Resolve(
                Flags("test", "--preset", "release", "--install-dir", "flag-install", "--mods-root", "flag-mods",
                    "--dotnet", "flag-dotnet", "--cmake", "flag-cmake", "--vs-root", "flag-vs", "--game", "flag-game"),
                env,
                config,
                discovery);
            Check.Equal("release", allFlags.Preset);
            Check.Equal("flag-install", allFlags.InstallDir);
            Check.Equal("flag-mods", allFlags.ModsRoot);
            Check.Equal("flag-dotnet", allFlags.Dotnet);
            Check.Equal("flag-cmake", allFlags.CMake);
            Check.Equal("flag-vs", allFlags.VsRoot);
            Check.Equal("flag-game", allFlags.Game);

            ResolvedOptions envWins = OptionResolver.Resolve(Flags("test"), env, config, discovery);
            Check.Equal("debug", envWins.Preset);
            Check.Equal("env-install", envWins.InstallDir);
            Check.Equal("env-mods", envWins.ModsRoot);
            Check.Equal("env-dotnet", envWins.Dotnet);
            Check.Equal("env-cmake", envWins.CMake);
            Check.Equal("env-vs", envWins.VsRoot);
            Check.Equal("env-game", envWins.Game);

            ResolvedOptions configWins = OptionResolver.Resolve(Flags("test"), environment: null, config, discovery);
            Check.Equal("debug", configWins.Preset);
            Check.Equal("cfg-install", configWins.InstallDir);
            Check.Equal("cfg-mods", configWins.ModsRoot);
            Check.Equal("cfg-dotnet", configWins.Dotnet);
            Check.Equal("cfg-cmake", configWins.CMake);
            Check.Equal("cfg-vs", configWins.VsRoot);
            Check.Equal("cfg-game", configWins.Game);

            ResolvedOptions discoveryWins = OptionResolver.Resolve(Flags("test"), environment: null, config: null, discovery);
            Check.Equal("release", discoveryWins.Preset);
            Check.Equal("dis-install", discoveryWins.InstallDir);
            Check.Equal("dis-game", discoveryWins.Game);
        });

        runner.Add("options: preset defaults to release and rejects other values", () =>
        {
            Check.Equal("release", OptionResolver.Resolve(Flags("test")).Preset);
            Check.Throws<BuildException>(
                () => OptionResolver.Resolve(Flags("test"), new OptionLayer { Preset = "fast" }),
                "invalid preset 'fast'");
        });

        runner.Add("options: flags are carried through", () =>
        {
            ResolvedOptions resolved = OptionResolver.Resolve(Flags("test", "--dry-run", "--include-known-failures", "--target", "x"));
            Check.Equal(Verb.Test, resolved.Verb);
            Check.True(resolved.DryRun);
            Check.True(resolved.IncludeKnownFailures);
            Check.Equal(1, resolved.Targets.Count);
            Check.Equal("x", resolved.Targets[0]);
        });

        runner.Add("options: saved user config is the default layer", () =>
        {
            var config = new UserConfig
            {
                GameExe = "cfg-game.exe",
                InstallDir = "cfg-install",
                ModsRoot = "cfg-mods",
                Dotnet = "cfg-dotnet",
                CMake = "cfg-cmake",
                VsRoot = "cfg-vs",
            };
            OptionLayer env = new OptionLayer { ModsRoot = "env-mods", Game = "env-game" };
            OptionLayer discovery = new OptionLayer { Preset = "release", ModsRoot = "dis-mods", Game = "dis-game" };

            ResolvedOptions fromConfig = OptionResolver.Resolve(Flags("build"), environment: null, config, discovery, "cfg.json");
            Check.Equal("release", fromConfig.Preset);
            Check.Equal("cfg-game.exe", fromConfig.Game);
            Check.False(fromConfig.GameRequested);
            Check.Equal("cfg-install", fromConfig.InstallDir);
            Check.Equal("cfg-mods", fromConfig.ModsRoot);
            Check.Equal("cfg-dotnet", fromConfig.Dotnet);
            Check.Equal("cfg-cmake", fromConfig.CMake);
            Check.Equal("cfg-vs", fromConfig.VsRoot);
            Check.Equal("cfg.json", fromConfig.ConfigPath);

            ResolvedOptions envWins = OptionResolver.Resolve(Flags("build"), env, config, discovery);
            Check.Equal("env-game", envWins.Game);
            Check.Equal("env-mods", envWins.ModsRoot);
            Check.Equal("cfg-install", envWins.InstallDir);

            ResolvedOptions flagWins = OptionResolver.Resolve(
                Flags("build", "--game", "flag-game", "--mods-root", "flag-mods", "--install-dir", "flag-install"), env, config, discovery);
            Check.Equal("flag-game", flagWins.Game);
            Check.Equal("flag-mods", flagWins.ModsRoot);
            Check.Equal("flag-install", flagWins.InstallDir);

            ResolvedOptions bareGame = OptionResolver.Resolve(Flags("test", "--game"), env, config, discovery);
            Check.True(bareGame.GameRequested);
            Check.Equal("env-game", bareGame.Game);

            ResolvedOptions bareGameConfig = OptionResolver.Resolve(Flags("test", "--game"), environment: null, config, discovery);
            Check.True(bareGameConfig.GameRequested);
            Check.Equal("cfg-game.exe", bareGameConfig.Game);

            ResolvedOptions bareGameNothing = OptionResolver.Resolve(Flags("test", "--game"));
            Check.True(bareGameNothing.GameRequested);
            Check.Equal("", bareGameNothing.Game);
        });

        runner.AddSerial("options: Tier A test stays game-free with a configured game", () =>
        {
            var config = new UserConfig { GameExe = "cfg-game.exe" };
            OptionLayer env = new OptionLayer { Game = "env-game.exe" };

            ResolvedOptions bare = OptionResolver.Resolve(Flags("test"), env, config);
            Check.False(bare.GameRequested, "bare test must not request Tier B");
            Check.Equal("env-game.exe", bare.Game, "deploy and --game guard still see the resolved path");

            ResolvedOptions fromConfigOnly = OptionResolver.Resolve(Flags("test"), environment: null, config);
            Check.False(fromConfigOnly.GameRequested);
            Check.Equal("cfg-game.exe", fromConfigOnly.Game);

            ResolvedOptions explicitPath = OptionResolver.Resolve(Flags("test", "--game", "flag-game.exe"), env, config);
            Check.True(explicitPath.GameRequested);
            Check.Equal("flag-game.exe", explicitPath.Game);

            string? savedGame = Environment.GetEnvironmentVariable("CK2_GAME_EXE");
            try
            {
                Environment.SetEnvironmentVariable("CK2_GAME_EXE", "env-game.exe");
                Check.Equal("env-game.exe", OptionLayer.FromEnvironment().Game);
            }
            finally
            {
                Environment.SetEnvironmentVariable("CK2_GAME_EXE", savedGame);
            }
        });
    }
}

internal static class VersionRulesTests
{
    public static void Register(TestRunner runner)
    {
        runner.Add("version: valid forms", () =>
        {
            Check.Equal("0.1.0", VersionRules.Validate("0.1.0", "test"));
            Check.Equal("1.2.3.4", VersionRules.Validate("1.2.3.4", "test"));
            Check.Equal("0.1.0-rc.1", VersionRules.Validate("0.1.0-rc.1", "test"));
            Check.Equal("0.1.0+build.5", VersionRules.Validate("0.1.0+build.5", "test"));
            Check.Equal("0.1.0-alpha+001", VersionRules.Validate("0.1.0-alpha+001", "test"));
            Check.Equal("255.255.255.255", VersionRules.Validate("255.255.255.255", "test"));
        });

        runner.Add("version: invalid forms", () =>
        {
            Check.Throws<BuildException>(() => VersionRules.Validate("1.2", "test"), "invalid version '1.2'");
            Check.Throws<BuildException>(() => VersionRules.Validate("v1.2.3", "test"), "invalid version 'v1.2.3'");
            Check.Throws<BuildException>(() => VersionRules.Validate("1.2.3 4", "test"), "invalid version");
            Check.Throws<BuildException>(() => VersionRules.Validate("1.2.3\\x", "test"), "invalid version");
            Check.Throws<BuildException>(() => VersionRules.Validate("1.2.3..4", "test"), "invalid version");
            Check.Throws<BuildException>(() => VersionRules.Validate("1.2.3-", "test"), "invalid version");
            Check.Throws<BuildException>(() => VersionRules.Validate("", "test"), "invalid version ''");
            Check.Throws<BuildException>(() => VersionRules.Validate("1.2.3-rc..1", "test"), "invalid version");
        });

        runner.Add("version: components must be 0..255", () =>
        {
            Check.Throws<BuildException>(() => VersionRules.Validate("256.0.0", "test"), "0..255");
            Check.Throws<BuildException>(() => VersionRules.Validate("0.300.1", "test"), "0..255");
            Check.Throws<BuildException>(() => VersionRules.Validate("0.1234.1-rc", "test"), "0..255");
        });

        runner.Add("version: numeric prefix strips suffix", () =>
        {
            Check.Equal("0.1.0", VersionRules.NumericPrefix("0.1.0"));
            Check.Equal("0.1.0", VersionRules.NumericPrefix("0.1.0-rc.1"));
            Check.Equal("1.2.3.4", VersionRules.NumericPrefix("1.2.3.4+build"));
        });
    }
}
