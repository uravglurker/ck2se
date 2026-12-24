// GENERATED FILE - do not edit. Regenerate with: dotnet tools/Ck2se/Tools/bin/Release/net10.0/Ck2se.Tools.dll gen-scope-links
//
// Source: ck2net/gen/census/scope-links-2026-11-30.csv
//   sha256 2d50f7674807bf9e22b2e41babf82a6f15dab4ce16f89043ecbc7ea866589338; nav-switch rows 164, named 163.
//   kind from the arm 146, inferred 0, unsettled 17.
//
// Each id has an arm in FUN_1406db670 (ck2al id 12833). Only a kRowBasisBody row reaches
// the engine: a wrong kind returns a wrong non-null handle, so an arm nobody read is
// refused. A kRowBasisNone row answers -1; its reason is the census note column.

#ifndef CK2NET_SCOPE_LINK_TABLE_H
#define CK2NET_SCOPE_LINK_TABLE_H

#include <cstdint>

namespace ck2net
{
    // The out-context field a settled kind is read from.
    enum ScopeLinkSlot : std::uint8_t
    {
        kSlotNone = 0,      // not settled: never read
        kSlotCharacter = 1, // out + 0x48
        kSlotObject = 2,    // out + 0x60
        kSlotProvince = 3,  // out + 0x14, only with the + 0x10 marker
        kSlotBloodline = 4, // out + 0x34
    };

    // The handle kind reported to the caller (docs/ABI.md entry 17).
    enum ScopeLinkKind : std::uint8_t
    {
        kKindNone = 0,
        kKindCharacter = 1,
        kKindTitle = 2,
        kKindProvince = 3,
        kKindBloodline = 4,
        kKindObject = 5,
    };

    // Only Body is proof; Inferred reads the census slot back as a kind, so it is refused.
    enum ScopeLinkBasis : std::uint8_t
    {
        kRowBasisNone = 0,
        kRowBasisBody = 1,
        kRowBasisInferred = 2,
    };

    struct ScopeLinkRow
    {
        const char* key;
        std::int32_t id;
        std::uint8_t basis;
        std::uint8_t slot;
        std::uint8_t kind;
    };

    constexpr int kScopeLinkNavIds = 164;
    constexpr int kScopeLinkRowCount = 163;
    constexpr int kScopeLinkSettledCount = 146;
    constexpr int kScopeLinkInferredCount = 0;

