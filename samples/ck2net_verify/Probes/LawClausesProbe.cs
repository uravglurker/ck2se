using Ck2Net.Api;

namespace Ck2NetVerify.Probes
{
    /// <summary>Checks the law clause surface: the declared law's Potential, Allow, Effect and
    /// weighted blocks plus the shipped law's replaced Allow and Effect were recorded at
    /// Configure; this probe reads has_law and reports honestly when the character holds
    /// neither law.</summary>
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
            string detail = "declared law '" + DeclaredLaw + "' carries Potential/Allow/Effect "
                + "clauses and AiWillDo/DefaultSelection weighted blocks; shipped '" + ShippedLaw
                + "' has its Allow and Effect clauses replaced; HasLaw(declared)=" + declaredHeld
                + ", HasLaw(shipped)=" + shippedHeld;
            if (!declaredHeld && !shippedHeld)
            {
                return ProbeResult.Fail(detail + " - the realm holds neither law, so the installed "
                    + "clauses and weighted blocks cannot be observed from this character (needs "
                    + "the live game with a title holding one of the laws)");
            }
            return ProbeResult.Ok(detail);
        }
    }
}
