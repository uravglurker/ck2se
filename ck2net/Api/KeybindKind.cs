namespace Ck2Net.Api
{
    /// <summary>What triggers a keybind action; ordinals match the CK2KEYBIND ABI.</summary>
    public enum KeybindKind
    {
        Gui = 0,
        EngineHold = 1,
        EngineTap = 2,
        Mod = 3,
    }
}
