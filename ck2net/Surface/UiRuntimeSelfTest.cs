using System;
using System.Collections.Generic;
using System.Linq;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;
using System.Threading.Tasks;
using Ck2Net.Api;

namespace Ck2Net.Surface;

/// <summary>The managed web UI model: registration, state machine, geometry anchors, audio and events over a fake backend.</summary>
internal static unsafe class UiRuntimeSelfTest
{
    private static int _failures;
    private static readonly List<string> LogLines = new();

    private sealed class FakeBackend : IUiBackend
    {
        public UiAvailability Availability { get; set; } = UiAvailability.Available;
        public string? LastError { get; set; }
        public string Origin { get; set; } = "http://127.0.0.1:1066";
        public UiSize ClientArea { get; set; } = new UiSize(1920, 1080);
        public GamePhase Phase { get; set; } = GamePhase.InGame;
        public bool DevToolsEnabled { get; set; }
        public ManualResetEventSlim? ShowEntered { get; set; }
        public ManualResetEventSlim? BlockShow { get; set; }

        public readonly List<string> Calls = new();
        public readonly List<(string ModId, string ViewId, string Type, string Json)> Sent = new();
        public readonly List<(string ModId, bool Muted, double Volume)> AudioEvents = new();
        public readonly List<(string ModId, string Origin)> OriginEvents = new();
        public readonly List<(string ModId, string ViewId, UiRect Rect)> RectEvents = new();

        public void RegisterView(UiApi api, UiView view) => Calls.Add($"register:{api.ModId}:{view.Id}");

        public void Show(UiApi api, UiView view)
        {
            Calls.Add($"show:{api.ModId}:{view.Id}");
            if (BlockShow is not null)
            {
                ShowEntered?.Set();
                BlockShow.Wait(5000);
            }
        }

        public void Hide(UiApi api, UiView view) => Calls.Add($"hide:{api.ModId}:{view.Id}");

        public void Close(UiApi api, UiView view) => Calls.Add($"close:{api.ModId}:{view.Id}");

        public void Reload(UiApi api, UiView view) => Calls.Add($"reload:{api.ModId}:{view.Id}");

        public void Navigate(UiApi api, UiView view, string source) =>
            Calls.Add($"navigate:{api.ModId}:{view.Id}:{source}");

        public void SetRect(UiApi api, UiView view, UiRect rect)
        {
            Calls.Add($"setrect:{api.ModId}:{view.Id}:{Format(rect)}");
            RectEvents.Add((api.ModId, view.Id, rect));
        }

        public void MoveTo(UiApi api, UiView view, int x, int y) =>
            Calls.Add($"moveto:{api.ModId}:{view.Id}:{x},{y}");

        public void Resize(UiApi api, UiView view, int width, int height) =>
            Calls.Add($"resize:{api.ModId}:{view.Id}:{width},{height}");

        public void Focus(UiApi api, UiView view) => Calls.Add($"focus:{api.ModId}:{view.Id}");

        public void ReleaseKeyboard(UiApi api, UiView view) =>
            Calls.Add($"releasekeyboard:{api.ModId}:{view.Id}");

        public void Send(UiApi api, UiView view, string type, string json)
        {
            Calls.Add($"send:{api.ModId}:{view.Id}:{type}");
            Sent.Add((api.ModId, view.Id, type, json));
        }

        public void SetAudioEnabled(UiApi api, UiView view, bool enabled) =>
            Calls.Add($"audioenabled:{api.ModId}:{view.Id}:{(enabled ? "true" : "false")}");

        public void OpenDevTools(UiApi api, UiView view) => Calls.Add($"devtools:{api.ModId}:{view.Id}");

        public void SetAnchors(UiApi api, UiView view, UiHorizontalAnchor horizontal, UiVerticalAnchor vertical) =>
            Calls.Add($"setanchors:{api.ModId}:{view.Id}:{horizontal},{vertical}");

        public void AllowRemoteOrigin(UiApi api, string origin)
        {
            Calls.Add($"origin:{api.ModId}:{origin}");
            OriginEvents.Add((api.ModId, origin));
        }

        public void SetAudio(UiApi api, bool muted, double volume)
        {
            Calls.Add($"audio:{api.ModId}:{muted}:{volume}");
            AudioEvents.Add((api.ModId, muted, volume));
        }
    }

    private sealed class ThrowingPayload
    {
        public string Bad => throw new InvalidOperationException("serializer exploded");
    }

    internal static int Run()
    {
        Console.WriteLine("\n[ui: runtime model]");
        _failures = 0;

        Ck2NetRuntime.Table previous = default;
        bool hadPrevious = false;
        try
        {
            previous = Ck2NetRuntime.Host;
            hadPrevious = true;
        }
        catch (InvalidOperationException)
        {
        }

        try
        {
            var table = new Ck2NetRuntime.Table
            {
                Version = Ck2NetRuntime.Version,
                Log = (delegate* unmanaged[Cdecl]<int, byte*, int, void>)&StandInLog,
            };
            Ck2NetRuntime.FillUnsetTableWords(ref table);
            int bound = Ck2NetRuntime.Rebind((nint)(&table));
            Check(bound == Ck2NetRuntime.BindOk, $"the log stand-in table binds (result {bound})");
            if (bound != Ck2NetRuntime.BindOk)
                return _failures;

            CheckNoBackend();
            CheckClientAreaAndAvailabilityEvents();
            CheckDefaultsAndConfigClamping();
            CheckConfigureLockCallbacksAndIds();
            CheckConfigureOnlyAndLimits();
            CheckRemoteOrigins();
            CheckStateMachineAndEvents();
            CheckVisibleOnStartAndUnavailable();
            CheckGeometryAndBounds();
            CheckAudioAndRuntimeMisc();
            CheckAnchorsRelayout();
            CheckAnchorUpdatesAndStates();
            CheckGeometrySeedAndBackendSources();
            CheckCloseShowGenerationRace();
            CheckConfigureTimeRuntimeRefusal();
            CheckLateAttachAndExtras();
            CheckPublicSurfaceShape();
        }
        finally
        {
            UiBackend.Reset();
            if (hadPrevious)
            {
                Ck2NetRuntime.Table restored = previous;
                Ck2NetRuntime.Rebind((nint)(&restored));
            }
        }

        Console.WriteLine(_failures == 0
            ? "ui runtime self-test: ok"
            : "ui runtime self-test: " + _failures + " failure(s)");
        return _failures;
    }

    private static void CheckNoBackend()
    {
        UiBackend.Reset();
        LogLines.Clear();
        UiApi api = CreateApi("nobackend");
        Check(api.ModId == "nobackend", "UiApi.ModId is the owning mod id");
        Check(api.Origin == string.Empty && api.BaseUrl == "/ui/nobackend/",
            "without a backend the origin is empty and BaseUrl follows the contract");
        Check(api.Availability == UiAvailability.Unavailable && !string.IsNullOrEmpty(api.LastError),
            "without a backend Availability is Unavailable with LastError");
        Check(api.ClientArea.IsEmpty && api.Phase == GamePhase.Unknown,
            "without a backend ClientArea is Empty and Phase is Unknown");
        Check(api.BridgeVersion == 1 && api.Layout.Fill().IsEmpty,
            "BridgeVersion is 1 and Layout helpers answer Empty on an empty client area");

        UiView view = null!;
        InConfigure("nobackend", a => view = a.View("panel", v => { }));
        Check(view.State == UiViewState.Registered, "registration succeeds while the runtime is unavailable");
        Check(!view.Show() && view.State == UiViewState.Registered && !view.Visible,
            "Show is refused while unavailable and leaves the view Registered");
        Check(LogContains("view 'panel': Show refused - the web UI runtime is not available"),
            "Show refusal writes one line naming the view");
        Check(!view.Send("hello") && view.State == UiViewState.Registered,
            "Send is refused with no live document");
        Check(view.Close() && view.State == UiViewState.Registered,
            "Close from Registered is a no-op returning true");
    }

    private static void CheckClientAreaAndAvailabilityEvents()
    {
        FakeBackend fake = NewBackend(new UiSize(1920, 1080), UiAvailability.Starting);
        UiApi api = null!;
        UiView view = null!;
        InConfigure("events", a =>
        {
            api = a;
            view = a.View("panel", v => v.Rect = new UiRect(10, 10, 300, 200));
        });
        Check(api.Availability == UiAvailability.Starting && api.Phase == GamePhase.InGame,
            "Availability and Phase read the backend state");
        Check(api.ModId == "events" && api.BaseUrl == "http://127.0.0.1:1066/ui/events/",
            "BaseUrl is Origin + /ui/<mod id>/");
        UiLayout oldLayout = api.Layout;
        Check(oldLayout.ClientArea.Width == 1920 && oldLayout.TopBar(44, 8) == new UiRect(8, 8, 1904, 44),
            "UiLayout.For from the API builds the documented 1920x1080 top bar");

        int availabilityEvents = 0;
        api.AvailabilityChanged += () => availabilityEvents++;
        fake.Availability = UiAvailability.Available;
        UiBackend.NotifyAvailabilityChanged();
        Check(availabilityEvents == 1 && api.Availability == UiAvailability.Available,
            "AvailabilityChanged fires once when the backend changes state");
        UiBackend.NotifyAvailabilityChanged();
        Check(availabilityEvents == 1, "AvailabilityChanged does not refire for an unchanged state");

        var areas = new List<UiSize>();
        var rectsAtEvent = new List<UiRect>();
        api.ClientAreaChanged += size =>
        {
            areas.Add(size);
            rectsAtEvent.Add(view.CurrentRect);
        };
        fake.ClientArea = new UiSize(1280, 720);
        UiBackend.NotifyClientAreaChanged();
        Check(areas.Count == 1 && areas[0].Width == 1280 && areas[0].Height == 720,
            "ClientAreaChanged fires with the new size");
        Check(oldLayout.TopBar(44, 8).Width == 1904 && api.Layout.TopBar(44, 8) == new UiRect(8, 8, 1264, 44),
            "a cached Layout keeps its size while a fresh UiApi.Layout reads the new client area");
        Check(view.CurrentRect == new UiRect(10, 10, 300, 200) && rectsAtEvent[0] == view.CurrentRect,
            "an unanchored view keeps its rect on a client-area change");
        UiBackend.NotifyClientAreaChanged();
        Check(areas.Count == 1, "an unchanged client area does not fire ClientAreaChanged");

        int badHandler = 0;
        api.ClientAreaChanged += _ => throw new InvalidOperationException("handler failure");
        api.ClientAreaChanged += _ => badHandler++;
        fake.ClientArea = new UiSize(800, 600);
        UiBackend.NotifyClientAreaChanged();
        Check(badHandler == 1 && LogContains("ClientAreaChanged callback threw"),
            "a throwing event handler is caught, logged once and does not stop other handlers");
    }

