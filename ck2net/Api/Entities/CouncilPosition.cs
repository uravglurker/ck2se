using System;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of CouncilPosition: the kind constructor and any definition relationship.</summary>
    public sealed partial class CouncilPosition
    {
        public CouncilPosition()
            : base("council_position")
        {
        }

        internal const int kHandMembers = 0;
    }
}
