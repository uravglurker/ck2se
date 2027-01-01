using System;
using System.Collections.Generic;
using System.Globalization;
using System.Text;
using System.Text.Json;
using System.Text.Json.Serialization;

namespace Ck2Net.Api
{
    internal enum CoSaveEntityKind
    {
        Character = 0,
        Province = 1,
        Title = 2,
    }

    /// <summary>Marker the world entity sets implement, so a collective co-save lookup walks the store's key index instead of every entity.</summary>
    internal interface IWorldEntitySet
    {
        CoSaveEntityKind Kind { get; }
    }

    internal delegate bool CoSaveEntityResolver<TEntity>(int id, out TEntity entity) where TEntity : struct;

    /// <summary>The per-mod co-save store and the read/write paths of the Get/Set API. The file side is in CoSave.Persistence.cs.</summary>
    internal static partial class CoSave
    {
        internal const int MaxKeyBytes = 512;

        internal static readonly JsonSerializerOptions Json = new()
        {
            IncludeFields = true,
            PropertyNameCaseInsensitive = false,
            WriteIndented = false,
            DefaultIgnoreCondition = JsonIgnoreCondition.Never,
            NumberHandling = JsonNumberHandling.Strict,
        };

        private enum EntryState
        {
            Live,
            Blob,
            Unreadable,
        }

        private sealed class Entry
        {
            internal EntryState State;
            internal Type? DeclaredType;
            internal object? Live;
            internal string? TypeName;
            internal string? Blob;
        }

        private sealed class ModSection
        {
            internal readonly Dictionary<string, Entry> Global = new(StringComparer.Ordinal);
            internal readonly Dictionary<int, Dictionary<string, Entry>>[] Entities =
            {
                new Dictionary<int, Dictionary<string, Entry>>(),
                new Dictionary<int, Dictionary<string, Entry>>(),
                new Dictionary<int, Dictionary<string, Entry>>(),
            };
            internal readonly Dictionary<string, SortedSet<int>>[] Index =
            {
                new Dictionary<string, SortedSet<int>>(StringComparer.Ordinal),
                new Dictionary<string, SortedSet<int>>(StringComparer.Ordinal),
                new Dictionary<string, SortedSet<int>>(StringComparer.Ordinal),
            };
        }

        private static readonly object Gate = new();
        private static readonly Dictionary<string, ModSection> Sections = new(StringComparer.Ordinal);
        private static readonly HashSet<string> Said = new(StringComparer.Ordinal);

        private static void Say(string line) => Ck2NetRuntime.WriteWarning(line);

        private static void SayInfo(string line) => Ck2NetRuntime.WriteLog(line);

        private static void SayOnce(string onceKey, string line)
        {
            lock (Gate)
            {
                if (!Said.Add(onceKey))
                    return;
            }
            Say(line);
        }

        internal static string OneLine(string? text)
        {
            if (string.IsNullOrEmpty(text))
                return string.Empty;
            var builder = new StringBuilder(text.Length);
            foreach (char ch in text)
                builder.Append(char.IsControl(ch) ? ' ' : ch);
            return builder.ToString();
        }

        private static string KindName(CoSaveEntityKind kind) => kind switch
        {
            CoSaveEntityKind.Character => "character",
            CoSaveEntityKind.Province => "province",
            _ => "title",
        };

        private static string TypeText(Type? type) =>
            type is null ? string.Empty : type.FullName ?? type.Name;

        private static bool KeyValid(string? key, string call, out string keyText)
        {
            keyText = key ?? string.Empty;
            if (keyText.Length == 0)
            {
                SayOnce("key-empty|" + call, $"co-save: {call} refused: the key is empty");
                return false;
            }
            int bytes = Encoding.UTF8.GetByteCount(keyText);
            if (bytes > MaxKeyBytes)
            {
                SayOnce("key-long|" + call + "|" + bytes.ToString(CultureInfo.InvariantCulture),
                    $"co-save: {call} refused: the key is {bytes.ToString(CultureInfo.InvariantCulture)} bytes, over the {MaxKeyBytes.ToString(CultureInfo.InvariantCulture)}-byte limit");
                return false;
            }
            return true;
        }