    private static void CheckDefaultsAndConfigClamping()
    {
        FakeBackend fake = NewBackend(new UiSize(1920, 1080));
        UiApi api = null!;
        UiView view = null!;
        InConfigure("defaults", a =>
        {
            api = a;
            view = a.View("panel", v => { });
        });
        Check(view.Id == "panel" && view.Source == "index.html", "defaults: Id and Source");
        Check(view.Rect == new UiRect(800, 420, 320, 240) &&
              view.CurrentRect == new UiRect(800, 420, 320, 240),
            "defaults: the implicit rect is 320x240 centered in the client area");
        Check(view.MinWidth == 32 && view.MinHeight == 32 && view.MaxWidth == 4096 && view.MaxHeight == 4096,
            "defaults: min 32 and max 4096 on both sides");
        Check(!view.Resizable && !view.Movable && !view.Draggable && !view.Tossable,
            "defaults: Resizable, Movable, Draggable and Tossable are false");
        Check(view.Opacity == 1.0 && !view.ClickThrough && view.ZMode == UiZMode.Auto && view.Z == 0,
            "defaults: Opacity 1, visible input mode, Auto band, Z 0");
        Check(!view.Bounceoff && view.KeyboardCapture && !view.Pinned && !view.VisibleOnStart &&
              view.AudioEnabled,
            "defaults: no bounceoff, keyboard capture on, not pinned, not visible on start, audio on");
        Check(view.HorizontalAnchor == UiHorizontalAnchor.None &&
              view.VerticalAnchor == UiVerticalAnchor.None,
            "defaults: anchors None");
        Check(view.State == UiViewState.Registered && !view.Visible && !view.IsReady &&
              view.LastError is null,
            "defaults: Registered, not visible, not ready, no error");
        Check(fake.Calls.Contains("register:defaults:panel") && LogLines.Count == 0,
            "a valid registration notifies the backend once and logs nothing");

        UiView clamped = null!;
        InConfigure("defaults", a =>
        {
            clamped = a.View("clamped", v =>
            {
                v.MinWidth = 0;
                v.MaxWidth = 99999;
                v.MinHeight = 1;
                v.MaxHeight = 99999;
                v.Opacity = 2.0;
                v.ZMode = (UiZMode)99;
                v.HorizontalAnchor = (UiHorizontalAnchor)99;
                v.VerticalAnchor = (UiVerticalAnchor)99;
                v.Source = "../escape.html";
            });
        });
        Check(clamped.MinWidth == 32 && clamped.MaxWidth == 4096 &&
              clamped.MinHeight == 32 && clamped.MaxHeight == 4096,
            "out-of-range min/max sides clamp to 32..4096");
        Check(clamped.Opacity == 1.0 && clamped.ZMode == UiZMode.Auto &&
              clamped.HorizontalAnchor == UiHorizontalAnchor.None &&
              clamped.VerticalAnchor == UiVerticalAnchor.None,
            "out-of-range Opacity, ZMode and anchors clamp to their contract defaults");
        Check(clamped.Source == "index.html", "an invalid Source assignment is refused and keeps the old source");
        Check(LogContains("MinWidth value 0 clamped to 32") &&
              LogContains("Opacity value 2 clamped to 1") &&
              LogContains("ZMode value 99 clamped to Auto") &&
              LogContains("source '../escape.html' refused"),
            "clamps and source refusals each write a log line");

        UiView configured = null!;
        InConfigure("defaults", a =>
        {
            configured = a.View("configured", v =>
            {
                v.Source = "panel/index.html";
                v.MinWidth = 100;
                v.MinHeight = 120;
                v.MaxWidth = 500;
                v.MaxHeight = 400;
                v.Resizable = true;
                v.Draggable = true;
                v.Opacity = 0.75;
                v.ClickThrough = true;
                v.ZMode = UiZMode.HardcodedTop;
                v.Z = 100;
                v.Bounceoff = true;
                v.KeyboardCapture = false;
                v.Pinned = true;
                v.AudioEnabled = false;
                v.HorizontalAnchor = UiHorizontalAnchor.Right;
                v.VerticalAnchor = UiVerticalAnchor.Bottom;
                v.Rect = new UiRect(1800, 1000, 300, 200);
                v.Ready = _ => { };
                v.Message = (_, _) => { };
                v.Closed = (_, _) => { };
                v.KeyboardChanged = (_, _) => { };
            });
        });
        Check(configured.Source == "panel/index.html" && configured.MinWidth == 100 &&
              configured.MaxWidth == 500 && configured.MinHeight == 120 && configured.MaxHeight == 400,
            "valid configuration values are stored");
        Check(configured.Resizable && configured.Movable && configured.Draggable &&
              configured.Opacity == 0.75 && configured.ClickThrough &&
              configured.ZMode == UiZMode.HardcodedTop && configured.Z == 100 &&
              configured.Bounceoff && !configured.KeyboardCapture && configured.Pinned &&
              !configured.AudioEnabled &&
              configured.HorizontalAnchor == UiHorizontalAnchor.Right &&
              configured.VerticalAnchor == UiVerticalAnchor.Bottom,
            "valid booleans, enums and anchors are stored; Draggable implies Movable");
        Check(configured.Rect == new UiRect(1800, 1000, 300, 200) &&
              configured.CurrentRect == new UiRect(1620, 880, 300, 200),
            "Rect keeps the configured value while CurrentRect clamps it to the client area");
        Check(configured.Ready is not null && configured.Message is not null &&
              configured.Closed is not null && configured.KeyboardChanged is not null,
            "configure callback event bindings read back");

        UiView toss = null!;
        InConfigure("defaults", a =>
        {
            toss = a.View("toss", v =>
            {
                v.Tossable = true;
                v.MinWidth = 0;
                v.MaxWidth = 99999;
                v.Opacity = -1.0;
                v.ZMode = (UiZMode)99;
            });
        });
        Check(toss.Tossable && toss.Draggable && toss.Movable,
            "Tossable implies Draggable and Movable");
        Check(toss.MinWidth == 32 && toss.MaxWidth == 4096 && toss.Opacity == 0.0 &&
              toss.ZMode == UiZMode.Auto,
            "second view clamps its own out-of-range values");
        Check(LogContains("Tossable") == false, "no spurious log for valid Tossable implication");

        UiView emptyRect = null!;
        InConfigure("defaults", a =>
        {
            emptyRect = a.View("emptyrect", v =>
            {
                v.Rect = new UiRect(5, 5, 100, 50);
                v.Rect = UiRect.Empty;
            });
        });
        Check(emptyRect.Rect == new UiRect(5, 5, 100, 50),
            "an ignored empty Rect assignment keeps the previously configured rect");

        UiView sourceUrl = null!;
        InConfigure("defaults", a =>
        {
            sourceUrl = a.View("sourceurl", v =>
            {
                v.Source = "http://127.0.0.1:1066/ui/defaults/panel/index.html";
            });
        });
        Check(sourceUrl.Source == "http://127.0.0.1:1066/ui/defaults/panel/index.html",
            "Source accepts an absolute URL equal to BaseUrl + path");

        UiView bounds = null!;
        InConfigure("defaults", a =>
        {
            bounds = a.View("bounds", v =>
            {
                v.MinWidth = 500;
                v.MaxWidth = 400;
                v.MinHeight = 200;
                v.MaxHeight = 100;
                v.Rect = new UiRect(0, 0, 10, 10);
            });
        });
        Check(bounds.MinWidth == 500 && bounds.MaxWidth == 500 &&
              bounds.MinHeight == 200 && bounds.MaxHeight == 200,
            "min/max conflicts resolve to a valid range");
        Check(bounds.Rect.Width == 500 && bounds.Rect.Height == 200,
            "finalize clamps the configured rect size into the configured bounds");
    }

