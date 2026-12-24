using Ck2Net.Api;

namespace Hearthlight.Content
{
    /// <summary>The nickname granted in event 5: the name is the whole definition and its
    /// localisation key.</summary>
    internal static class HearthNicknames
    {
        internal static void Register(ICk2Net net)
        {
            net.Nickname("nick_hearthlight_hospitable", _ => { });
        }
    }
}
