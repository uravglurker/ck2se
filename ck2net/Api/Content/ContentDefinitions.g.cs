// GENERATED FILE - do not edit. Regenerate with: dotnet tools/Ck2se/Tools/bin/Release/net10.0/Ck2se.Tools.dll gen-content
// Source: ck2net/gen/kinds.csv 61e8473eb30b1530ac1ace1d7f32bcea3a8d609844bccc436b56ed8399643dc8, fields.csv 8db6dae756e78f4a859f80a7b8eea36301ea5cc7e0e0adb1a2471a01d372bd9a, enums.csv a5ad404f5a103275e94cb62c304bb42ecd2bfee86f55f192bcc77330e51fc488.
// manifest sha256 50e075365a98f0c1be0db0179cd9473dbb333ac73da3aabdc58ebc5d99c5cc10; kinds 12, fields 187, enums 6.

#nullable enable

using System;
using System.Collections;
using System.Collections.Generic;

namespace Ck2Net.Api.Content
{
    /// <summary>HoldingCategory values; one locator covers all of them: 0x14018B820#L340-L375. Proved or inferred status and each locator live in ck2net/gen/enums.csv.</summary>
    public enum HoldingCategory
    {
        Castle = 0,
        City = 1,
        Temple = 2,
        TradePost = 3,
        FamilyPalace = 4,
        Tribal = 5,
        Nomad = 6,
        Fort = 7,
        Hospital = 8,
    }

    /// <summary>JobAttribute values. Proved or inferred status and each locator live in ck2net/gen/enums.csv.</summary>
    public enum JobAttribute
    {
        Diplomacy = 0,
        Martial = 1,
        Stewardship = 2,
        Intrigue = 3,
        Learning = 4,
        None = 5,
    }

    /// <summary>LawType values. Proved or inferred status and each locator live in ck2net/gen/enums.csv.</summary>
    public enum LawType
    {
        Realm = 11170,
        Council = 13138,
        Obligations = 13139,
    }

    /// <summary>TraitAttribute values; one locator covers all of them: 0x14017FB40#L6-L18; 0x140AA4C00#L409-L412. Proved or inferred status and each locator live in ck2net/gen/enums.csv.</summary>
    public enum TraitAttribute
    {
        Diplomacy = 0,
        Martial = 1,
        Stewardship = 2,
        Intrigue = 3,
        Learning = 4,
    }

    /// <summary>TraitCombat values; one locator covers all of them: 0x140AA4C00#L347-L369. Proved or inferred status and each locator live in ck2net/gen/enums.csv.</summary>
    public enum TraitCombat
    {
        Rally = 0,
        Envelope = 1,
        Wedge = 2,
        HoldGround = 3,
        ForceAttack = 4,
        None = 5,
    }

    /// <summary>TraitVisibility values. Proved or inferred status and each locator live in ck2net/gen/enums.csv.</summary>
    public enum TraitVisibility
    {
        Visible = 0,
        SameTrait = 1,
        HiddenFromOthers = 2,
        Hidden = 3,
    }

    public readonly struct ContentValue
    {
        public ContentValue(string field, object? value)
        {
            Field = field;
            Value = value;
        }

        public string Field { get; }

        public object? Value { get; }
    }

    public abstract class ContentDefinition
    {
        private readonly List<ContentValue> _values = new List<ContentValue>();
        private readonly Dictionary<string, ContentStringList> _lists =
            new Dictionary<string, ContentStringList>(StringComparer.Ordinal);

        protected ContentDefinition(string contentKind)
        {
            ContentKind = contentKind;
        }

        public string ContentKind { get; }

        public IReadOnlyList<ContentValue> Values => _values;

        // The leading Values entries a prefill from an existing definition recorded; a
        // declaration sends only what the builder set after this boundary.
        internal int PrefillBaseline { get; private set; }

        internal void PrefillValue(string field, object? value) => Set(field, value);

        internal IList<string> PrefillList(string field) => List(field);

        internal void SealPrefill() => PrefillBaseline = _values.Count;

        protected void Set(string field, object? value) => _values.Add(new ContentValue(field, value));

        protected IList<string> List(string field)
        {
            if (!_lists.TryGetValue(field, out ContentStringList? list))
            {
                list = new ContentStringList(this, field);
                _lists.Add(field, list);
            }

            return list;
        }

        private sealed class ContentStringList : IList<string>
        {
            private readonly ContentDefinition _owner;
            private readonly string _field;
            private readonly List<string> _items = new List<string>();

            internal ContentStringList(ContentDefinition owner, string field)
            {
                _owner = owner;
                _field = field;
            }

            public string this[int index]
            {
                get => _items[index];
                set
                {
                    _items[index] = value;
                    Record();
                }
            }

            public int Count => _items.Count;

            public bool IsReadOnly => false;

            public void Add(string item)
            {
                _items.Add(item);
                Record();
            }

            public void Clear()
            {
                _items.Clear();
                Record();
            }

            public bool Contains(string item) => _items.Contains(item);

            public void CopyTo(string[] array, int arrayIndex) => _items.CopyTo(array, arrayIndex);

            public IEnumerator<string> GetEnumerator() => _items.GetEnumerator();

            public int IndexOf(string item) => _items.IndexOf(item);

            public void Insert(int index, string item)
            {
                _items.Insert(index, item);
                Record();
            }

            public bool Remove(string item)
            {
                bool removed = _items.Remove(item);
                if (removed)
                    Record();
                return removed;
            }

            public void RemoveAt(int index)
            {
                _items.RemoveAt(index);
                Record();
            }

            IEnumerator IEnumerable.GetEnumerator() => GetEnumerator();

            private void Record() => _owner.Set(_field, _items.ToArray());
        }
    }
}
