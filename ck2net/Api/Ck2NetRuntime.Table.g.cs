// GENERATED FILE - do not edit. Regenerate with: dotnet tools/Ck2se/Tools/bin/Release/net10.0/Ck2se.Tools.dll gen-abi
//
// Source: ck2net/gen/abi.csv
//   sha256 31c15c095b5597fb89b33bc7e059f099908d419a0243c2596d1b6d34da9c8d35; 229 table words, ABI version 115, 1832 bytes on x64.

using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

namespace Ck2Net.Api
{
    internal static unsafe partial class Ck2NetRuntime
    {
        internal const int Version = 115;

        internal const int TableWords = 229;

        internal const int TableBytes = 1832;

        internal const int EntryCount = 228;

        /// <summary>The host's function table. Append, never insert or reorder.</summary>
        [StructLayout(LayoutKind.Sequential)]
        internal partial struct Table
        {
            // Version: Must equal Ck2NetHost_Version, the highest version any row in abi.csv was appended at; the host refuses any other table version.
            public int Version;
            // RegisterTrigger: Registers a named script trigger over the engine's key table; refuses a duplicate, full table, illegal key, unsupported value kind or Configure outside a mod, keeping neither body nor state, and a duplicate name is free again next Configure.
            public delegate* unmanaged[Cdecl]<nint, int, nint, nint, byte> RegisterTrigger;
            // RegisterEffect: The effect half of RegisterTrigger with the same answer and release on 0; an effect whose factory detour did not install is refused the same way.
            public delegate* unmanaged[Cdecl]<nint, int, nint, nint, byte> RegisterEffect;
            // GetId: Returns the character's id word or 0 for an empty handle.
            public delegate* unmanaged[Cdecl]<nint, int> GetId;
            // IsValid: Reads the character's validity bit and refuses the null singleton and destroyed objects.
            public delegate* unmanaged[Cdecl]<nint, byte> IsValid;
            // GetAge: Reads the character's age field.
            public delegate* unmanaged[Cdecl]<nint, int> GetAge;
            // GetPiety: Reads the character's piety raw int32 thousandths.
            public delegate* unmanaged[Cdecl]<nint, int> GetPiety;
            // GetWealth: Reads the raw Q15 treasury at record+0x1b4; the managed member divides by 0x8000 so 12.5 gold is 409600 (0x1407FF400#L95-L98).
            public delegate* unmanaged[Cdecl]<nint, long> GetWealth;
            // GetPrestige: Reads the character's prestige raw int32 thousandths.
            public delegate* unmanaged[Cdecl]<nint, int> GetPrestige;
            // IsLanded: Calls the engine's primary-title check.
            public delegate* unmanaged[Cdecl]<nint, byte> IsLanded;
            // InCommand: Calls the engine's command check.
            public delegate* unmanaged[Cdecl]<nint, byte> InCommand;
            // HasTrait: Scans the character's trait vector for the named trait.
            public delegate* unmanaged[Cdecl]<nint, nint, byte> HasTrait;
            // HasFlag: Probes the flag intern table without inserting.
            public delegate* unmanaged[Cdecl]<nint, nint, byte> HasFlag;
            // HasVariable: Probes the engine's variable store for the name without inserting.
            public delegate* unmanaged[Cdecl]<nint, nint, byte> HasVariable;
            // GetVariable: Reads the engine's variable store; 0 answers for an absent name so HasVariable is the only way to tell 0 from unset.
            public delegate* unmanaged[Cdecl]<nint, nint, int> GetVariable;
            // AddVariable: Adds a delta to the engine's variable store (current + delta, 0 when absent), wrapping on overflow like change_variable and stamping no date; a stored value of 0 is not persisted.
            public delegate* unmanaged[Cdecl]<nint, nint, int, void> AddVariable;
            // SetVariable: Stores a value in the engine's variable store; a stored value of 0 is not persisted.
            public delegate* unmanaged[Cdecl]<nint, nint, int, void> SetVariable;
            // AddTrait: Adds the named trait through the engine's own trait add body (FUN_1401E8E50, 0x59D810#L165).
            public delegate* unmanaged[Cdecl]<nint, nint, void> AddTrait;
            // SetFlag: Interns the named flag and sets it; HasFlag and ClearFlag only probe the intern table.
            public delegate* unmanaged[Cdecl]<nint, nint, void> SetFlag;
            // SetWealth: Takes gold and adds the nearest whole Q15 step through the engine's income mutation (0x14024BAA0); equal doubles call nothing, a sub-half-step delta still calls once with 0, and the player's money_in observer is not bumped.
            public delegate* unmanaged[Cdecl]<nint, double, void> SetWealth;
            // OpinionOf: Runs the engine opinion body 0x1404124C0 over the pair the opinion trigger compares (0x140AF9870#L122-L123), clamped -100..100 and 100 for self; INT_MIN when either handle is not live.
            public delegate* unmanaged[Cdecl]<nint, nint, int> OpinionOf;
            // Random: The plugin's counted random answer in the requested half-open range.
            public delegate* unmanaged[Cdecl]<nint, int, int, int> Random;
            // Check: Builds and evaluates one script trigger text through the engine's parser.
            public delegate* unmanaged[Cdecl]<nint, nint, byte> Check;
            // Do: Builds and runs one script effect text through the engine's parser.
            public delegate* unmanaged[Cdecl]<nint, nint, void> Do;
            // Root: Returns the scope-stack ROOT at context+0xb0 (produced character at +0x48); valid only for the call.
            public delegate* unmanaged[Cdecl]<nint, nint> Root;
            // From: Returns the event-chain FROM at context+0xb8; empty at the self-link and with no context.
            public delegate* unmanaged[Cdecl]<nint, nint> From;
            // Prev: Returns the scope-stack PREV at context+0xc0; empty at the self-link and with no context.
            public delegate* unmanaged[Cdecl]<nint, nint> Prev;
            // Log: Writes one UTF-8 log line to the host's logger; level 0 info, 1 warning, 2 error, the text may be null and is not nul-terminated.
            public delegate* unmanaged[Cdecl]<int, byte*, int, void> Log;
            // RegisterDecision: Builds a plain decisions-section definition from its bodies; a null body omits that slot and the name is recorded only on 1.
            public delegate* unmanaged[Cdecl]<nint, nint, nint, nint, nint, nint, nint, byte> RegisterDecision;
            // RegisterEvent: Builds an event from title/description keys, optional trigger and option specs (40-byte {text, body, state, triggerBody, triggerState}); refuses blockers with one line and files the mod's id block above parsed entries. Native slot kept for a host that calls the table directly; the managed Api no longer calls it, because managed events register through RegisterEventNamespace and RegisterEventAt with a namespace range.
            public delegate* unmanaged[Cdecl]<nint, nint, nint, nint, nint, int, nint, int, byte> RegisterEvent;
            // FireEvent: Resolves the event name through the engine id table then this build's records and fires it in the receiver's scope with ROOT=receiver, FROM=firing body base and PREV=fired event; outside a body, unknown name or null scope is one log line and no fire.
            public delegate* unmanaged[Cdecl]<nint, nint, byte> FireEvent;
            // ScopeLink: Navigates one script key in one scope and writes the target pointer and kind; outs are cleared on entry, a fault answers 0, and each refusal is one log line per (key, reason).
            public delegate* unmanaged[Cdecl]<nint, nint, nint, nint, int> ScopeLink;
            // ClearFlag: Clears the named flag (`clr_character_flag`) by probing the intern table only; SetFlag is the one entry that interns.
            public delegate* unmanaged[Cdecl]<nint, nint, void> ClearFlag;
            // ContainerCount: Reads the live element count of a container (0 Titles, 1 Vassals, 2 Children, 3 Courtiers, 4 DemesneProvinces, 5 Siblings, 6 DynastyMembers, 7 RealmCharacters, 8 CourtiersOrVassals), re-reading its {begin, end} pair each call.
            public delegate* unmanaged[Cdecl]<nint, int, int> ContainerCount;
            // ContainerStep: Returns the element at an index in a container, writing the pointer only when 0 <= index < count; each MoveNext re-reads the live bounds so a mutation mid-walk cannot read a freed buffer.
            public delegate* unmanaged[Cdecl]<nint, int, int, nint, int> ContainerStep;
            // TitleRank: Reads the CTitle tier at +0x3f0 and accepts either title shape; 1/2 are proved and 3-5 inferred from the engine's ladder, and the capture currently answers 1 for every CTitle.
            public delegate* unmanaged[Cdecl]<nint, int> TitleRank;
            // IsValidScope: Tests a handle by kind: 1 the +0x1e9 validity bit, 2 the resolved CTitle vtable call at byte 0x40, 3 the world's province table slot, 4 not performed yet, and 6 the dynasty vtable call at byte 0x48 with the engine's gate first.
            public delegate* unmanaged[Cdecl]<nint, int, byte> IsValidScope;
            // BaseRead: Descriptor-driven read of one Base member; host compares member, then row.entity, then the row's witness (a CK2AL id) and refuses -1 on any mismatch, so an offset never reaches the engine before its witness resolved.
            public delegate* unmanaged[Cdecl]<nint, int, int, int, long*, int> BaseRead;
            // BaseWrite: Descriptor-driven write of one Base member after the same row checks; raw walks the path and stores the row's width, call passes the object with setSig 0..3, and set=refuse rows write nothing.
            public delegate* unmanaged[Cdecl]<nint, int, int, int, long, int> BaseWrite;
            // GetLearning: Computes learning from base +0x1e5 plus record aggregate or trait walk (record+0x7a0/1000 with negative penalty at +0x8a4) without an engine call (0x140B0CBA0#L31-L117).
            public delegate* unmanaged[Cdecl]<nint, int> GetLearning;
            // GetMartial: Computes martial from base +0x1e2 plus record+0x790/1000 and penalty +0x894 or trait walk (0x140B0B0E0#L31-L117).
            public delegate* unmanaged[Cdecl]<nint, int> GetMartial;
            // GetTier: Returns the rank of the top title: the realm's first held title else the character's own first at +0x70..+0x78, then the tier at title+0x3f0 (0x140B2D550#L15-L36).
            public delegate* unmanaged[Cdecl]<nint, int> GetTier;
            // HasLaw: Resolves the law name in the law registry then scans the realm top title's law vector at +0x590..+0x598; unknown name is 0 with one line, no realm answers 0.
            public delegate* unmanaged[Cdecl]<nint, nint, byte> HasLaw;
            // TraitSet: Returns the trait count and writes the trait id at index (outId starts -1), so a negative index is the count-only form; both pointers are re-read each call.
            public delegate* unmanaged[Cdecl]<nint, int, int*, int> TraitSet;
            // RemoveTrait: Removes the named trait through the engine's erase body FUN_1401E93B0 with argument 1, the branch that recomputes (#L213-L225).
            public delegate* unmanaged[Cdecl]<nint, nint, void> RemoveTrait;
            // ReligionOf: Reads religion kind 0 public at character+0x168, 1 secret at record+0xd0c, 2 true falling back to public; writes ordinal (+0x100 or -1), object and group (+0x2f8) and clears outputs first.
            public delegate* unmanaged[Cdecl]<nint, int, int*, nint*, nint*, int> ReligionOf;
            // ReligionName: Writes the object's script name into the buffer and nul-terminates it; kind 0 religion at +0x1e8, 1 group at +0x28, 2 culture group at +0x58, with size and capacity clamped.
            public delegate* unmanaged[Cdecl]<nint, int, byte*, int, int> ReligionName;
            // ReligionNamed: Resolves a religion (kind 0), group (1) or culture group (2) by name through the engine finders; fills *outObject only on 1 and clears it on miss.
            public delegate* unmanaged[Cdecl]<nint, int, nint*, int> ReligionNamed;
            // CultureOf: Writes *outObject = character+0x170 when its own IsValid passes; 0 for an empty character, null field or the no-culture singleton, clearing the output first.
            public delegate* unmanaged[Cdecl]<nint, nint*, int> CultureOf;
            // CultureName: Writes the culture's script name from the std::string at +0xc0, clamped to capacity and buffer; -1 for a null object, null buffer, non-positive capacity or fault.
            public delegate* unmanaged[Cdecl]<nint, byte*, int, int> CultureName;
            // CultureNamed: Resolves a culture by name through FUN_140461F80; fills *outObject only on 1 and refuses the no-culture singleton with one line.
            public delegate* unmanaged[Cdecl]<nint, nint*, int> CultureNamed;
            // TitleGet: Resolves a title pool slot to its record pointer; 0 for negative/past-end/unallocated/free/non-back-pointing ids with one line per distinct id (first 16 named).
            public delegate* unmanaged[Cdecl]<int, nint*, int> TitleGet;
            // TitleName: Writes the CTitle name at +0x10 decoded from Windows-1252 to UTF-8 after resolving either title shape; refuses the empty-title singleton, undefined bytes and a bad string layout.
            public delegate* unmanaged[Cdecl]<nint, byte*, int, int> TitleName;
            // TitleId: Returns the object's own id word masked to 24 bits (record +0x18 or CTitle +0x3e0) checked against the pool block/slot and owning entry; accepts either title shape and names a foreign pointer once.
            public delegate* unmanaged[Cdecl]<nint, int> TitleId;
            // HasModifier: Answers 1 when the character's modifier list holds an entry whose +0x10 is the resolved definition; 0 for an empty character, no record, unknown name (one line) or an unheld modifier.
            public delegate* unmanaged[Cdecl]<nint, nint, byte> HasModifier;
            // AddModifier: Resolves the name then calls FUN_1401B8160 with days (0 or less sent as -1), hidden, inherit/stacking 0; unlike script, days=0 reads as today rather than expires now.
            public delegate* unmanaged[Cdecl]<nint, nint, int, byte, byte> AddModifier;
            // RemoveModifier: Calls FUN_1401B8410 with the resolved definition to swap-remove every entry of that definition; 1 when the character no longer holds it, so never-held is 1.
            public delegate* unmanaged[Cdecl]<nint, nint, byte> RemoveModifier;
            // RemoveModifiers: Walks the live modifier list and calls FUN_1401B8410 once per distinct definition; 1 only when the list is empty at the end, 0 when a remove did not shrink it.
            public delegate* unmanaged[Cdecl]<nint, byte> RemoveModifiers;
            // DeclareContent: Records one content definition at Configure for application after the content append window, with deterministic mod order and a 48-byte Ck2NetContentField[]; refuses unknown/inferred fields and missing kind ids with one line each.
            public delegate* unmanaged[Cdecl]<nint, nint, nint, int, int, nint, int, int> DeclareContent;
            // TitleHolder: Returns the pointer at the CTitle's +0x498 after resolving either title shape; null for a null/no-title/unheld/foreign object, and a dead holder is still answered for the handle's validity test to refuse.
            public delegate* unmanaged[Cdecl]<nint, nint> TitleHolder;
            // TraitNamed: Resolves the trait name through FUN_1406E9390 and its IsValid at vtable +0xe8, writing the id at trait+0xe8c and the object; 0 with outId -1 and outObject null on miss.
            public delegate* unmanaged[Cdecl]<nint, int*, nint*, int> TraitNamed;
            // HasTraitId: Scans the character's {begin, end} trait pair at +0x150..+0x158 for the low 16 bits with no registry read; 0 for an empty character, negative id or absent id.
            public delegate* unmanaged[Cdecl]<nint, int, byte> HasTraitId;
            // ReligionId: Returns the ordinal at religion+0x100 only when the registry list holds this pointer there (0x1406E8990#L18-L27); -1 otherwise, and a culture has no ordinal.
            public delegate* unmanaged[Cdecl]<nint, int> ReligionId;
            // WorldSourceCount: Returns the id count of a world source (0 characters at world+0x100, 1 provinces at world+0x278) with one array per game day cached across a load epoch; a second scan by the same caller in a day logs one line.
            public delegate* unmanaged[Cdecl]<int, nint, int> WorldSourceCount;
            // WorldSourceStep: Returns the world source count and writes the id at index when in range, clearing *outId to -1 first; a negative index with a null outId is the count-only form.
            public delegate* unmanaged[Cdecl]<int, int, int*, int> WorldSourceStep;
            // CharacterById: Resolves a character id through the engine's by-id registry on the game thread with no body context (0x1406e8480 returns the registry object directly for a positive id), answering 1 only when the character's +0x1e9 bit is set; 0 for a dead one, id 0 or an unresolved resolver.
            public delegate* unmanaged[Cdecl]<int, nint*, int> CharacterById;
            // SetEventTime: Sets mean_time_to_happen (kind 1) on an event this mod registered, clearing is_triggered_only, setting the time-block flag and writing the base at +0x1F0, then placing the event into the builder's bucket; refuses weight_multiplier, 0 days and unresolved ids with one line.
            public delegate* unmanaged[Cdecl]<nint, int, int, byte> SetEventTime;
            // SetEventTimeModifiers: Appends 24-byte {factor thousandths, reserved, body, state} mean_time_to_happen.modifier entries to the event block at +0x168, each null body unconditional or a trigger clause pushed into its children.
            public delegate* unmanaged[Cdecl]<nint, nint, int, byte> SetEventTimeModifiers;
            // SetDecisionExtra: Writes slotKind 1 ai_will_do as a weighted CEventModifier at decision+0x608 (base factor and optional trigger) or slotKind 2 revoke_allowed as the CClause at decision+0x488.
            public delegate* unmanaged[Cdecl]<nint, int, float, nint, nint, nint, int, byte> SetDecisionExtra;
            // SetEventOptionScore: Writes an event option's ai_chance at option+0x10 as the same weighted class with base factor, optional trigger body and modifier entries, addressed by event name and option declaration index.
            public delegate* unmanaged[Cdecl]<nint, int, float, nint, nint, nint, int, byte> SetEventOptionScore;
            // TitleProvince: Returns the uint16 at the CTitle's +0x3e4 for a County tier title after resolving either shape; 0 for a null/no-title/non-county/foreign object or a fault.
            public delegate* unmanaged[Cdecl]<nint, int> TitleProvince;
            // RegisterAction: Registers a listener on an engine on_action, resolving the name once through the engine table; several listeners may share a name and run in registration order under a detour on COnAction::Fire capped at nesting 8.
            public delegate* unmanaged[Cdecl]<nint, nint, nint, byte> RegisterAction;
            // GetDiplomacy: Computes diplomacy from base +0x1e1 plus record+0x798/1000 and penalty +0x89c or trait walk (0x140B0B9D0#L31-L117).
            public delegate* unmanaged[Cdecl]<nint, int> GetDiplomacy;
            // GetStewardship: Computes stewardship from base +0x1e3 plus record+0x79c/1000 and penalty +0x8a0 or trait walk (0x140B0C2B0#L31-L117).
            public delegate* unmanaged[Cdecl]<nint, int> GetStewardship;
            // GetIntrigue: Computes intrigue from base +0x1e4 plus record+0x794/1000 and penalty +0x898 or trait walk (0x140B0D490#L31-L117).
            public delegate* unmanaged[Cdecl]<nint, int> GetIntrigue;
            // RegisterEventNamespace: Returns the base of the id range a namespace numbers from, sharing the engine parse's entry when one exists and letting only the first mod own the range; refuses a name outside [A-Za-z0-9_] (no leading digit or hyphen, no dot, at most 511 bytes) and a base that is not a namespace base.
            public delegate* unmanaged[Cdecl]<nint, int> RegisterEventNamespace;
            // RegisterEventAt: Builds the Record entry 15 files at base(namespace)+ordinal for ordinal 0..99999; a taken id is overridden through 0x1406CD890 rather than refused - also when the id is held by an event this API already built, where the two records collapse into one and the line names both mods - while an id the engine holds when the take-over address did not resolve is refused.
            public delegate* unmanaged[Cdecl]<nint, nint, int, nint, nint, nint, nint, int, nint, int, byte> RegisterEventAt;
            // SetEffectTooltip: Wraps a decision's (-1) or option's (>=0) effect clause in custom_tooltip (shape 1, key at +0x60) or hidden_tooltip (shape 2, flag at +0x60) using the class vtable the factory arms write; refuses a foreign definition or a block not holding exactly the registered clause.
            public delegate* unmanaged[Cdecl]<nint, int, int, nint, byte> SetEffectTooltip;
            // TitleHasBuilding: Answers has_building in title scope by scanning the holding's vector<CBuilding*> at pool-record +0x50..+0x58 for the resolved building definition; accepts either title shape and refuses an unreadable pool or undefined name with one line.
            public delegate* unmanaged[Cdecl]<nint, nint, byte> TitleHasBuilding;
            // SetEventImmediate: Builds the textless 0x1B8 CEventOption at event+0xE0 and writes body/state into its effect clause at option+0x100 for the fire path to run before the option vector; refuses an unregistered or already-attached event, null body/state or failed build.
            public delegate* unmanaged[Cdecl]<nint, nint, nint, byte> SetEventImmediate;
            // RegisterBuilding: Registers a building content definition and pushes potential and trigger bodies as children of the building's embedded 0x4F0/0x490 clauses; refuses a duplicate name, empty name/mod, body without state or failed build, while an unknown field is reported and left in the bag.
            public delegate* unmanaged[Cdecl]<nint, nint, nint, int, int, nint, int, nint, nint, nint, nint, byte> RegisterBuilding;
            // FireEventDelayed: Applies FireEvent's target checks then schedules the event through FUN_14025F090 with days at +0x60 and random at +0x64, drawing the same context LCG twice; days below 1 fires now and negative days/random are refused, and nothing tests the character's liveness at expiry.
            public delegate* unmanaged[Cdecl]<nint, nint, int, int, byte> FireEventDelayed;
            // SaveEventTarget: Interns the name and runs the engine's event-target save arm on a shallow context clone whose kind slot (1 character +0x48, 2 title +0x60, 3 province +0x14) names the subject; 1 does not promise a stored entry, and a bad kind, dead object, illegal token, missing context or fault is refused with nothing interned.
            public delegate* unmanaged[Cdecl]<nint, nint, int, byte> SaveEventTarget;
            // ResolveEventTarget: Probes the name without inserting and runs the scope-link resolver in a value record with the event-target flag and id, clearing the out context first; *outKind is 1 character, 2 title, 3 province, 5 other object/registry slot or 0; dead and unset are both 0 with the engine's own line, kind 5 is the empty handle, and a fault logs one line.
            public delegate* unmanaged[Cdecl]<nint, nint, nint, nint> ResolveEventTarget;
            // Married: Reads the character's spouse set at +0xe8..+0xf0 for non-empty (0x140B1E770#L21-L25); a destroyed character is 0 and the two-operand other-spouse form is not this entry.
            public delegate* unmanaged[Cdecl]<nint, byte> Married;
            // SameSex: Compares the two characters' +0x1e9 validity bytes, shifts the sex bit (0x04) down and answers the complement (0x140B49B40#L23); either handle not live answers 0.
            public delegate* unmanaged[Cdecl]<nint, nint, byte> SameSex;
            // OppositeSex: The same XOR and sex-bit shift as SameSex, answering the shifted value rather than its complement (0x140B4C270#L11); for two live characters it is SameSex's exact complement.
            public delegate* unmanaged[Cdecl]<nint, nint, byte> OppositeSex;
            // Ai: Answers !(record+0xd6d bit 0x02) from the record pointer alone (0x140B26090#L11-L15), so a destroyed character answers from its record and a dead player is still not AI; ai = yes is the bit clear.
            public delegate* unmanaged[Cdecl]<nint, byte> Ai;
            // SetEventKind: Writes the block name's event kind 0..7 to event+0x1F8 by event name (0 character, 1 long_character, 2 narrative, 3 letter, 4 province, 5 diploresponse, 6 unit, 7 society quest); a kind outside 0..7 is one line and leaves the field alone.
            public delegate* unmanaged[Cdecl]<nint, int, byte> SetEventKind;
            // SetEventVisuals: Writes border into the event string at +0x220 and pushes picture as a 0xd0 picker entry built by 0x1406C53D0 into the vector at +0x138; a null or empty argument skips, and a second picture appends.
            public delegate* unmanaged[Cdecl]<nint, nint, nint, byte> SetEventVisuals;
            // SetDecisionIcon: Writes the gfx icon name into the decision's string at +0x890 by registered decision name; a null or empty icon skips.
            public delegate* unmanaged[Cdecl]<nint, nint, byte> SetDecisionIcon;
            // AddOpinion: Adds opinion toward another character through 0x140257E90: modifier null writes value one-point rows of the default temporary type (refusing zero or negative value because the engine count is unsigned and creates a one-point row first), while a modifier name resolves in the relation manager map or is refused; years wins over months, neither is eternal, and an empty or same pair writes 0.
            public delegate* unmanaged[Cdecl]<nint, nint, nint, int, int, int, byte> AddOpinion;
            // AddFriend: Stamps the mutual friendship writer 0x14024A020 (CK2AL 4958) in both directions, the pair any_friend walks.
            public delegate* unmanaged[Cdecl]<nint, nint, void> AddFriend;
            // AddRival: Stamps the mutual rivalry writer 0x14024A3D0 (CK2AL 4961) in both directions.
            public delegate* unmanaged[Cdecl]<nint, nint, void> AddRival;
            // AddLover: Calls the one-direction writer 0x1401FB480 (CK2AL 4733) both ways reversed so is_lover holds on both sides; a missing writer or same-character pair writes nothing.
            public delegate* unmanaged[Cdecl]<nint, nint, void> AddLover;
            // HasHeresies: Walks the religion registry vector and answers 1 for the first religion whose parent (+0x110) is the character's public religion and whose +0x120 is not that same religion (0x140AD72C0#L54-L76); the province fallback is not reproduced.
            public delegate* unmanaged[Cdecl]<nint, byte> HasHeresies;
            // HasDlc: Runs the engine's own DLC name test 0x1408E4A20 over its 19 per-DLC byte globals, mapping Reapers, Mystics and Monks and Mystics to their canonical names; the scope is not read and unknown names are false, with the member following the DLC list rather than the parse table.
            public delegate* unmanaged[Cdecl]<nint, nint, byte> HasDlc;
            // HasGameRule: Interns both words and asks the game-rule manager at world+0x530 for the rule's selected option id, comparing it to the value's id (0x140B58FD0#L10-L14); an unknown rule, option or -1 lookup answers false and the scope is not read.
            public delegate* unmanaged[Cdecl]<nint, nint, nint, byte> HasGameRule;
            // AddBetrothal: Resolves the other character, clears prior betrothals and divorces each side's last spouse through 0x14020F540, then makes one mutual 0x1401FACB0 call that writes both +0xcd8 slots and fires on_betrothal for both; an empty or same pair writes nothing.
            public delegate* unmanaged[Cdecl]<nint, nint, void> AddBetrothal;
            // RevealPlot: Reveals the scope character's own plot at record+0x128 through 0x140372190 after the plot definition's +0x888 live gate, passing an optional discoverer character (null for reveal_plot = yes); no plot or a clear gate reveals nothing without a line.
            public delegate* unmanaged[Cdecl]<nint, nint, void> RevealPlot;
            // FireEventFrom: Entry 16 with an explicit script FROM: the callee reads the given live character (+0x1E9 bit 1) as FROM while THIS, ROOT and PREV keep entry 16's defaults.
            public delegate* unmanaged[Cdecl]<nint, nint, nint, byte> FireEventFrom;
            // IsFriend: Calls the engine's pair test 0x140249F70 over the relation vector for the manager's +0x120 friend type (0x140B16750#L11-L21); either direction agrees and a destroyed handle or same character answers 0.
            public delegate* unmanaged[Cdecl]<nint, nint, byte> IsFriend;
            // IsRival: The same body 0x140B15DA0#L11-L21 over the rivalry type at the manager's +0x118; add_rival writes both directions and the two clauses read different type objects.
            public delegate* unmanaged[Cdecl]<nint, nint, byte> IsRival;
            // IsSibling: Answers 1 when the two characters share a live father (+0xd0) or a live mother (+0xd8); the parent is compared by pointer and its validity bit tested, so full and half siblings both count.
            public delegate* unmanaged[Cdecl]<nint, nint, byte> IsSibling;
            // IsLiegeOrAbove: Walks the character's liege chain (+0x1a8) to the argument, stopping when the next liege is its own liege or its first realm title is not a higher tier; the walk is bounded at 64 links.
            public delegate* unmanaged[Cdecl]<nint, nint, byte> IsLiegeOrAbove;
            // IsAtLocation: Reads the character's location province through the engine's at_location resolver FUN_1402026F0 (CK2AL 4773, the body the at_location trigger 0x140B27DB0 calls; an unlanded courtier resolves through its court head +0x130 to the host's province) and compares its u16 id at province+0xe8 with the argument; 0 when the argument is outside 0..0xffff, the character is dead, the resolver is not wired or faults, or the resolver answers no province.
            public delegate* unmanaged[Cdecl]<nint, int, byte> IsAtLocation;
            // IsAlive: Requires the record's +0xd6c dead bit clear and the world date (0x140780A60) inside the character's [+0xb8, +0xbc) window (0x140AD5A70#L47-L56); this is not the validity byte IsValid reads.
            public delegate* unmanaged[Cdecl]<nint, byte> IsAlive;
            // IsPowerfulVassal: Calls the engine's own powerful-vassal test 0x140421BD0 once, matching the clause body's compare (0x140B55B80#L55-L56).
            public delegate* unmanaged[Cdecl]<nint, byte> IsPowerfulVassal;
            // LocationProvince: Returns the province id the engine's at_location resolver FUN_1402026F0 (CK2AL 4773) answers for the character (the host's province for an unlanded courtier, through court head +0x130), read as the u16 at province+0xe8; -1 when the character is not alive, the resolver is not wired or faults, no province is answered, or the id could not be read; it is the first half of the character-argument IsAtLocation form.
            public delegate* unmanaged[Cdecl]<nint, int> LocationProvince;
            // IsLover: Walks the other character's lover set at record+0xbac..+0xbb4 for the scope; this keeps the argument live and answers 0 otherwise, deliberately not reproducing the body's one-operand last-lover fallback on a dead argument.
            public delegate* unmanaged[Cdecl]<nint, nint, byte> IsLover;
            // IsFemale: Answers bit 2 (value 4) of +0x1e9 behind the bit-1 validity gate, the same sex bit SameSex and OppositeSex compare (0x140B1B230#L9-L12); a destroyed handle is 0.
            public delegate* unmanaged[Cdecl]<nint, byte> IsFemale;
            // IsPatrician: Asks the family_palace nav body 0x1400B2CC0 for the family-palace title and returns that title's IsValid at vtable byte 0x40; a character with no family palace is 0.
            public delegate* unmanaged[Cdecl]<nint, byte> IsPatrician;
            // IsHeretic: Reads the public religion at +0x168, its parent at religion+0x110 and calls the parent's IsValid at vtable +0x30 (0x140AD7010#L62-L63); a null parent or no live religion answers 0 and the province form is not reproduced.
            public delegate* unmanaged[Cdecl]<nint, byte> IsHeretic;
            // IsCloseRelative: Calls the relation-kind body 0x1402099B0 once and accepts the codes 0..0x19, 0x1f, 0x20, 0x28..0x2c, 0x2e..0x34, 0x36 and 0x37; all others including 0x2d and friends/rivals/lovers 0x38..0x3a answer 0.
            public delegate* unmanaged[Cdecl]<nint, nint, byte> IsCloseRelative;
            // IsMotherOf: Resolves the argument, gates both handles on validity and compares the argument's mother at +0xd8 with the scope character (0x140B16B00#L10-L16), so it asks whether this character is the mother of other.
            public delegate* unmanaged[Cdecl]<nint, nint, byte> IsMotherOf;
            // RegisterMinorTitle: Records a minor_title field bag plus four clause bodies pushed into the definition's allowed_to_* and gain/lose_effect slots after the registry append; refuses a wrong kind, missing name/mod/fields, body without state, unknown field or duplicate title with one line each and leaves nothing queued.
            public delegate* unmanaged[Cdecl]<nint, nint, nint, int, int, nint, int, nint, nint, nint, nint, nint, nint, nint, nint, byte> RegisterMinorTitle;
            // HasMinorTitle: Resolves the name in the title database's minor hash and checks the definition's u16 ordinal at +0x2bc against the character record's byte array at +0xD0; a finder miss answers 0 and the one-operand form has no member.
            public delegate* unmanaged[Cdecl]<nint, nint, byte> HasMinorTitle;
            // HasJobTitle: Resolves the name in the job-title hash, looks its definition up in the registry vector at +0x98 and compares it with the character's held job-title object at +0xF0, which must pass IsValid; the body's liveness gate runs first.
            public delegate* unmanaged[Cdecl]<nint, nint, byte> HasJobTitle;
            // HasPlot: Compares the definition the plot manager's +0x28 map answers for the name with the character's own plot definition at record+0x128 +0x10; no plot or no name match answers 0 and the scope-target/one-operand forms have no member.
            public delegate* unmanaged[Cdecl]<nint, nint, byte> HasPlot;
            // NumOfCountTitles: Counts elements of the realm title vector (+0x38..+0x40) whose CTitle tier at +0x3F0 is 2; the body compares that count to the parsed operator and the member returns the count.
            public delegate* unmanaged[Cdecl]<nint, int> NumOfCountTitles;
            // Prisoner: Answers bit 0x20 of the record's +0xD6C byte; the body (0x140B265E0) gates on validity and compares the bit with the clause byte, while the member answers the bit alone.
            public delegate* unmanaged[Cdecl]<nint, byte> Prisoner;
            // AddFertility: Reads the base at record+0x194, adds the delta in thousandths and calls the engine setter 0x1401EF760, which writes the base and recomputes effective +0x198 so the write survives finalise.
            public delegate* unmanaged[Cdecl]<nint, int, byte> AddFertility;
            // AddMilitaryTechPoints: Adds milli to the character realm's military tech pool at realm+0x2D8 (record+0xB0 -> +8), floors at 0, gates on scope and realm IsValid, and writes nothing for a character with no realm (0x140561FE0#L15-L24).
            public delegate* unmanaged[Cdecl]<nint, int, byte> AddMilitaryTechPoints;
            // AddEconomyTechPoints: The same realm tech pool body on realm+0x2DC (0x1405626C0#L15-L31).
            public delegate* unmanaged[Cdecl]<nint, int, byte> AddEconomyTechPoints;
            // AddCultureTechPoints: The same realm tech pool body on realm+0x2E0 (0x140562DA0#L15-L31).
            public delegate* unmanaged[Cdecl]<nint, int, byte> AddCultureTechPoints;
            // SetEventTriggeredOnly: Writes is_triggered_only bit 0 at event+0x2C1 after RegisterEventAt and SetEventTime so the author's value is last; 1 sets, 0 clears, anything else is refused, and clearing is refused when COURTIERS_MTTTH_EVENTS is 0 or unresolved.
            public delegate* unmanaged[Cdecl]<nint, int, byte> SetEventTriggeredOnly;
            // Death: Writes the interned reason token to character+0x1BC, the killer's id to +0x1B8, the record dead bit at +0xD6C and the world deferred-death flag at +0x62C; any reason name is accepted, the already-dead corpse branch and date guard are not reproduced.
            public delegate* unmanaged[Cdecl]<nint, nint, nint, byte> Death;
            // GiveNickname: The engine writer 0x1401BD640 builds the request from name and target and stores it at character+0xC8; 0 when the writer did not resolve, the scope is not live or the name is empty.
            public delegate* unmanaged[Cdecl]<nint, nint, byte> GiveNickname;
            // AddProvinceModifier: Resolves the modifier name and adds the province modifier with the duration (days < 0 selects the no-expiry sentinel) through 0x140927FD0/0x140928120 pushes onto the province list at +0xCA8..+0xCB8; an id outside the table or unresolved body is refused.
            public delegate* unmanaged[Cdecl]<int, nint, int, byte> AddProvinceModifier;
            // RemoveProvinceModifier: The same province object's engine remove 0x140927BD0 walks the +0xCA8 list by the modifier's own name and drops the match (0x140567960#L56-L58, 0x140927BD0#L29-L37).
            public delegate* unmanaged[Cdecl]<int, nint, byte> RemoveProvinceModifier;
            // CreateCharacter: create_character = { ... }: one call to the engine creator 0x1403629B0 allocates a 0x1EC CCharacter and 0x140362B00 registers it in the world's character vector and assigns its id at +0x14 (0x140362B00#L479-L503); the world owns it and the pointer outlives the call. The spec is the parse arm's field block (age +0xB0, female +0x268, random_traits +0x269, the five attributes +0x70..+0x74, name +0xE8, culture +0x158, religion +0x108, dynasty +0x1A8, dna +0x80, father/mother +0x2C0/+0x310); the employer is the scope's court head at +0x130 (the scope for a ruler, its host's court for a courtier) and the seventh province argument is passed null, so the creator resolves the employer's own province for the religion/culture fallback. new_character is the execute body's own +0x50 context slot, so a C# caller runs those statements on the returned handle instead. A null scope, a scope with no court head, a named culture/religion the registry does not hold, a missing creator/name/dynasty/finalise body, or the pinned image's dynasty cells unresolved is refused with one line and a null return before the creator is called, so a pre-flight null is never a half-built character; a fault inside the creator after it registers the object can leave a registered character the body did not finish and the null return is not a claim about that case.
            public delegate* unmanaged[Cdecl]<nint, CreateCharacterSpecNative*, nint> CreateCharacter;
            // ProvinceTechLevel: Reads the province's level array at +0x110 indexed by the technology table position resolved from the name, answering the stored x1000 value divided by 1000; -1 for an unknown technology, out-of-table id or no live world.
            public delegate* unmanaged[Cdecl]<int, nint, int> ProvinceTechLevel;
            // TitleAddBuilding: Resolves the building name in the building registry, passes the holding-type gate and adds the definition through the settlement writer 0x1409ED4A0; the read-back is TitleHasBuilding.
            public delegate* unmanaged[Cdecl]<nint, nint, byte> TitleAddBuilding;
            // TitleRemoveBuilding: The same holding vector loses the resolved building definition through 0x1409ED8B0 (0x14056D5F0#L84).
            public delegate* unmanaged[Cdecl]<nint, nint, byte> TitleRemoveBuilding;
            // CharacterImprison: Calls the engine's one-operand prison action 0x14023AD90 for imprison = yes; the jailer-naming operand form is not ported.
            public delegate* unmanaged[Cdecl]<nint, byte> CharacterImprison;
            // AddModifierInherit: The AddModifier path with the add_character_modifier block's inherit byte as the engine add's fifth argument (0x140565EC0#L17 parse, 0x140566A10#L55 apply, 0x1401B8160#L88 store); inherit is a field, not an effect.
            public delegate* unmanaged[Cdecl]<nint, nint, int, byte, byte, byte> AddModifierInherit;
            // ScaledWealth: scaled_wealth = X as an effect: derives X of the yearly income in Q15 at record+0x1F4, formats thousandths, lifts magnitudes below one gold, converts with *32768/1000 and adds or removes through 0x14024BAA0/0x14024BF80; the player money_in observer is not ported.
            public delegate* unmanaged[Cdecl]<nint, int, byte> ScaledWealth;
            // ScaledWealthIs: scaled_wealth = X as a trigger: compares the Q15 treasury at record+0x1B4 against X of the yearly income, with the body's operand-first Q15 multiply/shift order and no clamp on the bare key.
            public delegate* unmanaged[Cdecl]<nint, int, byte> ScaledWealthIs;
            // RegisterDecisionScoped: The target-section decision build with a 168-byte DecisionScopeSpec selecting one of fourteen section pairs, target filters mapped through the parser's scope table, and the five target slots; refuses a target slot on the plain decisions block as host policy.
            public delegate* unmanaged[Cdecl]<nint, nint, nint, nint, nint, nint, nint, nint, byte> RegisterDecisionScoped;
            // AddActionEvent: Resolves the on_action through the engine table and the event through FireEvent's name rules, then appends the CEvent* to the action's own events vector at +0x60; unlike a listener FireEvent, COnAction::Fire gates the appended entry on the event's own trigger.
            public delegate* unmanaged[Cdecl]<nint, nint, byte> AddActionEvent;
            // SocietyMemberOf: Compares the society type of the character's pool object at record+0xa94 (its interned definition token at +0x310) with the resolved name's type; a character in no society or an unknown name answers 0.
            public delegate* unmanaged[Cdecl]<nint, nint, byte> SocietyMemberOf;
            // SocietyRank: Returns the rank at member+0x1c for the character's own society, -1 when in none or unlisted; this is the value the society_rank trigger compares.
            public delegate* unmanaged[Cdecl]<nint, int> SocietyRank;
            // SocietyRankIs: Resolves the named society, requires it to be the character's own and compares the rank with the given value equality only; a character in another society answers 0.
            public delegate* unmanaged[Cdecl]<nint, nint, int, byte> SocietyRankIs;
            // RegisterDefinedText: Builds a defined_text provider (0x58) with 32-byte {localisationKey, triggerBody, triggerState, weight, reserved} entries and a fallback key, using the engine's 0x120 entry ctor with the port's trigger clause; random true weights entries and false answers the first, while a non-game host refuses by name.
            public delegate* unmanaged[Cdecl]<nint, nint, nint, nint, int, nint, byte, byte> RegisterDefinedText;
            // ProvinceCulture: Reads the world province table object at the id and calls the engine getter 0x140930E70, answering 1 and the culture object only when it passes its own IsValid; refusals clear the output.
            public delegate* unmanaged[Cdecl]<int, nint*, int> ProvinceCulture;
            // ProvinceReligion: The same world-table object through the engine getter 0x140931360, answering 1 with the object, its registry ordinal (-1 unlisted) and its group at religion+0x2F8 when IsValid passes; refusals clear every output.
            public delegate* unmanaged[Cdecl]<int, int*, nint*, nint*, int> ProvinceReligion;
            // SetCulture: Hands the culture object to the engine setter 0x1401FA4A0 with the body's 1, writing character+0x170, then refreshes realm title names through 0x1404A53C0 for the independent-ruler arm; a null object, dead character or invalid culture writes nothing.
            public delegate* unmanaged[Cdecl]<nint, nint, byte> SetCulture;
            // SetReligion: Calls the engine setter 0x1401F90F0 with 1,0 writing public faith at character+0x168, after the realm-title Holy Order guard that refuses when a realm title has +0x9D3 bit 0x40 and passes IsValid; a null object, dead character or invalid religion writes nothing.
            public delegate* unmanaged[Cdecl]<nint, nint, byte> SetReligion;
            // Abdicate: Synthesizes the 0x68-byte CAbdicateEffect object with the boolean operand, builds a 0x108-byte context scoped to the character and calls the engine Execute body 0x1405B07A0 (CK2AL 10897); 0 for a dead handle or unresolved body.
            public delegate* unmanaged[Cdecl]<nint, byte, byte> Abdicate;
            // Banish: Synthesizes the 0xB8-byte CCharacterBanishEffect for banish = yes, carries the live context PRNG word at +0xC8 in and back out, and calls the engine Execute body 0x140592660 (CK2AL 10676); the scope operand and reverse_banish have no member.
            public delegate* unmanaged[Cdecl]<nint, byte> Banish;
            // ScopeProvince: Returns (value & 0xffff) from the evaluation context's +0x14 dword when nonzero, 0 when the context carries none; the argument is ignored and the +0x10 marker is not checked, matching the engine's province readers.
            public delegate* unmanaged[Cdecl]<nint, int> ScopeProvince;
            // ScopeFromfromTitle: Reads the FROM pointer at context+0xB8 then that FROM context's +0xB8 and returns its +0x60 title slot; a self hop, null context/hop/title slot or fault answers 0, and the argument is ignored.
            public delegate* unmanaged[Cdecl]<nint, nint> ScopeFromfromTitle;
            // SetDecisionFields: Writes filter and ai_target_filter scope words at +0x8B4/+0x8B8 through the token probe and parser map, and button_name at +0x930 as the interned token id; a null/empty argument skips, an unknown scope name logs one line and leaves its slot, and the parser's fall-through is distinguished from court by the probe.
            public delegate* unmanaged[Cdecl]<nint, nint, nint, nint, byte> SetDecisionFields;
            // SetEffectStatements: Builds a composed pre-order EffectStatementSpec array (kind 0 managed body clause, 1 custom_tooltip, 2 hidden_tooltip) into an empty decision +0x4E8 or option +0x100 block, exactly one level of wrappers, and refuses a block that already holds clauses with one line naming its count.
            public delegate* unmanaged[Cdecl]<nint, int, nint, int, byte> SetEffectStatements;
            // RegisterTriggerOverride: Registers a replacement (wrap 0) or a wrapper (wrap 1) for an existing trigger key: resolves the key's clause class from the dispatch census or scripted-trigger table, takes a per-class vtable copy once and patches slot 6 with a per-clause name-compare detour; refuses outside Configure, a duplicate override (first wins), an illegal key or an unresolved class with one line and patches nothing.
            public delegate* unmanaged[Cdecl]<nint, int, nint, nint, byte> RegisterTriggerOverride;
            // RegisterEffectOverride: The effect half of RegisterTriggerOverride: slot 12 of the class copy, the same fail-closed refusal and first-wins duplicate rule.
            public delegate* unmanaged[Cdecl]<nint, int, nint, nint, byte> RegisterEffectOverride;
            // CallOriginalTrigger: Called by a WrapTrigger body to invoke the engine's original trigger slot for the clause being evaluated; fails closed to 0 outside an active wrapper, with no allocation.
            public delegate* unmanaged[Cdecl]<byte> CallOriginalTrigger;
            // CallOriginalEffect: Called by a WrapEffect body to invoke the engine's original effect slot for the clause being evaluated; a no-op outside an active wrapper, with no allocation.
            public delegate* unmanaged[Cdecl]<void> CallOriginalEffect;
            // SetGameThreadExecutor: Installs the managed executor thunk the pump tick calls once per queued item token; null clears it. The thunk runs on the game thread with no body scope.
            public delegate* unmanaged[Cdecl]<nint, void> SetGameThreadExecutor;
            // QueueGameThreadWork: Queues one opaque token (never a handle or pointer to game state) for the pump tick to hand to the installed executor; refuses a full queue without blocking.
            public delegate* unmanaged[Cdecl]<nint, int> QueueGameThreadWork;
            // ReadGameStatus: Reads the game phase and session fields on the game thread into the caller's 10-int block (0 phase: 0 unknown, 1 launcher, 2 mainMenu, 3 inGame; 1 pausedKnown; 2 paused = effective paused: manual pause byte idler+0x5238 nonzero OR engine event-wait stop; 3 speedKnown; 4 speed 1..5; 5 dateKnown; 6 date year*10000+month*100+day; 7 playerKnown; 8 player id; 9 pausedByEvent: -1 unknown/omit, 0 false, 1 true - engine event-wait stop active: single-player idler+0x328 == 0, valid active player world+0x3f0 and live waiting event-window counter idler+0x16c8 > 0, read through the shared ActiveEventWaitState helper; -1 outside inGame or when the pause or event state is unreadable) and copies the player's UTF-8 name into nameUtf8; plain copied values only, never a handle.
            public delegate* unmanaged[Cdecl]<int*, byte*, int, byte> ReadGameStatus;
            // FireEventForPlayer: Fires event name (namespace.id, the console event command's namespace-table resolution and id lookup) on the game thread in the player character's scope (world+0x3f0) when the phase is inGame: builds the console's clean 0x108 context and calls CEvent::Fire 0x1406CE130 synchronously with run_immediate 1 and a null player controller; writes the event id and the player character id on 0; plain copied values only, never a handle.
            public delegate* unmanaged[Cdecl]<nint, int*, int*, byte> FireEventForPlayer;
            // GameTimeWrite: POST /game/time on the game thread when the phase is inGame: request is 4 ints (flags bit0 pause, bit1 speed, bit2 pauseOn; pause 0/1; HTTP speed 1..5; pauseOn YYYYMMDD or 0 to clear), reply is 3 ints (manual pause byte 0/1, HTTP speed 1..5, armed pauseOn or 0); the HTTP route reports effective paused and pausedByEvent by reading ReadGameStatus after the write. Writes the paused byte at idler+0x5238 and the speed index at world+0x378 (speed-1, the console range 0..4) and arms the one-shot pauseOn date checked on the pump tick; plain copied values only, never a handle.
            public delegate* unmanaged[Cdecl]<int*, int*, byte> GameTimeWrite;
            // GetSaveDirectory: Writes the game's save folder (<user dir>\save games, the folder the engine's local save loader resolves its relative paths under) as NUL-terminated UTF-8 and returns the byte count excluding the NUL; 0 for a null buffer, non-positive capacity, an unresolved user directory or a too-small buffer; copies a folder path captured at plugin load from the CK2SE UserDirectory interface and reads no engine state.
            public delegate* unmanaged[Cdecl]<nint, int, int> GetSaveDirectory;
            // LoadSave: POST /game/load on the game thread: loads a PHYSFS-relative path 'save games/...' through the engine's local save loader 0x14077E900 (LoadBegin/LoadEnd) and its post-load pass 0x14078AD20, from the mainMenu phase only (a world exists, no session idler); an inGame request is refused before any engine call with status 7 and one log line because the engine has no in-game load and the kept-idler post-restore sequence faulted at 0x1402330EE (0x14078F5D0 -> 0x14078C3C0 0x78C57A, gated on world+0x62A) leaving the clock frozen; writes 2 (mainMenu) into *outPhase only on 0 loaded and leaves it 0 on every refusal; refuses a reparse point at any segment inside the save folder and re-checks the save file under the captured save folder before calling the engine; plain copied values only, never a handle.
            public delegate* unmanaged[Cdecl]<nint, int*, byte> LoadSave;
            // LauncherPlay: POST /game/launch on the game thread: presses Play in the in-process launcher by invoking the Play button callback 0x140D7E1A0 with the launcher UI object captured from the pump tick's first argument while the world cell is null; sets the launcher UI exit flag +0x88 = 1 and result +0x30 = 0 so the launcher loop 0x140D76F90 exits and main builds the app (ending in mainMenu); idempotent (a second call while launching answers 3); plain values only, never a handle.
            public delegate* unmanaged[Cdecl]<byte> LauncherPlay;
            // ReadActiveSaveDirectory: Reads the game's live active save folder (<active user dir>\save games, the active user dir including the enabled mods' user_dir mount) through the CK2SE UserDirectory v2 GetActiveUserDirectory on the calling (game) thread: writes NUL-terminated UTF-8, returns bytes excluding the NUL, and becomes the folder LoadSave re-checks under; 0 for a null buffer, non-positive capacity, a missing v2 source, an unresolved active user directory or a too-small buffer; reads engine-published state, so call it on the game thread.
            public delegate* unmanaged[Cdecl]<nint, int, int> ReadActiveSaveDirectory;
            // CaptureScreenshot: Submit, poll or cancel a one-shot POST /game/screenshot job on the game thread: op 0 submit copies mode (0 native, 1 720p, 2 1080p) and the UTF-8 path, resolves it under the active user directory->Screenshots folder or an absolute local drive path (refusing traversal, device names, reparse points and the game install) and arms a capture at the next Present entry on the game pump; the Present detour copies the D3D9 backbuffer (GetBackBuffer/GetDesc/GetRenderTargetData) without needing foreground focus and a plugin worker resamples, encodes PNG through WIC and atomically replaces the target; op 1 poll returns the terminal status and copies output/source dimensions and PNG byte count into out[0..7], consuming the slot; op 2 cancel abandons an armed job; plain copied values and a temporary UTF-8 path only, never a handle or pointer.
            public delegate* unmanaged[Cdecl]<int, int, int, nint, int*, byte> CaptureScreenshot;
            // ReadActiveEvents: GET /game/events/active on the game thread: walks the live displayed event windows in display order, extracts rendered title/description/option text, event identity/kind and the character or province scope into the caller's flat C buffer of a 16-byte header (version, record size 112, count, reserved), 112-byte event records (ints only: string offsets, eventId, kind, windowVariant, character id/name, province id, option count, four 16-byte option records with display index, raw option index and text offset; raw option index is -1 for a default acknowledgement choice) and trailing NUL-terminated UTF-8 strings at byte offsets from the buffer start; -1 marks an absent field; a zero-option window that draws a default acknowledgement button is listed with one option at display index 0 and raw index -1: the visible Message_Ok button of a message event window (0x1408AD450 shows it) or the visible succession dialog proceed_button (succession view at idler+0x6728), with the text label read live from the button text object at button+0xe0/+0x108 (documented fallback OK for Message_Ok and So be it for proceed_button when the live label is empty/unreadable); the succession dialog is listed after the event windows as an entry with no event identity, kind or windowVariant and title/description from header_label/dead_desc_text; a zero-option window whose option buttons and Message_Ok are hidden keeps option count 0; the succession dialog token is stable across GETs of one showing and fresh on the next showing; tokens are plugin-owned opaque strings stable per live window across calls; the plugin token table is reset when the world or idler pointer changes; status 0 ok (outWrittenBytes/outEventCount written), 4 buffer too small (outWrittenBytes = required bytes, outEventCount = event count), 1 launcher, 2 mainMenu, 3 phase unknown, 5 engine unavailable or fault; plain copied values only, never a pointer or handle.
            public delegate* unmanaged[Cdecl]<nint, int, int*, int*, byte> ReadActiveEvents;
            // SelectActiveEventOption: POST /game/events/choice on the game thread: looks the opaque token from ReadActiveEvents up in the plugin's game-thread table, revalidates the live window (world/idler generation, window pointer, serial, event pointer, ready flag, vtable/type checks) and maps the 0-based display option index to the engine raw option index read from the option button instance name; when option 0 is a default acknowledgement choice (raw index -1) it revalidates the drawn button and checks the default callback is resolved (a pre-call unavailable path returns status 6 keeping the token), then consumes the token and replays the drawn button's engine action instead of the option command: for a message event window the visible Message_Ok click delegate FUN_1406F3D70(window) at CK2AL id 12942 (clears window+0x168 and, for variants 1..6, enqueues its creation command as a real click), and for the succession dialog (view at idler+0x6728, vtable 0x14108D470) the proceed_button click target = view vtable slot 3 0x140A30380 (hides the succession window and decrements idler+0x16c8); a callback fault after consumption returns status 6 with the token consumed; a successful succession proceed that hid the window releases the consumed entry so a later showing gets a fresh token; in range and live, consumes the token before calling the engine's click path: allocate 0x1a0 bytes with operator_new 0x140DC423C, build the command with FUN_1406CB940(cmd, window+0x58 event, window+0x60 context, rawIndex, window+0x760 serial), fetch the session from gui_mgr vtable slot 0xe0, pre-check FUN_140C3AE70's refusal gate (session+0x5d == 0 && (session+0x392 == 0 || session+0x3f0 != 0)) and destroy the fresh command with status 6 when it would be refused, otherwise enqueue with FUN_140C3AE70; a stale/unknown token logs one line and selects nothing; status 0 selected, 1 launcher, 2 mainMenu, 3 phase unknown, 4 stale/unknown token, 5 option out of range (token kept), 6 engine unavailable, engine refusal gate or fault; plain values only, never a handle.
            public delegate* unmanaged[Cdecl]<nint, int, byte> SelectActiveEventOption;
            // ArmFrontendLaunch: POST /game/load from mainMenu arms the frontend session launch on the game thread: reads the world (DAT_141666ca0) and the active UI root at world+0x370, requires the pinned main-menu frontend object (vtable 0x141064B80, single-player flag +0x65 == 0) with the launch flag +0x1425 == 0, first seeds the engine random state the way the menu load-and-play handler 0x14075D950 -> 0x14075D460 does before 0x14075DED0: runs the RNG-state command body 0x1407CE150 (vtable 0x14106D138 slot 6, token 0x28e1) on a command-shaped block with a clock-derived seed at +0x80 and counter 0 at +0x84, which writes DAT_141767580 / DAT_14166758c, seeds the global MT19937 at DAT_14165CC10 through 0x140C47C30 -> 0x140C47A00 and stores the pair at *(world+0x408) through 0x14078C340 (without it the route left the generator all zero, FUN_140C47D00 returned 0 and the province MTTH scheduler 0x1404E6560 spun forever on a due event), then installs a fresh 0x3f8 single-player Launch session (operator_new 0x140DC423C, ctor 0x140C39C80 with 'Launch'/'localhost', frontend slot-0xE8 installer 0x14064F2F0, as 0x14075DED0#L96-L152 does; a create fault frees the raw allocation), sets frontend+0x328 = 0 (0x14075DED0#L154) and writes +0x1425 = 1 (0x14075DED0#L160); the next frontend tick 0x14070BB10#L585 calls 0x140710A00 whose launch branch runs 0x14078F5D0 + 0x14078C950 and constructs the session idler 0x14063F2C0 (writes DAT_141666c08 and world+0x370), turning the phase to inGame; plain values only, never a handle.
            public delegate* unmanaged[Cdecl]<byte> ArmFrontendLaunch;
            // LoadSaveWithPlayer: POST /game/load on the game thread: the engine save load with the saved player restore the menu Load path performs: clears the world controller map and human records (0x14078D010, as 0x140767550#L54 does), loads a PHYSFS-relative path 'save games/...' through 0x14077E900 and its post-load pass 0x14078AD20, resolves the saved player {type,id} through the object table 0x1400D3FA0 and runs the engine set_controller command (build 0x1404055A0, execute 0x140405660 on a 0xB0 command from operator_new 0x140DC423C, destroyed through its slot 0) with the new character, the post-load world+0x3F0 and the session local player id (world+0x370 vtable+0xE0 -> +0xAC) as 0x14074FDA0#L3996-L4025 does; 0x140405660 returns at its guard (0x140405C3F-L0x140405C67) while world+0x50C, world+0x62A and the local human record's +0x54 download_status are all zero (the single-player mainMenu state), so when world+0x3F0 is still the post-load singleton the route runs the console play 0x1403D7F00#L105-L131 restore instead: find/create the local 'Human' record (0x14078E7A0, 0x1407C67A0, bind 0x1407C6A60 with {character,type,id}, append 0x14078E410), 0x14078C3C0(world, character, 1) and the record's +0x50=1/+0x59=0 bytes, then verifies the record key and world+0x3F0; the mainMenu phase stops there (ArmFrontendLaunch seeds the engine random state and arms the launch; the launch tick runs the player/controller/AI passes); an inGame request is refused before any engine call (no controller reset, no loader, no set_controller) with status 7 and one log line, leaving the live session untouched, because the engine has no in-game load and the kept-idler post-restore sequence faulted at 0x1402330EE (0x14078F5D0 -> 0x14078C3C0 0x78C57A, gated on world+0x62A) and left time frozen; accepts the mainMenu phase only, refuses a reparse point at any segment inside the save folder and re-checks the save file under the stored save folder; writes 2 (mainMenu) into *outPhase only on 0 loaded; plain copied values only, never a handle.
            public delegate* unmanaged[Cdecl]<nint, int, int, int*, byte> LoadSaveWithPlayer;
            // ReadDecisions: GET /game/decisions on the game thread: walks the decision manager's 13 unique section vectors (skipping each vector's index-0 sentinel), reads each decision's name at +0x368 and kind from its section, and evaluates potential (+0x3B8 via 0x140465B70) and allow (+0x428 via 0x140465C70) in a clean 0x108 console context built on the game thread for the active player (world+0x3F0 through SessionPlayerRead) or a characterId resolved by 0x1406E8480; targeted decisions evaluate from_potential (+0x3A8) in the taker's scope, enumerate character targets through 0x140467060 with the decision's filter at +0x8B4, and report the targets whose potential and allow hold in the target's scope with FROM=taker; title/settlement/trade_post/fort/hospital sections report potential and allow as error (2) because they need a non-character scope; writes a flat buffer of a 32-byte header (version 1, record size 32, decision count, character id, character name offset, 3 reserved ints), 32-byte records (name offset, kind offset, potential 0/1/2, allow 0/1/2, targetCount -1 when not targeted, targets offset, targetListCount capped at 64, reserved) and trailing NUL-terminated UTF-8 strings and int32 target ids at byte offsets from the buffer start; -1 marks an absent field; buffer too small writes required bytes and count and nothing else; plain copied values only, never a handle.
            public delegate* unmanaged[Cdecl]<nint, int, int*, int*, int, byte> ReadDecisions;
            // TakeDecision: POST /game/decisions/{name} on the game thread: finds the decision by name across the manager's section maps (0x14017C760 per pair), resolves the active player (SessionPlayerRead) and an optional targetCharacterId (0x1406E8480), gates on potential/allow in a clean 0x108 context (for a targeted decision: from_potential in the taker's scope, then potential and allow in the target's scope with FROM=taker), then runs the engine's own click path: operator_new 0x140DC423C for a 0x1B0 command, 0x14046FEC0 command ctor with the decision name string and the context, session from world+0x370 vtable slot 0xE0, the FUN_140C3AE70 refusal gate pre-checked (session+0x5D == 0 && (session+0x392 == 0 || session+0x3F0 != 0)) and 0x140C3AE70 hand-off; writes outCharacterId and outTargetId on 0; refusals log one line; plain values only, never a handle.
            public delegate* unmanaged[Cdecl]<nint, int, int*, int*, byte> TakeDecision;
            // ReadCharacter: GET /game/character/{id} on the game thread: resolves the character by id through the engine's by-id lookup (0x1406E8480) after building a clean 0x108 route context with BuildRouteContext (the pump tick has no body attribution), reads id/name/age/birthday/isFemale/isAlive/isLanded/inCommand/tier from the fixed CCharacter offsets (id +0x14, validity +0x1e9, age +0x1ca, sex bit 0x04, birth +0xb8, name std::string +0x38), culture and public religion through the culture/religion getters, primary title through the primary-title body FUN_140200870 with CharacterTitleId/Rank/Name, liege and capital_holding via ResolveScopeLinkInContext over the route context (nav keys liege and capital_holding), traits from the u16 vector at +0x150..+0x158 indexed into the trait registry (registry cell DAT_141667540, name std::string at +0x368), character modifiers from record+0x9e4/+0x9f0 entries with the definition name at +0x368, flags from the id vector at record+0x70+0x10/+0x18 decoded through the pinned-image flag intern name vector (DAT_141770048, 0x20-byte std::string per id) verbatim, wealth/prestige/piety/score and the five attribute totals via the existing accessors (score is the int32 at realm-wrapper+0x40), then copies plain values into a flat buffer: 160-byte header (version 1, headerSize 160, int64 wealthQ15, ints id/age/birthday YYYYMMDD/isFemale/isAlive/isLanded/inCommand/tier/prestigeMilli/pietyMilli/scoreMilli/diplomacy/martial/stewardship/intrigue/learning, nameOffset/cultureOffset/religionOffset, primaryTitleId/Rank/NameOffset, liegeId/NameOffset, capitalHoldingId/Rank/NameOffset, traitCount/traitsOffset, modifierCount/modifiersOffset, flagCount/flagsOffset, 3 reserved ints) followed by one int32 offset array per non-empty string list and NUL-terminated UTF-8 strings at byte offsets from the buffer start; -1 marks absent ids/offsets, counts are capped (2048 traits, 4096 modifiers, 4096 flags); buffer too small writes required bytes and nothing else; fails closed with status 5 when the by-id lookup, primary title, in-command, trait registry, pinned flag name vector, title pool or clock cell or route context is unresolved; plain copied values only, never a handle.
            public delegate* unmanaged[Cdecl]<int, nint, int, int*, byte> ReadCharacter;
            // ReadTitle: GET /game/title/{id} on the game thread: resolves a title pool id through CharacterTitleGet (the handle is the pool record whose +0x50..+0x58 building vector has_building reads) or, with capital non-zero, the active player's capital holding through ResolveScopeLinkInContext over a fresh BuildRouteContext console context (world+0x3F0 through SessionPlayerRead, nav key capital_holding); reads name via CharacterTitleName (CTitle+0x10), tier via CharacterTitleRank (CTitle+0x3F0), holder id via CharacterTitleHolder (CTitle+0x498, character+0x14) or -1 when none, province id via CharacterTitleProvince (CTitle+0x3E4) and the present/built building names from the record's vector<CBuilding*> at +0x50..+0x58 (each building's std::string name at +0x368); writes a flat buffer of a 48-byte header (version 1, headerSize 48, id, tier, holderId, provinceId, buildingCount, buildingsOffset -1 none, nameOffset -1 none, 3 reserved ints), one int32 building-name offset array and trailing NUL-terminated UTF-8 strings at byte offsets from the buffer start; buffer too small writes required bytes and nothing else; fails closed with status 5 when the title wiring, pool/empty-title cells, title record, building vector or capital-route context is unresolved; plain copied values only, never a handle.
            public delegate* unmanaged[Cdecl]<int, int, nint, int, int*, byte> ReadTitle;
            // SetTitleBuilding: POST /game/title/{id}/building on the game thread: resolves the title target like ReadTitle (title pool id or the active player's capital_holding) and the building name through the building registry (0x14017C760 behind 0x14018B690), then grants (add non-zero through CharacterTitleAddBuilding -> settlement writer 0x1409ED4A0, holding-type gate at 0x14056D010#L80) or removes (add 0 through CharacterTitleRemoveBuilding -> 0x1409ED8B0) it on the pool record and reads the result back with CharacterTitleHasBuilding; outTitleId is the resolved title id and outPresent the present/built state after the write; refuses pre-write blockers (an unknown building, a missing writer/registry or a holding-type refusal) with one line and changes nothing, while a post-write read-back mismatch answers status 6 (503) with one line and does not revert the write; plain copied values only, never a handle.
            public delegate* unmanaged[Cdecl]<int, int, nint, int, int*, int*, byte> SetTitleBuilding;
            // ReadRulers: GET /game/rulers on the game thread: walks the world character vector (world+0x100..+0x108), keeps live landed characters (validity +0x1e9, is_alive, primary-title IsValid), reads each ruler government from character+0x88 as the definition script name std::string at +0x368 and group bits at +0x196c (0x01 feudal, 0x02 republic, 0x04 theocracy, 0x08 tribal, 0x10 nomadic; tooltip priority 1, 4, 2, 8, 16), independence as the liege link +0x1a8 == self, the top liege by walking that link (bounded, self for independent), and isPatrician through the family_palace body; filters case-insensitively by government definition name or group name when governmentUtf8 is non-empty and by independent (-1 any, 0 false, 1 true); deduplicates by character id, sorts ascending and caps at limit (1..1000); writes a flat buffer of a 24-byte header (version 1, headerSize 24, recordSize 64, rulerCount, totalMatching, reserved), 64-byte records (id, age, isFemale, tier, independent, isPatrician, primaryTitleId, primaryTitleTier, primaryTitleNameOffset, realmId, realmNameOffset, nameOffset, governmentNameOffset, governmentGroupOffset, 2 reserved ints) and trailing NUL-terminated UTF-8 strings at byte offsets from the buffer start; -1 marks absent fields; buffer too small writes required bytes and nothing else; fails closed with status 5 when the primary-title, family-palace, alive-clock, world-pointer or character-vector wiring is unresolved; plain copied values only, never a handle.
            public delegate* unmanaged[Cdecl]<nint, int, int, nint, int, int*, byte> ReadRulers;
            // PlayCharacter: POST /game/character/{id}/play on the game thread: requires the inGame phase and a live character resolved through the by-id lookup (0x1406E8480, 404 when absent), then calls the engine console play handler 0x1403D7F00 with a one-argument vector holding the decimal id and a scratch result block: the handler resolves the character through the engine object table, applies its validity/date/playability gates, and for inGame runs the set_controller command (0x1404055A0 build, 0x140405660 execute on a 0xB0 command: previous character 0x14078C3C0(world, previous, 0) AI control, new character 0x14078C3C0(world, new, 1) local human, world+0x3F0, human record bind) plus its UI/map follow pass (0x14078D960, 0x14078DA10, UI root slots 0xA8/0x218); the arg vector and result string are discarded; outCharacterId is written on 0 only after world+0x3F0 is verified to point at the target with the validity bit set; fails closed with status 5 when the handler 0x1403D7F00 or the by-id lookup did not resolve, the handler faulted, or it left the active player unchanged; plain copied values only, never a handle.
            public delegate* unmanaged[Cdecl]<int, int*, byte> PlayCharacter;
            // FireEventForCharacter: Legacy fixed-shape targeted fire (retained for compatibility; the HTTP route uses FireEventWithController word 192): the console event fire in a fresh clean 0x108 console context whose receiver at context+0x48 is the live character resolved through the by-id lookup 0x1406E8480 (validity bit +0x1e9 & 2) when characterId is positive, or the active player (world+0x3F0) when 0; requires inGame, resolves namespace.id through the engine namespace table and id lookup 0x1406CF1B0, calls CEvent::Fire 0x1406CE130 synchronously with run_immediate 1; the 5th argument is the local human record resolved through 0x14078E890(world) when characterId is positive (the console shape: a visible event opens its window for the target and /game/events/choice answers it, while hidden events still take the engine's AI gate at 0x1406CE130#L166-L169; status 6 with no fire when the reader is unwired or the record is null) and null when characterId is 0 (the active-player path, unchanged); refuses a province_event (status 7), destroys the context with 0x1406D3BC0 after the call; writes the event id and receiver character id on 0; status byte: 0 fired, 1 launcher, 2 mainMenu, 3 phase unknown, 4 no such event, 5 player character unavailable (characterId 0), 6 engine unavailable, 7 event kind not fireable, 8 fire faulted, 9 target character not found, 10 invalid request (negative id); plain copied values only, never a handle.
            public delegate* unmanaged[Cdecl]<nint, int, int*, int*, byte> FireEventForCharacter;
            // ReadContent: GET /game/content and GET /game/content/{kind} on the game thread: reads the plugin declaration ledger per mod and content kind (events, event_blocks, decisions, buildings, event_modifiers, opinion_modifiers, minor_titles, job_titles, job_actions, council_positions, culture_groups, cultures, religion_groups, religions, religion_modifiers, law_groups, laws, succession_voting, game_rules, nicknames, defined_text, traits, on_actions, namespaces; kindUtf8 null/empty lists all, canonical or singular alias filters to one, unknown answers 6) with declared/recorded/applied counts and per-item name/id/stage (1 declared, 2 recorded, 3 applied), each kind append state (0 not applicable, 1 not run, 2 appended, 3 refused, 4 partial, 5 none) and whether the content append and event index rebuild ran, plus per-mod namespace ranges; writes a flat buffer of a 32-byte header (version 1, headerSize 32, modCount, modsOffset, configured, appendRan, eventIndexRebuildRan, eventIndexDirty), 24-byte mod records (nameOffset, kindCount, kindsOffset, rangeCount, rangesOffset, reserved), 32-byte kind records (kindOffset, declared, recorded, applied, itemCount, itemsOffset, appendState, reserved), 16-byte item records (nameOffset, id -1 none, stage, reserved), 16-byte range records (nameOffset, base, next, kind 1 namespace / 2 event block) and trailing NUL-terminated UTF-8 strings at byte offsets from the buffer start; read-only, no phase or body context required; buffer too small writes required bytes and nothing else.
            public delegate* unmanaged[Cdecl]<nint, nint, int, int*, byte> ReadContent;
            // ReadGameRules: GET /game/gamerules and GET /game/gamerules/{name}: reads the engine game-rule database (static DB 0x1413d6c70, records 0x90 stride at +0x10/+0x18, record id at +0x10, options 0x60 stride at +0x18, title loc key at +0x30, dlc gate at +0x50, +0x89 participating) and each rule's current selection through the engine's own 0x140730F40 over the world's +0x530 game-rule state; rule and option names come from the id -> name array 0x141667590 (0x1fffe cells, 0x141667590..0x141767580; 0x141667588 is only the static table's last id, 0x140C37A40#L120-L123, while a name interned at load sits above it, bounded only by the token space 0x1fffd, 0x140C37D50#L64-L65); nameUtf8 null/empty lists all rules, otherwise only the named rule (exact script name) or status 7; writes a flat buffer of a 24-byte header (version 1, headerSize 24, ruleRecordSize 48, optionRecordSize 24, ruleCount, rulesOffset), 48-byte rule records (nameOffset, ruleId, titleOffset, dlcOffset, valueId, valueIndex, valueNameOffset, valueTextOffset, optionCount, optionsOffset, active, reserved), 24-byte option records (id, nameOffset, textOffset, descOffset, achievements flag byte at +16, altStartAchievements flag byte at +17, 2 reserved bytes, 1 reserved int at +20) and trailing NUL-terminated UTF-8 strings at byte offsets from the buffer start; -1 marks an absent field; buffer too small writes required bytes and nothing else; fails closed with status 5 when the DB, world cell, game-rule reader or token name wiring is unresolved or a call faults; plain copied values only, never a handle.
            public delegate* unmanaged[Cdecl]<nint, nint, int, int*, byte> ReadGameRules;
            // ReadDlc: GET /game/dlc and GET /game/dlc/{name}: walks the engine DLC registry vector at DAT_141773660/+8 end (0x1408E4260 rows 0x28 bytes: std::string name at +0, u32 bit at +0x20) and asks the engine's own HasDlc test 0x1408E4A20 for each name; the clause aliases Reapers -> The Reaper's Due, Mystics and Monks and Mystics -> Monks And Mystics are resolved before the list lookup; nameUtf8 null/empty lists every known DLC, otherwise only the named one (canonical list name) or status 7 when the list has no such row; writes a flat buffer of a 20-byte header (version 1, headerSize 20, recordSize 12, dlcCount, recordsOffset), 12-byte records (nameOffset, active 0/1, reserved) and trailing NUL-terminated UTF-8 strings at byte offsets from the buffer start; buffer too small writes required bytes and nothing else; fails closed with status 5 when the DLC list, the HasDlc test or a row name is unresolved or the call faults; plain copied values only, never a handle.
            public delegate* unmanaged[Cdecl]<nint, nint, int, int*, byte> ReadDlc;
            // ConsoleCommand: POST /game/console on the game thread: requires the inGame phase and the session idler's console window (idler+0x6600, stored by the idler ctor 0x140665DA1; the console command table at console window+0x88, stored by 0x1403CA3E0 and read at 0x140665DC3), then runs one console line the way the console window (0x1403CB460) does: calls the engine console executor 0x1403F1050 with the command table, a scratch 0x28-byte result block (bool + std::string), the local human record from 0x14078E890 in both command-context slots and run-direct 0. The line is split on ASCII spaces exactly like the engine's splitter 0x140D5D0A0 (each space ends a token, empty tokens kept); the token vector is an array of 0x20-byte MSVC std::string entries built by the plugin. Status 0 or 4 carries the engine result flag and text: 0 ran (engine accepted), 4 engine rejected the command (for example Unknown command, Wrong number of arguments, Commands disabled during Ironman mode); kind-2 commands answer the engine's own Command broadcasted text while the session command queue runs the command on a later tick (the engine's server_console_command Execute 0x14079C630 re-enters 0x1403F1050 with run-direct 1). The result text is the engine's Windows-1252 message converted to UTF-8; a heap-allocated result string is freed through 0x1400B1800 (the same free the play route uses); *outOutputBytes receives the UTF-8 byte count excluding the NUL on 0 and 4, and the required count on 8 (output buffer too small, no text written (buffer[0] NUL)); status 1 launcher, 2 mainMenu, 3 phase unknown, 5 engine unavailable (console window, command table, human record, executor or string helpers unresolved), 6 faulted, 7 invalid request (null or empty command, longer than 512 bytes, or unusable output buffer); plain copied values only, never a handle.
            public delegate* unmanaged[Cdecl]<nint, nint, int, int*, byte> ConsoleCommand;
            // MinorTitleRoute: GET /game/minor-titles and GET /game/character/{id}/minor-titles and POST /game/character/{id}/minor-title on the game thread: operation 0 lists every title in the title database minor-title vector (database at the title cell plus 0x160, vector at +0x10/+0x18, skipping the empty ordinal-0 sentinel) and operation 1 lists the titles whose ordinal byte in the character record array at record+0xd0 is set; each definition name is the std::string at +0x298 and the allowed_to_hold/allowed_to_grant clause presence is the class word at +0x2f8/+0x358; writes a flat buffer of a 24-byte header (version 1, headerSize 24, recordSize 16, titleCount, recordsOffset 24, characterId 0 for operation 0 or the resolved id for operation 1), 16-byte records (nameOffset, ordinal, allowedToHold 0/1, allowedToGrant 0/1) and trailing NUL-terminated UTF-8 strings at byte offsets from the buffer start, buffer too small writes the required byte count and nothing else; operation 2 resolves characterId through the by-id lookup 0x1406E8480 and the title name through the title database finder 0x140A87680 and runs the engine give_minor_title grant 0x1401E9FF0 (character, definition, 1, 0) when grant is non-zero or the engine revoke 0x1401EAAB0 (character, definition, 0) when grant is 0, then reads the ordinal byte back and writes outOrdinal and outHeld (0/1) on 0; 0 does nothing to a title already held and revoke does nothing to one not held; refusals log one line; plain copied values only, never a handle.
            public delegate* unmanaged[Cdecl]<int, int, nint, int, nint, int, int*, int*, int*, byte> MinorTitleRoute;
            // ReadActiveEventsWithTooltips: GET /game/events/active?tooltips=1 on the game thread: the ReadActiveEvents buffer (16-byte header version 2, record size 112, count, reserved; 112-byte event records; trailing NUL-terminated UTF-8 strings) with each 16-byte option record fourth int as tooltipOffset instead of the reserved 0: -1 when the option has no tooltip line or the tooltip builder did not resolve (fail closed, no field), otherwise the byte offset of the rendered option tooltip text (empty string = no tooltip line, e.g. hidden_tooltip; custom_tooltip gives the line); each scripted option is built by FUN_1406C7520(event, out, window+0x60, rawIndex) (raw index bounds-checked against the event option vector at event+0x150..+0x158) after saving and restoring the context scratch +0xc8/+0xcc/+0xd0/+0xd5 that FUN_1406D0D70 mutates; default acknowledgement options (raw index -1) omit the tooltip; option clause strings already carry the engine [...] expansion and whitespace trim (FUN_1405634D0), and the result is decoded Windows-1252 to UTF-8; status byte and token rules as ReadActiveEvents; plain values only.
            public delegate* unmanaged[Cdecl]<nint, int, int*, int*, byte> ReadActiveEventsWithTooltips;
            // ReadCharacterOpinion: GET /game/character/{id}/opinion/{otherId} on the game thread: reads character id's opinion of otherId through the engine opinion body 0x1404124C0 (clamped -100..100, 100 for self) and walks the character record's opinion-pair map (record+0xad4..+0xadc, 0x18-byte entries keyed by target pointer, list object at +8) for the entry of otherId, collecting the list's active rows (row vector at list+0x10..+0x18; each 0x48-byte row carries the opinion-modifier definition at +0x30, count int16 at +0x3c and removal flag +0x43; the definition's script name is the std::string at +0x10 and its opinion value the int32 at +0x54); writes a flat buffer of a 32-byte header (version 1, headerSize 32, id, other, opinion, modifierCount, modifiersOffset -1 when none, reserved) followed by 12-byte modifier records (nameOffset, value, count) and trailing NUL-terminated UTF-8 strings at byte offsets from the buffer start; buffer too small writes required bytes and nothing else; counts are capped at 1024 rows; fails closed with status 5 when the by-id lookup or the opinion body did not resolve or faults or the pair map bounds are unreadable; plain copied values only, never a handle.
            public delegate* unmanaged[Cdecl]<int, int, nint, int, int*, byte> ReadCharacterOpinion;
            // SetDecisionHighPriority: Writes the decision is_high_prio bool at +0x91d and its +0x91e mirror by registered decision name, the two bytes the parser arm 0x140466370#L197-L204 writes; the tooltip read 0x140474930#L173-L174 and the toggle 0x140475010#L17-L18 read +0x91d.
            public delegate* unmanaged[Cdecl]<nint, int, byte> SetDecisionHighPriority;
            // ReadDecisionsWithTooltips: GET /game/decisions?tooltips=1 on the game thread: the ReadDecisions buffer with a 32-byte header version 2 (record size 48, decision count, character id, character name offset, 3 reserved ints) and 48-byte records (the version 1 32-byte prefix then four tooltip string offsets: descriptionOffset, effectsOffset, conditionsOffset, highPriorityOffset, each -1 when omitted for that decision) plus trailing NUL-terminated UTF-8 strings and int32 target ids; each character-scoped decision has four row hover strings built from the engine own headless bodies with the route character context: FUN_1404654C0(decision, out, context, emptyString) for the name hover description, FUN_140465890(decision, out, context) for the select_button effect lines with FUN_14086DF90(decision, out, 2, 0, null, 0, 1, 0xbf) modifier lines appended as two newlines + localised MODIFIERS + newline + list when non-empty, the inline allow clause at decision+0x428 and the optional pointer at decision+0x3c0 through vtable slot 0x60 (clause, out, context, 0, 0) prefixed with the A7 Y colour pair + localised CONDITIONS + A7 W colon newline for the info_icon conditions, and the localised HIGH_PRIO_ON/HIGH_PRIO_OFF key chosen from decision+0x91d for the important_button label (labels localised through FUN_1406996A0); the context scratch +0xc8/+0xcc/+0xd0/+0xd5 is saved and restored around every engine call (faults included) and every engine std::string is released with FUN_1400AF430; strings are decoded Windows-1252 to UTF-8 and trimmed like FUN_140D5CD20; an unresolved builder, localizer or destructor, or a fault, omits the tooltips (-1 offsets, list still ok, one warning line per read on a fault); non-character sections (title/settlement/trade_post/fort/hospital) omit tooltips; status byte and token rules as ReadDecisions; plain values only.
            public delegate* unmanaged[Cdecl]<nint, int, int*, int*, int, byte> ReadDecisionsWithTooltips;
            // QuitGame: POST /game/quit on the game thread: op 0 arms a clean engine exit after checking the phase (launcher, mainMenu or inGame; an unresolved world or idler cell is phase unknown) and the SDL_PushEvent exit entry (resolved lazily on the game thread at the first arm), without touching the SDL event queue; op 1 commits the armed quit by pushing the engine own SDL_QUIT event (type 0x100, the event the menu quit handlers 0x140711AE0#L42 and 0x1406507E0#L1976-L1981 push) through SDL_PushEvent, so the pump 0x140CF99A0#L68-L70 returns 1, the game loop 0x140C2E990#L50-L58 sets app+0x1E5 and app+0x198 and the main loop 0x140C2ED20#L53-L111 runs POPS_Shutdown, SteamAPI_Shutdown and exit(0); in the launcher phase the pump 1 sets the launcher exit flag at 0x140D76F90#L22-L24 and main returns 0; the HTTP route answers 200 before committing so the response is written first; plain values only, never a handle.
            public delegate* unmanaged[Cdecl]<int, byte> QuitGame;
            // ReturnToMenu: POST /game/return-to-menu on the game thread: requires the inGame phase (a live session idler at DAT_141666c08) and the resolved engine quit-to-menu entry 0x14064BA80 (the end-game QUIT_TO_MENU action its AgreeButton handler 0x14068A3E0#L9 calls), and calls it with the idler; it sets DAT_1416673F0 = DAT_141665da0 and idler+0x6611 = 1, and the next idler tick 0x1406507E0#L1720-L1860 stops the launch session transport, installs a fresh InitialSession, runs FUN_140389BB0 to rebuild the world with the main-menu view and constructs and installs a fresh main-menu frontend 0x14070A750 via 0x140C2E910, clearing DAT_141666c08 so the phase becomes mainMenu; idempotent while the request is pending on the same idler; plain values only, never a handle.
            public delegate* unmanaged[Cdecl]<byte> ReturnToMenu;
            // FireEventWithController: POST /game/event/{namespace}/{id} on the game thread: the console event fire in a fresh clean 0x108 console context whose receiver at context+0x48 is the active player (world+0x3F0) when characterId is 0 or the live character resolved by characterId through the by-id lookup 0x1406E8480 (status 9 when unknown or not valid, status 10 for a negative id) set through the engine character setter 0x1400EBA10 when characterId is positive; controller chooses CEvent::Fire's 5th argument: 0 auto passes null (the script/chain shape, so a human-controlled receiver gets its window and an AI receiver takes the engine AI chooser silently), 1 player passes the local human record resolved through 0x14078E890(world) (the console shape: a visible event on a non-active target opens its window and /game/events/choice answers it, while hidden events still take the engine AI gate 0x1406CE130#L166-L169; status 6 with no fire when the reader is unwired or the record is null), 2 ai passes null like auto (the engine AI-arm gate 0x1406CE130#L166-L169 checks the receiver's human-control bit before the 5th argument and param_6 only early-exits a non-human receiver at #L150-L151, so AI answers silently for a non-human receiver and a human-controlled receiver cannot be forced into the AI arm by any CEvent::Fire parameter and behaves as auto), and any other controller value answers status 10; requires the inGame phase, resolves namespace.id through the engine namespace table and id lookup 0x1406CF1B0, calls CEvent::Fire 0x1406CE130 synchronously with run_immediate 1 (the event trigger and on_action pre-trigger are skipped), refuses a province_event (status 7), destroys the context with 0x1406D3BC0 after the call; writes the event id and receiver character id on 0; status byte: 0 fired, 1 launcher, 2 mainMenu, 3 phase unknown, 4 no such event, 5 player character unavailable (characterId 0), 6 engine unavailable, 7 event kind not fireable, 8 fire faulted, 9 target character not found, 10 invalid request (negative id or controller outside 0..2); plain copied values only, never a handle.
            public delegate* unmanaged[Cdecl]<nint, int, int, int*, int*, byte> FireEventWithController;
            // SetDecisionConditionTooltip: Wraps a decision allow condition clause (the inline block at +0x428) in the engine trigger custom_tooltip class (vtable 0x1410B7350, base ctor 0x140AB6390, text key at +0x60) so the info_icon conditions hover renders the localised textKey line with the engine pass/fail bullet; refuses a foreign definition, a decision without an allow condition, an empty key and a block not holding exactly the registered clause.
            public delegate* unmanaged[Cdecl]<nint, nint, byte> SetDecisionConditionTooltip;
            // PushCharacterScope: Opens a clean 0x108 evaluation context rooted at a live character and pushes one thread-local clause attribution (modId and the context) so FireEvent, Check/Do, scope links and event targets work outside a hook body; refuses off-game-thread, null or dead characters, an unresolved scope engine or default cell, or a full nesting stack with one line and returns null.
            public delegate* unmanaged[Cdecl]<nint, nint, nint> PushCharacterScope;
            // PopCharacterScope: Closes the scope session PushCharacterScope opened on the game thread: restores the previous clause attribution and destroys the clean context; a null token is ignored, and anything but the active top token is refused with one line and nothing is popped.
            public delegate* unmanaged[Cdecl]<nint, void> PopCharacterScope;
            // RegisterJobTitle: Records a job_title field bag plus six clause bodies (allow, dismiss_trigger, gain_effect, lose_effect, retire_effect, death_effect) pushed into the definition embedded clause blocks after the registry append; a name the registry already answers writes its fields into that definition, refusing identity, ordinal, action-list and loader-cached flag changes; refuses a wrong kind, missing name/mod/fields, body without state, unknown field or duplicate declaration with one line each and leaves nothing queued.
            public delegate* unmanaged[Cdecl]<nint, nint, nint, int, int, nint, int, nint, nint, nint, nint, nint, nint, nint, nint, nint, nint, nint, nint, byte> RegisterJobTitle;
            // SetDefinitionClause: Records one explicit clause install for an existing or just-appended definition: resolves the kind descriptor and its embedded compound clause field, validates the target class word 0x18E and engine clause vtable, then either attaches the managed child after the original children (mode 0) or destroys the original children through vtable slot 0 and installs the managed child as the only child (mode 1), after the content append window; refuses a bad mode, missing body/state, duplicate install or bad clause target with one line naming mod, kind, definition and field.
            public delegate* unmanaged[Cdecl]<nint, nint, nint, nint, int, nint, nint, byte> SetDefinitionClause;
            // SetLawClause: Records one law clause or weighted block for the content window: slot 0-2 are the pointer-stored trigger clauses potential (+0x3b8), from_potential (+0x3a8) and third_party_potential (+0x3b0), slot 3-6 the inline weighted blocks ai_will_do (+0x608, float factor), default_selection (+0x698, int factor, also sets byte +0x921 = 1), third_party_score (+0x728, int factor) and ai_acceptance (+0x7b8, int factor plus yes_threshold +0x90 and show_maybe_for_human +0x94). After the content append window the pointer trigger creates its 0x60 block when null or clears and reuses an existing one, the weighted block clears its old trigger children and entries then fills them through SetScoreBlock; refuses a wrong slot, missing mod/name, body without state, trigger with modifier entries, acceptance fields on another slot, duplicate mod/law/slot or bad show_maybe with one line each.
            public delegate* unmanaged[Cdecl]<nint, nint, int, float, nint, nint, nint, int, int, int, byte> SetLawClause;
            // SetSuccessionVotingBlock: Records one succession_voting weighted-block replacement for the content window: slot 0 candidate_vote_score (+0x18), slot 1 elector_selection (+0xa8, keeps its subclass vtable, max_amount at +0x138 when hasMaxAmount is 1) and slot 2 elector_vote_strength (+0x140). After the content append window the embedded block clears its old base-trigger children and 0x68 entries, then fills the int factor, base trigger and entries through SetScoreBlock with factorIsFloat=false; refuses a wrong slot, missing mod/name, missing or unpaired body/state, entry body without state, max_amount on another slot, duplicate mod/name/slot or a refused declaration with one line each.
            public delegate* unmanaged[Cdecl]<nint, nint, int, int, int, int, nint, nint, nint, int, byte> SetSuccessionVotingBlock;
            // SetSuccessionVotingStances: Records the elector_stances replacement for the content window (vector +0x1d0): each 48-byte stance spec names the stance, its int factor at +0x88, icon at +0xb0, base trigger and modifier entries. After the content append window each stance is built as an owned 0xb8 object (ctor FUN_140a2da60 with the name, then SetScoreBlock with factorIsFloat=false and the icon), then the existing owned stance objects are destroyed through vtable slot 0 with flag 1 and the vector is rebuilt; on a build failure the existing stances are left untouched. Refuses missing mod/name, a stance with no name, bad counts, body/state mismatch, non-zero reserved word, duplicate mod/name declaration or a refused declaration with one line each.
            public delegate* unmanaged[Cdecl]<nint, nint, nint, int, byte> SetSuccessionVotingStances;
            // RegisterScoreValue: Registers a scripted score-value surface at Configure: mode 0 multiply override, 1 add-points override, 2 set override, 3 wrap, 4 add-modifier (original then add points), 5 define a new name. For modes 0-4 it finds the named common/scripted_score_values entry, takes one of its shared modifier objects as anchor, copies the anchor class vtable and patches slots 19/20 (+0x98 float apply, +0xA0 int apply) with one host thunk, swaps the anchor vptr (kept for rollback) and neuters the other shared modifiers for a whole override; mode 5 inserts a new 0x50 object with a host modifier into the engine map for blocks parsed after Configure. Refuses a missing name, an empty modifier list (add a placeholder modifier in the .txt), a duplicate (first wins), an illegal name, a body outside Configure or an unresolved engine row with one log line and patches nothing. The table entry stays immediate (it registers when called); Ck2Net.Api queues a ScoreValue during Configure and calls this entry after Configure returns, so 'at Configure' above describes the Api phase, not a call during Configure.
            public delegate* unmanaged[Cdecl]<nint, int, nint, nint, byte> RegisterScoreValue;
            // HasScoreValue: Answers whether the engine score-value name map holds the exact name at the singleton plus 0x480; a lookup miss is told apart from a real object by its class vtable, with no log line.
            public delegate* unmanaged[Cdecl]<nint, byte> HasScoreValue;
            // ReadContentFields: Reads an existing definition's readable descriptor fields (plain scalar, enum, bool, float, std::string/loc-key and string-list rows stored at a declared offset; clause delegates, weighted blocks, option/action lists, parent links and constant-int32 mode words are excluded) so a net.Thing(name, builder) declaration starts from the .txt-loaded values; resolves the kind through the content descriptor, the registry through its rva and the object through the descriptor find shape (name hash, token hash or token search); writes a flat buffer of a 16-byte header (version 1, headerSize 16, fieldCount, reserved) and 32-byte field records (nameOffset, type Ck2NetValueType, int64 integer or float bits, textOffset -1 none, itemsOffset -1 none, itemCount, reserved) followed by trailing NUL-terminated UTF-8 names and strings and each string list's int32 string offsets at itemsOffset; a readable field with no managed bag member (for example succession_voting max_amount) is still read into the bag and stays inert; unknown or missing kind/name answers 6; no existing definition or no registry in this process answers 1; buffer too small writes the required byte count and nothing else and answers 4; the string assign helper unresolved answers 5; read-only, plain copied values only, never a handle.
            public delegate* unmanaged[Cdecl]<nint, nint, nint, int, int*, byte> ReadContentFields;
            // SetContentWeightedBlock: Records one weighted-block replacement for a kind descriptor field whose row type is weighted-block (field script, e.g. council_position selection or default_selection): the field offset is looked up in the kind's descriptor rather than a per-kind slot table. After the content append window the embedded block clears its old base-trigger children and 0x68 entries through the shared block writer and fills the int factor, base trigger and entries through SetScoreBlock with factorIsFloat=false, keeping the block vtable. Refuses an unknown kind or field, a field that is not a weighted-block row, a missing mod/name, an unpaired body/state, an entry body without state, a missing entry array, a duplicate kind/mod/name/field or a refused declaration with one line each.
            public delegate* unmanaged[Cdecl]<nint, nint, nint, nint, int, nint, nint, nint, int, byte> SetContentWeightedBlock;
            // SetContentWeightedBlockFloat: Records one float-factor weighted-block replacement for a kind descriptor field whose row type is weighted-block (a float-factor block such as cb_type's worth blocks): the field offset is looked up in the kind's descriptor rather than a per-kind slot table. After the content append window the embedded block clears its old base-trigger children and 0x68 entries through the shared block writer and fills the 32-bit float factor at block+0x88, base trigger and entries through SetScoreBlock with factorIsFloat=true, keeping the block vtable. Refuses an unknown kind or field, a field that is not a weighted-block row, a missing mod/name, an unpaired body/state, an entry body without state, a missing entry array, a duplicate kind/mod/name/field or a refused declaration with one line each.
            public delegate* unmanaged[Cdecl]<nint, nint, nint, nint, float, nint, nint, nint, int, byte> SetContentWeightedBlockFloat;
            // RegisterDefinedTextV2: Records one defined_text provider whose entries and fallback carry either static text (a CSV localisation key or a literal carried as the entry key) or a scope-to-string callback body/state: 48-byte DefinedTextEntrySpecV2 entries {text, triggerBody, triggerState, weight, reserved, textBody, textState} plus fallback text/body/state; refuses a wrong kind, missing name/mod, entry with neither text nor callback or both, unpaired body/state, non-zero reserved word, duplicate name, name already held by a shipped provider, or a callback when the evaluator detour is not wired with one log line each; callback text needs the 0x140462F60 detour and a managed thunk returning a NUL-terminated UTF-8 answer.
            public delegate* unmanaged[Cdecl]<nint, nint, nint, nint, int, nint, nint, nint, byte, byte> RegisterDefinedTextV2;
            // CharacterName: Writes the character's own name (the MSVC std::string at character+0x38) decoded from Windows-1252 to UTF-8 into the buffer and nul-terminates it; 0 and an empty string for the empty handle; -1 for a null buffer, non-positive capacity, an undefined byte or a bad string layout.
            public delegate* unmanaged[Cdecl]<nint, byte*, int, int> CharacterName;
            // CharacterPrimaryTitle: Returns the character's primary landed title through the resolved engine primary-title body FUN_140200870 when the character is live and the returned title passes its own IsValid (+0x40); null for an empty or dead handle, an unlanded character (the empty-title singleton), an unresolved body or a fault; the argument is the character handle.
            public delegate* unmanaged[Cdecl]<nint, nint> CharacterPrimaryTitle;
            // ContentLookup: Resolves a content declaration reference by kind and name: kind is the descriptor kind (for example trait or building) or its manifest alias; a ledger row for the kind and name answers 1 when applied with its recorded engine id (an ordinal or the id field the kind carries, -1 when the kind has no engine id), 0 before the content window, and 2 when still declared or recorded after the window; with no ledger row it answers 0 before the content window and, after it, looks up an existing shipped definition through the kind registry and answers 1 with its id field, or 2 when no definition resolves; an unknown kind or a missing kind, name or outId answers 6; plain values only, no handle.
            public delegate* unmanaged[Cdecl]<nint, nint, int*, byte> ContentLookup;
            // SetSaveEventObserver: Installs the managed save-event observer thunk, called on the game thread from SaveEventObserver for Written, AutoWritten, LoadBegin, LoadEnd and the pump's SessionReset; null clears it, and without an observer the plugin behaves as before.
            public delegate* unmanaged[Cdecl]<nint, void> SetSaveEventObserver;
            // DeclareSprite: Records one sprite declaration for the content window: refuses outside a mod's Configure, a missing mod/name/source, a name failing the sprite-name rule (1..511 printable ASCII bytes, no path separators), a source failing the source-path rule (relative, 1..512 Unicode scalar values, no rooted or '..' segment or control character), a null or short options block, an unknown options version, a non-zero reserved word, an unknown transformKind, a loop count below -1, and a negative loopCount with the loop flag set, each with one line; nothing is queued on 0.
            public delegate* unmanaged[Cdecl]<nint, nint, nint, nint, byte> DeclareSprite;
            // HasSprite: Answers whether a CK2NET sprite of this exact name is pending or registered (1); 0 for a name never declared or refused (a refused declaration registers nothing, so tests read 0 once it has been refused).
            public delegate* unmanaged[Cdecl]<nint, byte> HasSprite;
            // ReadSpriteOptions: Reads the previous sprite definition's builder options so a net.Sprite override starts the builder from its state: an earlier pending, queued or registered CK2NET declaration of that exact name answers its declared PlayOnShow (1/0) and LoopCount (-1 container, 0 forever, n repeat count); otherwise the live engine sprite-type map lookup, for a frameAnimatedSpriteType (the engine vtable or the CK2NET patched copy) only, answers play_on_show (+0x18d) and looping (+0x18c: 1 maps to LoopCount 0, 0 has no builder value and answers -1); a plain or other sprite type answers the builder defaults (PlayOnShow 1, LoopCount -1); no definition answers 1; writes nothing on a non-zero answer; read-only, plain scalars, never a handle.
            public delegate* unmanaged[Cdecl]<nint, int*, int*, byte> ReadSpriteOptions;
            // HasGlobalFlag: Answers whether the bare flag name is in the world's flag store at world+0x68; probes the flag intern table under the reader lock without inserting, so an unknown name is 0 and stays absent; a null or empty name is 0 with no line, an unresolved world or unreadable store answers 0 with one line.
            public delegate* unmanaged[Cdecl]<nint, byte> HasGlobalFlag;
            // SetGlobalFlag: Interns the bare flag name (inserting on a miss and advancing the id counter) and sets it in the world's flag store at world+0x68, stamping or refreshing its date through the engine flag set body (FUN_140700d00); a null or empty name is a no-op with no line, an unresolved world or unreadable store writes nothing with one line.
            public delegate* unmanaged[Cdecl]<nint, void> SetGlobalFlag;
            // ClearGlobalFlag: Clears the bare flag name from the world's flag store at world+0x68 by probing the intern table only; an unknown name is a no-op and interns nothing; an unresolved world or unreadable store writes nothing with one line.
            public delegate* unmanaged[Cdecl]<nint, void> ClearGlobalFlag;
            // ModifierDaysLeft: Reads the remaining duration of a held character modifier: resolves the name, finds the instance whose +0x10 is the definition, clears *outDays to -2 and writes -1 for a permanent modifier (expiry at or below the 1.1.1 sentinel 0x29C77F8) or the remaining whole days (expiry - now)/0x18 clamped at 0 against the engine date accessor; answers 1 held and 0 for an empty or dead character, no record, unknown name (one line per name) or an unheld modifier.
            public delegate* unmanaged[Cdecl]<nint, nint, int*, byte> ModifierDaysLeft;
            // ModifierReduceDays: Subtracts days (>= 1) from the remaining duration of a held character modifier and removes it outright through the engine remove body when the remainder is <= 0 or at the sentinel, otherwise writes the new expiry int at entry+0x18; a permanent modifier answers 3 untouched; answers 1 changed (*outDays days left), 2 removed (*outDays 0), 0 refused (days < 1, empty/dead character, no record, unknown name, not held, missing date accessor, ceiling/overflow or fault; nothing written).
            public delegate* unmanaged[Cdecl]<nint, nint, int, int*, int> ModifierReduceDays;
            // ModifierExtendDays: Adds days (>= 1) to the remaining duration of a held character modifier by writing the new expiry int at entry+0x18 while it stays at or below the last date word whose float year product is exact (446453376); a permanent modifier answers 3 untouched; answers 1 changed (*outDays days left), 3 no deadline, 0 refused (days < 1, over the ceiling, empty/dead character, no record, unknown name, not held, missing date accessor or fault; nothing written); 2 removed is never answered.
            public delegate* unmanaged[Cdecl]<nint, nint, int, int*, int> ModifierExtendDays;
            // FlagDaysLeft: Reads the remaining days of a held timed character flag from the date vector parallel to the character flag store ids: probes the bare name without inserting, clears *outDays to -2 and writes -1 for a held flag with no future deadline (date word at or before now) or the whole days (deadline - now)/0x18 for a deadline after now; answers 1 held and 0 for not held, unknown name, an empty or dead character, no record, an unwired date accessor or a fault.
            public delegate* unmanaged[Cdecl]<nint, nint, int*, byte> FlagDaysLeft;
            // SetTimedFlag: Sets the bare flag name on the character with a deadline now + days*0x18 by interning the name, setting it through the engine flag set body and overwriting its date word; an already held flag (plain or timed) becomes timed with the new deadline, overwriting the old one; refuses with one line and writes nothing when days < 1, the deadline exceeds 446453376 or the int32 range, the daily sweep hook is not installed, the date accessor is missing, or the engine faults.
            public delegate* unmanaged[Cdecl]<nint, nint, int, void> SetTimedFlag;
            // ReduceFlagDays: Subtracts days (>= 1) from the deadline of a held timed character flag (date word after now) and clears the flag outright through the engine flag clear body when the new deadline is at or before now; a held flag with no future deadline answers 3 untouched; answers 1 changed (*outDays days left), 2 removed (*outDays 0), 0 refused (days < 1, not held, unknown name, empty/dead character, no record, unwired date accessor or fault; nothing written).
            public delegate* unmanaged[Cdecl]<nint, nint, int, int*, int> ReduceFlagDays;
            // ExtendFlagDays: Adds days (>= 1) to the deadline of a held timed character flag (date word after now) by writing the new deadline date word; a held flag with no future deadline answers 3 untouched; answers 1 changed (*outDays days left), 3 no deadline, 0 refused (days < 1, new deadline over 446453376 or the int32 range, not held, unknown name, empty/dead character, no record, the daily sweep hook is not installed, unwired date accessor or fault; nothing written); 2 removed is never answered.
            public delegate* unmanaged[Cdecl]<nint, nint, int, int*, int> ExtendFlagDays;
            // HasArtifact: Answers whether the character owns any artifact of the named definition: resolves the name through the artifact registry hash and requires the definition's validity check, then scans the owned world id list at record+0xd3c comparing each live instance's definition pointer at +0xd0; type level, so two copies of one type answer 1; 0 for a null or empty name, empty or dead character, missing record, unknown name (one line) or a stale list id.
            public delegate* unmanaged[Cdecl]<nint, nint, byte> HasArtifact;
            // AddArtifact: Creates a new artifact instance for the named definition through the engine's artifact create and add bodies, sets its created date to today, and answers 1 only when the new world id survives the add (a non-stacking definition already owned destroys the new instance and answers 0 with one line); 0 for a null or empty name, empty or dead character, missing record or unknown name (one line).
            public delegate* unmanaged[Cdecl]<nint, nint, byte> AddArtifact;
            // DestroyArtifact: Destroys the first owned instance of the named artifact definition: resolves the name, requires the definition to be valid and not indestructible, removes the world id from the owner's list and frees the pool object; answers 1 when the id left the list and the object was freed, 0 for a null or empty name, empty or dead character, missing record, unknown name (one line), not owned or an indestructible definition (one line).
            public delegate* unmanaged[Cdecl]<nint, nint, byte> DestroyArtifact;
            // ArtifactSet: Returns the character's live owned artifact count and, when 0 <= index < count and the instance at that index is live, writes its 32-bit world id, its definition's script name into the caller buffer (nul-terminated) and the active and equipped bytes when those outputs are given; a dead or stale id leaves id -1 with an empty name so the walk skips it; clears the outputs to -1, an empty string and 0 on a miss, answers -1 for an unreadable character or record or a short name buffer, and a negative index is the count-only form.
            public delegate* unmanaged[Cdecl]<nint, int, int*, nint, int, nint, nint, int> ArtifactSet;
            // RegisterModifierProvider: Registers one Configure-time modifier provider under its mod: refuses a call outside a mod's Configure, a null body, an id failing the script-key text rule (lower-case [a-z0-9_.], no leading digit or hyphen, at most 511 bytes) and a repeated (mod, id) pair (first wins, the table holds 64) with one line each. body is the managed provider thunk: int __cdecl(void* character, void* state, sink, void* sinkState), where sink is void __cdecl(void* sinkState, const char* name, const int* milli) called once per contribution (the modifier definition name as UTF-8 and the block's 191 built-in slots in slot order as the engine's x1000 ints, both valid for the call only); it answers the number of contributions it delivered. The provider stays registered for the process; the character recalculation enumerates the registered providers and calls each body.
            public delegate* unmanaged[Cdecl]<nint, nint, nint, byte> RegisterModifierProvider;
            // InvalidateModifiers: Requests the character's modifier recalculation through the engine's dirty flush 0x1401B8100: writes the stale bit record+0xd6d |= 0x10 and the companion byte character+0x1c8 = 1 (the two the engine's own add and remove writers set, 0x1401B8160#L113-L118, 0x1401B8410#L42-L49), then calls the flush, which runs the recalculation 0x1401B9300 only when the bit is set (0x1401B8100#L17-L20); answers 1 only when the request was accepted for a live character with a record and the flush ran the recalculation, and 0 with one log line for an empty, dead or record-less character, an unwired entry, a call off the game thread or a fault, changing nothing on a refusal.
            public delegate* unmanaged[Cdecl]<nint, byte> InvalidateModifiers;
        }

