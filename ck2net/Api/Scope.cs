using System;

namespace Ck2Net.Api
{
    /// <summary>The erased scope handle: the object a link resolved and the kind its native arm reported.</summary>
    public readonly struct Scope
    {
        private readonly nint _pointer;
        private readonly ScopeKind _kind;
        private readonly int _id;

        internal Scope(nint pointer, ScopeKind kind, int id)
        {
            _pointer = pointer;
            _kind = kind;
            _id = id;
        }

        internal nint RawPointer => _pointer;

        // Read once, inside the call that produced the handle; never on access.
        internal int RawId => _id;

        public ScopeKind Kind => _kind;

        /// <summary>Asks the native per-kind validity entry (ABI entry 22) inside the call that produced the handle.</summary>
        public unsafe bool IsValid
        {
            get
            {
                if (_kind == ScopeKind.None || _pointer == 0)
                    return false;
                return Ck2NetRuntime.Host.IsValidScope(_pointer, (int)_kind) != 0;
            }
        }

        /// <summary>Tier 3: the raw game object, or a province or bloodline id as a value.</summary>
        public IntPtr Pointer => (IntPtr)_pointer;
    }
}
