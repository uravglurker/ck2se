using System;
using System.Collections.Generic;
using System.Linq;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The government's script section, mapped to the ctor's five flags at 0x196c bits 0..4.</summary>
    public enum GovernmentSection
    {
        Feudal = 0,
        Republic = 1,
        Theocracy = 2,
        Tribal = 3,
        Nomad = 4,
    }

    /// <summary>The hand part of Government: the section selector, the 40 bit-packed flags, the holding/tier name lists, the three embedded modifier blocks and the inherited base clauses.</summary>
    public sealed partial class Government
    {
        public Government()
            : base("government")
        {
        }

        internal const int kHandMembers = 66;

        /// <summary>The section block whose five ctor flags are packed into 0x196c bits 0..4; defaults to feudal on a new government and is refused on an existing one. Read limit: prefill never populates the width-0 ctor fields, so a definition loaded from the game reads back as Feudal until the builder sets Section (setting it on an existing government is refused).</summary>
        public GovernmentSection Section
        {
            get
            {
                if (GetBag("republic", false)) return GovernmentSection.Republic;
                if (GetBag("theocracy", false)) return GovernmentSection.Theocracy;
                if (GetBag("tribal", false)) return GovernmentSection.Tribal;
                if (GetBag("nomadic", false)) return GovernmentSection.Nomad;
                return GovernmentSection.Feudal;
            }
            set
            {
                Set("feudal", value == GovernmentSection.Feudal);
                Set("republic", value == GovernmentSection.Republic);
                Set("theocracy", value == GovernmentSection.Theocracy);
                Set("tribal", value == GovernmentSection.Tribal);
                Set("nomadic", value == GovernmentSection.Nomad);
            }
        }

        private bool Flag(string field, bool fallback) => GetBag(field, fallback);

        private void SetFlag(string field, bool value) => Set(field, value);

        // The 40 bit-packed booleans in 0x196c..0x1971 (read-modify-write through the bit-flag writer).
        public bool MerchantRepublic { get => Flag("merchant_republic", false); set => SetFlag("merchant_republic", value); }
        public bool UsesDecadence { get => Flag("uses_decadence", false); set => SetFlag("uses_decadence", value); }
        public bool UsesJizyaTax { get => Flag("uses_jizya_tax", false); set => SetFlag("uses_jizya_tax", value); }
        public bool UsesPietyForLawChange { get => Flag("uses_piety_for_law_change", false); set => SetFlag("uses_piety_for_law_change", value); }
        public bool UsesPrestigeForLawChange { get => Flag("uses_prestige_for_law_change", false); set => SetFlag("uses_prestige_for_law_change", value); }
        public bool AllowsMatrilinealMarriage { get => Flag("allows_matrilineal_marriage", true); set => SetFlag("allows_matrilineal_marriage", value); }
        public bool AllowTitleRevokation { get => Flag("allow_title_revokation", false); set => SetFlag("allow_title_revokation", value); }
        public bool AllowLooting { get => Flag("allow_looting", false); set => SetFlag("allow_looting", value); }
        public bool CanImprisonWithoutReason { get => Flag("can_imprison_without_reason", true); set => SetFlag("can_imprison_without_reason", value); }
        public bool CanRevokeWithoutReason { get => Flag("can_revoke_without_reason", true); set => SetFlag("can_revoke_without_reason", value); }
        public bool IgnoresDeJureLaws { get => Flag("ignores_de_jure_laws", false); set => SetFlag("ignores_de_jure_laws", value); }
        public bool DukesCalledKings { get => Flag("dukes_called_kings", false); set => SetFlag("dukes_called_kings", value); }
        public bool BaronsNeedDynasty { get => Flag("barons_need_dynasty", false); set => SetFlag("barons_need_dynasty", value); }
        public bool CanCreateKingdoms { get => Flag("can_create_kingdoms", true); set => SetFlag("can_create_kingdoms", value); }
        public bool CanCreateEmpires { get => Flag("can_create_empires", true); set => SetFlag("can_create_empires", value); }
        public bool CanUsurpKingdomsAndEmpires { get => Flag("can_usurp_kingdoms_and_empires", true); set => SetFlag("can_usurp_kingdoms_and_empires", value); }
        public bool HaveGenderLaws { get => Flag("have_gender_laws", true); set => SetFlag("have_gender_laws", value); }
        public bool CanBuildCastle { get => Flag("can_build_castle", true); set => SetFlag("can_build_castle", value); }
        public bool CanBuildCity { get => Flag("can_build_city", true); set => SetFlag("can_build_city", value); }
        public bool CanBuildTemple { get => Flag("can_build_temple", true); set => SetFlag("can_build_temple", value); }
        public bool CanBuildTribal { get => Flag("can_build_tribal", true); set => SetFlag("can_build_tribal", value); }
        public bool CanBuildForts { get => Flag("can_build_forts", true); set => SetFlag("can_build_forts", value); }
        public bool CanBuildHospitals { get => Flag("can_build_hospitals", true); set => SetFlag("can_build_hospitals", value); }
        public bool CanGrantKingdomsAndEmpiresToOtherGovernment { get => Flag("can_grant_kingdoms_and_empires_to_other_government", true); set => SetFlag("can_grant_kingdoms_and_empires_to_other_government", value); }
        public bool CanBeGrantedKingdomsAndEmpiresByOtherGovernment { get => Flag("can_be_granted_kingdoms_and_empires_by_other_government", true); set => SetFlag("can_be_granted_kingdoms_and_empires_by_other_government", value); }
        public bool CanGrantKingdomsAndEmpiresToOtherGovernmentGroup { get => Flag("can_grant_kingdoms_and_empires_to_other_government_group", false); set => SetFlag("can_grant_kingdoms_and_empires_to_other_government_group", value); }
        public bool CanBeGrantedKingdomsAndEmpiresByOtherGovernmentGroup { get => Flag("can_be_granted_kingdoms_and_empires_by_other_government_group", true); set => SetFlag("can_be_granted_kingdoms_and_empires_by_other_government_group", value); }
        public bool FreeRetractVassalage { get => Flag("free_retract_vassalage", false); set => SetFlag("free_retract_vassalage", value); }
        public bool CanChangeToNomadOnStart { get => Flag("can_change_to_nomad_on_start", false); set => SetFlag("can_change_to_nomad_on_start", value); }
        public bool FreeLeviesInOffensiveWar { get => Flag("free_levies_in_offensive_war", false); set => SetFlag("free_levies_in_offensive_war", value); }
        public bool LandedInheritance { get => Flag("landed_inheritance", true); set => SetFlag("landed_inheritance", value); }
        public bool GetsReligionOpinionPenalties { get => Flag("gets_religion_opinion_penalties", true); set => SetFlag("gets_religion_opinion_penalties", value); }
        public bool GivesReligionOpinionPenalties { get => Flag("gives_religion_opinion_penalties", true); set => SetFlag("gives_religion_opinion_penalties", value); }
        public bool VassalGovernmentOpinionPenalties { get => Flag("vassal_government_opinion_penalties", true); set => SetFlag("vassal_government_opinion_penalties", value); }
        public bool CanDemandReligiousConversion { get => Flag("can_demand_religious_conversion", true); set => SetFlag("can_demand_religious_conversion", value); }
        public bool CanInherit { get => Flag("can_inherit", true); set => SetFlag("can_inherit", value); }
        public bool UsesBridePrice { get => Flag("uses_bride_price", false); set => SetFlag("uses_bride_price", value); }
        public bool WomenCanTakeConsorts { get => Flag("women_can_take_consorts", false); set => SetFlag("women_can_take_consorts", value); }
        public bool MenCanTakeConsorts { get => Flag("men_can_take_consorts", true); set => SetFlag("men_can_take_consorts", value); }
        public bool MarriageIgnoreReligion { get => Flag("marriage_ignore_religion", false); set => SetFlag("marriage_ignore_religion", value); }

        /// <summary>The alias key that writes four bits together: can_build_castle/city at 0x196e bits 6/7 and can_build_temple/tribal at 0x196f bits 0/1. The getter derives from those four readable bits (the alias row itself is not prefilled).</summary>
        public bool CanBuildHoldings
        {
            get => Flag("can_build_castle", true) && Flag("can_build_city", true) &&
                   Flag("can_build_temple", true) && Flag("can_build_tribal", true);
            set => SetFlag("can_build_holdings", value);
        }

        // Holding-index lists (names resolved through FUN_1409FA640 into the int vector).
        public IList<string> PreferredHoldings
        {
            get => List("preferred_holdings");
            set => Set("preferred_holdings", Enumerable.ToArray(value));
        }

        public IList<string> AllowedHoldings
        {
            get => List("allowed_holdings");
            set => Set("allowed_holdings", Enumerable.ToArray(value));
        }

        public IList<string> AllowedHoldingsCulture
        {
            get => List("allowed_holdings_culture");
            set => Set("allowed_holdings_culture", Enumerable.ToArray(value));
        }

        public IList<string> AllowedHoldingsReligion
        {
            get => List("allowed_holdings_religion");
            set => Set("allowed_holdings_religion", Enumerable.ToArray(value));
        }

        public IList<string> AllowedHoldingsCultureAndReligion
        {
            get => List("allowed_holdings_culture_and_religion");
            set => Set("allowed_holdings_culture_and_religion", Enumerable.ToArray(value));
        }

        public IList<string> BuildsWithPrestige
        {
            get => List("builds_with_prestige");
            set => Set("builds_with_prestige", Enumerable.ToArray(value));
        }

        public IList<string> BuildsWithPiety
        {
            get => List("builds_with_piety");
            set => Set("builds_with_piety", Enumerable.ToArray(value));
        }

        // Tier lists (names resolved through FUN_140A4E9D0 into the int vector).
        public IList<string> FreeRevokeOnTiers
        {
            get => List("free_revoke_on_tiers");
            set => Set("free_revoke_on_tiers", Enumerable.ToArray(value));
        }

        public IList<string> FreeRevokeOnTiersCulture
        {
            get => List("free_revoke_on_tiers_culture");
            set => Set("free_revoke_on_tiers_culture", Enumerable.ToArray(value));
        }

        public IList<string> FreeRevokeOnTiersReligion
        {
            get => List("free_revoke_on_tiers_religion");
            set => Set("free_revoke_on_tiers_religion", Enumerable.ToArray(value));
        }

        public IList<string> FreeRevokeOnTiersCultureAndReligion
        {
            get => List("free_revoke_on_tiers_culture_and_religion");
            set => Set("free_revoke_on_tiers_culture_and_religion", Enumerable.ToArray(value));
        }

        /// <summary>The embedded 0x420 event_modifier block at +0xc88 (keys recorded under unit_modifier.).</summary>
        public ModifierBlock UnitModifier => new ModifierBlock(Values, Set, "unit_modifier.");

        /// <summary>The embedded 0x420 event_modifier block at +0x10a8 (keys recorded under unit_home_modifier.).</summary>
        public ModifierBlock UnitHomeModifier => new ModifierBlock(Values, Set, "unit_home_modifier.");

        /// <summary>The embedded 0x420 event_modifier block at +0x14c8 (keys recorded under character_modifier.).</summary>
        public ModifierBlock CharacterModifier => new ModifierBlock(Values, Set, "character_modifier.");

        /// <summary>The base 0x940 pointer-stored trigger clause at +0x3b8 (key potential).</summary>
        public Func<Character, bool>? Potential { get; set; }

        /// <summary>The base 0x940 pointer-stored trigger clause at +0x3a8 (key from_potential).</summary>
        public Func<Character, bool>? FromPotential { get; set; }

        /// <summary>The base 0x940 pointer-stored trigger clause at +0x3b0 (key third_party_potential).</summary>
        public Func<Character, bool>? ThirdPartyPotential { get; set; }

        /// <summary>The base 0x940 embedded trigger clause at +0x3c8 (key third_party_allow).</summary>
        public Func<Character, bool>? ThirdPartyAllow { get; set; }

        /// <summary>The base 0x940 embedded trigger clause at +0x428 (key allow).</summary>
        public Func<Character, bool>? Allow { get; set; }

        /// <summary>The base 0x940 embedded trigger clause at +0x488 (key revoke_allowed).</summary>
        public Func<Character, bool>? RevokeAllowed { get; set; }

        /// <summary>The base 0x940 embedded effect clause at +0x4e8 (key effect).</summary>
        public Action<Character>? Effect { get; set; }

        /// <summary>The base 0x940 embedded effect clause at +0x548 (key pass_effect).</summary>
        public Action<Character>? PassEffect { get; set; }

        /// <summary>The base 0x940 embedded effect clause at +0x5a8 (key revoke_effect).</summary>
        public Action<Character>? RevokeEffect { get; set; }

        /// <summary>The offmap_power name: refused first cut (interned token at +0x1968, no name-to-token writer/prefill carried).</summary>
        public string? OffmapPower
        {
            get => GetBag<string?>("offmap_power", null);
            set
            {
                if (value != null)
                    Set("offmap_power", value);
            }
        }
    }
}