        /// <summary>Fills every null table word with a fail-closed stub so no bound table has a null word.</summary>
        internal static void FillUnsetTableWords(ref Table table)
        {
            if (table.RegisterTrigger == null)
                table.RegisterTrigger = &RefuseAbiWord_0;
            if (table.RegisterEffect == null)
                table.RegisterEffect = &RefuseAbiWord_0;
            if (table.GetId == null)
                table.GetId = &RefuseAbiWord_1;
            if (table.IsValid == null)
                table.IsValid = &RefuseAbiWord_2;
            if (table.GetAge == null)
                table.GetAge = &RefuseAbiWord_1;
            if (table.GetPiety == null)
                table.GetPiety = &RefuseAbiWord_1;
            if (table.GetWealth == null)
                table.GetWealth = &RefuseAbiWord_3;
            if (table.GetPrestige == null)
                table.GetPrestige = &RefuseAbiWord_1;
            if (table.IsLanded == null)
                table.IsLanded = &RefuseAbiWord_2;
            if (table.InCommand == null)
                table.InCommand = &RefuseAbiWord_2;
            if (table.HasTrait == null)
                table.HasTrait = &RefuseAbiWord_4;
            if (table.HasFlag == null)
                table.HasFlag = &RefuseAbiWord_4;
            if (table.HasVariable == null)
                table.HasVariable = &RefuseAbiWord_4;
            if (table.GetVariable == null)
                table.GetVariable = &RefuseAbiWord_5;
            if (table.AddVariable == null)
                table.AddVariable = &RefuseAbiWord_6;
            if (table.SetVariable == null)
                table.SetVariable = &RefuseAbiWord_6;
            if (table.AddTrait == null)
                table.AddTrait = &RefuseAbiWord_7;
            if (table.SetFlag == null)
                table.SetFlag = &RefuseAbiWord_7;
            if (table.SetWealth == null)
                table.SetWealth = &RefuseAbiWord_8;
            if (table.OpinionOf == null)
                table.OpinionOf = &RefuseAbiWord_5;
            if (table.Random == null)
                table.Random = &RefuseAbiWord_9;
            if (table.Check == null)
                table.Check = &RefuseAbiWord_4;
            if (table.Do == null)
                table.Do = &RefuseAbiWord_7;
            if (table.Root == null)
                table.Root = &RefuseAbiWord_10;
            if (table.From == null)
                table.From = &RefuseAbiWord_10;
            if (table.Prev == null)
                table.Prev = &RefuseAbiWord_10;
            if (table.Log == null)
                table.Log = &RefuseAbiWord_11;
            if (table.RegisterDecision == null)
                table.RegisterDecision = &RefuseAbiWord_12;
            if (table.RegisterEvent == null)
                table.RegisterEvent = &RefuseAbiWord_13;
            if (table.FireEvent == null)
                table.FireEvent = &RefuseAbiWord_4;
            if (table.ScopeLink == null)
                table.ScopeLink = &RefuseAbiWord_14;
            if (table.ClearFlag == null)
                table.ClearFlag = &RefuseAbiWord_7;
            if (table.ContainerCount == null)
                table.ContainerCount = &RefuseAbiWord_15;
            if (table.ContainerStep == null)
                table.ContainerStep = &RefuseAbiWord_16;
            if (table.TitleRank == null)
                table.TitleRank = &RefuseAbiWord_1;
            if (table.IsValidScope == null)
                table.IsValidScope = &RefuseAbiWord_17;
            if (table.BaseRead == null)
                table.BaseRead = &RefuseAbiWord_18;
            if (table.BaseWrite == null)
                table.BaseWrite = &RefuseAbiWord_19;
            if (table.GetLearning == null)
                table.GetLearning = &RefuseAbiWord_1;
            if (table.GetMartial == null)
                table.GetMartial = &RefuseAbiWord_1;
            if (table.GetTier == null)
                table.GetTier = &RefuseAbiWord_1;
            if (table.HasLaw == null)
                table.HasLaw = &RefuseAbiWord_4;
            if (table.TraitSet == null)
                table.TraitSet = &RefuseAbiWord_20;
            if (table.RemoveTrait == null)
                table.RemoveTrait = &RefuseAbiWord_7;
            if (table.ReligionOf == null)
                table.ReligionOf = &RefuseAbiWord_21;
            if (table.ReligionName == null)
                table.ReligionName = &RefuseAbiWord_22;
            if (table.ReligionNamed == null)
                table.ReligionNamed = &RefuseAbiWord_23;
            if (table.CultureOf == null)
                table.CultureOf = &RefuseAbiWord_24;
            if (table.CultureName == null)
                table.CultureName = &RefuseAbiWord_25;
            if (table.CultureNamed == null)
                table.CultureNamed = &RefuseAbiWord_24;
            if (table.TitleGet == null)
                table.TitleGet = &RefuseAbiWord_26;
            if (table.TitleName == null)
                table.TitleName = &RefuseAbiWord_25;
            if (table.TitleId == null)
                table.TitleId = &RefuseAbiWord_1;
            if (table.HasModifier == null)
                table.HasModifier = &RefuseAbiWord_4;
            if (table.AddModifier == null)
                table.AddModifier = &RefuseAbiWord_27;
            if (table.RemoveModifier == null)
                table.RemoveModifier = &RefuseAbiWord_4;
            if (table.RemoveModifiers == null)
                table.RemoveModifiers = &RefuseAbiWord_2;
            if (table.DeclareContent == null)
                table.DeclareContent = &RefuseAbiWord_28;
            if (table.TitleHolder == null)
                table.TitleHolder = &RefuseAbiWord_10;
            if (table.TraitNamed == null)
                table.TraitNamed = &RefuseAbiWord_29;
            if (table.HasTraitId == null)
                table.HasTraitId = &RefuseAbiWord_17;
            if (table.ReligionId == null)
                table.ReligionId = &RefuseAbiWord_1;
            if (table.WorldSourceCount == null)
                table.WorldSourceCount = &RefuseAbiWord_30;
            if (table.WorldSourceStep == null)
                table.WorldSourceStep = &RefuseAbiWord_31;
            if (table.CharacterById == null)
                table.CharacterById = &RefuseAbiWord_26;
            if (table.SetEventTime == null)
                table.SetEventTime = &RefuseAbiWord_32;
            if (table.SetEventTimeModifiers == null)
                table.SetEventTimeModifiers = &RefuseAbiWord_33;
            if (table.SetDecisionExtra == null)
                table.SetDecisionExtra = &RefuseAbiWord_34;
            if (table.SetEventOptionScore == null)
                table.SetEventOptionScore = &RefuseAbiWord_34;
            if (table.TitleProvince == null)
                table.TitleProvince = &RefuseAbiWord_1;
            if (table.RegisterAction == null)
                table.RegisterAction = &RefuseAbiWord_35;
            if (table.GetDiplomacy == null)
                table.GetDiplomacy = &RefuseAbiWord_1;
            if (table.GetStewardship == null)
                table.GetStewardship = &RefuseAbiWord_1;
            if (table.GetIntrigue == null)
                table.GetIntrigue = &RefuseAbiWord_1;
            if (table.RegisterEventNamespace == null)
                table.RegisterEventNamespace = &RefuseAbiWord_1;
            if (table.RegisterEventAt == null)
                table.RegisterEventAt = &RefuseAbiWord_36;
            if (table.SetEffectTooltip == null)
                table.SetEffectTooltip = &RefuseAbiWord_37;
            if (table.TitleHasBuilding == null)
                table.TitleHasBuilding = &RefuseAbiWord_4;
            if (table.SetEventImmediate == null)
                table.SetEventImmediate = &RefuseAbiWord_35;
            if (table.RegisterBuilding == null)
                table.RegisterBuilding = &RefuseAbiWord_38;
            if (table.FireEventDelayed == null)
                table.FireEventDelayed = &RefuseAbiWord_39;
            if (table.SaveEventTarget == null)
                table.SaveEventTarget = &RefuseAbiWord_33;
            if (table.ResolveEventTarget == null)
                table.ResolveEventTarget = &RefuseAbiWord_40;
            if (table.Married == null)
                table.Married = &RefuseAbiWord_2;
            if (table.SameSex == null)
                table.SameSex = &RefuseAbiWord_4;
            if (table.OppositeSex == null)
                table.OppositeSex = &RefuseAbiWord_4;
            if (table.Ai == null)
                table.Ai = &RefuseAbiWord_2;
            if (table.SetEventKind == null)
                table.SetEventKind = &RefuseAbiWord_17;
            if (table.SetEventVisuals == null)
                table.SetEventVisuals = &RefuseAbiWord_35;
            if (table.SetDecisionIcon == null)
                table.SetDecisionIcon = &RefuseAbiWord_4;
            if (table.AddOpinion == null)
                table.AddOpinion = &RefuseAbiWord_41;
            if (table.AddFriend == null)
                table.AddFriend = &RefuseAbiWord_7;
            if (table.AddRival == null)
                table.AddRival = &RefuseAbiWord_7;
            if (table.AddLover == null)
                table.AddLover = &RefuseAbiWord_7;
            if (table.HasHeresies == null)
                table.HasHeresies = &RefuseAbiWord_2;
            if (table.HasDlc == null)
                table.HasDlc = &RefuseAbiWord_4;
            if (table.HasGameRule == null)
                table.HasGameRule = &RefuseAbiWord_35;
            if (table.AddBetrothal == null)
                table.AddBetrothal = &RefuseAbiWord_7;
            if (table.RevealPlot == null)
                table.RevealPlot = &RefuseAbiWord_7;
            if (table.FireEventFrom == null)
                table.FireEventFrom = &RefuseAbiWord_35;
            if (table.IsFriend == null)
                table.IsFriend = &RefuseAbiWord_4;
            if (table.IsRival == null)
                table.IsRival = &RefuseAbiWord_4;
            if (table.IsSibling == null)
                table.IsSibling = &RefuseAbiWord_4;
            if (table.IsLiegeOrAbove == null)
                table.IsLiegeOrAbove = &RefuseAbiWord_4;
            if (table.IsAtLocation == null)
                table.IsAtLocation = &RefuseAbiWord_17;
            if (table.IsAlive == null)
                table.IsAlive = &RefuseAbiWord_2;
            if (table.IsPowerfulVassal == null)
                table.IsPowerfulVassal = &RefuseAbiWord_2;
            if (table.LocationProvince == null)
                table.LocationProvince = &RefuseAbiWord_1;
            if (table.IsLover == null)
                table.IsLover = &RefuseAbiWord_4;
            if (table.IsFemale == null)
                table.IsFemale = &RefuseAbiWord_2;
            if (table.IsPatrician == null)
                table.IsPatrician = &RefuseAbiWord_2;
            if (table.IsHeretic == null)
                table.IsHeretic = &RefuseAbiWord_2;
            if (table.IsCloseRelative == null)
                table.IsCloseRelative = &RefuseAbiWord_4;
            if (table.IsMotherOf == null)
                table.IsMotherOf = &RefuseAbiWord_4;
            if (table.RegisterMinorTitle == null)
                table.RegisterMinorTitle = &RefuseAbiWord_42;
            if (table.HasMinorTitle == null)
                table.HasMinorTitle = &RefuseAbiWord_4;
            if (table.HasJobTitle == null)
                table.HasJobTitle = &RefuseAbiWord_4;
            if (table.HasPlot == null)
                table.HasPlot = &RefuseAbiWord_4;
            if (table.NumOfCountTitles == null)
                table.NumOfCountTitles = &RefuseAbiWord_1;
            if (table.Prisoner == null)
                table.Prisoner = &RefuseAbiWord_2;
            if (table.AddFertility == null)
                table.AddFertility = &RefuseAbiWord_17;
            if (table.AddMilitaryTechPoints == null)
                table.AddMilitaryTechPoints = &RefuseAbiWord_17;
            if (table.AddEconomyTechPoints == null)
                table.AddEconomyTechPoints = &RefuseAbiWord_17;
            if (table.AddCultureTechPoints == null)
                table.AddCultureTechPoints = &RefuseAbiWord_17;
            if (table.SetEventTriggeredOnly == null)
                table.SetEventTriggeredOnly = &RefuseAbiWord_17;
            if (table.Death == null)
                table.Death = &RefuseAbiWord_35;
            if (table.GiveNickname == null)
                table.GiveNickname = &RefuseAbiWord_4;
            if (table.AddProvinceModifier == null)
                table.AddProvinceModifier = &RefuseAbiWord_43;
            if (table.RemoveProvinceModifier == null)
                table.RemoveProvinceModifier = &RefuseAbiWord_44;
            if (table.CreateCharacter == null)
                table.CreateCharacter = &RefuseAbiWord_45;
            if (table.ProvinceTechLevel == null)
                table.ProvinceTechLevel = &RefuseAbiWord_30;
            if (table.TitleAddBuilding == null)
                table.TitleAddBuilding = &RefuseAbiWord_4;
            if (table.TitleRemoveBuilding == null)
                table.TitleRemoveBuilding = &RefuseAbiWord_4;
            if (table.CharacterImprison == null)
                table.CharacterImprison = &RefuseAbiWord_2;
            if (table.AddModifierInherit == null)
                table.AddModifierInherit = &RefuseAbiWord_46;
            if (table.ScaledWealth == null)
                table.ScaledWealth = &RefuseAbiWord_17;
            if (table.ScaledWealthIs == null)
                table.ScaledWealthIs = &RefuseAbiWord_17;
            if (table.RegisterDecisionScoped == null)
                table.RegisterDecisionScoped = &RefuseAbiWord_47;
            if (table.AddActionEvent == null)
                table.AddActionEvent = &RefuseAbiWord_4;
            if (table.SocietyMemberOf == null)
                table.SocietyMemberOf = &RefuseAbiWord_4;
            if (table.SocietyRank == null)
                table.SocietyRank = &RefuseAbiWord_1;
            if (table.SocietyRankIs == null)
                table.SocietyRankIs = &RefuseAbiWord_33;
            if (table.RegisterDefinedText == null)
                table.RegisterDefinedText = &RefuseAbiWord_48;
            if (table.ProvinceCulture == null)
                table.ProvinceCulture = &RefuseAbiWord_26;
            if (table.ProvinceReligion == null)
                table.ProvinceReligion = &RefuseAbiWord_49;
            if (table.SetCulture == null)
                table.SetCulture = &RefuseAbiWord_4;
            if (table.SetReligion == null)
                table.SetReligion = &RefuseAbiWord_4;
            if (table.Abdicate == null)
                table.Abdicate = &RefuseAbiWord_50;
            if (table.Banish == null)
                table.Banish = &RefuseAbiWord_2;
            if (table.ScopeProvince == null)
                table.ScopeProvince = &RefuseAbiWord_1;
            if (table.ScopeFromfromTitle == null)
                table.ScopeFromfromTitle = &RefuseAbiWord_10;
            if (table.SetDecisionFields == null)
                table.SetDecisionFields = &RefuseAbiWord_51;
            if (table.SetEffectStatements == null)
                table.SetEffectStatements = &RefuseAbiWord_52;
            if (table.RegisterTriggerOverride == null)
                table.RegisterTriggerOverride = &RefuseAbiWord_0;
            if (table.RegisterEffectOverride == null)
                table.RegisterEffectOverride = &RefuseAbiWord_0;
            if (table.CallOriginalTrigger == null)
                table.CallOriginalTrigger = &RefuseAbiWord_53;
            if (table.CallOriginalEffect == null)
                table.CallOriginalEffect = &RefuseAbiWord_54;
            if (table.SetGameThreadExecutor == null)
                table.SetGameThreadExecutor = &RefuseAbiWord_55;
            if (table.QueueGameThreadWork == null)
                table.QueueGameThreadWork = &RefuseAbiWord_1;
            if (table.ReadGameStatus == null)
                table.ReadGameStatus = &RefuseAbiWord_56;
            if (table.FireEventForPlayer == null)
                table.FireEventForPlayer = &RefuseAbiWord_57;
            if (table.GameTimeWrite == null)
                table.GameTimeWrite = &RefuseAbiWord_58;
            if (table.GetSaveDirectory == null)
                table.GetSaveDirectory = &RefuseAbiWord_15;
            if (table.LoadSave == null)
                table.LoadSave = &RefuseAbiWord_59;
            if (table.LauncherPlay == null)
                table.LauncherPlay = &RefuseAbiWord_53;
            if (table.ReadActiveSaveDirectory == null)
                table.ReadActiveSaveDirectory = &RefuseAbiWord_15;
            if (table.CaptureScreenshot == null)
                table.CaptureScreenshot = &RefuseAbiWord_60;
            if (table.ReadActiveEvents == null)
                table.ReadActiveEvents = &RefuseAbiWord_61;
            if (table.SelectActiveEventOption == null)
                table.SelectActiveEventOption = &RefuseAbiWord_17;
            if (table.ArmFrontendLaunch == null)
                table.ArmFrontendLaunch = &RefuseAbiWord_53;
            if (table.LoadSaveWithPlayer == null)
                table.LoadSaveWithPlayer = &RefuseAbiWord_62;
            if (table.ReadDecisions == null)
                table.ReadDecisions = &RefuseAbiWord_63;
            if (table.TakeDecision == null)
                table.TakeDecision = &RefuseAbiWord_61;
            if (table.ReadCharacter == null)
                table.ReadCharacter = &RefuseAbiWord_64;
            if (table.ReadTitle == null)
                table.ReadTitle = &RefuseAbiWord_65;
            if (table.SetTitleBuilding == null)
                table.SetTitleBuilding = &RefuseAbiWord_66;
            if (table.ReadRulers == null)
                table.ReadRulers = &RefuseAbiWord_67;
            if (table.PlayCharacter == null)
                table.PlayCharacter = &RefuseAbiWord_68;
            if (table.FireEventForCharacter == null)
                table.FireEventForCharacter = &RefuseAbiWord_61;
            if (table.ReadContent == null)
                table.ReadContent = &RefuseAbiWord_69;
            if (table.ReadGameRules == null)
                table.ReadGameRules = &RefuseAbiWord_69;
            if (table.ReadDlc == null)
                table.ReadDlc = &RefuseAbiWord_69;
            if (table.ConsoleCommand == null)
                table.ConsoleCommand = &RefuseAbiWord_69;
            if (table.MinorTitleRoute == null)
                table.MinorTitleRoute = &RefuseAbiWord_70;
            if (table.ReadActiveEventsWithTooltips == null)
                table.ReadActiveEventsWithTooltips = &RefuseAbiWord_61;
            if (table.ReadCharacterOpinion == null)
                table.ReadCharacterOpinion = &RefuseAbiWord_65;
            if (table.SetDecisionHighPriority == null)
                table.SetDecisionHighPriority = &RefuseAbiWord_17;
            if (table.ReadDecisionsWithTooltips == null)
                table.ReadDecisionsWithTooltips = &RefuseAbiWord_63;
            if (table.QuitGame == null)
                table.QuitGame = &RefuseAbiWord_71;
            if (table.ReturnToMenu == null)
                table.ReturnToMenu = &RefuseAbiWord_53;
            if (table.FireEventWithController == null)
                table.FireEventWithController = &RefuseAbiWord_72;
            if (table.SetDecisionConditionTooltip == null)
                table.SetDecisionConditionTooltip = &RefuseAbiWord_4;
            if (table.PushCharacterScope == null)
                table.PushCharacterScope = &RefuseAbiWord_73;
            if (table.PopCharacterScope == null)
                table.PopCharacterScope = &RefuseAbiWord_55;
            if (table.RegisterJobTitle == null)
                table.RegisterJobTitle = &RefuseAbiWord_74;
            if (table.SetDefinitionClause == null)
                table.SetDefinitionClause = &RefuseAbiWord_75;
            if (table.SetLawClause == null)
                table.SetLawClause = &RefuseAbiWord_76;
            if (table.SetSuccessionVotingBlock == null)
                table.SetSuccessionVotingBlock = &RefuseAbiWord_77;
            if (table.SetSuccessionVotingStances == null)
                table.SetSuccessionVotingStances = &RefuseAbiWord_78;
            if (table.RegisterScoreValue == null)
                table.RegisterScoreValue = &RefuseAbiWord_0;
            if (table.HasScoreValue == null)
                table.HasScoreValue = &RefuseAbiWord_2;
            if (table.ReadContentFields == null)
                table.ReadContentFields = &RefuseAbiWord_79;
            if (table.SetContentWeightedBlock == null)
                table.SetContentWeightedBlock = &RefuseAbiWord_80;
            if (table.SetContentWeightedBlockFloat == null)
                table.SetContentWeightedBlockFloat = &RefuseAbiWord_81;
            if (table.RegisterDefinedTextV2 == null)
                table.RegisterDefinedTextV2 = &RefuseAbiWord_82;
            if (table.CharacterName == null)
                table.CharacterName = &RefuseAbiWord_25;
            if (table.CharacterPrimaryTitle == null)
                table.CharacterPrimaryTitle = &RefuseAbiWord_10;
            if (table.ContentLookup == null)
                table.ContentLookup = &RefuseAbiWord_83;
            if (table.SetSaveEventObserver == null)
                table.SetSaveEventObserver = &RefuseAbiWord_55;
            if (table.DeclareSprite == null)
                table.DeclareSprite = &RefuseAbiWord_51;
            if (table.HasSprite == null)
                table.HasSprite = &RefuseAbiWord_2;
            if (table.ReadSpriteOptions == null)
                table.ReadSpriteOptions = &RefuseAbiWord_57;
            if (table.HasGlobalFlag == null)
                table.HasGlobalFlag = &RefuseAbiWord_2;
            if (table.SetGlobalFlag == null)
                table.SetGlobalFlag = &RefuseAbiWord_55;
            if (table.ClearGlobalFlag == null)
                table.ClearGlobalFlag = &RefuseAbiWord_55;
            if (table.ModifierDaysLeft == null)
                table.ModifierDaysLeft = &RefuseAbiWord_83;
            if (table.ModifierReduceDays == null)
                table.ModifierReduceDays = &RefuseAbiWord_84;
            if (table.ModifierExtendDays == null)
                table.ModifierExtendDays = &RefuseAbiWord_84;
            if (table.FlagDaysLeft == null)
                table.FlagDaysLeft = &RefuseAbiWord_83;
            if (table.SetTimedFlag == null)
                table.SetTimedFlag = &RefuseAbiWord_6;
            if (table.ReduceFlagDays == null)
                table.ReduceFlagDays = &RefuseAbiWord_84;
            if (table.ExtendFlagDays == null)
                table.ExtendFlagDays = &RefuseAbiWord_84;
            if (table.HasArtifact == null)
                table.HasArtifact = &RefuseAbiWord_4;
            if (table.AddArtifact == null)
                table.AddArtifact = &RefuseAbiWord_4;
            if (table.DestroyArtifact == null)
                table.DestroyArtifact = &RefuseAbiWord_4;
            if (table.ArtifactSet == null)
                table.ArtifactSet = &RefuseAbiWord_85;
            if (table.RegisterModifierProvider == null)
                table.RegisterModifierProvider = &RefuseAbiWord_35;
            if (table.InvalidateModifiers == null)
                table.InvalidateModifiers = &RefuseAbiWord_2;
        }

