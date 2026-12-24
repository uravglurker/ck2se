using System;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of Religion: the kind constructor, any definition relationship, and the resolver a body uses to name a religion once.</summary>
    public sealed partial class Religion
    {
        public Religion()
            : base("religion")
        {
        }

        private nint _resolvedObject;
        private int _resolvedId = -1;
        private bool _resolved;

        private Religion(string name, nint resolvedObject, int id)
            : this(name)
        {
            _resolvedObject = resolvedObject;
            _resolvedId = id;
            _resolved = true;
        }

        /// <summary>Resolves a religion by its script name, once, through the religion registry's own finder - the one religion = catholic resolves through.</summary>
        public static Religion Get(string name)
        {
            ArgumentNullException.ThrowIfNull(name);
            if (!Ck2NetRuntime.ReligionNamed(name, Ck2NetRuntime.ReligionNameOfReligion,
                    out nint resolvedObject))
                return new Religion(name);
            return new Religion(name, resolvedObject, Ck2NetRuntime.ReligionId(resolvedObject));
        }

        /// <summary>Whether Get resolved this handle against the engine's registry.</summary>
        public bool IsValid => _resolved;

        /// <summary>The religion's ordinal in the registry's flat list - the int at religion+0x100, the same number Id carries.</summary>
        public int Id => _resolved ? _resolvedId : -1;

        /// <summary>Tier 3: the resolved engine object, or 0 for an unresolved handle.</summary>
        public IntPtr Pointer => (IntPtr)_resolvedObject;

        internal nint RawPointer => _resolvedObject;

        internal const int kHandMembers = 0;
    }
}
