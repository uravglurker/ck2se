using System;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of CombatTactic: the kind constructor and any definition relationship.</summary>
    public sealed partial class CombatTactic
    {
        public CombatTactic()
            : base("combat_tactic")
        {
        }

        internal const int kHandMembers = 0;
    }
}
