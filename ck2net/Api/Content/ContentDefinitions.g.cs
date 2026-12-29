// GENERATED FILE - do not edit. Regenerate with: dotnet tools/Ck2se/Tools/bin/Release/net10.0/Ck2se.Tools.dll gen-content
// Source: ck2net/gen/kinds.csv 520a660b800d4eae4a7f566e74c558d6efaa4ea22a7d81b0b2a7074dcda45576, fields.csv 1a3133b5a07f32c576ddc4e09c30eac6c6bb4f8c7af2fced7bcef651e8d0c046, enums.csv 66fab6501eaebf11706a739ff8fb5ed3c769f8414657021616c71da8a487088a.
// manifest sha256 f996fedf1e1c87692247e6fe8c5ef7fa1746bd8a5941152f593620099c619192; kinds 8, fields 54, enums 2.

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
