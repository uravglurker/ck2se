namespace Ck2Net.Api
{
    /// <summary>The block name an event is declared with: one int32 at event+0x1F8, and the only thing that picks the window. 0x1406CC5B0#L540-L562</summary>
    public enum EventKind
    {
        /// <summary>character_event: EventWindowCharacter, the default the ctor seeds.</summary>
        Character = 0,

        /// <summary>long_character_event: EventWindowLongCharacter.</summary>
        LongCharacter = 1,

        /// <summary>narrative_event: EventWindowNarrative.</summary>
        Narrative = 2,

        /// <summary>letter_event: EventWindowLetter.</summary>
        Letter = 3,

        /// <summary>province_event: EventWindowProvince, and the one kind whose fire arm is a province scope.</summary>
        Province = 4,

        /// <summary>diploresponse_event: EventWindowLetter, skipped by the created-instance record.</summary>
        DiploResponse = 5,

        /// <summary>unit_event: EventWindowCharacter.</summary>
        Unit = 6,

        /// <summary>society_quest_event: EventWindowSocietyQuest.</summary>
        SocietyQuest = 7,
    }
}