        /// <summary>True when every function word of the table is non-null.</summary>
        internal static bool AllWordsFilled(Table table)
        {
            return table.RegisterTrigger != null &&
                   table.RegisterEffect != null &&
                   table.GetId != null &&
                   table.IsValid != null &&
                   table.GetAge != null &&
                   table.GetPiety != null &&
                   table.GetWealth != null &&
                   table.GetPrestige != null &&
                   table.IsLanded != null &&
                   table.InCommand != null &&
                   table.HasTrait != null &&
                   table.HasFlag != null &&
                   table.HasVariable != null &&
                   table.GetVariable != null &&
                   table.AddVariable != null &&
                   table.SetVariable != null &&
                   table.AddTrait != null &&
                   table.SetFlag != null &&
                   table.SetWealth != null &&
                   table.OpinionOf != null &&
                   table.Random != null &&
                   table.Check != null &&
                   table.Do != null &&
                   table.Root != null &&
                   table.From != null &&
                   table.Prev != null &&
                   table.Log != null &&
                   table.RegisterDecision != null &&
                   table.RegisterEvent != null &&
                   table.FireEvent != null &&
                   table.ScopeLink != null &&
                   table.ClearFlag != null &&
                   table.ContainerCount != null &&
                   table.ContainerStep != null &&
                   table.TitleRank != null &&
                   table.IsValidScope != null &&
                   table.BaseRead != null &&
                   table.BaseWrite != null &&
                   table.GetLearning != null &&
                   table.GetMartial != null &&
                   table.GetTier != null &&
                   table.HasLaw != null &&
                   table.TraitSet != null &&
                   table.RemoveTrait != null &&
                   table.ReligionOf != null &&
                   table.ReligionName != null &&
                   table.ReligionNamed != null &&
                   table.CultureOf != null &&
                   table.CultureName != null &&
                   table.CultureNamed != null &&
                   table.TitleGet != null &&
                   table.TitleName != null &&
                   table.TitleId != null &&
                   table.HasModifier != null &&
                   table.AddModifier != null &&
                   table.RemoveModifier != null &&
                   table.RemoveModifiers != null &&
                   table.DeclareContent != null &&
                   table.TitleHolder != null &&
                   table.TraitNamed != null &&
                   table.HasTraitId != null &&
                   table.ReligionId != null &&
                   table.WorldSourceCount != null &&
                   table.WorldSourceStep != null &&
                   table.CharacterById != null &&
                   table.SetEventTime != null &&
                   table.SetEventTimeModifiers != null &&
                   table.SetDecisionExtra != null &&
                   table.SetEventOptionScore != null &&
                   table.TitleProvince != null &&
                   table.RegisterAction != null &&
                   table.GetDiplomacy != null &&
                   table.GetStewardship != null &&
                   table.GetIntrigue != null &&
                   table.RegisterEventNamespace != null &&
                   table.RegisterEventAt != null &&
                   table.SetEffectTooltip != null &&
                   table.TitleHasBuilding != null &&
                   table.SetEventImmediate != null &&
                   table.RegisterBuilding != null &&
                   table.FireEventDelayed != null &&
                   table.SaveEventTarget != null &&
                   table.ResolveEventTarget != null &&
                   table.Married != null &&
                   table.SameSex != null &&
                   table.OppositeSex != null &&
                   table.Ai != null &&
                   table.SetEventKind != null &&
                   table.SetEventVisuals != null &&
                   table.SetDecisionIcon != null &&
                   table.AddOpinion != null &&
                   table.AddFriend != null &&
                   table.AddRival != null &&
                   table.AddLover != null &&
                   table.HasHeresies != null &&
                   table.HasDlc != null &&
                   table.HasGameRule != null &&
                   table.AddBetrothal != null &&
                   table.RevealPlot != null &&
                   table.FireEventFrom != null &&
                   table.IsFriend != null &&
                   table.IsRival != null &&
                   table.IsSibling != null &&
                   table.IsLiegeOrAbove != null &&
                   table.IsAtLocation != null &&
                   table.IsAlive != null &&
                   table.IsPowerfulVassal != null &&
                   table.LocationProvince != null &&
                   table.IsLover != null &&
                   table.IsFemale != null &&
                   table.IsPatrician != null &&
                   table.IsHeretic != null &&
                   table.IsCloseRelative != null &&
                   table.IsMotherOf != null &&
                   table.RegisterMinorTitle != null &&
                   table.HasMinorTitle != null &&
                   table.HasJobTitle != null &&
                   table.HasPlot != null &&
                   table.NumOfCountTitles != null &&
                   table.Prisoner != null &&
                   table.AddFertility != null &&
                   table.AddMilitaryTechPoints != null &&
                   table.AddEconomyTechPoints != null &&
                   table.AddCultureTechPoints != null &&
                   table.SetEventTriggeredOnly != null &&
                   table.Death != null &&
                   table.GiveNickname != null &&
                   table.AddProvinceModifier != null &&
                   table.RemoveProvinceModifier != null &&
                   table.CreateCharacter != null &&
                   table.ProvinceTechLevel != null &&
                   table.TitleAddBuilding != null &&
                   table.TitleRemoveBuilding != null &&
                   table.CharacterImprison != null &&
                   table.AddModifierInherit != null &&
                   table.ScaledWealth != null &&
                   table.ScaledWealthIs != null &&
                   table.RegisterDecisionScoped != null &&
                   table.AddActionEvent != null &&
                   table.SocietyMemberOf != null &&
                   table.SocietyRank != null &&
                   table.SocietyRankIs != null &&
                   table.RegisterDefinedText != null &&
                   table.ProvinceCulture != null &&
                   table.ProvinceReligion != null &&
                   table.SetCulture != null &&
                   table.SetReligion != null &&
                   table.Abdicate != null &&
                   table.Banish != null &&
                   table.ScopeProvince != null &&
                   table.ScopeFromfromTitle != null &&
                   table.SetDecisionFields != null &&
                   table.SetEffectStatements != null &&
                   table.RegisterTriggerOverride != null &&
                   table.RegisterEffectOverride != null &&
                   table.CallOriginalTrigger != null &&
                   table.CallOriginalEffect != null &&
                   table.SetGameThreadExecutor != null &&
                   table.QueueGameThreadWork != null &&
                   table.ReadGameStatus != null &&
                   table.FireEventForPlayer != null &&
                   table.GameTimeWrite != null &&
                   table.GetSaveDirectory != null &&
                   table.LoadSave != null &&
                   table.LauncherPlay != null &&
                   table.ReadActiveSaveDirectory != null &&
                   table.CaptureScreenshot != null &&
                   table.ReadActiveEvents != null &&
                   table.SelectActiveEventOption != null &&
                   table.ArmFrontendLaunch != null &&
                   table.LoadSaveWithPlayer != null &&
                   table.ReadDecisions != null &&
                   table.TakeDecision != null &&
                   table.ReadCharacter != null &&
                   table.ReadTitle != null &&
                   table.SetTitleBuilding != null &&
                   table.ReadRulers != null &&
                   table.PlayCharacter != null &&
                   table.FireEventForCharacter != null &&
                   table.ReadContent != null &&
                   table.ReadGameRules != null &&
                   table.ReadDlc != null &&
                   table.ConsoleCommand != null &&
                   table.MinorTitleRoute != null &&
                   table.ReadActiveEventsWithTooltips != null &&
                   table.ReadCharacterOpinion != null &&
                   table.SetDecisionHighPriority != null &&
                   table.ReadDecisionsWithTooltips != null &&
                   table.QuitGame != null &&
                   table.ReturnToMenu != null &&
                   table.FireEventWithController != null &&
                   table.SetDecisionConditionTooltip != null &&
                   table.PushCharacterScope != null &&
                   table.PopCharacterScope != null &&
                   table.RegisterJobTitle != null &&
                   table.SetDefinitionClause != null &&
                   table.SetLawClause != null &&
                   table.SetSuccessionVotingBlock != null &&
                   table.SetSuccessionVotingStances != null &&
                   table.RegisterScoreValue != null &&
                   table.HasScoreValue != null &&
                   table.ReadContentFields != null &&
                   table.SetContentWeightedBlock != null &&
                   table.SetContentWeightedBlockFloat != null &&
                   table.RegisterDefinedTextV2 != null &&
                   table.CharacterName != null &&
                   table.CharacterPrimaryTitle != null &&
                   table.ContentLookup != null &&
                   table.SetSaveEventObserver != null &&
                   table.DeclareSprite != null &&
                   table.HasSprite != null &&
                   table.ReadSpriteOptions != null &&
                   table.HasGlobalFlag != null &&
                   table.SetGlobalFlag != null &&
                   table.ClearGlobalFlag != null &&
                   table.ModifierDaysLeft != null &&
                   table.ModifierReduceDays != null &&
                   table.ModifierExtendDays != null &&
                   table.FlagDaysLeft != null &&
                   table.SetTimedFlag != null &&
                   table.ReduceFlagDays != null &&
                   table.ExtendFlagDays != null &&
                   table.HasArtifact != null &&
                   table.AddArtifact != null &&
                   table.DestroyArtifact != null &&
                   table.ArtifactSet != null &&
                   table.RegisterModifierProvider != null &&
                   table.InvalidateModifiers != null;
        }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_0(nint p0, int p1, nint p2, nint p3)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int RefuseAbiWord_1(nint p0)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_2(nint p0)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static long RefuseAbiWord_3(nint p0)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_4(nint p0, nint p1)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int RefuseAbiWord_5(nint p0, nint p1)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void RefuseAbiWord_6(nint p0, nint p1, int p2)
    { }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void RefuseAbiWord_7(nint p0, nint p1)
    { }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void RefuseAbiWord_8(nint p0, double p1)
    { }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int RefuseAbiWord_9(nint p0, int p1, int p2)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static nint RefuseAbiWord_10(nint p0)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void RefuseAbiWord_11(int p0, byte* p1, int p2)
    { }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_12(nint p0, nint p1, nint p2, nint p3, nint p4, nint p5, nint p6)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_13(nint p0, nint p1, nint p2, nint p3, nint p4, int p5, nint p6, int p7)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int RefuseAbiWord_14(nint p0, nint p1, nint p2, nint p3)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int RefuseAbiWord_15(nint p0, int p1)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int RefuseAbiWord_16(nint p0, int p1, int p2, nint p3)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_17(nint p0, int p1)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int RefuseAbiWord_18(nint p0, int p1, int p2, int p3, long* p4)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int RefuseAbiWord_19(nint p0, int p1, int p2, int p3, long p4)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int RefuseAbiWord_20(nint p0, int p1, int* p2)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int RefuseAbiWord_21(nint p0, int p1, int* p2, nint* p3, nint* p4)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int RefuseAbiWord_22(nint p0, int p1, byte* p2, int p3)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int RefuseAbiWord_23(nint p0, int p1, nint* p2)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int RefuseAbiWord_24(nint p0, nint* p1)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int RefuseAbiWord_25(nint p0, byte* p1, int p2)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int RefuseAbiWord_26(int p0, nint* p1)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_27(nint p0, nint p1, int p2, byte p3)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int RefuseAbiWord_28(nint p0, nint p1, nint p2, int p3, int p4, nint p5, int p6)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int RefuseAbiWord_29(nint p0, int* p1, nint* p2)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int RefuseAbiWord_30(int p0, nint p1)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int RefuseAbiWord_31(int p0, int p1, int* p2)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_32(nint p0, int p1, int p2)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_33(nint p0, nint p1, int p2)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_34(nint p0, int p1, float p2, nint p3, nint p4, nint p5, int p6)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_35(nint p0, nint p1, nint p2)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_36(nint p0, nint p1, int p2, nint p3, nint p4, nint p5, nint p6, int p7, nint p8, int p9)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_37(nint p0, int p1, int p2, nint p3)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_38(nint p0, nint p1, nint p2, int p3, int p4, nint p5, int p6, nint p7, nint p8, nint p9, nint p10)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_39(nint p0, nint p1, int p2, int p3)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static nint RefuseAbiWord_40(nint p0, nint p1, nint p2)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_41(nint p0, nint p1, nint p2, int p3, int p4, int p5)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_42(nint p0, nint p1, nint p2, int p3, int p4, nint p5, int p6, nint p7, nint p8, nint p9, nint p10, nint p11, nint p12, nint p13, nint p14)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_43(int p0, nint p1, int p2)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_44(int p0, nint p1)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static nint RefuseAbiWord_45(nint p0, Ck2NetRuntime.CreateCharacterSpecNative* p1)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_46(nint p0, nint p1, int p2, byte p3, byte p4)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_47(nint p0, nint p1, nint p2, nint p3, nint p4, nint p5, nint p6, nint p7)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_48(nint p0, nint p1, nint p2, nint p3, int p4, nint p5, byte p6)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int RefuseAbiWord_49(int p0, int* p1, nint* p2, nint* p3)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_50(nint p0, byte p1)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_51(nint p0, nint p1, nint p2, nint p3)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_52(nint p0, int p1, nint p2, int p3)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_53()
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void RefuseAbiWord_54()
    { }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void RefuseAbiWord_55(nint p0)
    { }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_56(int* p0, byte* p1, int p2)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_57(nint p0, int* p1, int* p2)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_58(int* p0, int* p1)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_59(nint p0, int* p1)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_60(int p0, int p1, int p2, nint p3, int* p4)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_61(nint p0, int p1, int* p2, int* p3)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_62(nint p0, int p1, int p2, int* p3)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_63(nint p0, int p1, int* p2, int* p3, int p4)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_64(int p0, nint p1, int p2, int* p3)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_65(int p0, int p1, nint p2, int p3, int* p4)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_66(int p0, int p1, nint p2, int p3, int* p4, int* p5)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_67(nint p0, int p1, int p2, nint p3, int p4, int* p5)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_68(int p0, int* p1)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_69(nint p0, nint p1, int p2, int* p3)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_70(int p0, int p1, nint p2, int p3, nint p4, int p5, int* p6, int* p7, int* p8)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_71(int p0)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_72(nint p0, int p1, int p2, int* p3, int* p4)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static nint RefuseAbiWord_73(nint p0, nint p1)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_74(nint p0, nint p1, nint p2, int p3, int p4, nint p5, int p6, nint p7, nint p8, nint p9, nint p10, nint p11, nint p12, nint p13, nint p14, nint p15, nint p16, nint p17, nint p18)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_75(nint p0, nint p1, nint p2, nint p3, int p4, nint p5, nint p6)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_76(nint p0, nint p1, int p2, float p3, nint p4, nint p5, nint p6, int p7, int p8, int p9)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_77(nint p0, nint p1, int p2, int p3, int p4, int p5, nint p6, nint p7, nint p8, int p9)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_78(nint p0, nint p1, nint p2, int p3)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_79(nint p0, nint p1, nint p2, int p3, int* p4)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_80(nint p0, nint p1, nint p2, nint p3, int p4, nint p5, nint p6, nint p7, int p8)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_81(nint p0, nint p1, nint p2, nint p3, float p4, nint p5, nint p6, nint p7, int p8)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_82(nint p0, nint p1, nint p2, nint p3, int p4, nint p5, nint p6, nint p7, byte p8)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte RefuseAbiWord_83(nint p0, nint p1, int* p2)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int RefuseAbiWord_84(nint p0, nint p1, int p2, int* p3)
    { return 0; }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int RefuseAbiWord_85(nint p0, int p1, int* p2, nint p3, int p4, nint p5, nint p6)
    { return 0; }

    }
}
