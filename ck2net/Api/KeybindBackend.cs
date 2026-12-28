using System;
using System.Collections.Generic;
using System.Threading;

namespace Ck2Net.Api
{
    /// <summary>Attachment point, event dispatch and custom action handler registry for the keybind backend seam.</summary>
    internal static class KeybindBackend
    {
        private sealed class UnavailableBackend : IKeybindBackend
        {
            internal static readonly UnavailableBackend Instance = new();

            public bool Available => false;

            public string? LastError => "the keybind runtime is not available";

            public string ToggleChord => string.Empty;

            public IReadOnlyList<KeybindAction> Actions => Array.Empty<KeybindAction>();

            public bool MenuOpen
            {
                get => false;
                set { }
            }

            public KeybindResult SetChord(string? actionId, string? chord) => KeybindResult.Unavailable;

            public KeybindResult ResetChord(string? actionId) => KeybindResult.Unavailable;

            public KeybindResult ResetAll() => KeybindResult.Unavailable;

            public KeybindResult BeginCapture(string? actionId) => KeybindResult.Unavailable;

            public void CancelCapture() { }

            public KeybindResult RegisterAction(string modId, string id, string label, string defaultChord) =>
                KeybindResult.Unavailable;
        }

        private sealed class HandlerEntry
        {
            internal HandlerEntry(string modId, Action handler)
            {
                ModId = modId;
                Handler = handler;
            }

            internal string ModId { get; }

            internal Action Handler { get; }
        }

        private static readonly object Gate = new();
        private static readonly object HandlerGate = new();
        private static readonly object LogGate = new();
        private static readonly Dictionary<string, HandlerEntry> Handlers = new(StringComparer.Ordinal);
        private static readonly HashSet<string> Logged = new(StringComparer.Ordinal);
        private static IKeybindBackend _current = UnavailableBackend.Instance;
        private static Action? _toggleRequested;
        private static Action<KeybindCapture>? _captureCompleted;
        private static Action? _bindingsChanged;

        internal static IKeybindBackend Current => Volatile.Read(ref _current);

        internal static void Attach(IKeybindBackend backend)
        {
            ArgumentNullException.ThrowIfNull(backend);
            Volatile.Write(ref _current, backend);
        }

        internal static void Reset()
        {
            Volatile.Write(ref _current, UnavailableBackend.Instance);
            lock (HandlerGate)
                Handlers.Clear();
            lock (Gate)
            {
                _toggleRequested = null;
                _captureCompleted = null;
                _bindingsChanged = null;
            }
            lock (LogGate)
                Logged.Clear();
        }

        internal static event Action? ToggleRequested
        {
            add
            {
                lock (Gate)
                    _toggleRequested += value;
            }
            remove
            {
                lock (Gate)
                    _toggleRequested -= value;
            }
        }

        internal static event Action<KeybindCapture>? CaptureCompleted
        {
            add
            {
                lock (Gate)
                    _captureCompleted += value;
            }
            remove
            {
                lock (Gate)
                    _captureCompleted -= value;
            }
        }

        internal static event Action? BindingsChanged
        {
            add
            {
                lock (Gate)
                    _bindingsChanged += value;
            }
            remove
            {
                lock (Gate)
                    _bindingsChanged -= value;
            }
        }

        internal static void RegisterHandler(string modId, string id, Action handler)
        {
            lock (HandlerGate)
            {
                if (Handlers.ContainsKey(id))
                    return;
                Handlers[id] = new HandlerEntry(modId, handler);
            }
        }

        internal static void NotifyToggleRequested()
        {
            Delegate? handlers;
            lock (Gate)
                handlers = _toggleRequested;
            Raise(handlers, "ToggleRequested", handler => ((Action)handler)());
        }

        internal static void NotifyCaptureCompleted(KeybindCapture capture)
        {
            Delegate? handlers;
            lock (Gate)
                handlers = _captureCompleted;
            Raise(handlers, "CaptureCompleted", handler => ((Action<KeybindCapture>)handler)(capture));
        }

        internal static void NotifyBindingsChanged()
        {
            Delegate? handlers;
            lock (Gate)
                handlers = _bindingsChanged;
            Raise(handlers, "BindingsChanged", handler => ((Action)handler)());
        }

        internal static void NotifyActionTriggered(string actionId)
        {
            HandlerEntry? entry;
            lock (HandlerGate)
                Handlers.TryGetValue(actionId, out entry);
            if (entry is null)
            {
                LogOnce("missing-handler:" + actionId,
                    "ck2net: keybind: action '" + actionId + "' triggered with no registered handler");
                return;
            }
            try
            {
                entry.Handler();
            }
            catch (Exception exception)
            {
                LogOnce("handler-threw:" + actionId, "ck2net: keybind: handler for '" + actionId +
                    "' threw " + exception.GetType().Name + ": " + exception.Message);
            }
        }

        private static void Raise(Delegate? handlers, string eventName, Action<Delegate> invoke)
        {
            if (handlers is null)
                return;
            foreach (Delegate entry in handlers.GetInvocationList())
            {
                try
                {
                    invoke(entry);
                }
                catch (Exception exception)
                {
                    LogOnce("event-threw:" + eventName, "ck2net: keybind: " + eventName +
                        " handler threw " + exception.GetType().Name + ": " + exception.Message);
                }
            }
        }

        internal static void LogOnce(string key, string message)
        {
            lock (LogGate)
            {
                if (!Logged.Add(key))
                    return;
            }
            Ck2NetRuntime.WriteWarning(message);
        }
    }
}
