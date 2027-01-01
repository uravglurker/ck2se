using System;

namespace Ck2Net.Api
{
    /// <summary>An opaque handle to a character, valid only for the duration of the hook call: do not store, capture or pass it to a timer.</summary>
    public readonly unsafe partial struct Character : IScopeHandle<Character>
    {
        private readonly Scope _scope;

        internal Character(Scope scope)
        {
            if (scope.Kind != ScopeKind.Character)
                throw new ArgumentException("a Character handle requires a Character scope", nameof(scope));
            _scope = scope;
        }

        static ScopeKind IScopeHandle<Character>.Kind => ScopeKind.Character;

        static Character IScopeHandle<Character>.FromScope(Scope scope) => new Character(scope);

        internal nint RawPointer => _scope.RawPointer;

        internal const int kHandMembers = 529;

        // Witnesses from members.csv's witness column, one per generated row named by the constant; the self-test refuses a mismatch.
        internal const int kIdWitness = 12905;

        internal const int kIsValidWitness = 19203;

        internal const int kDynastyWitness = 19721;

        internal const int kBaseFertilityWitness = 4515;

        internal const int kFertilityMilliWitness = 19738;

        // ABI 22 kind 6: 1 for a real dynasty, 0 for NO_DYNASTY or a refusal.
        private const int kDynastyValidityKind = 6;

        /// <summary>Resolves one navigation key from this character and returns the handle of the kind T names: one native call plus a kind compare, no allocation.</summary>
        public T Scope<T>(string key) where T : struct =>
            Ck2NetRuntime.ScopeValue<T>(RawPointer, key);

        /// <summary>Resolves one navigation key and returns the erased handle: its Kind says which concrete handle it is.</summary>
        public Scope Scope(string key) => Ck2NetRuntime.ScopeErased(RawPointer, key);

        /// <summary>The bool form of Scope{T}: true only when the link resolved to the kind T names.</summary>
        public bool TryScope<T>(string key, out T value) where T : struct =>
            Ck2NetRuntime.TryScopeValue(RawPointer, key, out value);

        /// <summary>Runs work in a clean evaluation context rooted at this character, so FireEvent, Check/Do, scope navigation and event targets work outside a hook body (for example inside request.OnGameThread work). Game-thread only; an off-thread call, an empty or dead character or an unwired scope engine writes one warning line and runs nothing, answering default. Work's own exception propagates after the scope closes.</summary>
        public T InScope<T>(Func<T> work)
        {
            ArgumentNullException.ThrowIfNull(work);
            if (!Ck2NetRuntime.EnterCharacterScope(RawPointer, out nint token))
                return default!;
            try
            {
                return work();
            }
            finally
            {
                Ck2NetRuntime.ExitCharacterScope(token);
            }
        }

        /// <summary>The void form of <see cref="InScope{T}"/>: the scope closes even when work throws.</summary>
        public void InScope(Action work)
        {
            ArgumentNullException.ThrowIfNull(work);
            InScope(() =>
            {
                work();
                return true;
            });
        }

        /// <summary>The character's stored given name (the MSVC std::string at character+0x38), decoded from the engine's Windows-1252 into UTF-8; string.Empty for an empty or unreadable handle.</summary>
        public string Name => _scope.Kind == ScopeKind.Character
            ? Ck2NetRuntime.CharacterName(RawPointer)
            : string.Empty;

        /// <summary>`wealth` (manifest WealthQ15 is the raw field): the treasury in gold, the Q15 int64 at
        /// record+0x1b4 read as raw / 32768.0. A write adds the difference through the engine's own income
        /// mutation as the nearest whole Q15 step, so `me.Wealth = me.Wealth` calls nothing and an exact double
        /// lands exactly. 0x1407FF400#L95-L98, 0x14055E6A0#L25-L26 (the conversion),
        /// 0x14055E6A0#L53-L77 (the money_in work)</summary>
        public double Wealth
        {
            get => Ck2NetRuntime.Host.GetWealth(RawPointer) / 32768.0;
            set => Ck2NetRuntime.Host.SetWealth(RawPointer, value);
        }

        /// <summary>`prestige` in script units (manifest PrestigeMilli is the raw int at record+0x1a4, thousandths).
        /// Not rounded: 399900 reads 399.9, so `>= 400` answers what the script's raw int compare answers. 0x140B0F8A0#L22, 0x1407FF400#L101-L118</summary>
        public double Prestige
        {
            get => ScriptUnits.FromMilliUnits(PrestigeMilli);
            set => PrestigeMilli = ScriptUnits.ToMilliUnits(value);
        }

        /// <summary>`piety` in script units (manifest PietyMilli is the raw int at record+0x1a8, thousandths).
        /// Not rounded, for the same compare as Prestige. 0x140B0FCF0#L22, 0x1407FF400#L112-L118</summary>
        public double Piety
        {
            get => ScriptUnits.FromMilliUnits(PietyMilli);
            set => PietyMilli = ScriptUnits.ToMilliUnits(value);
        }

        /// <summary>`fertility` in script units (manifest FertilityMilli is the raw int at record+0x198, thousandths).
        /// Read only: the engine recomputes the slot from the base +0x194 at 0x1401B9300#L1109, so a store is
        /// overwritten - AddFertility is the write. Not rounded, so `>= 0.5` answers what the clause's raw int
        /// compare answers. 0x140B0F670#L21</summary>
        public double Fertility => ScriptUnits.FromMilliUnits(FertilityMilli);

        /// <summary>`fertility = <delta>` (effect) in script units: adds the delta to the BASE at record+0x194 and
        /// lets the engine's own setter recompute the effective slot, so a later finalise that rebuilds +0x198 from
        /// the base keeps it. The script key is additive, which is why this is a method and not a setter.
        /// 0x1405A7820#L80-L83 (the add), 0x1401EF760#L13-L22 (the setter), 0x1401B9300#L1109 (the finalise)</summary>
        public void AddFertility(double delta) =>
            Ck2NetRuntime.AddFertility(RawPointer, ScriptUnits.ToMilliUnits(delta));

        /// <summary>`death = { death_reason = X killer = Y }`: one call records the death with its reason - the
        /// reason name is interned and the token written to character+0x1bc, the killer's id to +0x1b8, and the
        /// record's dead bit set (0x140591EA0#L73-L84). No reason is the arm's natural-death default 0x2e55. The
        /// name is interned like the block reader (0x140591DB0#L13-L20, 0x140C37D50): any name is accepted, so it
        /// should name a death type (a .txt type or a mod's own) for the reason to render and be counted - the member
        /// does not enforce it. The world's deferred-death flag is raised so the next tick runs the death
        /// (FUN_14077D1C0); an already-dead record is refused, and the writes are sequential with no rollback, the
        /// dead bit authoritative. 0x140591EA0 (vtable 0x14103CB60 slot 12).</summary>
        public void Die(Death? reason = null, Character? killer = null) =>
            Ck2NetRuntime.Die(RawPointer, reason?.Name, killer is Character k ? k.RawPointer : 0);

        /// <summary>`give_nickname = <name>`: the engine's writer queues the nickname request on the character
        /// (record+0xc8), with the scope character as the bare value's target (0x1405A6C50#L47-L58). 0x1401BD640.</summary>
        public void GiveNickname(Nickname nickname)
        {
            if (nickname is null)
                return;
            Ck2NetRuntime.GiveNickname(RawPointer, nickname.Name);
        }

        /// <summary>The same `give_nickname` over a nickname name string, for a value the mod does not hold as a
        /// <see cref="Nickname"/> definition.</summary>
        public void GiveNickname(string? name)
        {
            if (name is null)
                return;
            Ck2NetRuntime.GiveNickname(RawPointer, name);
        }

        /// <summary>`create_character = { ... }`: one call to the engine's own creator (0x1403629B0),
        /// which allocates a CCharacter and registers it in the world (0x140362B00); the returned
        /// handle is that world-owned character and outlives this call. The scope character supplies
        /// the culture/religion defaults and the race when the spec names none; the employer is the
        /// scope's court head at +0x130 (0x1405C1800#L12-L19, called at 0x1405C1940#L176) - the
        /// scope itself for a ruler, its host's court for a courtier.
        ///
        /// The script's `new_character = { ... }` block is not a second entry: run those statements
        /// on the returned handle. Null means one of the pre-flight refusals (no creator, an
        /// unresolved name, the scope's court head missing, or the pinned image's dynasty cells
        /// missing) and the reason was logged. A fault inside the creator after it registers the
        /// object is caught by the plugin and can leave a registered character the body did not
        /// finish. The execute body's remaining steps are the same call's: the name at +0x38
        /// (0x1405C1940#L199), the dynasty via 0x14020D440 (L426-L430), dna at +0x178 (L436-L441),
        /// the five attribute bytes (L457-L465), the trait list, then the finalise 0x1401B9300.</summary>
        public Character? CreateCharacter(CreateCharacterSpec? spec = null) =>
            Ck2NetRuntime.CreateCharacter(RawPointer, spec ?? new CreateCharacterSpec());

        /// <summary>`prisoner`: the record's +0xd6c bit 0x20, the flag `prisoner = yes` matches. The body also reads
        /// a captor nowhere: it is a record flag, not a jailer link. 0x140B265E0 (the trigger arm 0x140AB7957 builds
        /// it, vtable 0x1410AFBB0 slot 6)</summary>
        public bool IsPrisoner => Ck2NetRuntime.Host.Prisoner(RawPointer) != 0;

        /// <summary>`health` in script units (manifest HealthMilli is the raw int at record+0x1a0, thousandths).
        /// Read only, for the same recompute as Fertility (0x1401B9300#L1116); the save key `health` is the base
        /// slot, BaseHealth. 0x140B0EC30#L21</summary>
        public double Health => ScriptUnits.FromMilliUnits(HealthMilli);

        /// <summary>`score` in script units (manifest ScoreMilli is the raw int at record+0xb0 -> +0x40,
        /// thousandths). Read only: the display arm reads it there and divides by 1000 (0x1407FF400#L123-L131),
        /// the save writer prints the same node with /1000 via 0x140C30E80#L16-L22 (0x14022CC40#L774-L777), and
        /// the key has no trigger or effect, so there is no mutator. Not rounded: a stored 5000 answers 5.</summary>
        public double Score => ScriptUnits.FromMilliUnits(ScoreMilli);

        public bool IsLanded => Ck2NetRuntime.Host.IsLanded(RawPointer) != 0;

        /// <summary>`is_ruler`: the character's first realm title passes its own validity test; the engine falls back to the character's +0x70 vector, which this does not read. 0x140B1CCD0</summary>
        public bool IsRuler
        {
            get
            {
                foreach (Title title in Titles)
                    return title.IsValid;
                return false;
            }
        }

        /// <summary>`in_command`: the character leads an army - the engine's own test (0x1401AE040#L9-L18): the object at +0xcf0 answers through its vtable slot 9 first, then the record's +0xcf8 pointer; the trigger inlines the same read (0x140B1C8D0#L11-L25). A dead handle answers false</summary>
        public bool InCommand => Ck2NetRuntime.Host.InCommand(RawPointer) != 0;

        /// <summary>`society_member_of = &lt;society&gt;`: the character's society is that definition. The body reads the pool id at record+0xa94 (0x140B5B2A0#L41), takes the type pointer the pool object carries at +0xc8 and compares it with the resolved name's type (0x140B5B2A0#L55); the type's interned definition token at +0x310 is the identity (0x140A10700#L55), so this compares that name and never the localised text at +0x318. A character in no society answers false</summary>
        public bool SocietyMemberOf(string society) =>
            Ck2NetRuntime.SocietyMemberOf(RawPointer, society) != 0;

        /// <summary>The value `society_rank` compares: this character's rank (member+0x1c) in his own society, -1 when he is in none or the society's member list does not hold him (0x140A0B7C0#L12-L25, 0x140A08CD0#L13-L20, 0x140B5B660#L80-L88). **The operator and the membership are the port's**: the engine's bare `society_rank = N` is `rank &gt;= N` (token 1, 0x140ACE960#L15-L16) while `society_rank == N` is equality (#L30), and the clause answers false before it applies the operator when the character is not a member (0x140B5B660#L80-L89) - so a `!=` or `&lt;` translation must write `SocietyRank &gt;= 0 &amp;&amp; ...` itself, because -1 compared with `!=` answers true where the engine answers false</summary>
        public int SocietyRank => Ck2NetRuntime.SocietyRank(RawPointer);

        /// <summary>`society_rank = { society = &lt;society&gt; rank == &lt;rank&gt; }`: the block form, as its own read. The body resolves the named society and requires it to be the character's own before it asks the rank (0x140B5B660#L49-L88); equality only, so `rank &gt; N` in the block has no member. A character in no society, or in another one, answers false</summary>
        public bool SocietyRankIs(string society, int rank) =>
            Ck2NetRuntime.SocietyRankIs(RawPointer, society, rank) != 0;

        /// <summary>`trait` (manifest Trait): the engine's own trait-set test over the uint16 trait vector at +0x150..+0x158. 0x140B0E450#L41</summary>
        public bool HasTrait(string? name)
        {
            if (name is null)
                return false;
            var host = Ck2NetRuntime.Host;
            fixed (byte* utf8 = Ck2NetRuntime.Utf8Z(name))
                return host.HasTrait(RawPointer, (nint)utf8) != 0;
        }

        /// <summary>The same `trait` test over a trait Get resolved once: the engine's u16 vector scan against the handle's id, with no registry lookup.</summary>
        public bool HasTrait(Trait? trait) =>
            trait is not null && trait.IsValid && Ck2NetRuntime.HasTraitId(RawPointer, trait.Id);

        /// <summary>The same `trait` test over a content reference: resolves the id after the content window and scans the vector by id. False before the window and for an unresolved reference.</summary>
        public bool HasTrait(ContentRef? reference) =>
            reference is not null && reference.Resolve(out int id) && id >= 0 &&
            Ck2NetRuntime.HasTraitId(RawPointer, id);

        /// <summary>The character's traits, walked live - the same uint16 id vector HasTrait probes, re-read on every step.</summary>
        public TraitSpan Traits => new(RawPointer);

        /// <summary>`has_character_flag` (manifest HasCharacterFlag): the engine's flag probe, which interns nothing - a name this character does not hold is false and does not create the flag. 0x140B27120#L26</summary>
        public bool HasFlag(string? name)
        {
            if (name is null)
                return false;
            var host = Ck2NetRuntime.Host;
            fixed (byte* utf8 = Ck2NetRuntime.Utf8Z(name))
                return host.HasFlag(RawPointer, (nint)utf8) != 0;
        }

        /// <summary>`has_variable`: the name is in the character's own variable store.</summary>
        public bool HasVariable(string? name)
        {
            if (name is null)
                return false;
            var host = Ck2NetRuntime.Host;
            fixed (byte* utf8 = Ck2NetRuntime.Utf8Z(name))
                return host.HasVariable(RawPointer, (nint)utf8) != 0;
        }

        /// <summary>`check_variable`'s value in script units: the int32 at entry+0x20 over 1000, unrounded. A variable
        /// is thousandths on both sides, so `me.GetVariable("x") == 5` answers the clause's own int compare; the raw
        /// int32 is GetVariableMilli, and 0 is both an unset name and a stored 0. 0x140B01DA0#L55,L58-L78</summary>
        public double GetVariable(string name)
        {
            var host = Ck2NetRuntime.Host;
            fixed (byte* utf8 = Ck2NetRuntime.Utf8Z(name))
                return ScriptUnits.FromMilliUnits(host.GetVariable(RawPointer, (nint)utf8));
        }

        /// <summary>The same read as the raw int32 at entry+0x20, no conversion - what the save prints with /1000 and
        /// %1000 (0x140C30F30#L42-L48).</summary>
        public int GetVariableMilli(string name)
        {
            var host = Ck2NetRuntime.Host;
            fixed (byte* utf8 = Ck2NetRuntime.Utf8Z(name))
                return host.GetVariable(RawPointer, (nint)utf8);
        }

        /// <summary>`change_variable` in script units: the parsed value is added to the stored int32 as thousandths, so
        /// 5 adds 5000 and an unset name reads as 0 first. Wraps like the engine's int add; the raw add is
        /// AddVariableMilli. 0x1405A19F0#L83-L85</summary>
        public void AddVariable(string name, double value)
        {
            var host = Ck2NetRuntime.Host;
            fixed (byte* utf8 = Ck2NetRuntime.Utf8Z(name))
                host.AddVariable(RawPointer, (nint)utf8, ScriptUnits.ToMilliUnits(value));
        }

        /// <summary>The same add as a raw int32 delta at entry+0x20: no conversion, and the engine's wrap.</summary>
        public void AddVariableMilli(string name, int value)
        {
            var host = Ck2NetRuntime.Host;
            fixed (byte* utf8 = Ck2NetRuntime.Utf8Z(name))
                host.AddVariable(RawPointer, (nint)utf8, value);
        }

        /// <summary>`set_variable` in script units: replaces the int32 at entry+0x20 with the nearest thousandth, so 5
        /// stores 5000. The raw store is SetVariableMilli. 0x1405A1590#L66-L67</summary>
        public void SetVariable(string name, double value)
        {
            var host = Ck2NetRuntime.Host;
            fixed (byte* utf8 = Ck2NetRuntime.Utf8Z(name))
                host.SetVariable(RawPointer, (nint)utf8, ScriptUnits.ToMilliUnits(value));
        }

        /// <summary>The same replace as a raw int32: no conversion, and a stored 0 is what the save skips.</summary>
        public void SetVariableMilli(string name, int value)
        {
            var host = Ck2NetRuntime.Host;
            fixed (byte* utf8 = Ck2NetRuntime.Utf8Z(name))
                host.SetVariable(RawPointer, (nint)utf8, value);
        }

        /// <summary>`add_trait`: the trait exists on this character after the call. 0x14059D810#L165</summary>
        public void AddTrait(string name)
        {
            var host = Ck2NetRuntime.Host;
            fixed (byte* utf8 = Ck2NetRuntime.Utf8Z(name))
                host.AddTrait(RawPointer, (nint)utf8);
        }

        /// <summary>`remove_trait`: the trait is gone from this character. 0x14059EC60#L48</summary>
        public void RemoveTrait(string name)
        {
            var host = Ck2NetRuntime.Host;
            fixed (byte* utf8 = Ck2NetRuntime.Utf8Z(name))
                host.RemoveTrait(RawPointer, (nint)utf8);
        }

        /// <summary>`set_character_flag`: the flag exists on this character after the call. 0x140569C10#L52</summary>
        public void SetFlag(string name)
        {
            var host = Ck2NetRuntime.Host;
            fixed (byte* utf8 = Ck2NetRuntime.Utf8Z(name))
                host.SetFlag(RawPointer, (nint)utf8);
        }

        /// <summary>`clr_character_flag`: the flag is gone from this character. 0x140569D50#L52</summary>
        public void ClearFlag(string name)
        {
            var host = Ck2NetRuntime.Host;
            fixed (byte* utf8 = Ck2NetRuntime.Utf8Z(name))
                host.ClearFlag(RawPointer, (nint)utf8);
        }

        /// <summary>`has_artifact`: the character owns an artifact of the named definition (ABI 224).
        /// Type level: two copies of one type answer true; the count is NumOfArtifacts or
        /// Artifacts.Count. The name resolves live at the call, so a net.Artifact appended at the
        /// content window is visible. False for a null or unknown name, an empty or dead handle or
        /// a missing record (one log line for the handle, record and name refusals).</summary>
        public bool HasArtifact(string? name)
        {
            if (string.IsNullOrEmpty(name))
                return false;
            return Ck2NetRuntime.HasArtifact(RawPointer, name!) != 0;
        }

        /// <summary>`add_artifact = <name>` (ABI 225): creates a new instance of the named artifact
        /// definition through the engine's create and add bodies, with its created date set to
        /// today. A non-stacking definition already owned is refused (the engine destroys the new
        /// instance) with one log line; an unknown name, an empty or dead handle or a missing
        /// record are refused with one line. Like AddTrait this is void: nothing is thrown.</summary>
        public void AddArtifact(string name)
        {
            if (string.IsNullOrEmpty(name))
                return;
            Ck2NetRuntime.AddArtifact(RawPointer, name);
        }

        /// <summary>`destroy_artifact = <name>` (ABI 226): destroys the first owned instance of the
        /// named artifact definition through the engine's remove and free bodies. An indestructible
        /// definition, a type the character does not own, an unknown name, an empty or dead handle
        /// or a missing record are refused with one log line and change nothing. The force form
        /// (`unsafe_destroy_artifact`) is not exposed.</summary>
        public void DestroyArtifact(string? name)
        {
            if (string.IsNullOrEmpty(name))
                return;
            Ck2NetRuntime.DestroyArtifact(RawPointer, name!);
        }

        /// <summary>The character's owned artifacts, walked live (ABI 227 `ArtifactSet`). Each
        /// element is an OwnedArtifact: the 32-bit world id, the definition script name, and the
        /// active and equipped bytes. A dead id is skipped; Count is the list word.</summary>
        public ArtifactSpan Artifacts => new(RawPointer);

        /// <summary>Remaining whole days on a held timed character flag (ABI 220): `null` when not
        /// held, unknown or refused; -1 when held with no deadline (a plain flag, or a deadline at
        /// or before now); otherwise (deadline - now) / 0x18 whole days.</summary>
        public int? FlagDaysLeft(string? name)
        {
            if (string.IsNullOrEmpty(name))
                return null;
            int days = -2;
            return Ck2NetRuntime.FlagDaysLeft(RawPointer, name!, &days) != 0 ? days : null;
        }

        /// <summary>Sets the flag with a deadline now + days * 0x18 (ABI 221): an already held
        /// plain or timed flag becomes timed with this deadline (re-arm, overwrite). `days` below
        /// 1 is refused with one log line and writes nothing. The plain set is SetFlag(name).</summary>
        public void SetFlag(string name, int days)
        {
            if (string.IsNullOrEmpty(name))
                return;
            Ck2NetRuntime.SetTimedFlag(RawPointer, name, days);
        }

        /// <summary>Subtracts days (ABI 222) from a timed flag's deadline: the new deadline is
        /// written (Changed), or the flag is cleared through the engine flag clear body when the
        /// new deadline is at or before now (Removed). A held flag with no deadline answers
        /// NoDeadline, untouched; days below 1 is refused.</summary>
        public DurationChangeResult ReduceFlag(string? name, int days)
        {
            if (string.IsNullOrEmpty(name))
                return DurationChangeResult.Refused;
            int left = 0;
            return (DurationChangeResult)Ck2NetRuntime.ReduceFlagDays(RawPointer, name!, days, &left);
        }

        /// <summary>Adds days (ABI 223) to a timed flag's deadline by writing the new date word
        /// (Changed); a held flag with no deadline answers NoDeadline, untouched. Refused when days
        /// is below 1, the daily update hook is not installed or the new deadline passes
        /// 446453376. Never answers Removed.</summary>
        public DurationChangeResult ExtendFlag(string? name, int days)
        {
            if (string.IsNullOrEmpty(name))
                return DurationChangeResult.Refused;
            int left = 0;
            return (DurationChangeResult)Ck2NetRuntime.ExtendFlagDays(RawPointer, name!, days, &left);
        }

        /// <summary>`opinion` (manifest Opinion): the opinion this character holds of other, the number the script's opinion = { who = X value = N } compares. 0x1404124C0#L2657</summary>
        public int OpinionOf(Character other) =>
            Ck2NetRuntime.Host.OpinionOf(RawPointer, other.RawPointer);

        /// <summary>`opinion = { who = X value = N }` as an effect: N rows of the default temporary opinion, each worth 1, read back by OpinionOf. The engine has no negative row and adds one point to a pair with no relation yet before its count test, so the host refuses a non-positive value with one line. 0x140257E90#L33-L58</summary>
        public void AddOpinion(Character other, int value)
        {
            if (RawPointer == 0 || other.RawPointer == 0)
                return;
            Ck2NetRuntime.Host.AddOpinion(RawPointer, other.RawPointer, 0, value, 0, 0);
        }

        /// <summary>`opinion = { who = X modifier = name years = n }`: one row of a named opinion-modifier definition, expiring after the duration; 0 years and 0 months is eternal. An unknown name is refused with one line rather than the engine's silent fallback. 0x14056E840#L57-L81</summary>
        public void AddOpinion(Character other, string? modifier, int years = 0, int months = 0)
        {
            if (modifier is null || RawPointer == 0 || other.RawPointer == 0)
                return;
            var host = Ck2NetRuntime.Host;
            fixed (byte* utf8 = Ck2NetRuntime.Utf8Z(modifier))
                host.AddOpinion(RawPointer, other.RawPointer, (nint)utf8, 1, years, months);
        }

        /// <summary>`add_friend`: the engine's mutual friendship, the relation `any_friend` walks. 0x14024A020#L43</summary>
        public void AddFriend(Character other) =>
            Ck2NetRuntime.Host.AddFriend(RawPointer, other.RawPointer);

        /// <summary>`add_rival`: the engine's mutual rivalry, the relation `any_rival` walks. 0x14024A3D0#L43</summary>
        public void AddRival(Character other) =>
            Ck2NetRuntime.Host.AddRival(RawPointer, other.RawPointer);

        /// <summary>`add_lover`: the relation written both ways, which `is_lover` tests. 0x1405CD650#L84-L85</summary>
        public void AddLover(Character other) =>
            Ck2NetRuntime.Host.AddLover(RawPointer, other.RawPointer);

        /// <summary>`add_betrothal`: divorces each side's last spouse, then the engine's one mutual betrothal writer - both characters' betrothal slots and the on_betrothal event in one call. 0x14059A370#L54-L67</summary>
        public void AddBetrothal(Character other) =>
            Ck2NetRuntime.Host.AddBetrothal(RawPointer, other.RawPointer);

        /// <summary>`reveal_plot`: reveals this character's own plot. `discoverer` is the effect's bare right-hand character (`reveal_plot = ROOT`); null is `reveal_plot = yes`. 0x1405A3E00#L50-L55</summary>
        public void RevealPlot(Character? discoverer = null) =>
            Ck2NetRuntime.Host.RevealPlot(RawPointer, discoverer?.RawPointer ?? 0);

        /// <summary>`military_techpoints = N` in a character scope: adds the script number to this character's
        /// REALM military tech-point pool (realm+0x2d8, thousandths), floored at 0. The body gates on the character's
        /// validity and the realm's own IsValid; a character with no realm writes nothing. The building block's
        /// MilitaryTechpoints is a different field. 0x140561FE0#L15-L24</summary>
        public void AddMilitaryTechPoints(double points) =>
            Ck2NetRuntime.AddMilitaryTechPoints(RawPointer, ScriptUnits.ToMilliUnits(points));

        /// <summary>`economy_techpoints = N` in a character scope: the realm economy pool at realm+0x2dc, the same body shape as AddMilitaryTechPoints. 0x1405626C0#L15-L24</summary>
        public void AddEconomyTechPoints(double points) =>
            Ck2NetRuntime.AddEconomyTechPoints(RawPointer, ScriptUnits.ToMilliUnits(points));

        /// <summary>`culture_techpoints = N` in a character scope: the realm culture pool at realm+0x2e0, the same body shape as AddMilitaryTechPoints. 0x140562DA0#L15-L24</summary>
        public void AddCultureTechPoints(double points) =>
            Ck2NetRuntime.AddCultureTechPoints(RawPointer, ScriptUnits.ToMilliUnits(points));

        /// <summary>Fires any event the engine can name - vanilla, another mod's or this build's - now,
        /// in this call's scope. The callee's FROM is the firing body's base scope and its ROOT is
        /// the receiving character, which is what a script <c>character_event = { id = X }</c>
        /// leaves.</summary>
        public bool FireEvent(string name)
        {
            ArgumentNullException.ThrowIfNull(name);
            return Ck2NetRuntime.FireEvent(name, RawPointer) != 0;
        }

        /// <summary>Fires an event with the chain slots the callee reads. The callback sets only the
        /// slots it names; FROM is the one settable slot today, and anything it does not set keeps
        /// the default: FROM the firing body's base scope, ROOT the receiving character, PREV the
        /// fired event itself at the top (the engine's outermost prev is THIS).</summary>
        public bool FireEvent(string name, Action<EventChain> configure)
        {
            ArgumentNullException.ThrowIfNull(name);
            ArgumentNullException.ThrowIfNull(configure);
            var chain = new EventChain();
            configure(chain);
            if (!chain.FromSet)
                return FireEvent(name);
            return Ck2NetRuntime.FireEventFrom(name, RawPointer, chain.FROM.RawPointer) != 0;
        }

        /// <summary>Fires a named event after a delay: days is effect +0x60, random is the window (+0x64) and adds draw % random from the evaluation context's +0xC8 LCG, and a negative either way is refused. The context advances two LCG steps on every fire (#L93-L95) and two more for the window (#L193-L199), so a windowed fire advances it by four; me.Random is not used. 0x1405A0970#L193-L201</summary>
        public bool FireEvent(string name, int days, int random = 0)
        {
            ArgumentNullException.ThrowIfNull(name);
            if (days < 0)
            {
                Ck2NetRuntime.WriteWarning(
                    $"ck2net: FireEvent('{name}', days: {days}) refused: a negative delay is not a fire");
                return false;
            }
            if (random < 0)
            {
                Ck2NetRuntime.WriteWarning(
                    $"ck2net: FireEvent('{name}', days: {days}, random: {random}) refused: a negative window is not a fire");
                return false;
            }
            if (days == 0)
                return FireEvent(name);
            return Ck2NetRuntime.FireEventDelayed(name, RawPointer, days, random) != 0;
        }

        /// <summary>`save_event_target_as = &lt;name&gt;`: stores this character in the call's event-target table as the entry's character slot; the body's own scope is not required.</summary>
        public void SaveAsTarget(EventTarget target)
        {
            ArgumentNullException.ThrowIfNull(target);
            Ck2NetRuntime.SaveEventTarget(RawPointer, target.Name, ScopeKind.Character);
        }

        /// <summary>`event_target:&lt;name&gt;` as the handle T names: one read; a kind other than T's answers default with no line. 0x1406DB670</summary>
        public T Target<T>(EventTarget target) where T : struct, IScopeHandle<T>
        {
            ArgumentNullException.ThrowIfNull(target);
            return Ck2NetRuntime.EventTargetValue<T>(RawPointer, target.Name);
        }

        /// <summary>`event_target:&lt;name&gt;` as the erased handle: Kind says which kind the entry holds, and an unset name answers the default scope.</summary>
        public Scope Target(EventTarget target)
        {
            ArgumentNullException.ThrowIfNull(target);
            return Ck2NetRuntime.EventTargetScope(RawPointer, target.Name);
        }

        /// <summary>min inclusive, max exclusive; the host's splitmix64 stream, not the evaluation context's LCG that a scheduled fire's window draws from. Game-thread only: an off-thread call is refused with one log line and answers min without touching the stream.</summary>
        public int Random(int min, int max) => Ck2NetRuntime.Host.Random(RawPointer, min, max);

        /// <summary>Tier 2: a scripted trigger by name, or, as a last resort, a trigger clause written as script.</summary>
        public bool Check(string script)
        {
            var host = Ck2NetRuntime.Host;
            fixed (byte* utf8 = Ck2NetRuntime.Utf8Z(script))
                return host.Check(RawPointer, (nint)utf8) != 0;
        }

        /// <summary>Tier 2: a scripted effect by name, or, as a last resort, an effect block body written as script.</summary>
        public void Do(string script)
        {
            var host = Ck2NetRuntime.Host;
            fixed (byte* utf8 = Ck2NetRuntime.Utf8Z(script))
                host.Do(RawPointer, (nint)utf8);
        }

        /// <summary>`num_of_traits`: the number of traits the character holds, the integer script's num_of_traits = N compares - not a yes/no. 0x140B0AEB0#L15-L18</summary>
        public int NumOfTraits => Traits.Count;

        /// <summary>`is_married = yes|no` on one character: the spouse set at character+0xe8..+0xf0 is non-empty. 0x140B1E770#L21-L25</summary>
        public bool IsMarried => Ck2NetRuntime.IsMarried(RawPointer) != 0;

        /// <summary>`same_sex = &lt;scope&gt;`: the two characters carry the same value in the character's sex bit (+0x1e9 bit 2). 0x140B49B40#L23</summary>
        public bool SameSexAs(Character other) =>
            RawPointer != 0 && other.RawPointer != 0 &&
            Ck2NetRuntime.SameSex(RawPointer, other.RawPointer) != 0;

        /// <summary>`is_opposite_sex = &lt;scope&gt;`: the two characters differ in the sex bit. 0x140B4C270#L11</summary>
        public bool IsOppositeSexTo(Character other) =>
            RawPointer != 0 && other.RawPointer != 0 &&
            Ck2NetRuntime.IsOppositeSex(RawPointer, other.RawPointer) != 0;

        /// <summary>`is_friend = &lt;scope&gt;`: the pair's relation rows carry the friendship type, which the body reads through the engine's own pair test (0x140B16750#L11-L21, 0x140249F70). `add_friend` writes both directions (0x14024A020#L25-L54), so the answer is symmetric; a handle that is not live answers false.</summary>
        public bool IsFriend(Character other) =>
            RawPointer != 0 && other.RawPointer != 0 &&
            Ck2NetRuntime.IsFriend(RawPointer, other.RawPointer) != 0;

        /// <summary>`is_rival = &lt;scope&gt;`: the same pair scan for the rivalry type (0x140B15DA0#L11-L21, 0x14024A320).</summary>
        public bool IsRival(Character other) =>
            RawPointer != 0 && other.RawPointer != 0 &&
            Ck2NetRuntime.IsRival(RawPointer, other.RawPointer) != 0;

        /// <summary>`sibling = &lt;scope&gt;`: a shared live father (+0xd0) or mother (+0xd8) - either makes a full or half sibling (0x140B16450#L15-L18). The engine's empty parent carries the validity bit clear, so two fatherless characters are not siblings.</summary>
        public bool IsSibling(Character other) =>
            RawPointer != 0 && other.RawPointer != 0 &&
            Ck2NetRuntime.IsSibling(RawPointer, other.RawPointer) != 0;

        /// <summary>`is_liege_or_above = &lt;scope&gt;`: walking this character's liege chain (+0x1a8) reaches the argument, stopping where the chain closes or a liege is not a higher rank (0x140B19F10#L68-L91). The plain spelling, not the `_of` ones.</summary>
        public bool IsLiegeOrAbove(Character other) =>
            RawPointer != 0 && other.RawPointer != 0 &&
            Ck2NetRuntime.IsLiegeOrAbove(RawPointer, other.RawPointer) != 0;

        /// <summary>`at_location = &lt;province&gt;`: the province this character is in, compared by id. An unlanded character answers the engine's own location for them - the court's province - because the body asks 0x140200A00, whose no-realm answer is the province table's first entry (0x140200A00#L12-L13); the comparison is the u16 at province+0xe8 (0x140B27DB0#L16-L23).</summary>
        public bool IsAtLocation(Province province) =>
            RawPointer != 0 && Ck2NetRuntime.IsAtLocation(RawPointer, province.Id) != 0;

        /// <summary>`at_location = &lt;scope&gt;`: the clause's character form - the other character's location province against this one's (0x140B27DB0#L20-L22), the same comparison, so the two orders agree.</summary>
        public bool IsAtLocation(Character other)
        {
            if (RawPointer == 0 || other.RawPointer == 0)
                return false;
            int province = other.LocationProvince;
            return province >= 0 && Ck2NetRuntime.IsAtLocation(RawPointer, province) != 0;
        }

        /// <summary>The province id the engine's own location getter answers for this character (0x140200A00), -1 when the getter is not wired or the read faulted. The no-realm answer is the world's province table entry 0, which is what the body compares with.</summary>
        public int LocationProvince => RawPointer != 0 ? Ck2NetRuntime.LocationProvince(RawPointer) : -1;

        /// <summary>`is_alive = yes`: the record's death bit clear (record+0xd6c bit 1) and the world date inside the character's birth/death window (0x140AD5A70#L47-L56). **Not** the validity byte `IsValid` reads: a destroyed handle answers false here and a live handle whose death date has passed answers false too.</summary>
        public bool IsAlive => RawPointer != 0 && Ck2NetRuntime.IsAlive(RawPointer) != 0;

        /// <summary>`is_powerful_vassal = yes`: the engine's own test, one call (0x140421BD0, the body 0x140B55B80#L44-L46 compares its answer to the clause's byte).</summary>
        public bool IsPowerfulVassal =>
            RawPointer != 0 && Ck2NetRuntime.IsPowerfulVassal(RawPointer) != 0;

        /// <summary>`is_lover = &lt;scope&gt;`: the other handle's lover set (record+0xbac..+0xbb4) holds this character, which is the direction the clause walks (0x140B1F880#L31-L45). `add_lover` writes both sides (0x1405CD650#L84-L85), so either call order answers the same. Fail-closed on a dead `other`, where the body diverges: with the argument's +0x1e9 bit 2 clear it runs the one-operand block instead (the scope's own last lover's validity bit against the clause byte, 0x140B1F880#L15-L30), which is not reproduced here. The no-argument `is_lover = yes` form is not this member.</summary>
        public bool IsLover(Character other) =>
            RawPointer != 0 && other.RawPointer != 0 &&
            Ck2NetRuntime.IsLover(RawPointer, other.RawPointer) != 0;

        /// <summary>`is_female = yes`: bit 2 (value 4) of the +0x1e9 flags byte, the sex bit `same_sex` compares (0x140B1B230#L9-L12). The body's gate is bit 1, so a destroyed handle answers false.</summary>
        public bool IsFemale => RawPointer != 0 && Ck2NetRuntime.IsFemale(RawPointer) != 0;

        /// <summary>`is_patrician = yes`: the character has a family-palace title. The body asks the `family_palace` nav body (0x1400B2CC0: the realm title vector's last element when its +0x9d5 bit 2 is set, else the character's own +0x70 vector's last) and then the title's own IsValid (0x140B29CC0#L13-L16). A title-scope `is_patrician` is a different test and is not this member.</summary>
        public bool IsPatrician => RawPointer != 0 && Ck2NetRuntime.IsPatrician(RawPointer) != 0;

        /// <summary>`is_heretic = yes`: the public religion (+0x168) has a parent religion (+0x110) that passes its own IsValid (vtable +0x30), so the faith is a heresy (0x140AD7010#L62-L63). A faith with no parent, or a character with no live religion, answers false; the body's province form is not a Character's.</summary>
        public bool IsHeretic => RawPointer != 0 && Ck2NetRuntime.IsHeretic(RawPointer) != 0;

        /// <summary>`is_close_relative = &lt;scope&gt;`: the engine's relation-kind code for the pair is one the clause accepts (0x140AD9DF0#L49-L98). Friends, rivals and lovers are outside that set, and a destroyed handle answers false.</summary>
        public bool IsCloseRelative(Character other) =>
            RawPointer != 0 && other.RawPointer != 0 &&
            Ck2NetRuntime.IsCloseRelative(RawPointer, other.RawPointer) != 0;

        /// <summary>`is_mother = &lt;scope&gt;`: the argument's mother link (+0xd8) is this character, both live (0x140B16B00#L10-L16). The question is "am I the mother of `child`", the clause's own direction.</summary>
        public bool IsMotherOf(Character child) =>
            RawPointer != 0 && child.RawPointer != 0 &&
            Ck2NetRuntime.IsMotherOf(RawPointer, child.RawPointer) != 0;

        /// <summary>`has_minor_title = name`: the name in the title DB's minor hash (0x140A87680), its u16 ordinal at +0x2bc, then the character record's byte array at +0xd0 by that index (0x140AE4D80#L62-L76). A title this build registered carries the next ordinal above every shipped one, so granting it answers here.</summary>
        public bool HasMinorTitle(string? name)
        {
            if (RawPointer == 0 || name is null)
                return false;
            return Ck2NetRuntime.HasMinorTitle(RawPointer, name) != 0;
        }

        /// <summary>`has_job_title = name`: the held job-title object at record+0xf0, which must pass its own IsValid, is the job-title registry object at the definition's u16 ordinal (0x140AE3100#L73-L98). The body's liveness gate (record+0xd6c, then the reference-date window) runs first.</summary>
        public bool HasJobTitle(string? name)
        {
            if (RawPointer == 0 || name is null)
                return false;
            return Ck2NetRuntime.HasJobTitle(RawPointer, name) != 0;
        }

        /// <summary>`has_plot = name`: the character's plot definition (record+0x128 -> +0x10) is the definition the plot manager's +0x28 map answers for the name (0x140ADAEA0#L73-L80). A character with no plot answers false; the body's scope-target and one-operand forms have no member.</summary>
        public bool HasPlot(string? name)
        {
            if (RawPointer == 0 || name is null)
                return false;
            return Ck2NetRuntime.HasPlot(RawPointer, name) != 0;
        }

        /// <summary>`num_of_count_titles = N`: the realm title vector's county-tier entries (+0x3f0 == 2), the same vector the Titles container walks (0x140B36E80#L112-L127). Compare it in the body: `me.NumOfCountTitles >= 2`. The `_in_realm` and other tier variants are not this member.</summary>
        public int NumOfCountTitles =>
            RawPointer != 0 ? Ck2NetRuntime.NumOfCountTitles(RawPointer) : 0;

        /// <summary>`ai = yes|no`: whether the character is AI-controlled - the test the two sources write 98 times - 2 of those inside an any_* block as its element predicate. 0x140B26090#L11-L15</summary>
        public bool IsAi => RawPointer != 0 && Ck2NetRuntime.IsAi(RawPointer) != 0;

        /// <summary>`has_heresies = yes|no`: a religion in the engine's registry whose parent (+0x110) is this character's faith and whose +0x120 is not that faith (0x140AD72C0#L54-L76). A character with no live religion answers false - the body's province fallback belongs to a province scope.</summary>
        public bool HasHeresies => RawPointer != 0 && Ck2NetRuntime.HasHeresies(RawPointer) != 0;

        /// <summary>`has_dlc = "Name"`: the game holds the DLC. The clause body reads its own word (+0x60) and answers the matching per-DLC byte, nothing else (0x140B3CB70, slot 6 of vtable 0x1410D0B40), and the game's list answers the name (0x1408E4A20#L10-L16), so this is the same test in every scope and the handle is not read. The parse's three extra spellings (Reapers, Mystics, Monks and Mystics) map to the list's names; an unknown name is false, as the parse writes the clause word only on a match and the switch has no arm for any other. The contract is the DLC list, not the parse table.</summary>
        public bool HasDlc(string? name)
        {
            if (name is null || name.Length == 0)
                return false;
            return Ck2NetRuntime.HasDlc(RawPointer, name) != 0;
        }

        /// <summary>`has_game_rule = { name = X value = Y }`: the rule's selected option is Y. Both words become the engine's token ids and the manager at world+0x530 compares its option id to the value's (0x140B58FD0#L10-L14). Scope-free, like HasDlc; an unknown rule or option is false.</summary>
        public bool HasGameRule(string? name, string? value)
        {
            if (name is null || value is null || name.Length == 0 || value.Length == 0)
                return false;
            return Ck2NetRuntime.HasGameRule(RawPointer, name, value) != 0;
        }

        /// <summary>The titles this character holds, walked live.</summary>
        public TitleSpan Titles => new(RawPointer);

        /// <summary>The provinces this character holds directly, walked live: the held titles whose Rank is County, mapped through the province id at the title's CTitle +0x3e4.</summary>
        public ProvinceSpan DemesneProvinces => new(RawPointer);

        /// <summary>The character's vassals, walked live; see CharacterSpan.</summary>
        public CharacterSpan Vassals => new(RawPointer, ContainerKind.Vassals);

        /// <summary>The character's children, walked live; see CharacterSpan.</summary>
        public CharacterSpan Children => new(RawPointer, ContainerKind.Children);

        /// <summary>`any_sibling`: the father's and mother's children, deduped, this character excluded, and only those the trigger accepts (its record flag clear and the world date inside its birth/death window). 0x140B22820#L90-L176</summary>
        public CharacterSpan Siblings => new(RawPointer, ContainerKind.Siblings);

        /// <summary>`any_dynasty_member`: the dynasty's member vector, this character excluded and the same liveness filter applied. 0x140AE8FD0#L63-L71</summary>
        public CharacterSpan DynastyMembers => new(RawPointer, ContainerKind.DynastyMembers);

        /// <summary>`any_realm_character`: this character's own realm's court when it holds a title, else the court's, plus each realm lord's court; the call's root is excluded. 0x140AE88F0#L65-L211</summary>
        public CharacterSpan RealmCharacters => new(RawPointer, ContainerKind.RealmCharacters);

        /// <summary>`any_courtier_or_vassal`: the court head's realm's two court vectors and its vassals, with the call's prev excluded. 0x140AF6FB0#L85-L255</summary>
        public CharacterSpan CourtiersOrVassals => new(RawPointer, ContainerKind.CourtiersOrVassals);

        /// <summary>The court this character is in, walked live: the host's court for a courtier and the character's own for an independent ruler - both of the realm's court vectors, which is what `any_courtier` walks. 0x140AF68B0#L82-L149</summary>
        public CharacterSpan Courtiers => new(RawPointer, ContainerKind.Courtiers);

        /// <summary>Root and Prev are the scope stack (its bottom and one level up); From is the event chain's caller - all read through ABI 12, the entry that carries the call's own context rather than the navigation table. 0x1406DB670#L623</summary>
        public Character Root => Ck2NetRuntime.FromPointer(Ck2NetRuntime.Host.Root(RawPointer));

        /// <summary>See Root: the event chain's caller slot, context+0xB8.</summary>
        public Character From => Ck2NetRuntime.FromPointer(Ck2NetRuntime.Host.From(RawPointer));

        /// <summary>See Root: the scope stack's one-level-up slot, context+0xC0.</summary>
        public Character Prev => Ck2NetRuntime.FromPointer(Ck2NetRuntime.Host.Prev(RawPointer));

        private const string kLiegeKey = "liege";

        private const string kHolderScopeKey = "holder_scope";

        private const string kOwnerKey = "owner";

        private const string kFromfromKey = "fromfrom";

        private const string kCapitalKey = "capital";

        private const string kCapitalHoldingKey = "capital_holding";

        /// <summary>`liege` (manifest Liege): the character's immediate liege, one native call and no allocation. 0x1406DB670#L370</summary>
        public Character Liege => Scope<Character>(kLiegeKey);

        /// <summary>`capital` (manifest Capital): the character's capital province, the link the
        /// province-side building clauses navigate through. 0x1406DB670#L579. The harness answers
        /// it from a stand-in; docs/ck2net.md's province technology section names what a game run
        /// settles about the value.</summary>
        public Province Capital => Scope<Province>(kCapitalKey);

        /// <summary>`capital_holding` (manifest CapitalHolding): the capital holding's title. A
        /// link is a read; the engine has no setter for it, so this is a getter only.
        /// 0x1406DB670#L691. Stand-in in the harness, like `capital`; the game-run facts are in
        /// docs/ck2net.md's province technology section.</summary>
        public Title CapitalHolding => Scope<Title>(kCapitalHoldingKey);

        /// <summary>`primary_title`: the character's primary landed title, through the resolved engine
        /// primary-title body (0x140200870). The empty Title when the character holds none, the handle is
        /// not live, the body did not resolve or the read faulted.</summary>
        public Title PrimaryTitle
        {
            get
            {
                nint pointer = Ck2NetRuntime.CharacterPrimaryTitle(RawPointer);
                return pointer == 0 ? default : Ck2NetRuntime.FromTitlePointer(pointer);
            }
        }

        /// <summary>The province the call's evaluation context is scoped to (ABI 136): the building
        /// parser clears the context and writes the holding province's u16 id into context+0x14
        /// (and context+0x10 = 1) at 0x1409FC8B0#L67-L71. The entry reads the +0x14 dword alone and
        /// does not test +0x10, as the engine's province readers gate on that dword only:
        /// 0x140188EA0#L14 reads it as a ushort; 0x140B06930#L30 tests the dword for zero, #L34
        /// loads the dword and #L57 indexes the world's province table with its low 16 bits. A
        /// non-province context carries +0x14 = 0 (the class clear zeroes the +0x10/+0x14 qword,
        /// 0x1406D5400#L16). This is the clause's own holding province, not the ruler's capital. The
        /// empty Province handle (Id 0, IsValid false) when the context carries none - the building
        /// arm does not evaluate a building's clauses for a zero id (0x1409FC8B0#L71) - or outside a
        /// body. Reads the call's context like Root/From/Prev; the handle itself is not used.</summary>
        public Province ScopeProvince =>
            Ck2NetRuntime.ProvinceFromId(Ck2NetRuntime.ScopeProvince(RawPointer));

        /// <summary>`holder_scope` (manifest HolderScope): the character who holds this one's land - the holder of the barony, then its county, duchy, kingdom and empire. 0x1406DB670#L403</summary>
        public Character HolderScope => Scope<Character>(kHolderScopeKey);

        /// <summary>`owner` (manifest Owner): the same arm as holder - the character who owns the land, for a province the barony that sits in it. 0x1406DB670#L570</summary>
        public Character Owner => Scope<Character>(kOwnerKey);

        /// <summary>`fromfrom` (manifest Fromfrom): the event chain two FROM hops out. 0x1406DB670#L133</summary>
        public Character Fromfrom => Scope<Character>(kFromfromKey);

        /// <summary>The title the FROMFROM scope carries at its +0x60 slot (ABI 137): the clause
        /// context's +0xB8 is the FROM context, and that FROM context's +0xB8 is the FROMFROM
        /// scope (0x1406E30C0#L15-L16); on the building browser the second hop's +0x60 is the
        /// holding title (0x1401A0180#L632-L634, after #L696 and #L730 hang the ruler and the
        /// title context on the stack). `title = FROMFROM` compares that title slot
        /// (0x140B34D80#L11-L13) and `FROMFROM = { has_building = X }` asks it
        /// (0x140B04480#L29, #L36). The FROMFROM block arm fails a self hop
        /// (`from == from->from`, 0x1406E30C0#L17-L19); this entry answers the empty `Title`
        /// (Pointer 0) there, when there is no live body context, a hop is null, the slot is null,
        /// or the read faults. Reads the call's context like Root/From/Prev; the handle itself is
        /// not used.</summary>
        public Title FromfromTitle
        {
            get
            {
                nint pointer = Ck2NetRuntime.ScopeFromfromTitle(RawPointer);
                return pointer == 0 ? default : Ck2NetRuntime.FromTitlePointer(pointer);
            }
        }

        /// <summary>`has_law` (manifest HasLaw): the character's realm holds this law. 0x140B32DE0#L44-L96</summary>
        public bool HasLaw(string? name)
        {
            if (name is null)
                return false;
            var host = Ck2NetRuntime.Host;
            fixed (byte* utf8 = Ck2NetRuntime.Utf8Z(name))
                return host.HasLaw(RawPointer, (nint)utf8) != 0;
        }

        /// <summary>`diplomacy` (manifest Diplomacy): the engine's attribute total, the number script's diplomacy = N compares and the character sheet prints. 0x140B0B9D0#L31-L117</summary>
        public int Diplomacy => Ck2NetRuntime.Host.GetDiplomacy(RawPointer);

        /// <summary>`martial` (manifest Martial): the same total as Diplomacy for the martial attribute - +0x1e2, trait slot 0x55 or the record's +0x790, then +0x894. 0x140B0B0E0#L31-L117</summary>
        public int Martial => Ck2NetRuntime.Host.GetMartial(RawPointer);

        /// <summary>`stewardship` (manifest Stewardship): the same total - +0x1e3, trait slot 0x58 or the record's +0x79c, then +0x8a0. 0x140B0C2B0#L31-L117</summary>
        public int Stewardship => Ck2NetRuntime.Host.GetStewardship(RawPointer);

        /// <summary>`intrigue` (manifest Intrigue): the same total - +0x1e4, trait slot 0x56 or the record's +0x794, then +0x898. 0x140B0D490#L31-L117</summary>
        public int Intrigue => Ck2NetRuntime.Host.GetIntrigue(RawPointer);

        /// <summary>`learning` (manifest Learning): the same total - +0x1e5, trait slot 0x59 or the record's +0x7a0, then +0x8a4. 0x140B0CBA0#L31-L117</summary>
        public int Learning => Ck2NetRuntime.Host.GetLearning(RawPointer);

        /// <summary>`tier = rank` (manifest Tier): is the character's tier this rank. 0x140B2D550#L15-L60</summary>
        public bool HasTier(TitleRank tier) =>
            tier != TitleRank.None && Ck2NetRuntime.Host.GetTier(RawPointer) == (int)tier;

        /// <summary>`culture` against another character - character against character, the form culture = FROM takes. 0x140ADDD20#L12-L24</summary>
        public bool SameCultureAs(Character other)
        {
            if (RawPointer == 0 || other.RawPointer == 0)
                return false;
            return Ck2NetRuntime.CultureOf(RawPointer, out nint mine) &&
                   Ck2NetRuntime.CultureOf(other.RawPointer, out nint theirs) &&
                   mine == theirs;
        }

        /// <summary>`dynasty` against another character, which is what dynasty = FROM asks: the raw pointer at +0xc0 against the one the right-hand scope carries. 0x140B0DD80#L39-L40</summary>
        public bool SameDynastyAs(Character other)
        {
            if (RawPointer == 0 || other.RawPointer == 0)
                return false;
            long mine = Dynasty;
            if (mine == long.MinValue)
                return false;
            return mine == other.Dynasty;
        }

        /// <summary>`is_lowborn` (manifest IsLowborn): the character's dynasty says it is not a real dynasty. 0x140B1E030#L10-L14</summary>
        public bool IsLowborn
        {
            get
            {
                var host = Ck2NetRuntime.Host;
                if (RawPointer == 0 || host.IsValidScope(RawPointer, (int)ScopeKind.Character) == 0)
                    return false;
                return host.IsValidScope(RawPointer, kDynastyValidityKind) == 0;
            }
        }

        /// <summary>Tier 3: the raw game object - no layout is promised across a build and no failure policy covers a bad read.</summary>
        public IntPtr Pointer => (IntPtr)RawPointer;

        /// <summary>`religion`: the character's faith - the religion object at +0x168, the pointer the trigger compares with the religion the script names and the one religion_scope hands out as. 0x1406DB670#L2442-L2447</summary>
        public ReligionInstance Religion =>
            Ck2NetRuntime.ReligionOf(RawPointer, Ck2NetRuntime.ReligionPublic, out nint religion,
                out int id, out nint group)
                ? new ReligionInstance(religion, id, group)
                : default;

        /// <summary>`religion_group`: the group the character's faith belongs to, the object at religion+0x2f8. 0x140ADF930#L23-L25</summary>
        public ReligionGroupInstance ReligionGroup => Religion.Group;

        /// <summary>`secret_religion`: the faith the character secretly follows, record+0xd0c - separate state from Religion, not a view of it. 0x1401F89F0#L8-L11</summary>
        public ReligionInstance SecretReligion =>
            Ck2NetRuntime.ReligionOf(RawPointer, Ck2NetRuntime.ReligionSecret, out nint religion,
                out int id, out nint group)
                ? new ReligionInstance(religion, id, group)
                : default;

        /// <summary>`true_religion`: the faith the character really follows - the secret faith when one is set, otherwise the public one. 0x1401F8DF0#L11-L21</summary>
        public ReligionInstance TrueReligion =>
            Ck2NetRuntime.ReligionOf(RawPointer, Ck2NetRuntime.ReligionTrue, out nint religion,
                out int id, out nint group)
                ? new ReligionInstance(religion, id, group)
                : default;

        /// <summary>`secret_religion_group`: the group the character's secret faith belongs to. 0x140ADF930#L22-L23</summary>
        public ReligionGroupInstance SecretReligionGroup => SecretReligion.Group;

        /// <summary>`true_religion_group`: the group of the faith the character really follows. 0x140ADF930#L22-L23</summary>
        public ReligionGroupInstance TrueReligionGroup => TrueReligion.Group;

        /// <summary>`religion = name` as a test: is this character's faith the religion the script names. 0x140993A20#L230-L233</summary>
        public bool HasReligion(string? name)
        {
            if (name is null)
                return false;
            if (!Ck2NetRuntime.ReligionOf(RawPointer, Ck2NetRuntime.ReligionPublic,
                    out nint mine, out _, out _))
                return false;
            return Ck2NetRuntime.ReligionNamed(name, Ck2NetRuntime.ReligionNameOfReligion,
                       out nint named) && named == mine;
        }

        /// <summary>The same `religion = name` test over a religion Get resolved once: the character's public faith at +0x168 against the handle's object, by identity.</summary>
        public bool HasReligion(Religion? religion) =>
            religion is not null && religion.IsValid &&
            Ck2NetRuntime.ReligionOf(RawPointer, Ck2NetRuntime.ReligionPublic,
                out nint mine, out _, out _) &&
            religion.RawPointer == mine;

        /// <summary>`religion = &lt;religion&gt;` as an effect on this character: writes the public faith at
        /// +0x168 through the engine's own setter (0x1401F90F0, called from the effect body
        /// 0x140563970#L119-L121). A Holy Order leader's religion is refused as the body's guard does
        /// (0x140563970#L58-L103); the `unsafe_religion` bypass has no member. A null or non-religion
        /// object, and a dead handle, write nothing and answer false.</summary>
        public bool SetReligion(ReligionInstance religion) =>
            religion.IsValid && RawPointer != 0 &&
            Ck2NetRuntime.SetReligion(RawPointer, religion.RawPointer) != 0;

        /// <summary>The same write from a religion name, resolved in the registry the way `religion = catholic`
        /// is; an unknown name is false with one log line and writes nothing.</summary>
        public bool SetReligion(string? name)
        {
            if (name is null || RawPointer == 0)
                return false;
            return Ck2NetRuntime.ReligionNamed(name, Ck2NetRuntime.ReligionNameOfReligion,
                       out nint religion) &&
                   Ck2NetRuntime.SetReligion(RawPointer, religion) != 0;
        }

        /// <summary>`religion_group = name` as a test: does this character's faith belong to the group the script names. 0x140ADF860#L26-L28</summary>
        public bool HasReligionGroup(string? name)
        {
            if (name is null)
                return false;
            return HasReligionGroupOfKind(Ck2NetRuntime.ReligionPublic, name);
        }

        /// <summary>`secret_religion_group = name` as a test: does the character's secret faith belong to the group the script names. 0x140ADF930#L22-L23</summary>
        public bool HasSecretReligionGroup(string? name)
        {
            if (name is null)
                return false;
            return HasReligionGroupOfKind(Ck2NetRuntime.ReligionSecret, name);
        }

        /// <summary>`true_religion_group = name` as a test: does the faith the character really follows belong to the group the script names. 0x140ADF930#L22-L23</summary>
        public bool HasTrueReligionGroup(string? name)
        {
            if (name is null)
                return false;
            return HasReligionGroupOfKind(Ck2NetRuntime.ReligionTrue, name);
        }

        private bool HasReligionGroupOfKind(int kind, string name)
        {
            if (!Ck2NetRuntime.ReligionOf(RawPointer, kind, out _, out _, out nint mine) ||
                mine == 0)
                return false;
            return Ck2NetRuntime.ReligionNamed(name, Ck2NetRuntime.ReligionNameOfGroup,
                       out nint named) && named == mine;
        }

        private const string kReligionHeadKey = "religion_head";

        /// <summary>`controls_religion` (manifest ControlsReligion): this character is the head of the religion it follows - the Pope controls catholic, a reformed faith's holder controls it. 0x140B2A410#L61-L67</summary>
        public bool ControlsReligion
        {
            get
            {
                if (RawPointer == 0)
                    return false;
                return Ck2NetRuntime.ScopeLink(RawPointer, kReligionHeadKey, out nint head,
                           out ScopeKind kind) == 1 &&
                       kind == ScopeKind.Character && head == RawPointer;
            }
        }

        /// <summary>`culture`: the character's culture - the object at +0x170, the pointer the trigger compares (0x140ADDD20#L22-L24) and the one culture_scope.</summary>
        public CultureInstance Culture =>
            Ck2NetRuntime.CultureOf(RawPointer, out nint culture)
                ? new CultureInstance(culture)
                : default;

        /// <summary>`culture = name` as a test: is this character's culture the culture the script names (culture = greek). 0x1406E7EF0#L141-L150</summary>
        public bool HasCulture(string? name)
        {
            if (name is null)
                return false;
            if (!Ck2NetRuntime.CultureOf(RawPointer, out nint mine))
                return false;
            return Ck2NetRuntime.CultureNamed(name, out nint named) && named == mine;
        }

        /// <summary>The same `culture = name` test over a culture Get resolved once: the character's +0x170 object against the handle's, by identity - the comparison the trigger makes.</summary>
        public bool HasCulture(Culture? culture) =>
            culture is not null && culture.IsValid &&
            Ck2NetRuntime.CultureOf(RawPointer, out nint mine) &&
            culture.RawPointer == mine;

        /// <summary>`culture = &lt;culture&gt;` as an effect on this character: writes the culture at +0x170
        /// through the engine's own setter (0x1401FA4A0, called from the effect body 0x14059F840#L45-L47).
        /// The body's independent-ruler arm refreshes the realm's title names through 0x1404A53C0 as the
        /// rest of the body does (0x14059F840#L48-L61). A null or non-culture object, and a dead handle,
        /// write nothing and answer false.</summary>
        public bool SetCulture(CultureInstance culture) =>
            culture.IsValid && RawPointer != 0 &&
            Ck2NetRuntime.SetCulture(RawPointer, culture.RawPointer) != 0;

        /// <summary>The same write from a culture name, resolved in the registry the way `culture = greek`
        /// is; an unknown name is false with one log line and writes nothing.</summary>
        public bool SetCulture(string? name)
        {
            if (name is null || RawPointer == 0)
                return false;
            return Ck2NetRuntime.CultureNamed(name, out nint culture) &&
                   Ck2NetRuntime.SetCulture(RawPointer, culture) != 0;
        }

        /// <summary>`culture_group`: the group this character's culture belongs to - the object at culture+0x128. 0x140ADED30#L27</summary>
        public CultureGroupInstance CultureGroupInstance
        {
            get
            {
                if (!IsValid)
                    return default;
                long raw = CultureGroup;
                return raw == 0 || raw == long.MinValue
                    ? default
                    : new CultureGroupInstance(unchecked((nint)raw));
            }
        }

        /// <summary>`culture_group = name` as a test: does the character's culture belong to the group the script names (culture_group = north_germanic). 0x140ADED30#L13-L16</summary>
        public bool HasCultureGroup(string? name)
        {
            if (name is null)
                return false;
            if (!IsValid)
                return false;
            long raw = CultureGroup;
            if (raw == 0 || raw == long.MinValue)
                return false;
            return Ck2NetRuntime.CultureGroupNamed(name, out nint named) && named == (nint)raw;
        }

        /// <summary>`has_character_modifier`: the character holds this modifier. 0x1401B8160#L67-L71</summary>
        public bool HasModifier(string? name)
        {
            if (name is null)
                return false;
            var host = Ck2NetRuntime.Host;
            fixed (byte* utf8 = Ck2NetRuntime.Utf8Z(name))
                return host.HasModifier(RawPointer, (nint)utf8) != 0;
        }

        /// <summary>`add_character_modifier`: the character holds the modifier after the call. 0x140566A10#L45-L49</summary>
        public bool AddModifier(string name, int days = 0, bool hidden = false)
        {
            ArgumentNullException.ThrowIfNull(name);
            var host = Ck2NetRuntime.Host;
            fixed (byte* utf8 = Ck2NetRuntime.Utf8Z(name))
                return host.AddModifier(RawPointer, (nint)utf8, days, hidden ? (byte)1 : (byte)0) != 0;
        }

        /// <summary>The same add with the block's `inherit` field (ABI 121): the per-instance byte
        /// at +0x1C (0x1401B8160#L88), parsed at 0x140565EC0#L17 and passed by the apply at
        /// 0x140566A10#L55. `inherit = yes` is this overload with inherit: true. The byte reaches
        /// the engine's add as its fifth argument; a game run settles that it lands at +0x1C on the
        /// instance the engine created.</summary>
        public bool AddModifier(string name, int days, bool hidden, bool inherit)
        {
            ArgumentNullException.ThrowIfNull(name);
            var host = Ck2NetRuntime.Host;
            fixed (byte* utf8 = Ck2NetRuntime.Utf8Z(name))
                return host.AddModifierInherit(RawPointer, (nint)utf8, days, hidden ? (byte)1 : (byte)0,
                                               inherit ? (byte)1 : (byte)0) != 0;
        }

        /// <summary>`imprison = yes` in character scope (ABI 120): the engine's prison action
        /// (0x140593610#L53). True when the action ran; a character already imprisoned is not a false
        /// return here - the character's imprisoned state is what says whether it took. An empty or
        /// destroyed handle or an unresolved action answers false without calling; a fault answers
        /// false after the call. The operand form that names a jailer is not ported.</summary>
        public bool Imprison()
        {
            return Ck2NetRuntime.Host.CharacterImprison(RawPointer) != 0;
        }

        /// <summary>`abdicate = yes` in character scope (ABI 134): the engine's own CAbdicateEffect
        /// Execute body (0x1405B07A0#L8-L138), over the parser's effect object (the operand boolean at
        /// +0x60, default true; 0x1405B0E90#L13) and a context whose scope character is this handle.
        /// The body resolves the primary realm's first title, its heir from the title's +0x4B0 list
        /// (0x1405B07A0#L87-L106; an empty list is the empty-character singleton DAT_141665DA0, as the
        /// engine behaves - no refusal is invented), runs the successor machinery (0x14021AC50,
        /// 0x140211D10) and, for a character with record+0xD6D bit 0, 0x140217F90
        /// (0x1405B07A0#L109-L118), then sets bit 0x04 on the heir's realm wrapper +0x1B3
        /// (0x1405B07A0#L119-L126). 1 when the body ran; a dead handle or an unresolved body is 0.</summary>
        public bool Abdicate(bool value = true) =>
            RawPointer != 0 && Ck2NetRuntime.Abdicate(RawPointer, value ? (byte)1 : (byte)0) != 0;

        /// <summary>`banish = yes` in character scope (ABI 135): the engine's own CCharacterBanishEffect
        /// Execute body (0x140592660#L8-L136). `banish = yes` clears +0xB0 (0x140592630#L8-L9) so the
        /// body takes the random-courtier arm: it draws the 30-bit value from the evaluation context's
        /// +0xC8 PRNG word (0x140592660#L113-L119), resolves the target through 0x14025E580 and calls
        /// the banish action 0x140364300 with this character as the actor (0x140592660#L133). The
        /// operand form `banish = &lt;scope&gt;` and `reverse_banish` have no member. 1 when the body
        /// ran; a dead handle or an unresolved body is 0.</summary>
        public bool Banish() => RawPointer != 0 && Ck2NetRuntime.Banish(RawPointer) != 0;

        /// <summary>`scaled_wealth = X` as an effect (ABI 122): the treasury moves by X of this
        /// character's yearly income, not by a fixed amount - the multiplier is the Q15 field at
        /// record+0x1F4 (written as income(+0x1C4) * 12, 0x1401DC880#L577), the operand is script
        /// thousandths, and the value is floored at one gold in either direction
        /// (0x14055FC20#L58-L93). The add goes through 0x14024BAA0, the negative side through the
        /// effect's remove 0x14024BF80. The trigger comparison is <see cref="ScaledWealthIs"/>.</summary>
        public bool ScaledWealth(double amount) =>
            Ck2NetRuntime.ScaledWealth(RawPointer, amount);

        /// <summary>`scaled_wealth = X` as a trigger (ABI 123): true when the treasury holds X of
        /// this character's yearly income. The body scales in Q15 from record+0x1F4
        /// (0x140B13510#L18-L25), clamps against the clause's own +0x90/+0x94 pair, which is
        /// INT_MIN/INT_MAX for a bare key so nothing is clamped (0x140AC4190#L15-L16), and answers
        /// `scaled <= treasury` for the '=' token (0x140ACEA80#L21-L22). A dead handle is false
        /// (0x140B13510#L14-L17).</summary>
        public bool ScaledWealthIs(double years) =>
            Ck2NetRuntime.ScaledWealthIs(RawPointer, years);

        /// <summary>`remove_character_modifier`: the character no longer holds the modifier. 0x140568BB0#L47-L49</summary>
        public bool RemoveModifier(string name)
        {
            ArgumentNullException.ThrowIfNull(name);
            var host = Ck2NetRuntime.Host;
            fixed (byte* utf8 = Ck2NetRuntime.Utf8Z(name))
                return host.RemoveModifier(RawPointer, (nint)utf8) != 0;
        }

        /// <summary>Every character modifier removed.</summary>
        public bool RemoveModifiers()
        {
            return Ck2NetRuntime.Host.RemoveModifiers(RawPointer) != 0;
        }

        /// <summary>Remaining whole days on a held character modifier (ABI 217): `null` when not
        /// held, unknown, an empty or dead handle or refused; -1 for a permanent modifier (expiry
        /// at or below the 1.1.1 sentinel 0x29C77F8); 0 on the expiry day itself; otherwise
        /// (expiry - now) / 0x18. 0x1401B8160#L58-L64, 0x1401C7210#L34</summary>
        public int? ModifierDaysLeft(string? name)
        {
            if (string.IsNullOrEmpty(name))
                return null;
            int days = -2;
            return Ck2NetRuntime.ModifierDaysLeft(RawPointer, name, &days) != 0 ? days : null;
        }

        /// <summary>Subtracts days (ABI 218) from a timed modifier's remaining duration: the
        /// new expiry is written to entry+0x18 (Changed), or the modifier is removed through the
        /// engine remove body when the remainder is at or below today or the sentinel (Removed).
        /// A permanent modifier answers NoDeadline, untouched; days below 1 is refused.</summary>
        public DurationChangeResult ReduceModifier(string? name, int days)
        {
            if (string.IsNullOrEmpty(name))
                return DurationChangeResult.Refused;
            int left = 0;
            return (DurationChangeResult)Ck2NetRuntime.ModifierReduceDays(RawPointer, name, days, &left);
        }

        /// <summary>Adds days (ABI 219) to a timed modifier's remaining duration by writing the
        /// new expiry to entry+0x18 (Changed); a permanent modifier answers NoDeadline, untouched.
        /// Refused when days is below 1 or the new expiry passes 446453376. 0x1401B8410#L27-L50</summary>
        public DurationChangeResult ExtendModifier(string? name, int days)
        {
            if (string.IsNullOrEmpty(name))
                return DurationChangeResult.Refused;
            int left = 0;
            return (DurationChangeResult)Ck2NetRuntime.ModifierExtendDays(RawPointer, name, days, &left);
        }
        /// <summary>Requests this character's modifier recalculation now (ABI 229): sets the record's
        /// <summary>Replaces this character's custom block for the declared custom modifier key with a fresh standalone block body writes (script units; the body is only the block's writer, not a merge into the previous custom block). The block is stored in CK2NET's own co-save section and mirrored for the recalculation, then the modifier recalculation is requested in this call chain (<see cref="InvalidateModifiers"/>). The value the character gets is the declared base block plus this block, slot by slot in the engine's x1000 ints: a slot the custom block leaves 0 keeps the base value. A custom modifier is not an engine modifier - HasModifier does not see it. True when the block was stored. False, with one log line and no change, for an undeclared key, an empty or invalid handle or a call off the game thread.</summary>
        public bool SetCustomModifier(string key, Action<ModifierBlock> body) =>
            CustomModifierStore.Set(this, key, body);

        /// <summary>Hands this character's current custom block for the declared key to body, which reads and mutates it, and stores the result: every slot body does not write keeps the value it had. Then the modifier recalculation is requested (<see cref="InvalidateModifiers"/>). True when the character had a custom block for the key and the changed block was stored; false, with no change and no line, when it had none. An undeclared key, an empty or invalid handle or a call off the game thread answers false with one log line.</summary>
        public bool ChangeCustomModifier(string key, Action<ModifierBlock> body) =>
            CustomModifierStore.Change(this, key, body);

        /// <summary>Drops this character's custom block for the declared key; the declared base is never held as an instance, so nothing of the modifier remains on the character. Then the modifier recalculation is requested (<see cref="InvalidateModifiers"/>). True when a custom block was present and removed; false, with no change and no line, when there was none. An undeclared key, an empty or invalid handle or a call off the game thread answers false with one log line.</summary>
        public bool RemoveCustomModifier(string key) =>
            CustomModifierStore.Remove(this, key);

        /// <summary>True when this character holds a stored custom block for the declared key - its custom modifier presence. False, with one log line, for an undeclared key, an empty or invalid handle or a call off the game thread.</summary>
        public bool HasCustomModifier(string key) =>
            CustomModifierStore.Has(this, key);

        /// <summary>Records this character's presence for the dynamic modifier key declared with net.DynamicModifier: its slots are the declaration's lambdas, evaluated for this character at every recalculation. Presence is stored in CK2NET's own co-save section and mirrored for the recalculation, then the modifier recalculation is requested in this call chain (<see cref="InvalidateModifiers"/>). A dynamic modifier has no value-editing member and is not an engine modifier - HasModifier does not see it. True when presence was newly added; false, with no change and no line, when the character already held the key. An undeclared key, an empty or invalid handle or a call off the game thread answers false with one log line.</summary>
        public bool AddDynamicModifier(string key) =>
            DynamicModifierStore.Add(this, key);

        /// <summary>Clears this character's presence for the dynamic modifier key declared with net.DynamicModifier, then requests the modifier recalculation (<see cref="InvalidateModifiers"/>). True when presence was present and removed; false, with no change and no line, when it was not present. An undeclared key, an empty or invalid handle or a call off the game thread answers false with one log line.</summary>
        public bool RemoveDynamicModifier(string key) =>
            DynamicModifierStore.Remove(this, key);

        /// <summary>True when this character holds presence for the dynamic modifier key declared with net.DynamicModifier. False, with one log line, for an undeclared key, an empty or invalid handle or a call off the game thread.</summary>
        public bool HasDynamicModifier(string key) =>
            DynamicModifierStore.Has(this, key);

        /// <summary>Requests this character's modifier recalculation now (ABI 229): sets the record's
        /// stale bit (record+0xd6d |= 0x10) and the companion byte (character+0x1c8 = 1) - the two
        /// the engine's own add and remove writers set (0x1401B8160#L113-L118) - then calls the
        /// engine's dirty flush FUN_1401B8100, which runs the recalculation only when the bit is set
        /// (0x1401B8100#L17-L20). The totals the recalculation rebuilds (the record's cached
        /// modifier block at record+0x614, and the breakdown lines built from it) are current when
        /// the call returns true. Game-thread only: a call off the game thread is refused. False,
        /// with one log line and no change, for a dead or empty handle, a character without a
        /// record, a load where the flush did not resolve, or a fault.</summary>
        public bool InvalidateModifiers() =>
            Ck2NetRuntime.Host.InvalidateModifiers(RawPointer) != 0;
    }

    /// <summary>The result of a timed-duration change (ReduceModifier/ExtendModifier and the flag
    /// counterparts): Refused writes nothing; Changed moved the deadline; Removed (reduce only)
    /// removed the thing outright; NoDeadline is a permanent or untimed thing left untouched.</summary>
    public enum DurationChangeResult
    {
        Refused = 0,
        Changed = 1,
        Removed = 2,
        NoDeadline = 3,
    }
}
