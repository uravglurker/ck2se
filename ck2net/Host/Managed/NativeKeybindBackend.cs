using System;
using System.Collections.Generic;
using System.IO;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;
using Ck2Net.Api;

namespace Ck2Net.Host
{
    /// <summary>The managed IKeybindBackend over CK2KEYBIND.dll's flat C ABI.</summary>
    internal sealed unsafe class NativeKeybindBackend : IKeybindBackend, IKeybindInputBackend
    {
        private readonly NativeKeybindAbi.NativeKeybindApi _api;
        private GCHandle _callbacksHandle;
        private string? _initError;
        private volatile string? _lastError;
        private volatile IReadOnlyList<KeybindAction> _actions = Array.Empty<KeybindAction>();
        private static int _callbackFailureLogged;
        private static int _postFailureLogged;

        private NativeKeybindBackend(NativeKeybindAbi.NativeKeybindApi api)
        {
            _api = api;
        }

        public bool Available => _api.Availability() == 1;

        public string? LastError
        {
            get
            {
                string? text = Utf8(_api.LastError());
                if (!string.IsNullOrEmpty(text))
                    return text;
                return _lastError;
            }
        }

        public string ToggleChord
        {
            get
            {
                byte* buffer = stackalloc byte[64];
                byte ok = _api.ToggleChord((nint)buffer, 64);
                if (ok == 0)
                {
                    CaptureLastError();
                    return string.Empty;
                }
                return Marshal.PtrToStringUTF8((nint)buffer) ?? string.Empty;
            }
        }

        public IReadOnlyList<KeybindAction> Actions => _actions;

        public bool MenuOpen
        {
            get => _api.MenuOpen() != 0;
            set
            {
                _api.SetMenuOpen((byte)(value ? 1 : 0));
                CaptureLastError();
            }
        }

        internal static bool TryCreate(out NativeKeybindBackend? backend, out string error)
        {
            backend = null;
            error = string.Empty;
            string? layout = NativeKeybindAbi.ValidateLayout();
            if (layout is not null)
            {
                error = layout;
                return false;
            }

            string? path = ResolvePluginPath(out error);
            if (path is null)
                return false;

            nint library;
            try
            {
                library = NativeLibrary.Load(path);
            }
            catch (Exception exception)
            {
                error = "CK2KEYBIND.dll could not be loaded: " +
                    exception.GetType().Name + ": " + exception.Message;
                return false;
            }

            if (!TryCreateFromLibrary(library, out backend, out error))
            {
                NativeLibrary.Free(library);
                return false;
            }
            return true;
        }

        private static bool TryCreateFromLibrary(nint library, out NativeKeybindBackend? backend,
            out string error)
        {
            backend = null;
            error = string.Empty;
            if (!NativeLibrary.TryGetExport(library, "Ck2keybind_AbiVersion", out nint versionPointer) ||
                versionPointer == 0)
            {
                error = "CK2KEYBIND.dll is missing export Ck2keybind_AbiVersion";
                return false;
            }
            if (!NativeLibrary.TryGetExport(library, "Ck2keybind_GetApi", out nint getApiPointer) ||
                getApiPointer == 0)
            {
                error = "CK2KEYBIND.dll is missing export Ck2keybind_GetApi";
                return false;
            }

            var exportedVersion = (delegate* unmanaged[Cdecl]<uint>)versionPointer;
            uint version = exportedVersion();
            if (version != NativeKeybindAbi.AbiVersion)
            {
                error = $"CK2KEYBIND.dll speaks ABI {version}; this host needs ABI {NativeKeybindAbi.AbiVersion}";
                return false;
            }

            var getApi = (delegate* unmanaged[Cdecl]<nint>)getApiPointer;
            nint tablePointer = getApi();
            if (tablePointer == 0)
            {
                error = "CK2KEYBIND.dll returned no ABI table";
                return false;
            }
            NativeKeybindAbi.NativeKeybindApi* raw = (NativeKeybindAbi.NativeKeybindApi*)tablePointer;
            if (raw->AbiVersion != NativeKeybindAbi.AbiVersion)
            {
                error = $"CK2KEYBIND.dll table ABI {raw->AbiVersion} is not compatible with ABI {NativeKeybindAbi.AbiVersion}";
                return false;
            }
            if (raw->StructSize < NativeKeybindAbi.ApiSize)
            {
                error = $"CK2KEYBIND.dll table size {raw->StructSize} is smaller than ABI {NativeKeybindAbi.AbiVersion} ({NativeKeybindAbi.ApiSize} bytes)";
                return false;
            }
            NativeKeybindAbi.NativeKeybindApi table = *raw;
            if (!table.HasAllEntries())
            {
                error = "CK2KEYBIND.dll ABI table has null entries";
                return false;
            }

            var instance = new NativeKeybindBackend(table);
            if (!instance.Initialize())
            {
                error = instance._initError ?? "CK2KEYBIND.dll refused the host setup";
                return false;
            }
            backend = instance;
            return true;
        }

