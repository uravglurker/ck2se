using System;

namespace Ck2Net.Api
{
    /// <summary>The tooltip an effect's result shows: one localised line, or no line.</summary>
    public readonly struct EffectTooltip
    {
        internal enum Kind
        {
            None = 0,
            Custom = 1,
            Hidden = 2,
        }

        private EffectTooltip(Kind kind, string? textKey)
        {
            TooltipKind = kind;
            TextKey = textKey;
        }

        internal Kind TooltipKind { get; }

        /// <summary>The localisation key a Custom tooltip renders.</summary>
        internal string? TextKey { get; }

        /// <summary>Sets the tooltip to one named line: the textKey's text replaces whatever the body would have described - which is nothing.</summary>
        public static EffectTooltip Custom(string textKey)
        {
            ArgumentNullException.ThrowIfNull(textKey);
            if (textKey.Length == 0)
                throw new ArgumentException("a custom tooltip needs a localisation key", nameof(textKey));
            return new EffectTooltip(Kind.Custom, textKey);
        }

        /// <summary>Sets the tooltip to no line: the body runs and describes nothing, so a fire inside it shows no line.</summary>
        public static EffectTooltip Hidden => new EffectTooltip(Kind.Hidden, null);
    }
}
