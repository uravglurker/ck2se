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
    /// RegisterDefinedText entry builds the provider from this list; the engine still chooses.
    /// Random is the one evaluation flag.</summary>
    public sealed partial class DefinedText
    {
        public DefinedText()
            : base("defined_text")
        {
        }

        internal const int kHandMembers = 3;

        private readonly List<DefinedTextEntry> _entries = new List<DefinedTextEntry>();

        /// <summary>Adds one text entry in source order. The key is the localisation value the
        /// entry renders (localisation_key, token 0x3465). A null trigger is an entry that
        /// qualifies unconditionally: the engine tests the trigger vector at entry+0x40 and an
        /// empty one answers yes (0x140462F60#L70-L74). weight is the weight_multiplier block's
        /// factor, which the engine multiplies by 1000 (0x14082E9B0#L15); 1 is the entry
        /// constructor's default (0x140462AC0#L29).</summary>
        public void Entry(string localisationKey, Func<Character, bool>? trigger = null, int weight = 1)
        {
            ArgumentNullException.ThrowIfNull(localisationKey);
            _entries.Add(new DefinedTextEntry(localisationKey, trigger, weight));
        }

        /// <summary>The text when no entry qualifies (fallback_text, token 0x3578): one more entry
        /// at provider+0x48 whose key the evaluation returns instead of an empty string
        /// (0x140462DE0#L60-L64, 0x140462F60#L209-L242).</summary>
        public void Fallback(string localisationKey)
        {
            ArgumentNullException.ThrowIfNull(localisationKey);
            FallbackKey = localisationKey;
        }

        /// <summary>Whether the evaluation draws one of the qualifying entries by weight (true, the
        /// engine's default) or answers the first qualifying entry (false). The .txt's
        /// <c>use_first_valid = yes</c> is <c>Random = false</c>: the flag is the inversion of the
        /// engine's bool at provider+0x50, so the builder writes +0x50 = Random ? 0 : 1
        /// (0x140462DE0#L65-L70, 0x140462F60#L76-L98).</summary>
        public bool Random { get; set; } = true;

        internal IReadOnlyList<DefinedTextEntry> Entries => _entries;

        internal string? FallbackKey { get; private set; }
    }

    /// <summary>One DefinedText entry as the author wrote it: the localisation key, an optional
    /// trigger and the weight factor.</summary>
    public sealed class DefinedTextEntry
    {
        internal DefinedTextEntry(string localisationKey, Func<Character, bool>? trigger, int weight)
        {
            LocalisationKey = localisationKey;
            Trigger = trigger;
            Weight = weight;
        }

        public string LocalisationKey { get; }

        public Func<Character, bool>? Trigger { get; }

        /// <summary>The weight_multiplier block's factor; the entry constructor writes 1 when the
        /// source declares none (0x140462AC0#L29, read at 0x14082E9B0#L15).</summary>
        public int Weight { get; }
    }
}