        private static string? ResolvePluginPath(out string error)
        {
            error = string.Empty;
            string? configured = Environment.GetEnvironmentVariable("CK2NET_KEYBIND_PLUGIN");
            if (!string.IsNullOrWhiteSpace(configured))
            {
                string path = configured.Trim();
                if (Directory.Exists(path))
                    path = Path.Combine(path, "CK2KEYBIND.dll");
                if (File.Exists(path))
                    return Path.GetFullPath(path);
                error = "CK2KEYBIND.dll was not found at CK2NET_KEYBIND_PLUGIN";
                return null;
            }

            string assemblyDir = Path.GetDirectoryName(typeof(NativeKeybindBackend).Assembly.Location) ??
                string.Empty;
            if (assemblyDir.Length != 0)
            {
                string same = Path.Combine(assemblyDir, "CK2KEYBIND.dll");
                if (File.Exists(same))
                    return same;
                string? parent = Path.GetDirectoryName(assemblyDir);
                if (!string.IsNullOrEmpty(parent))
                {
                    string beside = Path.Combine(parent, "CK2KEYBIND.dll");
                    if (File.Exists(beside))
                        return beside;
                }
            }
            error = "CK2KEYBIND.dll was not found in the host plugin directory";
            return null;
        }

        private bool Initialize()
        {
            _callbacksHandle = GCHandle.Alloc(this, GCHandleType.Normal);
            var callbacks = new NativeKeybindAbi.NativeKeybindCallbacks
            {
                Version = NativeKeybindAbi.CallbacksVersion,
                StructSize = (uint)sizeof(NativeKeybindAbi.NativeKeybindCallbacks),
                User = GCHandle.ToIntPtr(_callbacksHandle),
                ToggleRequested = &OnToggleRequested,
                CaptureCompleted = &OnCaptureCompleted,
                ActionTriggered = &OnActionTriggered,
                BindingsChanged = &OnBindingsChanged,
            };
            byte accepted = _api.SetCallbacks((nint)(&callbacks));
            if (accepted != 1)
            {
                _callbacksHandle.Free();
                _initError = "CK2KEYBIND.dll refused the host callbacks";
                return false;
            }
            RefreshActions();
            return true;
        }

        public KeybindResult SetChord(string? actionId, string? chord)
        {
            byte[]? idBytes = actionId is null ? null : Utf8Z(actionId);
            byte[]? chordBytes = chord is null ? null : Utf8Z(chord);
            KeybindResult result;
            fixed (byte* idPointer = idBytes)
            fixed (byte* chordPointer = chordBytes)
                result = MapResult(_api.SetChord((nint)idPointer, (nint)chordPointer));
            CaptureLastError();
            if (result == KeybindResult.Ok)
                AfterChange();
            return result;
        }

        public KeybindResult ResetChord(string? actionId)
        {
            byte[]? idBytes = actionId is null ? null : Utf8Z(actionId);
            KeybindResult result;
            fixed (byte* idPointer = idBytes)
                result = MapResult(_api.ResetChord((nint)idPointer));
            CaptureLastError();
            if (result == KeybindResult.Ok)
                AfterChange();
            return result;
        }

        public KeybindResult ResetAll()
        {
            KeybindResult result = MapResult(_api.ResetAll());
            CaptureLastError();
            if (result == KeybindResult.Ok)
                AfterChange();
            return result;
        }

        public KeybindResult BeginCapture(string? actionId)
        {
            byte[]? idBytes = actionId is null ? null : Utf8Z(actionId);
            KeybindResult result;
            fixed (byte* idPointer = idBytes)
                result = MapResult(_api.BeginCapture((nint)idPointer));
            CaptureLastError();
            return result;
        }

        public void CancelCapture()
        {
            _api.CancelCapture();
        }

