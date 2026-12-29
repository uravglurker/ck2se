using Ck2Net.Api;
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

            net.EventModifier(DeclaredEventModifier, m =>
            {
                m.Icon = 1;
                m.Modifiers.MonthlyCharacterPiety = 0.05f;
            });

            ProbeRoutes.Register(net, probes);
            VerifyHooks.Register(net);
            net.Log("ck2net_verify: registered " + probes.Count + " probes, 2 HTTP routes, "
                + "5 trigger/effect keys and 1 event modifier");
        }
    }
}
