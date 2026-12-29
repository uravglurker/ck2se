using Ck2Net.Api;

namespace Ck2NetVerify.Probes
{
    /// <summary>Checks the succession_voting surface: a new definition and a shipped definition
    /// modification were recorded at Configure; this probe has no read surface in this build that
    /// observes the token-keyed registry or clause execution, so it reports that boundary honestly.</summary>
    internal static class SuccessionVotingProbe
    {
        internal const string DeclaredVoting = "ck2net_verify_probe_voting";
        internal const string ShippedVoting = "feudal_elective";

        internal static ProbeResult Run(ProbeContext context)
        {
            Character target = context.Character;
            if (!target.IsValid)
                return ProbeResult.Fail("no live character to probe");

            string detail = "Configure recorded declared succession_voting '" + DeclaredVoting
                + "' (candidate_vote_score, elector_selection with max_amount, elector_vote_strength,"
                + " one elector stance and candidate_trigger) and shipped '" + ShippedVoting
                + "' (elector_selection replacement with max_amount and a candidate_trigger Attach);"
                + " only registration was recorded - this build exposes no read surface that observes"
                + " the token-keyed registry or evaluates a replaced block, so engine resolution and"
                + " clause execution need the live game";
            return ProbeResult.Fail(detail);
        }
    }
}
