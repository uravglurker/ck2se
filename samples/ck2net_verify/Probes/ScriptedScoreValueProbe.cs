using Ck2Net.Api;

namespace Ck2NetVerify.Probes
{
    /// <summary>Checks the scripted score value surface: the probe reports whether the engine
    /// name map resolves the overridden .txt placeholder and the defined name; evaluation inside
    /// a weighted block needs a referencing block parsed in the live game and is not observed
    /// by this probe.</summary>
    internal static class ScriptedScoreValueProbe
    {
        internal const string Placeholder = "ck2net_verify_probe_score";
        internal const string Defined = "ck2net_verify_probe_defined_score";

        internal static ProbeResult Run(ProbeContext context)
        {
            Character target = context.Character;
            if (!target.IsValid)
                return ProbeResult.Fail("no live character to probe");

            ICk2Net? net = Ck2NetVerifyMod.Registry;
            if (net is null)
                return ProbeResult.Fail("the mod registry is not available");

            bool placeholderKnown = net.HasScoreValue(Placeholder);
            bool definedKnown = net.HasScoreValue(Defined);
            string detail = "Configure overrode the .txt placeholder '" + Placeholder
                + "' (multiply by 2 when landed, 1 otherwise) and defined '" + Defined
                + "' via ScoreValue; HasScoreValue(placeholder)=" + placeholderKnown
                + ", HasScoreValue(defined)=" + definedKnown
                + "; map resolution is observed here, while evaluation inside a weighted block "
                + "needs a block parsed in the live game and was not observed by this probe";
            if (!placeholderKnown && !definedKnown)
            {
                return ProbeResult.Fail(detail + " - neither name resolved; the sample's "
                    + "common/scripted_score_values .txt must be mounted");
            }
            if (!placeholderKnown || !definedKnown)
            {
                return ProbeResult.Fail(detail + " - one name did not resolve in the engine map");
            }
            return ProbeResult.Ok(detail);
        }
    }
}
