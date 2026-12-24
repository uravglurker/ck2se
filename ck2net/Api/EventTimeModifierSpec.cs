using System.Runtime.InteropServices;

namespace Ck2Net.Api
{
    /// <summary>One entry in the array SetEventTimeModifiers receives (ABI entry 53): the engine's own factor store in thousandths (1000 = 1.0x), a reserved word, then the trigger body and its state token; a zero body is unconditional.</summary>
    [StructLayout(LayoutKind.Sequential)]
    internal struct EventTimeModifierSpec
    {
        public int Factor;
        public int Reserved;
        public nint Body;
        public nint State;
    }
}
