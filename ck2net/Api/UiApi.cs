using System;
using System.Collections.Generic;

namespace Ck2Net.Api
{
    /// <summary>Per-mod surface for registering and observing in-engine web views.</summary>
    public sealed class UiApi
    {
        private readonly object _gate = new();
        private readonly object _logGate = new();
        private readonly List<UiView> _views = new();
        private readonly Dictionary<string, UiView> _viewsById = new(StringComparer.Ordinal);
        private readonly HashSet<string> _remoteOrigins = new(StringComparer.OrdinalIgnoreCase);
        private readonly HashSet<string> _logged = new(StringComparer.Ordinal);
        private Action? _availabilityChanged;
        private Action<UiSize>? _clientAreaChanged;

        internal UiApi(string modId)
        {
            ModId = modId ?? string.Empty;
            Audio = new UiAudio(this);
        }

        public string ModId { get; }

        /// <summary>The live listener origin, for example <c>http://127.0.0.1:1066</c>.</summary>
        public string Origin => UiBackend.Current.Origin ?? string.Empty;

        /// <summary>The mod's UI root URL: <c>Origin + "/ui/&lt;mod id&gt;/"</c>.</summary>
        public string BaseUrl => Origin + "/ui/" + ModId + "/";

        public UiAvailability Availability => UiBackend.Current.Availability;

        public string? LastError => UiBackend.Current.LastError;

        public GamePhase Phase => UiBackend.Current.Phase;

        public int BridgeVersion => 1;

        public IReadOnlyList<UiView> Views
        {
            get
            {
                lock (_gate)
                    return _views.ToArray();
            }
        }

        public UiAudio Audio { get; }

        /// <summary>Last known client area in game UI units; <see cref="UiSize.Empty"/> before attached.</summary>
        public UiSize ClientArea => UiBackend.Current.ClientArea;

        /// <summary>A layout snapshot bound to <see cref="ClientArea"/> at the moment this is read.</summary>
        public UiLayout Layout => UiLayout.For(ClientArea);

        public event Action? AvailabilityChanged
        {
            add
            {
                lock (_gate)
                    _availabilityChanged += value;
            }
            remove
            {
                lock (_gate)
                    _availabilityChanged -= value;
            }
        }

        public event Action<UiSize>? ClientAreaChanged
        {
            add
            {
                lock (_gate)
                    _clientAreaChanged += value;
            }
            remove
            {
                lock (_gate)
                    _clientAreaChanged -= value;
            }
        }

        /// <summary>Registers one view during <c>Configure</c>; the returned handle is valid for the process.</summary>
        public UiView View(string id, Action<UiView> configure)
        {
            ArgumentNullException.ThrowIfNull(id);
            ArgumentNullException.ThrowIfNull(configure);

            if (!IsConfiguring)
            {
                const string outside = "views can be registered only inside a mod's Configure";
                LogRefusal("configure-only:view", $"view '{id}' refused - {outside}");
                return UiView.Rejected(this, id, outside);
            }

            if (!UiRuntime.IsValidViewId(id, out string idProblem))
            {
                LogRefusal("invalid-id:" + id, $"view id '{id}' refused - {idProblem}");
                return UiView.Rejected(this, id, idProblem);
            }

            UiView? refused = null;
            lock (_gate)
            {
                if (_viewsById.ContainsKey(id))
                {
                    string error = $"view id '{id}' is already registered";
                    LogRefusalLocked("duplicate:" + id, $"view '{id}' refused - {error}");
                    refused = UiView.Rejected(this, id, error);
                }
                else if (_views.Count >= UiRuntime.MaxViewsPerMod)
                {
                    string error = $"the per-mod view limit ({UiRuntime.MaxViewsPerMod}) was reached";
                    LogRefusalLocked("limit-mod:" + id, $"view '{id}' refused - {error}");
                    refused = UiView.Rejected(this, id, error);
                }
            }
            if (refused is not null)
                return refused;

            if (!UiRuntime.TryReserveView())
            {
                string error = $"the session view limit ({UiRuntime.MaxViewsPerSession}) was reached";
                LogRefusal("limit-session:" + id, $"view '{id}' refused - {error}");
                return UiView.Rejected(this, id, error);
            }

            var view = new UiView(this, id, UiRuntime.NextCreateSeq());
            lock (_gate)
            {
                _views.Add(view);
                _viewsById[id] = view;
            }

            Exception? failure = null;
            view.BeginConfigure();
            try
            {
                configure(view);
            }
            catch (Exception exception)
            {
                failure = exception;
            }
            view.EndConfigure(failure);

            if (failure is not null)
            {
                Ck2NetRuntime.WriteWarning(
                    $"ck2net: mod '{ModId}': view '{id}' configure callback threw: " +
                    $"{failure.GetType().Name}: {failure.Message}");
                return view;
            }

            UiBackend.Current.RegisterView(this, view);
            if (view.VisibleOnStart && Availability == UiAvailability.Available)
                view.Show();
            return view;
        }

