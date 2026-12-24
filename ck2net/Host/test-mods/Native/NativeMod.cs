using System;
using Ck2Net.Api;

namespace TestMods
{
    /// <summary>A mod that depends on a managed wrapper with a native part and ships none of it.</summary>
    [Ck2NetMod("native")]
    public sealed class NativeMod : Ck2NetMod
    {
        public override void Configure(ICk2Net net)
        {
            net.Trigger("native_call", (Character me) => StandinNative.Bump() > 0);
        }
    }
}
