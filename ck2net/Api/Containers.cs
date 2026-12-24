using System;
using System.Collections;
using System.Collections.Generic;

namespace Ck2Net.Api
{
    /// <summary>The container numbers of docs/ABI.md entries 19-20, in the native enum's order.</summary>
    public enum ContainerKind
    {
        Titles = 0,
        Vassals = 1,
        Children = 2,
        Courtiers = 3,
        DemesneProvinces = 4,
        /// <summary>`any_sibling`: father's and mother's children, deduped, self excluded.</summary>
        Siblings = 5,
        /// <summary>`any_dynasty_member`: the dynasty's member vector, self excluded.</summary>
        DynastyMembers = 6,
        /// <summary>`any_realm_character`: the realm's court and each realm lord's court.</summary>
        RealmCharacters = 7,
        /// <summary>`any_courtier_or_vassal`: the court's two character vectors and the realm's vassals.</summary>
        CourtiersOrVassals = 8,
    }

    /// <summary>A character's held titles, walked live. 0x140B36E80#L66-L72</summary>
    public readonly unsafe struct TitleSpan : IEnumerable<Title>, IEnumerable
    {
        private readonly nint _character;

        internal TitleSpan(nint character) => _character = character;

        /// <summary>The live element count; 0 for an empty handle or a character with no realm.</summary>
        public int Count =>
            Ck2NetRuntime.Host.ContainerCount(_character, (int)ContainerKind.Titles);

        /// <summary>The live set, walked; no allocation.</summary>
        public TitleEnumerator GetEnumerator() => new(_character, ContainerKind.Titles);

        /// <summary>A snapshot: one array allocation, the count of the set at the call.</summary>
        public Title[] ToArray()
        {
            int count = Count;
            if (count <= 0)
                return Array.Empty<Title>();
            var titles = new Title[count];
            int filled = 0;
            TitleEnumerator enumerator = GetEnumerator();
            while (filled < titles.Length && enumerator.MoveNext())
                titles[filled++] = enumerator.Current;
            if (filled == titles.Length)
                return titles;
            Array.Resize(ref titles, filled);
            return titles;
        }

        IEnumerator<Title> IEnumerable<Title>.GetEnumerator() => GetEnumerator();

        IEnumerator IEnumerable.GetEnumerator() => GetEnumerator();
    }

    /// <summary>One step of a TitleSpan.</summary>
    public unsafe struct TitleEnumerator : IEnumerator<Title>, IEnumerator
    {
        private readonly nint _character;
        private readonly ContainerKind _kind;
        private int _index;
        private Title _current;

        internal TitleEnumerator(nint character, ContainerKind kind)
        {
            _character = character;
            _kind = kind;
            _index = 0;
            _current = default;
        }

        public Title Current => _current;

        object IEnumerator.Current => Current;