        private static bool RequireMod(string call, string? key, out string mod)
        {
            mod = Ck2NetRuntime.CurrentCaller;
            if (mod.Length != 0)
            {
                if (string.Equals(mod, SystemSection, StringComparison.Ordinal))
                {
                    string reserved = OneLine(key);
                    SayOnce("reserved|" + call + "|" + reserved,
                        $"co-save: {call}('{reserved}') refused: the mod id '{SystemSection}' is reserved for CK2NET's own store");
                    mod = string.Empty;
                    return false;
                }
                return true;
            }
            string shown = OneLine(key);
            SayOnce("mod|" + call + "|" + shown,
                $"co-save: {call}('{shown}') refused: no calling mod");
            return false;
        }

        private static void RefuseOffThread(string call, string? key)
        {
            string shown = OneLine(key);
            SayOnce("offthread|" + call + "|" + shown,
                $"co-save: {call}('{shown}') refused: not on the game thread");
        }

        private static void RefuseEntity(string call, string? key)
        {
            string shown = OneLine(key);
            SayOnce("entity|" + call + "|" + shown,
                $"co-save: {call}('{shown}') refused: the handle is empty or invalid");
        }

        private static string ScopeSuffix(CoSaveEntityKind kind, int entityId) =>
            entityId < 0
                ? string.Empty
                : " (" + KindName(kind) + " " + entityId.ToString(CultureInfo.InvariantCulture) + ")";

        private static string DeserializeError(string mod, CoSaveEntityKind kind, int entityId, string key,
            Type type, Exception exception)
        {
            string scope = ScopeSuffix(kind, entityId);
            return $"co-save: mod '{OneLine(mod)}' key '{OneLine(key)}'{scope} as '{TypeText(type)}': could not deserialize: {OneLine(exception.Message)}";
        }

        private static string SerializeError(string mod, CoSaveEntityKind kind, int entityId, string key,
            Type type, Exception exception)
        {
            string scope = ScopeSuffix(kind, entityId);
            return $"co-save: mod '{OneLine(mod)}' key '{OneLine(key)}'{scope} (type '{TypeText(type)}'): could not serialize: {OneLine(exception.Message)}";
        }

        /// <summary>Reads one entry as T, converting a live entry's declared type or deserializing a loaded blob on first use. A blob that fails becomes unreadable and keeps its raw text.</summary>
        private static bool TryReadEntry<T>(string mod, Entry entry, CoSaveEntityKind kind, int entityId,
            string key, out T value, out string? logLine)
        {
            logLine = null;
            value = default!;
            switch (entry.State)
            {
                case EntryState.Unreadable:
                    return false;

                case EntryState.Live:
                {
                    Type declared = entry.DeclaredType!;
                    if (declared == typeof(T))
                    {
                        value = entry.Live is null ? default! : (T)entry.Live;
                        return true;
                    }
                    try
                    {
                        string json = JsonSerializer.Serialize(entry.Live, declared, Json) ?? "null";
                        T converted = JsonSerializer.Deserialize<T>(json, Json)!;
                        entry.DeclaredType = typeof(T);
                        entry.Live = converted;
                        value = converted;
                        return true;
                    }
                    catch (Exception exception)
                    {
                        logLine = DeserializeError(mod, kind, entityId, key, typeof(T), exception);
                        return false;
                    }
                }

                default:
                {
                    try
                    {
                        T loaded = JsonSerializer.Deserialize<T>(entry.Blob ?? "null", Json)!;
                        entry.State = EntryState.Live;
                        entry.DeclaredType = typeof(T);
                        entry.Live = loaded;
                        entry.Blob = null;
                        value = loaded;
                        return true;
                    }
                    catch (Exception exception)
                    {
                        entry.State = EntryState.Unreadable;
                        logLine = DeserializeError(mod, kind, entityId, key, typeof(T), exception);
                        return false;
                    }
                }
            }
        }

        private static ModSection SectionFor(string mod)
        {
            if (!Sections.TryGetValue(mod, out ModSection? section))
            {
                section = new ModSection();
                Sections[mod] = section;
            }
            return section;
        }

