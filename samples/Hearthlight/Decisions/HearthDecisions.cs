using Ck2Net.Api;
using Hearthlight.Events;

namespace Hearthlight.Decisions
{
    /// <summary>Two decisions: a personal one that lights the wayside hearth and opens the event
    /// chain, and a targeted one offered on a court character that welcomes a traveller.</summary>
    internal static class HearthDecisions
    {
        internal static void Register(ICk2Net net)
        {
            net.Decision("hearthlight_tend_the_hearth", TendTheHearth);
            net.Decision("hearthlight_welcome_traveller", WelcomeTraveller);
        }

        /// <summary>A ruler with a hearth in the capital holding spends gold and piety to tend it.</summary>
        private static void TendTheHearth(Decision d)
        {
            d.Potential = me =>
                me.IsLanded
                && me.Scope<Title>("primary_title").IsValid
                && me.CapitalHolding.HasBuilding(HearthKeys.BuildingHearth)
                && !me.HasFlag(HearthKeys.HearthLitFlag);

            d.Allow = me =>
                me.Wealth >= 10
                && me.Piety >= 5
                && !me.InCommand
                && !me.Scope<Character>("regent").IsValid;
            d.AllowTooltip = "hearthlight_tooltip_tend_the_hearth_allow";

            d.EffectBody = body =>
            {
                body.Do(me =>
                {
                    me.Wealth -= 10;
                    me.Piety += 5;
                    me.Prestige += 5;
                    me.SetFlag(HearthKeys.HearthLitFlag);
                });
                body.Custom("hearthlight_tooltip_tend_hearth", tooltip =>
                    tooltip.Hidden(hidden =>
                        hidden.Do(me => me.FireEvent(HearthEvents.Event1Id))));
            };

            d.DiplomacyIcon = "GFX_decision_execute";
            d.IsHighPrio = true;
            d.AiWillDo.Factor = 1.0f;
            d.AiWillDo.Modifier.Add(new EventTimeModifier
            {
                Factor = 200f,
                Trigger = me => me.HasTrait("charitable") || me.HasTrait("kind"),
            });
            d.AiWillDo.Modifier.Add(new EventTimeModifier
            {
                Factor = 0f,
                Trigger = me => me.HasTrait("slothful"),
            });
        }

        /// <summary>A ruler welcomes one court character: from_potential runs in the taker's
        /// scope, and potential, allow and the effect run in the target's scope with the taker
        /// in FROM.</summary>
        private static void WelcomeTraveller(Decision d)
        {
            d.Section = DecisionSection.TargettedDecisions;
            d.Filter = "court";
            d.AiTargetFilter = "court";

            d.FromPotential = me =>
                me.IsRuler
                && !me.HasFlag(HearthKeys.HostFlag)
                && me.CapitalHolding.HasBuilding(HearthKeys.BuildingHearth);

            d.Potential = me =>
                me.Age >= 16
                && !me.IsPrisoner
                && !me.HasFlag(HearthKeys.GuestFlag);

            d.Allow = me => me.From.Wealth >= 5 && me.From.Piety >= 5;
            d.AllowTooltip = "hearthlight_tooltip_welcome_traveller_allow";

            d.EffectBody = body =>
            {
                body.Custom("hearthlight_tooltip_welcome_traveller", tooltip =>
                {
                    tooltip.Do(me =>
                    {
                        Character host = me.From;
                        host.Wealth -= 5;
                        host.Piety += 3;
                        host.Prestige += 2;
                        host.SetFlag(HearthKeys.HostFlag);
                        host.AddOpinion(me, HearthKeys.OpinionSharedMeal, 0, 6);
                        me.AddOpinion(host, HearthKeys.OpinionSharedMeal, 0, 6);
                        me.Prestige += 1;
                    });
                });
                body.Hidden(hidden =>
                    hidden.Do(me => me.FireEvent(HearthEvents.Event2Id)));
            };

            d.AiWillDo.Factor = 5.0f;
        }
    }
}
