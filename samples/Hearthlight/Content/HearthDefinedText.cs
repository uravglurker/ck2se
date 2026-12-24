using Ck2Net.Api;

namespace Hearthlight.Content
{
    /// <summary>Two defined_text providers: the guest's description used in event 2's
    /// description, and a weighted welcome line.</summary>
    internal static class HearthDefinedText
    {
        internal static void Register(ICk2Net net)
        {
            net.DefinedText("GetHearthGuest", d =>
            {
                d.Entry("hearthlight_guest_kind", t => t.HasTrait("kind") || t.HasTrait("charitable"), 2);
                d.Entry("hearthlight_guest_vagrant", t => t.HasTrait("proud"), 1);
                d.Entry("hearthlight_guest_plain", t => !t.IsAi);
                d.Fallback("hearthlight_guest_fallback");
                d.Random = false;
            });

            net.DefinedText("GetHearthWelcome", d =>
            {
                d.Entry("hearthlight_welcome_warm", t => t.HasTrait("gregarious"), 3);
                d.Entry("hearthlight_welcome_courteous", t => !t.IsAi, 1);
                d.Fallback("hearthlight_welcome_plain");
            });
        }
    }
}
