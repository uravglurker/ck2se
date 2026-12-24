using System;
using System.Collections.Generic;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>One event definition: every key the census attributes to an event, typed.</summary>
    public sealed partial class Event
    {
        public Event()
            : base("event")
        {
        }

        internal const int kHandMembers = 13;

        private EventTimeBlock? _meanTimeToHappen;
        private EventTimeBlock? _weightMultiplier;

        /// <summary>The event's script id (the census key id). The engine slots at +0x280/+0x2a0 hold the source file path and source line for parsed events; runtime-registered events fill from the host event table (see docs/ck2net-http.md, "GET /game/events/active").</summary>
        public string Id
        {
            get => GetBag<string>("id", string.Empty);
            set => TrySetId(value);
        }

        /// <summary>Records nothing: the loader owns the id (no-mutator), logged once.</summary>
        public bool TrySetId(string value)
        {
            BaseLog.Refuse(nameof(Event) + ".Id", "no-mutator");
            return false;
        }

        /// <summary>The gender gate at +0x2bc bits 18-19 (census keys only_men and only_women): one 2-bit field, not two booleans.</summary>
        public EventGender Gender
        {
            get
            {
                // The last of the two keys wins: only_men clears what only_women set.
                EventGender answer = EventGender.Both;
                IReadOnlyList<ContentValue> values = Values;
                for (int index = 0; index < values.Count; index += 1)
                {
                    if (string.Equals(values[index].Field, "only_men", StringComparison.Ordinal))
                        answer = EventGender.Men;
                    else if (string.Equals(values[index].Field, "only_women", StringComparison.Ordinal))
                        answer = EventGender.Women;
                }
                return answer;
            }
            set => TrySetGender(value);
        }

        /// <summary>Records the key the value names: only_men for Men, only_women for Women.</summary>
        public bool TrySetGender(EventGender value)
        {
            switch (value)
            {
                case EventGender.Men:
                    Set("only_men", 0);
                    return true;
                case EventGender.Women:
                    Set("only_women", 1);
                    return true;
                default:
                    BaseLog.Refuse(nameof(Event) + ".Gender", "derived");
                    return false;
            }
        }

        /// <summary>The pre-trigger gate at +0xf8 (census key trigger).</summary>
        public Func<Character, bool>? Trigger { get; set; }

        /// <summary>The block name's one effect, event+0x1F8 (0x1406CC5B0#L540-L562): it picks the window, not the fire path.</summary>
        public EventKind Kind { get; set; }

        /// <summary>The effect body the engine runs before it offers the options (census key immediate): the block the parser stores at event+0xe0 as its own 0x1B8 CEventOption. 0x1406C7DD0#L921-L932</summary>
        public Action<Character>? Immediate { get; set; }

        /// <summary>The block at +0x2bc bits 14-15 (census key offmap): a block of one keyword, allow or only, so the member records the keyword.</summary>
        public string Offmap
        {
            get => GetBag<string>("offmap", string.Empty);
            set => Set("offmap", value);
        }

        /// <summary>The options at event+0x150 (census key option), in declaration order.</summary>
        public IList<EventOption> Options { get; } = new List<EventOption>();

        /// <summary>Appends one option; the pick path runs only the chosen one.</summary>
        public EventOption Option(Action<EventOption> body)
        {
            ArgumentNullException.ThrowIfNull(body);
            var option = new EventOption();
            body(option);
            Options.Add(option);
            return option;
        }

        /// <summary>The time block at +0x168 (census key mean_time_to_happen).</summary>
        public EventTimeBlock MeanTimeToHappen =>
            _meanTimeToHappen ??= new EventTimeBlock(this, "mean_time_to_happen");

        /// <summary>The same object under the other spelling (census key weight_multiplier); declaring both is a scripting error the engine reports.</summary>
        public EventTimeBlock WeightMultiplier =>
            _weightMultiplier ??= new EventTimeBlock(this, "weight_multiplier");

        /// <summary>The list form of desc (census keys desc.text, desc.trigger, desc.picture): a vector of weighted 0xd0 entries at event+0x108.</summary>
        public IList<EventTextEntry> DescEntries { get; } = new List<EventTextEntry>();

        /// <summary>The list form of title (census keys title.text, title.trigger): the same 0xd0 entry class at event+0x120, entries of { trigger text }.</summary>
        public IList<EventTextEntry> TitleEntries { get; } = new List<EventTextEntry>();

        /// <summary>The list form of picture (census keys picture.picture, picture.trigger): the same 0xd0 entry class at event+0x138, entries of { trigger picture }.</summary>
        public IList<EventTextEntry> PictureEntries { get; } = new List<EventTextEntry>();

        /// <summary>The 0x68 entries of mean_time_to_happen.modifier (census key).</summary>
        public IList<EventTimeModifier> MeanTimeToHappenModifier { get; } = new List<EventTimeModifier>();

        /// <summary>The 0x68 entries of weight_multiplier.modifier (census key).</summary>
        public IList<EventTimeModifier> WeightMultiplierModifier { get; } = new List<EventTimeModifier>();

        internal int GetTimeInt(string key, string field) => GetBag<int>(key + "." + field, 0);

        internal void SetTime<T>(string key, string field, T value) => Set(key + "." + field, value);
    }

    /// <summary>A time block (CEventModifier at +0x168): months, days, years, factor and the weighted entries.</summary>
    public sealed class EventTimeBlock
    {
        private readonly Event _owner;
        private readonly string _key;

        internal EventTimeBlock(Event owner, string key)
        {
            _owner = owner;
            _key = key;
        }

        /// <summary>The block key: mean_time_to_happen or weight_multiplier.</summary>
        public string Key => _key;

        /// <summary>Days = n * 30 (census key months).</summary>
        public int Months
        {
            get => _owner.GetTimeInt(_key, "months");
            set => _owner.SetTime(_key, "months", value);
        }

        /// <summary>Days (census key days).</summary>
        public int Days
        {
            get => _owner.GetTimeInt(_key, "days");
            set => _owner.SetTime(_key, "days", value);
        }

        /// <summary>Days = n * 365 (census key years).</summary>
        public int Years
        {
            get => _owner.GetTimeInt(_key, "years");
            set => _owner.SetTime(_key, "years", value);
        }

        /// <summary>The block's own factor (census key factor). 0x14082ed00#L48-L49</summary>
        public int Factor
        {
            get => _owner.GetTimeInt(_key, "factor");
            set => _owner.SetTime(_key, "factor", value);
        }

        /// <summary>The weighted entries of the block (census key modifier).</summary>
        public IList<EventTimeModifier> Modifier =>
            _key == "weight_multiplier" ? _owner.WeightMultiplierModifier : _owner.MeanTimeToHappenModifier;
    }

    /// <summary>One 0xd0 weighted entry of desc, title or picture.</summary>
    public sealed class EventTextEntry
    {
        /// <summary>The clause the entry carries, or null for an unconditional entry.</summary>
        public Func<Character, bool>? Trigger { get; set; }

        /// <summary>The localisation key (desc/title entries); null for a picture entry.</summary>
        public string? Text { get; set; }

        /// <summary>The gfx name (picture entries); null for a desc/title entry.</summary>
        public string? Picture { get; set; }
    }

    /// <summary>One 0x68 entry of a time block's modifier list.</summary>
    public sealed class EventTimeModifier
    {
        /// <summary>The entry's factor in the engine's own thousandths store: 1000 is 1.0x, 950 is 0.95x, 2000 is 2.0x.</summary>
        public float Factor { get; set; } = 1000f;

        /// <summary>The clause the entry carries, or null for an unconditional weight.</summary>
        public Func<Character, bool>? Trigger { get; set; }
    }
}
