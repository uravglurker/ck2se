using System;

namespace Ck2Net.Api
{
    /// <summary>The name an event saved a scope under: the slot script writes with save_event_target_as = chosen_child and reads back as event_target:chosen_child.</summary>
    public sealed class EventTarget
    {
        private EventTarget(string name) => Name = name;

        /// <summary>The word script writes after event_target:.</summary>
        public string Name { get; }

        /// <summary>Names one event target.</summary>
        public static EventTarget Declare(string name)
        {
            ArgumentNullException.ThrowIfNull(name);
            return new EventTarget(name);
        }

        public override string ToString() => Name;
    }
}
