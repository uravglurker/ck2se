using System;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of JobAction: the content constructor and the two embedded trigger clauses the bag cannot carry.</summary>
    public sealed partial class JobAction
    {
        public JobAction()
            : base("job_action")
        {
        }

        internal const int kHandMembers = 2;

        /// <summary>The embedded trigger at job_action+0xb0 (key trigger, token 0x2877): the prerequisite checked before the action is eligible.</summary>
        public Func<Character, bool>? Trigger { get; set; }

        /// <summary>The embedded potential trigger at job_action+0x110 (key potential, token 0x2aa1): evaluated after Trigger.</summary>
        public Func<Character, bool>? Potential { get; set; }
    }
}
