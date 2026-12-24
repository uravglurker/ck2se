using System;
using Ck2Net.Api;

namespace TestMods
{
    /// <summary>The duplicate fixture: a different mod id, the same managed wrapper, and its own ck2net_standin.dll beside the assembly.</summary>
    [Ck2NetMod("native_dup")]
    public sealed class NativeDupMod : Ck2NetMod
    {
        public override void Configure(ICk2Net net)
        {
            net.Trigger("native_dup_call", (Character me) => StandinNative.Bump() > 0);
        }
    }
}
