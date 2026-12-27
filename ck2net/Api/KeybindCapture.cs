namespace Ck2Net.Api
{
    /// <summary>How a native chord capture ended; ordinals match the CK2KEYBIND ABI.</summary>
    public enum KeybindCaptureResult
    {
        Chosen = 0,
        Cancelled = 1,
        Invalid = 2,
    }

    /// <summary>One completed chord capture: the chord is never applied automatically, call <see cref="KeybindApi.SetChord"/>.</summary>
    public sealed class KeybindCapture
    {
        internal KeybindCapture(string actionId, string chord, KeybindCaptureResult result)
        {
            ActionId = actionId ?? string.Empty;
            Chord = chord ?? string.Empty;
            Result = result;
        }

        /// <summary>The action id the capture was armed for.</summary>
        public string ActionId { get; }

        /// <summary>The canonical chord, empty on cancel or invalid.</summary>
        public string Chord { get; }

        public KeybindCaptureResult Result { get; }
    }
}
