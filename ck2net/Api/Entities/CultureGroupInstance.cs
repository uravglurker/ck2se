using System;

namespace Ck2Net.Api
{
    /// <summary>An opaque handle to a live culture group: the object a culture carries at culture+0x128. 0x140ADED30#L27</summary>
    public readonly struct CultureGroupInstance
    {
        private readonly nint _object;

        internal CultureGroupInstance(nint object_) => _object = object_;

        internal nint RawPointer => _object;

        /// <summary>A non-null group. 0x140ADED30#L19-L21</summary>
        public bool IsValid => _object != 0;

        /// <summary>The group's script name, e.g. north_germanic - the value the culture_group = name test on the right-hand side resolves to this object through.</summary>
        public string Name => Ck2NetRuntime.CultureGroupName(_object);

        /// <summary>Tier 3: the raw game object.</summary>
        public IntPtr Pointer => (IntPtr)_object;
    }
}
