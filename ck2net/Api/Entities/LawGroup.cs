using System;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of LawGroup: the kind constructor and any definition relationship.</summary>
    public sealed partial class LawGroup
    {
        public LawGroup()
            : base("law_group")
        {
        }

        internal const int kHandMembers = 0;
    }
}
