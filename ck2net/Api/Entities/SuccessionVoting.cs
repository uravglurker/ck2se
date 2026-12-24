using System;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of SuccessionVoting: the kind constructor and any definition relationship.</summary>
    public sealed partial class SuccessionVoting
    {
        public SuccessionVoting()
            : base("succession_voting")
        {
        }

        internal const int kHandMembers = 0;
    }
}
