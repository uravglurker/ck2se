using Ck2Net.Api;

namespace Hearthlight.Content
{
    /// <summary>The two event modifiers: the hearth's glow and the weariness of the road.</summary>
    internal static class HearthEventModifiers
    {
        internal static void Register(ICk2Net net)
        {
            net.EventModifier("hearthlight_hearth_glow", m =>
            {
                m.Icon = 1;
                m.Modifiers.MonthlyCharacterPrestige = 0.05f;
                m.Modifiers.MonthlyCharacterPiety = 0.02f;
            });

            net.EventModifier("hearthlight_road_weary", m =>
            {
                m.Icon = 40;
                m.Modifiers.Health = -0.5f;
                m.Modifiers.Fertility = -0.05f;
            });
        }
    }
}
