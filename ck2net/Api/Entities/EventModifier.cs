using System;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of EventModifier: the kind constructor and any definition relationship.</summary>
    public sealed partial class EventModifier
    {
        public EventModifier()
            : base("event_modifier")
        {
        }

        internal const int kHandMembers = 0;

        /// <summary>The tooltip icon index (key icon, token 179 = 0xb3): the integer the vocabulary parser stores at +0x340. 0x14086D420#L28-L32</summary>
        public int Icon
        {
            get => _icon;
            set
            {
                _icon = value;
                Set("icon", value);
            }
        }

        private int _icon;
    }
}
