using System;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of JobTitle: the kind constructor and the six embedded clause slots the bag cannot carry.</summary>
    public sealed partial class JobTitle
    {
        public JobTitle()
            : base("job_title")
        {
        }

        internal const int kHandMembers = 6;

        /// <summary>The allow trigger at +0xb8 (key allow, token 0x2a69): evaluated when eligibility asks whether the character may hold the title.</summary>
        public Func<Character, bool>? Allow { get; set; }

        /// <summary>The dismiss_trigger trigger at +0x2e8 (key dismiss_trigger, token 0x2a87): checked by the council panel and dismiss path.</summary>
        public Func<Character, bool>? DismissTrigger { get; set; }

        /// <summary>The gain_effect effect at +0x118 (key gain_effect, token 0x2a8d): runs when the title is granted, before the held-job pointer is written.</summary>
        public Action<Character>? GainEffect { get; set; }

        /// <summary>The lose_effect effect at +0x178 (key lose_effect, token 0x2a89): runs when the title is removed.</summary>
        public Action<Character>? LoseEffect { get; set; }

        /// <summary>The retire_effect effect at +0x1d8 (key retire_effect, token 0x3386): runs when the holder retires or takes a different liege.</summary>
        public Action<Character>? RetireEffect { get; set; }

        /// <summary>The death_effect effect at +0x238 (key death_effect, token 0x35b2): runs when the holder dies.</summary>
        public Action<Character>? DeathEffect { get; set; }
    }
}
