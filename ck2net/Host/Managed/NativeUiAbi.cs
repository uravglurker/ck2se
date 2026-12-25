using System;
using System.Runtime.InteropServices;

namespace Ck2Net.Host
{
    /// <summary>Flat CK2UI C ABI (ck2ui/include/ck2ui_abi.h) as seen by the managed bridge.</summary>
    internal static unsafe class NativeUiAbi
    {
        internal const uint AbiVersion = 1;
        internal const uint CallbacksVersion = 2;
        internal const int ApiSize = 216;

        [StructLayout(LayoutKind.Sequential)]
        internal struct NativeUiRect
        {
            public int X;
            public int Y;
            public int Width;
            public int Height;
        }

        [StructLayout(LayoutKind.Sequential)]
        internal struct NativeUiSize
        {
            public int Width;
            public int Height;
        }

        [StructLayout(LayoutKind.Sequential)]
        internal struct NativeUiViewConfig
        {
            public uint StructSize;
            public uint Reserved0;
            public nint Source;
            public NativeUiRect Rect;
            public int MinWidth;
            public int MinHeight;
            public int MaxWidth;
            public int MaxHeight;
            public double Opacity;
            public int Z;
            public uint ZMode;
            public uint HorizontalAnchor;
            public uint VerticalAnchor;
            public byte Resizable;
            public byte Movable;
            public byte Draggable;
            public byte Tossable;
            public byte ClickThrough;
            public byte Bounceoff;
            public byte KeyboardCapture;
            public byte Pinned;
            public byte VisibleOnStart;
            public byte AudioEnabled;
            public byte HasRect;
            public fixed byte Reserved1[5];
        }

        [StructLayout(LayoutKind.Sequential)]
        internal struct NativeUiCallbacks
        {
            public uint Version;
            public uint StructSize;
            public nint User;
            public delegate* unmanaged[Cdecl]<nint, uint, nint, void> AvailabilityChanged;
            public delegate* unmanaged[Cdecl]<nint, NativeUiSize, void> ClientAreaChanged;
            public delegate* unmanaged[Cdecl]<nint, nint, ulong, void> ViewShown;
            public delegate* unmanaged[Cdecl]<nint, nint, ulong, void> ViewReady;
            public delegate* unmanaged[Cdecl]<nint, nint, ulong, nint, nint, void> ViewMessage;
            public delegate* unmanaged[Cdecl]<nint, nint, ulong, uint, void> ViewClosed;
            public delegate* unmanaged[Cdecl]<nint, nint, ulong, nint, void> ViewFailed;
            public delegate* unmanaged[Cdecl]<nint, nint, ulong, byte, void> ViewKeyboardChanged;
            public delegate* unmanaged[Cdecl]<nint, nint, ulong, NativeUiRect, uint, void> ViewGeometryChanged;
            public delegate* unmanaged[Cdecl]<nint, nint, ulong, uint, void> ViewRequest;
        }

        [StructLayout(LayoutKind.Sequential)]
        internal struct NativeUiApi
        {
            public uint AbiVersion;
            public uint StructSize;
            public delegate* unmanaged[Cdecl]<nint, byte> SetCallbacks;
            public delegate* unmanaged[Cdecl]<uint> Availability;
            public delegate* unmanaged[Cdecl]<nint> LastError;
            public delegate* unmanaged[Cdecl]<uint> Phase;
            public delegate* unmanaged[Cdecl]<byte> DevToolsEnabled;
            public delegate* unmanaged[Cdecl]<NativeUiSize> ClientArea;
            public delegate* unmanaged[Cdecl]<nint, nint, nint*, byte> ViewCreate;
            public delegate* unmanaged[Cdecl]<nint, NativeUiViewConfig*, byte> ViewConfigure;
            public delegate* unmanaged[Cdecl]<nint, void> ViewDestroy;
            public delegate* unmanaged[Cdecl]<nint, byte> ViewShow;
            public delegate* unmanaged[Cdecl]<nint, byte> ViewHide;
            public delegate* unmanaged[Cdecl]<nint, byte> ViewClose;
            public delegate* unmanaged[Cdecl]<nint, byte> ViewReload;
            public delegate* unmanaged[Cdecl]<nint, nint, byte> ViewNavigate;
            public delegate* unmanaged[Cdecl]<nint, NativeUiRect, byte> ViewSetRect;
            public delegate* unmanaged[Cdecl]<nint, int, int, byte> ViewMoveTo;
            public delegate* unmanaged[Cdecl]<nint, int, int, byte> ViewResize;
            public delegate* unmanaged[Cdecl]<nint, uint, uint, byte> ViewSetAnchors;
            public delegate* unmanaged[Cdecl]<nint, byte> ViewFocus;
            public delegate* unmanaged[Cdecl]<nint, byte> ViewReleaseKeyboard;
            public delegate* unmanaged[Cdecl]<nint, nint, nint, byte> ViewSend;
            public delegate* unmanaged[Cdecl]<nint, byte, byte> ViewSetAudioEnabled;
            public delegate* unmanaged[Cdecl]<nint, byte> ViewOpenDevTools;
            public delegate* unmanaged[Cdecl]<nint, nint, byte> AllowRemoteOrigin;
            public delegate* unmanaged[Cdecl]<nint, byte, double, byte> SetAudio;
            public delegate* unmanaged[Cdecl]<nint, byte> SetOrigin;

            internal bool HasAllEntries()
            {
                return SetCallbacks != null && Availability != null && LastError != null &&
                    Phase != null && DevToolsEnabled != null && ClientArea != null &&
                    ViewCreate != null && ViewConfigure != null && ViewDestroy != null &&
                    ViewShow != null && ViewHide != null && ViewClose != null &&
                    ViewReload != null && ViewNavigate != null && ViewSetRect != null &&
                    ViewMoveTo != null && ViewResize != null && ViewSetAnchors != null &&
                    ViewFocus != null && ViewReleaseKeyboard != null && ViewSend != null &&
                    ViewSetAudioEnabled != null && ViewOpenDevTools != null &&
                    AllowRemoteOrigin != null && SetAudio != null && SetOrigin != null;
            }
        }
    }
}
