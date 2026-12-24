using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;

namespace Ck2se.Build;

public static class PluginRules
{
    public const string ApiHeader = "ck2se_plugin_api.h";
    public const string HookHeader = "ck2se_hook.h";

    public static string DefaultId(string folderName)
    {
        return NewModRules.DefaultId(folderName);
    }

    public static string DefaultIdFromPath(string path)
    {
        return NewModRules.DefaultIdFromPath(path);
    }

    public static string DefaultNameFromPath(string path)
    {
        return NewModRules.DefaultNameFromPath(path);
    }

    public static void ValidateName(string name)
    {
        if (string.IsNullOrWhiteSpace(name))
        {
            throw new BuildException("the plugin name cannot be empty.");
        }

        foreach (char c in name)
        {
            if (char.IsControl(c) || c == '"' || c == '\\')
            {
                throw new BuildException(
                    $"plugin name '{name}' cannot contain control characters, double quotes or backslashes.");
            }
        }
    }

    public static string ProjectName(string name)
    {
        return NewModRules.ProjectName(name);
    }

    public static void ValidateId(string id)
    {
        if (!Regex.IsMatch(id, "^[a-z][a-z0-9_]*$"))
        {
            throw new BuildException(
                $"plugin id '{id}' must be lowercase letters, digits and underscore, starting with a letter: it names the mod folder and the build config file.");
        }
    }

    public static bool HasHeaders(string dir)
    {
        return !string.IsNullOrWhiteSpace(dir) &&
               File.Exists(Path.Combine(dir, ApiHeader)) &&
               File.Exists(Path.Combine(dir, HookHeader));
    }

    public static string[] ExpectedDeployedFiles(string modsRoot, string id, string name)
    {
        return new[]
        {
            Path.Combine(modsRoot, id + ".mod"),
            Path.Combine(modsRoot, id, "descriptor.mod"),
            Path.Combine(modsRoot, id, "ck2se", "plugins", name + ".dll"),
        };
    }

    public static string[] PluginExports()
    {
        return new[] { "Ck2sePlugin_Version", "Ck2sePlugin_Load" };
    }

    public static string FindDumpbin(string vsRoot)
    {
        string msvc = Path.Combine(vsRoot, "VC", "Tools", "MSVC");
        if (Directory.Exists(msvc))
        {
            foreach (string version in Directory.GetDirectories(msvc).OrderByDescending(path => Path.GetFileName(path), StringComparer.Ordinal))
            {
                string candidate = Path.Combine(version, "bin", "Hostx64", "x64", "dumpbin.exe");
                if (File.Exists(candidate))
                {
                    return candidate;
                }
            }
        }

        throw new BuildException(
            $"dumpbin.exe was not found under '{msvc}'; the Visual Studio 2022 MSVC x64 C++ toolset is required to check plugin exports.");
    }

    public static void AssertPluginExports(string dumpbinOutput, string label)
    {
        foreach (string symbol in PluginExports())
        {
            bool found = Regex.IsMatch(
                dumpbinOutput,
                @"(?m)^\s*\d+\s+[0-9A-Fa-f]+\s+[0-9A-Fa-f]+\s+" + Regex.Escape(symbol) + @"\s*$");
            if (!found)
            {
                throw new BuildException(
                    $"plugin exports check: '{label}' does not export {symbol}; expected {string.Join(" and ", PluginExports())}.");
            }
        }
    }

    // Copies the template into outDir, replacing the Foo project token, the modid id
    // token and the ModName display-name token in file names and contents.
    public static void RenderTemplate(string templateDir, string outDir, string projectName, string id,
        string displayName)
    {
        if (!Directory.Exists(templateDir))
        {
            throw new BuildException($"template not found at '{templateDir}'.");
        }

        var tokenRegex = new Regex("Foo|modid|ModName", RegexOptions.CultureInvariant);
        string Replace(string text) => tokenRegex.Replace(text, match => match.Value switch
        {
            "Foo" => projectName,
            "modid" => id,
            _ => displayName,
        });

        try
        {
            Directory.CreateDirectory(outDir);
            foreach (string file in Directory.EnumerateFiles(templateDir, "*", SearchOption.AllDirectories))
            {
                string relative = Path.GetRelativePath(templateDir, file);
                if (Regex.IsMatch(relative, @"^(bin|obj)\\", RegexOptions.IgnoreCase) ||
                    Regex.IsMatch(relative, @"^\.template\.config\\", RegexOptions.IgnoreCase))
                {
                    continue;
                }

                string targetRelative = Replace(relative);
                string target = Path.Combine(outDir, targetRelative);
                string? parent = Path.GetPathRoot(target) == target ? null : Path.GetDirectoryName(target);
                if (!string.IsNullOrEmpty(parent))
                {
                    Directory.CreateDirectory(parent);
                }

                string content = File.ReadAllText(file, Encoding.UTF8);
                File.WriteAllText(target, Replace(content), new UTF8Encoding(false));
            }
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
        {
            throw new BuildException($"cannot write the plugin project under '{outDir}': {ex.Message}.");
        }
    }
}
