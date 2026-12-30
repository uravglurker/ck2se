using System;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of CultureGroup: the kind constructor and the name resolver.</summary>
    public sealed partial class CultureGroup
    {
        public CultureGroup()
            : base("culture_group")
        {
        }

        private nint _resolvedObject;
        private bool _resolved;

        private CultureGroup(string name, nint resolvedObject)
            : this(name)
        {
            _resolvedObject = resolvedObject;
            _resolved = true;
        }

        /// <summary>Resolves a culture group by its script name, once, through the culture registry's group finder.</summary>
        public static CultureGroup Get(string name)
        {
            ArgumentNullException.ThrowIfNull(name);
            if (!Ck2NetRuntime.CultureGroupNamed(name, out nint resolvedObject))
                return new CultureGroup(name);
            return new CultureGroup(name, resolvedObject);
        }

        /// <summary>Whether Get resolved this handle against the engine's registry.</summary>
        public bool IsValid => _resolved;

        /// <summary>Tier 3: the resolved engine object, or 0 for an unresolved handle.</summary>
        public IntPtr Pointer => (IntPtr)_resolvedObject;

        internal nint RawPointer => _resolvedObject;

        internal const int kHandMembers = 0;
    }
}
