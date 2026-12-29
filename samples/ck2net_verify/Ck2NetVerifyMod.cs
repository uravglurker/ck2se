using Ck2Net.Api;
using Ck2Net.Api.Content;
using Ck2NetVerify.Hooks;
using Ck2NetVerify.Probes;

namespace Ck2NetVerify
{
    /// <summary>The verification sample: a probe registry, its HTTP routes, script keys and one
    /// declared event modifier.</summary>
    [Ck2NetMod("ck2net_verify")]
    public sealed class Ck2NetVerifyMod : Ck2NetMod
    {
        internal const string DeclaredEventModifier = "ck2net_verify_probe_modifier";

        internal static ICk2Net? Registry { get; private set; }

        public override void Configure(ICk2Net net)
        {
            Registry = net;
            var probes = new ProbeRegistry();
            probes.Register(new Probe("traits", "Character trait add and remove round trip", true,
                TraitProbe.Run));
            probes.Register(new Probe("character_modifiers",
                "Character modifier add and remove, including a declared event modifier", true,
                CharacterModifierProbe.Run));
            probes.Register(new Probe("job_titles",
                "Job title declaration, shipped-title clause attach and replace", true,
                JobTitleProbe.Run));
            probes.Register(new Probe("law_definition",
                "Law group and law declaration with scalar fields, plus a shipped-law scalar write",
                true, LawDefinitionProbe.Run));
            probes.Register(new Probe("law_clauses",
                "Law clause/weighted-block registration on a declared law and a shipped law (execution not observed)",
                true, LawClausesProbe.Run));
            probes.Register(new Probe("succession_voting",
                "Succession voting definition and shipped definition modification (registration only)",
                true, SuccessionVotingProbe.Run));
            probes.Register(new Probe("scripted_score_values",
                "Scripted score value override and definition (name-map resolution; evaluation not observed)",
                true, ScriptedScoreValueProbe.Run));

            net.EventModifier(DeclaredEventModifier, m =>
            {
                m.Icon = 1;
                m.Modifiers.MonthlyCharacterPiety = 0.05f;
            });

            net.JobTitle(JobTitleProbe.DeclaredJobTitle, j =>
            {
                j.TitleKey = "ck2net_verify_probe_job";
                j.TitleFemaleKey = "ck2net_verify_probe_job";
                j.Foa = "ck2net_verify_probe_job_foa";
                j.Attribute = JobAttribute.Martial;
                j.MonthlySalary = 0.1;
                j.MonthlyPrestige = 0.5;
                j.Dignity = 0.33;
                j.OpinionEffect = 5;
                j.IsVoter = true;
                j.ShowInCouncilScreen = true;
                j.Actions = new[] { "action_improve_relations" };
                j.Allow = me => me.IsLanded;
                j.GainEffect = me => me.SetFlag("ck2net_verify_probe_job_gained");
            });
            net.JobTitleClause(JobTitleProbe.ShippedJobTitle, JobTitleClauseField.Allow,
                ClauseInstall.Attach, me => me.IsLanded);
            net.JobTitleClause(JobTitleProbe.ShippedJobTitle, JobTitleClauseField.GainEffect,
                ClauseInstall.Replace, me => me.SetFlag("ck2net_verify_probe_job_replaced"));

            net.LawGroup(LawDefinitionProbe.DeclaredLawGroup, g =>
            {
                g.LawType = LawType.Realm;
                g.LeftValue = "ck2net_verify_probe_law_left";
                g.RightValue = "ck2net_verify_probe_law_right";
                g.SliderSprite = "GFX_law_default";
                g.AllowedForCouncillors = false;
            });
            net.Law(LawDefinitionProbe.DeclaredLaw, l =>
            {
                l.Section = LawSection.Laws;
                l.Group = LawDefinitionProbe.DeclaredLawGroup;
                l.Icon = 5;
                l.ShowAsTitle = true;
                l.Major = true;
                l.Default = true;
                l.IsHighPrio = true;
                l.Ai = true;
                l.AiCheckInterval = 120;
                l.DemesneSize = 4;
                l.VassalLimit = 2;
                l.FeudalOpinion = 10;
                l.CityOpinion = -5;
                l.VassalOpinion = 8;
                l.OnlyRulers = 1;
                l.Modifiers.CastleVassalMinLevy = 0.02f;
                l.Potential = me => me.IsLanded;
                l.Allow = me => me.IsLanded;
                l.Effect = me => me.SetFlag("ck2net_verify_probe_law_effect");
                l.AiWillDo = new DecisionScore { Factor = 0.5f };
                l.DefaultSelection = new DecisionScore { Factor = 1.0f };
            });
            net.Law(LawDefinitionProbe.ShippedLaw, l =>
            {
                l.VassalOpinion = 15;
                l.CityOpinion = 12;
                l.Allow = me => me.IsLanded;
                l.Effect = me => me.SetFlag("ck2net_verify_probe_law_shipped_effect");
            });

            net.SuccessionVoting(SuccessionVotingProbe.DeclaredVoting, v =>
            {
                v.CandidateVoteScore = new ScoreBlock { Factor = 2 };
                v.ElectorSelection = new ElectorSelection { Factor = 1, MaxAmount = 5 };
                v.ElectorVoteStrength = new ScoreBlock { Factor = 3 };
                v.ElectorStances.Add(new ElectorStance
                {
                    Name = "ck2net_verify_probe_stance",
                    Icon = 1,
                    Factor = 1,
                });
                v.CandidateTrigger = me => me.IsLanded;
            });
            net.SuccessionVoting(SuccessionVotingProbe.ShippedVoting, v =>
            {
                v.ElectorSelection = new ElectorSelection { Factor = 1, MaxAmount = 7 };
            });
            net.DefinitionClause("succession_voting", SuccessionVotingProbe.ShippedVoting,
                "candidate_trigger", ClauseInstall.Attach, me => me.IsLanded);

            net.OverrideScoreValue(ScriptedScoreValueProbe.Placeholder,
                me => me.IsLanded ? 2.0 : 1.0);
            net.ScoreValue(ScriptedScoreValueProbe.Defined, me => 1.5);

            ProbeRoutes.Register(net, probes);
            VerifyHooks.Register(net);
            net.Log("ck2net_verify: registered " + probes.Count + " probes, 2 HTTP routes, "
                + "9 trigger/effect keys, 1 event modifier, 1 job title, 1 law group, 2 laws, "
                + "2 succession voting definitions, 1 scripted score value override and "
                + "1 scripted score value definition");
        }
    }
}
