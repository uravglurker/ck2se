using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of WonderStage: the nested 0x7d0 stage sub-object is not a carried content kind; the base exists only for the modifier-block evidence rows.</summary>
    public sealed partial class WonderStage
    {
        public WonderStage()
            : base("wonder_stage")
        {
        }

        internal const int kHandMembers = 0;
    }
}
