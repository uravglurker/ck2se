using System;
using Ck2Net.Api;

namespace TestMods
{
    /// <summary>Registers one trigger and one effect, then throws.</summary>
    [Ck2NetMod("bad")]
    public sealed class BadMod : Ck2NetMod
    {
        public override void Configure(ICk2Net net)
        {
            net.Trigger("bad_half_wired", (Character me) => false);
            net.Effect("bad_leak", (Character me) => me.SetFlag("bad_leak"));
            throw new InvalidOperationException("bad mod: Configure throws after registering (harness fixture)");
        }
    }
}
