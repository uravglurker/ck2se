namespace Ck2Net.Api
{
    /// <summary>Result of a keybind change or capture request; ordinals match the CK2KEYBIND ABI.</summary>
    public enum KeybindResult
    {
        Ok = 0,
        InvalidChord = 1,
        NotFound = 2,
        Reserved = 3,
        CaptureBusy = 4,
        Unavailable = 5,
        Duplicate = 6,
        NotAllowed = 7,
        Full = 8,
        Error = 9,
    }
}
