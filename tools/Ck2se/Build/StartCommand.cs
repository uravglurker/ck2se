using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;

namespace Ck2se.Build;

public static class StartRules
{
    public static string LauncherPath(string repoRoot, string config)
    {
        return Path.Combine(repoRoot, "build", "bin", config, "CK2SE.exe");
    }

    public static bool HasLauncher(string repoRoot, string config)
    {
        string bin = Path.Combine(repoRoot, "build", "bin", config);
        string managed = Path.Combine(bin, "plugins", "managed");
        return File.Exists(LauncherPath(repoRoot, config)) &&
               File.Exists(Path.Combine(bin, "CK2SE.dll")) &&
               File.Exists(Path.Combine(bin, "ck2al-3-3-3-0.bin")) &&
               File.Exists(Path.Combine(managed, "Ck2Net.Api.dll")) &&
               File.Exists(Path.Combine(managed, "CK2NET.Host.dll")) &&
               File.Exists(Path.Combine(managed, "CK2NET.Host.deps.json")) &&
               File.Exists(Path.Combine(managed, "CK2NET.Host.runtimeconfig.json"));
    }

    public static IReadOnlyList<string> LauncherArguments(string game, IReadOnlyList<string> gameArguments,
        bool timestamps = false)
    {
        var arguments = new List<string>();
        if (!string.IsNullOrEmpty(game))
        {
            arguments.Add("--game");
            arguments.Add(game);
        }

        if (timestamps)
        {
            arguments.Add("--timestamps");
        }

        arguments.AddRange(gameArguments);
        return arguments;
    }

    public static string FormatCommand(string launcher, IReadOnlyList<string> arguments)
    {
        if (arguments.Count == 0)
        {
            return launcher;
        }

        var parts = new List<string>();
        foreach (string argument in arguments)
        {
            parts.Add(Quote(argument));
        }

        return launcher + " " + string.Join(" ", parts);
    }

    private static string Quote(string argument)
    {
        if (argument.Length > 0 && argument.IndexOfAny(new[] { ' ', '\t', '"' }) < 0)
        {
            return argument;
        }

        var quoted = new System.Text.StringBuilder();
        quoted.Append('"');
        int backslashes = 0;
        foreach (char c in argument)
        {
            if (c == '\\')
            {
                backslashes += 1;
            }
            else if (c == '"')
            {
                quoted.Append('\\', backslashes * 2 + 1);
                quoted.Append('"');
                backslashes = 0;
            }
            else
            {
                quoted.Append('\\', backslashes);
                quoted.Append(c);
                backslashes = 0;
            }
        }

        quoted.Append('\\', backslashes * 2);
        quoted.Append('"');
        return quoted.ToString();
    }
}

public sealed partial class BuildContext
{
    public int StartVerb()
    {
        string launcher = StartRules.LauncherPath(RepoRoot, Config);
        if (!StartRules.HasLauncher(RepoRoot, Config))
        {
            BuildStage();
        }
        else
        {
            WriteLine($"[build] {(DryRun ? "dry-run start" : "start")}: launcher present at {launcher}; skipping build");
        }

        IReadOnlyList<string> arguments =
            StartRules.LauncherArguments(GameExe, Options.GameArguments, Options.Timestamps);
        string command = StartRules.FormatCommand(launcher, arguments);
        if (DryRun)
        {
            WriteLine($"[build] dry-run start: launch {command}");
            WriteLine($"[build] dry-run start: launcher from build\\bin\\{Config} with its own CK2SE.dll and plugins; nothing was launched");
            return 0;
        }

        if (!File.Exists(launcher))
        {
            throw new BuildException($"start: launcher not found at '{launcher}'. Run 'ck2se build' first.");
        }

        WriteLine($"[build] start: {command}");
        var startInfo = new ProcessStartInfo
        {
            FileName = launcher,
            UseShellExecute = false,
        };
        foreach (string argument in arguments)
        {
            startInfo.ArgumentList.Add(argument);
        }

        int code;
        using (var process = new Process { StartInfo = startInfo })
        {
            process.Start();
            process.WaitForExit();
            code = process.ExitCode;
        }

        if (code != 0)
        {
            Console.Error.WriteLine($"[build] launcher exited with code {code}");
            return code;
        }

        WriteLine("[build] game exited");
        return 0;
    }
}
