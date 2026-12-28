using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Security.Cryptography;
using System.Text;

namespace Ck2se.Build;

public sealed partial class BuildContext
{
    private string ComputeTreeFingerprint(
        IEnumerable<string> relativeDirs,
        IEnumerable<string>? extensions,
        IEnumerable<string> relativeFiles,
        string extraText = "")
    {
        var files = new List<string>();
        var seen = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        string[] filters = extensions?.Select(ext => ext.ToLowerInvariant()).ToArray() ?? Array.Empty<string>();

        void AddFile(string fullPath, string relativePath)
        {
            if (!seen.Add(relativePath))
            {
                return;
            }

            files.Add(relativePath);
        }

        foreach (string relativeDir in relativeDirs)
        {
            string fullDir = PathOf(relativeDir.Split('\\', '/'));
            if (!Directory.Exists(fullDir))
            {
                continue;
            }

            foreach (string file in Directory.EnumerateFiles(fullDir, "*", SearchOption.AllDirectories))
            {
                string relative = Path.GetRelativePath(RepoRoot, file).Replace('\\', '/');
                string[] segments = relative.Split('/');
                bool skipped = segments.Any(segment =>
                    segment.Equals("bin", StringComparison.OrdinalIgnoreCase) ||
                    segment.Equals("obj", StringComparison.OrdinalIgnoreCase) ||
                    segment.Equals(".git", StringComparison.OrdinalIgnoreCase));
                if (skipped)
                {
                    continue;
                }

                if (filters.Length > 0 &&
                    !filters.Contains(Path.GetExtension(file).ToLowerInvariant()))
                {
                    continue;
                }

                AddFile(file, relative);
            }
        }

        foreach (string relativeFile in relativeFiles)
        {
            string fullPath = PathOf(relativeFile.Split('\\', '/'));
            if (File.Exists(fullPath))
            {
                AddFile(fullPath, Path.GetRelativePath(RepoRoot, fullPath).Replace('\\', '/'));
            }
        }

        files.Sort(StringComparer.Ordinal);
        var text = new StringBuilder();
        text.Append("v1\n");
        text.Append(extraText).Append('\n');
        foreach (string relative in files)
        {
            FileInfo info = new(PathOf(relative.Split('/')));
            text.Append(relative).Append('|')
                .Append(info.Length.ToString(CultureInfo.InvariantCulture)).Append('|')
                .Append(info.LastWriteTimeUtc.Ticks.ToString(CultureInfo.InvariantCulture)).Append('\n');
        }

        byte[] hash = SHA256.HashData(Encoding.UTF8.GetBytes(text.ToString()));
        return Convert.ToHexString(hash).ToLowerInvariant();
    }

    private string InfoFingerprint(params string[] paths)
    {
        var text = new StringBuilder();
        foreach (string path in paths)
        {
            FileInfo info = new(path);
            text.Append(path).Append('|');
            if (info.Exists)
            {
                text.Append(info.Length.ToString(CultureInfo.InvariantCulture)).Append('|')
                    .Append(info.LastWriteTimeUtc.Ticks.ToString(CultureInfo.InvariantCulture));
            }
            else
            {
                text.Append("missing");
            }

            text.Append('\n');
        }

        byte[] hash = SHA256.HashData(Encoding.UTF8.GetBytes(text.ToString()));
        return Convert.ToHexString(hash).ToLowerInvariant();
    }

    private bool TryUseStamp(string name, string fingerprint, params string[] requiredOutputs)
    {
        if (DryRun)
        {
            return false;
        }

        foreach (string output in requiredOutputs)
        {
            if (!File.Exists(output))
            {
                return false;
            }
        }

        string stampPath = PathOf("build", name + ".stamp");
        if (!File.Exists(stampPath))
        {
            return false;
        }

        try
        {
            return string.Equals(File.ReadAllText(stampPath).Trim(), fingerprint, StringComparison.Ordinal);
        }
        catch (IOException)
        {
            return false;
        }
        catch (UnauthorizedAccessException)
        {
            return false;
        }
    }

    private bool TryUseAnyStamp(IEnumerable<string> names, string fingerprint, params string[] requiredOutputs)
    {
        foreach (string name in names)
        {
            if (TryUseStamp(name, fingerprint, requiredOutputs))
            {
                return true;
            }
        }

        return false;
    }

    private void SaveStamp(string name, string fingerprint)
    {
        if (DryRun)
        {
            return;
        }

        string buildDir = PathOf("build");
        Directory.CreateDirectory(buildDir);
        File.WriteAllText(PathOf("build", name + ".stamp"), fingerprint + "\n", Encoding.ASCII);
    }

