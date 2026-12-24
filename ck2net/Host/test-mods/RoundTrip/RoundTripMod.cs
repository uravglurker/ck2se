using System;
using Ck2Net.Api;

namespace TestMods.RoundTrip
{
    /// <summary>Harness fixture for the event-target round trip: a body saves a character, a title and a province, fires the event, and the event's immediate reads each name back as its own kind.</summary>
    [Ck2NetMod("roundtrip")]
    public sealed class RoundTripMod : Ck2NetMod
    {
        private static readonly EventTarget Chosen = EventTarget.Declare("round_trip_chosen");
        private static readonly EventTarget ChosenTitle = EventTarget.Declare("round_trip_title");
        private static readonly EventTarget ChosenProvince =
            EventTarget.Declare("round_trip_province");
        private static IntPtr Expected;
        private static IntPtr ExpectedTitle;
        private static IntPtr ExpectedProvince;

        public override void Configure(ICk2Net net)
        {
            EventNamespace roundtrip = net.Namespace("roundtrip");

            roundtrip.Event(1, e =>
            {
                e.Title = "round_trip_title";
                e.Desc = "round_trip_desc";
                e.HideWindow = true;
                e.Option(o => o.Text = "round_trip_ok");
                e.Immediate = me =>
                {
                    Character back = me.Target<Character>(Chosen);
                    Title title = me.Target<Title>(ChosenTitle);
                    Province province = me.Target<Province>(ChosenProvince);
                    Character wrongKind = me.Target<Character>(ChosenTitle);
                    bool kept = back.Pointer == Expected && back.IsValid &&
                                title.Pointer == ExpectedTitle && title.IsValid &&
                                province.Pointer == ExpectedProvince && province.IsValid &&
                                !wrongKind.IsValid;
                    net.Log(kept ? "ck2net: round_trip ok" : "ck2net: round_trip failed");
                };
            });

            net.Effect("round_trip", (Character me) =>
            {
                me.SaveAsTarget(Chosen);
                Expected = me.Pointer;

                Title title = Title.Get(0);
                title.SaveAsTarget(ChosenTitle);
                ExpectedTitle = title.Pointer;

                foreach (Province province in me.DemesneProvinces)
                {
                    province.SaveAsTarget(ChosenProvince);
                    ExpectedProvince = province.Pointer;
                    break;
                }

                me.FireEvent("roundtrip.1");
            });

            // A definition so the harness's definitions-only run has one to report; never clicked.
            net.Decision("round_trip_probe", d => d.Effect = me => me.SetFlag("round_trip_probe"));
        }
    }
}
