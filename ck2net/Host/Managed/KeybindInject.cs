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
        InvalidPointer = 5,
        OutOfBounds = 6,
    }

    /// <summary>Mouse action ordinals mirroring ck2keybind_abi.h (Ck2KeybindMouseAction).</summary>
    internal enum KeybindMouseAction
    {
        Move = 0,
        Click = 1,
        Down = 2,
        Up = 3,
        Wheel = 4,
    }

    /// <summary>Mouse button ordinals mirroring ck2keybind_abi.h (Ck2KeybindMouseButton).</summary>
    internal enum KeybindMouseButton
    {
        Left = 0,
        Right = 1,
        Middle = 2,
    }

    /// <summary>What one synthetic input call reported, copied off the game thread.</summary>
    internal readonly struct KeybindInjectOutcome
    {
        internal KeybindInjectOutcome(KeybindInjectResult result, string error, uint scancode,
            uint keydownEvents, uint keyupEvents, uint textEvents, uint scheduledKeyups,
            bool isCharacter, int mouseX = 0, int mouseY = 0, int renderWidth = 0,
            int renderHeight = 0, uint mouseEvents = 0, bool pointerActive = false,
            uint mouseScheduled = 0)
        {
            Result = result;
            Error = error;
            Scancode = scancode;
            KeydownEvents = keydownEvents;
            KeyupEvents = keyupEvents;
            TextEvents = textEvents;
            ScheduledKeyups = scheduledKeyups;
            IsCharacter = isCharacter;
            MouseX = mouseX;
            MouseY = mouseY;
            RenderWidth = renderWidth;
            RenderHeight = renderHeight;
            MouseEvents = mouseEvents;
            PointerActive = pointerActive;
            MouseScheduled = mouseScheduled;
        }

        internal KeybindInjectResult Result { get; }

        internal string Error { get; }

        internal uint Scancode { get; }

        internal uint KeydownEvents { get; }

        internal uint KeyupEvents { get; }

        internal uint TextEvents { get; }

        internal uint ScheduledKeyups { get; }

        internal bool IsCharacter { get; }

        internal int MouseX { get; }

        internal int MouseY { get; }

        internal int RenderWidth { get; }

        internal int RenderHeight { get; }

        internal uint MouseEvents { get; }

        internal bool PointerActive { get; }

        internal uint MouseScheduled { get; }

        internal static KeybindInjectOutcome Refused(KeybindInjectResult result, string error) =>
            new(result, error, 0, 0, 0, 0, 0, false);
    }

    /// <summary>Implemented by native keybind backends that can push synthetic SDL input.</summary>
    internal interface IKeybindInputBackend
    {
        KeybindInjectOutcome InjectKey(string key, KeybindInjectAction action,
            KeybindInjectModifier modifiers);

        KeybindInjectOutcome InjectText(string text);

        KeybindInjectOutcome InjectMouse(int x, int y, KeybindMouseAction action,
            KeybindMouseButton button, uint clicks, int delta);
    }
}
