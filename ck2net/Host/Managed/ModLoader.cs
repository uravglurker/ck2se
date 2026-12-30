using System;
using System.Collections.Generic;
using System.IO;
using System.Reflection;
using System.Runtime.Loader;
using System.Text;
using System.Text.Json;
using System.Threading;
using Ck2Net.Api;

namespace Ck2Net.Host
{
    /// <summary>Loads mod assemblies, one collectible AssemblyLoadContext each, and calls the single Ck2NetMod subclass's Configure with the runtime's registry.</summary>
    internal static class ModLoader
    {
        private const string ApiAssemblyName = "ck2net.api";

        private const string ApiNamespace = "Ck2Net.Api.";

        private const string DefinitionSuffix = "Definition";
        private const string BaseSuffix = "Base";

        private static readonly Dictionary<string, string> Configured = new(StringComparer.Ordinal);

        // Configured mods in load order: the UI static routes serve only these and resolve the
        // mod root once at load time. One immutable snapshot published under LoadGate.
        private static HostMod[] _activeMods = Array.Empty<HostMod>();

        // One mod configures at a time on the host's registration thread; `Configured` has one writer and no race.
        private static readonly object LoadGate = new();

        private enum Outcome
        {
            NotAMod,
            Configured,
            Rejected,
        }

        /// <summary>Loads a mod folder: 0 when every candidate configured, 1 when at least one was rejected, 2 when the folder held no mod at all.</summary>
        internal static int LoadFolder(string path)
        {
            lock (LoadGate)
                return LoadFolderCore(path);
        }

        private static int LoadFolderCore(string path)
        {
            if (string.IsNullOrEmpty(path))
            {
                Log(2, "ck2net: load mod: empty path");
                return 2;
            }

            string full = Path.GetFullPath(path);
            string[] assemblies;
            if (File.Exists(full))
                assemblies = new[] { full };
            else if (Directory.Exists(full))
            {
                string[]? fromEntry = null;
                try
                {
                    fromEntry = ReadEntry(full);
                }
                catch (Exception exception)
                {
                    Log(2, $"ck2net: load mod: {exception.Message}");
                    return 1;
                }
                assemblies = fromEntry ?? Directory.GetFiles(full, "*.dll");
            }
            else
            {
                Log(2, $"ck2net: load mod: '{full}' is neither a file nor a folder");
                return 2;
            }

            if (assemblies.Length == 0)
            {
                Log(2, $"ck2net: load mod: no assemblies in '{full}'");
                return 2;
            }

            Array.Sort(assemblies, StringComparer.OrdinalIgnoreCase);
            int configured = 0;
            int rejected = 0;
            foreach (string assembly in assemblies)
            {
                switch (Load(assembly))
                {
                    case Outcome.Configured:
                        configured++;
                        break;
                    case Outcome.Rejected:
                        rejected++;
                        break;
                }
            }

            if (rejected > 0)
                return 1;
            if (configured == 0)
            {
                Log(2, $"ck2net: load mod: no Ck2NetMod in '{full}'");
                return 2;
            }
            return 0;
        }

        /// <summary>The assembly named by mod.json, or null when the folder has none.</summary>
        private static string[]? ReadEntry(string folder)
        {
            string file = Path.Combine(folder, "mod.json");
            if (!File.Exists(file))
                return null;

            string name;
            try
            {
                using JsonDocument document = JsonDocument.Parse(File.ReadAllText(file));
                if (document.RootElement.ValueKind != JsonValueKind.Object ||
                    !document.RootElement.TryGetProperty("entry", out JsonElement entry) ||
                    entry.ValueKind != JsonValueKind.String)
                {
                    throw new InvalidOperationException($"'{file}' needs an \"entry\" string");
                }
                name = entry.GetString() ?? string.Empty;
            }
            catch (JsonException exception)
            {
                throw new InvalidOperationException($"'{file}' is not valid JSON: {exception.Message}", exception);
            }

            if (string.IsNullOrWhiteSpace(name))
                throw new InvalidOperationException($"'{file}': \"entry\" is empty");

            string path = Path.IsPathRooted(name) ? name : Path.Combine(folder, name);
            if (!File.Exists(path))
                throw new InvalidOperationException($"'{file}': entry '{name}' not found");
            return new[] { path };
        }

