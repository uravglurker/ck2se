using System;
using System.Collections.Generic;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of CbType: the five embedded trigger clauses, the eighteen effect blocks, the five float-factor weighted blocks and the display-key Title/Description pair.</summary>
    public sealed partial class CbType
    {
        public CbType()
            : base("cb_type")
        {
        }

        internal const int kHandMembers = 28;

        /// <summary>The display localisation key at +0x60 (script key name): the script name value when set, otherwise the block name.</summary>
        public string Title => string.IsNullOrEmpty(TitleKey) ? _name : TitleKey;

        /// <summary>The display localisation description key: <see cref="Title"/> + "_desc".</summary>
        public string Description => Title + "_desc";

        /// <summary>The embedded trigger clause at +0x80 (key is_valid, token 0x2b89): whether this casus belli is valid at all.</summary>
        public Func<Character, bool>? IsValid { get; set; }

        /// <summary>The embedded trigger clause at +0xe0 (key is_valid_title, token 0x2b88): whether this casus belli is valid against the target title.</summary>
        public Func<Character, bool>? IsValidTitle { get; set; }

        /// <summary>The embedded trigger clause at +0x140 (key can_use, token 0x2d62): whether the attacker can use this casus belli.</summary>
        public Func<Character, bool>? CanUse { get; set; }

        /// <summary>The embedded trigger clause at +0x1a0 (key can_use_gui, token 0x2d63): the GUI usability check.</summary>
        public Func<Character, bool>? CanUseGui { get; set; }

        /// <summary>The embedded trigger clause at +0x200 (key can_use_title, token 0x2d64): whether the casus belli can be used on this title.</summary>
        public Func<Character, bool>? CanUseTitle { get; set; }

        /// <summary>The embedded effect block at +0x260 (key on_add, token 0x2b80).</summary>
        public Action<Character>? OnAdd { get; set; }

        /// <summary>The embedded effect block at +0x2c0 (key on_add_title, token 0x2b84).</summary>
        public Action<Character>? OnAddTitle { get; set; }

        /// <summary>The embedded effect block at +0x320 (key on_add_posttitle, token 0x2e0f).</summary>
        public Action<Character>? OnAddPosttitle { get; set; }

        /// <summary>The embedded effect block at +0x380 (key on_success, token 0x2b81).</summary>
        public Action<Character>? OnSuccess { get; set; }

        /// <summary>The embedded effect block at +0x3e0 (key on_success_title, token 0x2b85).</summary>
        public Action<Character>? OnSuccessTitle { get; set; }

        /// <summary>The embedded effect block at +0x440 (key on_success_posttitle, token 0x2e10).</summary>
        public Action<Character>? OnSuccessPosttitle { get; set; }

        /// <summary>The embedded effect block at +0x4a0 (key on_fail, token 0x2b82).</summary>
        public Action<Character>? OnFail { get; set; }

        /// <summary>The embedded effect block at +0x500 (key on_fail_title, token 0x2b86).</summary>
        public Action<Character>? OnFailTitle { get; set; }

        /// <summary>The embedded effect block at +0x560 (key on_fail_posttitle, token 0x2e11).</summary>
        public Action<Character>? OnFailPosttitle { get; set; }

        /// <summary>The embedded effect block at +0x5c0 (key on_reverse_demand, token 0x2b83).</summary>
        public Action<Character>? OnReverseDemand { get; set; }

        /// <summary>The embedded effect block at +0x620 (key on_reverse_demand_title, token 0x2b87).</summary>
        public Action<Character>? OnReverseDemandTitle { get; set; }

        /// <summary>The embedded effect block at +0x680 (key on_reverse_demand_posttitle, token 0x2e12).</summary>
        public Action<Character>? OnReverseDemandPosttitle { get; set; }

        /// <summary>The embedded effect block at +0x6e0 (key on_attacker_leader_death, token 0x2bee).</summary>
        public Action<Character>? OnAttackerLeaderDeath { get; set; }

        /// <summary>The embedded effect block at +0x740 (key on_defender_leader_death, token 0x2bef).</summary>
        public Action<Character>? OnDefenderLeaderDeath { get; set; }

        /// <summary>The embedded effect block at +0x7a0 (key on_thirdparty_death, token 0x2bf0).</summary>
        public Action<Character>? OnThirdpartyDeath { get; set; }

        /// <summary>The embedded effect block at +0x800 (key on_invalidation, token 0x328a).</summary>
        public Action<Character>? OnInvalidation { get; set; }

        /// <summary>The embedded effect block at +0x860 (key on_invalidation_title, token 0x37c8).</summary>
        public Action<Character>? OnInvalidationTitle { get; set; }

        /// <summary>The embedded effect block at +0x8c0 (key on_invalidation_posttitle, token 0x37c9).</summary>
        public Action<Character>? OnInvalidationPosttitle { get; set; }

        /// <summary>The float-factor weighted block at +0x920 (key attacker_ai_victory_worth, token 0x2cdd).</summary>
        public FloatScoreBlock? AttackerAiVictoryWorth { get; set; }

        /// <summary>The float-factor weighted block at +0x9b0 (key attacker_ai_defeat_worth, token 0x2cde).</summary>
        public FloatScoreBlock? AttackerAiDefeatWorth { get; set; }

        /// <summary>The float-factor weighted block at +0xa40 (key defender_ai_victory_worth, token 0x2cdf).</summary>
        public FloatScoreBlock? DefenderAiVictoryWorth { get; set; }

        /// <summary>The float-factor weighted block at +0xad0 (key defender_ai_defeat_worth, token 0x2ce0).</summary>
        public FloatScoreBlock? DefenderAiDefeatWorth { get; set; }

        /// <summary>The float-factor weighted block at +0xc40 (key ai_will_do, token 0x293e).</summary>
        public FloatScoreBlock? AiWillDo { get; set; }
    }

    /// <summary>One float-factor weighted block: base factor at block+0x88 (32-bit float, default 1.0), base trigger at +0x28 and 0x68-byte modifier entries at +0x10. Used by the cb_type worth blocks.</summary>
    public sealed class FloatScoreBlock
    {
        /// <summary>The base factor written as a 32-bit float at block+0x88; default 1.0.</summary>
        public float Factor { get; set; } = 1.0f;

        /// <summary>The base trigger at block+0x28: when it fails the block scores nothing. Null leaves an always-true trigger.</summary>
        public Func<Character, bool>? Trigger { get; set; }

        /// <summary>The weighted entries at block+0x10, each with its own factor and trigger.</summary>
        public IList<EventTimeModifier> Modifier { get; } = new List<EventTimeModifier>();
    }
}
