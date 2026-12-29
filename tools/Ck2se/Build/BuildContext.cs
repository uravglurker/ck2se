using System;
using System.Collections.Concurrent;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using System.Threading.Tasks;

namespace Ck2se.Build;

public sealed partial class BuildContext
{
    private readonly List<(string Name, double Seconds)> _timings = new();
    private readonly object _timingsLock = new();
    private readonly ThreadLocal<List<(string Suite, string Count)>> _suiteResults =
        new(() => new List<(string, string)>());
    private readonly ThreadLocal<List<StringBuilder>> _captureStack =
        new(() => new List<StringBuilder>());
    private readonly ThreadLocal<bool> _suppressConsole = new(() => false);
    private readonly ThreadLocal<string> _lastOutputText = new(() => "");
    private string _releaseVersion = "";
    private ToolchainInfo? _toolchain;

    public BuildContext(string repoRoot, ResolvedOptions options)
    {
        RepoRoot = repoRoot;
        Options = options;
    }

    public string RepoRoot { get; }
    public ResolvedOptions Options { get; }
    public string Preset => Options.Preset;
    public string Config => Options.Preset == "debug" ? "Debug" : "Release";
    public string DotnetConfig => "Release";
    public bool DryRun => Options.DryRun;
    public bool IncludeKnownFailures => Options.IncludeKnownFailures;
    public bool All => Options.All;
    public string GameExe => Options.Game;
    public string? GameExeDir { get; set; }
    public ToolchainInfo Toolchain => _toolchain ?? throw new BuildException("the toolchain has not been resolved.");
    public bool HasToolchain => _toolchain is not null;
    public string LastOutputText
    {
        get => _lastOutputText.Value ?? "";
        private set => _lastOutputText.Value = value;
    }

    public string PathOf(params string[] parts)
    {
        string path = RepoRoot;
        foreach (string part in parts)
        {
            path = Path.Combine(path, part);
        }

        return path;
    }

    public void WriteLine(string line = "")
    {
        if (!_suppressConsole.Value)
        {
            Console.Out.WriteLine(line);
        }

        foreach (StringBuilder builder in _captureStack.Value!)
        {
            builder.Append(line).Append('\n');
        }
    }

    public void BeginOutputCapture()
    {
        _captureStack.Value!.Add(new StringBuilder());
    }

    public void EndOutputCapture()
    {
        List<StringBuilder> stack = _captureStack.Value!;
        if (stack.Count == 0)
        {
            LastOutputText = "";
            return;
        }

        StringBuilder builder = stack[^1];
        stack.RemoveAt(stack.Count - 1);
        LastOutputText = builder.ToString();
    }

    public void BeginSuiteCapture()
    {
        _captureStack.Value!.Clear();
        _suppressConsole.Value = true;
        BeginOutputCapture();
    }

    public string EndSuiteCapture()
    {
        _suppressConsole.Value = false;
        List<StringBuilder> stack = _captureStack.Value!;
        string text = stack.Count > 0 ? stack[0].ToString() : "";
        stack.Clear();
        LastOutputText = text;
        return text;
    }

    public List<(string Suite, string Count)> CollectSuiteResults()
    {
        List<(string Suite, string Count)> results = _suiteResults.Value!;
        var copy = new List<(string, string)>(results);
        results.Clear();
        return copy;
    }

