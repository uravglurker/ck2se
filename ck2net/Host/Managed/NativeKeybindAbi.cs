using System;
using System.Runtime.InteropServices;

namespace Ck2Net.Host
{
    /// <summary>Flat CK2KEYBIND C ABI (ck2keybind/include/ck2keybind_abi.h) as seen by the managed bridge.</summary>
    internal static unsafe class NativeKeybindAbi
    {
        internal const uint AbiVersion = 1;
        internal const uint CallbacksVersion = 3;
        internal const int ApiSize = 144;
        internal const int ActionInfoSize = 520;
        internal const int CustomActionSize = 40;
        internal const int CallbacksSize = 48;
        internal const int InjectInfoSize = 28;
        internal const int MouseInfoSize = 32;

        [StructLayout(LayoutKind.Sequential)]
        internal struct NativeKeybindActionInfo
        {
            public uint StructSize;
            public uint Kind;
            public fixed byte Id[64];
            public fixed byte Group[192];
            public fixed byte Label[96];
            public fixed byte DefaultChord[48];
            public fixed byte CurrentChord[48];
            public byte IsOverride;
            public byte Divergent;
            public ushort DeclarationCount;
            public fixed byte Property[20];
            public fixed byte Reserved[7];
            public byte Padding0;
            public fixed byte Source[32];
        }

        [StructLayout(LayoutKind.Sequential)]
        internal struct NativeKeybindInjectInfo
        {
            public uint StructSize;
            public uint Scancode;
            public uint KeydownEvents;
            public uint KeyupEvents;
            public uint TextEvents;
            public uint ScheduledKeyups;
            public byte IsCharacter;
            public byte Reserved0;
            public byte Reserved1;
            public byte Reserved2;
        }

        [StructLayout(LayoutKind.Sequential)]
        internal struct NativeKeybindMouseInfo
        {
            public uint StructSize;
            public int X;
            public int Y;
            public int RenderWidth;
            public int RenderHeight;
            public uint Events;
            public uint Scheduled;
            public byte PointerActive;
            public byte Reserved0;
            public byte Reserved1;
            public byte Reserved2;
        }

        [StructLayout(LayoutKind.Sequential)]
        internal struct NativeKeybindCustomAction
        {
            public uint StructSize;
            public uint Reserved0;
            public nint Id;
            public nint ModId;
            public nint Label;
            public nint DefaultChord;
        }

        [StructLayout(LayoutKind.Sequential)]
        internal struct NativeKeybindCallbacks
        {
            public uint Version;
            public uint StructSize;
            public nint User;
            public delegate* unmanaged[Cdecl]<nint, void> ToggleRequested;
            public delegate* unmanaged[Cdecl]<nint, nint, nint, uint, void> CaptureCompleted;
            public delegate* unmanaged[Cdecl]<nint, nint, void> ActionTriggered;
            public delegate* unmanaged[Cdecl]<nint, void> BindingsChanged;
        }

        [StructLayout(LayoutKind.Sequential)]
        internal struct NativeKeybindApi
        {
            public uint AbiVersion;
            public uint StructSize;
            public delegate* unmanaged[Cdecl]<nint, byte> SetCallbacks;
            public delegate* unmanaged[Cdecl]<uint> Availability;
            public delegate* unmanaged[Cdecl]<nint> LastError;
            public delegate* unmanaged[Cdecl]<uint> ActionCount;
            public delegate* unmanaged[Cdecl]<uint, NativeKeybindActionInfo*, byte> ActionAt;
            public delegate* unmanaged[Cdecl]<nint, nint, uint> SetChord;
            public delegate* unmanaged[Cdecl]<nint, uint> ResetChord;
            public delegate* unmanaged[Cdecl]<uint> ResetAll;
            public delegate* unmanaged[Cdecl]<byte> MenuOpen;
            public delegate* unmanaged[Cdecl]<byte, byte> SetMenuOpen;
            public delegate* unmanaged[Cdecl]<nint, byte> BeginCapture;
            public delegate* unmanaged[Cdecl]<void> CancelCapture;
            public delegate* unmanaged[Cdecl]<nint, uint, byte> ToggleChord;
            public delegate* unmanaged[Cdecl]<NativeKeybindCustomAction*, uint> RegisterCustomAction;
            public delegate* unmanaged[Cdecl]<nint, uint, uint, NativeKeybindInjectInfo*, uint> InjectKey;
            public delegate* unmanaged[Cdecl]<nint, NativeKeybindInjectInfo*, uint> InjectText;
            public delegate* unmanaged[Cdecl]<int, int, uint, uint, uint, int, NativeKeybindMouseInfo*, uint> InjectMouse;

