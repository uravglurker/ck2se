using System;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of Government: the kind constructor and any definition relationship.</summary>
    public sealed partial class Government
    {
        public Government()
            : base("government")
        {
        }

        internal const int kHandMembers = 0;
    }
}
