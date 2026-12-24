using Ck2Net.Api;

namespace Legacy
{
    /// <summary>A minimal v1-API event block as it compiled against the retired API: the lambda's parameter is EventDefinition, which the current Ck2Net.Api no longer has.</summary>
    [Ck2NetMod("legacy")]
    public sealed class LegacyMod : Ck2NetMod
    {
        public override void Configure(ICk2Net net)
        {
            net.Event("legacy_event", (EventDefinition e) =>
            {
                e.Title = "legacy_event_title";
                e.Desc = "legacy_event_desc";
                e.Option(o => o.Text = "legacy_event_ok");
            });
        }
    }
}
