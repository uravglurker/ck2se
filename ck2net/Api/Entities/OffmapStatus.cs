using System;
using System.Collections.Generic;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of OffmapStatus: the int-token flag list and the embedded is_visible clause. The shared modifier block at +0 is the generated Modifiers member; name/desc are never rewritten.</summary>
    public sealed partial class OffmapStatus
    {
        public OffmapStatus()
            : base("offmap_status")
        {
        }

        internal const int kHandMembers = 2;

        /// <summary>The int-token flag list at +0x420 (key flags): interned name tokens, deduplicated; safe on existing (appends missing tokens).</summary>
        public IList<string> Flags => List("flags");

        /// <summary>The embedded trigger clause at +0x3B8 (key is_visible), installed through the DefinitionClause seam.</summary>
        public Func<Character, bool>? IsVisible { get; set; }
    }
}
