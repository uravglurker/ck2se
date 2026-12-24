using System;

namespace Ck2Net.Api
{
    /// <summary>An opaque handle to a province.</summary>
    public readonly partial struct Province : IScopeHandle<Province>
    {
        private readonly Scope _scope;

        internal Province(Scope scope)
        {
            if (scope.Kind != ScopeKind.Province)
                throw new ArgumentException("a Province handle requires a Province scope", nameof(scope));
            _scope = scope;
        }

        static ScopeKind IScopeHandle<Province>.Kind => ScopeKind.Province;

        static Province IScopeHandle<Province>.FromScope(Scope scope) => new Province(scope);

        internal nint RawPointer => _scope.RawPointer;

        internal int RawId => _scope.RawId;

        internal const int kHandMembers = 1;

        /// <summary>The native per-kind entry's province test: a province link carries an id, and the entry checks it against the world's province table.</summary>
        public bool IsValid => _scope.Kind == ScopeKind.Province && _scope.IsValid;

        /// <summary>The province id: the map id the engine's own tables use, which is the value this handle was built from.</summary>
        public int Id => (int)(long)_scope.RawPointer;

        /// <summary>This province's level in one technology, by the technology's script name
        /// (`TECH_CONSTRUCTION`). The engine's own building trigger reads the province's level
        /// array at `+0x110` by the table index (0x140B06930#L54-L58, the /1000 at `#L78`); the
        /// name is resolved in the technology table at load, so a mod's technology is the same
        /// read, not a fixed slot. The harness proves it against a stand-in world; what a game run
        /// settles - docs/ck2net.md names all three - is that the real table's position indexes
        /// `+0x110` the way the trigger does, that a real ruler's `capital` answers this province,
        /// and that a save-written level truncates the same. -1 for an unknown technology, an
        /// empty handle, or no live world.</summary>
        public int TechLevel(string name) => Ck2NetRuntime.ProvinceTechLevel(Id, name);

        /// <summary>`culture` in a province scope: the province's culture object, from the engine's own
        /// getter (0x140930E70, the call the culture trigger makes for a province scope at
        /// 0x140ADDD20#L15-L20). Invalid for an id outside the world's province table, a getter that
        /// answered no valid culture, or no live world.</summary>
        public CultureInstance Culture =>
            Ck2NetRuntime.ProvinceCultureOf(Id, out nint culture)
                ? new CultureInstance(culture)
                : default;

        /// <summary>`religion` in a province scope: the province's faith, from the engine's own getter
        /// (0x140931360, the call the religion trigger makes at 0x140ADF290#L33-L39). Invalid for an id
        /// outside the world's province table, a getter that answered no valid religion, or no live world.</summary>
        public ReligionInstance Religion =>
            Ck2NetRuntime.ProvinceReligionOf(Id, out nint religion, out int id, out nint group)
                ? new ReligionInstance(religion, id, group)
                : default;

        /// <summary>`culture = &lt;character scope&gt;` in a province scope: the province's culture object
        /// against another character's, the comparison the trigger makes (0x140ADDD20#L12-L20). false
        /// for an empty handle, a province with no live culture, or a character with no live culture.</summary>
        public bool SameCultureAs(Character other)
        {
            if (Id <= 0 || other.RawPointer == 0)
                return false;
            return Ck2NetRuntime.ProvinceCultureOf(Id, out nint mine) &&
                   Ck2NetRuntime.CultureOf(other.RawPointer, out nint theirs) &&
                   mine == theirs;
        }

        /// <summary>`religion = &lt;character scope&gt;` in a province scope: the province's religion object
        /// against another character's public faith (0x140ADF290#L12-L39, 0x1401F8E40#L11-L13). false for an
        /// empty handle, a province with no live religion, or a character with no live faith. The trigger
        /// compares the two raw pointers with no IsValid gate on the faith, so it answers true when both
        /// sides are the same absent or invalid object; this member fails closed on either side instead.</summary>
        public bool SameReligionAs(Character other)
        {
            if (Id <= 0 || other.RawPointer == 0)
                return false;
            return Ck2NetRuntime.ProvinceReligionOf(Id, out nint mine, out _, out _) &&
                   Ck2NetRuntime.ReligionOf(other.RawPointer, Ck2NetRuntime.ReligionPublic,
                       out nint theirs, out _, out _) &&
                   mine == theirs;
        }

        /// <summary>Tier 3: the province id.</summary>
        public IntPtr Pointer => _scope.Pointer;

        /// <summary>`save_event_target_as = &lt;name&gt;`: stores this province id in the call's event-target table as the entry's province slot, behind the +0x10 marker. 0x1406D58B0#L68-L73</summary>
        public void SaveAsTarget(EventTarget target)
        {
            ArgumentNullException.ThrowIfNull(target);
            Ck2NetRuntime.SaveEventTarget(RawPointer, target.Name, ScopeKind.Province);
        }

        /// <summary>`add_province_modifier = { name = X duration = Y }`: the province's own add. The engine
        /// resolves the modifier name and pushes it onto the province's modifier list at +0xca8..+0xcb8.
        /// (`has_province_modifier` reads that list, but its body is still an unattributed default arm -
        /// so the link is this effect's write, not a proved trigger round-trip.) `days` is the
        /// duration: the arm's ctor writes 0 when script gives none (0x14054BEF0#L12), and a negative value
        /// selects the engine's no-expiry sentinel (0x1405661E0#L110-L112, 0x140927FD0, 0x140928120#L23-L28,
        /// #L56-L66).</summary>
        public void AddModifier(string? name, int days = -1)
        {
            if (name is null)
                return;
            Ck2NetRuntime.AddProvinceModifier(Id, name, days);
        }

        /// <summary>`remove_province_modifier = X`: the province's own remove, which walks the modifier list at
        /// +0xca8 by the modifier's own name (0x140567960#L56-L58, 0x140927BD0#L29-L37).</summary>
        public void RemoveModifier(string? name)
        {
            if (name is null)
                return;
            Ck2NetRuntime.RemoveProvinceModifier(Id, name);
        }
    }
}