        public KeybindResult RegisterAction(string modId, string id, string label, string defaultChord)
        {
            byte[] idBytes = Utf8Z(id);
            byte[] modBytes = Utf8Z(modId);
            byte[] labelBytes = Utf8Z(label);
            byte[] chordBytes = Utf8Z(defaultChord);
            var custom = new NativeKeybindAbi.NativeKeybindCustomAction
            {
                StructSize = (uint)sizeof(NativeKeybindAbi.NativeKeybindCustomAction),
                Reserved0 = 0,
            };
            KeybindResult result;
            fixed (byte* idPointer = idBytes)
            fixed (byte* modPointer = modBytes)
            fixed (byte* labelPointer = labelBytes)
            fixed (byte* chordPointer = chordBytes)
            {
                custom.Id = (nint)idPointer;
                custom.ModId = (nint)modPointer;
                custom.Label = (nint)labelPointer;
                custom.DefaultChord = (nint)chordPointer;
                result = MapResult(_api.RegisterCustomAction(&custom));
            }
            CaptureLastError();
            if (result == KeybindResult.Ok)
                AfterChange();
            return result;
        }

        public KeybindInjectOutcome InjectKey(string key, KeybindInjectAction action,
            KeybindInjectModifier modifiers)
        {
            byte[] keyBytes = Utf8Z(key);
            var info = new NativeKeybindAbi.NativeKeybindInjectInfo
            {
                StructSize = (uint)sizeof(NativeKeybindAbi.NativeKeybindInjectInfo),
            };
            uint code;
            fixed (byte* keyPointer = keyBytes)
                code = _api.InjectKey((nint)keyPointer, (uint)action, (uint)modifiers, &info);
            return BuildInjectOutcome(code, info, "the synthetic key was refused");
        }

        public KeybindInjectOutcome InjectText(string text)
        {
            byte[] textBytes = Utf8Z(text);
            var info = new NativeKeybindAbi.NativeKeybindInjectInfo
            {
                StructSize = (uint)sizeof(NativeKeybindAbi.NativeKeybindInjectInfo),
            };
            uint code;
            fixed (byte* textPointer = textBytes)
                code = _api.InjectText((nint)textPointer, &info);
            return BuildInjectOutcome(code, info, "the synthetic text was refused");
        }

        public KeybindInjectOutcome InjectMouse(int x, int y, KeybindMouseAction action,
            KeybindMouseButton button, uint clicks, int delta)
        {
            var info = new NativeKeybindAbi.NativeKeybindMouseInfo
            {
                StructSize = (uint)sizeof(NativeKeybindAbi.NativeKeybindMouseInfo),
            };
            uint code = _api.InjectMouse(x, y, (uint)action, (uint)button, clicks, delta, &info);
            string? nativeError = Utf8(_api.LastError());
            CaptureLastError();
            KeybindInjectResult result = code <= (uint)KeybindInjectResult.OutOfBounds
                ? (KeybindInjectResult)code
                : KeybindInjectResult.Faulted;
            string error = result == KeybindInjectResult.Ok
                ? string.Empty
                : string.IsNullOrEmpty(nativeError)
                    ? "the synthetic mouse was refused (" + result + ")"
                    : nativeError;
            return new KeybindInjectOutcome(result, error, 0, 0, 0, 0, 0, false, info.X,
                info.Y, info.RenderWidth, info.RenderHeight, info.Events, info.PointerActive != 0,
                info.Scheduled);
        }

        private KeybindInjectOutcome BuildInjectOutcome(uint code,
            NativeKeybindAbi.NativeKeybindInjectInfo info, string fallbackError)
        {
            string? nativeError = Utf8(_api.LastError());
            CaptureLastError();
            KeybindInjectResult result = code <= (uint)KeybindInjectResult.Faulted
                ? (KeybindInjectResult)code
                : KeybindInjectResult.Faulted;
            string error = result == KeybindInjectResult.Ok
                ? string.Empty
                : string.IsNullOrEmpty(nativeError)
                    ? fallbackError + " (" + result + ")"
                    : nativeError;
            return new KeybindInjectOutcome(result, error, info.Scancode, info.KeydownEvents,
                info.KeyupEvents, info.TextEvents, info.ScheduledKeyups, info.IsCharacter != 0);
        }

        private void AfterChange()
        {
            RefreshActions();
            KeybindBackend.NotifyBindingsChanged();
        }

        private void CaptureLastError()
        {
            string? text = Utf8(_api.LastError());
            _lastError = string.IsNullOrEmpty(text) ? null : text;
        }

