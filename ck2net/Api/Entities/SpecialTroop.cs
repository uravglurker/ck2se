using System;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of SpecialTroop: the kind constructor and any definition relationship.</summary>
    public sealed partial class SpecialTroop
    {
        public SpecialTroop()
            : base("special_troop")
        {
        }

        internal const int kHandMembers = 0;
    }
}
