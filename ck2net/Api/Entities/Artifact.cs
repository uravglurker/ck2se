using System;
using System.Collections.Generic;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of Artifact: the flag list and the three embedded trigger clauses. The shared modifier block at +0 is the generated Modifiers member; name/desc are never rewritten and flags stay create-only.</summary>
    public sealed partial class Artifact
    {
        public Artifact()
            : base("artifact")
        {
        }

        internal const int kHandMembers = 4;

        /// <summary>The int-token flag list at +0x438 (key flags): interned name tokens, deduplicated; create-only (artifacts copy flags at creation).</summary>
        public IList<string> Flags => List("flags");

        /// <summary>The embedded trigger clause at +0x3B8 (key is_visible), installed through the DefinitionClause seam.</summary>
        public Func<Character, bool>? IsVisible { get; set; }

        /// <summary>The pointer-stored trigger clause at +0x420 (key active), installed through the DefinitionClause seam.</summary>
        public Func<Character, bool>? Active { get; set; }

        /// <summary>The pointer-stored trigger clause at +0x428 (key allowed_gift), installed through the DefinitionClause seam.</summary>
        public Func<Character, bool>? AllowedGift { get; set; }
    }
}
