using Ck2Net.Api;

namespace Ck2NetVerify.Probes
{
    /// <summary>Checks the law surface: a declared law group, a declared law and a scalar write
    /// onto a shipped law were recorded at Configure; this probe reads has_law for the declared
    /// law and the modified shipped law and reports honestly when the character holds neither.</summary>
    internal static class LawDefinitionProbe
    {
        internal const string DeclaredLawGroup = "ck2net_verify_probe_law_group";
        internal const string DeclaredLaw = "ck2net_verify_probe_law";
        internal const string ShippedLaw = "crown_authority_2";

        internal static ProbeResult Run(ProbeContext context)
        {
            Character target = context.Character;
            if (!target.IsValid)
                return ProbeResult.Fail("no live character to probe");

            bool declaredHeld = target.HasLaw(DeclaredLaw);
            bool shippedHeld = target.HasLaw(ShippedLaw);
            string detail = "declared law_group '" + DeclaredLawGroup + "' and law '" + DeclaredLaw
                + "' (section Laws, group, icon/major/show_as_title/opinions/levy) and a scalar "
                + "write onto shipped '" + ShippedLaw + "' were declared at Configure; "
                + "HasLaw(declared)=" + declaredHeld + ", HasLaw(shipped)=" + shippedHeld;
            if (!declaredHeld && !shippedHeld)
            {
                return ProbeResult.Fail(detail + " - the realm holds neither law, so the engine's "
                    + "law registry and the applied scalar fields cannot be observed from this "
                    + "character (the registration happens at Configure; needs a title holding the "
                    + "law)");
            }
            return ProbeResult.Ok(detail);
        }
    }
}
