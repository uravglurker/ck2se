namespace Ck2Net.Api
{
    /// <summary>The world's own flag store, the store script reaches with `has_global_flag`, `set_global_flag` and `clr_global_flag`. Game-thread only, like the character flag members.</summary>
    public static class GlobalFlags
    {
        /// <summary>`has_global_flag`: true when the bare name is in the world's flag store. Probes the flag intern table without inserting, so an unknown name is false and stays absent; null or empty is false with no line, and an unresolved world or unreadable store is false with one line.</summary>
        public static bool Has(string? name) => Ck2NetRuntime.HasGlobalFlag(name) != 0;

        /// <summary>`set_global_flag`: interns the bare name (inserting on a miss) and sets it in the world's flag store, stamping or refreshing its date. Null or empty writes nothing with no line; an unresolved world or unreadable store writes nothing with one line.</summary>
        public static void Set(string name) => Ck2NetRuntime.SetGlobalFlag(name);

        /// <summary>`clr_global_flag`: clears the bare name from the world's flag store, probing the intern table only; an unknown name is a no-op and interns nothing. Null or empty writes nothing with no line; an unresolved world or unreadable store writes nothing with one line.</summary>
        public static void Clear(string name) => Ck2NetRuntime.ClearGlobalFlag(name);
    }
}
