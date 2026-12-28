using System;
using System.Collections.Generic;

namespace Ck2Net.Api
{
    /// <summary>Per-mod keybind surface: action list, chord overrides, capture and custom actions.</summary>
    public sealed class KeybindApi
    {
        private readonly object _logGate = new();
        private readonly HashSet<string> _logged = new(StringComparer.Ordinal);
        private volatile string? _lastError;

        internal KeybindApi(string modId)
        {
            ModId = modId ?? string.Empty;
        }

        public string ModId { get; }

        /// <summary>False while CK2KEYBIND is absent or not loaded; the game keeps running.</summary>
        public bool Available => KeybindBackend.Current.Available;

        /// <summary>The last refusal text, or the native error.</summary>
        public string? LastError => _lastError ?? KeybindBackend.Current.LastError;

        /// <summary>The reserved menu toggle chord, for example <c>F10</c>; empty when unavailable.</summary>
        public string ToggleChord => KeybindBackend.Current.ToggleChord;

        /// <summary>Snapshot of every action row, refreshed after each successful change and after a native config reload.</summary>
        public IReadOnlyList<KeybindAction> Actions => KeybindBackend.Current.Actions;

        /// <summary>Forwards to the native menu-open flag that gates key suppression and capture.</summary>
        public bool MenuOpen
        {
            get => KeybindBackend.Current.MenuOpen;
            set
            {
                _lastError = null;
                KeybindBackend.Current.MenuOpen = value;
            }
        }

        /// <summary>Raised on the game thread, queued to the next pump tick; do not call the keybind API inline from it.</summary>
        public event Action? ToggleRequested
        {
            add => KeybindBackend.ToggleRequested += value;
            remove => KeybindBackend.ToggleRequested -= value;
        }

        /// <summary>Raised on the game thread, queued to the next pump tick. The result is not applied automatically.</summary>
        public event Action<KeybindCapture>? CaptureCompleted
        {
            add => KeybindBackend.CaptureCompleted += value;
            remove => KeybindBackend.CaptureCompleted -= value;
        }

        /// <summary>Raised on the game thread after a successful chord or action change or a native config reload.</summary>
        public event Action? BindingsChanged
        {
            add => KeybindBackend.BindingsChanged += value;
            remove => KeybindBackend.BindingsChanged -= value;
        }

        /// <summary>Sets an override; <c>""</c> binds unbound and the default chord clears the override.</summary>
        public KeybindResult SetChord(string actionId, string chord)
        {
            _lastError = null;
            return KeybindBackend.Current.SetChord(actionId, chord);
        }

        /// <summary>Removes the override so the action returns to its default.</summary>
        public KeybindResult ResetChord(string actionId)
        {
            _lastError = null;
            return KeybindBackend.Current.ResetChord(actionId);
        }

        /// <summary>Clears every override; the toggle chord is unchanged.</summary>
        public KeybindResult ResetAll()
        {
            _lastError = null;
            return KeybindBackend.Current.ResetAll();
        }

        /// <summary>Arms native chord capture; the menu must be open.</summary>
        public KeybindResult BeginCapture(string actionId)
        {
            _lastError = null;
            return KeybindBackend.Current.BeginCapture(actionId);
        }

        /// <summary>Cancels an armed capture; the Cancelled result arrives through <see cref="CaptureCompleted"/>.</summary>
        public void CancelCapture()
        {
            _lastError = null;
            KeybindBackend.Current.CancelCapture();
        }

        /// <summary>Registers a mod action during <c>Configure</c>; null on refusal with one log line and <see cref="LastError"/>.</summary>
        public KeybindActionHandle? RegisterAction(string id, string label, string defaultChord, Action handler)
        {
            ArgumentNullException.ThrowIfNull(id);
            if (id.Length == 0)
                throw new ArgumentNullException(nameof(id));
            ArgumentNullException.ThrowIfNull(handler);

            string labelText = label ?? string.Empty;
            string chordText = defaultChord ?? string.Empty;
            _lastError = null;
            if (!IsConfiguring)
            {
                const string outside = "keybind actions can be registered only inside a mod's Configure";
                _lastError = outside;
                Refuse(id, outside);
                return null;
            }

            IKeybindBackend backend = KeybindBackend.Current;
            KeybindResult result = backend.RegisterAction(ModId, id, labelText, chordText);
            if (result == KeybindResult.Ok)
            {
                KeybindBackend.RegisterHandler(ModId, id, handler);
                return new KeybindActionHandle(id);
            }

            string error = backend.LastError ?? string.Empty;
            if (error.Length == 0)
                error = "the keybind action was refused (" + result + ")";
            _lastError = error;
            Refuse(id, error);
            return null;
        }

        internal bool IsConfiguring
        {
            get
            {
                string current = Ck2NetRuntime.CurrentModId;
                return current.Length != 0 && string.Equals(current, ModId, StringComparison.Ordinal);
            }
        }

        private void Refuse(string id, string reason)
        {
            string key = id + "|" + reason;
            bool first;
            lock (_logGate)
                first = _logged.Add(key);
            if (first)
            {
                Ck2NetRuntime.WriteWarning("ck2net: keybind: mod '" + ModId + "': action '" + id +
                    "' refused: " + reason);
            }
        }
    }
}
