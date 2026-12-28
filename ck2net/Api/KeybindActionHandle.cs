namespace Ck2Net.Api
{
    /// <summary>An accepted custom keybind action; valid for the process, there is no unregister.</summary>
    public sealed class KeybindActionHandle
    {
        internal KeybindActionHandle(string id)
        {
            Id = id;
        }

        public string Id { get; }
    }
}
