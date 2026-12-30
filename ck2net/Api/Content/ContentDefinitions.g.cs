// GENERATED FILE - do not edit. Regenerate with: dotnet tools/Ck2se/Tools/bin/Release/net10.0/Ck2se.Tools.dll gen-content
// Source: ck2net/gen/kinds.csv 0a62184afeeb4d8f03fa73781126368e3793df64f92fd243358bba582dd46b28, fields.csv 8b8b6b1fd0316bc551c65b0b273742d2c9d1f5aee167f02d42c1cd36472a59d1, enums.csv ef62678146bed63a092714190fd486c33b7dabe18d5844687a3f77c9f7d47ba8.
// manifest sha256 8577f920012c5e29f3dbc9782c6b406e1b5f0d221eda94fe1fa73fd787114c74; kinds 32, fields 656, enums 10.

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

    /// <summary>CultureGrammarTransform values; one locator covers all of them: 0x14045EAC0#L353-L384. Proved or inferred status and each locator live in ck2net/gen/enums.csv.</summary>
    public enum CultureGrammarTransform
    {
        Spanish = 0,
        French = 1,
        Greek = 2,
        Russian = 3,
        None = 4,
    }

    /// <summary>CbDeJureTier values. Proved or inferred status and each locator live in ck2net/gen/enums.csv.</summary>
    public enum CbDeJureTier
    {
        None = 0,
        Baron = 1,
        Count = 2,
        Duke = 3,
        King = 4,
        Emperor = 5,
    }

    /// <summary>RetinueUnitType values; one locator covers all of them: 0x1409D2130#L13-L32; game:common/retinue_subunits/00_retinue_subunits.txt#L1-L8. Proved or inferred status and each locator live in ck2net/gen/enums.csv.</summary>
    public enum RetinueUnitType
    {
        LightInfantry = 0,
        HeavyInfantry = 1,
        Pikemen = 2,
        LightCavalry = 3,
        HeavyCavalry = 4,
        Archers = 5,
        SpecialTroops = 6,
    }

    /// <summary>BloodlineInheritance values; one locator covers all of them: 0x140181B40#L47-L76. Proved or inferred status and each locator live in ck2net/gen/enums.csv.</summary>
    public enum BloodlineInheritance
    {
        AllDescendants = 0,
        Matrilineal = 1,
        Patrilineal = 2,
        NoInheritance = 3,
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
        private readonly Dictionary<string, IContentList> _lists =
            new Dictionary<string, IContentList>(StringComparer.Ordinal);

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

        protected void Set(string field, object? value)
        {
            _values.Add(new ContentValue(field, value));
            if (_lists.TryGetValue(field, out IContentList? list))
                list.Sync(value);
        }

        protected IList<string> List(string field) => ListOf<string>(field);

        protected IList<T> ListOf<T>(string field)
        {
            if (_lists.TryGetValue(field, out IContentList? existing))
            {
                if (existing is ContentList<T> typed)
                    return typed;
                throw new InvalidOperationException("ck2net: list field '" + field +
                    "' is already held as " + existing.GetType().Name + ", not IList<" +
                    typeof(T).Name + ">");
            }

            var list = new ContentList<T>(this, field, LatestRecorded<T>(field));
            _lists.Add(field, list);
            return list;
        }

        private T[]? LatestRecorded<T>(string field)
        {
            for (int index = _values.Count - 1; index >= 0; index -= 1)
            {
                if (!string.Equals(_values[index].Field, field, StringComparison.Ordinal))
                    continue;
                object? recorded = _values[index].Value;
                if (recorded is T[] items)
                    return items;
                if (recorded == null)
                    return null;
                throw new InvalidCastException("ck2net: " + field + " recorded " +
                    recorded.GetType().Name + ", not " + typeof(T[]).Name);
            }
            return null;
        }

        private interface IContentList
        {
            void Sync(object? value);
        }

        private sealed class ContentList<T> : IList<T>, IContentList
        {
            private readonly ContentDefinition _owner;
            private readonly string _field;
            private readonly List<T> _items = new List<T>();

            internal ContentList(ContentDefinition owner, string field, T[]? initial)
            {
                _owner = owner;
                _field = field;
                if (initial != null)
                    _items.AddRange(initial);
            }

            public T this[int index]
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

            public void Add(T item)
            {
                _items.Add(item);
                Record();
            }

            public void Clear()
            {
                _items.Clear();
                Record();
            }

            public bool Contains(T item) => _items.Contains(item);

            public void CopyTo(T[] array, int arrayIndex) => _items.CopyTo(array, arrayIndex);

            public IEnumerator<T> GetEnumerator() => _items.GetEnumerator();

            public int IndexOf(T item) => _items.IndexOf(item);

            public void Insert(int index, T item)
            {
                _items.Insert(index, item);
                Record();
            }

            public bool Remove(T item)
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

            public void Sync(object? value)
            {
                if (value == null)
                {
                    _items.Clear();
                    return;
                }

                if (value is T[] items)
                {
                    _items.Clear();
                    _items.AddRange(items);
                }
            }

            private void Record() => _owner.Set(_field, _items.ToArray());
        }
    }
}
