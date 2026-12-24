using System;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of Building: the kind constructor, the definition relationships and the two clauses a bag cannot be. 0x140C352D0#L21-L22</summary>
    public sealed partial class Building
    {
        public Building()
            : base("building")
        {
        }

        internal const int kHandMembers = 2;

        /// <summary>The potential clause (key token 10913, 0x2aa1), the block the engine asks before it offers the building at all. 0x140188160#L87-L96</summary>
        public Func<Character, bool>? Potential { get; set; }

        /// <summary>The trigger clause (key token 10359, 0x2877): the technology or condition gate on building it, such as TECH_CONSTRUCTION = 3. 0x140189DF0#L21-L25</summary>
        public Func<Character, bool>? Trigger { get; set; }
    }
}
