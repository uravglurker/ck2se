using System;

namespace Ck2Net.Api
{
    /// <summary>An opaque handle to a live religion: the object a character carries at +0x168 (the public faith) or on its record at +0xd0c (the secret and true faiths). 0x140991270#L14-L17</summary>
    public readonly partial struct ReligionInstance
    {
        private readonly nint _object;
        private readonly int _id;
        private readonly nint _group;

        internal ReligionInstance(nint object_, int id, nint group)
        {
            _object = object_;
            _id = id;
            _group = group;
        }

        internal nint RawPointer => _object;

        internal const int kHandMembers = 3;

        /// <summary>Whether the character carries this religion at all.</summary>
        public bool IsValid => _object != 0;

        /// <summary>The registry ordinal: a stable id a body can compare and log across calls. -1 when the registry's own list does not hold this object at the index the object claims.</summary>
        public int Id => _object != 0 ? _id : -1;

        /// <summary>The religion's script name, read live off the object (the std::string at +0x1e8) - the same name the loader files the definition under.</summary>
        public string Name => Ck2NetRuntime.ReligionName(_object, Ck2NetRuntime.ReligionNameOfReligion);

        /// <summary>The group this faith belongs to: the object at religion+0x2f8, read in the same native call that produced the handle. 0x140ADF930#L22-L25</summary>
        public ReligionGroupInstance Group =>
            _group != 0 ? new ReligionGroupInstance(_group) : default;

        /// <summary>Tier 3: the raw game object.</summary>
        public IntPtr Pointer => (IntPtr)_object;
    }
}
