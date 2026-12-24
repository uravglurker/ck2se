using System;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of OnAction: the kind constructor and any definition relationship.</summary>
    public sealed partial class OnAction
    {
        public OnAction()
            : base("on_action")
        {
        }

        internal const int kHandMembers = 0;
    }
}