    public void InvokeTool(string label, string filePath, IReadOnlyList<string> arguments, string? workingDirectory = null, string hint = "",
        IReadOnlyDictionary<string, string?>? environment = null)
    {
        string display = filePath + " " + string.Join(" ", arguments);
        LastOutputText = "";
        if (DryRun)
        {
            WriteLine($"[build] dry-run: {label} :: {display}");
            return;
        }

        WriteLine($"[build] {label}");
        var captured = new List<string>();
        var startInfo = new ProcessStartInfo
        {
            FileName = filePath,
            UseShellExecute = false,
            RedirectStandardOutput = true,
            RedirectStandardError = true,
            WorkingDirectory = string.IsNullOrEmpty(workingDirectory) ? RepoRoot : workingDirectory,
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

        int code;
        using (var process = new Process { StartInfo = startInfo })
        {
            var lines = new BlockingCollection<(bool IsError, string Line)>();
            process.OutputDataReceived += (_, e) =>
            {
                if (e.Data is not null)
                {
                    lines.Add((false, e.Data));
                }
            };
            process.ErrorDataReceived += (_, e) =>
            {
                if (e.Data is not null)
                {
                    lines.Add((true, e.Data));
                }
            };
            process.Start();
            process.BeginOutputReadLine();
            process.BeginErrorReadLine();
            Task completion = Task.Run(() =>
            {
                process.WaitForExit();
                lines.CompleteAdding();
            });
            foreach ((bool isError, string line) in lines.GetConsumingEnumerable())
            {
                WriteLine(line);
                if (!isError)
                {
                    captured.Add(line);
                }
            }

            completion.Wait();
            code = process.ExitCode;
        }

        LastOutputText = string.Join("\n", captured);
        if (code != 0)
        {
            string message = $"{label} failed with exit code {code}.";
            if (!string.IsNullOrEmpty(hint))
            {
                message = message + " " + hint;
            }

            throw new BuildException(message);
        }
    }

    public void InvokeStep(string name, Action body)
    {
        WriteLine();
        WriteLine($"[build] ==> {name}");
        var watch = Stopwatch.StartNew();
        body();
        watch.Stop();
        double seconds = Math.Round(watch.Elapsed.TotalSeconds, 1);
        lock (_timingsLock)
        {
            _timings.Add((name, seconds));
        }

        WriteLine(string.Format(CultureInfo.InvariantCulture, "[build] <== {0}  ({1:0.0}s)", name, seconds));
    }

    public void RecordTiming(string name, double seconds)
    {
        lock (_timingsLock)
        {
            _timings.Add((name, Math.Round(seconds, 1)));
        }
    }

    public void ShowTimings()
    {
        List<(string Name, double Seconds)> timings;
        lock (_timingsLock)
        {
            timings = new List<(string, double)>(_timings);
        }

        if (timings.Count == 0)
        {
            return;
        }

        WriteLine();
        WriteLine("[build] step timings:");
        foreach ((string name, double seconds) in timings)
        {
            WriteLine(string.Format(CultureInfo.InvariantCulture, "[build]   {0,-46} {1,8:0.0}s", name, seconds));
        }
    }

    public void AddSuiteResult(string suite, string count)
    {
        _suiteResults.Value!.Add((suite, count));
    }

    public void ShowTestSummary()
    {
        List<(string Suite, string Count)> results = _suiteResults.Value!;
        if (results.Count == 0)
        {
            return;
        }

        WriteLine();
        WriteLine("[build] test summary:");
        foreach ((string suite, string count) in results)
        {
            WriteLine($"[build]   {suite,-40} {count}");
        }

        WriteLine("[build] Tier C (live game through the launcher and 127.0.0.1:1066) is never run by this verb; see docs/testing.md.");
    }

    public Match? LastOutputMatch(string pattern)
    {
        MatchCollection matches = Regex.Matches(LastOutputText, pattern, RegexOptions.Multiline);
        if (matches.Count == 0)
        {
            return null;
        }

        return matches[matches.Count - 1];
    }

    public string GetReleaseVersion()
    {
        if (_releaseVersion.Length > 0)
        {
            return _releaseVersion;
        }

        string raw;
        string source;
        if (!string.IsNullOrEmpty(Options.Version))
        {
            raw = Options.Version.Trim();
            source = "--version";
        }
        else
        {
            string versionFile = PathOf("VERSION");
            if (!File.Exists(versionFile))
            {
                throw new BuildException(
                    $"version file '{versionFile}' is missing. Put one version line such as 0.1.0 in it, or pass --version <version>.");
            }

            string[] lines = File.ReadAllLines(versionFile).Where(line => line.Trim().Length > 0).ToArray();
            if (lines.Length != 1)
            {
                throw new BuildException($"version file '{versionFile}' must hold exactly one non-empty line; found {lines.Length}.");
            }

            raw = lines[0].Trim();
            source = "VERSION";
        }

        _releaseVersion = VersionRules.Validate(raw, source);
        return _releaseVersion;
    }

    public void InitializeToolchain()
    {
        string releaseVersion = GetReleaseVersion();
        if (!string.IsNullOrEmpty(Options.Version))
        {
            Environment.SetEnvironmentVariable("CK2SE_VERSION_OVERRIDE", releaseVersion);
        }
        else
        {
            Environment.SetEnvironmentVariable("CK2SE_VERSION_OVERRIDE", null);
        }

        string dotnetExe = ToolchainDiscovery.FindDotnetExe(Options.Dotnet);
        string dotnetVersion = ToolchainDiscovery.ResolveDotnetSdk(dotnetExe, RepoRoot);
        string dotnetDir = Path.GetDirectoryName(dotnetExe) ?? "";
        string path = Environment.GetEnvironmentVariable("PATH") ?? "";
        if (path.IndexOf(dotnetDir, StringComparison.OrdinalIgnoreCase) < 0)
        {
            Environment.SetEnvironmentVariable("PATH", dotnetDir + ";" + path);
        }

        Environment.SetEnvironmentVariable("DOTNET_ROOT", dotnetDir);
        string hostPackNativeDir = ToolchainDiscovery.FindHostPackNative(dotnetExe);

        string vsInstall = ToolchainDiscovery.FindVsInstall(Options.VsRoot);
        string cmakeExe = ToolchainDiscovery.FindCMakeExe(Options.CMake, vsInstall);
        string cmakeVersion = ToolchainDiscovery.TestCMakeVersion(cmakeExe);
        string ctestExe = ToolchainDiscovery.FindCTestExe(cmakeExe);

        string dotnetConfig = "Release";
        string managedDir = PathOf("build", "bin", Config, "ck2net", "managed");
        string surfaceDll = PathOf("ck2net", "Surface", "bin", dotnetConfig, "net10.0", "Ck2Net.Surface.dll");
        string toolsDll = PathOf("tools", "Ck2se", "Tools", "bin", dotnetConfig, "net10.0", "Ck2se.Tools.dll");
        string toolsTestsDll = PathOf("tools", "Ck2se", "ToolsTests", "bin", dotnetConfig, "net10.0", "Ck2se.ToolsTests.dll");
        string buildTestsDll = PathOf("tools", "Ck2se", "BuildTests", "bin", dotnetConfig, "net10.0", "Ck2se.BuildTests.dll");
        string publicationDll = PathOf("tools", "publication-gate", "bin", dotnetConfig, "net10.0", "PublicationGate.dll");
        string hearthlightTestsDll = PathOf("samples", "HearthlightTests", "bin", dotnetConfig, "net10.0", "HearthlightTests.dll");
        string optionsTestsDll = PathOf("ck2options", "tests", "bin", dotnetConfig, "net10.0", "Ck2OptionsTests.dll");

        _toolchain = new ToolchainInfo
        {
            DotnetExe = dotnetExe,
            DotnetVersion = dotnetVersion,
            HostPackNativeDir = hostPackNativeDir,
            VsInstall = vsInstall,
            CMakeExe = cmakeExe,
            CMakeVersion = cmakeVersion,
            CTestExe = ctestExe,
            ReleaseVersion = releaseVersion,
            Config = Config,
            DotnetConfig = dotnetConfig,
            ManagedDir = managedDir,
            SurfaceDll = surfaceDll,
            ToolsDll = toolsDll,
            ToolsTestsDll = toolsTestsDll,
            BuildTestsDll = buildTestsDll,
            PublicationDll = publicationDll,
            HearthlightTestsDll = hearthlightTestsDll,
            OptionsTestsDll = optionsTestsDll,
        };

        Environment.SetEnvironmentVariable("CK2SE_DIR", managedDir);

        WriteLine("[build] toolchain:");
        if (!string.IsNullOrEmpty(Options.ConfigPath))
        {
            string state = File.Exists(Options.ConfigPath) ? "loaded" : "not found; defaults only";
            WriteLine($"[build]   config          {Options.ConfigPath}  ({state})");
        }

        WriteLine($"[build]   dotnet          {dotnetExe}  (SDK {dotnetVersion}; global.json 10.0.100+, latestFeature)");
        WriteLine($"[build]   cmake           {cmakeExe}  ({cmakeVersion})");
        WriteLine($"[build]   ctest           {ctestExe}");
        WriteLine($"[build]   visual studio   {vsInstall}");
        WriteLine($"[build]   .NET host pack  {hostPackNativeDir}");
        string overridden = string.IsNullOrEmpty(Options.Version) ? "" : ", overridden by --version";
        WriteLine($"[build]   version         {releaseVersion}  (VERSION file{(overridden.Length > 0 ? overridden : "")})");
    }

    public int RunDirect(string filePath, IReadOnlyList<string> arguments, string? workingDirectory = null)
    {
        var startInfo = new ProcessStartInfo
        {
            FileName = filePath,
            UseShellExecute = false,
            WorkingDirectory = string.IsNullOrEmpty(workingDirectory) ? RepoRoot : workingDirectory,
        };
        foreach (string argument in arguments)
        {
            startInfo.ArgumentList.Add(argument);
        }

        using var process = new Process { StartInfo = startInfo };
        process.Start();
        process.WaitForExit();
        return process.ExitCode;
    }

    public int RunTee(string filePath, IReadOnlyList<string> arguments, string? workingDirectory, string logPath)
    {
        var startInfo = new ProcessStartInfo
        {
            FileName = filePath,
            UseShellExecute = false,
            RedirectStandardOutput = true,
            RedirectStandardError = true,
            WorkingDirectory = string.IsNullOrEmpty(workingDirectory) ? RepoRoot : workingDirectory,
            StandardOutputEncoding = Encoding.UTF8,
            StandardErrorEncoding = Encoding.UTF8,
        };
        foreach (string argument in arguments)
        {
            startInfo.ArgumentList.Add(argument);
        }

        object gate = new object();
        string? logDir = Path.GetDirectoryName(logPath);
        if (!string.IsNullOrEmpty(logDir))
        {
            Directory.CreateDirectory(logDir);
        }

        int code;
        using (var writer = new StreamWriter(logPath, false, new UTF8Encoding(false)))
        using (var process = new Process { StartInfo = startInfo })
        {
            process.OutputDataReceived += (_, e) =>
            {
                if (e.Data is null)
                {
                    return;
                }

                lock (gate)
                {
                    WriteLine(e.Data);
                    writer.WriteLine(e.Data);
                }
            };
            process.ErrorDataReceived += (_, e) =>
            {
                if (e.Data is null)
                {
                    return;
                }

                lock (gate)
                {
                    WriteLine(e.Data);
                    writer.WriteLine(e.Data);
                }
            };
            process.Start();
            process.BeginOutputReadLine();
            process.BeginErrorReadLine();
            process.WaitForExit();
            code = process.ExitCode;
        }

        return code;
    }
}