    constexpr ScopeLinkRow kScopeLinkRows[kScopeLinkRowCount] = {
    {"artifact_owner", 13620, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"attacker", 10285, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"band_creator", 12673, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"best_crusade_claimant", 12218, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"betrothed", 12229, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"biggest_realm_size_relative", 12479, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"blood_brother", 12905, kRowBasisBody, kSlotObject, kKindTitle},
    {"capital", 10140, kRowBasisBody, kSlotProvince, kKindProvince},
    {"capital_holding", 10885, kRowBasisBody, kSlotObject, kKindTitle},
    {"capital_scope", 10486, kRowBasisBody, kSlotProvince, kKindProvince},
    {"center_flank_leader", 12676, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"clan_title", 12801, kRowBasisBody, kSlotObject, kKindTitle},
    {"combat", 10297, kRowBasisNone, kSlotNone, kKindNone},
    {"consort", 12064, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"controller", 10127, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"country", 10217, kRowBasisBody, kSlotObject, kKindTitle},
    {"county", 11263, kRowBasisBody, kSlotObject, kKindTitle},
    {"crownlaw_title", 11205, kRowBasisBody, kSlotObject, kKindTitle},
    {"crusade_beneficiary", 14221, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"crusade_religion_targeting_us", 14272, kRowBasisNone, kSlotNone, kKindNone},
    {"crusade_target", 11706, kRowBasisBody, kSlotObject, kKindTitle},
    {"crusade_target_char", 14225, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"crusade_target_title", 14226, kRowBasisBody, kSlotObject, kKindTitle},
    {"crusader_king", 14270, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"culture_scope", 13684, kRowBasisNone, kSlotNone, kKindNone},
    {"current_heir", 10957, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"defacto_liege_title", 12700, kRowBasisBody, kSlotObject, kKindTitle},
    {"defender", 10286, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"dejure_liege_title", 11206, kRowBasisBody, kSlotObject, kKindTitle},
    {"discovered_society", 13525, kRowBasisNone, kSlotNone, kKindNone},
    {"duchy", 11261, kRowBasisBody, kSlotObject, kKindTitle},
    {"dynasty_head", 12362, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"educator", 13122, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"empire", 11810, kRowBasisBody, kSlotObject, kKindTitle},
    {"employer", 10046, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"enemy", 11297, kRowBasisNone, kSlotNone, kKindNone},
    {"family_palace", 12014, kRowBasisBody, kSlotObject, kKindTitle},
    {"father", 10021, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"father_even_if_dead", 10736, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"father_of_unborn", 11769, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"fort_owner", 12830, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"founder", 13999, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"from", 10392, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"fromfrom", 11734, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"fromfromfrom", 12238, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"fromfromfromfrom", 12563, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"gfx_culture_scope", 14004, kRowBasisNone, kSlotNone, kKindNone},
    {"governor", 10619, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"governor_title", 13693, kRowBasisBody, kSlotObject, kKindTitle},
    {"guardian", 11097, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"heir_under_primogeniture_law", 11196, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"heir_under_seniority_law", 11195, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"heir_under_ultimogeniture_law", 11197, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"highest_ranked_relative", 12478, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"holder", 10051, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"holder_scope", 11171, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"hospital_owner", 13326, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"host", 11055, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"invasion_target", 12039, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"killer", 11858, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"kingdom", 11262, kRowBasisBody, kSlotObject, kKindTitle},
    {"leader", 10239, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"least_populous_clan", 12918, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"least_populous_clan_except_me", 12922, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"least_populous_clan_vassal", 12916, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"least_populous_clan_vassal_except_me", 12920, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"least_prestigious_clan", 12857, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"least_prestigious_clan_except_me", 12861, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"least_prestigious_clan_vassal", 12859, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"least_prestigious_clan_vassal_except_me", 12863, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"left_flank_leader", 12675, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"liege", 10994, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"liege_before_war", 11890, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"location", 10172, kRowBasisBody, kSlotProvince, kKindProvince},
    {"lover", 10743, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"mercenary_employer", 12707, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"most_participating_attacker", 11786, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"most_participating_crusader", 12681, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"most_participating_defender", 11787, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"most_populous_clan", 12919, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"most_populous_clan_except_me", 12923, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"most_populous_clan_vassal", 12917, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"most_populous_clan_vassal_except_me", 12921, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"most_prestigious_clan", 12856, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"most_prestigious_clan_except_me", 12860, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"most_prestigious_clan_vassal", 12858, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"most_prestigious_clan_vassal_except_me", 12862, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"mother", 10022, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"mother_even_if_dead", 10737, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"new_artifact", 13639, kRowBasisNone, kSlotNone, kKindNone},
    {"new_bloodline", 14189, kRowBasisBody, kSlotBloodline, kKindBloodline},
    {"new_character", 10072, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"new_title", 12055, kRowBasisBody, kSlotObject, kKindTitle},
    {"newest_acquired_county_or_barony", 12446, kRowBasisBody, kSlotObject, kKindTitle},
    {"newest_acquired_title", 12445, kRowBasisBody, kSlotObject, kKindTitle},
    {"official_crusade_recipient", 14235, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"offmap_power", 13696, kRowBasisNone, kSlotNone, kKindNone},
    {"offmap_prev_ruler", 13832, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"offmap_ruler", 13752, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"original_artifact_owner", 13641, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"original_owner", 13666, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"original_wonder_owner", 14415, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"originator", 12237, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"owner", 10126, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"parent_religion", 14191, kRowBasisNone, kSlotNone, kKindNone},
    {"parent_religion_head", 11483, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"player_heir", 13897, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"plot_target_char", 11185, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"plot_target_province", 11187, kRowBasisBody, kSlotProvince, kKindProvince},
    {"plot_target_title", 11186, kRowBasisBody, kSlotObject, kKindTitle},
    {"preferred_war_target", 13057, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"prev", 10427, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"previous_artifact_owner", 14183, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"previous_wonder_owner", 14418, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"prevprev", 11733, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"primary_title", 11179, kRowBasisBody, kSlotObject, kKindTitle},
    {"quest_target", 13532, kRowBasisNone, kSlotNone, kKindNone},
    {"real_father", 11770, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"real_father_even_if_dead", 13204, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"realm", 11170, kRowBasisBody, kSlotObject, kKindTitle},
    {"regent", 10484, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"reincarnation_scope", 12278, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"religion_head", 11482, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"religion_scope", 13681, kRowBasisNone, kSlotNone, kKindNone},
    {"right_flank_leader", 12677, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"rightful_religious_head_scope", 10720, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"root", 10426, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"root_from", 13069, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"root_fromfrom", 13070, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"root_fromfromfrom", 13071, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"root_fromfromfromfrom", 13072, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"ruler", 10580, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"sea_zone", 10528, kRowBasisBody, kSlotProvince, kKindProvince},
    {"secret_religion_scope", 13682, kRowBasisNone, kSlotNone, kKindNone},
    {"secret_religious_cult", 13678, kRowBasisNone, kSlotNone, kKindNone},
    {"siege", 10237, kRowBasisNone, kSlotNone, kKindNone},
    {"society", 13439, kRowBasisNone, kSlotNone, kKindNone},
    {"spouse", 10040, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"spouse_even_if_dead", 10742, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"strongest_clan", 12851, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"strongest_clan_except_me", 12853, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"strongest_clan_vassal", 12758, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"strongest_clan_vassal_except_me", 12855, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"succ_law_title", 11975, kRowBasisBody, kSlotObject, kKindTitle},
    {"supported_claimant", 11949, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"supported_claimant_title", 11950, kRowBasisBody, kSlotObject, kKindTitle},
    {"suzerain", 12964, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"thirdparty_scope", 11250, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"thirdparty_title_scope", 11251, kRowBasisBody, kSlotObject, kKindTitle},
    {"title_to_get_rid_of", 12523, kRowBasisBody, kSlotObject, kKindTitle},
    {"top_liege", 11701, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"trade_post_owner", 12021, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"true_father", 14035, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"true_father_even_if_dead", 14036, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"true_religion_scope", 13683, kRowBasisNone, kSlotNone, kKindNone},
    {"twin", 14037, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"twin_even_if_dead", 14038, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"weakest_clan", 12850, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"weakest_clan_except_me", 12852, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"weakest_clan_vassal", 12759, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"weakest_clan_vassal_except_me", 12854, kRowBasisBody, kSlotCharacter, kKindCharacter},
    {"wonder", 14411, kRowBasisNone, kSlotNone, kKindNone},
    {"wonder_owner", 14419, kRowBasisBody, kSlotCharacter, kKindCharacter},
};
}

#endif // CK2NET_SCOPE_LINK_TABLE_H
