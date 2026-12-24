using System;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>One option of an Event: text key, gate, tooltip and effect.</summary>
    public sealed partial class EventOption
    {
        public EventOption()
            : base("event_option")
        {
        }

        internal const int kHandMembers = 4;

        /// <summary>The option's localisation key (census key name, option+0x160).</summary>
        public string Text
        {
            get => GetBag<string>("name", string.Empty);
            set => Set("name", value);
        }

        /// <summary>The clause at option+0xa0 (census key trigger).</summary>
        public Func<Character, bool>? Trigger { get; set; }

        /// <summary>The weighted ai_chance block at option+0x10, the same CEventModifier class as the decision's ai_will_do. 0x1406C5140#L15-L17</summary>
        public DecisionScore AiChance { get; } = new DecisionScore();

        /// <summary>The effect body at option+0x100 (census row option.&lt;any effect key&gt;): every key the option parser does not claim reaches its default arm and is compiled into this body.</summary>
        public Action<Character>? Effect { get; set; }

        /// <summary>The effect as ordered statements, each optionally wrapped in its own tooltip line. Use instead of Effect when a statement needs its own wrapper.</summary>
        public Action<EffectBody>? EffectBody { get; set; }

        /// <summary>Sets the tooltip line the whole option effect shows: Custom for one named line, Hidden for none.</summary>
        public EffectTooltip? EffectTooltip { get; set; }
    }
}
