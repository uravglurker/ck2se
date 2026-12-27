using System;
using System.Collections.Generic;
using System.Linq;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Text;
using Ck2Net.Api;
using Ck2Net.Host;

namespace Ck2Net.Surface;

/// <summary>The managed keybind surface and the CK2KEYBIND ABI mirror, over a fake backend.</summary>
internal static unsafe class KeybindSelfTest
{
    private static int _failures;
    private static readonly List<string> LogLines = new();

    private sealed class FakeBackend : IKeybindBackend
    {
        public bool Available { get; set; } = true;
        public string? LastError { get; set; }
        public string ToggleChord { get; set; } = "F10";
        public IReadOnlyList<KeybindAction> Actions { get; set; } = Array.Empty<KeybindAction>();
        public bool MenuOpen { get; set; }
        public KeybindResult SetChordResult { get; set; } = KeybindResult.Ok;
        public KeybindResult ResetChordResult { get; set; } = KeybindResult.Ok;
        public KeybindResult ResetAllResult { get; set; } = KeybindResult.Ok;
        public KeybindResult BeginCaptureResult { get; set; } = KeybindResult.Ok;
        public KeybindResult RegisterResult { get; set; } = KeybindResult.Ok;

        public readonly List<string> Calls = new();
        public int RegisterCalls;

        public KeybindResult SetChord(string? actionId, string? chord)
        {
            Calls.Add("setchord:" + actionId + ":" + chord);
            return SetChordResult;
        }

        public KeybindResult ResetChord(string? actionId)
        {
            Calls.Add("resetchord:" + actionId);
            return ResetChordResult;
        }

        public KeybindResult ResetAll()
        {
            Calls.Add("resetall");
            return ResetAllResult;
        }

        public KeybindResult BeginCapture(string? actionId)
        {
            Calls.Add("begincapture:" + actionId);
            return BeginCaptureResult;
        }

        public void CancelCapture() => Calls.Add("cancelcapture");

        public KeybindResult RegisterAction(string modId, string id, string label, string defaultChord)
        {
            ++RegisterCalls;
            Calls.Add("register:" + modId + ":" + id + ":" + label + ":" + defaultChord);
            return RegisterResult;
        }
    }

    internal static int Run()
    {
        Console.WriteLine("\n[keybind: managed surface and ABI mirror]");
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

            CheckPublicSurfaceShape();
            CheckEnums();
            CheckAbiLayout();
            CheckUnavailable();
            CheckBackendCalls();
            CheckRegisterAction();
            CheckEventsAndCustomHandlers();
        }
        finally
        {
            KeybindBackend.Reset();
            KeybindRuntime.Reset();
            if (hadPrevious)
            {
                Ck2NetRuntime.Table restored = previous;
                Ck2NetRuntime.Rebind((nint)(&restored));
            }
        }