    private static void CheckConfigureLockCallbacksAndIds()
    {
        FakeBackend fake = NewBackend(new UiSize(1920, 1080));
        UiApi api = null!;
        UiView view = null!;
        InConfigure("locked", a =>
        {
            api = a;
            view = a.View("panel", v => { });
        });
        ExpectThrows<InvalidOperationException>(() => view.Source = "other.html", "Source setter after Configure");
        ExpectThrows<InvalidOperationException>(() => view.Rect = UiRect.Empty, "Rect setter after Configure");
        ExpectThrows<InvalidOperationException>(() => view.MinWidth = 100, "MinWidth setter after Configure");
        ExpectThrows<InvalidOperationException>(() => view.Opacity = 0.5, "Opacity setter after Configure");
        ExpectThrows<InvalidOperationException>(() => view.ZMode = UiZMode.HardcodedTop, "ZMode setter after Configure");
        ExpectThrows<InvalidOperationException>(() => view.Ready = _ => { }, "Ready setter after Configure");
        ExpectThrows<InvalidOperationException>(() => view.Closed = (_, _) => { }, "Closed setter after Configure");
        Check(view.SetAnchors(UiHorizontalAnchor.Left, UiVerticalAnchor.Top),
            "runtime SetAnchors works after Configure");

        UiView bad = null!;
        UiView good = null!;
        InConfigure("locked", a =>
        {
            bad = a.View("bad", v =>
            {
                v.Source = "broken.html";
                throw new InvalidOperationException("boom");
            });
            good = a.View("good", v => v.Source = "good.html");
        });
        Check(bad.State == UiViewState.RegistrationFailed && bad.LastError is not null &&
              bad.LastError.Contains("boom", StringComparison.Ordinal) && !bad.Visible,
            "a configure callback exception leaves the view RegistrationFailed with LastError");
        Check(good.State == UiViewState.Registered && good.Source == "good.html",
            "Configure continues after a view callback exception");
        Check(LogContains("view 'bad' configure callback threw") && LogContains("boom"),
            "a configure callback exception writes one log line");
        Check(api.Views.Count == 3, "the failed view remains in Views alongside accepted registrations");
        ExpectThrows<InvalidOperationException>(() => bad.Source = "x.html",
            "setter on a failed configure view throws");
        Check(!bad.Show() && !bad.Hide() && !bad.Reload() && !bad.Navigate("index.html") &&
              !bad.Close() && !bad.Send("x") && !bad.SetAnchors(UiHorizontalAnchor.None, UiVerticalAnchor.None),
            "all refused runtime calls on a RegistrationFailed view return false");
        Check(LogContains("RegistrationFailed"), "failed-view refusals name the failed state");

        int viewsBefore = api.Views.Count;
        bool duplicateCallbackRan = false;
        UiView duplicate = null!;
        InConfigure("locked", a =>
        {
            duplicate = a.View("panel", _ => duplicateCallbackRan = true);
        });
        Check(duplicate.State == UiViewState.RegistrationFailed && !duplicateCallbackRan,
            "a duplicate id is refused without running its configure callback");
        Check(duplicate.LastError is not null &&
              duplicate.LastError.Contains("already registered", StringComparison.Ordinal) &&
              api.Views.Count == viewsBefore,
            "the first view wins and the duplicate is not added to Views");
        Check(LogContains("view 'panel' refused - view id 'panel' is already registered"),
            "a duplicate id logs one refusal line");

        string[] invalidIds = { "", "Panel", "a/b", "a b", new string('a', 49) };
        foreach (string invalid in invalidIds)
        {
            bool ran = false;
            UiView refused = null!;
            InConfigure("locked", a =>
            {
                refused = a.View(invalid, _ => ran = true);
            });
            Check(refused.State == UiViewState.RegistrationFailed && !ran &&
                  refused.LastError is not null,
                $"invalid view id '{Shorten(invalid)}' is refused without running the callback");
        }
        UiView longest = null!;
        InConfigure("locked", a => longest = a.View(new string('a', 48), v => { }));
        Check(longest.State == UiViewState.Registered,
            "a 48-character lower-case id is accepted");
        Check(fake.Calls.Contains("register:locked:panel") &&
              fake.Calls.Count(c => c == "register:locked:bad") == 0,
            "only accepted views are registered with the backend");
    }

    private static void CheckConfigureOnlyAndLimits()
    {
        NewBackend(new UiSize(1920, 1080));
        UiApi api = null!;
        InConfigure("scoped", a =>
        {
            api = a;
            a.View("panel", v => { });
        });
        UiView outside = api.View("outside", v => { });
        Check(outside.State == UiViewState.RegistrationFailed && outside.LastError is not null &&
              outside.LastError.Contains("Configure", StringComparison.Ordinal),
            "UiApi.View outside Configure returns a RegistrationFailed handle");
        Check(LogContains("view 'outside' refused - views can be registered only inside a mod's Configure"),
            "UiApi.View outside Configure logs one refusal line");
        Check(!api.AllowRemoteOrigin("https://cdn.example.com") &&
              LogContains("remote origin 'https://cdn.example.com' requires a mod Configure"),
            "AllowRemoteOrigin outside Configure returns false and logs");

        UiView cross = null!;
        InConfigure("other", _ =>
        {
            cross = api.View("cross", v => { });
        });
        Check(cross.State == UiViewState.RegistrationFailed,
            "one mod's captured UiApi cannot register while another mod's Configure runs");

        NewBackend(new UiSize(1920, 1080));
        UiApi many = null!;
        UiView sixteenth = null!;
        UiView seventeenth = null!;
        bool seventeenthRan = false;
        InConfigure("many", a =>
        {
            many = a;
            for (int index = 0; index < 16; ++index)
            {
                UiView registered = a.View("v" + index, v => { });
                if (index == 15)
                    sixteenth = registered;
            }
            seventeenth = a.View("v16", _ => seventeenthRan = true);
        });
        Check(sixteenth.State == UiViewState.Registered && many.Views.Count == 16,
            "a mod may register 16 views");
        Check(seventeenth.State == UiViewState.RegistrationFailed && !seventeenthRan &&
              LogContains("per-mod view limit (16) was reached"),
            "the 17th view in one mod is refused with the per-mod limit line");

        NewBackend(new UiSize(1920, 1080));
        for (int modIndex = 0; modIndex < 3; ++modIndex)
        {
            string mod = "limit" + modIndex;
            InConfigure(mod, a =>
            {
                for (int viewIndex = 0; viewIndex < 16; ++viewIndex)
                    a.View("v" + viewIndex, v => { });
            });
        }
        bool overRan = false;
        UiView over = null!;
        InConfigure("limit3", a => over = a.View("first", _ => overRan = true));
        Check(over.State == UiViewState.RegistrationFailed && !overRan &&
              LogContains("session view limit (48) was reached"),
            "the 49th registered view in the session is refused with the session limit line");
    }

    private static void CheckRemoteOrigins()
    {
        FakeBackend fake = NewBackend(new UiSize(1920, 1080));
        UiApi api = null!;
        InConfigure("origins", a =>
        {
            api = a;
            Check(a.AllowRemoteOrigin("https://cdn.example.com"), "an exact https origin is accepted");
            Check(a.AllowRemoteOrigin("https://cdn.example.com"),
                "a duplicate remote origin returns true");
            Check(a.AllowRemoteOrigin("https://cdn.example.com:8443"),
                "an exact https origin with a port is accepted");
            Check(a.AllowRemoteOrigin("https://assets.example.com"),
                "another exact https origin is accepted");
            for (int index = 3; index <= 7; ++index)
            {
                Check(a.AllowRemoteOrigin($"https://o{index}.example.com"),
                    $"remote origin {index + 1} of 8 is accepted");
            }
            Check(!a.AllowRemoteOrigin("https://ninth.example.com"),
                "a ninth distinct origin for one mod is refused");
            string[] malformed =
            {
                "http://cdn.example.com",
                "https://cdn.example.com/path",
                "https://cdn.example.com/",
                "https://*.example.com",
                "https://cdn.example.com?q=1",
                "https://cdn.example.com#x",
                "https://user@cdn.example.com",
                "not-a-url",
                "",
            };
            foreach (string origin in malformed)
                Check(!a.AllowRemoteOrigin(origin), $"malformed origin '{origin}' is refused");
        });
        Check(fake.OriginEvents.Count == 8, "the backend receives one AllowRemoteOrigin per distinct origin");
        Check(fake.OriginEvents[0].ModId == "origins" &&
              fake.OriginEvents[0].Origin == "https://cdn.example.com",
            "the backend sees the owning mod id and the exact origin");
        Check(LogContains("exact https origin") && LogContains("per-mod limit (8) was reached"),
            "malformed and over-limit origins log refusal lines");
        Check(!api.AllowRemoteOrigin("https://late.example.com"),
            "AllowRemoteOrigin after Configure returns false");
    }

