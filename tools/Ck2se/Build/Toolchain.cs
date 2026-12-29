using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Text.RegularExpressions;

namespace Ck2se.Build;

public sealed class ToolchainInfo
{
    public string DotnetExe { get; init; } = "";
    public string DotnetVersion { get; init; } = "";
    public string HostPackNativeDir { get; init; } = "";
    public string VsInstall { get; init; } = "";
    public string CMakeExe { get; init; } = "";
    public string CMakeVersion { get; init; } = "";
    public string CTestExe { get; init; } = "";
    public string ReleaseVersion { get; init; } = "";
    public string Config { get; init; } = "Release";
    public string DotnetConfig { get; init; } = "Release";
    public string ManagedDir { get; init; } = "";
    public string SurfaceDll { get; init; } = "";
    public string ToolsDll { get; init; } = "";
    public string ToolsTestsDll { get; init; } = "";
    public string BuildTestsDll { get; init; } = "";
    public string PublicationDll { get; init; } = "";
    public string HearthlightTestsDll { get; init; } = "";
    public string OptionsTestsDll { get; init; } = "";
}

public static class ToolchainDiscovery
{
    public static string? FindOnPath(params string[] names)
    {
        string path = Environment.GetEnvironmentVariable("PATH") ?? "";
        foreach (string rawDir in path.Split(Path.PathSeparator))
        {
            string dir = rawDir.Trim().Trim('"');
            if (dir.Length == 0)
            {
                continue;
            }

            foreach (string name in names)
            {
                string candidate = Path.Combine(dir, name);
                if (File.Exists(candidate))
                {
                    return Path.GetFullPath(candidate);
                }
            }
        }

        return null;
    }

    public static string FindDotnetExe(string overridePath)
    {
        if (!string.IsNullOrEmpty(overridePath))
        {
            if (!File.Exists(overridePath))
            {
                throw new BuildException(
                    $"dotnet not found at '{overridePath}' (--dotnet). Pass the path to dotnet.exe from a .NET 10 SDK " +
                    "install.");
            }

            return Path.GetFullPath(overridePath);
        }

        string? onPath = FindOnPath("dotnet.exe", "dotnet.cmd", "dotnet.bat");
        if (onPath is not null)
        {
            return onPath;
        }

        string dotnetRoot = Environment.GetEnvironmentVariable("DOTNET_ROOT") ?? "";
        if (dotnetRoot.Length > 0)
        {
            string candidate = Path.Combine(dotnetRoot, "dotnet.exe");
            if (File.Exists(candidate))
            {
                return candidate;
            }
        }

        string programFiles = Environment.GetEnvironmentVariable("ProgramFiles") ?? "";
        if (programFiles.Length > 0)
        {
            string candidate = Path.Combine(programFiles, "dotnet", "dotnet.exe");
            if (File.Exists(candidate))
            {
                return candidate;
            }
        }

        throw new BuildException(
            "The .NET SDK was not found: 'dotnet' is not on PATH and there is no dotnet.exe under " +
            "%DOTNET_ROOT% or %ProgramFiles%\\dotnet. Install the .NET 10 SDK " +
            "(https://dotnet.microsoft.com/download/dotnet/10.0) or pass --dotnet <path to dotnet.exe>.");
    }

    public static string ResolveDotnetSdk(string dotnetExe, string repoRoot)
    {
        (int code, string raw) = RunCaptureMerged(dotnetExe, new[] { "--version" }, repoRoot);
        string version = raw.Trim();
        if (code != 0 || version.Length == 0)
        {
            throw new BuildException(
                $"dotnet --version failed in '{repoRoot}' with exit code {code}. global.json requires the .NET 10 SDK " +
                "(10.0.100 or newer in the 10.0 feature band). Install the .NET 10 SDK " +
                "(https://dotnet.microsoft.com/download/dotnet/10.0) or pass --dotnet <path to dotnet.exe>. " +
                $"dotnet said: {version}");
        }

        if (!Regex.IsMatch(version, @"^10\.0\."))
        {
            throw new BuildException(
                $"dotnet resolved SDK '{version}', but global.json pins the .NET 10 SDK to 10.0.100 " +
                "(10.0 feature band, rollForward latestFeature). Install a .NET 10.0 SDK or update global.json.");
        }

        return version;
    }

