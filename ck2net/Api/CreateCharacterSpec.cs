using System.Collections.Generic;

namespace Ck2Net.Api
{
    /// <summary>`create_character = { ... }`: the fields the effect's parse arm stores on its object
    /// (0x1405C10E0) and the execute body reads before its one engine creator call (0x1405C1940).
    /// Everything unset keeps the engine's own default: age 0, male, no random traits, the scope's
    /// culture and religion, no dynasty, no explicit name, no dna, no traits.</summary>
    public sealed class CreateCharacterSpec
    {
        /// <summary>`age = N`: the age the creator's +0x54 word carries. A negative value makes the
        /// engine pick its own random age (0x140362B00#L115-L180); 0 is a newborn, which is the
        /// script field's own default (the ctor writes +0xb0 = 0).</summary>
        public int Age { get; set; }

        /// <summary>`female = yes`: the +0x50 sex byte the creator writes into the +0x1e9 sex bit.</summary>
        public bool Female { get; set; }

        /// <summary>`random_traits = yes`: the +0x53 byte that makes the creator randomise the
        /// attributes and traits (0x140362B00#L532+).</summary>
        public bool RandomTraits { get; set; }

        /// <summary>`attributes = { ... }`: the five bytes at +0x70..+0x74, applied after the creator
        /// like the execute body's own write at +0x1e1..+0x1e5 (0x1405C1940#L457-L465). A value of 0
        /// is skipped exactly as the body's `0 &lt; byte` test skips it; a value above 100 is clamped.</summary>
        public CharacterAttributes? Attributes { get; set; }

        /// <summary>`name = X`: written into the character's own name string at +0x38. Null keeps the
        /// name the engine's creator generated.</summary>
        public string? Name { get; set; }

        /// <summary>`culture = X`: a culture name resolved through the culture registry. Null (or
        /// empty) takes the scope character's own culture (+0x170), as the clause default does.</summary>
        public string? Culture { get; set; }

        /// <summary>`religion = X`: a religion name resolved through the religion registry. Null (or
        /// empty) takes the scope character's own religion (+0x168).</summary>
        public string? Religion { get; set; }

        /// <summary>`dynasty = N`: the numeric dynasty id; 0 is NONE. An id the registry does not
        /// hold answers the engine's NO_DYNASTY singleton, exactly as its own clause resolver does
        /// (0x1406E8DB0#L104-L120).</summary>
        public long Dynasty { get; set; }

        /// <summary>`dna = X`: the string's bytes go into the character's own +0x178 vector, the way
        /// the execute body moves the parsed +0x80 vector (0x1405C1940#L436-L441).</summary>
        public string? Dna { get; set; }

        /// <summary>`trait = X`, repeatable: each name is resolved and inserted through the engine's
        /// own add-trait writer, the same call the execute body makes for its +0xd0 list.</summary>
        public IReadOnlyList<string>? Traits { get; set; }

        /// <summary>`father = <scope>`: the character the creator records as the father. Null leaves
        /// the engine's empty parent.</summary>
        public Character? Father { get; set; }

        /// <summary>`mother = <scope>`: the character the creator records as the mother.</summary>
        public Character? Mother { get; set; }
    }

    /// <summary>The five attribute bytes `attributes = { diplomacy martial stewardship intrigue
    /// learning }` writes, in script units. The script map is not ordered: each key lands at its own
    /// byte (0x14017FDA0#L13-L31).</summary>
    public readonly struct CharacterAttributes
    {
        public CharacterAttributes(int diplomacy = 0, int martial = 0, int stewardship = 0,
            int intrigue = 0, int learning = 0)
        {
            Diplomacy = diplomacy;
            Martial = martial;
            Stewardship = stewardship;
            Intrigue = intrigue;
            Learning = learning;
        }

        public int Diplomacy { get; }

        public int Martial { get; }

        public int Stewardship { get; }

        public int Intrigue { get; }

        public int Learning { get; }
    }
}
