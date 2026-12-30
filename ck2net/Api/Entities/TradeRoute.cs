using System;
using System.Collections.Generic;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of TradeRoute: the create-only province-id list and the embedded trigger clause. The modifier block at +0x50 is the generated Modifiers member.</summary>
    public sealed partial class TradeRoute
    {
        public TradeRoute()
            : base("trade_route")
        {
        }

        internal const int kHandMembers = 2;

        /// <summary>The province-id int list at +0x798 (key start): create-only; modify-existing refused.</summary>
        public IList<int> Start => ListOf<int>("start");

        /// <summary>The embedded trigger clause at +0x818 (key trade_post_display_trigger), installed through the DefinitionClause seam.</summary>
        public Func<Character, bool>? TradePostDisplayTrigger { get; set; }
    }
}
