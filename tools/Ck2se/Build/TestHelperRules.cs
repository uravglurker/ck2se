using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;

namespace Ck2se.Build;

public static class NewModRules
{
    public static string FolderName(string path)
    {
        string full = Path.GetFullPath(path);
        return Path.GetFileName(Path.TrimEndingDirectorySeparator(full));
    }

    public static string DefaultId(string folderName)
    {
        var builder = new StringBuilder();
        foreach (char c in folderName.Trim().ToLowerInvariant())
        {
            bool asciiAlnum = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
            if (asciiAlnum)
            {
                builder.Append(c);
            }
            else if (builder.Length > 0 && builder[builder.Length - 1] != '_')
            {
                builder.Append('_');
            }
        }

        string id = builder.ToString().Trim('_');
        if (id.Length == 0)
        {
            return "mod";
        }

        return id[0] >= 'a' && id[0] <= 'z' ? id : "mod_" + id;
    }

    public static string DefaultIdFromPath(string path)
    {
        return DefaultId(FolderName(path));
    }

    public static string DefaultNameFromPath(string path)
    {
        return FolderName(path);
    }

    public static void ValidateName(string name)
    {
        if (string.IsNullOrWhiteSpace(name))
        {
            throw new BuildException("the mod name cannot be empty.");
        }

        foreach (char c in name)
        {
            if (char.IsControl(c) || c == '"' || c == '\\')
            {
                throw new BuildException(
                    $"mod name '{name}' cannot contain control characters, double quotes or backslashes.");
            }
        }
    }

    // File and C# identifier stem derived from any display name: My Test Mod -> MyTestMod.
    public static string ProjectName(string name)
    {
        var builder = new StringBuilder();
        bool freshWord = true;
        foreach (char c in name)
        {
            bool asciiAlnum = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
            if (!asciiAlnum)
            {
                freshWord = true;
                continue;
            }

            builder.Append(freshWord ? char.ToUpperInvariant(c) : c);
            freshWord = false;
        }

        if (builder.Length == 0)
        {
            return "Mod";
        }

        if (builder[0] >= '0' && builder[0] <= '9')
        {
            builder.Insert(0, 'M');
        }

        return builder.ToString();
    }

    public static void ValidateId(string id)
    {
        if (!Regex.IsMatch(id, "^[a-z][a-z0-9_]*$"))
        {
            throw new BuildException(
                $"mod id '{id}' must be lowercase letters, digits and underscore, starting with a letter: it names the mod folder and prefixes every script key.");
        }
    }

    public static string ResolvePath(string raw)
    {
        return Path.GetFullPath(ConfigPaths.Expand(raw));
    }

    public static string ResolveModsRoot(string configuredOrFlag, string documentsDirectory)
    {
        if (!string.IsNullOrWhiteSpace(configuredOrFlag))
        {
            return ResolvePath(configuredOrFlag);
        }

        if (!string.IsNullOrWhiteSpace(documentsDirectory))
        {
            return Path.Combine(documentsDirectory, "Paradox Interactive", "Crusader Kings II", "mod");
        }

        return "";
    }

    public static bool HasOutputConflict(string outDir, bool force)
    {
        if (force || !Directory.Exists(outDir))
        {
            return false;
        }

        return Directory.EnumerateFileSystemEntries(outDir).Any();
    }

    // --force starts the target folder clean: stale files from an earlier scaffold
    // would otherwise stay next to (and compile with) the new project. Keeps .git.
    public static void ClearOutputDirectory(string outDir)
    {
        if (!Directory.Exists(outDir))
        {
            return;
        }

        foreach (string entry in Directory.EnumerateFileSystemEntries(outDir))
        {
            if (string.Equals(Path.GetFileName(entry), ".git", StringComparison.OrdinalIgnoreCase))
            {
                continue;
            }

            if (Directory.Exists(entry))
            {
                Directory.Delete(entry, true);
            }
            else
            {
                File.Delete(entry);
            }
        }
    }

    public static string[] DotnetNewArgs(string projectId, string codeName, string displayName, string id,
        string outDir, bool force)
    {
        var args = new List<string>
        {
            "new", "ck2net", "-n", projectId, "--id", id, "--displayName", displayName,
            "--codeName", codeName, "-o", outDir,
        };
        if (force)
        {
            args.Add("--force");
        }

        return args.ToArray();
    }

