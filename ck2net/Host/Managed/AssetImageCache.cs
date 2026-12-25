using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Security.Cryptography;
using System.Text;

namespace Ck2Net.Host
{
    /// <summary>On-disk converted PNG cache under the CK2 user directory with a 128 MiB LRU limit.</summary>
    internal static class AssetImageCache
    {
        internal const long CapacityBytes = 128L * 1024 * 1024;

        private sealed class Entry
        {
            internal long Size;
            internal long Used;
        }

        private static readonly object Gate = new();
        private static readonly Dictionary<string, Entry> Entries =
            new(StringComparer.OrdinalIgnoreCase);
        private static readonly HashSet<string> ScannedRoots =
            new(StringComparer.OrdinalIgnoreCase);
        private static long _totalBytes;
        private static long _tick;

        internal static string BuildKey(string owner, string relativeIdentity, long length,
            DateTime modifiedUtc, string extension)
        {
            string material = "png-v1|" + owner + "|" + relativeIdentity + "|" +
                length.ToString(CultureInfo.InvariantCulture) + "|" +
                modifiedUtc.Ticks.ToString(CultureInfo.InvariantCulture) + "|" +
                extension.ToLowerInvariant();
            byte[] hash = SHA256.HashData(Encoding.UTF8.GetBytes(material));
            return Convert.ToHexString(hash).ToLowerInvariant();
        }

        internal static bool TryGet(string cacheRoot, string key, out byte[] content)
        {
            content = Array.Empty<byte>();
            string path = Path.Combine(cacheRoot, key + ".png");
            Entry? entry;
            lock (Gate)
            {
                EnsureScannedLocked(cacheRoot);
                if (!Entries.TryGetValue(path, out entry))
                    return false;
                entry.Used = ++_tick;
            }
            try
            {
                byte[] bytes = File.ReadAllBytes(path);
                if (bytes.Length != entry.Size)
                {
                    RemoveIfCurrent(path, entry);
                    return false;
                }
                content = bytes;
                return true;
            }
            catch (Exception)
            {
                RemoveIfCurrent(path, entry);
                return false;
            }
        }

        private static void RemoveIfCurrent(string path, Entry expected)
        {
            lock (Gate)
            {
                if (Entries.TryGetValue(path, out Entry? current) && ReferenceEquals(current, expected))
                    RemoveLocked(path, current);
            }
        }

        internal static void Put(string cacheRoot, string key, byte[] png)
        {
            if (png.Length <= 0 || png.Length > CapacityBytes)
                return;
            string path = Path.Combine(cacheRoot, key + ".png");
            string temp = path + "." + Environment.ProcessId.ToString(CultureInfo.InvariantCulture) +
                "." + Guid.NewGuid().ToString("N") + ".tmp";
            try
            {
                Directory.CreateDirectory(cacheRoot);
                File.WriteAllBytes(temp, png);
            }
            catch (Exception)
            {
                TryDelete(temp);
                return;
            }

            lock (Gate)
            {
                EnsureScannedLocked(cacheRoot);
                try
                {
                    File.Move(temp, path, true);
                }
                catch (Exception)
                {
                    TryDelete(temp);
                    return;
                }
                if (Entries.TryGetValue(path, out Entry? existing))
                    _totalBytes -= existing.Size;
                var entry = new Entry { Size = png.Length, Used = ++_tick };
                Entries[path] = entry;
                _totalBytes += png.Length;
                EvictLocked(path);
            }
        }

        private static void EnsureScannedLocked(string cacheRoot)
        {
            if (!ScannedRoots.Add(cacheRoot))
                return;
            if (!Directory.Exists(cacheRoot))
                return;
            var found = new List<(string Path, long Size, DateTime Modified)>();
            try
            {
                foreach (string file in Directory.GetFiles(cacheRoot, "*.png"))
                {
                    try
                    {
                        var info = new FileInfo(file);
                        if (info.Length <= 0 || info.Length > CapacityBytes)
                        {
                            TryDelete(file);
                            continue;
                        }
                        found.Add((file, info.Length, info.LastWriteTimeUtc));
                    }
                    catch (Exception)
                    {
                    }
                }
            }
            catch (Exception)
            {
                return;
            }
            found.Sort((left, right) =>
            {
                int order = left.Modified.CompareTo(right.Modified);
                return order != 0 ? order : string.CompareOrdinal(left.Path, right.Path);
            });
            foreach ((string file, long size, DateTime _) in found)
            {
                if (Entries.ContainsKey(file))
                    continue;
                Entries[file] = new Entry { Size = size, Used = ++_tick };
                _totalBytes += size;
            }
            EvictLocked(null);
        }

        private static void EvictLocked(string? keepPath)
        {
            while (_totalBytes > CapacityBytes)
            {
                string? victim = null;
                long oldest = long.MaxValue;
                foreach (KeyValuePair<string, Entry> pair in Entries)
                {
                    if (keepPath != null &&
                        string.Equals(pair.Key, keepPath, StringComparison.OrdinalIgnoreCase))
                        continue;
                    if (pair.Value.Used >= oldest)
                        continue;
                    oldest = pair.Value.Used;
                    victim = pair.Key;
                }
                if (victim == null)
                    break;
                Entry entry = Entries[victim];
                Entries.Remove(victim);
                _totalBytes -= entry.Size;
                if (_totalBytes < 0)
                    _totalBytes = 0;
                TryDelete(victim);
            }
        }

        private static void RemoveLocked(string path, Entry entry)
        {
            Entries.Remove(path);
            _totalBytes -= entry.Size;
            if (_totalBytes < 0)
                _totalBytes = 0;
            TryDelete(path);
        }

        private static void TryDelete(string path)
        {
            try
            {
                File.Delete(path);
            }
            catch (Exception)
            {
            }
        }
    }
}