        /// <summary>Allows one exact https origin for subresources and frames below local view documents.</summary>
        public bool AllowRemoteOrigin(string origin)
        {
            if (!IsConfiguring)
            {
                LogRefusal("configure-only:origin",
                    $"remote origin '{origin}' requires a mod Configure");
                return false;
            }
            if (!UiRuntime.IsValidRemoteOrigin(origin))
            {
                LogRefusal("invalid-origin:" + origin,
                    $"remote origin '{origin}' is not an exact https origin");
                return false;
            }

            bool duplicate = false;
            bool limit = false;
            lock (_gate)
            {
                if (_remoteOrigins.Contains(origin))
                {
                    duplicate = true;
                }
                else if (_remoteOrigins.Count >= UiRuntime.MaxRemoteOriginsPerMod)
                {
                    limit = true;
                }
                else
                {
                    _remoteOrigins.Add(origin);
                }
            }
            if (duplicate)
                return true;
            if (limit)
            {
                LogRefusal("origin-limit:" + origin,
                    $"remote origin '{origin}' refused - the per-mod limit " +
                    $"({UiRuntime.MaxRemoteOriginsPerMod}) was reached");
                return false;
            }
            UiBackend.Current.AllowRemoteOrigin(this, origin);
            return true;
        }

        internal bool IsConfiguring
        {
            get
            {
                string current = Ck2NetRuntime.CurrentModId;
                return current.Length != 0 && string.Equals(current, ModId, StringComparison.Ordinal);
            }
        }

        internal UiView? FindView(string id)
        {
            lock (_gate)
                return _viewsById.TryGetValue(id, out UiView? view) ? view : null;
        }

        internal void AutoShowVisibleOnStart()
        {
            foreach (UiView view in Views)
            {
                if (view.VisibleOnStart && view.State == UiViewState.Registered)
                    view.Show();
            }
        }

        internal void NotifyBackendAttached()
        {
            string[] origins;
            UiView[] views;
            lock (_gate)
            {
                origins = new string[_remoteOrigins.Count];
                _remoteOrigins.CopyTo(origins);
                views = _views.ToArray();
            }
            IUiBackend backend = UiBackend.Current;
            foreach (string origin in origins)
                backend.AllowRemoteOrigin(this, origin);
            foreach (UiView view in views)
            {
                if (view.State == UiViewState.RegistrationFailed)
                    continue;
                backend.RegisterView(this, view);
                UiRect rect = view.CurrentRect;
                if (!rect.IsEmpty)
                    backend.SetRect(this, view, rect);
                if (view.HorizontalAnchor != UiHorizontalAnchor.None ||
                    view.VerticalAnchor != UiVerticalAnchor.None)
                    backend.SetAnchors(this, view, view.HorizontalAnchor, view.VerticalAnchor);
                if (!view.AudioEnabled)
                    backend.SetAudioEnabled(this, view, false);
            }
            backend.SetAudio(this, Audio.Muted, Audio.Volume);
        }

        internal void ApplyClientAreaChange(UiSize client)
        {
            foreach (UiView view in Views)
                view.ApplyClientArea(client);
            RaiseClientAreaChanged(client);
        }

        internal void RaiseAvailabilityChanged()
        {
            Action? handler;
            lock (_gate)
                handler = _availabilityChanged;
            if (handler is null)
                return;
            foreach (Delegate entry in handler.GetInvocationList())
            {
                try
                {
                    ((Action)entry)();
                }
                catch (Exception exception)
                {
                    LogCallbackFailure("AvailabilityChanged", exception);
                }
            }
        }

        private void RaiseClientAreaChanged(UiSize size)
        {
            Action<UiSize>? handler;
            lock (_gate)
                handler = _clientAreaChanged;
            if (handler is null)
                return;
            foreach (Delegate entry in handler.GetInvocationList())
            {
                try
                {
                    ((Action<UiSize>)entry)(size);
                }
                catch (Exception exception)
                {
                    LogCallbackFailure("ClientAreaChanged", exception);
                }
            }
        }

        internal void LogRefusal(string key, string detail)
        {
            bool first;
            lock (_logGate)
                first = _logged.Add(key);
            if (first)
                Ck2NetRuntime.WriteWarning($"ck2net: mod '{ModId}': {detail}");
        }

        internal void LogConfigClamp(string key, string detail)
        {
            bool first;
            lock (_logGate)
                first = _logged.Add("clamp:" + key);
            if (first)
                Ck2NetRuntime.WriteWarning($"ck2net: mod '{ModId}': {detail}");
        }

        private void LogRefusalLocked(string key, string detail) => LogRefusal(key, detail);

        private void LogCallbackFailure(string kind, Exception exception)
        {
            bool first;
            lock (_logGate)
                first = _logged.Add("callback:" + kind);
            if (first)
            {
                Ck2NetRuntime.WriteWarning(
                    $"ck2net: mod '{ModId}': UI {kind} callback threw: " +
                    $"{exception.GetType().Name}: {exception.Message}");
            }
        }
    }
}
