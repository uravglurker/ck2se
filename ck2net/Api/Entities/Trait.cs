using System;
using System.Collections.Generic;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of Trait: the content constructor, the potential clause and opposites list, and the resolver a body uses to name a trait once.</summary>
    public sealed partial class Trait
    {
        public Trait()
            : base("trait")
        {
        }

        /// <summary>Content declaration constructor. The ordinal is assigned by the engine (the next
        /// index in the trait vector); the 0 here is a placeholder because Id and Ordinal are unused
        /// while IsValid is false. Set Order on every declaration - a trait is saved by ordinal.</summary>
        public Trait(string name)
            : this(name, 0)
        {
        }

        private nint _resolvedObject;
        private bool _resolved;

        private Trait(string name, int id, nint resolvedObject)
            : this(name, id)
        {
            _resolvedObject = resolvedObject;
            _resolved = true;
        }

        /// <summary>Resolves a trait by its script name, once.</summary>
        public static Trait Get(string name)
        {
            ArgumentNullException.ThrowIfNull(name);
            if (!Ck2NetRuntime.TraitNamed(name, out int id, out nint resolvedObject))
                return new Trait(name, -1);
            return new Trait(name, id, resolvedObject);
        }

        /// <summary>Whether Get resolved this handle against the engine's registry.</summary>
        public bool IsValid => _resolved;

        /// <summary>The engine's trait id, the u32 at trait+0xe8c - the same number Ordinal carries, because a trait is saved by its ordinal. -1 for an unresolved handle.</summary>
        public int Id => _resolved ? Ordinal : -1;

        /// <summary>Tier 3: the resolved engine object, or 0 for an unresolved handle.</summary>
        public IntPtr Pointer => (IntPtr)_resolvedObject;

        /// <summary>The embedded potential trigger at +0xf38 (key potential, token 0x2aa1). It gates
        /// whether the trait can be added to a character; the body runs with a Character scope.</summary>
        public Func<Character, bool>? Potential { get; set; }

        /// <summary>How the potential body combines with an existing trait's parsed potential:
        /// Attach (the default) ANDs with the original children; Replace destroys them first.</summary>
        public ClauseInstall PotentialInstall { get; set; } = ClauseInstall.Attach;

        /// <summary>Opposite trait names (+0xe08 linked list of 0x38-byte nodes). The finaliser
        /// resolves each name to the opposite trait id in the derived +0xe38 vector and frees the
        /// list. Create-only: a shipped trait's opposites are already resolved at load.</summary>
        public IList<string>? Opposites
        {
            get => GetBag<IList<string>?>("opposites", null);
            set => Set("opposites", value is null ? null : System.Linq.Enumerable.ToArray(value));
        }

        internal const int kHandMembers = 2;
    }
}
