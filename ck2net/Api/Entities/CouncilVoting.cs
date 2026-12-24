using System;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of CouncilVoting: the kind constructor and any definition relationship.</summary>
    public sealed partial class CouncilVoting
    {
        public CouncilVoting()
            : base("council_voting")
        {
        }

        internal const int kHandMembers = 0;
    }
}
