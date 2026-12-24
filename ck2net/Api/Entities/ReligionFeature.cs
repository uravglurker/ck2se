using System;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of ReligionFeature: the kind constructor and any definition relationship.</summary>
    public sealed partial class ReligionFeature
    {
        public ReligionFeature()
            : base("religion_feature")
        {
        }

        internal const int kHandMembers = 0;
    }
}
