using System;
using System.Collections.Generic;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The hand part of DefinedText: the kind constructor and the entry list a bag cannot
    /// be. A defined_text is a named text provider the localisation renderer resolves by a linear
    /// name scan (DAT_141665E68, a plain vector, 0x140381FC0#L19-L51) and evaluates entry by entry
    /// (0x140462F60#L70-L135). Each entry is a 0x120-byte object: the localisation_key at +0x10,
    /// the trigger block at +0x30 and the weight block at +0x90 (0x140462AC0#L24-L29). The host's
    /// RegisterDefinedTextV2 entry builds the provider from this list; the engine still chooses.
    /// Random is the one evaluation flag.</summary>
    public sealed partial class DefinedText
    {
        public DefinedText()
            : base("defined_text")
        {
        }

        internal const int kHandMembers = 3;

        private readonly List<DefinedTextEntry> _entries = new List<DefinedTextEntry>();

        /// <summary>Adds one text entry in source order. The text is carried as the entry's
        /// localisation_key: when a CSV row holds the key the engine resolves it, otherwise the
        /// string renders verbatim. The trigger is a C# predicate, optionally named when; a null
        /// trigger qualifies unconditionally (the engine tests the trigger vector at entry+0x40
        /// and an empty one answers yes, 0x140462F60#L70-L74). weight is the weight_multiplier
        /// block's factor, which the engine multiplies by 1000 (0x14082E9B0#L15); 1 is the entry
        /// constructor's default (0x140462AC0#L29).</summary>
        public void Entry(string text, Func<Character, bool>? when = null, int weight = 1)
        {
            ArgumentNullException.ThrowIfNull(text);
            _entries.Add(new DefinedTextEntry(text, null, when, weight));
        }

        /// <summary>Adds one computed text entry: at render time, on the game thread, the callback
        /// receives the entry's scope character and its string replaces the entry's key before the
        /// engine localises it. A callback that throws is caught, logged once for the entry, and
        /// falls back to the provider's fallback text or an empty string.</summary>
        public void Entry(Func<Character, string> text, Func<Character, bool>? when = null,
            int weight = 1)
        {
            ArgumentNullException.ThrowIfNull(text);
            _entries.Add(new DefinedTextEntry(null, text, when, weight));
        }

        /// <summary>The text when no entry qualifies (fallback_text, token 0x3578): one more entry
        /// at provider+0x48 whose key the evaluation returns instead of an empty string
        /// (0x140462DE0#L60-L64, 0x140462F60#L209-L242). The string is a CSV key when one exists,
        /// otherwise the literal text.</summary>
        public void Fallback(string text)
        {
            ArgumentNullException.ThrowIfNull(text);
            FallbackText = text;
            FallbackFactory = null;
        }

        /// <summary>Computed fallback text, evaluated with the entry's scope the same way an
        /// Entry callback is. Use one Fallback form only; the last call wins.</summary>
        public void Fallback(Func<Character, string> text)
        {
            ArgumentNullException.ThrowIfNull(text);
            FallbackText = null;
            FallbackFactory = text;
        }

        /// <summary>Whether the evaluation draws one of the qualifying entries by weight (true, the
        /// engine's default) or answers the first qualifying entry (false). The .txt's
        /// <c>use_first_valid = yes</c> is <c>Random = false</c>: the flag is the inversion of the
        /// engine's bool at provider+0x50, so the builder writes +0x50 = Random ? 0 : 1
        /// (0x140462DE0#L65-L70, 0x140462F60#L76-L98).</summary>
        public bool Random { get; set; } = true;

        internal IReadOnlyList<DefinedTextEntry> Entries => _entries;

        internal string? FallbackText { get; private set; }

        internal Func<Character, string>? FallbackFactory { get; private set; }

        internal string? FallbackKey => FallbackText;
    }

    /// <summary>One DefinedText entry as the author wrote it: either static text (a CSV key or a
    /// literal) or a scope-to-string callback, an optional trigger and the weight factor.</summary>
    public sealed class DefinedTextEntry
    {
        internal DefinedTextEntry(string? text, Func<Character, string>? textFactory,
            Func<Character, bool>? trigger, int weight)
        {
            Text = text;
            TextFactory = textFactory;
            Trigger = trigger;
            Weight = weight;
        }

        /// <summary>The static text or localisation key; null when TextFactory carries the text.</summary>
        public string? Text { get; }

        /// <summary>The scope-to-string callback; null when Text carries the text.</summary>
        public Func<Character, string>? TextFactory { get; }

        /// <summary>The static text under its original name; equals Text.</summary>
        public string? LocalisationKey => Text;

        public Func<Character, bool>? Trigger { get; }

        /// <summary>The weight_multiplier block's factor; the entry constructor writes 1 when the
        /// source declares none (0x140462AC0#L29, read at 0x14082E9B0#L15).</summary>
        public int Weight { get; }
    }
}
