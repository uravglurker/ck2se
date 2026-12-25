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
    /// <summary>The managed IUiBackend over CK2UI.dll's flat C ABI.</summary>
    internal sealed unsafe class NativeUiBackend : IUiBackend
    {
        private sealed class ViewEntry
        {
            internal ViewEntry(UiApi api, UiView view)
            {
                Api = api;
                View = view;
            }

            internal readonly object Gate = new();
            internal UiApi Api { get; }
            internal UiView View { get; }
            internal nint Handle;
        }

        private readonly NativeUiAbi.NativeUiApi _api;
        private readonly string _origin;
        private readonly object _gate = new();
        private readonly object _logGate = new();
        private readonly HashSet<string> _logged = new(StringComparer.Ordinal);
        private readonly Dictionary<(string Mod, string View), ViewEntry> _entries = new();
        private readonly Dictionary<nint, ViewEntry> _handles = new();
        private GCHandle _callbacksHandle;
        private string? _initError;
        private volatile string? _callbackError;
        private int _availabilityValue;
        private int _clientWidth;
        private int _clientHeight;
        private static int _callbackFailureLogged;
        private static int _postFailureLogged;

        private NativeUiBackend(NativeUiAbi.NativeUiApi api, string origin)
        {
            _api = api;
            _origin = origin;
            _availabilityValue = (int)_api.Availability();
            NativeUiAbi.NativeUiSize size = _api.ClientArea();
            _clientWidth = size.Width;
            _clientHeight = size.Height;
        }

        public UiAvailability Availability =>
            MapAvailability((uint)Volatile.Read(ref _availabilityValue));

        public string? LastError
        {
            get
            {
                string? native = Utf8(_api.LastError());
                if (!string.IsNullOrEmpty(native))
                    return native;
                return _callbackError;
            }
        }

        public string Origin => _origin;

        public UiSize ClientArea =>
            new(Volatile.Read(ref _clientWidth), Volatile.Read(ref _clientHeight));

        public GamePhase Phase
        {
            get
            {
                uint phase = _api.Phase();
                return phase <= (uint)GamePhase.InGame ? (GamePhase)phase : GamePhase.Unknown;
            }
        }

        public bool DevToolsEnabled => _api.DevToolsEnabled() != 0;

        internal static bool TryCreate(string origin, out NativeUiBackend? backend, out string error)
        {
            backend = null;
            error = string.Empty;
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
                error = "CK2UI.dll could not be loaded: " +
                    exception.GetType().Name + ": " + exception.Message;
                return false;
            }

            if (!TryCreateFromLibrary(library, origin, out backend, out error))
            {
                NativeLibrary.Free(library);
                return false;
            }
            return true;
        }

        private static bool TryCreateFromLibrary(nint library, string origin,
            out NativeUiBackend? backend, out string error)
        {
            backend = null;
            error = string.Empty;
            if (!NativeLibrary.TryGetExport(library, "Ck2ui_AbiVersion", out nint versionPointer) ||
                versionPointer == 0)
            {
                error = "CK2UI.dll is missing export Ck2ui_AbiVersion";
                return false;
            }
            if (!NativeLibrary.TryGetExport(library, "Ck2ui_GetApi", out nint getApiPointer) ||
                getApiPointer == 0)
            {
                error = "CK2UI.dll is missing export Ck2ui_GetApi";
                return false;
            }

            var exportedVersion = (delegate* unmanaged[Cdecl]<uint>)versionPointer;
            uint version = exportedVersion();
            if (version != NativeUiAbi.AbiVersion)
            {
                error = $"CK2UI.dll speaks ABI {version}; this host needs ABI {NativeUiAbi.AbiVersion}";
                return false;
            }

            var getApi = (delegate* unmanaged[Cdecl]<nint>)getApiPointer;
            nint tablePointer = getApi();
            if (tablePointer == 0)
            {
                error = "CK2UI.dll returned no ABI table";
                return false;
            }
            NativeUiAbi.NativeUiApi* raw = (NativeUiAbi.NativeUiApi*)tablePointer;
            if (raw->AbiVersion != NativeUiAbi.AbiVersion)
            {
                error = $"CK2UI.dll table ABI {raw->AbiVersion} is not compatible with ABI {NativeUiAbi.AbiVersion}";
                return false;
            }
            if (raw->StructSize < NativeUiAbi.ApiSize)
            {
                error = $"CK2UI.dll table size {raw->StructSize} is smaller than ABI {NativeUiAbi.AbiVersion} ({NativeUiAbi.ApiSize} bytes)";
                return false;
            }
            NativeUiAbi.NativeUiApi table = *raw;
            if (!table.HasAllEntries())
            {
                error = "CK2UI.dll ABI table has null entries";
                return false;
            }

            var instance = new NativeUiBackend(table, origin);
            if (!instance.Initialize())
            {
                error = instance._initError ?? "CK2UI.dll refused the host setup";
                return false;
            }
            backend = instance;
            return true;
        }

        private static string? ResolvePluginPath(out string error)
        {
            error = string.Empty;
            string? configured = Environment.GetEnvironmentVariable("CK2NET_UI_PLUGIN");
            if (!string.IsNullOrWhiteSpace(configured))
            {
                string path = configured.Trim();
                if (Directory.Exists(path))
                    path = Path.Combine(path, "CK2UI.dll");
                if (File.Exists(path))
                    return Path.GetFullPath(path);
                error = "CK2UI.dll was not found at CK2NET_UI_PLUGIN";
                return null;
            }

            string assemblyDir = Path.GetDirectoryName(typeof(NativeUiBackend).Assembly.Location) ??
                string.Empty;
            if (assemblyDir.Length != 0)
            {
                string same = Path.Combine(assemblyDir, "CK2UI.dll");
                if (File.Exists(same))
                    return same;
                string? parent = Path.GetDirectoryName(assemblyDir);
                if (!string.IsNullOrEmpty(parent))
                {
                    string beside = Path.Combine(parent, "CK2UI.dll");
                    if (File.Exists(beside))
                        return beside;
                }
            }
            error = "CK2UI.dll was not found in the host plugin directory";
            return null;
        }

        private bool Initialize()
        {
            byte[] originBytes = Utf8Z(_origin);
            byte originAccepted;
            fixed (byte* originPointer = originBytes)
                originAccepted = _api.SetOrigin((nint)originPointer);
            if (originAccepted != 1)
            {
                _initError = "CK2UI.dll refused the host origin '" + _origin + "'";
                return false;
            }

            _callbacksHandle = GCHandle.Alloc(this, GCHandleType.Normal);
            var callbacks = new NativeUiAbi.NativeUiCallbacks
            {
                Version = NativeUiAbi.CallbacksVersion,
                StructSize = (uint)sizeof(NativeUiAbi.NativeUiCallbacks),
                User = GCHandle.ToIntPtr(_callbacksHandle),
                AvailabilityChanged = &OnAvailabilityChanged,
                ClientAreaChanged = &OnClientAreaChanged,
                ViewShown = &OnViewShown,
                ViewReady = &OnViewReady,
                ViewMessage = &OnViewMessage,
                ViewClosed = &OnViewClosed,
                ViewFailed = &OnViewFailed,
                ViewKeyboardChanged = &OnViewKeyboardChanged,
                ViewGeometryChanged = &OnViewGeometryChanged,
                ViewRequest = &OnViewRequest,
            };
            byte callbacksAccepted = _api.SetCallbacks((nint)(&callbacks));
            if (callbacksAccepted != 1)
            {
                _callbacksHandle.Free();
                _initError = "CK2UI.dll refused the host callbacks";
                return false;
            }
            return true;
        }

        public void RegisterView(UiApi api, UiView view)
        {
            ViewEntry? existing;
            lock (_gate)
                _entries.TryGetValue((api.ModId, view.Id), out existing);
            if (existing is not null)
            {
                if (ReferenceEquals(existing.Api, api) && ReferenceEquals(existing.View, view))
                {
                    EnsureCreated(existing);
                    return;
                }
                LogOnce("duplicate:" + Key(api, view), "ck2net: mod '" + api.ModId +
                    "': view '" + view.Id + "' duplicate registration ignored");
                return;
            }

            UiGeometryStore.RefreshUserDir();
            if (view.HorizontalAnchor == UiHorizontalAnchor.None &&
                view.VerticalAnchor == UiVerticalAnchor.None &&
                UiGeometryStore.TryLoad(api.ModId, view.Id, out UiRect saved))
                UiBackend.NotifyViewGeometryChanged(api.ModId, view.Id, saved,
                    UiGeometrySource.Explicit, 0);

            var entry = new ViewEntry(api, view);
            lock (_gate)
            {
                if (_entries.ContainsKey((api.ModId, view.Id)))
                {
                    LogOnce("duplicate:" + Key(api, view), "ck2net: mod '" + api.ModId +
                        "': view '" + view.Id + "' duplicate registration ignored");
                    return;
                }
                _entries[(api.ModId, view.Id)] = entry;
            }
            EnsureCreated(entry);
        }

        public void Show(UiApi api, UiView view)
        {
            ViewEntry? entry = Find(api, view);
            if (entry is null)
                return;
            nint handle = EnsureHandle(entry);
            if (handle != 0 && _api.ViewShow(handle) == 0)
                LogOnce("show:" + Key(api, view), Refusal(api, view, "Show"));
        }

        public void Hide(UiApi api, UiView view)
        {
            ViewEntry? entry = Find(api, view);
            if (entry is null)
                return;
            nint handle = EnsureHandle(entry);
            if (handle != 0 && _api.ViewHide(handle) == 0)
                LogOnce("hide:" + Key(api, view), Refusal(api, view, "Hide"));
        }

        public void Close(UiApi api, UiView view)
        {
            ViewEntry? entry = Find(api, view);
            if (entry is null)
                return;
            nint handle = EnsureHandle(entry);
            if (handle != 0 && _api.ViewClose(handle) == 0)
                LogOnce("close:" + Key(api, view), Refusal(api, view, "Close"));
        }

        public void Reload(UiApi api, UiView view)
        {
            ViewEntry? entry = Find(api, view);
            if (entry is null)
                return;
            nint handle = EnsureHandle(entry);
            if (handle != 0 && _api.ViewReload(handle) == 0)
                LogOnce("reload:" + Key(api, view), Refusal(api, view, "Reload"));
        }

        public void Navigate(UiApi api, UiView view, string source)
        {
            ViewEntry? entry = Find(api, view);
            if (entry is null)
                return;
            nint handle = EnsureHandle(entry);
            if (handle == 0)
                return;
            byte[] sourceBytes = Utf8Z(UiRuntime.LocalSource(api, source));
            byte accepted;
            fixed (byte* sourcePointer = sourceBytes)
                accepted = _api.ViewNavigate(handle, (nint)sourcePointer);
            if (accepted == 0)
                LogOnce("navigate:" + Key(api, view), Refusal(api, view, "Navigate"));
        }

        public void SetRect(UiApi api, UiView view, UiRect rect)
        {
            ViewEntry? entry = Find(api, view);
            if (entry is null)
                return;
            PersistGeometry(entry, rect);
            nint handle = EnsureHandle(entry);
            if (handle == 0)
                return;
            if (_api.ViewSetRect(handle, ToNative(rect)) == 0)
                LogOnce("setrect:" + Key(api, view), Refusal(api, view, "SetRect"));
        }

        public void MoveTo(UiApi api, UiView view, int x, int y)
        {
            ViewEntry? entry = Find(api, view);
            if (entry is null)
                return;
            PersistGeometry(entry, UiRect.Empty);
            nint handle = EnsureHandle(entry);
            if (handle != 0 && _api.ViewMoveTo(handle, x, y) == 0)
                LogOnce("moveto:" + Key(api, view), Refusal(api, view, "MoveTo"));
        }

        public void Resize(UiApi api, UiView view, int width, int height)
        {
            ViewEntry? entry = Find(api, view);
            if (entry is null)
                return;
            PersistGeometry(entry, UiRect.Empty);
            nint handle = EnsureHandle(entry);
            if (handle != 0 && _api.ViewResize(handle, width, height) == 0)
                LogOnce("resize:" + Key(api, view), Refusal(api, view, "Resize"));
        }

        public void Focus(UiApi api, UiView view)
        {
            ViewEntry? entry = Find(api, view);
            if (entry is null)
                return;
            nint handle = EnsureHandle(entry);
            if (handle != 0 && _api.ViewFocus(handle) == 0)
                LogOnce("focus:" + Key(api, view), Refusal(api, view, "Focus"));
        }

        public void ReleaseKeyboard(UiApi api, UiView view)
        {
            ViewEntry? entry = Find(api, view);
            if (entry is null)
                return;
            nint handle = EnsureHandle(entry);
            if (handle != 0 && _api.ViewReleaseKeyboard(handle) == 0)
                LogOnce("releasekeyboard:" + Key(api, view), Refusal(api, view, "ReleaseKeyboard"));
        }

        public void Send(UiApi api, UiView view, string type, string json)
        {
            ViewEntry? entry = Find(api, view);
            if (entry is null)
                return;
            nint handle = EnsureHandle(entry);
            if (handle == 0)
                return;
            byte[] typeBytes = Utf8Z(type);
            byte[] jsonBytes = Utf8Z(json ?? "null");
            byte accepted;
            fixed (byte* typePointer = typeBytes)
            fixed (byte* jsonPointer = jsonBytes)
                accepted = _api.ViewSend(handle, (nint)typePointer, (nint)jsonPointer);
            if (accepted == 0)
                LogOnce("send:" + Key(api, view), Refusal(api, view, "Send"));
        }

        public void SetAudioEnabled(UiApi api, UiView view, bool enabled)
        {
            ViewEntry? entry = Find(api, view);
            if (entry is null)
                return;
            nint handle = EnsureHandle(entry);
            if (handle != 0 && _api.ViewSetAudioEnabled(handle, (byte)(enabled ? 1 : 0)) == 0)
                LogOnce("audioenabled:" + Key(api, view),
                    Refusal(api, view, "SetAudioEnabled"));
        }

        public void OpenDevTools(UiApi api, UiView view)
        {
            ViewEntry? entry = Find(api, view);
            if (entry is null)
                return;
            nint handle = EnsureHandle(entry);
            if (handle != 0 && _api.ViewOpenDevTools(handle) == 0)
                LogOnce("devtools:" + Key(api, view), Refusal(api, view, "OpenDevTools"));
        }

        public void SetAnchors(UiApi api, UiView view, UiHorizontalAnchor horizontal,
            UiVerticalAnchor vertical)
        {
            ViewEntry? entry = Find(api, view);
            if (entry is null)
                return;
            nint handle = EnsureHandle(entry);
            if (handle != 0 && _api.ViewSetAnchors(handle, (uint)horizontal, (uint)vertical) == 0)
                LogOnce("setanchors:" + Key(api, view), Refusal(api, view, "SetAnchors"));
            if (horizontal == UiHorizontalAnchor.None && vertical == UiVerticalAnchor.None)
                PersistGeometry(entry, UiRect.Empty);
        }

        public void AllowRemoteOrigin(UiApi api, string origin)
        {
            byte[] modBytes = Utf8Z(api.ModId);
            byte[] originBytes = Utf8Z(origin);
            byte accepted;
            fixed (byte* modPointer = modBytes)
            fixed (byte* originPointer = originBytes)
                accepted = _api.AllowRemoteOrigin((nint)modPointer, (nint)originPointer);
            if (accepted == 0)
                LogOnce("origin:" + Key(api, origin), "ck2net: mod '" + api.ModId +
                    "': CK2UI refused remote origin '" + origin + "'");
        }

        public void SetAudio(UiApi api, bool muted, double volume)
        {
            byte[] modBytes = Utf8Z(api.ModId);
            byte accepted;
            fixed (byte* modPointer = modBytes)
                accepted = _api.SetAudio((nint)modPointer, (byte)(muted ? 1 : 0), volume);
            if (accepted == 0)
                LogOnce("audio:" + api.ModId, "ck2net: mod '" + api.ModId +
                    "': CK2UI refused the audio settings");
        }

        private ViewEntry? Find(UiApi api, UiView view)
        {
            lock (_gate)
                return _entries.TryGetValue((api.ModId, view.Id), out ViewEntry? entry) ? entry : null;
        }

        private nint EnsureHandle(ViewEntry entry)
        {
            lock (_gate)
            {
                if (entry.Handle != 0)
                    return entry.Handle;
            }
            if (Availability != UiAvailability.Available)
                return 0;
            return EnsureCreated(entry);
        }

        private nint EnsureCreated(ViewEntry entry)
        {
            lock (entry.Gate)
            {
                lock (_gate)
                {
                    if (entry.Handle != 0)
                        return entry.Handle;
                }

                byte[] modBytes = Utf8Z(entry.Api.ModId);
                byte[] viewBytes = Utf8Z(entry.View.Id);
                nint handle = 0;
                byte created;
                fixed (byte* modPointer = modBytes)
                fixed (byte* viewPointer = viewBytes)
                    created = _api.ViewCreate((nint)modPointer, (nint)viewPointer, &handle);
                if (created == 0 || handle == 0)
                {
                    if (Availability == UiAvailability.Available)
                        LogOnce("create:" + Key(entry.Api, entry.View),
                            "ck2net: mod '" + entry.Api.ModId + "': view '" +
                            entry.View.Id + "' - CK2UI refused view creation");
                    return 0;
                }

                if (!ConfigureHandle(handle, entry))
                {
                    _api.ViewDestroy(handle);
                    LogOnce("configure:" + Key(entry.Api, entry.View),
                        "ck2net: mod '" + entry.Api.ModId + "': view '" +
                        entry.View.Id + "' - CK2UI refused the view configuration");
                    return 0;
                }

                lock (_gate)
                {
                    entry.Handle = handle;
                    _handles[handle] = entry;
                }
                return handle;
            }
        }

        private bool ConfigureHandle(nint handle, ViewEntry entry)
        {
            UiView view = entry.View;
            UiApi api = entry.Api;
            UiRect rect = view.CurrentRect;
            byte hasRect = (byte)(view.HasExplicitGeometry && !rect.IsEmpty ? 1 : 0);
            if (rect.IsEmpty)
                rect = view.Rect;

            byte[] sourceBytes = Utf8Z(UiRuntime.LocalSource(api, view.Source));
            var config = new NativeUiAbi.NativeUiViewConfig
            {
                StructSize = (uint)sizeof(NativeUiAbi.NativeUiViewConfig),
                Rect = ToNative(rect),
                MinWidth = view.MinWidth,
                MinHeight = view.MinHeight,
                MaxWidth = view.MaxWidth,
                MaxHeight = view.MaxHeight,
                Opacity = view.Opacity,
                Z = view.Z,
                ZMode = (uint)view.ZMode,
                HorizontalAnchor = (uint)view.HorizontalAnchor,
                VerticalAnchor = (uint)view.VerticalAnchor,
                Resizable = (byte)(view.Resizable ? 1 : 0),
                Movable = (byte)(view.Movable ? 1 : 0),
                Draggable = (byte)(view.Draggable ? 1 : 0),
                Tossable = (byte)(view.Tossable ? 1 : 0),
                ClickThrough = (byte)(view.ClickThrough ? 1 : 0),
                Bounceoff = (byte)(view.Bounceoff ? 1 : 0),
                KeyboardCapture = (byte)(view.KeyboardCapture ? 1 : 0),
                Pinned = (byte)(view.Pinned ? 1 : 0),
                VisibleOnStart = (byte)(view.VisibleOnStart ? 1 : 0),
                AudioEnabled = (byte)(view.AudioEnabled ? 1 : 0),
                HasRect = hasRect,
            };
            byte accepted;
            fixed (byte* sourcePointer = sourceBytes)
            {
                config.Source = (nint)sourcePointer;
                accepted = _api.ViewConfigure(handle, &config);
            }
            return accepted == 1;
        }

        private void PersistGeometry(ViewEntry entry, UiRect fallback)
        {
            UiView view = entry.View;
            if (view.HorizontalAnchor != UiHorizontalAnchor.None ||
                view.VerticalAnchor != UiVerticalAnchor.None)
                return;
            if (view.IsApplyingClientArea)
                return;
            UiRect rect = view.CurrentRect;
            if (rect.IsEmpty)
                rect = fallback;
            if (!rect.IsEmpty)
                UiGeometryStore.Save(entry.Api.ModId, entry.View.Id, rect);
        }

        private void SyncViews()
        {
            ViewEntry[] entries;
            lock (_gate)
            {
                entries = new ViewEntry[_entries.Count];
                _entries.Values.CopyTo(entries, 0);
            }
            foreach (ViewEntry entry in entries)
                EnsureCreated(entry);
        }

        private void HandleAvailabilityChanged(uint raw, string? lastError)
        {
            Volatile.Write(ref _availabilityValue, (int)raw);
            _callbackError = lastError;
            if (MapAvailability(raw) == UiAvailability.Available)
                SyncViews();
            UiBackend.NotifyAvailabilityChanged();
        }

        private void HandleClientAreaChanged(NativeUiAbi.NativeUiSize area)
        {
            Volatile.Write(ref _clientWidth, area.Width);
            Volatile.Write(ref _clientHeight, area.Height);
            UiBackend.NotifyClientAreaChanged();
        }

        private void HandleViewShown(nint handle, ulong document)
        {
            ViewEntry? entry = FindHandle(handle);
            if (entry is not null)
                UiBackend.NotifyViewShown(entry.Api.ModId, entry.View.Id, (long)document);
        }

        private void HandleViewReady(nint handle, ulong document)
        {
            ViewEntry? entry = FindHandle(handle);
            if (entry is not null)
                UiBackend.NotifyViewReady(entry.Api.ModId, entry.View.Id, (long)document);
        }

        private void HandleViewMessage(nint handle, ulong document, string? type, string? json)
        {
            ViewEntry? entry = FindHandle(handle);
            if (entry is not null)
                UiBackend.NotifyViewMessage(entry.Api.ModId, entry.View.Id,
                    type ?? string.Empty, json ?? "null", (long)document);
        }

        private void HandleViewClosed(nint handle, ulong document, uint reason)
        {
            ViewEntry? entry = FindHandle(handle);
            if (entry is null)
                return;
            UiCloseReason mapped = reason <= (uint)UiCloseReason.Failed
                ? (UiCloseReason)reason
                : UiCloseReason.Failed;
            UiBackend.NotifyViewClosed(entry.Api.ModId, entry.View.Id, mapped, (long)document);
        }

        private void HandleViewFailed(nint handle, ulong document, string? error)
        {
            ViewEntry? entry = FindHandle(handle);
            if (entry is not null)
                UiBackend.NotifyViewFailed(entry.Api.ModId, entry.View.Id,
                    string.IsNullOrEmpty(error) ? "the web UI view failed" : error,
                    (long)document);
        }

        private void HandleViewKeyboardChanged(nint handle, ulong document, bool captured)
        {
            ViewEntry? entry = FindHandle(handle);
            if (entry is not null)
                UiBackend.NotifyViewKeyboardChanged(entry.Api.ModId, entry.View.Id, captured,
                    (long)document);
        }

        private void HandleViewRequest(nint handle, ulong document, uint request)
        {
            ViewEntry? entry = FindHandle(handle);
            if (entry is null)
                return;
            if (document != 0 && document != (ulong)entry.View.DocumentGeneration)
                return;
            if (request == 1)
                entry.View.Show();
            else if (request == 2)
                entry.View.Hide();
        }

        private void HandleViewGeometryChanged(nint handle, ulong document, NativeUiAbi.NativeUiRect rect,
            uint source)
        {
            if (source > (uint)UiGeometrySource.Clamp)
            {
                LogOnce("geometry-source:" + handle, "ck2net: ui: ignoring an unknown geometry source " +
                    source);
                return;
            }
            ViewEntry? entry = FindHandle(handle);
            if (entry is null)
                return;
            UiGeometrySource mapped = (UiGeometrySource)source;
            bool accepted = UiBackend.NotifyViewGeometryChanged(entry.Api.ModId, entry.View.Id,
                new UiRect(rect.X, rect.Y, rect.Width, rect.Height), mapped, (long)document);
            if (accepted && mapped != UiGeometrySource.Clamp)
                PersistGeometry(entry, UiRect.Empty);
        }

        private void Dispatch(Action action)
        {
            void Deliver()
            {
                try
                {
                    action();
                }
                catch (Exception exception)
                {
                    ReportCallbackFailure(exception);
                }
            }

            if (GameThreadDispatcher.Post(Deliver))
                return;
            if (Interlocked.Exchange(ref _postFailureLogged, 1) == 0)
                ModLoader.Log(1, "ck2net: ui: game-thread dispatch was unavailable for a native callback");
            Deliver();
        }

        private ViewEntry? FindHandle(nint handle)
        {
            lock (_gate)
                return _handles.TryGetValue(handle, out ViewEntry? entry) ? entry : null;
        }

        private string Key(UiApi api, UiView view) => api.ModId + "/" + view.Id;

        private string Key(UiApi api, string suffix) => api.ModId + "/" + suffix;

        private static string Refusal(UiApi api, UiView view, string operation) =>
            "ck2net: mod '" + api.ModId + "': view '" + view.Id + "': CK2UI refused " + operation;

        private void LogOnce(string key, string message)
        {
            lock (_logGate)
            {
                if (!_logged.Add(key))
                    return;
            }
            ModLoader.Log(1, message);
        }

        private static UiAvailability MapAvailability(uint value)
        {
            return value switch
            {
                0 => UiAvailability.Starting,
                1 => UiAvailability.Available,
                _ => UiAvailability.Unavailable,
            };
        }

        private static NativeUiAbi.NativeUiRect ToNative(UiRect rect) => new()
        {
            X = rect.X,
            Y = rect.Y,
            Width = rect.Width,
            Height = rect.Height,
        };

        private static byte[] Utf8Z(string? text)
        {
            string value = text ?? string.Empty;
            int count = Encoding.UTF8.GetByteCount(value);
            var bytes = new byte[count + 1];
            Encoding.UTF8.GetBytes(value, 0, value.Length, bytes, 0);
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
                ModLoader.Log(2, "ck2net: ui: native callback handler threw: " +
                    exception.GetType().Name + ": " + exception.Message);
            }
        }

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        private static void OnAvailabilityChanged(nint user, uint availability, nint lastError)
        {
            try
            {
                if (GCHandle.FromIntPtr(user).Target is NativeUiBackend backend)
                {
                    string? error = Utf8(lastError);
                    backend.Dispatch(() => backend.HandleAvailabilityChanged(availability, error));
                }
            }
            catch (Exception exception)
            {
                ReportCallbackFailure(exception);
            }
        }

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        private static void OnClientAreaChanged(nint user, NativeUiAbi.NativeUiSize area)
        {
            try
            {
                if (GCHandle.FromIntPtr(user).Target is NativeUiBackend backend)
                {
                    NativeUiAbi.NativeUiSize copy = area;
                    backend.Dispatch(() => backend.HandleClientAreaChanged(copy));
                }
            }
            catch (Exception exception)
            {
                ReportCallbackFailure(exception);
            }
        }

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        private static void OnViewShown(nint user, nint view, ulong document)
        {
            try
            {
                if (GCHandle.FromIntPtr(user).Target is NativeUiBackend backend)
                    backend.Dispatch(() => backend.HandleViewShown(view, document));
            }
            catch (Exception exception)
            {
                ReportCallbackFailure(exception);
            }
        }

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        private static void OnViewReady(nint user, nint view, ulong document)
        {
            try
            {
                if (GCHandle.FromIntPtr(user).Target is NativeUiBackend backend)
                    backend.Dispatch(() => backend.HandleViewReady(view, document));
            }
            catch (Exception exception)
            {
                ReportCallbackFailure(exception);
            }
        }

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        private static void OnViewMessage(nint user, nint view, ulong document, nint type, nint json)
        {
            try
            {
                if (GCHandle.FromIntPtr(user).Target is NativeUiBackend backend)
                {
                    string? messageType = Utf8(type);
                    string? messageJson = Utf8(json);
                    backend.Dispatch(() => backend.HandleViewMessage(view, document, messageType,
                        messageJson));
                }
            }
            catch (Exception exception)
            {
                ReportCallbackFailure(exception);
            }
        }

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        private static void OnViewClosed(nint user, nint view, ulong document, uint reason)
        {
            try
            {
                if (GCHandle.FromIntPtr(user).Target is NativeUiBackend backend)
                    backend.Dispatch(() => backend.HandleViewClosed(view, document, reason));
            }
            catch (Exception exception)
            {
                ReportCallbackFailure(exception);
            }
        }

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        private static void OnViewFailed(nint user, nint view, ulong document, nint error)
        {
            try
            {
                if (GCHandle.FromIntPtr(user).Target is NativeUiBackend backend)
                {
                    string? message = Utf8(error);
                    backend.Dispatch(() => backend.HandleViewFailed(view, document, message));
                }
            }
            catch (Exception exception)
            {
                ReportCallbackFailure(exception);
            }
        }

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        private static void OnViewKeyboardChanged(nint user, nint view, ulong document, byte captured)
        {
            try
            {
                if (GCHandle.FromIntPtr(user).Target is NativeUiBackend backend)
                    backend.Dispatch(() => backend.HandleViewKeyboardChanged(view, document,
                        captured != 0));
            }
            catch (Exception exception)
            {
                ReportCallbackFailure(exception);
            }
        }

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        private static void OnViewRequest(nint user, nint view, ulong document, uint request)
        {
            try
            {
                if (GCHandle.FromIntPtr(user).Target is NativeUiBackend backend)
                    backend.Dispatch(() => backend.HandleViewRequest(view, document, request));
            }
            catch (Exception exception)
            {
                ReportCallbackFailure(exception);
            }
        }

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        private static void OnViewGeometryChanged(nint user, nint view, ulong document,
            NativeUiAbi.NativeUiRect rect, uint source)
        {
            try
            {
                if (GCHandle.FromIntPtr(user).Target is NativeUiBackend backend)
                {
                    NativeUiAbi.NativeUiRect copy = rect;
                    backend.Dispatch(() => backend.HandleViewGeometryChanged(view, document, copy,
                        source));
                }
            }
            catch (Exception exception)
            {
                ReportCallbackFailure(exception);
            }
        }
    }
}
