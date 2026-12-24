using System;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of MinorTitle: the kind constructor and the four clause slots a bag cannot be. 0x140A7C820#L150-L158, 0x140A439F0#L52-L59</summary>
    public sealed partial class MinorTitle
    {
        public MinorTitle()
            : base("minor_title")
        {
        }

        internal const int kHandMembers = 4;

        /// <summary>Whether a character may hold it (key token 12735, 0x31bf): the clause at +0x2f8. 0x140A7C820#L150-L155</summary>
        public Func<Character, bool>? AllowedToHold { get; set; }

        /// <summary>Whether it may be granted at all (key token 12736, 0x31c0): the clause at +0x358. 0x140A7C820#L156-L159</summary>
        public Func<Character, bool>? AllowedToGrant { get; set; }

        /// <summary>What the holder gains (key token 10893, 0x2a8d): the effect block at +0x118. 0x140A439F0#L56-L59</summary>
        public Action<Character>? GainEffect { get; set; }

        /// <summary>What the holder loses (key token 10889, 0x2a89): the effect block at +0x178. 0x140A439F0#L52-L55</summary>
        public Action<Character>? LoseEffect { get; set; }
    }
}
