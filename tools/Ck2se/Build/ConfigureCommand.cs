using System;
using System.Collections.Generic;
using System.IO;

namespace Ck2se.Build;

// `ck2se configure`: the one-time machine setup verb. It validates and saves the
// user config; the other verbs read it as their default layer.
public static class ConfigureCommand
{
    public static void Run(CliOptions options, TextReader input, TextWriter output, bool stdinIsTerminal)
    {
        bool terminal = stdinIsTerminal || options.Interactive;
        bool dryRun = options.DryRun;
        string path = ConfigStore.ResolvePath(options.ConfigPath);

        if (options.Reset && options.Set.Count > 0)
        {
            throw new UsageException("configure --reset cannot be combined with --set; run them as separate commands.");
        }

        if (options.Reset)
        {
            bool confirmed = options.Yes || ConfirmReset(path, input, output, terminal, dryRun);
            if (!confirmed)
            {
                output.WriteLine("[build] configure reset cancelled; saved config unchanged.");
                return;
            }

            if (dryRun)
            {
                output.WriteLine(File.Exists(path)
                    ? $"[build] dry-run configure: would clear saved config: {path} (nothing was written)"
                    : $"[build] dry-run configure: no saved config to clear: {path}");
            }
            else
            {
                bool removed = ConfigStore.Delete(path);
                output.WriteLine(removed
                    ? $"[build] cleared saved config: {path}"
                    : $"[build] no saved config to clear: {path}");
            }

            if (!options.ShowConfig)
            {
                return;
            }
        }

        if (options.Set.Count > 0)
        {
            ApplySet(path, options.Set, output, dryRun);
            if (!options.ShowConfig)
            {
                return;
            }
        }

        if (options.ShowConfig)
        {
            Show(path, options.ConfigPath, output);
            return;
        }

        if (options.Yes)
        {
            ApplyDiscovered(path, output, dryRun);
            return;
        }

        if (!terminal)
        {
            throw new UsageException(
                "configure needs a terminal for its interactive prompts. Pass --yes to accept the discovered defaults, " +
                "or use --show, --set key=value or --reset.");
        }

        RunInteractive(path, input, output, dryRun);
    }

    private static bool ConfirmReset(string path, TextReader input, TextWriter output, bool terminal, bool dryRun)
    {
        if (!terminal)
        {
            throw new UsageException(
                $"configure --reset clears the saved config '{path}'; pass --yes to confirm without a prompt.");
        }

        output.Write(dryRun
            ? $"[build] dry-run: would remove saved config {path}? [y/N]: "
            : $"[build] remove saved config {path}? [y/N]: ");
        output.Flush();
        string? line = input.ReadLine();
        if (line is null)
        {
            throw new BuildException("configure: unexpected end of input; saved config unchanged.");
        }

        string answer = line.Trim().ToLowerInvariant();
        return answer == "y" || answer == "yes";
    }

    private static void ApplySet(string path, IReadOnlyList<string> sets, TextWriter output, bool dryRun)
    {
        UserConfig working = ConfigStore.Load(path);
        var changes = new List<(string Key, string Value, string? Message)>();
        foreach (string entry in sets)
        {
            int equals = entry.IndexOf('=');
            if (equals <= 0)
            {
                throw new UsageException(
                    $"configure --set needs key=value (got '{entry}'); keys: {string.Join(", ", UserConfig.KeyNames)}.");
            }

            string rawKey = entry.Substring(0, equals).Trim();
            string rawValue = entry.Substring(equals + 1).Trim();
            string? key = UserConfig.CanonicalKey(rawKey);
            if (key is null)
            {
                throw new UsageException(
                    $"unknown config key '{rawKey}'; keys: {string.Join(", ", UserConfig.KeyNames)}.");
            }

            if (rawValue.Length == 0)
            {
                working.SetValue(key, "");
                changes.Add((key, "", null));
                continue;
            }

            ConfigValidationResult result = ConfigValidation.Validate(key, rawValue, working);
            working.SetValue(key, result.Value);
            changes.Add((key, result.Value, result.Message));
        }

        if (!dryRun)
        {
            ConfigStore.Save(path, working);
        }

        string prefix = dryRun ? "[build] dry-run configure: " : "[build] configure: ";
        foreach ((string key, string value, string? message) in changes)
        {
            output.WriteLine(value.Length == 0
                ? $"{prefix}{key} cleared"
                : $"{prefix}{key} = {value}");
            if (!string.IsNullOrEmpty(message))
            {
                output.WriteLine("[build] " + message);
            }
        }

        output.WriteLine(dryRun
            ? $"[build] dry-run configure: validated; would save config: {path} (nothing was written)"
            : $"[build] saved config: {path}");
    }

