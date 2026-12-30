using System;
using Ck2Net.Api;

namespace TestMods
{
    /// <summary>Registers one of every deferred kind, probes what the earlier mod applied,
    /// then throws so Configure is rejected.</summary>
    [Ck2NetMod("bad")]
    public sealed class BadMod : Ck2NetMod
    {
        public override void Configure(ICk2Net net)
        {
            net.Trigger("bad_half_wired", (Character me) => false);
            net.Effect("bad_leak", (Character me) => me.SetFlag("bad_leak"));
            net.ReligionFeature("religion_nature", g =>
            {
                g.Feature("religion_peaceful", f =>
                {
                    f.Picture = "GFX_bad_rejected";
                    f.Trigger = me => true;
                    f.AiWillDo = new ScoreBlock { Factor = 9 };
                });
            });

            // The good mod applied before this Configure: its score value, decision and namespace
            // are visible to the record-phase checks.
            net.Log("bad: sees good score " + (net.HasScoreValue("good_score") ? "yes" : "no"));
            net.Decision("good_tax", d => d.Effect = me => me.SetFlag("bad_duplicate_must_not_run"));
            net.Namespace("good");

            net.Decision("bad_decision", d => d.Effect = me => me.SetFlag("bad_decision_effect"));
            EventNamespace badNamespace = net.Namespace("bad_namespace");
            badNamespace.Event(1, e =>
            {
                e.Title = "bad_event_title";
                e.Desc = "bad_event_desc";
                e.Option(o => o.Text = "bad_event_ok");
            });
            net.OnAction(OnActionKind.OnBirth, (ActionContext ctx) => ctx.Scope.SetFlag("bad_action"));
            net.AddActionEvent(OnActionKind.OnBirth, "bad_namespace.1");
            net.ScoreValue("bad_score", s => s.Multiply = me => 2.0);
            net.Log("bad: pending score " + (net.HasScoreValue("bad_score") ? "yes" : "no"));
            net.OverrideTrigger("is_landed", (Character me) => false);

            throw new InvalidOperationException("bad mod: Configure throws after registering (harness fixture)");
        }
    }
}
