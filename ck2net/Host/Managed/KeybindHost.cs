using System;
using System.Collections.Generic;
using Ck2Net.Api;

namespace Ck2Net.Host
{
    /// <summary>Attaches the CK2KEYBIND bridge (or a host-origin unavailable backend) during host startup.</summary>
    internal static class KeybindHost
    {
        internal static void Attach()
        {
            if (NativeKeybindBackend.TryCreate(out NativeKeybindBackend? backend, out string error))
            {
                KeybindBackend.Attach(backend!);
                ModLoader.Log(0, "ck2net: keybind: CK2KEYBIND bridge attached (ABI 1)");
                return;
            }

            KeybindBackend.Attach(new HostUnavailableKeybindBackend(error));
            ModLoader.Log(1, $"ck2net: keybind: {error}; keybinds are unavailable");
        }
    }

    /// <summary>Reports one recorded error while the native keybind plugin is absent or rejected.</summary>
    internal sealed class HostUnavailableKeybindBackend : IKeybindBackend
    {
        private readonly string _error;

        internal HostUnavailableKeybindBackend(string error)
        {
            _error = string.IsNullOrEmpty(error) ? "the keybind runtime is not available" : error;
        }

        public bool Available => false;

        public string? LastError => _error;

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
}
