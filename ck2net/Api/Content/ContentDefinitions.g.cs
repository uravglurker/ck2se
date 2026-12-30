// GENERATED FILE - do not edit. Regenerate with: dotnet tools/Ck2se/Tools/bin/Release/net10.0/Ck2se.Tools.dll gen-content
// Source: ck2net/gen/kinds.csv f54c92b41cca8a6d9461eaf785256e64cd391d2e42be5a5a2d5b47218fca98e8, fields.csv 9a27f794914990a537abd398ac83689b3f285c5418a2e63ee0fe28f11fd01d15, enums.csv 945f989747db352290e1fd83ecbf19215258d90c714e387f99e2c95cd47080e2.
// manifest sha256 6858ea151cb17979082f9f0a69a32c81a0f84ffd4a6710c1ab7654dfa27e5bfd; kinds 35, fields 695, enums 12.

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

    /// <summary>ObjectiveType values; one locator covers all of them: 0x140369010#L4-L44; 0x1403690E0#L112-L116. Proved or inferred status and each locator live in ck2net/gen/enums.csv.</summary>
    public enum ObjectiveType
    {
        Character = 0,
        Spouse = 1,
        Rivals = 2,
        Friends = 3,
        Children = 4,
        Siblings = 5,
        LiegeTitles = 6,
        VassalTitles = 7,
        RealmTitles = 8,
        IndependentTitles = 9,
        RealmCharacters = 10,
        RealmCharactersPlus = 11,
        IndependentRulers = 12,
        LiegeTitlesWClaimant = 13,
        RepTradePosts = 14,
    }

    /// <summary>PatternType values; one locator covers all of them: 0x1404078E0#L39-L64. Proved or inferred status and each locator live in ck2net/gen/enums.csv.</summary>
    public enum PatternType
    {
        For = 0,
        Against = 1,
        Abstain = 2,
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
