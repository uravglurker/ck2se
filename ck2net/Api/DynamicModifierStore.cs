using System;
using System.Collections.Generic;

namespace Ck2Net.Api
{
    /// <summary>The dynamic-modifier store: each character's presence with its co-save persistence and in-memory mirror, and the per-character evaluation the provider contributes per present key. The declarations themselves live in ModifierSurface. The provider reads the mirror only, never the co-save; the mirror warms at the co-save load seam and on the first game-thread surface call.</summary>
    internal static class DynamicModifierStore
    {
        // Character id -> the declared dynamic keys the character holds.
        private static readonly Dictionary<int, HashSet<string>> Presence = new();

        // True while the mirror holds every entry the attached co-save section holds.
        private static bool _warm = true;

        private static readonly object Gate = new();
        private static readonly HashSet<string> RefusalsReported = new(StringComparer.Ordinal);

        private static void RefuseOnce(string onceKey, string line)
        {
            lock (RefusalsReported)
            {
                if (!RefusalsReported.Add(onceKey))
                    return;
            }
            Ck2NetRuntime.WriteWarning(line);
        }

        /// <summary>Records one dynamic-modifier declaration for the configuring mod: the key and the slot lambdas. Answers the one refusal line, or null when the key was declared.</summary>
        internal static string? Declare(string key, Func<Character, float>?[] slots)
        {
            string modId = Ck2NetRuntime.CurrentModId;
            if (modId.Length == 0)
                return $"ck2net: dynamic modifier '{key}' declared outside a mod's Configure - refused";
            return ModifierSurface.DeclareDynamic(modId, key, slots);
        }

        /// <summary>Evaluates a dynamic declaration's slot lambdas for the character into one block in the engine's x1000 ints, or null when the character holds no presence for the key. A lambda that throws contributes 0 for its slot and logs one line per key and slot.</summary>
        internal static ModifierBlock? EvaluatedBlock(Character character, int id,
            ModifierSurface.Declaration declaration)
        {
            lock (Gate)
            {
                if (!Presence.TryGetValue(id, out HashSet<string>? keys) || !keys.Contains(declaration.Key))
                    return null;
            }
            var milli = new int[ModifierBlock.SlotCount];
            Func<Character, float>?[] slots = declaration.Slots!;
            for (int slot = 0; slot < slots.Length; slot += 1)
            {
                Func<Character, float>? lambda = slots[slot];
                if (lambda == null)
                    continue;
                try
                {
                    float value = lambda(character);
                    if (value != 0f)
                        milli[slot] = ScriptUnits.ToMilliUnits(value);
                }
                catch (Exception exception)
                {
                    ReportSlotThrow(declaration.Key, slot, id, exception);
                }
            }
            return new ModifierBlock(milli);
        }

        private static void ReportSlotThrow(string key, int slot, int characterId, Exception exception)
        {
            string script = DynamicModifierBlock.SlotScripts[slot];
            lock (RefusalsReported)
            {
                if (!RefusalsReported.Add("throw|" + key + "|" + script))
                    return;
            }
            Ck2NetRuntime.WriteWarning(
                $"ck2net: dynamic modifier '{key}' slot '{script}' threw at character {characterId}: " +
                $"{exception.GetType().Name}: {CoSave.OneLine(exception.Message)} - the slot contributes 0");
        }

        /// <summary>Records the character's presence for the declared dynamic key, then requests the recalculation. True when presence was newly added; false, with no change and no line, when it was already present.</summary>
        internal static bool Add(Character character, string? key)
        {
            if (!Admit("AddDynamicModifier", character, key, out int id, out ModifierSurface.Declaration declaration))
                return false;
            bool added;
            lock (Gate)
            {
                if (!Presence.TryGetValue(id, out HashSet<string>? keys))
                {
                    keys = new HashSet<string>(StringComparer.Ordinal);
                    Presence[id] = keys;
                }
                added = keys.Add(declaration.Key);
            }
            if (!added)
                return false;
            CoSave.SystemSetCharacter(CoSave.DynamicModifierSection, "Character.AddDynamicModifier", id,
                declaration.Key, true);
            character.InvalidateModifiers();
            return true;
        }

