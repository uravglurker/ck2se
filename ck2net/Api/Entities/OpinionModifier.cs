using System;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of OpinionModifier: the kind constructor and any definition relationship.</summary>
    public sealed partial class OpinionModifier
    {
        public OpinionModifier()
            : base("opinion_modifier")
        {
        }

        internal const int kHandMembers = 0;

        /// <summary>The modifier's opinion contribution in script points (key opinion, token 11102 = 0x2b5e): the integer the parser stores at +0x54. 0x1408B1130#L31-L33</summary>
        public int Opinion
        {
            get
            {
                for (int index = Values.Count - 1; index >= 0; --index)
                {
                    if (string.Equals(Values[index].Field, "opinion", StringComparison.Ordinal) &&
                        Values[index].Value is int value)
                        return value;
                }
                return 0;
            }
            set => Set("opinion", value);
        }
    }
}