        /// <summary>Asks the host for the live element at the current index.</summary>
        public unsafe bool MoveNext()
        {
            nint element = 0;
            int count = Ck2NetRuntime.Host.ContainerStep(
                _character, (int)_kind, _index, (nint)(&element));
            if (count < 0 || _index >= count)
                return false;
            _current = Ck2NetRuntime.FromTitlePointer(element);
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

    /// <summary>A character's demesne provinces, walked live.</summary>
    public readonly unsafe struct ProvinceSpan : IEnumerable<Province>, IEnumerable
    {
        private readonly nint _character;

        internal ProvinceSpan(nint character) => _character = character;

        /// <summary>The live county count; 0 for an empty handle or a character with no realm.</summary>
        public int Count =>
            Ck2NetRuntime.Host.ContainerCount(_character, (int)ContainerKind.DemesneProvinces);

        /// <summary>The live set, walked; no allocation.</summary>
        public ProvinceEnumerator GetEnumerator() => new(_character);

        /// <summary>A snapshot: one array allocation, the count of the set at the call.</summary>
        public Province[] ToArray()
        {
            int count = Count;
            if (count <= 0)
                return Array.Empty<Province>();
            var provinces = new Province[count];
            int filled = 0;
            ProvinceEnumerator enumerator = GetEnumerator();
            while (filled < provinces.Length && enumerator.MoveNext())
                provinces[filled++] = enumerator.Current;
            if (filled == provinces.Length)
                return provinces;
            Array.Resize(ref provinces, filled);
            return provinces;
        }

        IEnumerator<Province> IEnumerable<Province>.GetEnumerator() => GetEnumerator();

        IEnumerator IEnumerable.GetEnumerator() => GetEnumerator();
    }

    /// <summary>One step of a ProvinceSpan; a struct, so a walk allocates nothing.</summary>
    public unsafe struct ProvinceEnumerator : IEnumerator<Province>, IEnumerator
    {
        private readonly nint _character;
        private int _index;
        private Province _current;

        internal ProvinceEnumerator(nint character)
        {
            _character = character;
            _index = 0;
            _current = default;
        }

        public Province Current => _current;

        object IEnumerator.Current => Current;

        /// <summary>Asks the host for the live province id at the current index.</summary>
        public unsafe bool MoveNext()
        {
            nint element = 0;
            int count = Ck2NetRuntime.Host.ContainerStep(
                _character, (int)ContainerKind.DemesneProvinces, _index, (nint)(&element));
            if (count < 0 || _index >= count)
                return false;
            _current = Ck2NetRuntime.ProvinceFromId((int)element);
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

    /// <summary>A character's vassals, children or courtiers, walked live.</summary>
    public readonly unsafe struct CharacterSpan : IEnumerable<Character>, IEnumerable
    {
        private readonly nint _character;
        private readonly ContainerKind _kind;

        internal CharacterSpan(nint character, ContainerKind kind)
        {
            _character = character;
            _kind = kind;
        }

        /// <summary>The live element count; 0 for an empty handle or an empty set.</summary>
        public int Count => Ck2NetRuntime.Host.ContainerCount(_character, (int)_kind);

        /// <summary>`any_*`: does any element pass? The same walk Count makes, no allocation and no snapshot.</summary>
        public bool Any(Func<Character, bool> predicate)
        {
            ArgumentNullException.ThrowIfNull(predicate);
            CharacterEnumerator enumerator = GetEnumerator();
            while (enumerator.MoveNext())
            {
                if (predicate(enumerator.Current))
                    return true;
            }
            return false;
        }

        /// <summary>The live set, walked; no allocation.</summary>
        public CharacterEnumerator GetEnumerator() => new(_character, _kind);

        /// <summary>A snapshot: one array allocation, taken at the call.</summary>
        public Character[] ToArray()
        {
            int count = Count;
            if (count <= 0)
                return Array.Empty<Character>();
            var characters = new Character[count];
            int filled = 0;
            CharacterEnumerator enumerator = GetEnumerator();
            while (filled < characters.Length && enumerator.MoveNext())
                characters[filled++] = enumerator.Current;
            if (filled == characters.Length)
                return characters;
            Array.Resize(ref characters, filled);
            return characters;
        }

        IEnumerator<Character> IEnumerable<Character>.GetEnumerator() => GetEnumerator();

        IEnumerator IEnumerable.GetEnumerator() => GetEnumerator();
    }

    /// <summary>One step of a CharacterSpan; a struct, so a walk allocates nothing.</summary>
    public unsafe struct CharacterEnumerator : IEnumerator<Character>, IEnumerator
    {
        private readonly nint _character;
        private readonly ContainerKind _kind;
        private int _index;
        private Character _current;

        internal CharacterEnumerator(nint character, ContainerKind kind)
        {
            _character = character;
            _kind = kind;
            _index = 0;
            _current = default;
        }

        public Character Current => _current;

        object IEnumerator.Current => Current;

        public unsafe bool MoveNext()
        {
            nint element = 0;
            int count = Ck2NetRuntime.Host.ContainerStep(
                _character, (int)_kind, _index, (nint)(&element));
            if (count < 0 || _index >= count)
                return false;
            _current = Ck2NetRuntime.FromPointer(element);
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

    /// <summary>A character's traits, walked live: the {begin, end} pair of uint16 trait ids at character+0x150..+0x158. 0x140B0E450#L41</summary>
    public readonly unsafe struct TraitSpan : IEnumerable<int>, IEnumerable
    {
        private readonly nint _character;

        internal TraitSpan(nint character) => _character = character;

        /// <summary>The live element count; 0 for an empty handle or a character with no traits.</summary>
        public int Count
        {
            get
            {
                int id = -1;
                return Ck2NetRuntime.Host.TraitSet(_character, -1, &id);
            }
        }

        /// <summary>The live set, walked; no allocation.</summary>
        public TraitEnumerator GetEnumerator() => new(_character);

        /// <summary>A snapshot: one array allocation, taken at the call.</summary>
        public int[] ToArray()
        {
            int count = Count;
            if (count <= 0)
                return Array.Empty<int>();
            var ids = new int[count];
            int filled = 0;
            TraitEnumerator enumerator = GetEnumerator();
            while (filled < ids.Length && enumerator.MoveNext())
                ids[filled++] = enumerator.Current;
            if (filled == ids.Length)
                return ids;
            Array.Resize(ref ids, filled);
            return ids;
        }

        IEnumerator<int> IEnumerable<int>.GetEnumerator() => GetEnumerator();

        IEnumerator IEnumerable.GetEnumerator() => GetEnumerator();
    }

    /// <summary>One step of a TraitSpan; a struct, so a walk allocates nothing.</summary>
    public unsafe struct TraitEnumerator : IEnumerator<int>, IEnumerator
    {
        private readonly nint _character;
        private int _index;
        private int _current;

        internal TraitEnumerator(nint character)
        {
            _character = character;
            _index = 0;
            _current = 0;
        }

        public int Current => _current;

        object IEnumerator.Current => Current;

        /// <summary>Asks the host for the live id at the current index.</summary>
        public bool MoveNext()
        {
            int id = -1;
            int count = Ck2NetRuntime.Host.TraitSet(_character, _index, &id);
            if (count < 0 || _index >= count)
                return false;
            _current = id;
            ++_index;
            return true;
        }

        public void Reset()
        {
            _index = 0;
            _current = 0;
        }

        public void Dispose()
        {
        }
    }
}
