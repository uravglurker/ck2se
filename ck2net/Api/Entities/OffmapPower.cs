using System;
using System.Collections.Generic;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of OffmapPower: the create-only policy/status token lists and the four embedded trigger clauses. The nested holder_succession/temple_names/icon_triggers/buttons/monthly_currency_gain lists, coa_religion and the resolved title/government pointers stay refused first cut.</summary>
    public sealed partial class OffmapPower
    {
        public OffmapPower()
            : base("offmap_power")
        {
        }

        internal const int kHandMembers = 6;

        /// <summary>The int-token policy list at +0x2B8 (key policies): interned name tokens, deduplicated; create-only.</summary>
        public IList<string> Policies => List("policies");

        /// <summary>The int-token status list at +0x2D0 (key statuses): interned name tokens, deduplicated; create-only.</summary>
        public IList<string> Statuses => List("statuses");

        /// <summary>The embedded trigger clause at +0x2E8 (key diplomatic_range), installed through the DefinitionClause seam.</summary>
        public Func<Character, bool>? DiplomaticRange { get; set; }

        /// <summary>The embedded trigger clause at +0x348 (key tribute_decisions_trigger), installed through the DefinitionClause seam.</summary>
        public Func<Character, bool>? TributeDecisionsTrigger { get; set; }

        /// <summary>The embedded trigger clause at +0x3A8 (key boon_decisions_trigger), installed through the DefinitionClause seam.</summary>
        public Func<Character, bool>? BoonDecisionsTrigger { get; set; }

        /// <summary>The embedded trigger clause at +0x408 (key display_trigger), installed through the DefinitionClause seam.</summary>
        public Func<Character, bool>? DisplayTrigger { get; set; }
    }
}