        internal static T GetGlobal<T>(string key)
        {
            if (!RequireMod("Get", key, out string mod) || !KeyValid(key, "Get", out string k))
                return default!;
            T value = default!;
            string? logLine = null;
            lock (Gate)
            {
                if (Sections.TryGetValue(mod, out ModSection? section) &&
                    section.Global.TryGetValue(k, out Entry? entry))
                    TryReadEntry(mod, entry, CoSaveEntityKind.Character, -1, k, out value, out logLine);
            }
            if (logLine != null)
                Say(logLine);
            return value;
        }

        internal static bool TryGetGlobal<T>(string key, out T value)
        {
            value = default!;
            if (!RequireMod("TryGet", key, out string mod) || !KeyValid(key, "TryGet", out string k))
                return false;
            string? logLine = null;
            bool yielded = false;
            lock (Gate)
            {
                if (Sections.TryGetValue(mod, out ModSection? section) &&
                    section.Global.TryGetValue(k, out Entry? entry))
                    yielded = TryReadEntry(mod, entry, CoSaveEntityKind.Character, -1, k, out value, out logLine);
            }
            if (logLine != null)
                Say(logLine);
            return yielded;
        }

        internal static bool HasGlobal(string key)
        {
            if (!RequireMod("Has", key, out string mod) || !KeyValid(key, "Has", out string k))
                return false;
            lock (Gate)
                return Sections.TryGetValue(mod, out ModSection? section) && section.Global.ContainsKey(k);
        }

        internal static void SetGlobal<T>(string key, T value)
        {
            if (!RequireMod("Set", key, out string mod) || !KeyValid(key, "Set", out string k))
                return;
            lock (Gate)
            {
                ModSection section = SectionFor(mod);
                section.Global[k] = new Entry
                {
                    State = EntryState.Live,
                    DeclaredType = typeof(T),
                    Live = value,
                };
            }
        }

        private static T GetEntityCore<T>(string call, CoSaveEntityKind kind, bool valid, int id, string key)
        {
            if (!valid)
            {
                RefuseEntity(call, key);
                return default!;
            }
            if (!RequireMod(call, key, out string mod) || !KeyValid(key, call, out string k))
                return default!;
            T value = default!;
            string? logLine = null;
            lock (Gate)
            {
                if (Sections.TryGetValue(mod, out ModSection? section) &&
                    section.Entities[(int)kind].TryGetValue(id, out Dictionary<string, Entry>? keys) &&
                    keys.TryGetValue(k, out Entry? entry))
                    TryReadEntry(mod, entry, kind, id, k, out value, out logLine);
            }
            if (logLine != null)
                Say(logLine);
            return value;
        }

        private static bool TryGetEntityCore<T>(string call, CoSaveEntityKind kind, bool valid, int id, string key,
            out T value)
        {
            value = default!;
            if (!valid)
            {
                RefuseEntity(call, key);
                return false;
            }
            if (!RequireMod(call, key, out string mod) || !KeyValid(key, call, out string k))
                return false;
            string? logLine = null;
            bool yielded = false;
            lock (Gate)
            {
                if (Sections.TryGetValue(mod, out ModSection? section) &&
                    section.Entities[(int)kind].TryGetValue(id, out Dictionary<string, Entry>? keys) &&
                    keys.TryGetValue(k, out Entry? entry))
                    yielded = TryReadEntry(mod, entry, kind, id, k, out value, out logLine);
            }
            if (logLine != null)
                Say(logLine);
            return yielded;
        }

        private static bool HasEntityCore(string call, CoSaveEntityKind kind, bool valid, int id, string key)
        {
            if (!valid)
            {
                RefuseEntity(call, key);
                return false;
            }
            if (!RequireMod(call, key, out string mod) || !KeyValid(key, call, out string k))
                return false;
            lock (Gate)
                return Sections.TryGetValue(mod, out ModSection? section) &&
                    section.Entities[(int)kind].TryGetValue(id, out Dictionary<string, Entry>? keys) &&
                    keys.ContainsKey(k);
        }

