using System;

namespace Ck2Net.Host
{
    /// <summary>Synthetic key action ordinals mirroring ck2keybind_abi.h (Ck2KeybindInjectAction).</summary>
    internal enum KeybindInjectAction
    {
        Tap = 0,
        Down = 1,
        Up = 2,
    }

    /// <summary>Modifier bits mirroring ck2keybind_abi.h (Ck2KeybindInjectModifier).</summary>
    [Flags]
    internal enum KeybindInjectModifier : uint
    {
        None = 0,
        Ctrl = 1u << 0,
        Alt = 1u << 1,
        Shift = 1u << 2,
    }

    /// <summary>Result ordinals mirroring ck2keybind_abi.h (Ck2KeybindInjectResult).</summary>
    internal enum KeybindInjectResult
    {
        Ok = 0,
        InvalidKey = 1,
        InvalidText = 2,
        Unavailable = 3,
        Faulted = 4,
    }

    /// <summary>What one synthetic input call reported, copied off the game thread.</summary>
    internal readonly struct KeybindInjectOutcome
    {
        internal KeybindInjectOutcome(KeybindInjectResult result, string error, uint scancode,
            uint keydownEvents, uint keyupEvents, uint textEvents, uint scheduledKeyups,
            bool isCharacter)
        {
            Result = result;
            Error = error;
            Scancode = scancode;
            KeydownEvents = keydownEvents;
            KeyupEvents = keyupEvents;
            TextEvents = textEvents;
            ScheduledKeyups = scheduledKeyups;
            IsCharacter = isCharacter;
        }

        internal KeybindInjectResult Result { get; }

        internal string Error { get; }

        internal uint Scancode { get; }

        internal uint KeydownEvents { get; }

        internal uint KeyupEvents { get; }

        internal uint TextEvents { get; }

        internal uint ScheduledKeyups { get; }

        internal bool IsCharacter { get; }

        internal static KeybindInjectOutcome Refused(KeybindInjectResult result, string error) =>
            new(result, error, 0, 0, 0, 0, 0, false);
    }

    /// <summary>Implemented by native keybind backends that can push synthetic SDL input.</summary>
    internal interface IKeybindInputBackend
    {
        KeybindInjectOutcome InjectKey(string key, KeybindInjectAction action,
            KeybindInjectModifier modifiers);

        KeybindInjectOutcome InjectText(string text);
    }
}
