namespace Ck2Net.Api
{
    /// <summary>One action row copied from CK2KEYBIND.</summary>
    public sealed class KeybindAction
    {
        public KeybindAction(
            string id,
            string group,
            string label,
            KeybindKind kind,
            string source,
            string property,
            string defaultChord,
            string currentChord,
            bool isOverride,
            bool divergent,
            int declarationCount)
        {
            Id = id;
            Group = group;
            Label = label;
            Kind = kind;
            Source = source;
            Property = property;
            DefaultChord = defaultChord;
            CurrentChord = currentChord;
            IsOverride = isOverride;
            Divergent = divergent;
            DeclarationCount = declarationCount;
        }

        /// <summary>The stable action id. Built-ins are <c>element.property</c> or <c>engine.*</c>; mod actions are <c>&lt;modId&gt;_&lt;name&gt;</c>.</summary>
        public string Id { get; }

        /// <summary>The display heading: a window path, <c>multiple</c>, <c>Engine</c> or the registering mod id.</summary>
        public string Group { get; }

        /// <summary>The fallback label.</summary>
        public string Label { get; }

        public KeybindKind Kind { get; }

        /// <summary><c>vanilla</c>, <c>ck2keybind</c> or the registering mod id.</summary>
        public string Source { get; }

        /// <summary><c>shortcut</c>, <c>priority_shortcut</c>, <c>custom</c> or empty.</summary>
        public string Property { get; }

        /// <summary>The default chord; empty when unbound.</summary>
        public string DefaultChord { get; }

        /// <summary>The effective chord: the user override when set, else the default.</summary>
        public string CurrentChord { get; }

        public bool IsOverride { get; }

        public bool Divergent { get; }

        public int DeclarationCount { get; }
    }
}
