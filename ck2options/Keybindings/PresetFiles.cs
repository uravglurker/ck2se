using System;
using System.Collections.Generic;
using System.IO;

namespace CK2Options.Keybindings
{
    /// <summary>Locates and reads preset and labels files from the mod folder and the CK2 user directory.</summary>
    public static class PresetFiles
    {
        private const string LabelsFileName = "labels.json";

        /// <summary>Deployed layout: &lt;mod&gt;\ck2se\net\&lt;assembly&gt; beside &lt;mod&gt;\presets; fixtures may keep presets beside the assembly.</summary>
        public static IReadOnlyList<string> ModPresetDirectories(string? assemblyPath)
        {
            var directories = new List<string>();
            string baseDirectory = assemblyPath is null ? AppContext.BaseDirectory : Path.GetDirectoryName(assemblyPath) ?? string.Empty;
            if (baseDirectory.Length == 0)
                return directories;
            try
            {
                string modRoot = Path.GetFullPath(Path.Combine(baseDirectory, "..", ".."));
                directories.Add(Path.Combine(modRoot, "presets"));
            }
            catch (Exception)
            {
                // An unresolvable assembly path just means no mod preset directory.
            }
            directories.Add(Path.Combine(baseDirectory, "presets"));
            return directories;
        }

        /// <summary>User drop-ins: &lt;Documents&gt;\Paradox Interactive\Crusader Kings II\ck2options\presets.</summary>
        public static IReadOnlyList<string> UserPresetDirectories()
        {
            var directories = new List<string>();
            var seen = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            AddDocuments(Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments));
            string profile = Environment.GetFolderPath(Environment.SpecialFolder.UserProfile);
            if (profile.Length > 0)
                AddDocuments(Path.Combine(profile, "Documents"));
            return directories;

            void AddDocuments(string documents)
            {
                if (string.IsNullOrWhiteSpace(documents))
                    return;
                string full;
                try
                {
                    full = Path.GetFullPath(Path.Combine(documents, "Paradox Interactive", "Crusader Kings II", "ck2options", "presets"));
                }
                catch (Exception)
                {
                    return;
                }
                if (seen.Add(full))
                    directories.Add(full);
            }
        }

        public static IReadOnlyList<PresetDefinition> LoadPresets(
            IReadOnlyList<string> directories,
            IReadOnlySet<string>? knownActionIds,
            string? toggleChord,
            Action<string>? log)
        {
            var files = new List<(string FileName, string Json)>();
            foreach (string directory in directories)
            {
                if (string.IsNullOrWhiteSpace(directory) || !Directory.Exists(directory))
                    continue;
                string[] paths;
                try
                {
                    paths = Directory.GetFiles(directory, "*.json");
                }
                catch (Exception exception)
                {
                    log?.Invoke($"ck2options: preset directory '{directory}' unreadable: {exception.Message}");
                    continue;
                }
                Array.Sort(paths, StringComparer.OrdinalIgnoreCase);
                foreach (string path in paths)
                {
                    string fileName = Path.GetFileName(path);
                    if (string.Equals(fileName, LabelsFileName, StringComparison.OrdinalIgnoreCase))
                        continue;
                    try
                    {
                        files.Add((fileName, File.ReadAllText(path)));
                    }
                    catch (Exception exception)
                    {
                        log?.Invoke($"ck2options: preset file '{fileName}' unreadable: {exception.Message}");
                    }
                }
            }
            return PresetCatalog.Build(files, knownActionIds, toggleChord, log);
        }

        public static LabelOverlay LoadLabels(IReadOnlyList<string> directories, Action<string>? log)
        {
            LabelOverlay overlay = LabelOverlay.Empty;
            bool found = false;
            foreach (string directory in directories)
            {
                if (string.IsNullOrWhiteSpace(directory))
                    continue;
                string path = Path.Combine(directory, LabelsFileName);
                if (!File.Exists(path))
                    continue;
                found = true;
                string json;
                try
                {
                    json = File.ReadAllText(path);
                }
                catch (Exception exception)
                {
                    log?.Invoke($"ck2options: labels overlay '{path}' unreadable: {exception.Message}");
                    continue;
                }
                if (LabelOverlay.TryParse(json, out LabelOverlay parsed, out string error))
                    overlay = LabelOverlay.Merge(overlay, parsed);
                else
                    log?.Invoke($"ck2options: labels overlay '{path}' ignored: {error}");
            }
            if (!found)
                log?.Invoke("ck2options: labels overlay not found; using fallback labels");
            return overlay;
        }
    }
}
