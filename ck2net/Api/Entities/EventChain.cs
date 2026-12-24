namespace Ck2Net.Api
{
    /// <summary>The chain slots a fire hands the fired event. Only FROM is settable; anything left
    /// unset keeps the fire's default - the firing body's base scope, which is what a script
    /// <c>character_event = { id = X }</c> leaves in the callee's FROM.</summary>
    public sealed class EventChain
    {
        private Character _from;
        private bool _fromSet;

        /// <summary>The event-chain caller (<c>FROM</c> in script): the character the fired event
        /// reads as its sender. Setting it overrides the default; THIS, ROOT and PREV keep the
        /// default the engine's own fire leaves.</summary>
        public Character FROM
        {
            get => _from;
            set
            {
                _from = value;
                _fromSet = true;
            }
        }

        internal bool FromSet => _fromSet;
    }
}
