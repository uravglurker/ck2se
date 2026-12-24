using System;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Linq;

namespace Ck2se.Build;

public static class Program
{
    private const int StaleToolExitCode = 42;

    public static int Main(string[] args)
    {
        try
        {
            if (IsOlderThanSources())
            {
                if (string.Equals(Environment.GetEnvironmentVariable("CK2SE_SHIM"), "1", StringComparison.Ordinal))
                {
                    return StaleToolExitCode;
                }

                Console.Error.WriteLine("[ck2se] the tool is older than its sources; rebuild tools/Ck2se/Build or run it through ck2se.cmd.");
                return 1;
            }

            ParsedCommandLine parsed = CliParser.Parse(args);
            if (parsed.ShowHelp)
            {
                Console.Out.Write(CliParser.Usage);
                return 0;
            }

            // The configure verb is the user-setup command: it uses the config
            // file it writes, needs no repository root and never resolves build
            // options.
            if (parsed.Options.Verb == Verb.Configure)
            {
                ConfigureCommand.Run(parsed.Options, Console.In, Console.Out, !Console.IsInputRedirected);
                return 0;
            }

            string repoRoot = FindRepoRoot();
            if (parsed.ShowVersion)
            {
                Console.Out.WriteLine("ck2se " + ReadVersion(repoRoot));
                return 0;
            }

            string configPath = ConfigStore.ResolvePath(parsed.Options.ConfigPath);
            UserConfig userConfig = ConfigStore.Load(configPath);
            ResolvedOptions options = OptionResolver.Resolve(
                parsed.Options,
                OptionLayer.FromEnvironment(),
                userConfig,
                discovery: new OptionLayer { Preset = "release" },
                configPath: configPath);
            var context = new BuildContext(repoRoot, options);
            var started = Stopwatch.StartNew();
            switch (options.Verb)
            {
                case Verb.CMakeConfigure:
                    context.CMakeConfigureVerb();
                    break;
                case Verb.Build:
                    context.BuildStage();
                    break;
                case Verb.Start:
                    return context.StartVerb();
                case Verb.Test:
                case Verb.All:
                    context.BuildStage();
                    context.TestStage();
                    break;
                case Verb.Clean:
                    context.CleanVerb();
                    return 0;
                case Verb.Deploy:
                    context.DeployVerb();
                    break;
                case Verb.Package:
                    context.PackageVerb();
                    break;
                case Verb.Release:
                    context.ReleaseVerb();
                    break;
                case Verb.VerifyArtifacts:
                    context.VerifyArtifactsVerb();
                    break;
                case Verb.Legacy:
                    context.InvokeLegacyNative();
                    return 0;
                case Verb.NewMod:
                    context.NewModVerb();
                    break;
                case Verb.NewPlugin:
                    context.NewPluginVerb();
                    break;
                case Verb.Host:
                    context.HostVerb();
                    break;
                case Verb.Smoke:
                    return context.SmokeVerb();
                case Verb.TamperAl:
                    context.TamperAlVerb();
                    return 0;
                case Verb.CheckLoaded:
                    context.CheckLoadedVerb();
                    return 0;
                case Verb.WasdReadTable:
                    return context.WasdReadTableVerb();
                case Verb.PluginFixtures:
                    context.PluginFixturesVerb();
                    return 0;
                case Verb.LauncherProcessTest:
                    context.LauncherProcessTestVerb();
                    return 0;
                default:
                    throw new UsageException($"unknown verb '{options.VerbText}'.", printUsage: true);
            }

            context.ShowTimings();
            double total = started.Elapsed.TotalSeconds;
            Console.Out.WriteLine();
            Console.Out.WriteLine(string.Format(CultureInfo.InvariantCulture, "[build] {0} ok ({1:0.0}s)", VerbName(options.Verb), total));
            return 0;
        }
        catch (UsageException ex)
        {
            Console.Error.WriteLine("[build] " + ex.Message);
            if (ex.PrintUsage)
            {
                Console.Out.Write(CliParser.Usage);
            }

            return 2;
        }
        catch (Exception ex)
        {
            Console.Error.WriteLine("[build] ERROR: " + ex.Message);
            return 1;
        }
    }

    private static string VerbName(Verb verb)
    {
        return verb switch
        {
            Verb.Configure => "configure",
            Verb.CMakeConfigure => "cmake-configure",
            Verb.Build => "build",
            Verb.Start => "start",
            Verb.Test => "test",
            Verb.All => "all",
            Verb.Clean => "clean",
            Verb.Deploy => "deploy",
            Verb.Package => "package",
            Verb.Release => "release",
            Verb.VerifyArtifacts => "verify-artifacts",
            Verb.Legacy => "legacy",
            Verb.NewMod => "new-mod",
            Verb.NewPlugin => "new-plugin",
            Verb.Host => "host",
            Verb.Smoke => "smoke",
            Verb.TamperAl => "tamper-al",
            Verb.CheckLoaded => "check-loaded",
            Verb.WasdReadTable => "wasd-read-table",
            Verb.PluginFixtures => "plugin-fixtures",
            Verb.LauncherProcessTest => "launcher-process-test",
            _ => "all",
        };
    }

    public static string FindRepoRoot()
    {
        foreach (string start in new[] { AppContext.BaseDirectory, Directory.GetCurrentDirectory() })
        {
            DirectoryInfo? current = new DirectoryInfo(Path.GetFullPath(start));
            while (current is not null)
            {
                if (File.Exists(Path.Combine(current.FullName, "global.json")) &&
                    File.Exists(Path.Combine(current.FullName, "VERSION")) &&
                    Directory.Exists(Path.Combine(current.FullName, "ck2net", "gen")) &&
                    Directory.Exists(Path.Combine(current.FullName, "ck2al", "gen")))
                {
                    return current.FullName;
                }

                current = current.Parent;
            }
        }

        throw new BuildException("cannot locate the repository root from the tool location or the working directory");
    }

    public static bool IsOlderThanSources()
    {
        string baseDir = AppContext.BaseDirectory;
        string projectDir = Path.GetFullPath(Path.Combine(baseDir, "..", "..", ".."));
        if (!File.Exists(Path.Combine(projectDir, "Ck2se.Build.csproj")))
        {
            return false;
        }

        string exePath = Path.Combine(baseDir, "ck2se.exe");
        string stampPath = File.Exists(exePath) ? exePath : typeof(Program).Assembly.Location;
        if (!File.Exists(stampPath))
        {
            return false;
        }

        DateTime stamp = File.GetLastWriteTimeUtc(stampPath);
        foreach (string source in Directory.EnumerateFiles(projectDir, "*.cs", SearchOption.TopDirectoryOnly)
                     .Concat(Directory.EnumerateFiles(projectDir, "*.csproj", SearchOption.TopDirectoryOnly)))
        {
            if (File.GetLastWriteTimeUtc(source) > stamp)
            {
                return true;
            }
        }

        return false;
    }

    private static string ReadVersion(string repoRoot)
    {
        string versionFile = Path.Combine(repoRoot, "VERSION");
        if (File.Exists(versionFile))
        {
            string[] lines = File.ReadAllLines(versionFile).Where(line => line.Trim().Length > 0).ToArray();
            if (lines.Length > 0)
            {
                return lines[0].Trim();
            }
        }

        return typeof(Program).Assembly.GetName().Version?.ToString() ?? "unknown";
    }
}
