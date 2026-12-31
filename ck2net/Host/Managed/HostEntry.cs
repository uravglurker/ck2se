using System;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Threading;
using Ck2Net.Api;

namespace Ck2Net.Host
{
    /// <summary>The four entry points the native side resolves from this assembly with hostfxr's load_assembly_and_get_function_pointer and UNMANAGEDCALLERSONLY_METHOD: public static, Cdecl.</summary>
    public static class HostEntry
    {
        private static volatile bool _attached;
        private static int _registrationThreadId;

        /// <summary>The ABI version.</summary>
        [UnmanagedCallersOnly(EntryPoint = "Ck2NetHost_Version", CallConvs = new[] { typeof(CallConvCdecl) })]
        public static int Ck2NetHost_Version() => Ck2NetRuntime.Version;

        /// <summary>Bytes the native side allocates for the function table.</summary>
        [UnmanagedCallersOnly(EntryPoint = "Ck2NetHost_SizeOfTable", CallConvs = new[] { typeof(CallConvCdecl) })]
        public static int Ck2NetHost_SizeOfTable() => Ck2NetRuntime.SizeOfTable;

        /// <summary>Binds the host table and creates the registry the mods receive.</summary>
        [UnmanagedCallersOnly(EntryPoint = "Ck2NetHost_Initialize", CallConvs = new[] { typeof(CallConvCdecl) })]
        public static int Ck2NetHost_Initialize(nint table)
        {
            try
            {
                int result = Ck2NetRuntime.Bind(table);
                if (result != 0 && result != Ck2NetRuntime.BindAlreadyBound)
                {
                    ModLoader.Log(2, $"ck2net: Ck2NetHost_Initialize: binding the table returned {result}");
                    return result;
                }

                CoSaveBridge.Install();
                _attached = true;
                Volatile.Write(ref _registrationThreadId, Environment.CurrentManagedThreadId);
                if (result == Ck2NetRuntime.BindAlreadyBound)
                {
                    ModLoader.Log(0, "ck2net: ck2net.host already attached, keeping the bound table");
                    return 0;
                }

                ModLoader.Log(0, $"ck2net: ck2net.host attached (api {Ck2NetRuntime.Version}, table {Ck2NetRuntime.SizeOfTable} bytes)");
                Ck2NetRuntime.BeginMod("ck2net");
                try
                {
                    CoreRoutes.Register(Ck2NetRuntime.Registry.HttpApi);
                }
                finally
                {
                    Ck2NetRuntime.EndMod();
                }
                GameThreadDispatcher.Attach();
                ModLoader.Log(0, "ck2net: game-thread dispatch attached to the pump tick");
                HttpServer.Start(Ck2NetRuntime.Registry.HttpApi.Routes);
                if (HttpServer.IsListening && HttpServer.Origin.Length != 0)
                    UiHost.Attach(HttpServer.Origin);
                else
                    UiHost.AttachUnavailable("the HTTP listener is not available; the web UI is unavailable");
                KeybindHost.Attach();
                return 0;
            }
            catch (Exception exception)
            {
                ModLoader.Log(2, $"ck2net: Ck2NetHost_Initialize failed: {exception}");
                return 4;
            }
        }

        /// <summary>Stops the HTTP listener cleanly; harness-only today because the game never shuts CoreCLR down.</summary>
        [UnmanagedCallersOnly(EntryPoint = "Ck2NetHost_Shutdown", CallConvs = new[] { typeof(CallConvCdecl) })]
        public static int Ck2NetHost_Shutdown()
        {
            try
            {
                if (Ck2NetRuntime.IsBound)
                    CoSaveBridge.Clear();
                GameThreadDispatcher.Shutdown();
                HttpServer.Stop();
                return 0;
            }
            catch (Exception exception)
            {
                ModLoader.Log(2, $"ck2net: Ck2NetHost_Shutdown failed: {exception}");
                return 4;
            }
        }

        [UnmanagedCallersOnly(EntryPoint = "Ck2NetHost_LoadMod", CallConvs = new[] { typeof(CallConvCdecl) })]
        public static int Ck2NetHost_LoadMod(nint utf8Path)
        {
            try
            {
                if (!_attached)
                {
                    ModLoader.Log(2, "ck2net: Ck2NetHost_LoadMod called before Ck2NetHost_Initialize");
                    return 3;
                }

                int registrationThread = Volatile.Read(ref _registrationThreadId);
                if (registrationThread != 0 && registrationThread != Environment.CurrentManagedThreadId)
                {
                    ModLoader.Log(1,
                        "ck2net: Ck2NetHost_LoadMod called off the host registration thread - refused");
                    return 3;
                }

                string path = Marshal.PtrToStringUTF8(utf8Path) ?? string.Empty;
                return ModLoader.LoadFolder(path);
            }
            catch (Exception exception)
            {
                ModLoader.Log(2, $"ck2net: Ck2NetHost_LoadMod failed: {exception}");
                return 4;
            }
        }
    }
}
