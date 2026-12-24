using System;

namespace Ck2Net.Api
{
    /// <summary>The numeric id range a script namespace numbers its event ids from - what Namespace hands back.</summary>
    public sealed class EventNamespace
    {
        internal EventNamespace(string name, int baseId)
        {
            Name = name;
            Base = baseId;
        }

        /// <summary>The script namespace, the part before the dot in puer.1000.</summary>
        public string Name { get; }

        /// <summary>The first id of the range; Base + ordinal is the id the event is filed at. -1 when this handle is invalid.</summary>
        public int Base { get; }

        /// <summary>The range was taken (or found) for this mod.</summary>
        public bool IsValid => Base >= 0;

        /// <summary>Builds one event at ordinal, files it at Base + ordinal and answers its script id, Name.ordinal.</summary>
        public string Event(int ordinal, Action<Event> body)
        {
            ArgumentNullException.ThrowIfNull(body);

            string name = Name + "." + ordinal;
            var definition = new Event(name);
            body(definition);
            Ck2NetRuntime.RegisterEvent(name, this, ordinal, definition);
            return name;
        }
    }
}
