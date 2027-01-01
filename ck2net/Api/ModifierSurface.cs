using System;
using System.Collections.Generic;

namespace Ck2Net.Api
{
    /// <summary>Declaration bookkeeping shared by CK2NET's two modifier surfaces (CustomModifierStore and DynamicModifierStore): one key is declared as one surface, both surfaces' declarations keep one order, and CK2NET registers one internal modifier provider for both. The provider reads the stores' in-memory mirrors, never the co-save.</summary>
    internal static class ModifierSurface
    {
        /// <summary>The id of CK2NET's one internal modifier provider, registered under the first mod that declares a custom or a dynamic modifier.</summary>
        internal const string ProviderId = "ck2net_custom_modifier";

        internal enum SurfaceKind
        {
            Custom,
            Dynamic,
        }

        internal sealed class Declaration
        {
            internal Declaration(string key, string modId, SurfaceKind surface)
            {
                Key = key;
                ModId = modId;
                Surface = surface;
            }

            internal string Key { get; }

            internal string ModId { get; }

            internal SurfaceKind Surface { get; }

            // Custom: the shared base block's stored x1000 ints in slot order.
            internal int[]? BaseMilli { get; init; }

            // Custom: the tooltip icon copied onto the declared definition.
            internal int Icon { get; init; }

            // Dynamic: one slot lambda per built-in slot; null leaves the slot unset.
            internal Func<Character, float>?[]? Slots { get; init; }
        }

        // Configure is the only writer; the per-character mirrors keep their own store locks.
        private static readonly object Gate = new();
        private static readonly Dictionary<string, Declaration> Declared = new(StringComparer.Ordinal);
        private static readonly List<Declaration> Ordered = new();

        private static string SurfaceName(SurfaceKind surface) =>
            surface == SurfaceKind.Custom ? "custom" : "dynamic";

        /// <summary>Records one custom-modifier declaration for the configuring mod: answers the one refusal line, or null when the key was declared.</summary>
        internal static string? DeclareCustom(string modId, string key, int[] baseMilli, int icon)
        {
            lock (Gate)
            {
                string? refusal = Reserve(key, SurfaceKind.Custom, modId);
                if (refusal != null)
                    return refusal;
                var declaration = new Declaration(key, modId, SurfaceKind.Custom)
                {
                    BaseMilli = baseMilli,
                    Icon = icon,
                };
                Declared.Add(key, declaration);
                Ordered.Add(declaration);
                return null;
            }
        }

        /// <summary>Records one dynamic-modifier declaration for the configuring mod: answers the one refusal line, or null when the key was declared.</summary>
        internal static string? DeclareDynamic(string modId, string key, Func<Character, float>?[] slots)
        {
            lock (Gate)
            {
                string? refusal = Reserve(key, SurfaceKind.Dynamic, modId);
                if (refusal != null)
                    return refusal;
                var declaration = new Declaration(key, modId, SurfaceKind.Dynamic)
                {
                    Slots = slots,
                };
                Declared.Add(key, declaration);
                Ordered.Add(declaration);
                return null;
            }
        }

        // Under Gate: a key is declared once per process, whichever surface claims it.
        private static string? Reserve(string key, SurfaceKind surface, string modId)
        {
            if (!Declared.TryGetValue(key, out Declaration? existing))
                return null;
            string kind = SurfaceName(surface);
            if (existing.Surface == surface)
                return $"ck2net: mod '{modId}': {kind} modifier '{key}' is already declared (mod '{existing.ModId}') - duplicate refused";
            return $"ck2net: mod '{modId}': {kind} modifier '{key}' is already declared as a {SurfaceName(existing.Surface)} modifier (mod '{existing.ModId}') - duplicate refused";
        }

        /// <summary>Drops every declaration of a rejected Configure, on both surfaces.</summary>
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

        /// <summary>The declaration of key when it was declared for surface, or null (also for a key declared for the other surface).</summary>
        internal static Declaration? Find(string key, SurfaceKind surface)
        {
            lock (Gate)
                return Declared.TryGetValue(key, out Declaration? declaration) && declaration.Surface == surface
                    ? declaration
                    : null;
        }

        /// <summary>The declarations of both surfaces in Configure order, a snapshot the provider walks without holding Gate.</summary>
        private static List<Declaration>? OrderedDeclarations()
        {
            lock (Gate)
                return Ordered.Count == 0 ? null : new List<Declaration>(Ordered);
        }

        /// <summary>The provider body: for the character being recalculated, one contribution per held custom key (base + custom) and per present dynamic key (the slot lambdas evaluated for that character), in declaration order across both surfaces. Reads the in-memory mirrors only, so it is safe on whichever thread recalculates the character.</summary>
        internal static IReadOnlyList<(string Name, ModifierBlock Block)> Contribute(Character character)
        {
            int id = character.Id;
            if (id <= 0)
                return Array.Empty<(string Name, ModifierBlock Block)>();
            List<Declaration>? declarations = OrderedDeclarations();
            if (declarations == null)
                return Array.Empty<(string Name, ModifierBlock Block)>();
            List<(string Name, ModifierBlock Block)>? contributions = null;
            foreach (Declaration declaration in declarations)
            {
                ModifierBlock? block = declaration.Surface == SurfaceKind.Custom
                    ? CustomModifierStore.MergedBlock(id, declaration)
                    : DynamicModifierStore.EvaluatedBlock(character, id, declaration);
                if (block == null)
                    continue;
                contributions ??= new List<(string Name, ModifierBlock Block)>(declarations.Count);
                contributions.Add((declaration.Key, block));
            }
            return contributions ??
                (IReadOnlyList<(string Name, ModifierBlock Block)>)Array.Empty<(string Name, ModifierBlock Block)>();
        }
    }
}