        private static void SetEntityCore<T>(string call, CoSaveEntityKind kind, bool valid, int id, string key,
            T value)
        {
            if (!valid)
            {
                RefuseEntity(call, key);
                return;
            }
            if (!RequireMod(call, key, out string mod) || !KeyValid(key, call, out string k))
                return;
            lock (Gate)
            {
                ModSection section = SectionFor(mod);
                if (!section.Entities[(int)kind].TryGetValue(id, out Dictionary<string, Entry>? keys))
                {
                    keys = new Dictionary<string, Entry>(StringComparer.Ordinal);
                    section.Entities[(int)kind][id] = keys;
                }
                keys[k] = new Entry
                {
                    State = EntryState.Live,
                    DeclaredType = typeof(T),
                    Live = value,
                };
                if (!section.Index[(int)kind].TryGetValue(k, out SortedSet<int>? ids))
                {
                    ids = new SortedSet<int>();
                    section.Index[(int)kind][k] = ids;
                }
                ids.Add(id);
            }
        }

        internal static T GetCharacter<T>(Character entity, string key)
        {
            const string call = "Character.Get";
            if (!GameThreadDispatcher.IsGameThread)
            {
                RefuseOffThread(call, key);
                return default!;
            }
            int id = entity.Id;
            bool valid = id > 0 && entity.IsValid;
            return GetEntityCore<T>(call, CoSaveEntityKind.Character, valid, id, key);
        }

        internal static bool TryGetCharacter<T>(Character entity, string key, out T value)
        {
            const string call = "Character.TryGet";
            if (!GameThreadDispatcher.IsGameThread)
            {
                RefuseOffThread(call, key);
                value = default!;
                return false;
            }
            int id = entity.Id;
            bool valid = id > 0 && entity.IsValid;
            return TryGetEntityCore(call, CoSaveEntityKind.Character, valid, id, key, out value);
        }

        internal static bool HasCharacter(Character entity, string key)
        {
            const string call = "Character.Has";
            if (!GameThreadDispatcher.IsGameThread)
            {
                RefuseOffThread(call, key);
                return false;
            }
            int id = entity.Id;
            bool valid = id > 0 && entity.IsValid;
            return HasEntityCore(call, CoSaveEntityKind.Character, valid, id, key);
        }

        internal static void SetCharacter<T>(Character entity, string key, T value)
        {
            const string call = "Character.Set";
            if (!GameThreadDispatcher.IsGameThread)
            {
                RefuseOffThread(call, key);
                return;
            }
            int id = entity.Id;
            bool valid = id > 0 && entity.IsValid;
            SetEntityCore(call, CoSaveEntityKind.Character, valid, id, key, value);
        }

        internal static T GetProvince<T>(Province entity, string key)
        {
            const string call = "Province.Get";
            if (!GameThreadDispatcher.IsGameThread)
            {
                RefuseOffThread(call, key);
                return default!;
            }
            int id = entity.Id;
            bool valid = id > 0 && entity.IsValid;
            return GetEntityCore<T>(call, CoSaveEntityKind.Province, valid, id, key);
        }

        internal static bool TryGetProvince<T>(Province entity, string key, out T value)
        {
            const string call = "Province.TryGet";
            if (!GameThreadDispatcher.IsGameThread)
            {
                RefuseOffThread(call, key);
                value = default!;
                return false;
            }
            int id = entity.Id;
            bool valid = id > 0 && entity.IsValid;
            return TryGetEntityCore(call, CoSaveEntityKind.Province, valid, id, key, out value);
        }

        internal static bool HasProvince(Province entity, string key)
        {
            const string call = "Province.Has";
            if (!GameThreadDispatcher.IsGameThread)
            {
                RefuseOffThread(call, key);
                return false;
            }
            int id = entity.Id;
            bool valid = id > 0 && entity.IsValid;
            return HasEntityCore(call, CoSaveEntityKind.Province, valid, id, key);
        }

        internal static void SetProvince<T>(Province entity, string key, T value)
        {
            const string call = "Province.Set";
            if (!GameThreadDispatcher.IsGameThread)
            {
                RefuseOffThread(call, key);
                return;
            }
            int id = entity.Id;
            bool valid = id > 0 && entity.IsValid;
            SetEntityCore(call, CoSaveEntityKind.Province, valid, id, key, value);
        }

        internal static T GetTitle<T>(Title entity, string key)
        {
            const string call = "Title.Get";
            if (!GameThreadDispatcher.IsGameThread)
            {
                RefuseOffThread(call, key);
                return default!;
            }
            int id = entity.Id;
            bool valid = id >= 0 && entity.IsValid;
            return GetEntityCore<T>(call, CoSaveEntityKind.Title, valid, id, key);
        }

