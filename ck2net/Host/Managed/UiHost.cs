using System;
using Ck2Net.Api;

namespace Ck2Net.Host
{
    /// <summary>Attaches the CK2UI bridge (or a host-origin unavailable backend) during host startup.</summary>
    internal static class UiHost
    {
        internal static void Attach(string origin)
        {
            if (NativeUiBackend.TryCreate(origin, out NativeUiBackend? backend, out string error))
            {
                UiBackend.Attach(backend!);
                ModLoader.Log(0, $"ck2net: ui: CK2UI bridge attached ({origin})");
                return;
            }

            UiBackend.Attach(new HostUnavailableUiBackend(origin, error));
            ModLoader.Log(1, $"ck2net: ui: {error}; the web UI is unavailable");
        }

        internal static void AttachUnavailable(string error)
        {
            UiBackend.Attach(new HostUnavailableUiBackend(string.Empty, error));
            ModLoader.Log(1, $"ck2net: ui: {error}");
        }
    }

    /// <summary>Reports the host listener origin and one recorded error while the native plugin is absent.</summary>
    internal sealed class HostUnavailableUiBackend : IUiBackend
    {
        private readonly string _origin;
        private readonly string _error;

        internal HostUnavailableUiBackend(string origin, string error)
        {
            _origin = origin;
            _error = string.IsNullOrEmpty(error) ? "the web UI runtime is not available" : error;
        }

        public UiAvailability Availability => UiAvailability.Unavailable;

        public string? LastError => _error;

        public string Origin => _origin;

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
}
