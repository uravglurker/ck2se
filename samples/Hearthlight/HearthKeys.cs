namespace Hearthlight
{
    /// <summary>Every content name, flag and variable the sample defines or reads, in one place.
    /// Registration names that the sample-witness reads stay literal at the registration site.</summary>
    internal static class HearthKeys
    {
        internal const string BuildingHearth = "hl_wayside_hearth";
        internal const string BuildingHostel = "hl_pilgrims_rest";

        internal const string EventModifierGlow = "hearthlight_hearth_glow";
        internal const string EventModifierRoadWeary = "hearthlight_road_weary";

        internal const string OpinionSharedMeal = "hearthlight_shared_meal";
        internal const string OpinionColdFarewell = "hearthlight_cold_farewell";

        internal const string MinorTitleKeeper = "hearthlight_keeper_of_the_hearth";
        internal const string NicknameHospitable = "nick_hearthlight_hospitable";

        internal const string GameRuleHearth = "hearthlight_hearth_rule";
        internal const string GameRuleGenerous = "generous";
        internal const string GameRuleStrict = "strict";

        internal const string HearthLitFlag = "hearthlight_hearth_lit";
        internal const string GuestFlag = "hearthlight_guest_met";
        internal const string HostFlag = "hearthlight_hosting_guest";
        internal const string SongFlag = "hearthlight_road_song";
        internal const string BountyFlag = "hearthlight_bounty_paid";
        internal const string RewardedFlag = "hearthlight_vassal_rewarded";
        internal const string NewbornFlag = "hearthlight_born_by_the_hearth";

        internal const string LevelVariable = "hearthlight_hearth_level";
        internal const string SongsVariable = "hearthlight_songs";
        internal const string NewsVariable = "hearthlight_road_news";
    }
}
