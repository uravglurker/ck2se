namespace Ck2Net.Api
{
    /// <summary>A handle type the event-target read can answer: Character, Title or Province.</summary>
    public interface IScopeHandle<TSelf> where TSelf : struct, IScopeHandle<TSelf>
    {
        /// <summary>The ScopeKind a handle of this type carries.</summary>
        static abstract ScopeKind Kind { get; }

        /// <summary>The handle for a scope of that kind. Implemented explicitly so a caller cannot build one from another kind's scope.</summary>
        static abstract TSelf FromScope(Scope scope);
    }
}
