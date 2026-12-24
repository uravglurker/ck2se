namespace Ck2Net.Api
{
    /// <summary>What a resolved scope link produced (docs/ABI.md entry 17).</summary>
    public enum ScopeKind
    {
        None = 0,
        Character = 1,
        Title = 2,
        Province = 3,
        Bloodline = 4,
        /// <summary>The event-target entry's other object or registry slot: `kKindObject`, with no handle type.</summary>
        Object = 5,

    }
}
