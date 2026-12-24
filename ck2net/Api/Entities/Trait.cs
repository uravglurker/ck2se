using System;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of Trait: the kind constructor, any definition relationship, and the resolver a body uses to name a trait once.</summary>
    public sealed partial class Trait
    {
        public Trait()
            : base("trait")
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

        internal const int kHandMembers = 0;
    }
}
