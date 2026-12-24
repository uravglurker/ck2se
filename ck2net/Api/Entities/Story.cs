using System;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of Story: the kind constructor and any definition relationship.</summary>
    public sealed partial class Story
    {
        public Story()
            : base("story")
        {
        }

        internal const int kHandMembers = 0;
    }
}
