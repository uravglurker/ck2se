// GENERATED FILE - do not edit. Regenerate with: dotnet tools/Ck2se/Tools/bin/Release/net10.0/Ck2se.Tools.dll gen-content
// Source: ck2net/gen/kinds.csv 808ebd6cc161e885d436fb36756c27815250653b643edaa69bd57879ac25dcac, fields.csv e3151dd9de9f063783152b3a7a8281baa897e113b73656cde55bcd4359b2dbf3, enums.csv 9ef1758bffb0639e054ac2a1e6b790701dd2670e7bfcf932ed7fb5c4df58f1fe.
// manifest sha256 c94360e82fb4dce52e7b5f03cd04ad2243344f58aa4531439511e11d57b16dc2; kinds 11, fields 109, enums 3.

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
