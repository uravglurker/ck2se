using System;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of ReligionGroup: the kind constructor and the name resolver.</summary>
    public sealed partial class ReligionGroup
    {
        public ReligionGroup()
            : base("religion_group")
        {
        }

        private nint _resolvedObject;
        private bool _resolved;

        private ReligionGroup(string name, nint resolvedObject)
            : this(name)
        {
            _resolvedObject = resolvedObject;
            _resolved = true;
        }

        /// <summary>Resolves a religion group by its script name, once, through the religion registry's group finder.</summary>
        public static ReligionGroup Get(string name)
        {
            ArgumentNullException.ThrowIfNull(name);
            if (!Ck2NetRuntime.ReligionNamed(name, Ck2NetRuntime.ReligionNameOfGroup,
                    out nint resolvedObject))
                return new ReligionGroup(name);
            return new ReligionGroup(name, resolvedObject);
        }

        /// <summary>Whether Get resolved this handle against the engine's registry.</summary>
        public bool IsValid => _resolved;

        /// <summary>Tier 3: the resolved engine object, or 0 for an unresolved handle.</summary>
        public IntPtr Pointer => (IntPtr)_resolvedObject;

        internal nint RawPointer => _resolvedObject;

        internal const int kHandMembers = 0;
    }
}