    public static string[] DotnetBuildArgs(string project, string apiDir, string modsRoot, bool deploy)
    {
        var args = new List<string>
        {
            "build", project, "-c", "Release", "--nologo", $"-p:Ck2NetApiDir={apiDir}",
        };
        if (!string.IsNullOrEmpty(modsRoot))
        {
            args.Add($"-p:ModsRoot={modsRoot}");
        }

        if (deploy)
        {
            args.Add("-p:DeployMod=true");
        }

        return args.ToArray();
    }

    public static string[] ExpectedDeployedFiles(string modsRoot, string id, string name)
    {
        return new[]
        {
            Path.Combine(modsRoot, id + ".mod"),
            Path.Combine(modsRoot, id, "descriptor.mod"),
            Path.Combine(modsRoot, id, "localisation", name + ".csv"),
            Path.Combine(modsRoot, id, "ck2se", "net", name + ".dll"),
            Path.Combine(modsRoot, id, "ck2se", "net", name + ".deps.json"),
            Path.Combine(modsRoot, id, "ck2se", "net", "mod.json"),
        };
    }
}

public static class TamperAlRules
{
    public const int MinimumHeaderLength = 102;

    public static byte[] Tamper(byte[] source, string mode)
    {
        if (source.Length < MinimumHeaderLength)
        {
            throw new BuildException("source is shorter than the 102-byte header");
        }

        if (mode == "remove")
        {
            throw new BuildException("tamper mode 'remove' deletes the destination; it does not patch bytes.");
        }

        byte[] bytes = (byte[])source.Clone();
        switch (mode)
        {
            case "badsha":
                bytes[42] = (byte)(bytes[42] ^ 0xFF);
                break;
            case "badmagic":
                bytes[0] = (byte)'X';
                break;
            case "badsize":
                bytes[74] = (byte)(bytes[74] ^ 0x01);
                break;
            default:
                throw new BuildException($"unknown tamper mode '{mode}'.");
        }

        return bytes;
    }
}

public static class TierCRules
{
    public const long DefaultTableRva = 0x1768810;
    public const long DefaultFlagRva = 0x17676A9;

    public static long ParseRva(string raw, long fallback, string optionName)
    {
        if (string.IsNullOrWhiteSpace(raw))
        {
            return fallback;
        }

        string text = raw.Trim();
        long value;
        bool ok;
        if (text.StartsWith("0x", StringComparison.OrdinalIgnoreCase))
        {
            ok = long.TryParse(text.Substring(2), NumberStyles.HexNumber, CultureInfo.InvariantCulture, out value);
        }
        else
        {
            ok = long.TryParse(text, NumberStyles.Integer, CultureInfo.InvariantCulture, out value);
        }

        if (!ok || value < 0)
        {
            throw new UsageException($"{optionName} needs a non-negative address (decimal or 0x hex); got '{raw}'.");
        }

        return value;
    }
}

public static class LauncherProcessRules
{
    public const string FirstArg = "-mod=mod/GoodMod.mod";
    public const string SecondArg = "-mod \"mod/Dup A.mod\"";

    public static void AssertPassthrough(string output, string fakeGame)
    {
        if (!output.Contains(fakeGame, StringComparison.Ordinal))
        {
            throw new BuildException($"launcher lost the game path:\n{output}");
        }

        if (!output.Contains(FirstArg, StringComparison.Ordinal))
        {
            throw new BuildException($"launcher did not forward '{FirstArg}':\n{output}");
        }

        if (!output.Contains(SecondArg, StringComparison.Ordinal))
        {
            throw new BuildException($"launcher did not quote '{SecondArg}':\n{output}");
        }

        if (output.IndexOf(FirstArg, StringComparison.Ordinal) > output.IndexOf(SecondArg, StringComparison.Ordinal))
        {
            throw new BuildException($"launcher reordered the game arguments:\n{output}");
        }
    }

    public static void AssertRefusal(string output, int exitCode, int pid)
    {
        if (exitCode != 14)
        {
            throw new BuildException($"a second launch was not refused (exit {exitCode}):\n{output}");
        }

        if (!output.Contains("already running", StringComparison.Ordinal))
        {
            throw new BuildException($"the refusal did not say what is already running:\n{output}");
        }

        if (!output.Contains("tasklist /FI", StringComparison.Ordinal))
        {
            throw new BuildException($"the refusal did not say how to find the running process:\n{output}");
        }

        if (!output.Contains($"pid {pid}", StringComparison.Ordinal))
        {
            throw new BuildException($"the refusal did not name pid {pid}:\n{output}");
        }
    }
}
