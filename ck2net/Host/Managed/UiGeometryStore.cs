using System;
using System.Collections.Generic;
using System.IO;
using System.Text;
using System.Text.Json;
using System.Text.Json.Serialization;
using System.Threading;
using Ck2Net.Api;

namespace Ck2Net.Host
{
    /// <summary>Per-mod geometry persistence under the CK2 user directory (ck2se/cache/ui/&lt;mod&gt;.json).</summary>
    internal static class UiGeometryStore
    {
        private const string WindowsSaveSuffix = "\\save games";
        private const string SlashSaveSuffix = "/save games";

        private static readonly object Gate = new();
        private static readonly object LogGate = new();
        private static readonly HashSet<string> Logged = new(StringComparer.Ordinal);
        private static readonly UTF8Encoding Utf8NoBom = new(false);

        private static string? _userDir;

        private sealed class SavedRect
        {
            [JsonPropertyName("x")]
            public int X { get; set; }

            [JsonPropertyName("y")]
            public int Y { get; set; }

            [JsonPropertyName("width")]
            public int Width { get; set; }

            [JsonPropertyName("height")]
            public int Height { get; set; }
        }

        /// <summary>Refreshes the cached active user directory; call on the game thread.</summary>
        internal static void RefreshUserDir()
        {
            if (!GameThreadDispatcher.IsGameThread)
                return;
            string active = Ck2NetRuntime.ReadActiveSaveDirectory();
            if (string.IsNullOrEmpty(active))
                return;
            string? userDir = DeriveUserDir(active);
            if (!string.IsNullOrEmpty(userDir))
                Volatile.Write(ref _userDir, userDir);
        }

        internal static bool TryLoad(string modId, string viewId, out UiRect rect)
        {
            rect = UiRect.Empty;
            string? path = PathFor(modId);
            if (path is null || !File.Exists(path))
                return false;
            lock (Gate)
            {
                if (!TryLoadMap(path, out Dictionary<string, SavedRect> map))
                    return false;
                if (!map.TryGetValue(viewId, out SavedRect? saved))
                    return false;
                if (saved.Width <= 0 || saved.Height <= 0)
                    return false;
                rect = new UiRect(saved.X, saved.Y, saved.Width, saved.Height);
                return true;
            }
        }

        internal static void Save(string modId, string viewId, UiRect rect)
        {
            if (rect.IsEmpty)
                return;
            string? path = PathFor(modId);
            if (path is null)
            {
                LogOnce("path:" + modId, "ck2net: ui: cannot persist geometry for mod '" + modId + "'");
                return;
            }
            lock (Gate)
            {
                TryLoadMap(path, out Dictionary<string, SavedRect> map);
                map[viewId] = new SavedRect
                {
                    X = rect.X,
                    Y = rect.Y,
                    Width = rect.Width,
                    Height = rect.Height,
                };
                var sorted = new SortedDictionary<string, SavedRect>(map, StringComparer.Ordinal);
                try
                {
                    string? directory = Path.GetDirectoryName(path);
                    if (!string.IsNullOrEmpty(directory))
                        Directory.CreateDirectory(directory);
                    string json = JsonSerializer.Serialize(sorted);
                    string temp = path + ".tmp";
                    File.WriteAllText(temp, json, Utf8NoBom);
                    File.Move(temp, path, true);
                }
                catch (Exception exception)
                {
                    LogOnce("save:" + modId, "ck2net: ui: geometry for mod '" + modId +
                        "' could not be saved: " + exception.GetType().Name + ": " + exception.Message);
                }
            }
        }

        private static bool TryLoadMap(string path, out Dictionary<string, SavedRect> map)
        {
            map = new Dictionary<string, SavedRect>(StringComparer.Ordinal);
            if (!File.Exists(path))
                return true;
            try
            {
                string text = File.ReadAllText(path, Utf8NoBom);
                if (string.IsNullOrWhiteSpace(text))
                    return true;
                Dictionary<string, SavedRect>? loaded =
                    JsonSerializer.Deserialize<Dictionary<string, SavedRect>>(text);
                if (loaded is null)
                    return true;
                map = new Dictionary<string, SavedRect>(loaded, StringComparer.Ordinal);
                return true;
            }
            catch (Exception exception)
            {
                LogOnce("load:" + path, "ck2net: ui: geometry file '" + Path.GetFileName(path) +
                    "' could not be read: " + exception.GetType().Name + ": " + exception.Message);
                return false;
            }
        }

        private static string? PathFor(string modId)
        {
            if (!IsSafeModId(modId))
                return null;
            string? userDir = ResolveUserDir();
            if (string.IsNullOrEmpty(userDir))
                return null;
            try
            {
                return Path.Combine(Path.GetFullPath(userDir), "ck2se", "cache", "ui", modId + ".json");
            }
            catch (Exception)
            {
                return null;
            }
        }

        private static string? ResolveUserDir()
        {
            if (GameThreadDispatcher.IsGameThread)
                RefreshUserDir();
            return Volatile.Read(ref _userDir);
        }

        private static string? DeriveUserDir(string saveFolder)
        {
            string trimmed = saveFolder.TrimEnd('\\', '/');
            string userDir;
            if (trimmed.EndsWith(WindowsSaveSuffix, StringComparison.OrdinalIgnoreCase))
                userDir = trimmed.Substring(0, trimmed.Length - WindowsSaveSuffix.Length);
            else if (trimmed.EndsWith(SlashSaveSuffix, StringComparison.OrdinalIgnoreCase))
                userDir = trimmed.Substring(0, trimmed.Length - SlashSaveSuffix.Length);
            else
                return null;
            userDir = userDir.TrimEnd('\\', '/');
            if (userDir.Length == 0)
                return null;
            try
            {
                return Path.GetFullPath(userDir);
            }
            catch (Exception)
            {
                return null;
            }
        }

        private static bool IsSafeModId(string? modId)
        {
            if (string.IsNullOrEmpty(modId) || modId == "." || modId == "..")
                return false;
            return modId.IndexOfAny(new[] { '\\', '/', ':', '*', '?', '"', '<', '>', '|', '\0' }) < 0;
        }

        private static void LogOnce(string key, string message)
        {
            lock (LogGate)
            {
                if (!Logged.Add(key))
                    return;
            }
            ModLoader.Log(1, message);
        }
    }
}
