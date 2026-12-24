using System;
using System.Collections;
using System.Collections.Generic;

namespace Ck2Net.Api
{
    /// <summary>A province id: the index into the engine's province table at world+0x278, as any_province writes it. 0x140AE7DC0#L23</summary>
    public readonly struct ProvinceId : IEquatable<ProvinceId>
    {
        /// <summary>The map's province id; 0 is the engine's placeholder, not a province.</summary>
        public int Value { get; }

        public ProvinceId(int value) => Value = value;

        /// <summary>A real province id is positive; 0 is the placeholder.</summary>
        public bool IsValid => Value > 0;

        /// <summary>The province handle for this id; IsValid says whether the world table holds a non-null slot there.</summary>
        public Province ById() => Provinces.ById(Value);

        public bool Equals(ProvinceId other) => Value == other.Value;

        public override bool Equals(object? obj) => obj is ProvinceId other && Equals(other);

        public override int GetHashCode() => Value;

        public static bool operator ==(ProvinceId left, ProvinceId right) => left.Value == right.Value;

        public static bool operator !=(ProvinceId left, ProvinceId right) => left.Value != right.Value;

        public override string ToString() => Value.ToString();
    }

    /// <summary>The world's provinces as ids, enumerated from the engine's own pointer array at world+0x278, keyed by id: element i is the province whose id is i. 0x1406E8780#L50-L58</summary>
    public static class Provinces
    {
        /// <summary>The day's enumerated province count.</summary>
        public static int Count => Ck2NetRuntime.WorldSourceSize(Ck2NetRuntime.WorldSourceProvinces);

        /// <summary>The day's province ids, walked in the engine's table order; no allocation.</summary>
        public static ProvinceIdSpan Ids => default;

        /// <summary>A snapshot: one array allocation, the day's ids at the call.</summary>
        public static ProvinceId[] ToArray()
        {
            int count = Ck2NetRuntime.WorldSourceCount(Ck2NetRuntime.WorldSourceProvinces);
            if (count <= 0)
                return Array.Empty<ProvinceId>();
            var ids = new ProvinceId[count];
            int filled = 0;
            for (int index = 0; index < count; ++index)
            {
                int enumerated = Ck2NetRuntime.WorldSourceStep(
                    Ck2NetRuntime.WorldSourceProvinces, index, out int id);
                if (enumerated < 0 || index >= enumerated)
                    break;
                ids[filled++] = new ProvinceId(id);
            }
            if (filled == ids.Length)
                return ids;
            Array.Resize(ref ids, filled);
            return ids;
        }

        /// <summary>The province handle for an id.</summary>
        public static Province ById(ProvinceId id) => ById(id.Value);

        /// <summary>See ById; 0 and negative ids are empty.</summary>
        public static Province ById(int id) => Ck2NetRuntime.ProvinceFromId(id);
    }

    /// <summary>The world's province ids, walked.</summary>
    public readonly unsafe struct ProvinceIdSpan : IEnumerable<ProvinceId>, IEnumerable
    {
        /// <summary>The day's enumerated province count; no scan.</summary>
        public int Count => Provinces.Count;

        /// <summary>The ids, walked; no allocation.</summary>
        public ProvinceIdEnumerator GetEnumerator() => new();

        IEnumerator<ProvinceId> IEnumerable<ProvinceId>.GetEnumerator() => GetEnumerator();

        IEnumerator IEnumerable.GetEnumerator() => GetEnumerator();
    }

    /// <summary>One step of a ProvinceIdSpan; a struct, so a walk allocates nothing.</summary>
    public struct ProvinceIdEnumerator : IEnumerator<ProvinceId>, IEnumerator
    {
        private int _index;
        private int _count;
        private ProvinceId _current;

        /// <summary>Starts a walk; this constructor is the one scan the attribution counts.</summary>
        public ProvinceIdEnumerator()
        {
            _index = 0;
            _count = Ck2NetRuntime.WorldSourceCount(Ck2NetRuntime.WorldSourceProvinces);
            _current = default;
        }

        public ProvinceId Current => _current;

        object IEnumerator.Current => Current;

        public bool MoveNext()
        {
            if (_index >= _count)
                return false;
            int count = Ck2NetRuntime.WorldSourceStep(
                Ck2NetRuntime.WorldSourceProvinces, _index, out int id);
            if (count < 0 || _index >= count)
                return false;
            _current = new ProvinceId(id);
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