        private static Outcome Load(string assemblyPath)
        {
            string fileName = Path.GetFileNameWithoutExtension(assemblyPath);
            string id = fileName;
            ModLoadContext? context = null;
            bool configured = false;
            try
            {
                context = new ModLoadContext(assemblyPath);
                Assembly assembly = context.LoadFromAssemblyPath(assemblyPath);

                Type? type = FindModType(assembly, fileName);
                if (type == null)
                {
                    Log(0, $"ck2net: '{Path.GetFileName(assemblyPath)}' has no Ck2NetMod subclass, ignored");
                    return Outcome.NotAMod;
                }

                Ck2NetModAttribute? marker = type.GetCustomAttribute<Ck2NetModAttribute>();
                if (marker == null)
                {
                    Log(2, $"ck2net: mod '{fileName}': {type.FullName} has no [Ck2NetMod] id");
                    return Outcome.Rejected;
                }

                id = marker.Id;
                string folder = Path.GetDirectoryName(assemblyPath) ?? string.Empty;
                if (Configured.TryGetValue(id, out string? first))
                {
                    Log(1, $"ck2net: duplicate mod id '{id}' in '{folder}' (already configured from '{first}'), rejected");
                    return Outcome.Rejected;
                }

                foreach (string copy in HostNatives.CopiesIn(folder))
                {
                    Log(1, $"ck2net: mod '{id}' ships its own native '{Path.GetFileName(copy)}'; ignored, the host's copy is used (docs/ck2net.md, Native dependencies)");
                }

                if (Activator.CreateInstance(type) is not Ck2NetMod mod)
                {
                    Log(2, $"ck2net: mod '{id}': {type.FullName} could not be constructed");
                    return Outcome.Rejected;
                }

                string root = ResolveRoot(folder);
                Ck2NetRuntime.BeginMod(id, root);
                try
                {
                    mod.Configure(Ck2NetRuntime.Registry);
                    Ck2NetRuntime.ApplyPending();
                }
                catch
                {
                    Ck2NetRuntime.DiscardPending(id);
                    Ck2NetRuntime.ClearModPath();
                    throw;
                }
                finally
                {
                    Ck2NetRuntime.EndMod();
                }
                configured = true;
                Configured[id] = folder;
                AppendActiveMod(id, root);
                Log(0, $"ck2net: mod '{id}' configured ({type.FullName})");
                return Outcome.Configured;
            }
            catch (Exception exception)
            {
                string? migration = DescribeTypeLoad(id, exception);
                Log(2, migration ?? $"ck2net: mod '{id}' was rejected: {exception}");
                Log(1, $"ck2net: mod '{id}' skipped");
                return Outcome.Rejected;
            }
            finally
            {
                if (!configured)
                    context?.Unload();
            }
        }

        /// <summary>The one line a mod compiled against an older Ck2Net.Api gets instead of its raw TypeLoadException, or null when no failed type load in the throw names a retired Api type.</summary>
        private static string? DescribeTypeLoad(string id, Exception exception)
        {
            for (Exception? current = exception; current != null; current = current.InnerException)
            {
                if (current is TypeLoadException referenced)
                {
                    string? line = DescribeRetired(id, referenced.TypeName);
                    if (line != null)
                        return line;
                }
                else if (current is ReflectionTypeLoadException reflection)
                {
                    foreach (Exception? loader in reflection.LoaderExceptions)
                    {
                        if (loader is not TypeLoadException inherited)
                            continue;
                        string? line = DescribeRetired(id, inherited.TypeName);
                        if (line != null)
                            return line;
                    }
                }
            }
            return null;
        }

