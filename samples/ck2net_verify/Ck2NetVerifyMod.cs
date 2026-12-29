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

        public override void Configure(ICk2Net net)
        {
            var probes = new ProbeRegistry();
            probes.Register(new Probe("traits", "Character trait add and remove round trip", true,
                TraitProbe.Run));
            probes.Register(new Probe("character_modifiers",
                "Character modifier add and remove, including a declared event modifier", true,
                CharacterModifierProbe.Run));
            probes.Register(new Probe("job_titles",
                "Job title declaration, shipped-title clause attach and replace", true,
                JobTitleProbe.Run));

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

            ProbeRoutes.Register(net, probes);
            VerifyHooks.Register(net);
            net.Log("ck2net_verify: registered " + probes.Count + " probes, 2 HTTP routes, "
                + "6 trigger/effect keys, 1 event modifier and 1 job title");
        }
    }
}
