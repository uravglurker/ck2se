using System;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of TradeRoute: the kind constructor and any definition relationship.</summary>
    public sealed partial class TradeRoute
    {
        public TradeRoute()
            : base("trade_route")
        {
        }

        internal const int kHandMembers = 0;
    }
}
