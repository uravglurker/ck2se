using System;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of JobAction: the kind constructor and any definition relationship.</summary>
    public sealed partial class JobAction
    {
        public JobAction()
            : base("job_action")
        {
        }

        internal const int kHandMembers = 0;
    }
}
