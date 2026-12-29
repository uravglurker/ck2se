using System;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The law's script section, mapped to the ctor's flags at +0x910..+0x913.</summary>
    public enum LawSection
    {
        Laws = 0,
        SuccessionLaws = 1,
        GenderLaws = 2,
        DeJureLaws = 3,
    }

    /// <summary>The hand part of Law: the section selector, the parent group, the nine clauses and the four weighted blocks.</summary>
    public sealed partial class Law
    {
        public Law()
            : base("law")
        {
        }

        internal const int kHandMembers = 15;

        /// <summary>The script block the law belongs to (laws, succession_laws, gender_laws, de_jure_laws).</summary>
        public LawSection Section
        {
            get => GetBag<LawSection>("section", LawSection.Laws);
            set => Set("section", (int)value);
        }

        /// <summary>The law_group name; required for a new laws or de_jure_laws law.</summary>
        public string? Group
        {
            get => GetBag<string?>("group", null);
            set
            {
                if (!string.IsNullOrEmpty(value))
                    Set("group", value!);
            }
        }

        /// <summary>The pointer-stored trigger clause at +0x3b8 (key potential, token 0x2aa1): whether the law can be offered at all. A supplied clause replaces the parsed body; omitting it leaves the parsed body alone.</summary>
        public Func<Character, bool>? Potential { get; set; }

        /// <summary>The embedded trigger clause at +0x428 (key allow, token 0x2a69): whether the law is allowed. A supplied clause replaces the parsed children; omitting it leaves them alone.</summary>
        public Func<Character, bool>? Allow { get; set; }

        /// <summary>The embedded trigger clause at +0x488 (key revoke_allowed, token 0x2aba): whether the law may be revoked. A supplied clause replaces the parsed children; omitting it leaves them alone.</summary>
        public Func<Character, bool>? RevokeAllowed { get; set; }

        /// <summary>The pointer-stored trigger clause at +0x3a8 (key from_potential, token 0x2ec5). A supplied clause replaces the parsed body; omitting it leaves the parsed body alone.</summary>
        public Func<Character, bool>? FromPotential { get; set; }

        /// <summary>The pointer-stored trigger clause at +0x3b0 (key third_party_potential, token 0x35b4). A supplied clause replaces the parsed body; omitting it leaves the parsed body alone.</summary>
        public Func<Character, bool>? ThirdPartyPotential { get; set; }

        /// <summary>The embedded trigger clause at +0x3c8 (key third_party_allow, token 0x35b5). A supplied clause replaces the parsed children; omitting it leaves them alone.</summary>
        public Func<Character, bool>? ThirdPartyAllow { get; set; }

        /// <summary>The embedded effect clause at +0x4e8 (key effect, token 0x59): what passing the law runs. A supplied clause replaces the parsed children; omitting it leaves them alone.</summary>
        public Action<Character>? Effect { get; set; }

        /// <summary>The embedded effect clause at +0x5a8 (key revoke_effect, token 0x2aa7). A supplied clause replaces the parsed children; omitting it leaves them alone.</summary>
        public Action<Character>? RevokeEffect { get; set; }

        /// <summary>The embedded effect clause at +0x548 (key pass_effect, token 0x2a8a). A supplied clause replaces the parsed children; omitting it leaves them alone.</summary>
        public Action<Character>? PassEffect { get; set; }

        /// <summary>The weighted block at +0x608 (key ai_will_do, token 0x293e): factor stored as a float at block+0x88. A supplied block replaces the parsed trigger, entries and factor; omitting it leaves the block alone.</summary>
        public DecisionScore? AiWillDo { get; set; }

        /// <summary>The weighted block at +0x698 (key default_selection, token 0x32f5): factor stored as an int at block+0x88; setting it also marks the law byte +0x921 = 1 the way the parser does. A supplied block replaces the parsed trigger, entries and factor; omitting it leaves the block alone.</summary>
        public DecisionScore? DefaultSelection { get; set; }

        /// <summary>The weighted block at +0x728 (key third_party_score, token 0x35ba): factor stored as an int at block+0x88. A supplied block replaces the parsed trigger, entries and factor; omitting it leaves the block alone.</summary>
        public DecisionScore? ThirdPartyScore { get; set; }

        /// <summary>The weighted block at +0x7b8 (key ai_acceptance, token 0x36b0): factor stored as an int at block+0x88, with yes_threshold at +0x90 and show_maybe_for_human at +0x94. A supplied block replaces the parsed trigger, entries and factor; omitting it leaves the block alone. YesThreshold writes +0x90; ShowMaybeForHuman true/false writes +0x94 as 1/0, while null leaves the existing +0x94 byte untouched.</summary>
        public AcceptanceScore? AiAcceptance { get; set; }
    }
}
