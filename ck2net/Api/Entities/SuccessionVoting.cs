using System;
using System.Collections.Generic;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of SuccessionVoting: the five script keys the census could not carry as a bag, and the weighted-block types they use.</summary>
    public sealed partial class SuccessionVoting
    {
        public SuccessionVoting()
            : base("succession_voting")
        {
        }

        internal const int kHandMembers = 5;

        /// <summary>The weighted block at +0x18 (key candidate_vote_score, token 0x37d6): the emulated score per voter/candidate. Factor is the int in script units at block+0x88 (default 1). Supplying a block replaces the parsed trigger, entries and factor wholesale; omitting it leaves the block alone.</summary>
        public ScoreBlock? CandidateVoteScore { get; set; }

        /// <summary>The weighted block subclass at +0xa8 (key elector_selection, token 0x37d7), keeping its own vtable; MaxAmount writes max_amount at block+0x90 (object+0x138, default 0x7fffffff). Supplying a block replaces the parsed trigger, entries and factor wholesale; omitting it leaves the block alone.</summary>
        public ElectorSelection? ElectorSelection { get; set; }

        /// <summary>The weighted block at +0x140 (key elector_vote_strength, token 0x37d8): votes per elector (days = vote count, minimum 1). Factor is the int in script units at block+0x88 (default 1). Supplying a block replaces the parsed trigger, entries and factor wholesale; omitting it leaves the block alone.</summary>
        public ScoreBlock? ElectorVoteStrength { get; set; }

        /// <summary>The stance list at vector +0x1d0 (key elector_stances, token 0x37d9): each stance is an owned 0xb8 object with a name, icon and weighted block. A non-empty list replaces the parsed stance objects wholesale; an empty list leaves the existing stances alone.</summary>
        public IList<ElectorStance> ElectorStances { get; } = new List<ElectorStance>();

        /// <summary>The embedded trigger clause at +0x1e8 (key candidate_trigger, token 0x37da): whether a candidate may be voted for. The delegate receives the voter handle (ROOT) and reads the chain through it. A supplied clause replaces the parsed children; omitting it leaves them alone. Use net.DefinitionClause with ClauseInstall.Attach to keep the parsed body.</summary>
        public Func<Character, bool>? CandidateTrigger { get; set; }
    }

    /// <summary>One int-factor weighted block: base factor at block+0x88 (script units, default 1), base trigger at +0x28 and 0x68-byte modifier entries at +0x10. The entries use the shared EventTimeModifier shape (Factor is the raw int at entry+0x60).</summary>
    public class ScoreBlock
    {
        /// <summary>The base factor at block+0x88, in script units (the engine evaluates factor x 1000); default 1.</summary>
        public int Factor { get; set; } = 1;

        /// <summary>The base trigger at block+0x28: when it fails the block scores nothing. Null leaves an always-true trigger.</summary>
        public Func<Character, bool>? Trigger { get; set; }

        /// <summary>The weighted entries at block+0x10, each with its own factor and trigger.</summary>
        public IList<EventTimeModifier> Modifier { get; } = new List<EventTimeModifier>();
    }

    /// <summary>The elector_selection block: the same weighted class plus max_amount at block+0x90 (object+0x138, default 0x7fffffff).</summary>
    public sealed class ElectorSelection : ScoreBlock
    {
        /// <summary>max_amount at object+0x138: caps the retained top electors. Null leaves the existing value (0x7fffffff on a new definition).</summary>
        public int? MaxAmount { get; set; }
    }

    /// <summary>One elector stance: block at +0x00, name std::string at +0x90, icon int at +0xb0.</summary>
    public sealed class ElectorStance : ScoreBlock
    {
        /// <summary>The stance name at +0x90; the engine resolves saved stance choices by this name, so keep existing names stable.</summary>
        public string Name { get; set; } = "";

        /// <summary>The stance icon id at +0xb0 (default 0).</summary>
        public int Icon { get; set; }
    }
}
