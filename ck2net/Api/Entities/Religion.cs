using System;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of Religion: the kind constructor, the five embedded modifier blocks and the resolver a body uses to name a religion once.</summary>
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

        internal const int kHandMembers = 5;

        /// <summary>The embedded 0x420 province modifier block at +0x338 (keys recorded under province.).</summary>
        public ModifierBlock ProvinceModifiers => new ModifierBlock(Values, Set, "province.");

        /// <summary>The embedded 0x420 character modifier block at +0x758 (keys recorded under character.).</summary>
        public ModifierBlock CharacterModifiers => new ModifierBlock(Values, Set, "character.");

        /// <summary>The embedded 0x420 unit_modifier block at +0xbb8 (keys recorded under unit_modifier.).</summary>
        public ModifierBlock UnitModifiers => new ModifierBlock(Values, Set, "unit_modifier.");

        /// <summary>The embedded 0x420 unit_home_modifier block at +0xfd8 (keys recorded under unit_home_modifier.).</summary>
        public ModifierBlock UnitHomeModifiers => new ModifierBlock(Values, Set, "unit_home_modifier.");

        /// <summary>The embedded 0x420 character_modifier block at +0x13f8 (keys recorded under character_modifier.).</summary>
        public ModifierBlock CharacterModifier => new ModifierBlock(Values, Set, "character_modifier.");
    }
}
