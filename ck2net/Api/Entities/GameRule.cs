using System;
using System.Collections.Generic;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of game_rule: the three keys the parser writes on the rule itself. The
    /// engine's check reads none of them - it compares the id of the option's name with the id the
    /// player holds (0x140730F40) - but the rules screen shows the title, groups the rule and lists
    /// the options.</summary>
    public sealed partial class GameRule
    {
        public GameRule()
            : base("game_rule")
        {
        }

        internal const int kHandMembers = 3;

        /// <summary>The title's localisation key: key <c>name</c> (token 0x1b) assigns it into the
        /// std::string at +0x30. The read-only <c>Title</c> is the identity read of the same
        /// field. 0x140730910#L24-L33</summary>
        public string TitleKey
        {
            get => GetBag<string>("name", default!);
            set => Set("name", value);
        }

        /// <summary>The rule's groups: key <c>group</c> (token 0x3f) appends to the
        /// std::vector&lt;std::string&gt; at +0x70, so a rule may sit in several. 0x140730910#L35-L92</summary>
        public IList<string> Groups => List("group");

        /// <summary>One option: key <c>option</c> (token 0x287b) pushes a 0x60-byte record into the
        /// rule's vector at +0x18 - the name's token id at +0x10, the text key at +0x18 and the desc
        /// key at +0x38. The three strings travel as one triplet in the option list, and a rule with
        /// no option is refused. 0x140730910#L94-L112</summary>
        public void AddOption(string name, string text, string desc)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(text);
            ArgumentNullException.ThrowIfNull(desc);

            IList<string> options = List("option");
            options.Add(name);
            options.Add(text);
            options.Add(desc);
        }
    }
}
