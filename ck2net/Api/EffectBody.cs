using System;
using System.Collections.Generic;

namespace Ck2Net.Api
{
    /// <summary>An ordered effect body a definition composes: plain statements and tooltip-wrapped statements.</summary>
    public sealed class EffectBody
    {
        internal enum StatementKind
        {
            Body = 0,
            Custom = 1,
            Hidden = 2,
        }

        internal sealed class Statement
        {
            public StatementKind Kind;
            public Action<Character>? Body;
            public string? TextKey;
            public List<Statement> Children = new List<Statement>();
        }

        private readonly List<Statement> _statements = new List<Statement>();

        internal EffectBody()
        {
        }

        internal IReadOnlyList<Statement> Statements => _statements;

        /// <summary>Appends one plain statement that runs in the body's scope.</summary>
        public void Do(Action<Character> body)
        {
            ArgumentNullException.ThrowIfNull(body);
            _statements.Add(new Statement { Kind = StatementKind.Body, Body = body });
        }

        /// <summary>Appends one statement wrapped in a custom tooltip line: the line renders instead of its body's own description.</summary>
        public void Custom(string textKey, Action<EffectBody> body)
        {
            ArgumentNullException.ThrowIfNull(textKey);
            if (textKey.Length == 0)
                throw new ArgumentException("a custom tooltip needs a localisation key", nameof(textKey));
            ArgumentNullException.ThrowIfNull(body);
            AddWrapper(StatementKind.Custom, textKey, body);
        }

        /// <summary>Appends one statement wrapped in a hidden tooltip: its body runs and describes nothing.</summary>
        public void Hidden(Action<EffectBody> body)
        {
            ArgumentNullException.ThrowIfNull(body);
            AddWrapper(StatementKind.Hidden, null, body);
        }

        private void AddWrapper(StatementKind kind, string? textKey, Action<EffectBody> body)
        {
            var wrapper = new Statement { Kind = kind, TextKey = textKey };
            var children = new EffectBody();
            body(children);
            wrapper.Children.AddRange(children._statements);
            _statements.Add(wrapper);
        }
    }
}
