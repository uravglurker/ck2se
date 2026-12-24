using System;
using System.Collections;
using System.Collections.Generic;

namespace Ck2Net.Api
{
    /// <summary>A character's stable id: the u32 at CCharacter+0x14, the key the engine's by-id registry files the object under.</summary>
    public readonly struct CharacterId : IEquatable<CharacterId>
    {
        /// <summary>The id the engine assigned; 0 is no character.</summary>
        public int Value { get; }

        public CharacterId(int value) => Value = value;

        /// <summary>A real character id is positive; 0 is the empty value.</summary>
        public bool IsValid => Value > 0;

        /// <summary>The live character this id names, or an empty handle when no character carries it or the one that did has died.</summary>
        public Character ById() => Characters.ById(Value);

        public bool Equals(CharacterId other) => Value == other.Value;

        public override bool Equals(object? obj) => obj is CharacterId other && Equals(other);

        public override int GetHashCode() => Value;

        public static bool operator ==(CharacterId left, CharacterId right) => left.Value == right.Value;

        public static bool operator !=(CharacterId left, CharacterId right) => left.Value != right.Value;

        public override string ToString() => Value.ToString();
    }

    /// <summary>The world's characters as ids, enumerated from the engine's own std::vector&lt;CCharacter*&gt; at world+0x100.</summary>
    public static class Characters
    {
        /// <summary>The day's enumerated id count.</summary>
        public static int Count => Ck2NetRuntime.WorldSourceSize(Ck2NetRuntime.WorldSourceCharacters);

        /// <summary>The day's ids, walked in the engine's vector order.</summary>
        public static CharacterIdSpan Ids => default;

        /// <summary>The same enumeration over a snapshot: one array allocation, the day's ids at the call.</summary>
        public static CharacterId[] ToArray()
        {
            int count = Ck2NetRuntime.WorldSourceCount(Ck2NetRuntime.WorldSourceCharacters);
            if (count <= 0)
                return Array.Empty<CharacterId>();
            var ids = new CharacterId[count];
            int filled = 0;
            for (int index = 0; index < count; ++index)
            {
                int enumerated = Ck2NetRuntime.WorldSourceStep(
                    Ck2NetRuntime.WorldSourceCharacters, index, out int id);
                if (enumerated < 0 || index >= enumerated)
                    break;
                ids[filled++] = new CharacterId(id);
            }
            if (filled == ids.Length)
                return ids;
            Array.Resize(ref ids, filled);
            return ids;
        }

        /// <summary>The live character this id names, or an empty handle.</summary>
        public static Character ById(CharacterId id) => ById(id.Value);

        /// <summary>See ById; 0 and negative ids are empty.</summary>
        public static Character ById(int id) =>
            Ck2NetRuntime.CharacterById(id, out nint pointer)
                ? Ck2NetRuntime.FromPointer(pointer)
                : default;
    }

    /// <summary>The world's character ids, walked.</summary>
    public readonly unsafe struct CharacterIdSpan : IEnumerable<CharacterId>, IEnumerable
    {
        /// <summary>The day's enumerated id count; one native call.</summary>
        public int Count => Characters.Count;

        /// <summary>The ids, walked; no allocation.</summary>
        public CharacterIdEnumerator GetEnumerator() => new();

        IEnumerator<CharacterId> IEnumerable<CharacterId>.GetEnumerator() => GetEnumerator();

        IEnumerator IEnumerable.GetEnumerator() => GetEnumerator();
    }

    /// <summary>One step of a CharacterIdSpan; a struct, so a walk allocates nothing.</summary>
    public struct CharacterIdEnumerator : IEnumerator<CharacterId>, IEnumerator
    {
        private int _index;
        private int _count;
        private CharacterId _current;

        /// <summary>Starts a walk.</summary>
        public CharacterIdEnumerator()
        {
            _index = 0;
            _count = Ck2NetRuntime.WorldSourceCount(Ck2NetRuntime.WorldSourceCharacters);
            _current = default;
        }

        public CharacterId Current => _current;

        object IEnumerator.Current => Current;

        /// <summary>Asks the host for the id at the current index; one native call per element.</summary>
        public bool MoveNext()
        {
            if (_index >= _count)
                return false;
            int count = Ck2NetRuntime.WorldSourceStep(
                Ck2NetRuntime.WorldSourceCharacters, _index, out int id);
            if (count < 0 || _index >= count)
                return false;
            _current = new CharacterId(id);
            ++_index;
            return true;
        }

        public void Reset()
        {
            _index = 0;
            _current = default;
        }

        public void Dispose()
        {
        }
    }
}
