using System;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of TriggeredModifier: the kind constructor and any definition relationship.</summary>
    public sealed partial class TriggeredModifier
    {
        public TriggeredModifier()
            : base("triggered_modifier")
        {
        }

        internal const int kHandMembers = 0;
    }
}