        private void RefreshActions()
        {
            if (!Available)
            {
                _actions = Array.Empty<KeybindAction>();
                return;
            }

            uint count = _api.ActionCount();
            var list = new List<KeybindAction>((int)Math.Min(count, 256));
            for (uint index = 0; index < count; ++index)
            {
                var info = new NativeKeybindAbi.NativeKeybindActionInfo
                {
                    StructSize = (uint)sizeof(NativeKeybindAbi.NativeKeybindActionInfo),
                };
                if (_api.ActionAt(index, &info) == 0)
                    break;
                list.Add(new KeybindAction(
                    id: FixedUtf8(info.Id, 64),
                    group: FixedUtf8(info.Group, 192),
                    label: FixedUtf8(info.Label, 96),
                    kind: MapKind(info.Kind),
                    source: FixedUtf8(info.Source, 32),
                    property: FixedUtf8(info.Property, 20),
                    defaultChord: FixedUtf8(info.DefaultChord, 48),
                    currentChord: FixedUtf8(info.CurrentChord, 48),
                    isOverride: info.IsOverride != 0,
                    divergent: info.Divergent != 0,
                    declarationCount: info.DeclarationCount));
            }
            _actions = list.ToArray();
        }

        private void Dispatch(Action action)
        {
            if (GameThreadDispatcher.Post(() =>
            {
                try
                {
                    action();
                }
                catch (Exception exception)
                {
                    ReportCallbackFailure(exception);
                }
            }))
            {
                return;
            }
            if (Interlocked.Exchange(ref _postFailureLogged, 1) == 0)
                ModLoader.Log(1, "ck2net: keybind: game-thread dispatch was unavailable for a native callback");
        }

        private static KeybindKind MapKind(uint value)
        {
            return value <= (uint)KeybindKind.Mod ? (KeybindKind)value : KeybindKind.Gui;
        }

        private static KeybindResult MapResult(uint value)
        {
            return value <= (uint)KeybindResult.Error ? (KeybindResult)value : KeybindResult.Error;
        }

        private static string FixedUtf8(byte* buffer, int length)
        {
            int count = 0;
            while (count < length && buffer[count] != 0)
                ++count;
            return count == 0 ? string.Empty : Encoding.UTF8.GetString(buffer, count);
        }

        private static byte[] Utf8Z(string text)
        {
            int count = Encoding.UTF8.GetByteCount(text);
            var bytes = new byte[count + 1];
            Encoding.UTF8.GetBytes(text, 0, text.Length, bytes, 0);
            bytes[count] = 0;
            return bytes;
        }

        private static string? Utf8(nint pointer)
        {
            return pointer == 0 ? null : Marshal.PtrToStringUTF8(pointer);
        }

        private static void ReportCallbackFailure(Exception exception)
        {
            if (Interlocked.Exchange(ref _callbackFailureLogged, 1) == 0)
            {
                ModLoader.Log(2, "ck2net: keybind: native callback handler threw: " +
                    exception.GetType().Name + ": " + exception.Message);
            }
        }

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        private static void OnToggleRequested(nint user)
        {
            try
            {
                if (GCHandle.FromIntPtr(user).Target is NativeKeybindBackend backend)
                    backend.Dispatch(KeybindBackend.NotifyToggleRequested);
            }
            catch (Exception exception)
            {
                ReportCallbackFailure(exception);
            }
        }

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        private static void OnCaptureCompleted(nint user, nint actionId, nint chord, uint result)
        {
            try
            {
                if (GCHandle.FromIntPtr(user).Target is NativeKeybindBackend backend)
                {
                    string actionText = Utf8(actionId) ?? string.Empty;
                    string chordText = Utf8(chord) ?? string.Empty;
                    KeybindCaptureResult mapped = result switch
                    {
                        0 => KeybindCaptureResult.Chosen,
                        1 => KeybindCaptureResult.Cancelled,
                        _ => KeybindCaptureResult.Invalid,
                    };
                    var capture = new KeybindCapture(actionText, chordText, mapped);
                    backend.Dispatch(() => KeybindBackend.NotifyCaptureCompleted(capture));
                }
            }
            catch (Exception exception)
            {
                ReportCallbackFailure(exception);
            }
        }

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        private static void OnActionTriggered(nint user, nint actionId)
        {
            try
            {
                if (GCHandle.FromIntPtr(user).Target is NativeKeybindBackend backend)
                {
                    string id = Utf8(actionId) ?? string.Empty;
                    backend.Dispatch(() => KeybindBackend.NotifyActionTriggered(id));
                }
            }
            catch (Exception exception)
            {
                ReportCallbackFailure(exception);
            }
        }

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        private static void OnBindingsChanged(nint user)
        {
            try
            {
                if (GCHandle.FromIntPtr(user).Target is NativeKeybindBackend backend)
                    backend.Dispatch(backend.AfterChange);
            }
            catch (Exception exception)
            {
                ReportCallbackFailure(exception);
            }
        }
    }
}