        Console.WriteLine(_failures == 0
            ? "keybind self-test: ok"
            : "keybind self-test: " + _failures + " failure(s)");
        return _failures;
    }

    private static void CheckPublicSurfaceShape()
    {
        Check(typeof(ICk2Net).GetProperty("Keybinds")?.PropertyType == typeof(KeybindApi),
            "ICk2Net exposes KeybindApi Keybinds");
        Check(typeof(KeybindApi).GetProperty("ModId")?.PropertyType == typeof(string) &&
              typeof(KeybindApi).GetProperty("Available")?.PropertyType == typeof(bool) &&
              typeof(KeybindApi).GetProperty("LastError")?.PropertyType == typeof(string) &&
              typeof(KeybindApi).GetProperty("ToggleChord")?.PropertyType == typeof(string) &&
              typeof(KeybindApi).GetProperty("Actions")?.PropertyType == typeof(IReadOnlyList<KeybindAction>) &&
              typeof(KeybindApi).GetProperty("MenuOpen")?.PropertyType == typeof(bool),
            "KeybindApi exposes the declared properties");
        Check(typeof(KeybindApi).GetMethod("SetChord")?.ReturnType == typeof(KeybindResult) &&
              typeof(KeybindApi).GetMethod("ResetChord")?.ReturnType == typeof(KeybindResult) &&
              typeof(KeybindApi).GetMethod("ResetAll")?.ReturnType == typeof(KeybindResult) &&
              typeof(KeybindApi).GetMethod("BeginCapture")?.ReturnType == typeof(KeybindResult) &&
              typeof(KeybindApi).GetMethod("CancelCapture")?.ReturnType == typeof(void) &&
              typeof(KeybindApi).GetMethod("RegisterAction")?.ReturnType == typeof(KeybindActionHandle),
            "KeybindApi exposes the declared methods");
        Check(typeof(KeybindApi).GetEvent("ToggleRequested")?.EventHandlerType == typeof(Action) &&
              typeof(KeybindApi).GetEvent("CaptureCompleted")?.EventHandlerType ==
                  typeof(Action<KeybindCapture>) &&
              typeof(KeybindApi).GetEvent("BindingsChanged")?.EventHandlerType == typeof(Action),
            "KeybindApi exposes the declared events");
        Check(typeof(KeybindAction).GetProperty("Id")?.PropertyType == typeof(string) &&
              typeof(KeybindAction).GetProperty("Group")?.PropertyType == typeof(string) &&
              typeof(KeybindAction).GetProperty("Label")?.PropertyType == typeof(string) &&
              typeof(KeybindAction).GetProperty("Kind")?.PropertyType == typeof(KeybindKind) &&
              typeof(KeybindAction).GetProperty("Source")?.PropertyType == typeof(string) &&
              typeof(KeybindAction).GetProperty("Property")?.PropertyType == typeof(string) &&
              typeof(KeybindAction).GetProperty("DefaultChord")?.PropertyType == typeof(string) &&
              typeof(KeybindAction).GetProperty("CurrentChord")?.PropertyType == typeof(string) &&
              typeof(KeybindAction).GetProperty("IsOverride")?.PropertyType == typeof(bool) &&
              typeof(KeybindAction).GetProperty("Divergent")?.PropertyType == typeof(bool) &&
              typeof(KeybindAction).GetProperty("DeclarationCount")?.PropertyType == typeof(int),
            "KeybindAction exposes the declared fields");
        Check(typeof(KeybindActionHandle).GetProperty("Id")?.PropertyType == typeof(string) &&
              typeof(KeybindCapture).GetProperty("ActionId")?.PropertyType == typeof(string) &&
              typeof(KeybindCapture).GetProperty("Chord")?.PropertyType == typeof(string) &&
              typeof(KeybindCapture).GetProperty("Result")?.PropertyType == typeof(KeybindCaptureResult),
            "KeybindActionHandle and KeybindCapture expose the declared members");
    }

    private static void CheckEnums()
    {
        Check((int)KeybindKind.Gui == 0 && (int)KeybindKind.EngineHold == 1 &&
              (int)KeybindKind.EngineTap == 2 && (int)KeybindKind.Mod == 3,
            "KeybindKind ordinals match the CK2KEYBIND ABI");
        Check((int)KeybindResult.Ok == 0 && (int)KeybindResult.InvalidChord == 1 &&
              (int)KeybindResult.NotFound == 2 && (int)KeybindResult.Reserved == 3 &&
              (int)KeybindResult.CaptureBusy == 4 && (int)KeybindResult.Unavailable == 5 &&
              (int)KeybindResult.Duplicate == 6 && (int)KeybindResult.NotAllowed == 7 &&
              (int)KeybindResult.Full == 8 && (int)KeybindResult.Error == 9,
            "KeybindResult ordinals match the CK2KEYBIND ABI");
        Check((int)KeybindCaptureResult.Chosen == 0 && (int)KeybindCaptureResult.Cancelled == 1 &&
              (int)KeybindCaptureResult.Invalid == 2,
            "KeybindCaptureResult ordinals match the CK2KEYBIND ABI");
    }

    private static void CheckAbiLayout()
    {
        Check(NativeKeybindAbi.AbiVersion == 1 && NativeKeybindAbi.CallbacksVersion == 3 &&
              NativeKeybindAbi.ApiSize == 144 && NativeKeybindAbi.ActionInfoSize == 520 &&
              NativeKeybindAbi.CustomActionSize == 40 && NativeKeybindAbi.CallbacksSize == 48 &&
              NativeKeybindAbi.InjectInfoSize == 28 && NativeKeybindAbi.MouseInfoSize == 32,
            "the CK2KEYBIND ABI constants are pinned");
        Check(sizeof(NativeKeybindAbi.NativeKeybindApi) == 144 &&
              (int)Marshal.OffsetOf<NativeKeybindAbi.NativeKeybindApi>("SetCallbacks") == 8 &&
              (int)Marshal.OffsetOf<NativeKeybindAbi.NativeKeybindApi>("RegisterCustomAction") == 112 &&
              (int)Marshal.OffsetOf<NativeKeybindAbi.NativeKeybindApi>("InjectKey") == 120 &&
              (int)Marshal.OffsetOf<NativeKeybindAbi.NativeKeybindApi>("InjectText") == 128 &&
              (int)Marshal.OffsetOf<NativeKeybindAbi.NativeKeybindApi>("InjectMouse") == 136,
            "the managed CK2KEYBIND API table is 144 bytes with InjectMouse appended");
        Check(sizeof(NativeKeybindAbi.NativeKeybindInjectInfo) == 28 &&
              (int)Marshal.OffsetOf<NativeKeybindAbi.NativeKeybindInjectInfo>("IsCharacter") == 24,
            "the managed CK2KEYBIND inject info is 28 bytes");
        Check(sizeof(NativeKeybindAbi.NativeKeybindMouseInfo) == 32 &&
              (int)Marshal.OffsetOf<NativeKeybindAbi.NativeKeybindMouseInfo>("X") == 4 &&
              (int)Marshal.OffsetOf<NativeKeybindAbi.NativeKeybindMouseInfo>("RenderWidth") == 12 &&
              (int)Marshal.OffsetOf<NativeKeybindAbi.NativeKeybindMouseInfo>("Events") == 20 &&
              (int)Marshal.OffsetOf<NativeKeybindAbi.NativeKeybindMouseInfo>("Scheduled") == 24 &&
              (int)Marshal.OffsetOf<NativeKeybindAbi.NativeKeybindMouseInfo>("PointerActive") == 28,
            "the managed CK2KEYBIND mouse info is 32 bytes");
        Check(sizeof(NativeKeybindAbi.NativeKeybindActionInfo) == 520 &&
              (int)Marshal.OffsetOf<NativeKeybindAbi.NativeKeybindActionInfo>("Id") == 8 &&
              (int)Marshal.OffsetOf<NativeKeybindAbi.NativeKeybindActionInfo>("Label") == 264 &&
              (int)Marshal.OffsetOf<NativeKeybindAbi.NativeKeybindActionInfo>("Source") == 488,
            "the managed CK2KEYBIND action info is 520 bytes with source at 488");
        Check(sizeof(NativeKeybindAbi.NativeKeybindCustomAction) == 40 &&
              (int)Marshal.OffsetOf<NativeKeybindAbi.NativeKeybindCustomAction>("DefaultChord") == 32 &&
              sizeof(NativeKeybindAbi.NativeKeybindCallbacks) == 48 &&
              (int)Marshal.OffsetOf<NativeKeybindAbi.NativeKeybindCallbacks>("ActionTriggered") == 32 &&
              (int)Marshal.OffsetOf<NativeKeybindAbi.NativeKeybindCallbacks>("BindingsChanged") == 40,
            "the custom action and callback structs match the ABI sizes and offsets");
        Check(NativeKeybindAbi.ValidateLayout() is null,
            "the managed CK2KEYBIND ABI mirror validates every pinned size and offset");
    }

    private static void CheckUnavailable()
    {
        KeybindBackend.Reset();
        KeybindRuntime.Reset();
        LogLines.Clear();
        KeybindApi api = CreateApi("nobackend");
        Check(!api.Available && api.LastError is not null,
            "without a backend Available is false with LastError");
        Check(api.Actions.Count == 0 && api.ToggleChord == string.Empty && !api.MenuOpen,
            "without a backend the action list is empty and the toggle is empty");
        Check(api.SetChord("a", "B") == KeybindResult.Unavailable &&
              api.ResetChord("a") == KeybindResult.Unavailable &&
              api.ResetAll() == KeybindResult.Unavailable &&
              api.BeginCapture("a") == KeybindResult.Unavailable,
            "without a backend calls answer Unavailable");
        api.CancelCapture();
        api.MenuOpen = true;
        Check(!api.MenuOpen, "MenuOpen does not change without a backend");

        KeybindActionHandle? refused = null;
        InConfigure("nobackend", a => refused = a.RegisterAction("nobackend_x", "x", "Q", () => { }));
        Check(refused is null && LogCount("action 'nobackend_x' refused") == 1,
            "RegisterAction without a backend returns null with one refusal line");
    }

    private static void CheckBackendCalls()
    {
        KeybindBackend.Reset();
        KeybindRuntime.Reset();
        LogLines.Clear();
        var fake = new FakeBackend
        {
            Actions = new[]
            {
                new KeybindAction("mapmode_realms.shortcut", "main", "Mapmode realms", KeybindKind.Gui,
                    "vanilla", "shortcut", "W", "W", false, false, 2),
            },
        };
        KeybindBackend.Attach(fake);
        KeybindApi api = CreateApi("kt");
        Check(api.Available && api.ToggleChord == "F10" && api.Actions.Count == 1 &&
              api.Actions[0].Id == "mapmode_realms.shortcut",
            "the backend properties answer through the API");
        Check(api.SetChord("mapmode_realms.shortcut", "CTRL+W") == KeybindResult.Ok &&
              fake.Calls.Contains("setchord:mapmode_realms.shortcut:CTRL+W"),
            "SetChord forwards action id and chord");
        Check(api.ResetChord("mapmode_realms.shortcut") == KeybindResult.Ok &&
              fake.Calls.Contains("resetchord:mapmode_realms.shortcut"),
            "ResetChord forwards the action id");
        Check(api.ResetAll() == KeybindResult.Ok && fake.Calls.Contains("resetall"),
            "ResetAll forwards");
        fake.BeginCaptureResult = KeybindResult.CaptureBusy;
        fake.LastError = "a chord capture is already active";
        Check(api.BeginCapture("mapmode_realms.shortcut") == KeybindResult.CaptureBusy &&
              api.LastError == "a chord capture is already active",
            "BeginCapture forwards and LastError reads the backend error");
        api.CancelCapture();
        Check(fake.Calls.Contains("cancelcapture"), "CancelCapture forwards");

        api.MenuOpen = true;
        Check(fake.MenuOpen && api.MenuOpen, "MenuOpen set forwards to the backend");
        api.MenuOpen = false;
        Check(!fake.MenuOpen, "MenuOpen clear forwards to the backend");
    }

    private static void CheckRegisterAction()
    {
        KeybindBackend.Reset();
        KeybindRuntime.Reset();
        LogLines.Clear();
        var fake = new FakeBackend();
        KeybindBackend.Attach(fake);
        KeybindApi api = null!;
        InConfigure("kt", a => api = a);
        ExpectThrows<ArgumentNullException>(() => api.RegisterAction("kt_x", "x", "Q", null!),
            "RegisterAction with a null handler");
        ExpectThrows<ArgumentNullException>(() => api.RegisterAction(null!, "x", "Q", () => { }),
            "RegisterAction with a null id");
        ExpectThrows<ArgumentNullException>(() => api.RegisterAction(string.Empty, "x", "Q", () => { }),
            "RegisterAction with an empty id");
        Check(fake.RegisterCalls == 0, "null or empty RegisterAction arguments never reach the backend");

        KeybindActionHandle? handle = null!;
        InConfigure("kt", a => handle = a.RegisterAction("kt_fire", "Fire", "CTRL+ALT+K", () => { }));
        Check(handle is not null && handle.Id == "kt_fire" &&
              fake.RegisterCalls == 1 &&
              fake.Calls.Contains("register:kt:kt_fire:Fire:CTRL+ALT+K"),
            "RegisterAction forwards the mod id, id, label and default chord");
        Check(LogLines.Count == 0, "an accepted custom action logs nothing");

        fake.RegisterResult = KeybindResult.Duplicate;
        fake.LastError = "duplicate action 'kt_fire' (first owner 'kt')";
        KeybindActionHandle? duplicate = null!;
        InConfigure("kt", a => duplicate = a.RegisterAction("kt_fire", "Dup", "CTRL+ALT+D", () => { }));
        Check(duplicate is null && api.LastError == fake.LastError &&
              LogCount("action 'kt_fire' refused: duplicate action 'kt_fire' (first owner 'kt')") == 1,
            "a refused custom action returns null with LastError and one log line");
        InConfigure("kt", a => duplicate = a.RegisterAction("kt_fire", "Dup", "CTRL+ALT+D", () => { }));
        Check(LogCount("action 'kt_fire' refused:") == 1,
            "the same refusal logs once");

        fake.RegisterResult = KeybindResult.Ok;
        fake.LastError = null;
        KeybindActionHandle? late = null!;
        late = api.RegisterAction("kt_late", "Late", "CTRL+ALT+L", () => { });
        Check(late is null && api.LastError is not null &&
              api.LastError!.Contains("only inside a mod's Configure", StringComparison.Ordinal) &&
              LogCount("action 'kt_late' refused") == 1,
            "RegisterAction outside Configure is refused without a backend call");
    }

    private static void CheckEventsAndCustomHandlers()
    {
        KeybindBackend.Reset();
        KeybindRuntime.Reset();
        LogLines.Clear();
        var fake = new FakeBackend();
        KeybindBackend.Attach(fake);
        KeybindApi api = null!;
        InConfigure("kt", a => api = a);

        int toggles = 0;
        var captures = new List<KeybindCapture>();
        int changes = 0;
        api.ToggleRequested += () => toggles++;
        api.CaptureCompleted += capture => captures.Add(capture);
        api.BindingsChanged += () => changes++;
        KeybindBackend.NotifyToggleRequested();
        KeybindBackend.NotifyBindingsChanged();
        KeybindBackend.NotifyCaptureCompleted(new KeybindCapture(
            "mapmode_realms.shortcut", "CTRL+ALT+Q", KeybindCaptureResult.Chosen));
        Check(toggles == 1 && changes == 1 && captures.Count == 1 &&
              captures[0].ActionId == "mapmode_realms.shortcut" &&
              captures[0].Chord == "CTRL+ALT+Q" &&
              captures[0].Result == KeybindCaptureResult.Chosen,
            "ToggleRequested, BindingsChanged and CaptureCompleted deliver the copied values");

        int afterBad = 0;
        api.ToggleRequested += () => throw new InvalidOperationException("event handler failed");
        api.ToggleRequested += () => afterBad++;
        KeybindBackend.NotifyToggleRequested();
        Check(afterBad == 1 && LogCount("ToggleRequested handler threw") == 1,
            "a throwing event handler is caught, logged once and does not stop others");

        int handlerCalls = 0;
        InConfigure("kt", a => a.RegisterAction("kt_fire", "Fire", "CTRL+ALT+K",
            () => handlerCalls++));
        KeybindBackend.NotifyActionTriggered("kt_fire");
        Check(handlerCalls == 1, "a registered custom handler runs for its triggered id");
        KeybindBackend.NotifyActionTriggered("kt_missing");
        Check(LogCount("action 'kt_missing' triggered with no registered handler") == 1,
            "an unknown triggered action logs one line");

        InConfigure("kt", a => a.RegisterAction("kt_throw", "Throw", "CTRL+ALT+T",
            () => throw new InvalidOperationException("handler exploded")));
        KeybindBackend.NotifyActionTriggered("kt_throw");
        KeybindBackend.NotifyActionTriggered("kt_throw");
        Check(LogCount("ck2net: keybind: handler for 'kt_throw' threw InvalidOperationException: handler exploded") == 1,
            "a throwing custom handler is contained and logged once");
        KeybindBackend.NotifyActionTriggered("kt_fire");
        Check(handlerCalls == 2, "a throwing handler does not stop later custom actions");
    }

    private static KeybindApi CreateApi(string modId)
    {
        Ck2NetRuntime.BeginMod(modId);
        try
        {
            return Ck2NetRuntime.Registry.Keybinds;
        }
        finally
        {
            Ck2NetRuntime.EndMod();
        }
    }

    private static void InConfigure(string modId, Action<KeybindApi> body)
    {
        Ck2NetRuntime.BeginMod(modId);
        try
        {
            body(Ck2NetRuntime.Registry.Keybinds);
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

    private static int LogCount(string text) =>
        LogLines.Count(line => line.Contains(text, StringComparison.Ordinal));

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
