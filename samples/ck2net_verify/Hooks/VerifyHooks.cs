using System;
using Ck2Net.Api;
using Ck2NetVerify.Probes;

namespace Ck2NetVerify.Hooks
{
    /// <summary>Script keys mirroring the probes: a scope-link read, read triggers for one trait
    /// or modifier, and effects that run a whole probe and log its verdict.</summary>
    internal static class VerifyHooks
    {
        private static Action<string>? s_log;

        internal static void Register(ICk2Net net)
        {
            s_log = net.Log;
            net.Trigger("probe_liege_live", (Character me) =>
                me.Scope<Character>("liege").IsValid);
            net.Trigger("probe_trait_has", (Character me, string trait) => me.HasTrait(trait));
            net.Trigger("probe_modifier_has", (Character me, string modifier) => me.HasModifier(modifier));
            net.Effect("probe_traits", (Character me) => ExecuteProbe(me, "traits", TraitProbe.Run));
            net.Effect("probe_modifiers", (Character me) =>
                ExecuteProbe(me, "character_modifiers", CharacterModifierProbe.Run));
            net.Effect("probe_job_titles", (Character me) =>
                ExecuteProbe(me, "job_titles", JobTitleProbe.Run));
            net.Effect("probe_law_definition", (Character me) =>
                ExecuteProbe(me, "law_definition", LawDefinitionProbe.Run));
            net.Effect("probe_law_clauses", (Character me) =>
                ExecuteProbe(me, "law_clauses", LawClausesProbe.Run));
            net.Effect("probe_succession_voting", (Character me) =>
                ExecuteProbe(me, "succession_voting", SuccessionVotingProbe.Run));
            net.Effect("probe_scripted_score_values", (Character me) =>
                ExecuteProbe(me, "scripted_score_values", ScriptedScoreValueProbe.Run));
        }

        private static void ExecuteProbe(Character me, string area,
            Func<ProbeContext, ProbeResult> run)
        {
            ProbeResult result;
            try
            {
                result = run(new ProbeContext(me)) ?? ProbeResult.Fail("probe returned no result");
            }
            catch (Exception exception)
            {
                result = ProbeResult.Fail("probe threw " + exception.GetType().Name + ": "
                    + exception.Message);
            }
            s_log?.Invoke("ck2net_verify: probe '" + area + "' "
                + (result.Pass ? "pass" : "fail") + " - " + result.Detail);
        }
    }
}
