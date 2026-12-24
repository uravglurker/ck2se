using System;
using System.Collections.Generic;
using System.IO;
using System.Reflection;

namespace Ck2Net.Host
{
    /// <summary>The native libraries this host owns, one process-wide copy each.</summary>
    internal static class HostNatives
    {
        // Names only, no extension, case-insensitive: DllImport asks for "e_sqlite3".
        private static readonly HashSet<string> Owned = Scan();

        /// <summary>True when the host ships this native library (name with or without .dll).</summary>
        internal static bool IsOwned(string name) => Owned.Contains(Stem(name));

        /// <summary>Every dll under a mod folder whose name the host owns; the loader warns about each.</summary>
        internal static IEnumerable<string> CopiesIn(string folder)
        {
            if (!Directory.Exists(folder))
                yield break;

            string[] files;
            try
            {
                files = Directory.GetFiles(folder, "*.dll", SearchOption.AllDirectories);
            }
            catch (Exception)
            {
                yield break;
            }

            foreach (string file in files)
                if (IsOwned(Path.GetFileName(file)))
                    yield return file;
        }

        private static HashSet<string> Scan()
        {
            var owned = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            string folder = Path.GetDirectoryName(typeof(HostNatives).Assembly.Location) ?? ".";
            string[] files;
            try
            {
                files = Directory.GetFiles(folder, "*.dll", SearchOption.TopDirectoryOnly);
            }
            catch (Exception)
            {
                return owned;
            }

            foreach (string file in files)
                if (!IsManaged(file))
                    owned.Add(Stem(Path.GetFileName(file)));
            return owned;
        }

        private static bool IsManaged(string path)
        {
            try
            {
                AssemblyName.GetAssemblyName(path);
                return true;
            }
            catch (BadImageFormatException)
            {
                return false;
            }
            catch (FileLoadException)
            {
                return false;
            }
        }

        private static string Stem(string name)
        {
            int dot = name.LastIndexOf('.');
            return (dot <= 0 ? name : name.Substring(0, dot)).ToLowerInvariant();
        }
    }
}