    private static void CheckStateMachineAndEvents()
    {
        FakeBackend fake = NewBackend(new UiSize(1920, 1080));
        UiApi api = null!;
        UiView view = null!;
        int readyCount = 0;
        int closedCount = 0;
        UiMessage? lastMessage = null;
        UiCloseReason? lastClosed = null;
        bool? lastKeyboard = null;
        InConfigure("run", a =>
        {
            api = a;
            view = a.View("panel", v =>
            {
                v.Ready = _ => readyCount++;
                v.Message = (_, message) => lastMessage = message;
                v.Closed = (_, reason) =>
                {
                    closedCount++;
                    lastClosed = reason;
                };
                v.KeyboardChanged = (_, captured) => lastKeyboard = captured;
            });
        });
        Check(view.State == UiViewState.Registered && !view.Visible && !view.IsReady,
            "a new view starts Registered, invisible and not ready");

        Check(view.Show() && view.State == UiViewState.Loading && view.Visible &&
              fake.Calls.Contains("show:run:panel"),
            "Show from Registered enters Loading, becomes Visible and notifies the backend");
        int showCalls = fake.Calls.Count(c => c == "show:run:panel");
        Check(view.Show() && fake.Calls.Count(c => c == "show:run:panel") == showCalls,
            "Show while Loading returns true without a second backend request");
        UiBackend.NotifyViewShown("run", "panel");
        Check(view.State == UiViewState.Shown && view.Visible,
            "the backend notifies the loading view Shown");
        Check(view.Show() && fake.Calls.Count(c => c == "show:run:panel") == showCalls,
            "Show while Shown returns true without a second backend request");

        UiBackend.NotifyViewReady("run", "panel");
        Check(view.IsReady && readyCount == 1, "Ready sets IsReady and fires the Ready callback once");
        UiBackend.NotifyViewReady("run", "panel");
        Check(readyCount == 1, "a repeated Ready notification does not fire again for the same document");
        UiBackend.NotifyViewMessage("run", "panel", "submit", "{\"title\":\"x\"}");
        Check(lastMessage is not null && lastMessage.Type == "submit" &&
              lastMessage.Json == "{\"title\":\"x\"}",
            "Message delivers the type and JSON payload");
        UiBackend.NotifyViewMessage("run", "panel", "plain", "null");
        Check(lastMessage is not null && lastMessage.Type == "plain" && lastMessage.Json == "null",
            "a message with no data carries the JSON literal null");
        UiBackend.NotifyViewKeyboardChanged("run", "panel", true);
        bool firstKeyboard = lastKeyboard == true;
        UiBackend.NotifyViewKeyboardChanged("run", "panel", false);
        Check(firstKeyboard && lastKeyboard == false,
            "KeyboardChanged delivers true on capture and false on release");

        Check(view.Hide() && view.State == UiViewState.Hidden && !view.Visible && fake.Calls.Contains("hide:run:panel"),
            "Hide from Shown enters Hidden and notifies the backend");
        Check(view.Hide() && fake.Calls.Count(c => c == "hide:run:panel") == 1,
            "Hide while Hidden is a no-op returning true");
        int showBeforeHiddenShow = fake.Calls.Count(c => c == "show:run:panel");
        Check(view.Show() && view.State == UiViewState.Shown &&
              fake.Calls.Count(c => c == "show:run:panel") == showBeforeHiddenShow + 1 &&
              view.IsReady,
            "Show from Hidden returns to Shown without creating a new document");

        Check(view.Reload() && view.State == UiViewState.Shown &&
              fake.Calls.Contains("reload:run:panel") && !view.IsReady && readyCount == 1,
            "Reload requires a live document, keeps Shown and resets IsReady");
        UiBackend.NotifyViewReady("run", "panel");
        Check(view.IsReady && readyCount == 2,
            "Ready fires again for the document loaded by Reload");
        Check(view.Navigate("panel.html") && fake.Calls.Contains("navigate:run:panel:panel.html") &&
              !view.IsReady,
            "Navigate accepts a relative source on a live document and resets IsReady");
        UiBackend.NotifyViewReady("run", "panel");
        Check(readyCount == 3, "Ready fires again after Navigate");
        Check(!view.Navigate("../escape.html"), "Navigate refuses traversal");
        Check(!view.Navigate("https://evil.example/x.html"), "Navigate refuses a foreign URL");
        Check(!view.Navigate(null!), "Navigate refuses a null source");
        Check(LogContains("Navigate refused - source"), "Navigate refusal writes a log line");

        Check(view.Close() && view.State == UiViewState.Closed && !view.Visible &&
              !view.IsReady && fake.Calls.Contains("close:run:panel"),
            "Close from Shown enters Closed and notifies the backend");
        Check(closedCount == 0, "Close does not invoke the Closed callback inline");
        UiBackend.NotifyViewClosed("run", "panel", UiCloseReason.ModRequest);
        Check(closedCount == 1 && lastClosed == UiCloseReason.ModRequest,
            "the backend Closed notification fires Closed with ModRequest");
        UiBackend.NotifyViewClosed("run", "panel", UiCloseReason.ModRequest);
        Check(closedCount == 1, "a duplicate Closed notification fires once");
        int closeCalls = fake.Calls.Count(c => c == "close:run:panel");
        Check(view.Close() && fake.Calls.Count(c => c == "close:run:panel") == closeCalls &&
              view.State == UiViewState.Closed,
            "Close from Closed is a no-op returning true");
        Check(!view.Reload() && !view.Navigate("index.html") &&
              LogContains("Reload refused - the view has no live document"),
            "Reload and Navigate are refused without a live document");

        Check(view.Show() && view.State == UiViewState.Loading,
            "Show from Closed starts a fresh document");
        UiBackend.NotifyViewShown("run", "panel");
        UiBackend.NotifyViewFailed("run", "panel", "page load failed");
        Check(view.State == UiViewState.RuntimeFailed && view.LastError == "page load failed" &&
              lastClosed == UiCloseReason.Failed && closedCount == 2 && !view.IsReady,
            "a backend failure enters RuntimeFailed, sets LastError and fires Closed with Failed");
        Check(view.Show() && view.State == UiViewState.Loading && view.LastError is null,
            "Show from RuntimeFailed clears LastError and retries");
        UiBackend.NotifyViewShown("run", "panel");
        UiBackend.NotifyViewClosed("run", "panel", UiCloseReason.PageRequest);
        Check(view.State == UiViewState.Closed && lastClosed == UiCloseReason.PageRequest &&
              closedCount == 3,
            "a page-requested close enters Closed and fires Closed with PageRequest");

        Check(view.Show() && view.State == UiViewState.Loading, "Show again creates a document");
        UiBackend.NotifyViewShown("run", "panel");
        UiBackend.NotifyViewClosed("run", "panel", UiCloseReason.HostShutdown);
        Check(view.State == UiViewState.Closed && lastClosed == UiCloseReason.HostShutdown,
            "host shutdown closes an open view with HostShutdown");

        Check(view.Show() && view.State == UiViewState.Loading, "Show after shutdown is accepted again");
        UiBackend.NotifyViewShown("run", "panel");
        UiBackend.NotifyViewFailed("run", "panel", "crash");
        Check(view.State == UiViewState.RuntimeFailed, "failure again reaches RuntimeFailed");
        int closedAfterFailure = closedCount;
        Check(view.Close() && view.State == UiViewState.Closed && view.LastError is null &&
              closedCount == closedAfterFailure,
            "Close from RuntimeFailed clears LastError and enters Closed");

        UiView registered = null!;
        InConfigure("run", a => registered = a.View("never", v => { }));
        Check(registered.Close() && registered.State == UiViewState.Registered,
            "Close from Registered is a no-op returning true");

        UiView loading = null!;
        InConfigure("run", a => loading = a.View("loading", v => { }));
        Check(loading.Show() && loading.State == UiViewState.Loading, "second view enters Loading");
        Check(loading.Hide() && loading.State == UiViewState.Hidden && !loading.Visible,
            "Hide from Loading moves to Hidden while the load continues");

        int throwingCalls = 0;
        UiView throwing = null!;
        InConfigure("run", a =>
        {
            throwing = a.View("throwing", v =>
            {
                v.Message = (_, _) =>
                {
                    throwingCalls++;
                    throw new InvalidOperationException("callback failure");
                };
            });
        });
        throwing.Show();
        UiBackend.NotifyViewShown("run", "throwing");
        UiBackend.NotifyViewMessage("run", "throwing", "a", "null");
        UiBackend.NotifyViewMessage("run", "throwing", "b", "null");
        Check(throwingCalls == 2 && LogCount("Message callback threw") == 1,
            "a throwing Message callback is caught and its failure line is deduplicated");
    }

    private static void CheckVisibleOnStartAndUnavailable()
    {
        FakeBackend fake = NewBackend(new UiSize(1920, 1080), UiAvailability.Starting);
        UiApi api = null!;
        UiView auto = null!;
        UiView manual = null!;
        int availabilityEvents = 0;
        InConfigure("start", a =>
        {
            api = a;
            a.AvailabilityChanged += () => availabilityEvents++;
            auto = a.View("auto", v => v.VisibleOnStart = true);
            manual = a.View("manual", v => { });
        });
        Check(auto.State == UiViewState.Registered && manual.State == UiViewState.Registered &&
              !fake.Calls.Contains("show:start:auto"),
            "VisibleOnStart waits while Availability is Starting");
        fake.Availability = UiAvailability.Available;
        UiBackend.NotifyAvailabilityChanged();
        Check(availabilityEvents == 1 && auto.State == UiViewState.Loading &&
              fake.Calls.Contains("show:start:auto") && !fake.Calls.Contains("show:start:manual"),
            "Availability Available auto-shows VisibleOnStart views and leaves manual views alone");
        UiBackend.NotifyViewShown("start", "auto");
        Check(auto.State == UiViewState.Shown, "the auto-shown view becomes Shown");

        fake.Availability = UiAvailability.Unavailable;
        UiBackend.NotifyAvailabilityChanged();
        Check(api.Availability == UiAvailability.Unavailable && availabilityEvents == 2,
            "Availability Unavailable fires AvailabilityChanged");
        LogLines.Clear();
        Check(!manual.Show() && manual.State == UiViewState.Registered,
            "Show is refused while Availability is Unavailable");
        Check(!manual.Show(), "a second refused Show stays false");
        Check(LogCount("Show refused - the web UI runtime is not available") == 1,
            "refused Show lines are deduplicated per view");
        Check(!manual.Send("x") && LogContains("no live document"),
            "Send is refused without a live document");

        FakeBackend available = NewBackend(new UiSize(1920, 1080), UiAvailability.Available);
        UiView immediate = null!;
        InConfigure("immediate", a => immediate = a.View("auto", v => v.VisibleOnStart = true));
        Check(immediate.State == UiViewState.Loading &&
              available.Calls.Contains("show:immediate:auto"),
            "VisibleOnStart registers and shows immediately when already Available");
    }

