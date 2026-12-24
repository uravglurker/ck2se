using System;
using Ck2Net.Api;

namespace TestMods.Preserved
{
    /// <summary>Harness fixture for the preserved-id surface: a mod declares a script namespace once and files an event at the ordinal the original source wrote.</summary>
    [Ck2NetMod("preserved")]
    public sealed class PreservedMod : Ck2NetMod
    {
        public override void Configure(ICk2Net net)
        {
            EventNamespace puer = net.Namespace("puer");

            puer.Event(1000, e =>
            {
                e.Desc = "EVTDESCPUER1000";
                e.IsTriggeredOnly = true;
                e.Option(o =>
                {
                    o.Text = "preserved_option";
                    o.Effect = me => me.SetFlag("preserved");
                });
            });

            puer.Event(1055, e =>
            {
                e.Desc = "EVTDESCPUER1055";
                e.IsTriggeredOnly = true;
                e.Option(o =>
                {
                    o.Text = "preserved_option";
                    o.Effect = me => me.ClearFlag("preserved");
                });
            });

            net.Trigger("ready", (Character me) => me.Age >= 0 && me.Liege.Pointer != IntPtr.Zero);
        }
    }
}