        /// <summary>The one line for a type name, or null when it is not a retired Ck2Net.Api name.</summary>
        private static string? DescribeRetired(string id, string? typeName)
        {
            string? retired = QualifiedApiName(typeName);
            if (retired == null)
                return null;

            string? currentType = Replacement(retired);
            return currentType == null
                ? $"ck2net: mod '{id}' was built against an older Ck2Net.Api: it references '{retired}', which this Ck2Net.Api does not have; rebuild the mod against the host's Ck2Net.Api (docs/ck2net.md, Compatibility)"
                : $"ck2net: mod '{id}' was built against an older Ck2Net.Api: '{retired}' is now '{currentType}'; rebuild the mod against the host's Ck2Net.Api (docs/ck2net.md, Compatibility)";
        }

        /// <summary>The type name as a Ck2Net.Api name, or null when it is not one: a type the mod itself or another library owns is not the Api's to explain.</summary>
        private static string? QualifiedApiName(string? typeName)
        {
            if (string.IsNullOrEmpty(typeName))
                return null;
            string name = typeName.Contains('.') ? typeName : ApiNamespace + typeName;
            return name.StartsWith(ApiNamespace, StringComparison.Ordinal) ? name : null;
        }

        /// <summary>The type that carries a retired name: strip the Definition or Base suffix the one-type-per-entity rename dropped.</summary>
        internal static string? Replacement(string typeName)
        {
            Assembly api = typeof(Ck2NetMod).Assembly;
            if (api.GetType(typeName, throwOnError: false) != null)
                return null;

            int dot = typeName.LastIndexOf('.');
            string space = dot < 0 ? ApiNamespace : typeName.Substring(0, dot + 1);
            string leaf = typeName.Substring(dot + 1);

            string stem;
            if (leaf.EndsWith(DefinitionSuffix, StringComparison.Ordinal))
                stem = leaf.Substring(0, leaf.Length - DefinitionSuffix.Length);
            else if (leaf.EndsWith(BaseSuffix, StringComparison.Ordinal))
                stem = leaf.Substring(0, leaf.Length - BaseSuffix.Length);
            else
                return null;
            if (stem.Length == 0)
                return null;

            string candidate = space + stem;
            return api.GetType(candidate, throwOnError: false) != null ? candidate : null;
        }

        /// <summary>One configured mod: the id of its [Ck2NetMod] and the resolved mod root folder.</summary>
        internal sealed class HostMod
        {
            internal HostMod(string id, string root)
            {
                Id = id;
                Root = root;
            }

            internal string Id { get; }

            internal string Root { get; }
        }

        /// <summary>The configured mods in load order (later loaded last).</summary>
        internal static HostMod[] ActiveMods() => Volatile.Read(ref _activeMods);

        /// <summary>True when <paramref name="id"/> names a configured mod; <paramref name="uiRoot"/> is its &lt;mod&gt;\ui folder.</summary>
        internal static bool TryGetUiRoot(string id, out string uiRoot)
        {
            uiRoot = string.Empty;
            foreach (HostMod mod in ActiveMods())
            {
                if (!string.Equals(mod.Id, id, StringComparison.Ordinal))
                    continue;
                uiRoot = Path.Combine(mod.Root, "ui");
                return true;
            }
            return false;
        }

        private static void AppendActiveMod(string id, string root)
        {
            HostMod[] previous = _activeMods;
            var next = new HostMod[previous.Length + 1];
            Array.Copy(previous, next, previous.Length);
            next[previous.Length] = new HostMod(id, root);
            Volatile.Write(ref _activeMods, next);
        }

        /// <summary>The resolved root, or the assembly's folder when resolution fails.</summary>
        internal static string ResolveRoot(string folder)
        {
            try
            {
                return ResolveModRoot(folder);
            }
            catch (Exception)
            {
                return folder;
            }
        }

