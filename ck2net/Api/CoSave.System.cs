using System;
using System.Collections.Generic;

namespace Ck2Net.Api
{
    /// <summary>CK2NET's own section of the co-save: the per-character custom-modifier blocks (CustomModifierStore). It is not a mod's section, so no calling mod is needed, and its name is reserved (RequireMod refuses a mod id that claims it). The caller applies the game-thread and handle rules; these touch the section only.</summary>
    internal static partial class CoSave
    {
        internal const string SystemSection = "ck2net.custom_modifier";

        internal static bool SystemTryGetCharacter<T>(string call, int id, string key, out T value)
        {
            value = default!;
            if (!KeyValid(key, call, out string k))
                return false;
            string? logLine = null;
            bool yielded = false;
            lock (Gate)
            {
                if (Sections.TryGetValue(SystemSection, out ModSection? section) &&
                    section.Entities[(int)CoSaveEntityKind.Character].TryGetValue(id,
                        out Dictionary<string, Entry>? keys) &&
                    keys.TryGetValue(k, out Entry? entry))
                    yielded = TryReadEntry(SystemSection, entry, CoSaveEntityKind.Character, id, k,
                        out value, out logLine);
            }
            if (logLine != null)
                Say(logLine);
            return yielded;
        }

        internal static bool SystemHasCharacter(string call, int id, string key)
        {
            if (!KeyValid(key, call, out string k))
                return false;
            lock (Gate)
                return Sections.TryGetValue(SystemSection, out ModSection? section) &&
                    section.Entities[(int)CoSaveEntityKind.Character].TryGetValue(id,
                        out Dictionary<string, Entry>? keys) &&
                    keys.ContainsKey(k);
        }

        internal static void SystemSetCharacter<T>(string call, int id, string key, T value)
        {
            if (!KeyValid(key, call, out string k))
                return;
            lock (Gate)
            {
                ModSection section = SectionFor(SystemSection);
                if (!section.Entities[(int)CoSaveEntityKind.Character].TryGetValue(id,
                        out Dictionary<string, Entry>? keys))
                {
                    keys = new Dictionary<string, Entry>(StringComparer.Ordinal);
                    section.Entities[(int)CoSaveEntityKind.Character][id] = keys;
                }
                keys[k] = new Entry
                {
                    State = EntryState.Live,
                    DeclaredType = typeof(T),
                    Live = value,
                };
                if (!section.Index[(int)CoSaveEntityKind.Character].TryGetValue(k,
                        out SortedSet<int>? ids))
                {
                    ids = new SortedSet<int>();
                    section.Index[(int)CoSaveEntityKind.Character][k] = ids;
                }
                ids.Add(id);
            }
        }

        internal static bool SystemRemoveCharacter(string call, int id, string key)
        {
            if (!KeyValid(key, call, out string k))
                return false;
            lock (Gate)
            {
                if (!Sections.TryGetValue(SystemSection, out ModSection? section))
                    return false;
                if (!section.Entities[(int)CoSaveEntityKind.Character].TryGetValue(id,
                        out Dictionary<string, Entry>? keys) || !keys.Remove(k))
                    return false;
                if (keys.Count == 0)
                    section.Entities[(int)CoSaveEntityKind.Character].Remove(id);
                if (section.Index[(int)CoSaveEntityKind.Character].TryGetValue(k,
                        out SortedSet<int>? ids))
                {
                    ids.Remove(id);
                    if (ids.Count == 0)
                        section.Index[(int)CoSaveEntityKind.Character].Remove(k);
                }
                if (section.Global.Count == 0 &&
                    section.Entities[(int)CoSaveEntityKind.Character].Count == 0 &&
                    section.Entities[(int)CoSaveEntityKind.Province].Count == 0 &&
                    section.Entities[(int)CoSaveEntityKind.Title].Count == 0)
                    Sections.Remove(SystemSection);
                return true;
            }
        }

        /// <summary>Every character entry of the section read as T, in id order: the mirror warm after a load.</summary>
        internal static List<(int Id, string Key, T Value)> SystemCharacterEntries<T>(string call)
        {
            var entries = new List<(int Id, string Key, T Value)>();
            var logs = new List<string>();
            lock (Gate)
            {
                if (!Sections.TryGetValue(SystemSection, out ModSection? section))
                    return entries;
                Dictionary<int, Dictionary<string, Entry>> characters =
                    section.Entities[(int)CoSaveEntityKind.Character];
                var characterIds = new List<int>(characters.Keys);
                characterIds.Sort();
                foreach (int id in characterIds)
                {
                    Dictionary<string, Entry> keys = characters[id];
                    var keyNames = new List<string>(keys.Keys);
                    keyNames.Sort(StringComparer.Ordinal);
                    foreach (string key in keyNames)
                    {
                        if (TryReadEntry(SystemSection, keys[key], CoSaveEntityKind.Character, id, key,
                                out T value, out string? logLine))
                            entries.Add((id, key, value));
                        if (logLine != null)
                            logs.Add(logLine);
                    }
                }
            }
            foreach (string line in logs)
                Say(line);
            return entries;
        }
    }
}