            internal bool HasAllEntries()
            {
                return SetCallbacks != null && Availability != null && LastError != null &&
                    ActionCount != null && ActionAt != null && SetChord != null &&
                    ResetChord != null && ResetAll != null && MenuOpen != null &&
                    SetMenuOpen != null && BeginCapture != null && CancelCapture != null &&
                    ToggleChord != null && RegisterCustomAction != null &&
                    InjectKey != null && InjectText != null && InjectMouse != null;
            }
        }

        // Pins the managed mirror to the native ABI layout; returns null when every check matches.
        internal static string? ValidateLayout()
        {
            if (sizeof(NativeKeybindApi) != ApiSize)
                return "managed CK2KEYBIND API table is " + sizeof(NativeKeybindApi) + " bytes, expected " + ApiSize;
            if (sizeof(NativeKeybindActionInfo) != ActionInfoSize)
                return "managed CK2KEYBIND action info is " + sizeof(NativeKeybindActionInfo) + " bytes, expected " + ActionInfoSize;
            if (sizeof(NativeKeybindCustomAction) != CustomActionSize)
                return "managed CK2KEYBIND custom action is " + sizeof(NativeKeybindCustomAction) + " bytes, expected " + CustomActionSize;
            if (sizeof(NativeKeybindCallbacks) != CallbacksSize)
                return "managed CK2KEYBIND callbacks is " + sizeof(NativeKeybindCallbacks) + " bytes, expected " + CallbacksSize;
            if (sizeof(NativeKeybindInjectInfo) != InjectInfoSize)
                return "managed CK2KEYBIND inject info is " + sizeof(NativeKeybindInjectInfo) + " bytes, expected " + InjectInfoSize;
            if (sizeof(NativeKeybindMouseInfo) != MouseInfoSize)
                return "managed CK2KEYBIND mouse info is " + sizeof(NativeKeybindMouseInfo) + " bytes, expected " + MouseInfoSize;

            string? error = null;
            CheckOffset<NativeKeybindApi>("AbiVersion", 0, ref error);
            CheckOffset<NativeKeybindApi>("StructSize", 4, ref error);
            CheckOffset<NativeKeybindApi>("SetCallbacks", 8, ref error);
            CheckOffset<NativeKeybindApi>("Availability", 16, ref error);
            CheckOffset<NativeKeybindApi>("LastError", 24, ref error);
            CheckOffset<NativeKeybindApi>("ActionCount", 32, ref error);
            CheckOffset<NativeKeybindApi>("ActionAt", 40, ref error);
            CheckOffset<NativeKeybindApi>("SetChord", 48, ref error);
            CheckOffset<NativeKeybindApi>("ResetChord", 56, ref error);
            CheckOffset<NativeKeybindApi>("ResetAll", 64, ref error);
            CheckOffset<NativeKeybindApi>("MenuOpen", 72, ref error);
            CheckOffset<NativeKeybindApi>("SetMenuOpen", 80, ref error);
            CheckOffset<NativeKeybindApi>("BeginCapture", 88, ref error);
            CheckOffset<NativeKeybindApi>("CancelCapture", 96, ref error);
            CheckOffset<NativeKeybindApi>("ToggleChord", 104, ref error);
            CheckOffset<NativeKeybindApi>("RegisterCustomAction", 112, ref error);
            CheckOffset<NativeKeybindApi>("InjectKey", 120, ref error);
            CheckOffset<NativeKeybindApi>("InjectText", 128, ref error);
            CheckOffset<NativeKeybindApi>("InjectMouse", 136, ref error);

            CheckOffset<NativeKeybindInjectInfo>("StructSize", 0, ref error);
            CheckOffset<NativeKeybindInjectInfo>("Scancode", 4, ref error);
            CheckOffset<NativeKeybindInjectInfo>("KeydownEvents", 8, ref error);
            CheckOffset<NativeKeybindInjectInfo>("KeyupEvents", 12, ref error);
            CheckOffset<NativeKeybindInjectInfo>("TextEvents", 16, ref error);
            CheckOffset<NativeKeybindInjectInfo>("ScheduledKeyups", 20, ref error);
            CheckOffset<NativeKeybindInjectInfo>("IsCharacter", 24, ref error);

            CheckOffset<NativeKeybindMouseInfo>("StructSize", 0, ref error);
            CheckOffset<NativeKeybindMouseInfo>("X", 4, ref error);
            CheckOffset<NativeKeybindMouseInfo>("Y", 8, ref error);
            CheckOffset<NativeKeybindMouseInfo>("RenderWidth", 12, ref error);
            CheckOffset<NativeKeybindMouseInfo>("RenderHeight", 16, ref error);
            CheckOffset<NativeKeybindMouseInfo>("Events", 20, ref error);
            CheckOffset<NativeKeybindMouseInfo>("Scheduled", 24, ref error);
            CheckOffset<NativeKeybindMouseInfo>("PointerActive", 28, ref error);

            CheckOffset<NativeKeybindActionInfo>("StructSize", 0, ref error);
            CheckOffset<NativeKeybindActionInfo>("Kind", 4, ref error);
            CheckOffset<NativeKeybindActionInfo>("Id", 8, ref error);
            CheckOffset<NativeKeybindActionInfo>("Group", 72, ref error);
            CheckOffset<NativeKeybindActionInfo>("Label", 264, ref error);
            CheckOffset<NativeKeybindActionInfo>("DefaultChord", 360, ref error);
            CheckOffset<NativeKeybindActionInfo>("CurrentChord", 408, ref error);
            CheckOffset<NativeKeybindActionInfo>("IsOverride", 456, ref error);
            CheckOffset<NativeKeybindActionInfo>("Divergent", 457, ref error);
            CheckOffset<NativeKeybindActionInfo>("DeclarationCount", 458, ref error);
            CheckOffset<NativeKeybindActionInfo>("Property", 460, ref error);
            CheckOffset<NativeKeybindActionInfo>("Reserved", 480, ref error);
            CheckOffset<NativeKeybindActionInfo>("Padding0", 487, ref error);
            CheckOffset<NativeKeybindActionInfo>("Source", 488, ref error);

            CheckOffset<NativeKeybindCustomAction>("StructSize", 0, ref error);
            CheckOffset<NativeKeybindCustomAction>("Reserved0", 4, ref error);
            CheckOffset<NativeKeybindCustomAction>("Id", 8, ref error);
            CheckOffset<NativeKeybindCustomAction>("ModId", 16, ref error);
            CheckOffset<NativeKeybindCustomAction>("Label", 24, ref error);
            CheckOffset<NativeKeybindCustomAction>("DefaultChord", 32, ref error);

            CheckOffset<NativeKeybindCallbacks>("Version", 0, ref error);
            CheckOffset<NativeKeybindCallbacks>("StructSize", 4, ref error);
            CheckOffset<NativeKeybindCallbacks>("User", 8, ref error);
            CheckOffset<NativeKeybindCallbacks>("ToggleRequested", 16, ref error);
            CheckOffset<NativeKeybindCallbacks>("CaptureCompleted", 24, ref error);
            CheckOffset<NativeKeybindCallbacks>("ActionTriggered", 32, ref error);
            CheckOffset<NativeKeybindCallbacks>("BindingsChanged", 40, ref error);
            return error;
        }

        private static void CheckOffset<T>(string field, int expected, ref string? error)
        {
            if (error is not null)
                return;
            int actual = (int)Marshal.OffsetOf<T>(field);
            if (actual != expected)
                error = typeof(T).Name + "." + field + " offset " + actual + ", expected " + expected;
        }
    }
}
