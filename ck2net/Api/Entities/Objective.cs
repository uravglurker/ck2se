using System;
using System.Collections.Generic;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of Objective: the three trait-id lists, the two int-factor weighted blocks and the eleven trigger/effect clauses. The shared modifier block at +0 is the generated Modifiers member; name/desc are never rewritten and the category (name prefix at load) plus the ordinal are loader-owned.</summary>
    public sealed partial class Objective
    {
        public Objective()
            : base("objective")
        {
        }

        internal const int kHandMembers = 16;

        /// <summary>The trait-id vector at +0x408 (key potential_traits, token 0x3371): trait names resolved to ids; create-only (resolved to ids at parse).</summary>
        public IList<string> PotentialTraits => List("potential_traits");

        /// <summary>The trait-id vector at +0x420 (key good_traits, token 0x34e2): trait names resolved to ids; create-only.</summary>
        public IList<string> GoodTraits => List("good_traits");

        /// <summary>The trait-id vector at +0x438 (key bad_traits, token 0x34e3): trait names resolved to ids; create-only.</summary>
        public IList<string> BadTraits => List("bad_traits");

        /// <summary>The int-factor weighted block at +0x450 (key chance, token 0x299c): the selection chance. Supplying a block replaces the parsed trigger, entries and factor wholesale; omitting it leaves the block alone.</summary>
        public ScoreBlock? Chance { get; set; }

        /// <summary>The int-factor weighted block at +0x4e0 (key membership, token 0x2e9d): the faction membership score. Supplying a block replaces the parsed trigger, entries and factor wholesale; omitting it leaves the block alone.</summary>
        public ScoreBlock? Membership { get; set; }

        /// <summary>The pointer-stored trigger clause at +0x570 (key abort, token 0x2a75): lazily allocated 0x60 block, installed through the DefinitionClause seam.</summary>
        public Func<Character, bool>? Abort { get; set; }

        /// <summary>The pointer-stored trigger clause at +0x578 (key potential, token 0x2aa1): lazily allocated 0x60 block, installed through the DefinitionClause seam.</summary>
        public Func<Character, bool>? Potential { get; set; }

        /// <summary>The pointer-stored trigger clause at +0x580 (key target_potential, token 0x3250): lazily allocated 0x60 block, installed through the DefinitionClause seam.</summary>
        public Func<Character, bool>? TargetPotential { get; set; }

        /// <summary>The embedded trigger clause at +0x588 (key allow, token 0x2a69), installed through the DefinitionClause seam.</summary>
        public Func<Character, bool>? Allow { get; set; }

        /// <summary>The embedded trigger clause at +0x5e8 (key allow_join, token 0x3002), installed through the DefinitionClause seam.</summary>
        public Func<Character, bool>? AllowJoin { get; set; }

        /// <summary>The embedded trigger clause at +0x648 (key player_allow, token 0x2a3d), installed through the DefinitionClause seam.</summary>
        public Func<Character, bool>? PlayerAllow { get; set; }

        /// <summary>The embedded trigger clause at +0x6a8 (key success, token 0x27ba), installed through the DefinitionClause seam.</summary>
        public Func<Character, bool>? Success { get; set; }

        /// <summary>The embedded trigger clause at +0x708 (key society_plot, token 0x3530), installed through the DefinitionClause seam.</summary>
        public Func<Character, bool>? SocietyPlot { get; set; }

        /// <summary>The embedded effect block at +0x768 (key effect, token 0x59), installed through the DefinitionClause seam.</summary>
        public Action<Character>? Effect { get; set; }

        /// <summary>The embedded effect block at +0x7c8 (key abort_effect, token 0x2ca9), installed through the DefinitionClause seam.</summary>
        public Action<Character>? AbortEffect { get; set; }

        /// <summary>The embedded effect block at +0x828 (key creation_effect, token 0x2bec), installed through the DefinitionClause seam.</summary>
        public Action<Character>? CreationEffect { get; set; }
    }
}
