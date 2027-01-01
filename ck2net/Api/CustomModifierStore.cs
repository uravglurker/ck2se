using System;
using System.Collections.Generic;

namespace Ck2Net.Api
{
    /// <summary>The custom-modifier store: the keys the mods declared at Configure (their shared base block and icon), each character's custom block with its co-save persistence and in-memory mirror, and the provider body that contributes base + custom per held key. The provider reads the mirror only, never the co-save; the mirror warms at the co-save load seam and on the first game-thread surface call.</summary>
    internal static class CustomModifierStore
    {
        /// <summary>The id of CK2NET's one internal modifier provider, registered under the first mod that declares a custom modifier.</summary>
        internal const string ProviderId = "ck2net_custom_modifier";

        private sealed class Declaration
        {
            internal Declaration(string key, string modId, int[] baseMilli, int icon)
            {
                Key = key;
                ModId = modId;
                BaseMilli = baseMilli;
                Icon = icon;
            }

            internal string Key { get; }

            internal string ModId { get; }

            internal int[] BaseMilli { get; }

            internal int Icon { get; }
        }

        private static readonly object Gate = new();
        private static readonly Dictionary<string, Declaration> Declared = new(StringComparer.Ordinal);
        private static readonly List<Declaration> Ordered = new();

        // Character id -> declared key -> the custom block's stored x1000 ints in slot order. An
        // entry is replaced, never written in place, so a reference taken under the lock stays
        // the value it was when it was read.
        private static readonly Dictionary<int, Dictionary<string, int[]>> Blocks = new();

        // True while the mirror holds every entry the attached co-save section holds.
        private static bool _warm = true;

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

        /// <summary>Records one custom-modifier declaration for the configuring mod: the shared base block the maker wrote and the icon. Answers the one refusal line, or null when the key was declared.</summary>
        internal static string? Declare(string key, ModifierBlock baseBlock, int icon)
        {
            string modId = Ck2NetRuntime.CurrentModId;
            if (modId.Length == 0)
                return $"ck2net: custom modifier '{key}' declared outside a mod's Configure - refused";

            var baseMilli = new int[ModifierBlock.SlotCount];
            baseBlock.CopyMilli(baseMilli);
            lock (Gate)
            {
                if (Declared.TryGetValue(key, out Declaration? existing))
                    return $"ck2net: mod '{modId}': custom modifier '{key}' is already declared (mod '{existing.ModId}') - duplicate refused";
                var declaration = new Declaration(key, modId, baseMilli, icon);
                Declared.Add(key, declaration);
                Ordered.Add(declaration);
            }
            return null;
        }

        /// <summary>Drops the declarations of a rejected Configure: its mod never configured, so its definitions and custom keys are gone.</summary>
        internal static void DiscardMod(string modId)
        {
            lock (Gate)
            {
                for (int index = Ordered.Count - 1; index >= 0; index -= 1)
                {
                    if (!string.Equals(Ordered[index].ModId, modId, StringComparison.Ordinal))
                        continue;
                    Declared.Remove(Ordered[index].Key);
                    Ordered.RemoveAt(index);
                }
            }
        }

        /// <summary>The provider body: for the character being recalculated, one (key, merged block) per custom key the character holds, in declaration order. Reads the in-memory mirror only, so it is safe on whichever thread recalculates the character.</summary>
        internal static IReadOnlyList<(string Name, ModifierBlock Block)> Contribute(Character character)
        {
            int id = character.Id;
            if (id <= 0)
                return Array.Empty<(string Name, ModifierBlock Block)>();
            var held = new List<(Declaration Declaration, int[] Custom)>();
            lock (Gate)
            {
                if (!Blocks.TryGetValue(id, out Dictionary<string, int[]>? blocks))
                    return Array.Empty<(string Name, ModifierBlock Block)>();
                foreach (Declaration declaration in Ordered)
                    if (blocks.TryGetValue(declaration.Key, out int[]? custom))
                        held.Add((declaration, custom));
            }
            if (held.Count == 0)
                return Array.Empty<(string Name, ModifierBlock Block)>();
            var contributions = new (string Name, ModifierBlock Block)[held.Count];
            for (int index = 0; index < held.Count; index += 1)
            {
                (Declaration declaration, int[] custom) = held[index];
                contributions[index] = (declaration.Key, new ModifierBlock(Merge(declaration.BaseMilli, custom)));
            }
            return contributions;
        }

        /// <summary>Additive merge in the engine's x1000 ints: a slot the custom block does not set holds 0, so the base stands; a 0 custom cannot cancel a base value. 0x1401B9300#L221-L399</summary>
        private static int[] Merge(int[] baseMilli, int[] customMilli)
        {
            var merged = new int[ModifierBlock.SlotCount];
            for (int slot = 0; slot < merged.Length; slot += 1)
                merged[slot] = unchecked(baseMilli[slot] + customMilli[slot]);
            return merged;
        }