    private static void CheckGeometryAndBounds()
    {
        FakeBackend fake = NewBackend(new UiSize(1920, 1080));
        UiApi api = null!;
        UiView view = null!;
        InConfigure("geo", a =>
        {
            api = a;
            view = a.View("panel", v => v.Rect = new UiRect(100, 100, 300, 200));
        });
        Check(view.CurrentRect == new UiRect(100, 100, 300, 200),
            "an explicit in-bounds rect is the initial CurrentRect");
        LogLines.Clear();
        int callsBefore = fake.Calls.Count;
        Check(!view.SetRect(UiRect.Empty) && !view.SetRect(new UiRect(0, 0, 0, 200)) &&
              !view.SetRect(new UiRect(0, 0, 200, -1)),
            "SetRect with an empty rect returns false");
        Check(!view.Resize(0, 100) && !view.Resize(100, -2) && !view.Resize(-1, -1),
            "Resize with a non-positive side returns false");
        Check(fake.Calls.Count == callsBefore && LogLines.Count == 0 &&
              view.CurrentRect == new UiRect(100, 100, 300, 200),
            "empty SetRect and bad Resize do nothing, queue nothing and log nothing");

        Check(view.SetRect(new UiRect(-50, -25, 10, 10)), "SetRect accepts a non-empty rect");
        Check(view.CurrentRect == new UiRect(0, 0, 32, 32),
            "SetRect clamps size to min bounds and position to the client area");
        Check(fake.RectEvents.Count >= 1 &&
              fake.RectEvents[^1] == ("geo", "panel", new UiRect(0, 0, 32, 32)),
            "SetRect sends the clamped rect to the backend");
        Check(view.SetRect(new UiRect(100, 100, 5000, 5000)) &&
              view.CurrentRect == new UiRect(0, 0, 1920, 1080),
            "SetRect clamps oversized dimensions to max bounds and then the client area");
        Check(view.Resize(300, 200) && view.CurrentRect == new UiRect(0, 0, 300, 200),
            "Resize keeps the origin and sets the requested size");
        Check(fake.Calls.Contains("resize:geo:panel:300,200"),
            "Resize queues the requested size with the backend");
        Check(view.MoveTo(1800, 1000) && view.CurrentRect == new UiRect(1620, 880, 300, 200),
            "MoveTo clamps to the right and bottom client edges");
        Check(fake.Calls.Contains("moveto:geo:panel:1800,1000"),
            "MoveTo queues the requested coordinates with the backend");
        Check(view.MoveTo(-20, -30) && view.CurrentRect == new UiRect(0, 0, 300, 200),
            "MoveTo clamps negative coordinates to the origin");
        Check(view.Resize(10, 20000) && view.CurrentRect == new UiRect(0, 0, 32, 1080),
            "Resize clamps to min/max bounds and then the client area");
        Check(view.Resize(500, 400) && view.CurrentRect == new UiRect(0, 0, 500, 400),
            "Resize to valid bounds keeps the origin");

        UiBackend.NotifyViewGeometryChanged("geo", "panel", new UiRect(11, 12, 50, 60),
            UiGeometrySource.Bounceoff);
        Check(view.CurrentRect == new UiRect(11, 12, 50, 60),
            "a backend-resolved rect updates CurrentRect");
        UiBackend.NotifyViewGeometryChanged("geo", "panel", new UiRect(10, 20, 13, 14),
            UiGeometrySource.Clamp);
        Check(view.CurrentRect == new UiRect(10, 20, 32, 32),
            "backend-resolved geometry is clamped to the 32-pixel minimum bounds");

        NewBackend(UiSize.Empty);
        UiView emptyClient = null!;
        InConfigure("emptyclient", a =>
        {
            api = a;
            emptyClient = a.View("panel", v => { });
        });
        Check(emptyClient.CurrentRect.IsEmpty && emptyClient.Rect.IsEmpty,
            "with an empty client area the default rect is Empty");
        Check(emptyClient.SetRect(new UiRect(100, 100, 300, 200)) &&
              emptyClient.CurrentRect == new UiRect(100, 100, 300, 200),
            "SetRect stores the bounds-clamped requested rect while the client area is unknown");
        FakeBackend emptyFake = (FakeBackend)UiBackend.Current;
        emptyFake.ClientArea = new UiSize(1280, 720);
        UiBackend.NotifyClientAreaChanged();
        Check(emptyClient.CurrentRect == new UiRect(100, 100, 300, 200),
            "the stored rect is clamped and applied when the client area becomes known");
        Check(emptyClient.SetRect(new UiRect(1200, 700, 300, 200)) &&
              emptyClient.CurrentRect == new UiRect(980, 520, 300, 200),
            "later SetRect clamps against the known client area");
    }

    private static void CheckAudioAndRuntimeMisc()
    {
        FakeBackend fake = NewBackend(new UiSize(1920, 1080));
        UiApi audioA = null!;
        UiApi audioB = null!;
        UiView view = null!;
        UiView passive = null!;
        InConfigure("audio_a", a =>
        {
            audioA = a;
            view = a.View("panel", v => v.Source = "index.html");
            passive = a.View("passive", v => v.ClickThrough = true);
        });
        InConfigure("audio_b", a => audioB = a);
        Check(!ReferenceEquals(audioA.Audio, audioB.Audio),
            "each mod gets its own UiAudio instance");
        Check(!audioA.Audio.Muted && audioA.Audio.Volume == 1.0,
            "UiAudio defaults to unmuted at full volume");
        audioA.Audio.SetMuted(true);
        audioA.Audio.SetVolume(0.4);
        Check(audioA.Audio.Muted && Math.Abs(audioA.Audio.Volume - 0.4) < 1e-9 &&
              !audioB.Audio.Muted && audioB.Audio.Volume == 1.0,
            "audio controls of one mod do not affect another mod");
        audioA.Audio.SetVolume(2.5);
        Check(audioA.Audio.Volume == 1.0, "SetVolume clamps values above 1");
        audioA.Audio.SetVolume(-1.0);
        Check(audioA.Audio.Volume == 0.0, "SetVolume clamps negative values to 0");
        audioA.Audio.SetVolume(double.NaN);
        Check(audioA.Audio.Volume == 0.0, "SetVolume clamps NaN to 0");
        Check(fake.AudioEvents.Count >= 5 &&
              fake.AudioEvents.Any(entry => entry.ModId == "audio_a" && entry.Muted && Math.Abs(entry.Volume - 0.4) < 1e-9),
            "UiAudio controls go through the backend with the owning mod id");

        Check(view.ReleaseKeyboard() && fake.Calls.Contains("releasekeyboard:audio_a:panel"),
            "ReleaseKeyboard requests a release through the backend");
        Check(view.SetAudioEnabled(false) && !view.AudioEnabled &&
              fake.Calls.Contains("audioenabled:audio_a:panel:false"),
            "SetAudioEnabled toggles the view audio flag and notifies the backend");
        Check(view.SetAudioEnabled(true) && view.AudioEnabled,
            "SetAudioEnabled(true) turns view audio back on");

        fake.DevToolsEnabled = false;
        LogLines.Clear();
        Check(!view.OpenDevTools() && LogContains("host developer flag is disabled"),
            "OpenDevTools is refused when the host developer flag is off");
        view.OpenDevTools();
        Check(LogCount("host developer flag is disabled") == 1,
            "the developer-flag refusal is logged once per view");
        fake.DevToolsEnabled = true;
        Check(!view.OpenDevTools(),
            "OpenDevTools is refused without a live document");
        Check(view.Show() && view.State == UiViewState.Loading, "panel Show enters Loading");
        UiBackend.NotifyViewShown("audio_a", "panel");
        Check(view.OpenDevTools() && fake.Calls.Contains("devtools:audio_a:panel"),
            "OpenDevTools is accepted for a live view when the host allows it");

        Check(!passive.Focus() && LogContains("Focus refused - a ClickThrough view cannot become active"),
            "Focus is refused for a ClickThrough view");
        LogLines.Clear();
        Check(view.Focus() && fake.Calls.Contains("focus:audio_a:panel"),
            "Focus is accepted for an interactive view and reaches the backend");

        fake.Sent.Clear();
        Check(view.Send("greet", new { who = "x", count = 3 }),
            "Send accepts a valid type and serializable data");
        Check(fake.Sent.Count == 1 && fake.Sent[0].Type == "greet" &&
              fake.Sent[0].Json == "{\"who\":\"x\",\"count\":3}",
            "Send serializes data with the web JSON defaults");
        Check(view.Send("plain") && fake.Sent.Count == 2 && fake.Sent[1].Json == "null",
            "Send with no data carries the JSON literal null");
        Check(!view.Send("") && !view.Send(new string('x', 65)),
            "Send refuses an empty or over-64-character type");
        Check(!view.Send("big", new string('a', 70000)),
            "Send refuses a payload over 64 KiB");

        Check(view.Hide() && view.State == UiViewState.Hidden, "panel hides");
        fake.Sent.Clear();
        Check(view.Send("q1", 1) && view.Send("q2", 2),
            "Send to a hidden live view queues the messages");
        Check(fake.Sent.Count == 0, "queued messages are not delivered while hidden");
        bool queuedAll = true;
        for (int index = 0; index < 126; ++index)
        {
            if (!view.Send("m" + index, index))
                queuedAll = false;
        }
        Check(queuedAll, "a hidden view accepts up to 128 queued messages");
        Check(!view.Send("overflow", 0) && LogContains("outgoing message queue (128) is full"),
            "the 129th queued message is refused with the queue-full line");
        Check(view.Show() && view.State == UiViewState.Shown,
            "Show returns a hidden view to Shown");
        Check(fake.Sent.Count == 128 && fake.Sent[0].Type == "q1" &&
              fake.Sent[1].Type == "q2" && fake.Sent[127].Type == "m125",
            "queued messages flush to the backend in order after Show");

        int sentBeforeClose = fake.Sent.Count;
        Check(view.Close() && view.State == UiViewState.Closed, "panel closes");
        Check(!view.Send("after") && fake.Sent.Count == sentBeforeClose &&
              LogContains("Send refused - the view has no live document"),
            "Send is refused after Close and delivers nothing");
    }

