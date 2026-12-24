using Ck2Net.Api;

namespace Hearthlight.Content
{
    /// <summary>Opinion modifiers applied through Character.AddOpinion's named overload.</summary>
    internal static class HearthOpinionModifiers
    {
        internal static void Register(ICk2Net net)
        {
            net.OpinionModifier("hearthlight_shared_meal", m => m.Opinion = 10);
            net.OpinionModifier("hearthlight_cold_farewell", m => m.Opinion = -5);
        }
    }
}
