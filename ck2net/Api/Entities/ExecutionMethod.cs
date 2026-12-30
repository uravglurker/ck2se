using System;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of ExecutionMethod: the embedded trigger clause, the int-factor weighted block and the embedded extra_effect. The kind has no name or identity in the engine (the object is a vector entry), so a declaration is append-only: the declaration name passed to <c>net.ExecutionMethod</c> is only a mod-unique declaration key and is never written to the object.</summary>
    public sealed partial class ExecutionMethod
    {
        public ExecutionMethod()
            : base("execution_method")
        {
        }

        internal const int kHandMembers = 3;

        /// <summary>The embedded trigger clause at +0x18 (key trigger, token 0x2877), installed through the DefinitionClause seam; evaluated in selection.</summary>
        public Func<Character, bool>? Trigger { get; set; }

        /// <summary>The int-factor weighted block at +0x78 (key weight_multiplier, token 0x2879): the selection weight. Supplying a block replaces the parsed trigger, entries and factor wholesale; omitting it leaves the block alone.</summary>
        public ScoreBlock? WeightMultiplier { get; set; }

        /// <summary>The embedded effect block at +0x108 (key extra_effect, token 0x33d4), installed through the DefinitionClause seam; executed when this method is picked.</summary>
        public Action<Character>? ExtraEffect { get; set; }
    }
}
