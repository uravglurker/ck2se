using System;
using System.Collections.Generic;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of Bloodline: the flag list and the embedded active trigger clause. The shared modifier block at +0 is the generated Modifiers member; name/desc are never rewritten and flags stay create-only.</summary>
    public sealed partial class Bloodline
    {
        public Bloodline()
            : base("bloodline")
        {
        }

        internal const int kHandMembers = 2;

        /// <summary>The int-token flag list at +0x420 (key flags): interned name tokens, deduplicated; create-only (bloodlines copy flags at creation).</summary>
        public IList<string> Flags => List("flags");

        /// <summary>The embedded trigger clause at +0x460 (key active), installed through the DefinitionClause seam.</summary>
        public Func<Character, bool>? Active { get; set; }
    }
}
