using System;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of RetinueSubunit: the shared cost enum flags and the potential clause.</summary>
    public sealed partial class RetinueSubunit
    {
        public RetinueSubunit()
            : base("retinue_subunit")
        {
        }

        internal const int kHandMembers = 3;

        /// <summary>costs_prestige: yes stores 1 (prestige) in the shared +0x4d8 enum; no leaves the slot unchanged. Only one of CostsPrestige and CostsPiety may be set: they share the slot.</summary>
        public bool CostsPrestige
        {
            get => GetBag<bool>("costs_prestige", false);
            set => Set("costs_prestige", value);
        }

        /// <summary>costs_piety: yes stores 2 (piety) in the shared +0x4d8 enum; no leaves the slot unchanged. Only one of CostsPrestige and CostsPiety may be set: they share the slot.</summary>
        public bool CostsPiety
        {
            get => GetBag<bool>("costs_piety", false);
            set => Set("costs_piety", value);
        }

        /// <summary>The embedded trigger clause at +0x468 (key potential), installed through the DefinitionClause seam.</summary>
        public Func<Character, bool>? Potential { get; set; }
    }
}
