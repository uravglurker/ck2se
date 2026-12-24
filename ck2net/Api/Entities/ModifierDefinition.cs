using System;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of ModifierDefinition: the kind constructor and any definition relationship.</summary>
    public sealed partial class ModifierDefinition
    {
        public ModifierDefinition()
            : base("modifier_definition")
        {
        }

        internal const int kHandMembers = 0;
    }
}
