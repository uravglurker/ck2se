namespace Ck2Net.Api
{
    /// <summary>Who produced a backend-resolved geometry update: explicit/player geometry re-derives
    /// anchor margins, while automatic clamp and bounceoff results must not accumulate margins.</summary>
    internal enum UiGeometrySource
    {
        Player,
        Explicit,
        Bounceoff,
        Clamp,
    }

    /// <summary>The host/native seam behind the managed web UI model. The host sets this up later;
    /// the default backend is unavailable and accepts nothing. Commands are serialized per view by
    /// the managed model; the host raises notifications on the game thread.</summary>
    internal interface IUiBackend
    {
        UiAvailability Availability { get; }

        string? LastError { get; }

        string Origin { get; }

        UiSize ClientArea { get; }

        GamePhase Phase { get; }

        bool DevToolsEnabled { get; }

        void RegisterView(UiApi api, UiView view);

        void Show(UiApi api, UiView view);

        void Hide(UiApi api, UiView view);

        void Close(UiApi api, UiView view);

        void Reload(UiApi api, UiView view);

        void Navigate(UiApi api, UiView view, string source);

        void SetRect(UiApi api, UiView view, UiRect rect);

        void MoveTo(UiApi api, UiView view, int x, int y);

        void Resize(UiApi api, UiView view, int width, int height);

        void Focus(UiApi api, UiView view);

        void ReleaseKeyboard(UiApi api, UiView view);

        void Send(UiApi api, UiView view, string type, string json);

        void SetAudioEnabled(UiApi api, UiView view, bool enabled);

        void OpenDevTools(UiApi api, UiView view);

        void SetAnchors(UiApi api, UiView view, UiHorizontalAnchor horizontal, UiVerticalAnchor vertical);

        void AllowRemoteOrigin(UiApi api, string origin);

        void SetAudio(UiApi api, bool muted, double volume);
    }
}
