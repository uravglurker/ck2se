using System;
using System.Threading;

namespace Ck2Net.Api
{
    /// <summary>Attachment point and event entry points for the internal web UI backend seam.</summary>
    internal static class UiBackend
    {
        private sealed class UnavailableBackend : IUiBackend
        {
            internal static readonly UnavailableBackend Instance = new();

            public UiAvailability Availability => UiAvailability.Unavailable;

            public string? LastError => "the web UI runtime is not available";

            public string Origin => string.Empty;

            public UiSize ClientArea => UiSize.Empty;

            public GamePhase Phase => GamePhase.Unknown;

            public bool DevToolsEnabled => false;

            public void RegisterView(UiApi api, UiView view) { }

            public void Show(UiApi api, UiView view) { }

            public void Hide(UiApi api, UiView view) { }

            public void Close(UiApi api, UiView view) { }

            public void Reload(UiApi api, UiView view) { }

            public void Navigate(UiApi api, UiView view, string source) { }

            public void SetRect(UiApi api, UiView view, UiRect rect) { }

            public void MoveTo(UiApi api, UiView view, int x, int y) { }

            public void Resize(UiApi api, UiView view, int width, int height) { }

            public void Focus(UiApi api, UiView view) { }

            public void ReleaseKeyboard(UiApi api, UiView view) { }

            public void Send(UiApi api, UiView view, string type, string json) { }

            public void SetAudioEnabled(UiApi api, UiView view, bool enabled) { }

            public void OpenDevTools(UiApi api, UiView view) { }

            public void SetAnchors(UiApi api, UiView view, UiHorizontalAnchor horizontal,
                UiVerticalAnchor vertical) { }

            public void AllowRemoteOrigin(UiApi api, string origin) { }

            public void SetAudio(UiApi api, bool muted, double volume) { }
        }

        private static IUiBackend _current = UnavailableBackend.Instance;
        private static UiAvailability _lastAvailability = UiAvailability.Unavailable;
        private static UiSize _lastClientArea = UiSize.Empty;

        internal static IUiBackend Current => Volatile.Read(ref _current);

        internal static void Attach(IUiBackend backend)
        {
            ArgumentNullException.ThrowIfNull(backend);
            Volatile.Write(ref _current, backend);
            _lastAvailability = backend.Availability;
            _lastClientArea = UiSize.Empty;
            UiApi[] apis = UiRuntime.Snapshot();
            foreach (UiApi api in apis)
                api.NotifyBackendAttached();
            if (!backend.ClientArea.IsEmpty)
                NotifyClientAreaChanged();
            if (backend.Availability == UiAvailability.Available)
            {
                foreach (UiApi api in apis)
                    api.AutoShowVisibleOnStart();
            }
        }

        internal static void Reset()
        {
            Volatile.Write(ref _current, UnavailableBackend.Instance);
            _lastAvailability = UiAvailability.Unavailable;
            _lastClientArea = UiSize.Empty;
            UiRuntime.Reset();
        }


        internal static void NotifyAvailabilityChanged()
        {
            IUiBackend backend = Current;
            UiAvailability now = backend.Availability;
            if (now == _lastAvailability)
                return;
            _lastAvailability = now;
            UiApi[] apis = UiRuntime.Snapshot();
            if (now == UiAvailability.Available)
            {
                foreach (UiApi api in apis)
                    api.AutoShowVisibleOnStart();
            }
            foreach (UiApi api in apis)
                api.RaiseAvailabilityChanged();
        }

        internal static void NotifyClientAreaChanged()
        {
            UiSize now = Current.ClientArea;
            if (now.Width == _lastClientArea.Width && now.Height == _lastClientArea.Height)
                return;
            _lastClientArea = now;
            foreach (UiApi api in UiRuntime.Snapshot())
                api.ApplyClientAreaChange(now);
        }

        internal static void NotifyViewShown(string modId, string viewId, long document = 0) =>
            Find(modId, viewId)?.NotifyShown(document);

        internal static void NotifyViewReady(string modId, string viewId, long document = 0) =>
            Find(modId, viewId)?.NotifyReady(document);

        internal static void NotifyViewMessage(string modId, string viewId, string type, string json,
            long document = 0) =>
            Find(modId, viewId)?.NotifyMessage(type, json, document);

        internal static void NotifyViewClosed(string modId, string viewId, UiCloseReason reason,
            long document = 0) =>
            Find(modId, viewId)?.NotifyClosed(reason, document);

        internal static void NotifyViewFailed(string modId, string viewId, string error,
            long document = 0) =>
            Find(modId, viewId)?.NotifyFailed(error, document);

        internal static void NotifyViewKeyboardChanged(string modId, string viewId, bool captured,
            long document = 0) =>
            Find(modId, viewId)?.NotifyKeyboardChanged(captured, document);

        internal static bool NotifyViewGeometryChanged(string modId, string viewId, UiRect rect,
            UiGeometrySource source, long document = 0) =>
            Find(modId, viewId)?.NotifyGeometryChanged(rect, source, document) ?? false;

        private static UiView? Find(string modId, string viewId)
        {
            if (modId is null || viewId is null)
                return null;
            return UiRuntime.Find(modId)?.FindView(viewId);
        }
    }
}