    public static string FindHostPackNative(string dotnetExe)
    {
        string root = Path.GetDirectoryName(dotnetExe) ?? "";
        string pack = Path.Combine(root, "packs", "Microsoft.NETCore.App.Host.win-x64");
        if (!Directory.Exists(pack))
        {
            throw new BuildException(
                $"The .NET host pack (Microsoft.NETCore.App.Host.win-x64) was not found under '{pack}'. It ships " +
                "with the .NET SDK and supplies hostfxr.h, nethost.h, nethost.lib and nethost.dll for " +
                "ck2net.dll and the native test hosts. Install the .NET 10 SDK " +
                "(https://dotnet.microsoft.com/download/dotnet/10.0) or pass --dotnet <path to dotnet.exe " +
                "from that install>.");
        }

        string[] required = { "hostfxr.h", "nethost.h", "nethost.lib", "nethost.dll" };
        var found = new List<(Version Version, string Native)>();
        string[] directories;
        try
        {
            directories = Directory.GetDirectories(pack);
        }
        catch (IOException)
        {
            directories = Array.Empty<string>();
        }
        catch (UnauthorizedAccessException)
        {
            directories = Array.Empty<string>();
        }

        foreach (string dir in directories)
        {
            string native = Path.Combine(dir, "runtimes", "win-x64", "native");
            bool complete = required.All(name => File.Exists(Path.Combine(native, name)));
            if (!complete)
            {
                continue;
            }

            Match match = Regex.Match(Path.GetFileName(dir), @"^(\d+\.\d+\.\d+)");
            if (!match.Success)
            {
                continue;
            }

            if (!Version.TryParse(match.Groups[1].Value, out Version? version))
            {
                continue;
            }

            found.Add((version, native));
        }

        if (found.Count == 0)
        {
            throw new BuildException(
                $"No usable .NET host pack payload under '{pack}': need hostfxr.h, nethost.h, nethost.lib and " +
                "nethost.dll under a version's runtimes\\win-x64\\native. Install a complete .NET 10 SDK " +
                "(https://dotnet.microsoft.com/download/dotnet/10.0) or pass --dotnet <path to a dotnet.exe " +
                "whose host pack is complete.");
        }

        return found.OrderByDescending(entry => entry.Version).First().Native;
    }

    public static string FindVsInstall(string overridePath)
    {
        if (!string.IsNullOrEmpty(overridePath))
        {
            string msvc = Path.Combine(overridePath, "VC", "Tools", "MSVC");
            if (!Directory.Exists(msvc))
            {
                throw new BuildException(
                    $"Visual Studio install at '{overridePath}' (--vs-root) has no MSVC C++ toolset (VC\\Tools\\MSVC). Pass " +
                    "the installation directory of Visual Studio 2022 with the 'Desktop development with C++' " +
                    "workload.");
            }

            return Path.GetFullPath(overridePath);
        }

        string programFilesX86 = Environment.GetEnvironmentVariable("ProgramFiles(x86)") ?? "";
        string vswhere = Path.Combine(programFilesX86, "Microsoft Visual Studio", "Installer", "vswhere.exe");
        if (!File.Exists(vswhere))
        {
            throw new BuildException(
                $"Visual Studio 2022 was not found: '{vswhere}' is missing. Install Visual Studio 2022 with the " +
                "'Desktop development with C++' workload (MSVC v143 x64 toolset and the CMake component) or " +
                "pass --vs-root <install dir>.");
        }

        (int _, string output) = RunCaptureStdout(
            vswhere,
            new[]
            {
                "-latest", "-products", "*",
                "-requires", "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
                "-property", "installationPath",
            });
        string? install = output
            .Split(new[] { "\r\n", "\n" }, StringSplitOptions.None)
            .Select(line => line.Trim())
            .FirstOrDefault(line => line.Length > 0);
        if (install is null)
        {
            throw new BuildException(
                "No Visual Studio install with the MSVC x64 C++ toolset was found by vswhere. Install Visual " +
                "Studio 2022 with the 'Desktop development with C++' workload or pass --vs-root <install dir>.");
        }

        return install;
    }

