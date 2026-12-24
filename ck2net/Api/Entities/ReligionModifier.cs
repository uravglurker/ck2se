using System;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of ReligionModifier: the kind constructor and any definition relationship.</summary>
    public sealed partial class ReligionModifier
    {
        public ReligionModifier()
            : base("religion_modifier")
        {
        }

        internal const int kHandMembers = 0;
    }
}