    private static void CheckAnchorsRelayout()
    {
        FakeBackend fake = NewBackend(new UiSize(1920, 1080));
        UiApi api = null!;
        UiView stretch = null!;
        UiView right = null!;
        UiView left = null!;
        UiView center = null!;
        UiView both = null!;
        UiView emptySeed = null!;
        UiView plain = null!;
        InConfigure("anchors", a =>
        {
            api = a;
            stretch = a.View("stretch", v =>
            {
                v.Rect = new UiRect(8, 8, 1904, 44);
                v.HorizontalAnchor = UiHorizontalAnchor.Stretch;
                v.VerticalAnchor = UiVerticalAnchor.Top;
            });
            right = a.View("right", v =>
            {
                v.Rect = new UiRect(1500, 900, 300, 150);
                v.HorizontalAnchor = UiHorizontalAnchor.Right;
                v.VerticalAnchor = UiVerticalAnchor.Bottom;
            });
            left = a.View("left", v =>
            {
                v.Rect = new UiRect(50, 60, 200, 100);
                v.HorizontalAnchor = UiHorizontalAnchor.Left;
                v.VerticalAnchor = UiVerticalAnchor.Top;
            });
            center = a.View("center", v =>
            {
                v.Rect = new UiRect(800, 400, 300, 200);
                v.HorizontalAnchor = UiHorizontalAnchor.Center;
                v.VerticalAnchor = UiVerticalAnchor.Center;
            });
            both = a.View("both", v =>
            {
                v.Rect = new UiRect(10, 20, 1900, 1040);
                v.HorizontalAnchor = UiHorizontalAnchor.Stretch;
                v.VerticalAnchor = UiVerticalAnchor.Stretch;
            });
            emptySeed = a.View("emptyseed", v =>
            {
                v.Rect = UiRect.Empty;
                v.HorizontalAnchor = UiHorizontalAnchor.Stretch;
                v.VerticalAnchor = UiVerticalAnchor.Stretch;
            });
            plain = a.View("plain", v => { });
        });
        Check(stretch.CurrentRect == new UiRect(8, 8, 1904, 44) &&
              right.CurrentRect == new UiRect(1500, 900, 300, 150) &&
              center.CurrentRect == new UiRect(800, 400, 300, 200),
            "anchored views start from their explicit configured rects");
        Check(emptySeed.CurrentRect == new UiRect(800, 420, 320, 240),
            "an ignored empty Rect leaves the default 320x240 centered rect");

        UiRect stretchAtEvent = UiRect.Empty;
        api.ClientAreaChanged += _ => stretchAtEvent = stretch.CurrentRect;
        fake.ClientArea = new UiSize(1280, 720);
        UiBackend.NotifyClientAreaChanged();
        Check(stretch.CurrentRect == new UiRect(8, 8, 1264, 44),
            "Stretch horizontally and Top vertically re-lay out to the new width");
        Check(stretchAtEvent == new UiRect(8, 8, 1264, 44),
            "automatic anchor layout runs before ClientAreaChanged handlers");
        Check(right.CurrentRect == new UiRect(860, 540, 300, 150),
            "Right and Bottom anchors keep fixed margins and size");
        Check(left.CurrentRect == new UiRect(50, 60, 200, 100),
            "Left and Top anchors keep the captured margins");
        Check(center.CurrentRect == new UiRect(490, 260, 300, 200),
            "Center anchors recenter with floor division");
        Check(both.CurrentRect == new UiRect(10, 20, 1260, 680),
            "Stretch on both axes uses all four captured margins");
        Check(emptySeed.CurrentRect == new UiRect(480, 240, 320, 240) &&
              plain.CurrentRect == new UiRect(480, 240, 320, 240),
            "an ignored empty Rect and an unanchored view keep the default centered rect on resize");
        Check(fake.RectEvents.Any(entry => entry.ModId == "anchors" && entry.ViewId == "stretch" &&
              entry.Rect == new UiRect(8, 8, 1264, 44)),
            "anchor relayout queues the recomputed rect with the backend");

        fake.ClientArea = new UiSize(1281, 721);
        UiBackend.NotifyClientAreaChanged();
        Check(center.CurrentRect == new UiRect(490, 260, 300, 200),
            "odd client sizes floor center and leave the extra pixel right/bottom");
    }

    private static void CheckAnchorUpdatesAndStates()
    {
        FakeBackend fake = NewBackend(new UiSize(1920, 1080));
        UiApi api = null!;
        UiView manual = null!;
        UiView explicitView = null!;
        UiView moveCenter = null!;
        InConfigure("anchorupd", a =>
        {
            api = a;
            manual = a.View("manual", v => v.Rect = new UiRect(100, 100, 200, 100));
            explicitView = a.View("explicit", v =>
            {
                v.Rect = new UiRect(10, 20, 200, 100);
                v.HorizontalAnchor = UiHorizontalAnchor.Left;
                v.VerticalAnchor = UiVerticalAnchor.Top;
            });
            moveCenter = a.View("movecenter", v =>
            {
                v.Rect = new UiRect(800, 420, 300, 240);
                v.HorizontalAnchor = UiHorizontalAnchor.Center;
                v.VerticalAnchor = UiVerticalAnchor.Center;
            });
        });

        Check(manual.SetRect(new UiRect(1500, 900, 200, 100)) &&
              manual.CurrentRect == new UiRect(1500, 900, 200, 100),
            "manual view geometry is set before enabling anchors");
        Check(manual.SetAnchors(UiHorizontalAnchor.Right, UiVerticalAnchor.Bottom) &&
              fake.Calls.Contains("setanchors:anchorupd:manual:Right,Bottom"),
            "SetAnchors captures from the current rect and notifies the backend");
        fake.ClientArea = new UiSize(1280, 720);
        UiBackend.NotifyClientAreaChanged();
        Check(manual.CurrentRect == new UiRect(860, 540, 200, 100),
            "runtime anchors capture margins from the current rect");
        Check(manual.SetAnchors(UiHorizontalAnchor.None, UiVerticalAnchor.None),
            "SetAnchors(None, None) disables anchors");
        fake.ClientArea = new UiSize(1000, 600);
        UiBackend.NotifyClientAreaChanged();
        Check(manual.CurrentRect == new UiRect(800, 500, 200, 100),
            "after anchors are disabled the view only clamps on resolution change");

        Check(explicitView.SetRect(new UiRect(100, 80, 300, 150)),
            "SetRect on an anchored view is accepted");
        fake.ClientArea = new UiSize(1600, 900);
        UiBackend.NotifyClientAreaChanged();
        Check(explicitView.CurrentRect == new UiRect(100, 80, 300, 150),
            "an explicit geometry update re-derives anchor margins");
        Check(explicitView.MoveTo(150, 120) &&
              explicitView.CurrentRect == new UiRect(150, 120, 300, 150),
            "MoveTo updates the current rect on an anchored view");
        fake.ClientArea = new UiSize(1400, 800);
        UiBackend.NotifyClientAreaChanged();
        Check(explicitView.CurrentRect == new UiRect(150, 120, 300, 150),
            "MoveTo re-derives the captured anchor margins");

        Check(moveCenter.MoveTo(1000, 500) &&
              moveCenter.CurrentRect == new UiRect(1000, 500, 300, 240),
            "an explicit move on a Center axis changes the current position");
        fake.ClientArea = new UiSize(1280, 720);
        UiBackend.NotifyClientAreaChanged();
        Check(moveCenter.CurrentRect == new UiRect(490, 240, 300, 240),
            "a Center-anchored axis recenters on the next client-area change");

        UiView states = null!;
        InConfigure("anchorupd", a => states = a.View("states", v => { }));
        Check(states.SetAnchors(UiHorizontalAnchor.Left, UiVerticalAnchor.Top),
            "SetAnchors is accepted in Registered");
        states.Show();
        Check(states.SetAnchors(UiHorizontalAnchor.Left, UiVerticalAnchor.Top),
            "SetAnchors is accepted in Loading");
        states.Hide();
        Check(states.SetAnchors(UiHorizontalAnchor.Right, UiVerticalAnchor.Bottom),
            "SetAnchors is accepted in Hidden");
        states.Show();
        UiBackend.NotifyViewShown("anchorupd", "states");
        Check(states.SetAnchors(UiHorizontalAnchor.Left, UiVerticalAnchor.Bottom),
            "SetAnchors is accepted in Shown");
        states.Close();
        Check(states.SetAnchors(UiHorizontalAnchor.None, UiVerticalAnchor.Top),
            "SetAnchors is accepted in Closed");
        states.Show();
        UiBackend.NotifyViewShown("anchorupd", "states");
        UiBackend.NotifyViewFailed("anchorupd", "states", "failed");
        Check(states.SetAnchors(UiHorizontalAnchor.Stretch, UiVerticalAnchor.None),
            "SetAnchors is accepted in RuntimeFailed");

        NewBackend(new UiSize(1920, 1080));
        UiView failedView = null!;
        InConfigure("anchorfail", a => failedView = a.View("panel", v => throw new InvalidOperationException("bad")));
        Check(!failedView.SetAnchors(UiHorizontalAnchor.Left, UiVerticalAnchor.Top),
            "SetAnchors is refused only for a RegistrationFailed view");
    }

    private static void CheckPublicSurfaceShape()
    {
        Check(typeof(ICk2Net).GetProperty("Ui")?.PropertyType == typeof(UiApi),
            "ICk2Net exposes UiApi Ui");
        Check(typeof(UiApi).GetProperty("ModId")?.PropertyType == typeof(string) &&
              typeof(UiApi).GetProperty("Origin")?.PropertyType == typeof(string) &&
              typeof(UiApi).GetProperty("BaseUrl")?.PropertyType == typeof(string) &&
              typeof(UiApi).GetProperty("Availability")?.PropertyType == typeof(UiAvailability) &&
              typeof(UiApi).GetProperty("LastError")?.PropertyType == typeof(string) &&
              typeof(UiApi).GetProperty("Phase")?.PropertyType == typeof(GamePhase) &&
              typeof(UiApi).GetProperty("BridgeVersion")?.PropertyType == typeof(int) &&
              typeof(UiApi).GetProperty("Views")?.PropertyType == typeof(IReadOnlyList<UiView>) &&
              typeof(UiApi).GetProperty("Audio")?.PropertyType == typeof(UiAudio) &&
              typeof(UiApi).GetProperty("ClientArea")?.PropertyType == typeof(UiSize) &&
              typeof(UiApi).GetProperty("Layout")?.PropertyType == typeof(UiLayout),
            "UiApi exposes the declared properties");
        Check(typeof(UiApi).GetMethod("View")?.ReturnType == typeof(UiView) &&
              typeof(UiApi).GetMethod("AllowRemoteOrigin")?.ReturnType == typeof(bool),
            "UiApi exposes View and AllowRemoteOrigin with the declared return types");
        Check(typeof(UiView).GetMethod("Show")?.ReturnType == typeof(bool) &&
              typeof(UiView).GetMethod("SetAnchors")?.ReturnType == typeof(bool) &&
              typeof(UiView).GetMethod("SetAudioEnabled")?.ReturnType == typeof(bool) &&
              typeof(UiView).GetMethod("OpenDevTools")?.ReturnType == typeof(bool),
            "UiView exposes the declared runtime methods");
        Check(typeof(UiAudio).GetMethod("SetMuted") is not null &&
              typeof(UiAudio).GetMethod("SetVolume") is not null &&
              typeof(UiMessage).GetProperty("Type")?.PropertyType == typeof(string) &&
              typeof(UiMessage).GetProperty("Json")?.PropertyType == typeof(string),
            "UiAudio and UiMessage expose the declared members");
    }