        /// <summary>Replaces the character's custom block for the declared key with a fresh block the body writes, then requests the recalculation.</summary>
        internal static bool Set(Character character, string? key, Action<ModifierBlock>? body)
        {
            ArgumentNullException.ThrowIfNull(body);
            if (!Admit("SetCustomModifier", character, key, out int id, out Declaration declaration))
                return false;
            var block = new ModifierBlock();
            body(block);
            int[] custom = Capture(block);
            lock (Gate)
                Install(id, declaration.Key, custom);
            CoSave.SystemSetCharacter("Character.SetCustomModifier", id, declaration.Key, custom);
            character.InvalidateModifiers();
            return true;
        }

        /// <summary>Hands the character's stored custom block for the declared key to the body and stores the mutated block: every slot the body does not write keeps its previous value. False, with no change and no line, when the character holds no custom block for the key.</summary>
        internal static bool Change(Character character, string? key, Action<ModifierBlock>? body)
        {
            ArgumentNullException.ThrowIfNull(body);
            if (!Admit("ChangeCustomModifier", character, key, out int id, out Declaration declaration))
                return false;
            int[]? current;
            lock (Gate)
            {
                current = Blocks.TryGetValue(id, out Dictionary<string, int[]>? blocks) &&
                          blocks.TryGetValue(declaration.Key, out int[]? stored)
                    ? stored
                    : null;
            }
            if (current == null)
                return false;
            var block = new ModifierBlock(current);
            body(block);
            int[] changed = Capture(block);
            lock (Gate)
                Install(id, declaration.Key, changed);
            CoSave.SystemSetCharacter("Character.ChangeCustomModifier", id, declaration.Key, changed);
            character.InvalidateModifiers();
            return true;
        }

        /// <summary>Drops the character's custom block for the declared key. True when one was stored; false, with no change and no line, when there was none.</summary>
        internal static bool Remove(Character character, string? key)
        {
            if (!Admit("RemoveCustomModifier", character, key, out int id, out Declaration declaration))
                return false;
            bool removed;
            lock (Gate)
            {
                removed = Blocks.TryGetValue(id, out Dictionary<string, int[]>? blocks) &&
                          blocks.Remove(declaration.Key);
                if (removed && blocks != null && blocks.Count == 0)
                    Blocks.Remove(id);
            }
            if (!removed)
                return false;
            CoSave.SystemRemoveCharacter("Character.RemoveCustomModifier", id, declaration.Key);
            character.InvalidateModifiers();
            return true;
        }

        /// <summary>True when the character holds a custom block for the declared key.</summary>
        internal static bool Has(Character character, string? key)
        {
            if (!Admit("HasCustomModifier", character, key, out int id, out Declaration declaration))
                return false;
            lock (Gate)
                return Blocks.TryGetValue(id, out Dictionary<string, int[]>? blocks) &&
                    blocks.ContainsKey(declaration.Key);
        }

        /// <summary>The refusal rules every surface call shares: a declared key, the game thread and a live character handle. A refusal logs one line (deduped).</summary>
        private static bool Admit(string call, Character character, string? key, out int id,
            out Declaration declaration)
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
            lock (Gate)
            {
                if (!Declared.TryGetValue(key!, out Declaration? found))
                {
                    RefuseOnce("undeclared|" + call + "|" + key,
                        $"ck2net: custom modifier '{key}' is not declared - {call} refused");
                    return false;
                }
                declaration = found;
            }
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

        private static int[] Capture(ModifierBlock block)
        {
            var milli = new int[ModifierBlock.SlotCount];
            block.CopyMilli(milli);
            return milli;
        }

        private static void Install(int id, string key, int[] custom)
        {
            if (!Blocks.TryGetValue(id, out Dictionary<string, int[]>? blocks))
            {
                blocks = new Dictionary<string, int[]>(StringComparer.Ordinal);
                Blocks[id] = blocks;
            }
            blocks[key] = custom;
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
                Blocks.Clear();
                _warm = true;
            }
        }

        /// <summary>The co-save load seam: the attached sections replaced the store, so the mirror is rebuilt from the loaded custom blocks. The provider reads the mirror, and the warm runs on the load's own thread, so a loaded character's custom modifiers contribute from the first recalculation after the load. Off the game thread the mirror stays cold and the next game-thread surface call warms it.</summary>
        internal static void Loaded()
        {
            lock (Gate)
            {
                Blocks.Clear();
                _warm = false;
            }
            Warm();
        }

        /// <summary>Reads every loaded custom block from the attached co-save section into the mirror. Game-thread only: off the game thread it does nothing and leaves the mirror cold.</summary>
        internal static void Warm()
        {
            if (!GameThreadDispatcher.IsGameThread)
                return;
            List<(int Id, string Key, int[] Value)> entries =
                CoSave.SystemCharacterEntries<int[]>("Character.CustomModifierWarm");
            lock (Gate)
            {
                Blocks.Clear();
                foreach ((int id, string key, int[] value) in entries)
                {
                    if (value == null || value.Length != ModifierBlock.SlotCount)
                    {
                        RefuseOnce("shape|" + id + "|" + key,
                            $"ck2net: custom modifier '{key}' of character {id} was stored with a block of " +
                            (value == null ? 0 : value.Length) + " slots instead of " +
                            ModifierBlock.SlotCount + " - skipped");
                        continue;
                    }
                    Install(id, key, value);
                }
                _warm = true;
            }
        }
    }
}
