using System;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of ReligionFeature: the three child clauses/effect and the int-factor ai_will_do block. Group, Picture and Flag are generated bag members; a child is declared under its group through net.ReligionFeature (nested feature list).</summary>
    public sealed partial class ReligionFeature
    {
        public ReligionFeature()
            : base("religion_feature")
        {
        }

        internal const int kHandMembers = 4;

        /// <summary>The embedded trigger clause at +0x38 (key trigger, token 0x2877), installed through the DefinitionClause seam.</summary>
        public Func<Character, bool>? Trigger { get; set; }

        /// <summary>The embedded trigger clause at +0x98 (key potential, token 0x2aa1), installed through the DefinitionClause seam.</summary>
        public Func<Character, bool>? Potential { get; set; }

        /// <summary>The embedded effect block at +0xf8 (key effect, token 0x59), installed through the DefinitionClause seam; the engine runs it as the feature effect (FUN_1409C47C0).</summary>
        public Action<Character>? Effect { get; set; }

        /// <summary>The int-factor weighted block at +0x158 (key ai_will_do, token 0x293e; factor at block+0x88 = +0x1e0 default 1). Supplying a block replaces the parsed trigger, entries and factor wholesale; omitting it leaves the block alone.</summary>
        public ScoreBlock? AiWillDo { get; set; }
    }
}
