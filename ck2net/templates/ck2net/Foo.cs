using Ck2Net.Api;

namespace CodeName
{
    /// <summary>The one class the host configures.</summary>
    [Ck2NetMod("modid")]
    public sealed class CodeNameMod : Ck2NetMod
    {
        public override void Configure(ICk2Net net)
        {
            // The host prefixes the mod id, so script calls this trigger modid_ready.
            net.Trigger("ready", IsReady);

            EventNamespace modid = net.Namespace("modid");
            modid.Event(1, e =>
            {
                e.Title = "modid_hello_title";
                e.Desc = "modid_hello_desc";
                e.Trigger = IsReady;
                e.Option(o =>
                {
                    o.Text = "modid_hello_ok";
                    o.Effect = me => me.SetFlag("modid_hello_seen");
                });
            });
        }

        /// <summary>A live character scope with a liege: false for a dead handle or a landless root.</summary>
        private static bool IsReady(Character me) => me.IsValid && me.Liege.IsValid;
    }
}
