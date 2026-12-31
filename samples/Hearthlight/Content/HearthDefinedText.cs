using Ck2Net.Api;

namespace Hearthlight.Content
{
    /// <summary>Two defined_text providers: the guest's description used in event 2's
    /// description (inline text, one scope-to-string entry) and a weighted welcome line.
    /// An entry's text needs no localisation row; its [macro] brackets expand in the caller's
    /// scope.</summary>
    internal static class HearthDefinedText
    {
        internal static void Register(ICk2Net net)
        {
            net.DefinedText("GetHearthGuest", d =>
            {
                d.Entry("[This.GetBestName], a kindly traveller",
                    when: t => t.HasTrait("kind") || t.HasTrait("charitable"), weight: 2);
                d.Entry(t => $"[This.GetBestName], a proud wanderer, age {t.Age}",
                    when: t => t.HasTrait("proud"), weight: 1);
                d.Entry("Quiet Traveller", when: t => !t.IsAi);
                d.Fallback("a stranger");
                d.Random = false;
            });

            net.DefinedText("GetHearthWelcome", d =>
            {
                d.Entry("Warmly welcomed", when: t => t.HasTrait("gregarious"), weight: 3);
                d.Entry("Courteously greeted", when: t => !t.IsAi, weight: 1);
                d.Fallback("Greeted at the door");
            });
        }
    }
}