        internal static bool TryGetTitle<T>(Title entity, string key, out T value)
        {
            const string call = "Title.TryGet";
            if (!GameThreadDispatcher.IsGameThread)
            {
                RefuseOffThread(call, key);
                value = default!;
                return false;
            }
            int id = entity.Id;
            bool valid = id >= 0 && entity.IsValid;
            return TryGetEntityCore(call, CoSaveEntityKind.Title, valid, id, key, out value);
        }

        internal static bool HasTitle(Title entity, string key)
        {
            const string call = "Title.Has";
            if (!GameThreadDispatcher.IsGameThread)
            {
                RefuseOffThread(call, key);
                return false;
            }
            int id = entity.Id;
            bool valid = id >= 0 && entity.IsValid;
            return HasEntityCore(call, CoSaveEntityKind.Title, valid, id, key);
        }

        internal static void SetTitle<T>(Title entity, string key, T value)
        {
            const string call = "Title.Set";
            if (!GameThreadDispatcher.IsGameThread)
            {
                RefuseOffThread(call, key);
                return;
            }
            int id = entity.Id;
            bool valid = id >= 0 && entity.IsValid;
            SetEntityCore(call, CoSaveEntityKind.Title, valid, id, key, value);
        }

        private static bool StoreIdValid(CoSaveEntityKind kind, int id) =>
            kind == CoSaveEntityKind.Title ? id >= 0 : id > 0;

        private static List<T> ScanIndexValues<T, TEntity>(string mod, string key, CoSaveEntityKind kind,
            CoSaveEntityResolver<TEntity> resolve)
            where TEntity : struct
        {
            var values = new List<T>();
            var logs = new List<string>();
            lock (Gate)
            {
                if (!Sections.TryGetValue(mod, out ModSection? section) ||
                    !section.Index[(int)kind].TryGetValue(key, out SortedSet<int>? ids))
                    return values;
                foreach (int id in ids)
                {
                    if (!resolve(id, out TEntity entity))
                        continue;
                    if (!section.Entities[(int)kind].TryGetValue(id, out Dictionary<string, Entry>? keys) ||
                        !keys.TryGetValue(key, out Entry? entry))
                        continue;
                    if (TryReadEntry(mod, entry, kind, id, key, out T value, out string? logLine))
                        values.Add(value);
                    if (logLine != null)
                        logs.Add(logLine);
                }
            }
            foreach (string line in logs)
                Say(line);
            return values;
        }

        private static List<(TEntity Entity, T Value)> ScanIndexPairs<T, TEntity>(string mod, string key,
            CoSaveEntityKind kind, CoSaveEntityResolver<TEntity> resolve)
            where TEntity : struct
        {
            var values = new List<(TEntity Entity, T Value)>();
            var logs = new List<string>();
            lock (Gate)
            {
                if (!Sections.TryGetValue(mod, out ModSection? section) ||
                    !section.Index[(int)kind].TryGetValue(key, out SortedSet<int>? ids))
                    return values;
                foreach (int id in ids)
                {
                    if (!resolve(id, out TEntity entity))
                        continue;
                    if (!section.Entities[(int)kind].TryGetValue(id, out Dictionary<string, Entry>? keys) ||
                        !keys.TryGetValue(key, out Entry? entry))
                        continue;
                    if (TryReadEntry(mod, entry, kind, id, key, out T value, out string? logLine))
                        values.Add((entity, value));
                    if (logLine != null)
                        logs.Add(logLine);
                }
            }
            foreach (string line in logs)
                Say(line);
            return values;
        }

        private static bool RequireCollection<TEntity>(IEnumerable<TEntity>? entities, string call, string? key)
        {
            if (entities is not null)
                return true;
            string shown = OneLine(key);
            SayOnce("collection|" + call + "|" + shown,
                $"co-save: {call}('{shown}') refused: the collection is null");
            return false;
        }

