using System.Runtime.InteropServices;

namespace Ck2Net.Api
{
    /// <summary>One option in the array RegisterEvent receives: the text key, the managed effect body and its state token, then the managed trigger body and its state token.</summary>
    [StructLayout(LayoutKind.Sequential)]
    internal struct EventOptionSpec
    {
        public nint Text;
        public nint Body;
        public nint State;
        public nint TriggerBody;
        public nint TriggerState;
    }
}
