using System;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using Ck2Net.Api;

namespace Ck2Net.Host
{
    /// <summary>Mirrors ck2net::CoSaveEvent: 40 bytes on x64, strings valid only for the call.</summary>
    [StructLayout(LayoutKind.Sequential)]
    internal struct CoSaveEventNative
    {
        public int Event;
        public int Flags;
        public int Result;
        public int Ironman;
        public nint StreamPath;
        public nint SaveName;
        public nint AbsolutePath;
    }

    /// <summary>The managed save-event observer: forwards the game's save/load events to the co-save store on the game thread.</summary>
    internal static unsafe class CoSaveBridge
    {
        private const int EventSessionReset = 0;
        private const int EventWritten = 1;
        private const int EventAutoWritten = 2;
        private const int EventLoadBegin = 3;
        private const int EventLoadEnd = 4;

        // Test-host only: the harness sets this while proving an observer failure is logged and
        // never reaches the native caller. The game leaves it unset.
        private const string FaultVariable = "CK2NET_TEST_COSAVE_FAULT";
        // The test host sets CK2NET_TEST_TIMEOUT_SCALE for every fixture run; the game never sets it.
        private static readonly bool s_testHost =
            Environment.GetEnvironmentVariable("CK2NET_TEST_TIMEOUT_SCALE") is not null;

        static CoSaveBridge()
        {
            int size = Marshal.SizeOf<CoSaveEventNative>();
            if (size != 40)
                throw new InvalidOperationException(
                    $"CoSaveEventNative is {size} bytes; the native CoSaveEvent is 40");
        }

        internal static void Install()
        {
            delegate* unmanaged[Cdecl]<nint, void> thunk = &Observe;
            Ck2NetRuntime.Host.SetSaveEventObserver((nint)thunk);
        }

        internal static void Clear()
        {
            Ck2NetRuntime.Host.SetSaveEventObserver(0);
        }

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        private static void Observe(nint eventPointer)
        {
            try
            {
                if (eventPointer == 0)
                    return;
                if (s_testHost && Environment.GetEnvironmentVariable(FaultVariable) == "1")
                    throw new InvalidOperationException("injected test fault");
                CoSaveEventNative record = *(CoSaveEventNative*)eventPointer;
                switch (record.Event)
                {
                    case EventSessionReset:
                        CoSave.Clear();
                        break;
                    case EventWritten:
                        Save(record, autosave: false);
                        break;
                    case EventAutoWritten:
                        Save(record, autosave: true);
                        break;
                    case EventLoadBegin:
                        CoSave.LoadBegin(ReadString(record.AbsolutePath));
                        break;
                    case EventLoadEnd:
                        CoSave.LoadEnd(ReadString(record.AbsolutePath), record.Ironman != 0);
                        break;
                }
            }
            catch (Exception exception)
            {
                try
                {
                    ModLoader.Log(2, $"ck2net: co-save observer failed: {exception.GetType().Name}: {exception.Message}");
                }
                catch (Exception)
                {
                }
            }
        }

        private static void Save(CoSaveEventNative record, bool autosave)
        {
            if (record.Result != 0)
                return;
            string? path = ReadString(record.AbsolutePath);
            if (string.IsNullOrEmpty(path))
                return;
            CoSave.Save(path, record.Result, record.Ironman != 0, autosave);
        }

        private static string? ReadString(nint pointer) =>
            pointer == 0 ? null : Marshal.PtrToStringUTF8(pointer);
    }
}
