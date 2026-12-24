using System;

namespace Ck2Net.Api
{
    /// <summary>An opaque handle to a runtime bloodline: the value a bloodline link carries.</summary>
    public readonly struct BloodlineInstance
    {
        private readonly Scope _scope;

        internal BloodlineInstance(Scope scope) => _scope = scope;

        /// <summary>Asks the native per-kind entry.</summary>
        public bool IsValid => _scope.Kind == ScopeKind.Bloodline && _scope.IsValid;

        /// <summary>Tier 3: the bloodline id.</summary>
        public IntPtr Pointer => _scope.Pointer;
    }
}
