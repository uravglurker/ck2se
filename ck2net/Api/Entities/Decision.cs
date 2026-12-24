using System;
using System.Collections.Generic;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>One decision definition: the identity is its block key, and every key the census attributes to a decision is a member.</summary>
    public sealed partial class Decision
    {
        public Decision()
            : base("decision")
        {
        }

        internal const int kHandMembers = 13;

        /// <summary>The definition's identity. 3.3.3 has no id key for a decision: the loader files each definition under its block key and inserts it in a name hash (0x14046BE80#L703-L705). 0x14046BE80#L703-L705</summary>
        public string Id
        {
            get => Name;
            set => TrySetId(value);
        }

        /// <summary>Records nothing: the name arrives in the constructor (identity), logged once.</summary>
        public bool TrySetId(string value)
        {
            BaseLog.Refuse(nameof(Decision) + ".Id", "identity");
            return false;
        }

        /// <summary>The section the definition is filed in (census section 1.2: 13 sections over 14 keys, each with its own manager vector pair).</summary>
        public DecisionSection Section
        {
            get => GetBag<DecisionSection>("section", DecisionSection.Decisions);
            set => Set("section", (int)value);
        }

        /// <summary>The clause at decision+0x3b8 (census key potential): whether the row lists.</summary>
        public Func<Character, bool>? Potential { get; set; }

        /// <summary>The clause at decision+0x428 (census key allow): whether the button is live.</summary>
        public Func<Character, bool>? Allow { get; set; }

        private string? _allowTooltip;

        /// <summary>The localisation key the info_icon conditions hover shows for <see cref="Allow"/>:
        /// one condition line, the same line a script custom_tooltip in allow renders. Null or unset
        /// leaves the C# condition undescribed (no line); it needs an Allow condition to wrap.</summary>
        public string? AllowTooltip
        {
            get => _allowTooltip;
            set
            {
                if (value != null && value.Length == 0)
                    throw new ArgumentException("a condition tooltip needs a localisation key", nameof(value));
                _allowTooltip = value;
            }
        }

        /// <summary>The clause at decision+0x4e8 (census key effect): what a click runs.</summary>
        public Action<Character>? Effect { get; set; }

        /// <summary>The effect as ordered statements, each optionally wrapped in its own tooltip line. Use instead of Effect when a statement needs its own wrapper.</summary>
        public Action<EffectBody>? EffectBody { get; set; }

        /// <summary>Sets the tooltip line the whole effect shows: Custom for one named line, Hidden for none.</summary>
        public EffectTooltip? EffectTooltip { get; set; }

        /// <summary>The block at decision+0x608 (census key ai_will_do). 0x140464340#L45-L48</summary>
        public DecisionScore AiWillDo { get; } = new DecisionScore();

        /// <summary>The clause at decision+0x488 (census key revoke_allowed).</summary>
        public Func<Character, bool>? RevokeAllowed { get; set; }

        /// <summary>The clause at decision+0x3a8 (census key from_potential): whether the deciding
        /// character may be offered this decision at all. The engine runs it in the taker's scope
        /// before it enumerates any target (0x14040FEE0#L562-L572), and its own validator answers
        /// "use potential instead" when its filter is 0, i.e. the decision has no target to aim at
        /// (0x140466EC0#L19-L21), so it belongs with a Section the engine offers per target. The
        /// host is stricter than the engine here: it refuses a target slot on the plain `decisions`
        /// block outright. 0x140466370#L219-L233</summary>
        public Func<Character, bool>? FromPotential { get; set; }

        /// <summary>The clause at decision+0x3b0 (census key third_party_potential): whether a
        /// third party is in the list at all. 0x140466370#L329-L339</summary>
        public Func<Character, bool>? ThirdPartyPotential { get; set; }

        /// <summary>The clause at decision+0x3c8 (census key third_party_allow): whether the send
        /// button is live for a third party. 0x140466370#L340-L342</summary>
        public Func<Character, bool>? ThirdPartyAllow { get; set; }

        /// <summary>The weighted block at decision+0x728 (census key third_party_score): the same
        /// class ai_will_do is, whose parser writes an int at +0x88 (0x14082ED00#L49, the unscaled
        /// `factor` store; the day-scaled keys share the slot at #L36) and whose
        /// evaluation is the shared 0x14082EA90. 0x140466370#L354-L356</summary>
        public DecisionScore? ThirdPartyScore { get; set; }

        /// <summary>The block at decision+0x7b8 (census key ai_acceptance): the same weighted class
        /// plus its own yes_threshold at +0x90 and show_maybe_for_human at +0x94
        /// (0x14046D9C0#L10-L24). 0x140466370#L380-L382</summary>
        public AcceptanceScore? AiAcceptance { get; set; }

        /// <summary>A key no arm claims is a modifier name or a trait (census row &lt;any other key&gt;): the fallback stores the pair in the list at decision+0x328.</summary>
        public void Modifier(string name, float value)
        {
            ArgumentNullException.ThrowIfNull(name);
            Set("modifier:" + name, value);
        }
    }

    /// <summary>The decision's ai_will_do block: the engine's weighted CEventModifier shape (base factor at +0x88, a base trigger, and 0x68 modifier entries at +0x10).</summary>
    public class DecisionScore
    {
        /// <summary>The base weight at +0x88, a 1.0-scale float (the engine's ctor stores 0x3F800000 = 1.0). 0x140464340#L45-L48</summary>
        public float Factor { get; set; } = 1.0f;

        /// <summary>The base trigger at +0x28: when it fails the block scores nothing.</summary>
        public Func<Character, bool>? Trigger { get; set; }

        /// <summary>The weighted entries at +0x10, each with its own factor and trigger.</summary>
        public IList<EventTimeModifier> Modifier { get; } = new List<EventTimeModifier>();
    }

    /// <summary>The ai_acceptance block: the same weighted class with two fields of its own.</summary>
    public sealed class AcceptanceScore : DecisionScore
    {
        /// <summary>yes_threshold at block+0x90: the score at which "maybe" becomes "yes"; the
        /// engine's default is 0, which never shows "maybe". 0x14046D9C0#L10-L16</summary>
        public int YesThreshold { get; set; }

        /// <summary>show_maybe_for_human at block+0x94: null leaves the ctor's default.
        /// 0x14046D9C0#L17-L24</summary>
        public bool? ShowMaybeForHuman { get; set; }
    }
}
