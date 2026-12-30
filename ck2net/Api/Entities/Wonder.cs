using System;
using System.Collections.Generic;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of Wonder: the two embedded trigger clauses, the int-token flag list and the upgrade name list. Stage and background_overrides are refused first cut.</summary>
    public sealed partial class Wonder
    {
        public Wonder()
            : base("wonder")
        {
        }

        internal const int kHandMembers = 4;

        /// <summary>The embedded trigger clause at +0x58 (key potential), installed through the DefinitionClause seam.</summary>
        public Func<Character, bool>? Potential { get; set; }

        /// <summary>The embedded trigger clause at +0x128 (key active), installed through the DefinitionClause seam.</summary>
        public Func<Character, bool>? Active { get; set; }

        /// <summary>The int-token flag list at +0x110 (key flags): interned token ids, deduplicated; create-only.</summary>
        public IList<string> Flags => List("flags");

        /// <summary>The wonder_upgrade name list at +0xB8 (key available_upgrades): resolved against the wonder_upgrade registry; a miss stores the sentinel; create-only and requires wonder_upgrades.</summary>
        public IList<string> AvailableUpgrades => List("available_upgrades");
    }
}
