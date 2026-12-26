using System.Collections.Generic;

namespace Ck2Net.Api
{
    /// <summary>The host/native seam behind the managed keybind surface. The host attaches it during startup;
    /// native calls run on the game thread and native callbacks are queued to the next pump tick.</summary>
    internal interface IKeybindBackend
    {
        bool Available { get; }

        string? LastError { get; }

        string ToggleChord { get; }

        IReadOnlyList<KeybindAction> Actions { get; }

        bool MenuOpen { get; set; }

        KeybindResult SetChord(string? actionId, string? chord);

        KeybindResult ResetChord(string? actionId);

        KeybindResult ResetAll();

        KeybindResult BeginCapture(string? actionId);

        void CancelCapture();

        KeybindResult RegisterAction(string modId, string id, string label, string defaultChord);
    }
}
