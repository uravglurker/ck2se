using System;
using System.Collections.Generic;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of CouncilPosition: the two pointer-stored trigger clauses, the two weighted score blocks and the voting-pattern name list; the keyed voting-pattern override map at +0x1a0 is not carried.</summary>
    public sealed partial class CouncilPosition
    {
        public CouncilPosition()
            : base("council_position")
        {
        }

        internal const int kHandMembers = 5;

        /// <summary>The pointer-stored trigger clause at +0x58 (key potential, token 0x2aa1): whether this position is available. The parser lazily allocates a 0x60 trigger block (vtable 0x140ff2d40); a supplied clause creates or replaces that block and its managed child. Omit to leave a shipped position's clause alone.</summary>
        public Func<Character, bool>? Potential { get; set; }

        /// <summary>The pointer-stored trigger clause at +0x180 (key war_target, token 0x3300): evaluated with the war context when this position targets a war. A supplied clause creates or replaces its 0x60 trigger block and managed child; omit to leave it alone.</summary>
        public Func<Character, bool>? WarTarget { get; set; }

        /// <summary>The int-factor weighted block at +0x60 (key selection, token 0x32e9): the score for choosing this council position. Supplying a block replaces the parsed trigger, entries and factor wholesale; omitting it leaves the block alone.</summary>
        public ScoreBlock? Selection { get; set; }

        /// <summary>The int-factor weighted block at +0xf0 (key default_selection, token 0x32f5): the default score for the position. Supplying a block replaces the parsed trigger, entries and factor wholesale; omitting it leaves the block alone.</summary>
        public ScoreBlock? DefaultSelection { get; set; }

        /// <summary>The voting-pattern name list at +0x188 (key voting_patterns, token 0x330c): names resolved against the council_voting registry at manager+0x28; a missing name stores the engine sentinel. Whatever list the builder records (including an empty one from Clear()) replaces the vector wholesale; leaving the list untouched records nothing and keeps the parsed patterns.</summary>
        public IList<string> VotingPatterns => List("voting_patterns");
    }
}