    private static void CheckGeometrySeedAndBackendSources()
    {
        FakeBackend fake = NewBackend(new UiSize(1920, 1080));
        UiApi api = null!;
        UiView plain = null!;
        InConfigure("seed", a =>
        {
            api = a;
            plain = a.View("plain", v => { });
        });
        Check(plain.CurrentRect == new UiRect(800, 420, 320, 240),
            "default view starts centered before backend geometry");
        UiBackend.NotifyViewGeometryChanged("seed", "plain",
            new UiRect(1800, 1000, 200, 100), UiGeometrySource.Bounceoff);
        Check(plain.CurrentRect == new UiRect(1720, 980, 200, 100),
            "backend geometry is clamped to the client area and recorded as a seed");
        Check(plain.Show() && plain.State == UiViewState.Loading, "default seeded view shows");
        UiBackend.NotifyViewShown("seed", "plain");
        Check(plain.Hide() && plain.State == UiViewState.Hidden, "default seeded view hides");
        Check(plain.Show() && plain.State == UiViewState.Shown &&
              plain.CurrentRect == new UiRect(1720, 980, 200, 100),
            "Hide/Show keeps a backend-resolved rect on a view with no explicit Rect");
        fake.ClientArea = new UiSize(1280, 720);
        UiBackend.NotifyClientAreaChanged();
        Check(plain.CurrentRect == new UiRect(1080, 620, 200, 100),
            "ClientAreaChanged retains and clamps backend-resolved geometry");

        NewBackend(new UiSize(1920, 1080));
        UiView playerAnchored = null!;
        UiView bounceAnchored = null!;
        InConfigure("sources", a =>
        {
            playerAnchored = a.View("player", v =>
            {
                v.Rect = new UiRect(1500, 900, 300, 150);
                v.HorizontalAnchor = UiHorizontalAnchor.Right;
                v.VerticalAnchor = UiVerticalAnchor.Bottom;
            });
            bounceAnchored = a.View("bounce", v =>
            {
                v.Rect = new UiRect(1500, 900, 300, 150);
                v.HorizontalAnchor = UiHorizontalAnchor.Right;
                v.VerticalAnchor = UiVerticalAnchor.Bottom;
            });
        });
        UiBackend.NotifyViewGeometryChanged("sources", "player",
            new UiRect(1000, 500, 200, 100), UiGeometrySource.Player);
        Check(playerAnchored.CurrentRect == new UiRect(1000, 500, 200, 100),
            "player geometry updates CurrentRect");
        UiBackend.NotifyViewGeometryChanged("sources", "bounce",
            new UiRect(1200, 800, 300, 150), UiGeometrySource.Bounceoff);
        Check(bounceAnchored.CurrentRect == new UiRect(1200, 800, 300, 150),
            "bounceoff geometry updates CurrentRect");
        fake = (FakeBackend)UiBackend.Current;
        fake.ClientArea = new UiSize(1280, 720);
        UiBackend.NotifyClientAreaChanged();
        Check(playerAnchored.CurrentRect == new UiRect(360, 140, 200, 100),
            "player geometry re-derives Right/Bottom anchor margins");
        Check(bounceAnchored.CurrentRect == new UiRect(860, 540, 300, 150),
            "a bounceoff push does not accumulate into anchor margins");

        NewBackend(new UiSize(1920, 1080));
        UiView runtime = null!;
        InConfigure("runtimeanchors", a => runtime = a.View("panel", v => { }));
        Check(runtime.CurrentRect == new UiRect(800, 420, 320, 240),
            "default view starts at the centered default rect");
        Check(runtime.SetAnchors(UiHorizontalAnchor.Left, UiVerticalAnchor.Top),
            "SetAnchors accepts the default view");
        Check(runtime.SetAnchors(UiHorizontalAnchor.None, UiVerticalAnchor.None),
            "SetAnchors(None, None) disables anchors");
        fake = (FakeBackend)UiBackend.Current;
        fake.ClientArea = new UiSize(1280, 720);
        UiBackend.NotifyClientAreaChanged();
        Check(runtime.CurrentRect == new UiRect(800, 420, 320, 240),
            "a default view with anchors enabled then disabled keeps its current rect on resize");

        fake = NewBackend(UiSize.Empty);
        UiView emptyDefault = null!;
        InConfigure("emptyanchors", a => emptyDefault = a.View("panel", v => { }));
        Check(emptyDefault.CurrentRect.IsEmpty, "default view has an empty rect before a client area is known");
        Check(emptyDefault.SetAnchors(UiHorizontalAnchor.Left, UiVerticalAnchor.Top),
            "SetAnchors accepts a default view while the client area is empty");
        fake.ClientArea = new UiSize(1920, 1080);
        UiBackend.NotifyClientAreaChanged();
        Check(emptyDefault.CurrentRect == new UiRect(800, 420, 320, 240),
            "first known client area seeds and materialises the anchored default view");
        fake.ClientArea = new UiSize(1280, 720);
        UiBackend.NotifyClientAreaChanged();
        Check(emptyDefault.CurrentRect == new UiRect(800, 420, 320, 240),
            "the seeded runtime anchors keep their captured margins after the first layout");

        fake = NewBackend(new UiSize(1920, 1080));
        UiView clampedRect = null!;
        LogLines.Clear();
        InConfigure("rectclamp", a =>
        {
            clampedRect = a.View("panel", v => v.Rect = new UiRect(10, 10, 5, 5));
        });
        Check(clampedRect.Rect == new UiRect(10, 10, 32, 32) &&
              clampedRect.CurrentRect == new UiRect(10, 10, 32, 32),
            "configured Rect size clamps to the minimum bounds");
        Check(LogContains("Rect value (10, 10, 5, 5) clamped to (10, 10, 32, 32)"),
            "configured Rect size clamping logs one line");
    }

    private static void CheckCloseShowGenerationRace()
    {
        NewBackend(new UiSize(1920, 1080));
        UiView view = null!;
        int closedCount = 0;
        UiCloseReason? lastClosed = null;
        int readyCount = 0;
        InConfigure("race", a =>
        {
            view = a.View("panel", v =>
            {
                v.Ready = _ => readyCount++;
                v.Closed = (_, reason) =>
                {
                    closedCount++;
                    lastClosed = reason;
                };
            });
        });
        Check(view.Show() && view.State == UiViewState.Loading, "race view loads from Registered");
        UiBackend.NotifyViewShown("race", "panel");
        UiBackend.NotifyViewReady("race", "panel");
        long oldGeneration = view.DocumentGeneration;
        Check(view.IsReady && readyCount == 1, "old document is shown and ready");
        Check(view.Close() && view.State == UiViewState.Closed, "Close closes the old document");
        Check(view.Show() && view.State == UiViewState.Loading, "Show immediately opens a new document");
        Check(view.DocumentGeneration != oldGeneration && !view.IsReady,
            "the new document has a fresh generation and is not ready yet");
        UiBackend.NotifyViewClosed("race", "panel", UiCloseReason.ModRequest);
        Check(view.State == UiViewState.Loading && !view.IsReady,
            "a stale ModRequest close does not clobber the new Loading document");
        Check(closedCount == 1 && lastClosed == UiCloseReason.ModRequest,
            "the stale close still delivers Closed(ModRequest) for the closed document");
        UiBackend.NotifyViewShown("race", "panel");
        Check(view.State == UiViewState.Shown,
            "the new document becomes Shown after the stale close notification");
        UiBackend.NotifyViewReady("race", "panel");
        Check(view.IsReady && readyCount == 2, "the new document fires Ready after the stale close");

        NewBackend(new UiSize(1920, 1080));
        UiView late = null!;
        int lateClosed = 0;
        UiCloseReason? lateReason = null;
        InConfigure("race2", a =>
        {
            late = a.View("panel", v => v.Closed = (_, reason) =>
            {
                lateClosed++;
                lateReason = reason;
            });
        });
        late.Show();
        UiBackend.NotifyViewShown("race2", "panel");
        long oldFailureGeneration = late.DocumentGeneration;
        late.Close();
        late.Show();
        Check(late.State == UiViewState.Loading, "late-failure view is Loading after Close then Show");
        UiBackend.NotifyViewFailed("race2", "panel", "old document crashed");
        Check(late.State == UiViewState.Loading && late.LastError is null,
            "a late failure from the closed document does not clobber the new Loading document");
        Check(lateClosed == 1 && lateReason == UiCloseReason.Failed,
            "the stale failure delivers Closed(Failed) for the old document");
        UiBackend.NotifyViewShown("race2", "panel");
        Check(late.State == UiViewState.Shown,
            "the new document still reaches Shown after the late failure");
        int closedBeforeToken = lateClosed;
        UiBackend.NotifyViewFailed("race2", "panel", "very late failure", oldFailureGeneration);
        Check(late.State == UiViewState.Shown && late.LastError is null &&
              lateClosed == closedBeforeToken,
            "a stale generation-tagged failure is ignored once the close event was consumed");
        UiBackend.NotifyViewClosed("race2", "panel", UiCloseReason.Failed);
        Check(late.State == UiViewState.RuntimeFailed && late.LastError is not null &&
              lateClosed == closedBeforeToken + 1 && lateReason == UiCloseReason.Failed,
            "NotifyViewClosed(Failed) falls back to RuntimeFailed and Closed(Failed)");
    }