        /// <summary>Clears the character's presence for the declared dynamic key, then requests the recalculation. True when presence was present and removed; false, with no change and no line, when it was not present.</summary>
        internal static bool Remove(Character character, string? key)
        {
            if (!Admit("RemoveDynamicModifier", character, key, out int id, out ModifierSurface.Declaration declaration))
                return false;
            bool removed;
            lock (Gate)
            {
                removed = Presence.TryGetValue(id, out HashSet<string>? keys) &&
                          keys.Remove(declaration.Key);
                if (removed && keys != null && keys.Count == 0)
                    Presence.Remove(id);
            }
            if (!removed)
                return false;
            CoSave.SystemRemoveCharacter(CoSave.DynamicModifierSection, "Character.RemoveDynamicModifier", id,
                declaration.Key);
            character.InvalidateModifiers();
            return true;
        }

        /// <summary>True when the character holds presence for the declared dynamic key.</summary>
        internal static bool Has(Character character, string? key)
        {
            if (!Admit("HasDynamicModifier", character, key, out int id, out ModifierSurface.Declaration declaration))
                return false;
            lock (Gate)
                return Presence.TryGetValue(id, out HashSet<string>? keys) &&
                    keys.Contains(declaration.Key);
        }

        /// <summary>The refusal rules every surface call shares: a declared key, the game thread and a live character handle. A refusal logs one line (deduped).</summary>
        private static bool Admit(string call, Character character, string? key, out int id,
            out ModifierSurface.Declaration declaration)
        {
            id = 0;
            declaration = null!;
            if (string.IsNullOrEmpty(key))
            {
                RefuseOnce("key|" + call, $"ck2net: {call} refused: the key is empty");
                return false;
            }
            if (!GameThreadDispatcher.IsGameThread)
            {
                RefuseOnce("offthread|" + call + "|" + key,
                    $"ck2net: {call}('{key}') refused: not on the game thread");
                return false;
            }
            ModifierSurface.Declaration? found =
                ModifierSurface.Find(key!, ModifierSurface.SurfaceKind.Dynamic);
            if (found == null)
            {
                RefuseOnce("undeclared|" + call + "|" + key,
                    $"ck2net: dynamic modifier '{key}' is not declared - {call} refused");
                return false;
            }
            declaration = found;
            int characterId = character.Id;
            if (characterId <= 0 || !character.IsValid)
            {
                RefuseOnce("handle|" + call + "|" + key,
                    $"ck2net: {call}('{key}') refused: the character handle is empty or invalid");
                return false;
            }
            EnsureWarm();
            id = characterId;
            return true;
        }

        private static void EnsureWarm()
        {
            bool warm;
            lock (Gate)
                warm = _warm;
            if (!warm)
                Warm();
        }

        /// <summary>The session reset and the start of a load: the attached sections are empty, so an empty mirror is current.</summary>
        internal static void Reset()
        {
            lock (Gate)
            {
                Presence.Clear();
                _warm = true;
            }
        }

        /// <summary>The co-save load seam: the attached sections replaced the store, so the mirror is rebuilt from the loaded presence. The provider reads the mirror, and the warm runs on the load's own thread, so a loaded character's dynamic modifiers contribute from the first recalculation after the load. Off the game thread the mirror stays cold and the next game-thread surface call warms it.</summary>
        internal static void Loaded()
        {
            lock (Gate)
            {
                Presence.Clear();
                _warm = false;
            }
            Warm();
        }

        /// <summary>Reads every loaded dynamic presence from the attached co-save section into the mirror. Game-thread only: off the game thread it does nothing and leaves the mirror cold.</summary>
        internal static void Warm()
        {
            if (!GameThreadDispatcher.IsGameThread)
                return;
            List<(int Id, string Key, bool Value)> entries =
                CoSave.SystemCharacterEntries<bool>(CoSave.DynamicModifierSection, "Character.DynamicModifierWarm");
            lock (Gate)
            {
                Presence.Clear();
                foreach ((int id, string key, bool value) in entries)
                {
                    if (!value)
                        continue;
                    if (!Presence.TryGetValue(id, out HashSet<string>? keys))
                    {
                        keys = new HashSet<string>(StringComparer.Ordinal);
                        Presence[id] = keys;
                    }
                    keys.Add(key);
                }
                _warm = true;
            }
        }
    }
}
