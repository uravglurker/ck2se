using System;

namespace Ck2Net.Api
{
    /// <summary>An opaque handle to a live religion group: the object at religion+0x2f8.</summary>
    public readonly struct ReligionGroupInstance
    {
        private readonly nint _object;

        internal ReligionGroupInstance(nint object_) => _object = object_;

        internal nint RawPointer => _object;

        /// <summary>A non-null group.</summary>
        public bool IsValid => _object != 0;

        /// <summary>The group's script name (the std::string at +0x28, where its ctor copies it and where the registry's own finder compares it), e.g. christian.</summary>
        public string Name => Ck2NetRuntime.ReligionName(_object, Ck2NetRuntime.ReligionNameOfGroup);

        /// <summary>Tier 3: the raw game object.</summary>
        public IntPtr Pointer => (IntPtr)_object;
    }
}
