using Ck2Net.Api;
using CK2Options.Keybindings;

namespace CK2Options
{
    /// <summary>The one class the host configures.</summary>
    [Ck2NetMod("ck2options")]
    public sealed class CK2OptionsMod : Ck2NetMod
    {
        private KeybindService? _service;

        public override void Configure(ICk2Net net)
        {
            _service = new KeybindService(net);
        }
    }
}