    private static void CheckConfigureTimeRuntimeRefusal()
    {
        FakeBackend fake = NewBackend(new UiSize(1920, 1080));
        UiView view = null!;
        InConfigure("configuretime", a =>
        {
            view = a.View("panel", v =>
            {
                v.Rect = new UiRect(10, 20, 300, 200);
                Check(!v.Show(), "Show is refused during the Configure callback");
                Check(!v.Hide() && !v.Close() && !v.Reload(), "Hide/Close/Reload are refused during Configure");
                Check(!v.Navigate("panel.html"), "Navigate is refused during Configure");
                Check(!v.SetRect(new UiRect(1, 1, 100, 100)), "SetRect is refused during Configure");
                Check(!v.MoveTo(5, 5) && !v.Resize(100, 100), "MoveTo/Resize are refused during Configure");
                Check(!v.SetAnchors(UiHorizontalAnchor.Left, UiVerticalAnchor.Top),
                    "SetAnchors is refused during Configure");
                Check(!v.Send("hello"), "Send is refused during Configure");
                Check(!v.Focus() && !v.ReleaseKeyboard(), "Focus/ReleaseKeyboard are refused during Configure");
                Check(!v.SetAudioEnabled(false) && !v.OpenDevTools(),
                    "SetAudioEnabled/OpenDevTools are refused during Configure");
            });
        });
        Check(view.State == UiViewState.Registered &&
              view.CurrentRect == new UiRect(10, 20, 300, 200) &&
              view.Rect == new UiRect(10, 20, 300, 200),
            "EndConfigure keeps the configured rect after refused configure-time runtime calls");
        Check(!fake.Calls.Contains("show:configuretime:panel") &&
              fake.Calls.Contains("register:configuretime:panel"),
            "refused configure-time runtime calls reach no backend command and registration still completes");
        Check(LogContains("use the view properties inside Configure"),
            "configure-time runtime refusals log a line naming the Configure callback");
    }

    private static void CheckLateAttachAndExtras()
    {
        UiBackend.Reset();
        LogLines.Clear();
        UiView auto = null!;
        InConfigure("late", a =>
        {
            Check(a.AllowRemoteOrigin("https://cdn.example.com"), "remote origin accepted before Attach");
            auto = a.View("auto", v =>
            {
                v.VisibleOnStart = true;
                v.Rect = new UiRect(10, 20, 300, 200);
                v.HorizontalAnchor = UiHorizontalAnchor.Left;
                v.VerticalAnchor = UiVerticalAnchor.Top;
                v.AudioEnabled = false;
            });
            a.Audio.SetMuted(true);
            a.Audio.SetVolume(0.5);
        });
        Check(auto.State == UiViewState.Registered, "VisibleOnStart stays Registered without a backend");
        var lateFake = new FakeBackend { Availability = UiAvailability.Available };
        UiBackend.Attach(lateFake);
        Check(lateFake.OriginEvents.Any(entry => entry.ModId == "late" &&
              entry.Origin == "https://cdn.example.com"),
            "Attach forwards remote origins accepted before attach");
        Check(lateFake.Calls.Contains("register:late:auto"),
            "Attach registers views accepted before attach");
        Check(lateFake.Calls.Contains("setanchors:late:auto:Left,Top"),
            "Attach forwards configured anchors");
        Check(lateFake.Calls.Contains("audioenabled:late:auto:false"),
            "Attach forwards per-view audio state");
        Check(lateFake.AudioEvents.Any(entry => entry.ModId == "late" && entry.Muted &&
              Math.Abs(entry.Volume - 0.5) < 1e-9),
            "Attach forwards per-mod audio state");
        Check(lateFake.Calls.Contains("show:late:auto") && auto.State == UiViewState.Loading,
            "Attach with Availability Available auto-shows VisibleOnStart views");
        Check(auto.CurrentRect == new UiRect(10, 20, 300, 200),
            "Attach applies the backend client area to already registered views");

        FakeBackend fake = NewBackend(new UiSize(1920, 1080));
        UiApi api = null!;
        UiView sourceView = null!;
        InConfigure("paths", a =>
        {
            api = a;
            sourceView = a.View("dot", v => v.Source = "./sub/page.html");
            Check(a.View("dot2", v => v.Source = "sub/./page.html").Source == "sub/./page.html",
                "a relative source with an inner dot segment is accepted");
            Check(a.View("bad1", v => v.Source = "sub/../page.html").Source == "index.html",
                "a traversal source with .. is refused");
            Check(a.View("bad2", v => v.Source = "sub%2F..%2Fpage.html").Source == "index.html",
                "an encoded slash traversal source is refused");
            Check(a.View("bad3", v => v.Source = "sub/page%3a.html").Source == "index.html",
                "a decoded colon in a source path is refused");
            Check(a.View("bad4", v => v.Source = "sub/page%3f.html").Source == "index.html",
                "a decoded question mark in a source path is refused");
            Check(a.View("bad5", v => v.Source = "sub/page%23.html").Source == "index.html",
                "a decoded hash in a source path is refused");
        });
        Check(sourceView.Source == "./sub/page.html", "a leading dot-slash relative source is accepted");

        int messages = 0;
        UiMessage? lastMessage = null;
        int keyboardEvents = 0;
        bool? lastKeyboard = null;
        UiView guarded = null!;
        InConfigure("guards", a =>
        {
            guarded = a.View("panel", v =>
            {
                v.Message = (_, message) =>
                {
                    messages++;
                    lastMessage = message;
                };
                v.KeyboardChanged = (_, captured) =>
                {
                    keyboardEvents++;
                    lastKeyboard = captured;
                };
            });
        });
        guarded.Show();
        UiBackend.NotifyViewShown("guards", "panel");
        long oldGuarded = guarded.DocumentGeneration;
        UiBackend.NotifyViewMessage("guards", "panel", "one", "null");
        UiBackend.NotifyViewKeyboardChanged("guards", "panel", true);
        Check(messages == 1 && keyboardEvents == 1 && lastKeyboard == true,
            "live views receive messages and keyboard events");
        Check(!guarded.Send("bad", new ThrowingPayload()) &&
              LogContains("data could not be serialized"),
            "Send refuses data that fails JSON serialization");
        guarded.Close();
        UiBackend.NotifyViewMessage("guards", "panel", "after-close", "null");
        UiBackend.NotifyViewKeyboardChanged("guards", "panel", false);
        Check(messages == 1 && keyboardEvents == 1,
            "late Message and KeyboardChanged notifications after Close are ignored");
        UiBackend.NotifyViewClosed("guards", "panel", UiCloseReason.ModRequest);
        guarded.Show();
        UiBackend.NotifyViewShown("guards", "panel");
        UiBackend.NotifyViewMessage("guards", "panel", "old", "null", oldGuarded);
        Check(messages == 1, "a generation-tagged message from an old document is ignored");
        UiBackend.NotifyViewMessage("guards", "panel", "two", "null");
        Check(messages == 2 && lastMessage?.Type == "two",
            "the new document receives its own messages");
        UiBackend.NotifyViewFailed("guards", "panel", "failed");
        UiBackend.NotifyViewMessage("guards", "panel", "after-fail", "null");
        UiBackend.NotifyViewKeyboardChanged("guards", "panel", false);
        Check(messages == 2 && keyboardEvents == 1,
            "late Message and KeyboardChanged notifications after RuntimeFailed are ignored");

        UiView orderView = null!;
        InConfigure("order", a => orderView = a.View("panel", v => { }));
        orderView.Show();
        UiBackend.NotifyViewShown("order", "panel");
        orderView.Hide();
        fake = (FakeBackend)UiBackend.Current;
        fake.Sent.Clear();
        Check(orderView.Send("queued", 1) && fake.Sent.Count == 0,
            "a hidden view queues a Send");
        var showEntered = new ManualResetEventSlim(false);
        var blockShow = new ManualResetEventSlim(false);
        fake.ShowEntered = showEntered;
        fake.BlockShow = blockShow;
        Task<bool> showTask = Task.Run(() => orderView.Show());
        bool entered = showEntered.Wait(3000);
        Task<bool> sendTask = Task.Run(() => orderView.Send("after", 2));
        Thread.Sleep(100);
        blockShow.Set();
        bool bothDone = entered && Task.WaitAll(new Task[] { showTask, sendTask }, 5000);
        FakeBackend finalFake = fake;
        fake.ShowEntered = null;
        fake.BlockShow = null;
        Check(bothDone && showTask.Result && sendTask.Result &&
              finalFake.Sent.Count == 2 &&
              finalFake.Sent[0].Type == "queued" && finalFake.Sent[1].Type == "after",
            "backend calls are serialized per view: a concurrent Send waits for Show's queue flush");
    }

    private static FakeBackend NewBackend(UiSize? clientArea = null,
        UiAvailability availability = UiAvailability.Available)
    {
        UiBackend.Reset();
        LogLines.Clear();
        var fake = new FakeBackend
        {
            ClientArea = clientArea ?? new UiSize(1920, 1080),
            Availability = availability,
        };
        UiBackend.Attach(fake);
        return fake;
    }

    private static UiApi CreateApi(string modId)
    {
        Ck2NetRuntime.BeginMod(modId);
        try
        {
            return Ck2NetRuntime.Registry.Ui;
        }
        finally
        {
            Ck2NetRuntime.EndMod();
        }
    }

    private static void InConfigure(string modId, Action<UiApi> body)
    {
        Ck2NetRuntime.BeginMod(modId);
        try
        {
            body(Ck2NetRuntime.Registry.Ui);
        }
        finally
        {
            Ck2NetRuntime.EndMod();
        }
    }

    private static void ExpectThrows<T>(Action action, string what) where T : Exception
    {
        try
        {
            action();
            Check(false, what + " throws " + typeof(T).Name);
        }
        catch (T)
        {
            Check(true, what + " throws " + typeof(T).Name);
        }
        catch (Exception exception)
        {
            Check(false, what + " threw " + exception.GetType().Name + " instead of " + typeof(T).Name);
        }
    }

    private static bool LogContains(string text) =>
        LogLines.Any(line => line.Contains(text, StringComparison.Ordinal));

    private static int LogCount(string text) =>
        LogLines.Count(line => line.Contains(text, StringComparison.Ordinal));

    private static string Format(UiRect rect) =>
        rect.X + "," + rect.Y + "," + rect.Width + "," + rect.Height;

    private static string Shorten(string text) =>
        text.Length > 12 ? text.Substring(0, 12) + "..." : text;

    private static void Check(bool condition, string what)
    {
        if (condition)
        {
            Console.WriteLine("  ok    " + what);
            return;
        }
        ++_failures;
        Console.WriteLine("  FAIL  " + what);
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static unsafe void StandInLog(int level, byte* text, int length)
    {
        _ = level;
        if (text is null || length <= 0)
        {
            LogLines.Add(string.Empty);
            return;
        }
        LogLines.Add(Encoding.UTF8.GetString(text, length));
    }
}
