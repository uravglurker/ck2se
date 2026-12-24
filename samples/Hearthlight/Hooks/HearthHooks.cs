using Ck2Net.Api;
using Hearthlight.Events;

namespace Hearthlight.Hooks
{
    /// <summary>The sample's script hooks and on_actions: triggers and effects that script calls
    /// as <c>hearthlight_&lt;name&gt;</c>, a birth listener and the yearly event list.</summary>
    internal static class HearthHooks
    {
        internal static void Register(ICk2Net net)
        {
            net.Trigger("hearth_ready", HearthReady);
            net.Trigger("hearth_level_at_least", HearthLevelAtLeast);
            net.Trigger("host_has_hearth", HostHasHearth);
            net.Effect("light_the_hearth", LightTheHearth);
            net.Effect("share_meal", ShareMeal);
            net.OnAction(OnActionKind.OnBirth, OnBirth);
            net.AddActionEvent(OnActionKind.OnYearlyPulse, HearthEvents.Event4Id);
        }

        /// <summary>True for a landed character whose capital or primary holding carries the
        /// hearth, or whose liege does, with a lit flag, a county title and a charitable
        /// courtier.</summary>
        private static bool HearthReady(Character me)
        {
            Character liege = me.Scope<Character>("liege");
            if (!me.IsLanded || !me.HasFlag(HearthKeys.HearthLitFlag))
                return false;
            if (!me.Scope<Title>("capital_holding").HasBuilding(HearthKeys.BuildingHearth)
                && !me.Scope<Title>("primary_title").HasBuilding(HearthKeys.BuildingHearth))
                return false;
            if (liege.IsValid && liege.CapitalHolding.HasBuilding(HearthKeys.BuildingHearth))
                return true;
            return HoldsCounty(me) && me.Courtiers.Any(courtier => courtier.HasTrait("charitable"));
        }

        /// <summary>The script value is compared with the character's hearth-level variable.</summary>
        private static bool HearthLevelAtLeast(Character me, int level) =>
            me.GetVariable(HearthKeys.LevelVariable) >= level;

        /// <summary>The right-hand scope is the host; it is valid and holds the hearth.</summary>
        private static bool HostHasHearth(Character me, Character host) =>
            host.IsValid && host.CapitalHolding.HasBuilding(HearthKeys.BuildingHearth);

        private static bool HoldsCounty(Character me)
        {
            foreach (Title title in me.Titles)
            {
                if (title.Rank == TitleRank.County && title.Province > 0)
                    return true;
            }
            return false;
        }

        /// <summary>Raises the hearth level, grants piety and applies the glow modifier.</summary>
        private static void LightTheHearth(Character me)
        {
            me.SetFlag(HearthKeys.HearthLitFlag);
            me.AddVariable(HearthKeys.LevelVariable, 1);
            me.Piety += 3;
            me.AddModifier(HearthKeys.EventModifierGlow, 365);
        }

        /// <summary>Writes opinion on the right-hand scope through the named opinion modifier.</summary>
        private static void ShareMeal(Character me, Character other)
        {
            if (!other.IsValid)
                return;
            me.AddOpinion(other, HearthKeys.OpinionSharedMeal, 0, 6);
            me.Prestige += 1;
            other.Piety += 1;
        }

        /// <summary>An on_action listener: runs for the newborn the engine fires on_birth for.</summary>
        private static void OnBirth(ActionContext ctx)
        {
            if (ctx.Scope.IsValid)
                ctx.Scope.SetFlag(HearthKeys.NewbornFlag);
        }
    }
}
