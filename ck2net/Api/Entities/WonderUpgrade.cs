using System;
using System.Collections.Generic;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of WonderUpgrade: the three embedded trigger clauses, the int-factor weighted block, the int-token flag list and the two named modifier blocks.</summary>
    public sealed partial class WonderUpgrade
    {
        public WonderUpgrade()
            : base("wonder_upgrade")
        {
        }

        internal const int kHandMembers = 7;

        /// <summary>The embedded trigger clause at +0x50 (key allow), installed through the DefinitionClause seam.</summary>
        public Func<Character, bool>? Allow { get; set; }

        /// <summary>The embedded trigger clause at +0xB0 (key potential), installed through the DefinitionClause seam.</summary>
        public Func<Character, bool>? Potential { get; set; }

        /// <summary>The embedded trigger clause at +0x110 (key active), installed through the DefinitionClause seam.</summary>
        public Func<Character, bool>? Active { get; set; }

        /// <summary>The int-factor weighted block at +0x170 (key ai_will_do): supplying a block replaces the parsed trigger, entries and factor wholesale.</summary>
        public ScoreBlock? AiWillDo { get; set; }

        /// <summary>The int-token flag list at +0x200 (key flags): interned token ids, deduplicated; create-only.</summary>
        public IList<string> Flags => List("flags");

        /// <summary>The embedded 0x398 modifier block at +0x218 (declaration keys use the local_modifier. prefix).</summary>
        public ModifierBlock LocalModifier => new ModifierBlock(Values, Set, "local_modifier.");

        /// <summary>The embedded 0x398 modifier block at +0x5b0 (declaration keys use the owner_modifier. prefix).</summary>
        public ModifierBlock OwnerModifier => new ModifierBlock(Values, Set, "owner_modifier.");
    }
}
