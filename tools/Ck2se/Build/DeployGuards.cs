using System;
using System.Collections.Generic;
using System.IO;

namespace Ck2se.Build;

public sealed record DeployItem(string Source, string Destination);

// Refuses any target that is or lies inside a CK2 game installation, or that is
// the CK2 user directory holding settings.txt. The game installation is found
// by walking the target's ancestors for CK2game.exe, so no game path is assumed.
public static class DeployGuard
{
    public static string ResolveDeployPath(string path)
    {
        string expanded = path;
        if (expanded == "~" ||
            expanded.StartsWith("~\\", StringComparison.Ordinal) ||
            expanded.StartsWith("~/", StringComparison.Ordinal))
        {
            string profile = Environment.GetFolderPath(Environment.SpecialFolder.UserProfile);
            expanded = Path.Combine(profile, expanded.Substring(expanded.Length > 1 ? 2 : 1));
        }

        return Path.GetFullPath(expanded);
    }

    public static bool IsPathInside(string child, string parent)
    {
        string c = ResolveDeployPath(child).TrimEnd('\\', '/');
        string p = ResolveDeployPath(parent).TrimEnd('\\', '/');
        if (c.Length == 0 || p.Length == 0)
        {
            return false;
        }

        if (string.Equals(c, p, StringComparison.OrdinalIgnoreCase))
        {
            return true;
        }

        return c.StartsWith(p + "\\", StringComparison.OrdinalIgnoreCase);
    }

    public static string GetDocumentsDirectory()
    {
        string documents = Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments);
        if (string.IsNullOrEmpty(documents))
        {
            throw new BuildException("the Documents folder could not be resolved; pass --install-dir explicitly.");
        }

        return documents;
    }

    public static string AssertSafeDeployTarget(string targetDir, string label, string? gameExeDir)
    {
        string full = ResolveDeployPath(targetDir);
        string leaf = Path.GetFileName(full.TrimEnd('\\', '/'));
        if (string.Equals(leaf, "settings.txt", StringComparison.OrdinalIgnoreCase))
        {
            throw new BuildException($"deploy refused: {label} '{full}' names settings.txt; the CK2 configuration file is never written.");
        }

        if (File.Exists(full))
        {
            throw new BuildException($"deploy refused: {label} '{full}' is an existing file, not a folder.");
        }

        string dir = full;
        while (!string.IsNullOrEmpty(dir))
        {
            if (File.Exists(Path.Combine(dir, "CK2game.exe")))
            {
                throw new BuildException(
                    $"deploy refused: {label} '{full}' is inside the CK2 game installation '{dir}'. The game install is " +
                    "read-only; pass a folder outside it (the default is the CK2 user directory in Documents).");
            }

            string? parent = Path.GetDirectoryName(dir);
            if (string.IsNullOrEmpty(parent) || parent == dir)
            {
                break;
            }

            dir = parent;
        }

        if (!string.IsNullOrEmpty(gameExeDir) && IsPathInside(full, gameExeDir))
        {
            throw new BuildException(
                $"deploy refused: {label} '{full}' is inside the CK2 game installation '{gameExeDir}' (--game). The game " +
                "install is read-only; pass a folder outside it.");
        }

        if (File.Exists(Path.Combine(full, "settings.txt")))
        {
            throw new BuildException(
                $"deploy refused: {label} '{full}' holds the CK2 settings.txt (the CK2 user directory). Pass a different " +
                "--install-dir, or leave the default.");
        }

        return full;
    }

    public static List<DeployItem> GetDeployItems(IReadOnlyList<DistEntry> layout, string distDir, string installRoot)
    {
        var items = new List<DeployItem>();
        foreach (DistEntry entry in layout)
        {
            string rel = entry.Path.Replace('/', '\\');
            string source = Path.Combine(distDir, rel);
            string destination = Path.Combine(installRoot, rel);
            if (!File.Exists(source))
            {
                throw new BuildException($"deploy: staged file '{source}' is missing. Run 'ck2se build' first.");
            }

            if (string.Equals(Path.GetFileName(destination), "settings.txt", StringComparison.OrdinalIgnoreCase))
            {
                throw new BuildException(
                    $"deploy refused: the layout would write settings.txt at '{destination}'; the CK2 configuration file is " +
                    "never written.");
            }

            items.Add(new DeployItem(source, destination));
        }

        return items;
    }
}
