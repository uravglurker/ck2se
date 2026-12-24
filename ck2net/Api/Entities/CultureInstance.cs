using System;

namespace Ck2Net.Api
{
    /// <summary>An opaque handle to a live culture: the object a character carries at +0x170, the value of Character.Culture. 0x140461F80#L39-L63</summary>
    public readonly partial struct CultureInstance
    {
        private readonly nint _object;

        internal CultureInstance(nint object_)
        {
            _object = object_;
        }

        internal nint RawPointer => _object;

        internal const int kHandMembers = 1;

        /// <summary>Whether the character carries a culture at all.</summary>
        public bool IsValid => _object != 0;

        /// <summary>The culture's script name, read live off the object - the same name the loader files the definition under.</summary>
        public string Name => Ck2NetRuntime.CultureName(_object);

        /// <summary>Tier 3: the raw game object.</summary>
        public IntPtr Pointer => (IntPtr)_object;
    }
}
