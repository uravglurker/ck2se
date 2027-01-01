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
        private readonly int[]? _slots;
        private readonly Dictionary<string, int>? _scriptValues;

        /// <summary>One block per definition instance.</summary>
        internal ModifierBlock(IReadOnlyList<ContentValue> values, Action<string, object?> record,
            string prefix = "")
        {
            _values = values;
            _record = record;
            _prefix = prefix;
        }

        /// <summary>A standalone value block, not bound to a definition: typed slots and script keys are stored in the engine's x1000 ints and read back. 0x140C352D0#L21-L22</summary>
        public ModifierBlock()
        {
            _values = Array.Empty<ContentValue>();
            _record = static (_, _) => { };
            _prefix = "";
            _slots = new int[SlotCount];
            _scriptValues = new Dictionary<string, int>(StringComparer.Ordinal);
        }

        /// <summary>A standalone value block primed with the engine's stored x1000 ints in slot order and an unset script-key map: the merged base + custom block.</summary>
        internal ModifierBlock(ReadOnlySpan<int> slots)
            : this()
        {
            if (slots.Length != SlotCount)
                throw new ArgumentException(
                    "a value block holds " + SlotCount + " slots", nameof(slots));
            slots.CopyTo(_slots!);
        }

        /// <summary>A script-defined modifier name, one of the 224 names common/modifier_definitions defines. 0x14086D420#L50-L78</summary>
        public float this[string script]
        {
            get => Get(script);
            set => Set(script, value);
        }

        /// <summary>The x1000 fixed-point store (0x140C352D0#L21-L22): 2 is 2000 and 0.05 is 50. 0x140C352D0#L21-L22</summary>
        public static int ToMilliUnits(float value) => ScriptUnits.ToMilliUnits(value);

        /// <summary>The value of a script key in script units, or 0 when unset. On a definition builder it replays the last value this builder recorded.</summary>
        public float Get(string script) => TryGet(script, out float value) ? value : 0f;

        /// <summary>Tries to read a script key: a standalone block answers when its stored x1000 int is non-zero; a definition builder answers when it recorded the key.</summary>
        public bool TryGet(string script, out float value)
        {
            value = 0f;
            if (string.IsNullOrEmpty(script))
                return false;
            if (_slots is not null)
            {
                int slot = BuiltInSlot(script);
                int stored;
                if (slot >= 0)
                    stored = _slots[slot];
                else if (!_scriptValues!.TryGetValue(script, out stored))
                    return false;
                if (stored == 0)
                    return false;
                value = (float)ScriptUnits.FromMilliUnits(stored);
                return true;
            }
            string key = _prefix + script;
            for (int index = _values.Count - 1; index >= 0; index -= 1)
            {
                ContentValue recorded = _values[index];
                if (!string.Equals(recorded.Field, key, StringComparison.Ordinal))
                    continue;
                value = recorded.Value switch
                {
                    float number => number,
                    int number => number,
                    _ => 0f,
                };
                return true;
            }
            return false;
        }

        /// <summary>The engine's x1000 int at a built-in slot: the stored int on a standalone block, or the milli value of what a definition builder recorded; 0 when unset.</summary>
        public int GetMilli(int slot)
        {
            if (slot < 0 || slot >= SlotCount)
                throw new ArgumentOutOfRangeException(nameof(slot), slot,
                    "the modifier block has " + SlotCount + " built-in slots");
            if (_slots is not null)
                return _slots[slot];
            return ScriptUnits.ToMilliUnits(Get(BuiltInScripts[slot]));
        }

        /// <summary>Tries to read a built-in slot: true when its x1000 int is non-zero.</summary>
        public bool TryGet(int slot, out int milli)
        {
            milli = GetMilli(slot);
            return milli != 0;
        }

        /// <summary>Copies the built-in slots' stored x1000 ints in slot order into destination, which must hold SlotCount ints: the bulk read the host's modifier-provider bridge takes.</summary>
        public void CopyMilli(Span<int> destination)
        {
            if (destination.Length < SlotCount)
                throw new ArgumentException(
                    "destination must hold at least " + SlotCount + " slots", nameof(destination));
            if (_slots is not null)
            {
                _slots.AsSpan().CopyTo(destination);
                return;
            }
            for (int slot = 0; slot < SlotCount; slot += 1)
                destination[slot] = GetMilli(slot);
        }

        /// <summary>Records the pair the loader reads: the script key, in script units. A standalone block stores the engine's x1000 int instead.</summary>
        private void Set(string script, float value)
        {
            ArgumentException.ThrowIfNullOrEmpty(script);
            if (_slots is not null)
            {
                int milli = ScriptUnits.ToMilliUnits(value);
                int slot = BuiltInSlot(script);
                if (slot >= 0)
                    _slots[slot] = milli;
                else
                    _scriptValues![script] = milli;
                return;
            }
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