    private string NativeFingerprint()
    {
        return ComputeTreeFingerprint(
            new[]
            {
                "ck2se", "ck2net", "ck2ui", "enginefixes", "ck2keybind",
                "ck2al/include", "ck2al/gen/test", "examples/wasd_pan",
            },
            new[] { ".cpp", ".c", ".h", ".hpp", ".inc", ".in", ".rc", ".def", ".txt", ".cmake" },
            new[] { "CMakeLists.txt", "CMakePresets.json", "VERSION", "Directory.Build.props" },
            "dotnet=" + Toolchain.DotnetVersion +
            ";nethost=" + Toolchain.HostPackNativeDir +
            ";cmake=" + Toolchain.CMakeVersion +
            ";config=" + Config);
    }

    private string[] NativeOutputs()
    {
        string bin = PathOf("build", "bin", Config);
        string tests = Path.Combine(bin, "tests");
        string plugins = Path.Combine(bin, "plugins");
        string managed = Path.Combine(bin, "ck2net", "managed");
        var outputs = new List<string>
        {
            Path.Combine(bin, "CK2SE.exe"),
            Path.Combine(bin, "ck2se.dll"),
            Path.Combine(plugins, "ck2net.dll"),
            Path.Combine(plugins, "ck2ui.dll"),
            Path.Combine(plugins, "enginefixes.dll"),
            Path.Combine(plugins, "ck2keybind.dll"),
            Path.Combine(bin, "ck2net", "test-host.exe"),
            Path.Combine(bin, "ck2net", "nethost.dll"),
            Path.Combine(managed, "ck2net_standin.dll"),
            Path.Combine(managed, "ck2ui_standin.dll"),
            Path.Combine(managed, "ck2ui_standin_nogetapi.dll"),
            Path.Combine(managed, "ck2keybind_standin.dll"),
            Path.Combine(managed, "ck2keybind_standin_nogetapi.dll"),
            Path.Combine(tests, "SDL2.dll"),
        };
        foreach (string name in new[]
        {
            "config_test.exe", "wasd_pan_test.exe", "headers_test.exe", "hook_test.exe",
            "hook_bench.exe", "save_hook_test.exe", "init_signal_test.exe",
            "launcher_guard_test.exe", "launcher_discovery_test.exe",
            "log_presentation_test.exe", "user_directory_test.exe", "init_instance_test.exe",
            "ck2se-launcher-test.exe", "sleeper.exe", "plugin_abi_test.exe",
            "mod_plugins_test.exe", "registry_gate_test.exe", "ck2net_plugin_test.exe",
            "ck2al_resolve_test.exe", "enginefixes_core_test.exe",
            "enginefixes_plugin_test.exe", "ck2ui_plugin_test.exe",
            "ck2keybind_core_test.exe", "ck2keybind_plugin_test.exe",
        })
        {
            outputs.Add(Path.Combine(tests, name));
        }

        foreach (string relative in new[]
        {
            "abi/BrokenFunctionVersion.dll", "abi/ck2net.dll", "abi/ck2ui.dll",
            "abi/enginefixes.dll", "abi/ck2keybind.dll", "ck2net/ck2net.dll",
            "hookfail/broken-hookthenfail.dll", "modplugins/zmod_fixture.dll",
            "plugins/broken-badbuild.dll", "plugins/broken-crash.dll",
            "plugins/broken-loadfalse.dll", "plugins/broken-missingload.dll",
            "plugins/broken-missingversion.dll", "plugins/broken-newdataversion.dll",
            "plugins/broken-newextender.dll", "plugins/broken-nobuilds.dll",
            "plugins/broken-throw.dll", "plugins/zabi_fixture.dll",
            "plugins/zconfig.dll", "plugins/zhook.dll", "plugins/zshare-a.dll",
            "plugins/zshare-b.dll", "plugins/zshare-cfail.dll",
        })
        {
            outputs.Add(Path.Combine(tests, relative.Replace('/', Path.DirectorySeparatorChar)));
        }

        return outputs.ToArray();
    }

    private void PrintCapturedTool(string label, int code, string output, string hint = "")
    {
        WriteLine($"[build] {label}");
        if (output.Length > 0)
        {
            string text = output.Replace("\r\n", "\n", StringComparison.Ordinal);
            string[] lines = text.Split('\n');
            int count = lines.Length;
            if (count > 0 && lines[count - 1].Length == 0)
            {
                count -= 1;
            }

            for (int i = 0; i < count; i++)
            {
                WriteLine(lines[i]);
            }
        }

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
}