    private static void ApplyDiscovered(string path, TextWriter output, bool dryRun)
    {
        UserConfig existing = ConfigStore.Load(path);
        var working = new UserConfig();
        Choose("game.exe", existing.GameExe, ConfigDiscovery.DiscoverGameExe(), working, output);
        Choose("mods.root", existing.ModsRoot, ConfigDiscovery.DefaultModsRoot(), working, output);
        Choose("install.dir", existing.InstallDir, ConfigDiscovery.DefaultInstallDir(), working, output);
        Choose("dotnet", existing.Dotnet, "", working, output);
        Choose("cmake", existing.CMake, "", working, output);
        Choose("vs.root", existing.VsRoot, "", working, output);
        if (!dryRun)
        {
            ConfigStore.Save(path, working);
        }

        PrintSaved(path, working, output, dryRun);
    }

    private static string Choose(string key, string saved, string fallback, UserConfig working, TextWriter output)
    {
        if (!string.IsNullOrEmpty(saved))
        {
            try
            {
                ConfigValidationResult kept = ConfigValidation.Validate(key, saved, working);
                working.SetValue(key, kept.Value);
                if (!string.IsNullOrEmpty(kept.Message))
                {
                    output.WriteLine("[build] " + kept.Message);
                }

                return kept.Value;
            }
            catch (BuildException ex)
            {
                output.WriteLine($"[build] warning: saved {key} '{saved}' is not usable: {ex.Message}");
            }
        }

        if (!string.IsNullOrEmpty(fallback))
        {
            ConfigValidationResult chosen = ConfigValidation.Validate(key, fallback, working);
            working.SetValue(key, chosen.Value);
            if (!string.IsNullOrEmpty(chosen.Message))
            {
                output.WriteLine("[build] " + chosen.Message);
            }

            return chosen.Value;
        }

        working.SetValue(key, "");
        return "";
    }

    private static void RunInteractive(string path, TextReader input, TextWriter output, bool dryRun)
    {
        UserConfig existing = ConfigStore.Load(path);
        var working = new UserConfig();
        output.WriteLine($"[build] configure CK2SE on this machine ({path})");
        output.WriteLine("[build] Enter accepts the value in [brackets], '-' clears it, or type a path; nothing is saved until the end.");

        PromptChoice(output, input, "game.exe", "CK2 game executable (CK2game.exe)", existing.GameExe,
            ConfigDiscovery.DiscoverGameExe(), working);
        if (working.GameExe.Length == 0)
        {
            output.WriteLine(
                "[build] note: no CK2game.exe found at the Steam default location; game.exe stays unset. Builds and " +
                "Tier A tests do not need it; set it later with 'ck2se configure --set game.exe=<path>'.");
        }

        PromptChoice(output, input, "mods.root", "CK2 mod folder", existing.ModsRoot,
            ConfigDiscovery.DefaultModsRoot(), working);
        PromptChoice(output, input, "install.dir", "runtime install folder", existing.InstallDir,
            ConfigDiscovery.DefaultInstallDir(), working);
        PromptChoice(output, input, "dotnet", "dotnet.exe (optional override; blank = auto-discover)", existing.Dotnet, "", working);
        PromptChoice(output, input, "cmake", "cmake.exe (optional override; blank = auto-discover)", existing.CMake, "", working);
        PromptChoice(output, input, "vs.root", "Visual Studio install folder (optional override; blank = auto-discover)", existing.VsRoot, "", working);

        while (true)
        {
            output.Write($"[build] save these values to {path}? [Y/n]: ");
            output.Flush();
            string? line = input.ReadLine();
            if (line is null)
            {
                throw new BuildException("configure: unexpected end of input; nothing was saved.");
            }

            string answer = line.Trim().ToLowerInvariant();
            if (answer == "n" || answer == "no")
            {
                output.WriteLine("[build] configure cancelled; nothing was saved.");
                return;
            }

            if (answer == "" || answer == "y" || answer == "yes")
            {
                break;
            }
        }

        if (!dryRun)
        {
            ConfigStore.Save(path, working);
        }

        PrintSaved(path, working, output, dryRun);
    }

