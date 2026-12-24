using Ck2Net.Api;

namespace Hearthlight.Content
{
    /// <summary>The game rule read by event 1's MTTH modifier and event 4's trigger through
    /// Character.HasGameRule.</summary>
    internal static class HearthGameRules
    {
        internal static void Register(ICk2Net net)
        {
            net.GameRule("hearthlight_hearth_rule", rule =>
            {
                rule.TitleKey = "HEARTHLIGHT_RULE_TITLE";
                rule.Groups.Add("RULE_GROUP_HEARTHLIGHT");
                rule.AddOption("generous", "HEARTHLIGHT_RULE_GENEROUS", "HEARTHLIGHT_RULE_GENEROUS_DESC");
                rule.AddOption("strict", "HEARTHLIGHT_RULE_STRICT", "HEARTHLIGHT_RULE_STRICT_DESC");
            });
        }
    }
}