    public static string FindCMakeExe(string overridePath, string vsInstall)
    {
        if (!string.IsNullOrEmpty(overridePath))
        {
            if (!File.Exists(overridePath))
            {
                throw new BuildException($"cmake not found at '{overridePath}' (--cmake). Pass the path to cmake.exe.");
            }

            return Path.GetFullPath(overridePath);
        }

        string? onPath = FindOnPath("cmake.exe", "cmake.cmd", "cmake.bat");
        if (onPath is not null)
        {
            return onPath;
        }

        string candidate = Path.Combine(vsInstall, "Common7", "IDE", "CommonExtensions", "Microsoft", "CMake", "CMake", "bin", "cmake.exe");
        if (File.Exists(candidate))
        {
            return candidate;
        }

        throw new BuildException(
            $"cmake was not found on PATH or in the Visual Studio install '{vsInstall}'. Install the 'C++ CMake tools " +
            "for Windows' component in Visual Studio, put cmake on PATH, or pass --cmake <cmake.exe>.");
    }

    public static string TestCMakeVersion(string cmakeExe)
    {
        (int code, string raw) = RunCaptureMerged(cmakeExe, new[] { "--version" });
        if (code != 0)
        {
            throw new BuildException($"cmake --version failed for '{cmakeExe}'.");
        }

        Match match = Regex.Match(raw, @"cmake version\s+(\d+)\.(\d+)");
        if (!match.Success)
        {
            return "unknown";
        }

        int major = int.Parse(match.Groups[1].Value);
        int minor = int.Parse(match.Groups[2].Value);
        if (major < 3 || (major == 3 && minor < 21))
        {
            throw new BuildException(
                $"CMake 3.21 or newer is required (CMakePresets.json uses preset version 3); '{cmakeExe}' is {major}.{minor}. " +
                "Update CMake or pass --cmake <cmake.exe>.");
        }

        return $"{major}.{minor}";
    }

    public static string FindCTestExe(string cmakeExe)
    {
        string sibling = Path.Combine(Path.GetDirectoryName(cmakeExe) ?? "", "ctest.exe");
        if (File.Exists(sibling))
        {
            return sibling;
        }

        string? onPath = FindOnPath("ctest.exe", "ctest.cmd", "ctest.bat");
        if (onPath is not null)
        {
            return onPath;
        }

        throw new BuildException(
            $"ctest was not found beside cmake ('{sibling}') or on PATH. Install the Visual Studio CMake component " +
            "or pass --cmake <cmake.exe>.");
    }

    public static string FindGitExe()
    {
        string? onPath = FindOnPath("git.exe", "git.cmd", "git.bat", "git");
        if (onPath is null)
        {
            throw new BuildException(
                "git was not found on PATH; the publication gate reads tracked files with 'git ls-files'. " +
                "Install Git for Windows and put git on PATH, or run the build verb without the tests.");
        }

        return onPath;
    }

    public static (int ExitCode, string Output) RunCaptureMerged(string file, IReadOnlyList<string> arguments, string? workingDirectory = null)
    {
        var startInfo = new ProcessStartInfo
        {
            FileName = file,
            UseShellExecute = false,
            RedirectStandardOutput = true,
            RedirectStandardError = true,
            CreateNoWindow = true,
        };
        if (!string.IsNullOrEmpty(workingDirectory))
        {
            startInfo.WorkingDirectory = workingDirectory;
        }

        foreach (string argument in arguments)
        {
            startInfo.ArgumentList.Add(argument);
        }

        using var process = new Process { StartInfo = startInfo };
        process.Start();
        var errorTask = process.StandardError.ReadToEndAsync();
        string stdout = process.StandardOutput.ReadToEnd();
        process.WaitForExit();
        string stderr = errorTask.GetAwaiter().GetResult();
        return (process.ExitCode, stdout + stderr);
    }

    public static (int ExitCode, string Output) RunCaptureStdout(string file, IReadOnlyList<string> arguments)
    {
        var startInfo = new ProcessStartInfo
        {
            FileName = file,
            UseShellExecute = false,
            RedirectStandardOutput = true,
            RedirectStandardError = true,
            CreateNoWindow = true,
        };
        foreach (string argument in arguments)
        {
            startInfo.ArgumentList.Add(argument);
        }

        using var process = new Process { StartInfo = startInfo };
        process.Start();
        var errorTask = process.StandardError.ReadToEndAsync();
        string stdout = process.StandardOutput.ReadToEnd();
        process.WaitForExit();
        _ = errorTask.GetAwaiter().GetResult();
        return (process.ExitCode, stdout);
    }
}
