using System.Runtime.InteropServices;

namespace TestMods
{
    /// <summary>The managed half of the stand-in package: what Microsoft.Data.Sqlite does to SQLitePCLRaw.</summary>
    public static class StandinNative
    {
        [DllImport("ck2net_standin", EntryPoint = "ck2net_standin_bump")]
        public static extern int Bump();

        [DllImport("ck2net_standin", EntryPoint = "ck2net_standin_calls")]
        public static extern int Calls();
    }
}
