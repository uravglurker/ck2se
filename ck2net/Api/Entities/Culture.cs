using System;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of Culture: the kind constructor, any definition relationship, and the resolver a body uses to name a culture once.</summary>
    public sealed partial class Culture
    {
        public Culture()
            : base("culture")
        {
        }

        private nint _resolvedObject;
        private bool _resolved;

        private Culture(string name, nint resolvedObject)
            : this(name)
        {
            _resolvedObject = resolvedObject;
            _resolved = true;
        }

        /// <summary>Resolves a culture by its script name, once, through the culture registry's own finder - the one culture = greek resolves through.</summary>
        public static Culture Get(string name)
        {
            ArgumentNullException.ThrowIfNull(name);
            if (!Ck2NetRuntime.CultureNamed(name, out nint resolvedObject))
                return new Culture(name);
            return new Culture(name, resolvedObject);
        }

        /// <summary>Whether Get resolved this handle against the engine's registry.</summary>
        public bool IsValid => _resolved;

        /// <summary>Tier 3: the resolved engine object, or 0 for an unresolved handle.</summary>
        public IntPtr Pointer => (IntPtr)_resolvedObject;

        internal nint RawPointer => _resolvedObject;

        internal const int kHandMembers = 0;
    }
}
