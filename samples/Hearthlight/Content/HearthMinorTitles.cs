using Ck2Net.Api;

namespace Hearthlight.Content
{
    /// <summary>A court minor title for the keeper who tends the wayside hearth.</summary>
    internal static class HearthMinorTitles
    {
        internal static void Register(ICk2Net net)
        {
            net.MinorTitle("hearthlight_keeper_of_the_hearth", t =>
            {
                t.ShowAsTitle = true;
                t.RealmInName = false;
                t.OpinionEffect = 5;
                t.GrantLimit = 1;
                t.Message = true;
                t.MonthlySalary = 0.02;
                t.MonthlyPrestige = 0.01;

                t.AllowedToHold = me =>
                    !me.IsLanded
                    && me.Piety >= 10
                    && me.HasTrait("charitable");
                t.AllowedToGrant = me =>
                    me.CapitalHolding.HasBuilding(HearthKeys.BuildingHearth) && !me.IsAi;
                t.GainEffect = me =>
                {
                    me.Prestige += 5;
                    me.SetFlag(HearthKeys.RewardedFlag);
                };
                t.LoseEffect = me => me.Prestige -= 5;
            });
        }
    }
}
