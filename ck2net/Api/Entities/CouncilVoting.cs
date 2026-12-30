using System;
using System.Collections.Generic;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of CouncilVoting: the keyed trigger map. Icon (default 1) and PatternType (for/against/abstain, default 3 unset) are generated bag members; the map keys are arbitrary block names stored in 0x70 trigger wrappers (the key default goes to +0x50, every other key to the pointer vector at +0x38).</summary>
    public sealed partial class CouncilVoting
    {
        public CouncilVoting()
            : base("council_voting")
        {
        }

        internal const int kHandMembers = 1;

        /// <summary>The keyed trigger map (script block keys, token <c>default</c> stored at +0x50 and every other key in the vector at +0x38): each entry's Name is the block key and its Trigger is the condition. Each supplied entry is installed as a managed clause under <c>triggers.&lt;key&gt;</c>; existing keys not named in the list are left alone.</summary>
        public IList<CouncilVotingTrigger> Triggers { get; } = new List<CouncilVotingTrigger>();
    }

    /// <summary>One council-voting trigger wrapper: a 0x70 object with the interned key token at +0x08 and an inline 0x60 trigger clause at +0x10 (vtable 0x140ff2d40).</summary>
    public sealed class CouncilVotingTrigger
    {
        /// <summary>The block key the trigger is stored under (for example <c>default</c> or a script key such as <c>declare_war_interaction</c>); it is interned to a token id.</summary>
        public string Name { get; set; } = "";

        /// <summary>The trigger condition evaluated by the council voting code; null sends nothing.</summary>
        public Func<Character, bool>? Trigger { get; set; }
    }
}
