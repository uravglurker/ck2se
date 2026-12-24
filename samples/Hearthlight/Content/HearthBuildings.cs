using Ck2Net.Api;
using Ck2Net.Api.Content;

namespace Hearthlight.Content
{
    /// <summary>The two castle buildings: a wayside hearth and its upgraded pilgrim's rest.</summary>
    /// <remarks>
    /// A building's potential and trigger run in the building context: <c>me</c> is the empty
    /// character handle, <c>me.From</c> is the ruler, <c>me.ScopeProvince</c> is the holding's
    /// own province and <c>me.FromfromTitle</c> is the holding title being built in.
    /// </remarks>
    internal static class HearthBuildings
    {
        internal static void Register(ICk2Net net)
        {
            net.Building("hl_wayside_hearth", b =>
            {
                b.Order = 1;
                b.Holding = HoldingCategory.Castle;
                b.Desc = "hearthlight_wayside_hearth_desc";
                b.GoldCost = 120;
                b.BuildTime = 365;
                b.AiCreationFactor = 40;
                b.AddNumberToName = false;
                b.LiegePrestige = 0.25;
                b.LiegePiety = 0.10;
                b.Modifiers.MonthlyCharacterPrestige = 0.05f;
                b.Modifiers.MonthlyCharacterPiety = 0.02f;
                b.Potential = me =>
                    me.From.IsRuler || me.FromfromTitle.HasBuilding(HearthKeys.BuildingHearth);
                b.Trigger = me => me.ScopeProvince.TechLevel("TECH_CONSTRUCTION") >= 0;
            });

            net.Building("hl_pilgrims_rest", b =>
            {
                b.Order = 2;
                b.Holding = HoldingCategory.Castle;
                b.Desc = "hearthlight_pilgrims_rest_desc";
                b.GoldCost = 180;
                b.BuildTime = 540;
                b.AiCreationFactor = 35;
                b.AddNumberToName = false;
                b.UpgradesFrom = "hl_wayside_hearth";
                b.LiegePrestige = 0.40;
                b.LiegePiety = 0.20;
                b.Modifiers.TechGrowthModifierEconomy = 0.05f;
                b.Modifiers.MonthlyCharacterPrestige = 0.05f;
                b.Potential = me =>
                    (me.From.IsRuler && me.From.CapitalHolding.HasBuilding(HearthKeys.BuildingHearth))
                    || me.FromfromTitle.HasBuilding(HearthKeys.BuildingHostel);
                b.Trigger = me => me.ScopeProvince.TechLevel("TECH_CONSTRUCTION") >= 1;
            });
        }
    }
}