    private static string PromptChoice(
        TextWriter output, TextReader input, string key, string label, string saved, string discovered, UserConfig working)
    {
        string candidate;
        if (!string.IsNullOrEmpty(saved))
        {
            try
            {
                ConfigValidationResult kept = ConfigValidation.Validate(key, saved, working);
                candidate = kept.Value;
                if (!string.IsNullOrEmpty(kept.Message))
                {
                    output.WriteLine("[build] " + kept.Message);
                }
            }
            catch (BuildException ex)
            {
                output.WriteLine($"[build] warning: saved {key} '{saved}' is not usable: {ex.Message}");
                candidate = DefaultCandidate(key, discovered, working, output);
            }
        }
        else
        {
            candidate = DefaultCandidate(key, discovered, working, output);
        }

        while (true)
        {
            string shown = candidate.Length > 0 ? candidate : "not set";
            output.Write($"[build] {label} [{shown}]: ");
            output.Flush();
            string? line = input.ReadLine();
            if (line is null)
            {
                throw new BuildException("configure: unexpected end of input; nothing was saved.");
            }

            string text = line.Trim();
            string value = text.Length == 0 ? candidate : text == "-" ? "" : text;
            if (value.Length == 0)
            {
                working.SetValue(key, "");
                return "";
            }

            try
            {
                ConfigValidationResult result = ConfigValidation.Validate(key, value, working);
                working.SetValue(key, result.Value);
                if (!string.IsNullOrEmpty(result.Message))
                {
                    output.WriteLine("[build] " + result.Message);
                }

                return result.Value;
            }
            catch (BuildException ex)
            {
                string detail = ex.Message.StartsWith($"invalid {key}:", StringComparison.Ordinal)
                    ? ex.Message
                    : $"invalid {key}: {ex.Message}";
                output.WriteLine("[build] " + detail);
                output.WriteLine("[build] try again: type a path, '-' to clear or Enter to accept the value in [brackets].");
            }
        }
    }

    private static string DefaultCandidate(string key, string discovered, UserConfig working, TextWriter output)
    {
        if (discovered.Length == 0)
        {
            return "";
        }

        try
        {
            ConfigValidationResult result = ConfigValidation.Validate(key, discovered, working);
            if (!string.IsNullOrEmpty(result.Message))
            {
                output.WriteLine("[build] " + result.Message);
            }

            return result.Value;
        }
        catch (BuildException)
        {
            return "";
        }
    }

    private static void Show(string path, string? configFlag, TextWriter output)
    {
        bool exists = File.Exists(path);
        UserConfig config = exists ? ConfigStore.Load(path) : new UserConfig();
        output.WriteLine(
            $"[build] config file: {path}  (source: {ConfigStore.DescribeSource(configFlag)}; {(exists ? "exists" : "not created yet")})");
        output.WriteLine("[build] keys (saved value, or the default used when unset):");

        string gameDefault = ConfigDiscovery.DiscoverGameExe();
        WriteRow(output, "game.exe", config.GameExe,
            gameDefault.Length > 0 ? gameDefault : "not set (no CK2game.exe at the Steam default; set game.exe)");
        WriteRow(output, "mods.root", config.ModsRoot, ConfigDiscovery.DefaultModsRoot());
        WriteRow(output, "install.dir", config.InstallDir, ConfigDiscovery.DefaultInstallDir());
        WriteRow(output, "dotnet", config.Dotnet, "auto-discovered (PATH, %DOTNET_ROOT%, %ProgramFiles%\\dotnet)");
        WriteRow(output, "cmake", config.CMake, "auto-discovered (PATH, Visual Studio)");
        WriteRow(output, "vs.root", config.VsRoot, "auto-discovered (vswhere)");

        var overrides = new List<string>();
        foreach (string name in ConfigDiscovery.EnvironmentVariables)
        {
            string? value = Environment.GetEnvironmentVariable(name);
            if (!string.IsNullOrEmpty(value))
            {
                overrides.Add($"{name}={value}");
            }
        }

        if (overrides.Count > 0)
        {
            output.WriteLine("[build] environment overrides currently set (these win over the saved values): " +
                             string.Join("; ", overrides));
        }

        output.WriteLine("[build] precedence: --flag > environment > saved config > discovery/default");
    }

    private static void WriteRow(TextWriter output, string key, string saved, string fallback)
    {
        if (saved.Length > 0)
        {
            output.WriteLine($"[build]   {key,-12} = {saved}  (saved)");
        }
        else
        {
            output.WriteLine($"[build]   {key,-12} = <unset>  (default: {fallback})");
        }
    }

    private static void PrintSaved(string path, UserConfig config, TextWriter output, bool dryRun)
    {
        output.WriteLine(dryRun
            ? $"[build] dry-run configure: would save config: {path} (nothing was written)"
            : $"[build] saved config: {path}");
        foreach (string key in UserConfig.KeyNames)
        {
            string value = config.GetValue(key);
            if (value.Length > 0)
            {
                output.WriteLine($"[build]   {key,-12} = {value}");
            }
        }

        output.WriteLine(dryRun
            ? "[build] dry-run configure: nothing was written; precedence is --flag > environment > saved config > discovery."
            : "[build] saved values are the defaults for every command; precedence is --flag > environment > saved config > discovery.");
    }
}
