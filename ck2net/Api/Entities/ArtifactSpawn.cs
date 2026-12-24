using System;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of ArtifactSpawn: the kind constructor and any definition relationship.</summary>
    public sealed partial class ArtifactSpawn
    {
        public ArtifactSpawn()
            : base("artifact_spawn")
        {
        }

        internal const int kHandMembers = 0;
    }
}
