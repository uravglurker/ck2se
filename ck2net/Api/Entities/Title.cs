using System;

namespace Ck2Net.Api
{
    /// <summary>A landed title's tier, the engine's int at title+0x3f0.</summary>
    public enum TitleRank
    {
        /// <summary>No rank the engine names: an empty title, or a kind outside 1..5.</summary>
        None = 0,
        Barony = 1,
        County = 2,
        Duchy = 3,
        Kingdom = 4,
        Empire = 5,
    }

    /// <summary>An opaque handle to a landed title, call-scoped like every handle: Get wraps a pool record, a scope link a CTitle.</summary>
    public readonly unsafe partial struct Title : IScopeHandle<Title>
    {
        private readonly Scope _scope;

        internal Title(Scope scope)
        {
            if (scope.Kind != ScopeKind.Title)
                throw new ArgumentException("a Title handle requires a Title scope", nameof(scope));
            _scope = scope;
        }

        static ScopeKind IScopeHandle<Title>.Kind => ScopeKind.Title;

        static Title IScopeHandle<Title>.FromScope(Scope scope) => new Title(scope);

        internal nint RawPointer => _scope.RawPointer;

        internal int RawId => _scope.RawId;

        internal const int kHandMembers = 5;

        /// <summary>The title's pool id: the id word it carries - a pool record's +0x18 slot, or a CTitle's +0x3e0 title id. 0x1400CC120#L33-L39</summary>
        public int Id => _scope.Kind == ScopeKind.Title ? _scope.RawId : -1;

        /// <summary>The display name the title's CTitle holds, decoded from the engine's Windows-1252 into UTF-8, whichever object the handle wraps (a record is followed to its +0x30).</summary>
        public string? Name => _scope.Kind == ScopeKind.Title
            ? Ck2NetRuntime.TitleName(RawPointer)
            : null;

        /// <summary>The character who holds the title, as a Character handle whose Id is the holder's own id. 0x140A61850#L1056-L1079</summary>
        public Character Holder
        {
            get
            {
                if (_scope.Kind != ScopeKind.Title)
                    return default;
                nint pointer = Ck2NetRuntime.TitleHolder(RawPointer);
                return pointer == 0 ? default : Ck2NetRuntime.FromPointer(pointer);
            }
        }

        /// <summary>Resolves a title by its pool id, the id Id answers.</summary>
        public static Title Get(int id)
        {
            if (!Ck2NetRuntime.TitleGet(id, out nint pointer))
                return default;
            return new Title(new Scope(pointer, ScopeKind.Title, id));
        }

        /// <summary>`save_event_target_as = &lt;name&gt;`: stores this title in the call's event-target table as the entry's title slot. The engine stores a CTitle, so a pool record from Get saves the same title as a scope link and the read answers that CTitle (same Id). 0x1406D58B0#L88-L103</summary>
        public void SaveAsTarget(EventTarget target)
        {
            ArgumentNullException.ThrowIfNull(target);
            Ck2NetRuntime.SaveEventTarget(RawPointer, target.Name, ScopeKind.Title);
        }

        /// <summary>The engine's own landed-title test: the vtable call at byte offset 0x40 (ck2net/Plugin/ck2net_character.h), through the native per-kind entry.</summary>
        public bool IsValid => _scope.Kind == ScopeKind.Title && _scope.IsValid;

        /// <summary>The tier: Barony..Empire, or None for an empty title.</summary>
        public TitleRank Rank
        {
            get
            {
                int kind = Ck2NetRuntime.Host.TitleRank(_scope.RawPointer);
                return kind >= 0 && kind <= (int)TitleRank.Empire ? (TitleRank)kind : TitleRank.None;
            }
        }

        /// <summary>The county's province id at the CTitle's +0x3e4, or 0 when the title is not a county.</summary>
        public int Province => _scope.Kind == ScopeKind.Title
            ? Ck2NetRuntime.TitleProvince(RawPointer)
            : 0;

        /// <summary>`has_building`: this holding holds the building the name names - a pointer scan of the record's own vector&lt;CBuilding*&gt;. 0x140B04480#L1-L120</summary>
        public bool HasBuilding(string? name)
        {
            if (name is null)
                return false;
            return _scope.Kind == ScopeKind.Title &&
                   Ck2NetRuntime.TitleHasBuilding(RawPointer, name);
        }

        /// <summary>`add_building = <name>` (ABI 118): the holding's building vector gains the
        /// definition, through the settlement writer the effect body calls on the pool record
        /// (0x14056D010#L92). Reads back through `HasBuilding`, the trigger over the same vector.
        /// False for an unknown name and for a building whose holding type is not this title's
        /// (0x14056D010#L80). A non-title handle answers false here where the engine's effect would
        /// assert a landed title and do nothing (0x14056D010#L34-L48).</summary>
        public bool AddBuilding(string? name)
        {
            if (name is null || _scope.Kind != ScopeKind.Title)
                return false;
            return Ck2NetRuntime.TitleAddBuilding(RawPointer, name);
        }

        /// <summary>`remove_building = <name>` (ABI 119): the same vector loses the definition
        /// (0x14056D5F0#L84). True when the writer ran; a name the holding does not have is a no-op
        /// inside the writer, and the vector is what says whether it was there.</summary>
        public bool RemoveBuilding(string? name)
        {
            if (name is null || _scope.Kind != ScopeKind.Title)
                return false;
            return Ck2NetRuntime.TitleRemoveBuilding(RawPointer, name);
        }

        /// <summary>Tier 3: the raw game object - a pool record when Get produced the handle, the CTitle when the walk or a scope link did.</summary>
        public IntPtr Pointer => _scope.Pointer;
    }
}
