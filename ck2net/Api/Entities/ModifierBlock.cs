using System;
using System.Collections.Generic;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The stat vocabulary of one content definition: the 191 built-in slots as typed properties (ModifierBlock.g.cs) and the script-defined names by string. 0x140C352D0#L21-L22</summary>
    public sealed partial class ModifierBlock
    {
        private readonly IReadOnlyList<ContentValue> _values;
        private readonly Action<string, object?> _record;
        private readonly string _prefix;

        /// <summary>One block per definition instance.</summary>
        internal ModifierBlock(IReadOnlyList<ContentValue> values, Action<string, object?> record,
            string prefix = "")
        {
            _values = values;
            _record = record;
            _prefix = prefix;
        }

        /// <summary>A script-defined modifier name, one of the 224 names common/modifier_definitions defines. 0x14086D420#L50-L78</summary>
        public float this[string script]
        {
            get => Get(script);
            set => Set(script, value);
        }

        /// <summary>The x1000 fixed-point store (0x140C352D0#L21-L22): 2 is 2000 and 0.05 is 50. 0x140C352D0#L21-L22</summary>
        public static int ToMilliUnits(float value) => ScriptUnits.ToMilliUnits(value);

        /// <summary>The last value recorded under script, or 0.</summary>
        private float Get(string script)
        {
            if (string.IsNullOrEmpty(script))
                return 0f;
            string key = _prefix + script;
            for (int index = _values.Count - 1; index >= 0; index -= 1)
            {
                ContentValue value = _values[index];
                if (!string.Equals(value.Field, key, StringComparison.Ordinal))
                    continue;
                switch (value.Value)
                {
                    case float recorded:
                        return recorded;
                    case int recorded:
                        return recorded;
                    default:
                        return 0f;
                }
            }
            return 0f;
        }

        /// <summary>Records the pair the loader reads: the script key, in script units.</summary>
        private void Set(string script, float value)
        {
            ArgumentException.ThrowIfNullOrEmpty(script);
            _record(_prefix + script, value);
        }
    }

    /// <summary>The engine's fixed-point x1000 store (0x140C352D0#L21-L22) as one pair: a script value becomes the int the engine holds, and the int becomes the script value again. 0x140C352D0#L21-L22</summary>
    public static class ScriptUnits
    {
        /// <summary>The script value as the engine's int: 2 is 2000, 0.25 is 250, 0.02 is 20.</summary>
        public static int ToMilliUnits(double value) =>
            (int)Math.Round(value * 1000.0, MidpointRounding.AwayFromZero);

        /// <summary>The engine's int back as the script value: 350000 is 350, 250 is 0.25. Not rounded: a comparison must answer what the raw int compare answers.</summary>
        public static double FromMilliUnits(int stored) => stored / 1000.0;

        /// <summary>The Q15 store of a salary: 0.05 is 1638 and 1 is 32768. 0x140C354A0#L113</summary>
        public static long ToQ15Units(double value) =>
            (long)Math.Round(value * 0x8000, MidpointRounding.AwayFromZero);

        /// <summary>The engine's Q15 back as the script value.</summary>
        public static double FromQ15Units(long stored) => stored / 32768.0;
    }
}