        internal static List<T> CollectValues<T, TEntity>(IEnumerable<TEntity> entities, string key,
            CoSaveEntityKind kind, string call, Func<TEntity, int> entityId, CoSaveEntityResolver<TEntity> resolve)
            where TEntity : struct
        {
            if (!RequireCollection<TEntity>(entities, call, key))
                return new List<T>();
            if (!GameThreadDispatcher.IsGameThread)
            {
                RefuseOffThread(call, key);
                return new List<T>();
            }
            if (!RequireMod(call, key, out string mod) || !KeyValid(key, call, out string k))
                return new List<T>();
            if (entities is IWorldEntitySet world && world.Kind == kind)
                return ScanIndexValues<T, TEntity>(mod, k, kind, resolve);

            var values = new List<T>();
            var logs = new List<string>();
            foreach (TEntity entity in entities)
            {
                int id = entityId(entity);
                if (!StoreIdValid(kind, id))
                    continue;
                T value = default!;
                string? logLine = null;
                bool yielded = false;
                lock (Gate)
                {
                    if (Sections.TryGetValue(mod, out ModSection? section) &&
                        section.Entities[(int)kind].TryGetValue(id, out Dictionary<string, Entry>? keys) &&
                        keys.TryGetValue(k, out Entry? entry))
                        yielded = TryReadEntry(mod, entry, kind, id, k, out value, out logLine);
                }
                if (logLine != null)
                    logs.Add(logLine);
                if (yielded)
                    values.Add(value);
            }
            foreach (string line in logs)
                Say(line);
            return values;
        }

        internal static List<T> CollectWorldValues<T, TEntity>(string key, CoSaveEntityKind kind, string call,
            CoSaveEntityResolver<TEntity> resolve)
            where TEntity : struct
        {
            if (!GameThreadDispatcher.IsGameThread)
            {
                RefuseOffThread(call, key);
                return new List<T>();
            }
            if (!RequireMod(call, key, out string mod) || !KeyValid(key, call, out string k))
                return new List<T>();
            return ScanIndexValues<T, TEntity>(mod, k, kind, resolve);
        }

        internal static List<(TEntity Entity, T Value)> CollectWorldPairs<T, TEntity>(string key,
            CoSaveEntityKind kind, string call, CoSaveEntityResolver<TEntity> resolve)
            where TEntity : struct
        {
            if (!GameThreadDispatcher.IsGameThread)
            {
                RefuseOffThread(call, key);
                return new List<(TEntity, T)>();
            }
            if (!RequireMod(call, key, out string mod) || !KeyValid(key, call, out string k))
                return new List<(TEntity, T)>();
            return ScanIndexPairs<T, TEntity>(mod, k, kind, resolve);
        }

        internal static List<(TEntity Entity, T Value)> CollectPairs<T, TEntity>(IEnumerable<TEntity> entities,
            string key, CoSaveEntityKind kind, string call, Func<TEntity, int> entityId,
            CoSaveEntityResolver<TEntity> resolve)
            where TEntity : struct
        {
            if (!RequireCollection<TEntity>(entities, call, key))
                return new List<(TEntity, T)>();
            if (!GameThreadDispatcher.IsGameThread)
            {
                RefuseOffThread(call, key);
                return new List<(TEntity, T)>();
            }
            if (!RequireMod(call, key, out string mod) || !KeyValid(key, call, out string k))
                return new List<(TEntity, T)>();
            if (entities is IWorldEntitySet world && world.Kind == kind)
                return ScanIndexPairs<T, TEntity>(mod, k, kind, resolve);

            var values = new List<(TEntity Entity, T Value)>();
            var logs = new List<string>();
            foreach (TEntity entity in entities)
            {
                int id = entityId(entity);
                if (!StoreIdValid(kind, id))
                    continue;
                T value = default!;
                string? logLine = null;
                bool yielded = false;
                lock (Gate)
                {
                    if (Sections.TryGetValue(mod, out ModSection? section) &&
                        section.Entities[(int)kind].TryGetValue(id, out Dictionary<string, Entry>? keys) &&
                        keys.TryGetValue(k, out Entry? entry))
                        yielded = TryReadEntry(mod, entry, kind, id, k, out value, out logLine);
                }
                if (logLine != null)
                    logs.Add(logLine);
                if (yielded)
                    values.Add((entity, value));
            }
            foreach (string line in logs)
                Say(line);
            return values;
        }
    }
}
