using Ck2Net.Api;

namespace Ck2NetVerify.Probes
{
    /// <summary>Checks the law clause registration surface: the declared law's clause and
    /// weighted-block members and the shipped law's clause replacements were recorded at
    /// Configure; this probe reads has_law only and explicitly does not observe clause
    /// execution.</summary>
    internal static class LawClausesProbe
    {
        internal const string DeclaredLaw = LawDefinitionProbe.DeclaredLaw;
        internal const string ShippedLaw = LawDefinitionProbe.ShippedLaw;

        internal static ProbeResult Run(ProbeContext context)
        {
            Character target = context.Character;
            if (!target.IsValid)
                return ProbeResult.Fail("no live character to probe");

            bool declaredHeld = target.HasLaw(DeclaredLaw);
            bool shippedHeld = target.HasLaw(ShippedLaw);
            string detail = "Configure recorded the registrations for declared law '" + DeclaredLaw
                + "' (Potential/Allow/Effect clauses and AiWillDo/DefaultSelection weighted blocks) "
                + "and shipped '" + ShippedLaw + "' (Allow/Effect clause replacements); "
                + "HasLaw(declared)=" + declaredHeld + ", HasLaw(shipped)=" + shippedHeld
                + "; clause execution was not observed by this probe (registration only)";
            if (!declaredHeld && !shippedHeld)
            {
                return ProbeResult.Fail(detail + " - the realm holds neither law, so even the "
                    + "law registry presence cannot be observed from this character (needs the "
                    + "live game with a title holding one of the laws)");
            }
            return ProbeResult.Ok(detail);
        }
    }
}
