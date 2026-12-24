using System;
using System.Collections.Generic;

namespace Ck2se.Build;

// One layer of optional values. Precedence is flags > environment > config > discovery,
// so a persisted user configuration can plug in as defaults without touching the verbs.
public sealed class OptionLayer
{
    public string? Preset { get; set; }
    public string? Game { get; set; }
    public string? InstallDir { get; set; }
    public string? ModsRoot { get; set; }
    public string? Dotnet { get; set; }
    public string? CMake { get; set; }
    public string? VsRoot { get; set; }

    public static OptionLayer FromEnvironment()
    {
        return new OptionLayer
        {
            Preset = ReadEnvironment("CK2SE_PRESET"),
            Game = ReadEnvironment("CK2_GAME_EXE"),
            InstallDir = ReadEnvironment("CK2SE_INSTALL_DIR"),
            ModsRoot = ReadEnvironment("CK2SE_MODS_ROOT"),
            Dotnet = ReadEnvironment("CK2SE_DOTNET"),
            CMake = ReadEnvironment("CK2SE_CMAKE"),
            VsRoot = ReadEnvironment("CK2SE_VS_ROOT"),
        };
    }

    private static string? ReadEnvironment(string name)
    {
        string? value = Environment.GetEnvironmentVariable(name);
        return string.IsNullOrEmpty(value) ? null : value;
    }
}

public interface IConfigLayer
{
    string? Get(string key);
}

public sealed class ResolvedOptions
{
    public Verb Verb { get; init; }
    public string VerbText { get; init; } = "";
    public string Preset { get; init; } = "release";
    public IReadOnlyList<string> Targets { get; init; } = Array.Empty<string>();
    public string CMake { get; init; } = "";
    public string VsRoot { get; init; } = "";
    public string Dotnet { get; init; } = "";
    public string Game { get; init; } = "";
    public bool GameRequested { get; init; }
    public string InstallDir { get; init; } = "";
    public string ModsRoot { get; init; } = "";
    public string Version { get; init; } = "";
    public string Zip { get; init; } = "";
    public string ConfigPath { get; init; } = "";
    public bool IncludeKnownFailures { get; init; }
    public bool All { get; init; }
    public bool DryRun { get; init; }
    public bool Timestamps { get; init; }
    public bool Test { get; init; }
    public bool Clean { get; init; }
    public bool Configure { get; init; }
    public string Name { get; init; } = "";
    public string Id { get; init; } = "";
    public string Path { get; init; } = "";
    public string ApiDir { get; init; } = "";
    public string Ck2seDir { get; init; } = "";
    public string IncludeDir { get; init; } = "";
    public bool Deploy { get; init; }
    public bool Force { get; init; }
    public bool Run { get; init; }
    public string Mode { get; init; } = "";
    public int MenuWaitSeconds { get; init; } = 45;
    public string Shot { get; init; } = "";
    public string ShotMode { get; init; } = "auto";
    public string LogTail { get; init; } = "";
    public bool NoClose { get; init; }
    public string Source { get; init; } = "";
    public string Dest { get; init; } = "";
    public string TestDir { get; init; } = "";
    public string Log { get; init; } = "";
    public string TableRva { get; init; } = "";
    public string FlagRva { get; init; } = "";
    public IReadOnlyList<string> GameArguments { get; init; } = Array.Empty<string>();
}

public static class OptionResolver
{
    public static ResolvedOptions Resolve(
        CliOptions flags,
        OptionLayer? environment = null,
        IConfigLayer? config = null,
        OptionLayer? discovery = null,
        string? configPath = null)
    {
        string preset = Pick(flags.Preset, environment?.Preset, config, "preset", discovery?.Preset) ?? "release";
        preset = preset.Trim().ToLowerInvariant();
        if (preset != "debug" && preset != "release")
        {
            throw new BuildException($"invalid preset '{preset}'; expected debug or release.");
        }

        return new ResolvedOptions
        {
            Verb = flags.Verb,
            VerbText = flags.VerbText,
            Preset = preset,
            Targets = flags.Targets,
            CMake = PickNonEmpty(flags.CMake, environment?.CMake, config, "cmake", discovery?.CMake),
            VsRoot = PickNonEmpty(flags.VsRoot, environment?.VsRoot, config, "vs-root", discovery?.VsRoot),
            Dotnet = PickNonEmpty(flags.Dotnet, environment?.Dotnet, config, "dotnet", discovery?.Dotnet),
            Game = PickNonEmpty(flags.Game, environment?.Game, config, "game", discovery?.Game),
            GameRequested = flags.GameSpecified,
            InstallDir = PickNonEmpty(flags.InstallDir, environment?.InstallDir, config, "install-dir", discovery?.InstallDir),
            ModsRoot = PickNonEmpty(flags.ModsRoot, environment?.ModsRoot, config, "mods-root", discovery?.ModsRoot),
            Version = flags.Version,
            Zip = flags.Zip,
            ConfigPath = configPath ?? "",
            IncludeKnownFailures = flags.IncludeKnownFailures,
            All = flags.All,
            DryRun = flags.DryRun,
            Timestamps = flags.Timestamps,
            Test = flags.Test,
            Clean = flags.Clean,
            Configure = flags.Configure,
            Name = flags.Name,
            Id = flags.Id,
            Path = flags.Path,
            ApiDir = flags.ApiDir,
            Ck2seDir = flags.Ck2seDir,
            IncludeDir = flags.IncludeDir,
            Deploy = flags.Deploy,
            Force = flags.Force,
            Run = flags.Run,
            Mode = flags.Mode,
            MenuWaitSeconds = flags.MenuWaitSeconds,
            Shot = flags.Shot,
            ShotMode = flags.ShotMode,
            LogTail = flags.LogTail,
            NoClose = flags.NoClose,
            Source = flags.Source,
            Dest = flags.Dest,
            TestDir = flags.TestDir,
            Log = flags.Log,
            TableRva = flags.TableRva,
            FlagRva = flags.FlagRva,
            GameArguments = flags.GameArguments,
        };
    }

    private static string? Pick(string? flag, string? environment, IConfigLayer? config, string key, string? discovery)
    {
        if (!string.IsNullOrEmpty(flag))
        {
            return flag;
        }

        if (!string.IsNullOrEmpty(environment))
        {
            return environment;
        }

        string? configured = config?.Get(key);
        if (!string.IsNullOrEmpty(configured))
        {
            return configured;
        }

        if (!string.IsNullOrEmpty(discovery))
        {
            return discovery;
        }

        return null;
    }

    private static string PickNonEmpty(string? flag, string? environment, IConfigLayer? config, string key, string? discovery)
    {
        return Pick(flag, environment, config, key, discovery) ?? "";
    }
}