        // The plugin loads a mod from <mod>\ck2se\net; test fixtures pass the mod folder itself.
        private static string ResolveModRoot(string folder)
        {
            string full = Path.GetFullPath(folder)
                .TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar);
            string? parent = Path.GetDirectoryName(full);
            if (parent != null &&
                string.Equals(Path.GetFileName(full), "net", StringComparison.OrdinalIgnoreCase) &&
                string.Equals(Path.GetFileName(parent), "ck2se", StringComparison.OrdinalIgnoreCase))
            {
                string? root = Path.GetDirectoryName(parent);
                if (!string.IsNullOrEmpty(root))
                    return root;
            }
            return full;
        }

        /// <summary>The single concrete subclass in the assembly; two is an error, not a choice.</summary>
        private static Type? FindModType(Assembly assembly, string fileName)
        {
            Type[] types;
            try
            {
                types = assembly.GetTypes();
            }
            catch (ReflectionTypeLoadException exception)
            {
                var detail = new StringBuilder();
                foreach (Exception? loader in exception.LoaderExceptions)
                {
                    if (loader != null)
                        detail.Append(" | ").Append(loader.Message);
                }
                throw new InvalidOperationException(
                    $"could not read the types in {Path.GetFileName(assembly.Location)}:{detail}", exception);
            }

            Type? found = null;
            foreach (Type type in types)
            {
                if (!type.IsClass || type.IsAbstract || !typeof(Ck2NetMod).IsAssignableFrom(type))
                    continue;
                if (found != null)
                {
                    throw new InvalidOperationException(
                        $"{fileName} has two Ck2NetMod subclasses: {found.FullName} and {type.FullName}");
                }
                found = type;
            }
            return found;
        }

        /// <summary>Reports through the host table's Log entry.</summary>
        internal static unsafe void Log(int level, string text)
        {
            try
            {
                var log = Ck2NetRuntime.Host.Log;
                if (log == null)
                    return;
                byte[] utf8 = Encoding.UTF8.GetBytes(text);
                fixed (byte* pointer = utf8)
                    log(level, pointer, utf8.Length);
            }
            catch
            {
            }
        }

        /// <summary>One mod, isolated: its dependencies come from its own folder, and its Ck2Net.Api reference is this host's assembly so the bound table is shared.</summary>
        private sealed class ModLoadContext : AssemblyLoadContext
        {
            private static readonly Assembly ApiAssembly = typeof(Ck2NetMod).Assembly;

            private readonly string _folder;
            private readonly AssemblyDependencyResolver? _resolver;

            internal ModLoadContext(string assemblyPath)
                : base($"ck2net mod {Path.GetFileNameWithoutExtension(assemblyPath)}", isCollectible: true)
            {
                _folder = Path.GetDirectoryName(assemblyPath) ?? ".";
                string depsJson = Path.ChangeExtension(assemblyPath, ".deps.json");
                _resolver = File.Exists(depsJson) ? new AssemblyDependencyResolver(assemblyPath) : null;
            }

            protected override Assembly? Load(AssemblyName assemblyName)
            {
                if (string.Equals(assemblyName.Name, ApiAssemblyName, StringComparison.OrdinalIgnoreCase))
                    return ApiAssembly;

                if (_resolver != null)
                {
                    string? path = _resolver.ResolveAssemblyToPath(assemblyName);
                    return path == null ? null : LoadFromAssemblyPath(path);
                }

                string probe = Path.Combine(_folder, assemblyName.Name + ".dll");
                return File.Exists(probe) ? LoadFromAssemblyPath(probe) : null;
            }

            protected override nint LoadUnmanagedDll(string unmanagedDllName)
            {
                if (HostNatives.IsOwned(unmanagedDllName))
                    return nint.Zero;

                if (_resolver != null)
                {
                    string? path = _resolver.ResolveUnmanagedDllToPath(unmanagedDllName);
                    return path == null ? nint.Zero : LoadUnmanagedDllFromPath(path);
                }

                string probe = Path.Combine(_folder, unmanagedDllName + ".dll");
                return File.Exists(probe) ? LoadUnmanagedDllFromPath(probe) : nint.Zero;
            }
        }
    }
}
