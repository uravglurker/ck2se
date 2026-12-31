using System;

namespace Ck2Net.Api
{
    /// <summary>The numeric id range a script namespace numbers its event ids from - what Namespace hands back.</summary>
    public sealed class EventNamespace
    {
        internal EventNamespace(string name, int baseId, string ownerModId, bool accepted)
        {
            Name = name;
            Base = baseId;
            OwnerModId = ownerModId;
            Accepted = accepted;
        }

        /// <summary>The script namespace, the part before the dot in puer.1000.</summary>
        public string Name { get; }

        /// <summary>The first id of the range; Base + ordinal is the id the event is filed at. -1 while the claim is pending Configure and -1 when this handle is invalid.</summary>
        public int Base { get; internal set; }

        /// <summary>The claim was accepted: true while Configure runs on a claimed name, and true after apply when the range was taken or found; false for a refused or failed handle.</summary>
        public bool IsValid => Accepted;

        internal bool Accepted { get; set; }

        internal string OwnerModId { get; }

        /// <summary>Builds one event at ordinal, files it at Base + ordinal after Configure returns and answers its script id, Name.ordinal.</summary>
        public string Event(int ordinal, Action<Event> body)
        {
            ArgumentNullException.ThrowIfNull(body);

            string name = Name + "." + ordinal;
            var definition = new Event(name);
            body(definition);
            Ck2NetRuntime.QueueEvent(name, this, ordinal, definition);
            return name;
        }
    }
}
