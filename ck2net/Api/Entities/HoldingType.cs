using System;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of HoldingType: the modify-only trigger clause of a fixed slot.</summary>
    public sealed partial class HoldingType
    {
        public HoldingType()
            : base("holding_type")
        {
        }

        internal const int kHandMembers = 1;

        /// <summary>The embedded trigger clause at +0x10 (vtable 0x140FF2D40, class word 0x18E), installed through the DefinitionClause seam. A holding type cannot be added: the name must be one of the nine fixed slots (castle, city, temple, trade_post, family_palace, tribal, nomad, fort, hospital).</summary>
        public Func<Character, bool>? Trigger { get; set; }

        /// <summary>How the trigger body joins the shipped slot's parsed trigger: Replace (the default) destroys the original children first, Attach keeps them and ANDs the managed body after them.</summary>
        public ClauseInstall TriggerInstall { get; set; } = ClauseInstall.Replace;
    }
}
