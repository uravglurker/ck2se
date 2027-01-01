# CK2NET: writing a C# mod

CK2NET is the C# mod layer for Crusader Kings II 3.3.3. A mod is one C# class library compiled against the host's `ck2net.api.dll` and loaded by the CK2NET core plugin. It registers script triggers and effects, defines decisions, events and content (buildings, minor titles, job titles, job actions, traits, culture groups and cultures, law groups and laws, opinion and event modifiers, nicknames, game rules and `defined_text` providers), listens to on_actions, can override or wrap existing script keys, and can serve its own HTTP routes. A `.txt` file then uses a registered key the way it uses a shipped one. The author writes no offset, pointer cast or `ck2se` header unless they opt into Tier 3 (`Pointer`).

Related documents: [ck2net-templates.md](ck2net-templates.md) (scaffold, project layout, build, deploy - start here), [samples/hearthlight.md](samples/hearthlight.md) (worked sample), [ck2net-http.md](ck2net-http.md) (HTTP API and routes), [ck2net-webui.md](ck2net-webui.md) (web UI API contract), [testing.md](testing.md) and [build.md](build.md) (running a game, build verbs, test tiers), [ABI.md](ABI.md) (native host table; maintainers only), [README.md](../README.md), [ck2se.md](ck2se.md), [plugins/wasd-pan.md](plugins/wasd-pan.md).

## Core concepts

- **The mod class.** One class derives from `Ck2NetMod` and carries `[Ck2NetMod("<id>")]`. `Configure(ICk2Net net)` is the only place a mod registers anything. The host finds the class, reads its id and calls `Configure` once.
- **`Configure` runs late - after the game's script registry is ready** (on a real run, after the campaign's script parse). A `.txt` word the game did not recognise at parse time still resolves to a key you register, so a key used before the mod existed works. Registration is append-only: no update and no unregister.
- **`Configure` is two-phase.** Every engine-facing `ICk2Net` call in `Configure` (the trigger/effect/override members, `ScoreValue`, `OnAction`, `AddActionEvent`, `Decision`, `Namespace` and `EventNamespace.Event`) is validated and recorded during `Configure`, then applied in call order right after `Configure` returns - still on the same game tick and before the next mod's `Configure`. Content declarations are recorded during `Configure` and applied at the content window after every mod's `Configure`. Host-side surfaces (`Log`, `ModPath`, `HttpApi`, `Ui`, `Keybinds`) stay immediate. A rejected `Configure` drops its pending queue and applies nothing.
- **Script keys** are `<mod id>_<name>`, lower-case, at most 511 characters; the mod id prefixes every trigger and effect key. Event ids are `<namespace>.<ordinal>`; a namespace name takes letters of either case, digits and underscore, at most 511 bytes. See [Names](#names).
- **Scopes and handles.** Script bodies run on a `Character` scope handle; `Title` and `Province` handles are reached by navigation and event targets. A handle is valid only for the duration of the call and must not be stored. Definition handles (`Trait`, `Culture`, `Religion`) and `EventTarget` live for the whole load and may be kept. See [The scope handle](#the-scope-handle).
- **Tiers.** Tier 1 is the typed API (`me.Piety`, `me.HasTrait`, `me.FireEvent`). Tier 2 is `me.Check(text)` / `me.Do(text)`: a named scripted trigger or effect, else a script expression parsed per call. Tier 3 is `me.Pointer`, the raw game object with no guarantees. See [Three escape hatches](#three-escape-hatches).
- **Adding behaviour.** A trigger is a function script calls. A decision and an event are objects the engine lists and opens, built through `net`. Content definitions (`net.Building` and the rest) are recorded at `Configure` and applied after it. On_actions have their own context. Existing keys can be overridden or wrapped. See [The registry](#the-registry), [Defining content](#defining-content) and [Overriding a key](#overriding-a-key).
- **No state in a save on the mod class.** Nothing on the mod class is saved. State that must survive a save lives in the game's own variables and flags, or in the co-save bag (`net.Set`/`me.Set`, see [The co-save](#the-co-save)) - which is why the example counts prayers in a character variable.
- **Logs.** A refusal or a caught exception writes one line to the dated core log (`<CK2 user dir>\ck2se\logs`) naming the mod and key, deduped where the same mistake repeats.

## Quick start

1. Create the mod from the repository root:

   ```
   ck2se new-mod Example --deploy
   ```

   This scaffolds `Example`, builds it and copies it into the CK2 mod folder as `example` (the folder name lowercased, the mod id that prefixes every script key; `--name` sets the display name). The project files, the `dotnet new` route and all build options are in [ck2net-templates.md](ck2net-templates.md).

2. Edit `ExampleMod.cs` - the one class that registers everything:

   ```csharp
   using Ck2Net.Api;

   [Ck2NetMod("example")]
   public sealed class ExampleMod : Ck2NetMod
   {
       public override void Configure(ICk2Net net)
       {
           // Script calls this trigger example_ready.
           net.Trigger("ready", (Character me) => me.IsLanded && me.Piety >= 10);
           // example_piety_at_least = 10: the number on the right arrives as amount.
           net.Trigger("piety_at_least", (Character me, int amount) => me.Piety >= amount);
           // example_pray = yes: one variable point per call.
           net.Effect("pray", (Character me) =>
           {
               me.AddVariable("prayers", 1);
               me.Piety += 1;
               if (me.GetVariable("prayers") >= 10 && !me.HasTrait("zealous"))
                   me.AddTrait("zealous");
           });
       }
   }
   ```

   `example_ready`, `example_piety_at_least` and `example_pray` are now ordinary script keys. Every call in the body is Tier 1; there is no script text.

3. Build and enable it:

   ```
   dotnet build Example\Example.csproj -p:DeployMod=true
   CK2SE.exe -mod example
   ```

   Tick `example` in the CK2 launcher's mod list too, so the game mounts its localisation and script files. `CK2NET` is a core plugin beside `ck2se.dll`; there is no `ck2net` mod to enable.

The compiled assembly, its `.deps.json` and `mod.json` (`{"entry": "Example.dll"}`) live in the mod folder under `ck2se\net`; without `mod.json` the host tries every DLL there in name order. CK2NET loads those folders from the bundled `mods\<id>\ck2se\net` folder beside `ck2se.dll` first (CK2 Options ships this way), then from enabled CK2 mods; a bundled mod has no CK2 launcher descriptor.

### Compatibility

Compile against the host's own `ck2net.api.dll`. A mod whose load fails because it references a retired `Ck2Net.Api` type is logged with one line naming the retired type and its replacement, then `ck2net: mod '<id>' was rejected: ...` and `skipped`, and the loader moves on. Other load failures log the raw rejection.

### Native dependencies

A mod must not ship a native library its managed packages load (for example `e_sqlite3.dll`): the host owns one copy in `plugins\managed\`; a copy under `ck2se\net\` is ignored with one warning.

## The scope handle

`Character` is an opaque handle: a window onto a character, not the character and not a reference that keeps it alive. **A handle is valid only for the duration of the call.** A hook body runs synchronously on the game's thread, and the call returns when it is done; storing a handle in a field, closure, dictionary key, `Task` or timer and using it later is undefined, because the game may have destroyed or reused the character. There is no `Character.FromId`; use `Characters.ById(id)` and re-resolve. A handle resolved in `request.OnGameThread` work is valid until that work delegate returns. Passing a handle to a helper inside the call is fine. Definition handles and `EventTarget` are the exception: they live for the whole load. The scope parameter a body receives is always valid; `IsValid` is for handles that can come back empty (`From`, `Prev`, a scope-typed value, a navigation result).

The table lists the hand-written `Character` members. Generated Base members (`Age`, `Id`, the raw `...Milli` and `...Q15` fields and the rest of `ck2net/Api/Entities/Character.g.cs`) are described under [What a setter does](#what-a-setter-does).

| Member | Meaning |
| --- | --- |
| `IsValid` | a live character. A null, destroyed or empty handle answers false |
| `Id`, `Age` | `int`: runtime character id (assigned once at creation) and age (read only) |
| `Name` | `string`: the character's stored given name (the `std::string` at `character+0x38`, decoded from the engine's Windows-1252 to UTF-8, e.g. `"John"`); `string.Empty` for an empty handle or a refused read |
| `Piety`, `Prestige` | `double` in script units: the stored int is thousandths (raw `PietyMilli`, `PrestigeMilli`). **Not rounded**: 399900 reads 399.9, so `me.Prestige >= 400` answers what script's raw int compare answers |
| `Wealth` | `double` gold from the Q15 store (`raw / 32768.0`; raw `WealthQ15`, `Treasury`). A write adds the nearest whole Q15 delta through the engine's income mutation, so `me.Wealth = me.Wealth` calls nothing. It does not bump the player's `money_in` observer. An empty handle refuses with one line |
| `Fertility`, `Health` | `double` in script units, **read only** (the engine recomputes both from their base; raw `FertilityMilli`, `HealthMilli`). `AddFertility` writes the base; the save's `fer` and `health` keys print the **base** slots, `BaseFertility` and `BaseHealth`, never these |
| `Score` | `double` in script units (raw `ScoreMilli`), read only; no trigger or effect key mutates it |
| `Diplomacy`, `Martial`, `Stewardship`, `Intrigue`, `Learning` | `int`: the attribute total (base + modifiers + penalty, floored at 0). **Read only** |
| `BaseDiplomacy`, `BaseMartial`, `BaseStewardship`, `BaseIntrigue`, `BaseLearning` | `sbyte`: the stored base, the only writable member of each pair, so `me.BaseDiplomacy += 1` compiles and `me.Diplomacy += 1` does not. A write runs the engine's own `change_diplomacy = value - current` (Tier 2), so call it from a body or a `Character.InScope` scope |
| `IsLanded`, `IsRuler`, `InCommand` | `bool`: primary title valid; the character's first realm title valid; `in_command = yes` (a dead handle answers false) |
| `SocietyMemberOf(name)` | `bool`: `society_member_of = <society>` by interned name. A character in no society, or an unknown name, answers false |
| `SocietyRank` | `int`: the value `society_rank` compares, `-1` when the character is not a member. `society_rank = N` means `N <= rank`; `society_rank == N` is equality; guard `SocietyRank >= 0` before translating `!=` or `<` |
| `SocietyRankIs(society, rank)` | `bool`: `society_rank = { society = X rank == N }`. Equality only; another society answers false even at the same rank |
| `HasTrait(name)`, `HasTrait(Trait)` | the `trait` test; the `Trait` form takes a resolved definition |
| `Traits`, `NumOfTraits` | `TraitSpan` of live trait ids; `NumOfTraits` is `Traits.Count` |
| `HasFlag(name)` | the flag probe; a name the character does not hold is false and does not create the flag |
| `HasVariable(name)`, `GetVariable(name)` | `HasVariable`: the name exists in the character's variable store. `GetVariable`: `double` in script units (stored int32 over 1000, unrounded, `0` when unset; raw `GetVariableMilli`). Guard with `HasVariable` where 0 must not be the answer (`check_variable` is false on an unset variable) |
| `AddVariable(name, double)`, `SetVariable(name, double)` | the game's variable store in script units: `SetVariable(name, 5)` stores 5000 and `AddVariable` adds 5000, so `check_variable = { which = x value = 5 }` agrees. `AddVariable` adds to an unset name as 0 and wraps on overflow; `SetVariable` replaces in place and stamps no date. Raw forms `AddVariableMilli`, `SetVariableMilli`. A stored 0 does not survive a save |
| `AddTrait(name)`, `RemoveTrait(name)`, `SetFlag(name)`, `ClearFlag(name)` | writes |
| `FlagDaysLeft(name)`, `SetFlag(name, days)`, `ReduceFlag(name, days)`, `ExtendFlag(name, days)` | timed flags over the flag's own date word: `int?` remaining whole days on a held timed flag: `null` when not held, unknown or refused; `-1` held with no deadline (a plain flag); `N >= 1` otherwise. `SetFlag(name, days)` sets a deadline `now + days * 0x18` (an existing plain or timed flag becomes timed with this deadline: re-arm, overwrite). `ReduceFlag` and `ExtendFlag` answer `DurationChangeResult`: `Changed` the deadline moved, `Removed` (reduce only) the flag was cleared outright when the new deadline is at or before now, `NoDeadline` a held flag with no future deadline left untouched, `Refused` for `days < 1`, unknown name, not held, missing date accessor, a missing daily sweep hook (writes only), a deadline past `446453376` or a fault |
| `HasArtifact(name)`, `AddArtifact(name)`, `DestroyArtifact(name)`, `Artifacts` | the character's artifacts. `HasArtifact` is `has_artifact`, type level: true when any owned instance is of the named definition (two copies answer true once; the count is `Artifacts.Count`/`NumOfArtifacts`). `AddArtifact` is `add_artifact`: it resolves the definition live and creates a new instance through the engine's create and add bodies (a non-stacking definition already owned is refused with the engine destroying the new instance). `DestroyArtifact` is `destroy_artifact = <name>`: it destroys the first owned instance of the definition; an indestructible definition is refused. Unknown names, a dead handle, a missing record and the duplicate/indestructible/not-owned refusals each log one line and change nothing. `Artifacts` is an `ArtifactSpan` of `OwnedArtifact` (`Id`, `Type`, `IsActive`, `IsEquipped`) |
| `OpinionOf(other)` | `int`: opinion of `other`, clamped -100..100, 100 for self; `int.MinValue` when either handle is not live |
| `AddOpinion(other, value)` | `opinion = { who = other value = value }`: `value` one-point rows of the default temporary opinion type; a zero or negative `value` is refused with one line |
| `AddOpinion(other, modifier, years, months)` | one row of the named opinion-modifier definition, expiring after `years` (wins over `months`), or eternal when neither is given. An unknown modifier is refused |
| `AddFriend(other)`, `AddRival(other)`, `AddLover(other)` | `add_friend`, `add_rival`: mutual writers, both directions in one call. `add_lover`: the one-direction writer called both ways, so `IsLover` holds on both sides |
| `AddBetrothal(other)` | `add_betrothal`: divorces each side's last spouse, then writes both betrothal slots and fires `on_betrothal` on both sides |
| `RevealPlot(discoverer = null)` | `reveal_plot`: reveals this character's own plot. `discoverer` is the right-hand character; null is `reveal_plot = yes` |
| `Random(min, max)` | `int`: `min` inclusive, `max` exclusive. See [Determinism](#determinism) |
| `Check(nameOrText)` / `Do(nameOrText)` | Tier 2. See [Three escape hatches](#three-escape-hatches) |
| `FireEvent(name)` | fires any event the engine can name in this character's scope, with the event chain a script fire builds. Overloads: `(name)`, `(name, chain => { chain.FROM = ...; })`, `(name, days, random = 0)`. See [Firing](#firing) |
| `SaveAsTarget(EventTarget)`, `Target<T>(EventTarget)`, `Target(EventTarget)` | event targets. See [Event targets](#event-targets) |
| `Scope<T>(key)`, `Scope(key)`, `TryScope<T>(key, out T)` | scope navigation. See [Scope navigation (v2)](#scope-navigation-v2) |
| `Root`, `From`, `Prev`, `Fromfrom` | chain slots. See [Scope stack and event chain](#scope-stack-and-event-chain) |
| `InScope<T>(work)`, `InScope(work)` | runs synchronous game-thread work in a clean evaluation context rooted at this character, so `FireEvent`, `Check`/`Do`, scope navigation, event targets and chain reads work outside a hook body (for example in `request.OnGameThread` work). See [Running outside a body](#running-outside-a-body) |
| `Liege`, `HolderScope`, `Owner` | `Character` handles: the `liege`, `holder_scope` and `owner` links |
| `Capital` | `Province` handle: the `capital` link |
| `CapitalHolding` | `Title` handle: the `capital_holding` link, read only |
| `PrimaryTitle` | `Title` handle: the character's primary landed title (the engine's primary-title body, `FUN_140200870`); the empty `Title` (`IsValid` false) for an unlanded or dead character |
| `ScopeProvince` | `Province` handle: the province the call's context is scoped to; empty when there is none, outside a body or outside a `Character.InScope` scope |
| `FromfromTitle` | `Title` handle: the title the call's FROMFROM scope carries |
| `Titles` | `TitleSpan`: titles this character holds |
| `Vassals`, `Children`, `Courtiers`, `Siblings`, `DynastyMembers`, `RealmCharacters`, `CourtiersOrVassals` | `CharacterSpan`: the character's sets. See [Walking a character's sets](#walking-a-characters-sets) |
| `DemesneProvinces` | `ProvinceSpan`: held county titles mapped to their province ids |
| `Religion`, `SecretReligion`, `TrueReligion`, `ReligionGroup`, `SecretReligionGroup`, `TrueReligionGroup` | `ReligionInstance` / `ReligionGroupInstance` handles: the faith at its registry ordinal and script name, and its group. The true faith falls back to the public one; a secret faith has no group of its own |
| `HasReligion(name)`, `HasReligion(Religion)`, `HasReligionGroup(name)`, `HasSecretReligionGroup(name)`, `HasTrueReligionGroup(name)` | the `religion` and `religion_group` tests: resolve the name and compare by identity. Unknown name is false |
| `SetReligion(religion)`, `SetReligion(name)` | `religion = <religion>` as an effect: writes the public faith after the engine's Holy Order leader guard. The `unsafe_religion` bypass and a non-religion or dead handle write nothing. Returns `bool` |
| `ControlsReligion` | `bool`: `controls_religion` - head of the religion followed |
| `Culture`, `HasCulture(name)`, `HasCulture(Culture)` | the culture as a `CultureInstance` (script name, no ordinal) and the `culture = name` test by identity |
| `HasCultureGroup(name)`, `CultureGroupInstance` | the `culture_group = name` test and the group handle |
| `SetCulture(culture)`, `SetCulture(name)` | `culture = <culture>` as an effect: writes the culture; the independent-ruler arm refreshes realm title names. A dead handle or non-culture writes nothing. Returns `bool` |
| `SameCultureAs(other)` | `culture = FROM`: resolves the other scope, compares culture pointers; false for a refused row, null field or the no-culture singleton |
| `SameDynastyAs(other)`, `IsLowborn` | `dynasty = FROM` compares raw pointers with no validity gate, so two dynasty-less characters answer true; `is_lowborn` is true when the dynasty is not a real dynasty (`dynasty = none` is the same answer) |
| `HasLaw(name)` | `bool`: the character's realm holds this law |
| `HasTier(TitleRank)` | `bool`: `tier = rank`; `TitleRank.None` is always false |
| `IsMarried`, `IsFemale`, `IsAi`, `IsPowerfulVassal`, `IsPrisoner` | `is_married = yes` (two-operand form absent); `is_female = yes`; `ai = yes` (negated player bit, empty handle false); `is_powerful_vassal = yes`; `prisoner = yes` (a record flag, not a captor link) |
| `SameSexAs(other)`, `IsOppositeSexTo(other)` | `same_sex = <scope>` (non-live handle false) and its complement `is_opposite_sex = <scope>` |
| `HasHeresies` | `bool`: `has_heresies = yes`; a live heresy of the character's religion |
| `HasDlc(name)`, `HasGameRule(name, value)` | both scope-free: `has_dlc = "Name"` (`Reapers`, `Mystics`, `Monks and Mystics` are mapped aliases) and `has_game_rule = { name = X value = Y }`; an unknown name, rule or option is false |
| `IsFriend(other)`, `IsRival(other)`, `IsLover(other)` | `is_friend`/`is_rival` (destroyed handle or self false); `IsLover(other)`: `is_lover = <scope>`, walks the **other** handle's lover set (dead `other` false; one-operand form absent) |
| `IsSibling(other)`, `IsCloseRelative(other)`, `IsMotherOf(child)` | `sibling = <scope>` (shared live father or mother, half siblings count); `is_close_relative = <scope>` (accepted relation codes, excluding friends/rivals/lovers); `is_mother = <scope>` |
| `IsLiegeOrAbove(other)` | `bool`: `is_liege_or_above = <scope>`; walks the liege chain to the argument. The `_of` spellings are not members |
| `IsAtLocation(province)`, `IsAtLocation(other)`, `LocationProvince` | `bool`: `at_location = <scope>`, compared by province id; both argument forms agree. An unlanded courtier resolves through its court head. `LocationProvince` is the province id, `-1` when unavailable |
| `IsAlive` | `bool`: `is_alive = yes` (death bit clear and world date inside the birth/death window). Not `IsValid`: a live handle whose death date passed is false |
| `IsPatrician`, `IsHeretic` | `is_patrician = yes` on a character (family-palace title valid); `is_heretic = yes` (public religion has a valid parent) |
| `HasMinorTitle(name)`, `HasJobTitle(name)`, `HasPlot(name)` | `has_minor_title` / `has_job_title` / `has_plot` by name; unknown or no match is false. The one-operand forms and `has_plot`'s scope-target form have no member |
| `NumOfCountTitles` | `int`: `num_of_count_titles` - held titles whose rank is County. Compare in C#, e.g. `me.NumOfCountTitles >= 2`; the `_in_realm` keys are not exposed |
| `Imprison()`, `Abdicate(value = true)`, `Banish()` | `imprison = yes` (one-operand prison action), `abdicate = yes/no` (the engine's abdicate effect), `banish = yes` (one-operand). Each returns `bool`; a dead handle or unresolved body answers false |
| `AddFertility(delta)` | `fertility = <delta>` as an effect: adds the delta in script units to the base and runs the engine setter, which recomputes the effective value. A dead handle writes nothing |
| `AddMilitaryTechPoints(points)`, `AddEconomyTechPoints(points)`, `AddCultureTechPoints(points)` | `military_techpoints` / `economy_techpoints` / `culture_techpoints` in a character scope: adds in script units to the character's **realm** tech-point pool (thousandths), floored at 0. A character with no realm writes nothing |
| `Die(reason, killer)` | `death = { death_reason = <type> killer = <character> }` as an effect. `reason` is a `Death` definition or null (natural death); `killer` is the credited character. Any reason name is accepted but should be a death type. An already-dead character is refused |
| `GiveNickname(nickname)`, `GiveNickname(name)` | `give_nickname = <name>`; queues the engine's own nickname request. Null or empty writes nothing |
| `ScaledWealth(X)`, `ScaledWealthIs(X)` | `scaled_wealth = X` as an effect (X of the character's yearly income, not a fixed number; amounts below one gold are lifted to one gold; the player's `money_in` observer is not ported) and as a trigger (the treasury holds X of the yearly income; a dead handle is false) |
| `HasModifier(name)`, `AddModifier(name, days = 0, hidden = false)`, `RemoveModifier(name)`, `RemoveModifiers()` | `has_character_modifier`; `add_character_modifier` (`days <= 0` means no expiry, unknown name false; the four-argument overload adds the block's `inherit = yes`); `remove_character_modifier`; removes every character modifier |
| `ModifierDaysLeft(name)`, `ReduceModifier(name, days)`, `ExtendModifier(name, days)` | `int?` remaining whole days on a held modifier: `null` when not held, unknown or refused; `-1` permanent; `0` on the expiry day itself; `N` otherwise. `ReduceModifier` and `ExtendModifier` answer `DurationChangeResult`: `Changed` the expiry moved, `Removed` (reduce only) the modifier was removed outright, `NoDeadline` a permanent modifier left untouched, `Refused` for `days < 1`, unknown name, not held, missing date accessor or a fault |
| `InvalidateModifiers()` | `bool`: requests this character's modifier recalculation now - see [Modifier invalidation](#modifier-invalidation). Not a script key; a dead or record-less handle answers false 
| `SetCustomModifier(key, body)`, `ChangeCustomModifier(key, body)`, `RemoveCustomModifier(key)`, `HasCustomModifier(key)` | `bool`: this character's custom block for a key declared with `net.CustomModifier` - see [Custom modifiers](#custom-modifiers). Not script keys; a custom modifier is not an engine modifier, so `has_character_modifier` does not see it |
| `AddDynamicModifier(key)`, `RemoveDynamicModifier(key)`, `HasDynamicModifier(key)` | `bool`: this character's presence for a key declared with `net.DynamicModifier` - see [Dynamic modifiers](#dynamic-modifiers). Presence only, no value argument; a dynamic modifier is not an engine modifier, so `has_character_modifier` does not see it |
| `CreateCharacter(spec)` | `create_character = { ... }`. See [Creating a character](#creating-a-character) |
| `Pointer` | Tier 3. See [Three escape hatches](#three-escape-hatches) |

`who = <target>` is not an effect and has no member: in an `opinion` block it is the target the effect is about, and in C# that target is the first argument (`me.AddOpinion(other, ...)`, `me.AddBetrothal(other)`, `me.AddLover(other)`), not a `Who()` member. `reveal_plot`'s bare right-hand character is the same idea: `RevealPlot(discoverer)`, with `RevealPlot()` for `reveal_plot = yes`. A member that reads a computed value has no setter; the base member beside it is the only write. A name test logs one line per miss, deduped per set; a null or empty name logs nothing.

**Variables are thousandths on both sides.** Script stores `set_variable = { which = x value = 5 }` as 5000, `check_variable` compares 5000 to 5000, and the save prints `x=5.000`. The `...Milli` members are the raw int32 with no conversion; `global_` and `local_` prefixes are not special, and a variable holding 0 is not written to a save. The fixed-point helpers are `ModifierBlock.ToMilliUnits(float)`, and `ScriptUnits.ToMilliUnits`, `ScriptUnits.FromMilliUnits`, `ScriptUnits.ToQ15Units` and `ScriptUnits.FromQ15Units`. **Flags** are keyed by the script name itself: a plain `set_character_flag = foo` and C# `SetFlag("foo")`/`HasFlag("foo")` resolve the same interned id, so a flag written in a `.txt` decision, event or scripted effect is the flag C# reads and the other way round. Each character's own store holds the ids it holds, so the same name on two characters is two independent flags. `SetFlag` interns the name (the table never reclaims it); `HasFlag` and `ClearFlag` only look up. The script's scoped form `set_character_flag = foo@<target>` (`@ROOT`, `@event_target:x`, ...) is a different, engine-suffixed key, not the plain flag the C# members name.

**Timed flags are a deadline in the flag's own date word.** A character flag already carries a parallel date word beside its interned id; a timed flag writes `now + days * 0x18` there. The daily update sweep (before that day's scripts and events) clears a timed flag when its date is at or before the new day, and drops a flag whose date was re-stamped or removed. So a timed flag set on day D with N whole days is present for the rest of day D and days D+1 .. D+N-1, and is cleared at the start of day D+N; `FlagDaysLeft` reads N on day D and 1 on day D+N-1 (`0` is not observed while the flag is held; a held flag with a date at or before now is the no-deadline `-1` answer). A plain `SetFlag(name)` or a script `set_character_flag` overwrites the date with today: it becomes a normal held flag, `FlagDaysLeft` answers `-1` immediately, and the timer is cancelled (the sweep drops the stale index entry, never the newly set flag). A timed `SetFlag(name, days)` on a held plain or timed flag re-arms it to the new deadline. `ReduceFlag` subtracts whole days and clears the flag through the engine flag clear body when the new deadline is at or before now; `ExtendFlag` adds whole days and refuses a deadline past `446453376`, the last date word whose float year product is exact. Calling either on a held flag with no deadline answers `NoDeadline` and leaves it untouched; `days < 1` is refused with one log line and writes nothing. A timed flag's deadline is its date word in the character's saved `flags={}` block, so it survives a save and load; the plugin index is rebuilt on the first sweep after a load from every flag date at or after the new day (a deadline at or before the saved day is indistinguishable from a normal flag and stays a plain held flag). The daily sweep and the entries are game-thread only, and a load that refuses the daily update hook makes timed sets and extends fail closed with one log line while reads and reduce still work. **`had_character_flag` does not mix with timed flags**: it reads the same future date word as a negative elapsed age, so its default `days <= elapsed` form is false until `days` after the deadline, and `NOT = { had_character_flag = { flag = x days = 0 } }` is true while a timed flag is held. Use `has_character_flag`/`HasFlag` for presence and `FlagDaysLeft` for the remaining time.

**Artifacts are world objects in the character's owned id list.** The owned list is the engine's vector of 32-bit world ids at `record+0xd3c` (data `record+0xd44`, count `record+0xd50`), so `Artifacts.Count` and the generated `NumOfArtifacts` read the same word. The definitions resolve live at call time through the artifact registry name hash, so a `net.Artifact` appended at the content window is visible to a later `HasArtifact`/`AddArtifact`/`DestroyArtifact` (a `.txt` `add_artifact = <name>` parsed before the append is not: it resolves at parse time). `HasArtifact` is type level and compares each live instance's definition pointer, so two copies of one type answer true and a stale list id is filtered out; `AddArtifact` creates a fresh instance, stamps its created date to today and inserts the id through the engine's add body, which applies the engine's duplicate rule: when the definition's `stacking` is 0 and the character already owns that type, the engine destroys the new instance and the call is refused with one line. `DestroyArtifact` removes the first owned instance of the definition through the engine's remove and free bodies; an indestructible definition is refused with one line. `Artifacts` walks the owned list live (one host call per element: the 32-bit world id, the definition script name, and the active and equipped bytes; a dead id is skipped) and `ToArray()` takes one snapshot. Artifact ownership is saved in the engine's top-level `artifacts` section (owner and original owner on the instance), so it survives a save and load with the game's own reader. **First cut leaves out**: transfer between characters (`transfer_artifact`), equip/unequip and slot capacity, artifact flags (`*_artifact_flag`), history, created/obtained dates, custom name/description/picture, and the artifact-scope views (`artifact_owner`, `original_artifact_owner`, `previous_artifact_owner`, `artifact_type`, `is_artifact_same_type_as`, `artifact_age`). The entries are game-thread only.

**Modifier durations are whole days on an absolute expiry date.** `add_character_modifier` with `days > 0` stores `now + days * 0x18` at the instance's expiry (`+0x18`); `days <= 0` stores the never-expires sentinel `0x29C77F8` (script date 1.1.1, reported as `-1`). The daily sweep removes an instance only when `0x29C77F8 < expiry < now` (strict `<`), so `days = 1` added on day D survives the rest of D and all of D+1 and is removed at the start of D+2; `ModifierDaysLeft` reads `N` on day D, decreases by one each tick and reads `0` on the expiry day itself (the last day the modifier is still held). Re-adding a held modifier through `AddModifier` overwrites the expiry in place: a timed re-add re-arms it to `now + days * 0x18`, and `days <= 0` makes it permanent and cancels the timer. `ReduceModifier` subtracts whole days from a timed expiry and removes the modifier through the engine remove body when the new expiry is at or before today or at the sentinel, so it never writes an expiry at or below the sentinel; `ExtendModifier` adds whole days and refuses an expiry past `446453376`, the last date word whose float year product is exact. Calling either on a permanent modifier answers `NoDeadline` and leaves it untouched; `days < 1` is refused with one log line and writes nothing. The save stores the absolute expiry date (omitted for a permanent modifier), so the remaining days survive a save and load. A script `stacking = yes` modifier can leave duplicate instances of one definition: the read and the change work on the first match, and a reduce to zero removes every copy as the engine remove does. The modifier entries are game-thread only.

**Religion and culture are definition objects, compared by pointer.** A `ReligionInstance` is a live handle, not a content `Religion`. `SecretReligion` and `TrueReligion` are separate state: a character that never converted has an empty secret religion, and an empty handle answers false for every `secret_religion = X`. `Dynasty` has no handle, no name form and no kind. `Root`, `From`, `Prev` and `Fromfrom` read the call's chain slots, not a link from this handle: `me.Root` and `other.Root` are the same character inside one call. See [Scope stack and event chain](#scope-stack-and-event-chain).

### Running outside a body

`Characters.ById(id)` resolves on the game thread without a body context: the engine's by-id lookup returns the registry object for a positive id directly. Typed field reads and writes (`HasFlag`, `SetFlag`, `AddTrait`, the attribute base writers and the rest) need no evaluation context either, so `request.OnGameThread` work can use them after a `Characters.ById` call.

`FireEvent`, `Check`/`Do`, scope navigation (`Scope<T>`, `Liege`, `Target`), event targets (`SaveAsTarget`) and the chain reads (`Root`, `From`, `Prev`, `ScopeProvince`) read the call's evaluation context. Outside a hook body, run those calls inside `Character.InScope`:

```csharp
net.HttpApi.MapPostAsync("/example/boon", async request =>
{
    return await request.OnGameThread(() =>
    {
        Character ruler = Characters.ById(playerId);
        if (!ruler.IsValid)
            return HttpResult.NotFound("no live character");
        return ruler.InScope(() =>
        {
            ruler.SetFlag("example_boon");
            ruler.FireEvent("example.1");
            return HttpResult.Ok(new { id = ruler.Id });
        });
    });
});
```

`character.InScope(work)` opens a clean 0x108 evaluation context rooted at that character, attributed to the calling mod (the route's mod id inside `request.OnGameThread`), runs `work` synchronously and destroys the context when `work` returns or throws. Inside it the context's ROOT and scope character are that character, FROM and PREV are empty, and the event-target table lives for the duration of that one scope call. `FireEvent` therefore uses the scope character as FROM when no explicit `chain.FROM` is given, `Check`/`Do` evaluate on a clone of the scope context, and `Target`/`SaveAsTarget` see the names saved earlier in the same `InScope` callback. Nested `InScope` calls restore the outer context when the inner one returns. The scope is game-thread only: an off-thread call, an empty or dead character, a full nesting stack or an unwired scope engine writes one warning line and runs no work; `InScope<T>` answers `default` and `work`'s own exception propagates after the scope closes. The `Character` handle stays valid until the enclosing hook body or `request.OnGameThread` delegate returns.

### Creating a character

`Character.CreateCharacter(spec)` is the `create_character = { ... }` effect. It returns the new `Character` (owned by the world, valid for the call like any handle), or null when refused. A null spec uses the defaults.

| `CreateCharacterSpec` member | Meaning |
| --- | --- |
| `Age` | `int`; a negative value picks a random age, 0 is a newborn |
| `Female` | `bool`: `female = yes` |
| `RandomTraits` | `bool`: `random_traits = yes` |
| `Attributes` | `CharacterAttributes?`: five attribute values `{ diplomacy martial stewardship intrigue learning }`; 0 is skipped and above 100 is clamped |
| `Name` | `string?`: written into the character's name; null keeps the engine's generated name |
| `Culture`, `Religion` | `string?`: names resolved in the registries; null or empty takes the scope character's own |
| `Dynasty` | `long`: numeric dynasty id; 0 is NONE |
| `Dna` | `string?`: bytes stored in the character's DNA vector |
| `Traits` | `IReadOnlyList<string>?`: trait names added through the engine's add-trait writer |
| `Father`, `Mother` | `Character?`: the parents; null leaves the engine's empty parent |

A null scope, a scope with no court head, an unknown culture or religion, or an unresolved engine writer is refused with one line and a null return before the creator is called, so a pre-flight null is never a half-built character. A fault inside the creator after it registers the object can leave a registered character the body did not finish.

### Every character field the engine stores in thousandths

One rule: a character member over a store scaled by 1000 reads and writes script units. Every such store is in this table; anything absent is not thousandths.

| Member | Unit | The member answers |
| --- | --- | --- |
| `Prestige` / `PrestigeMilli` | thousandths | `double` script units both ways; the raw row is the generated `PrestigeMilli` |
| `Piety` / `PietyMilli` | thousandths | same, same raw row |
| `Wealth` / `WealthQ15` | Q15 | `double` gold: `raw / 32768.0`, written as the nearest whole Q15 delta |
| `Fertility` / `FertilityMilli` | thousandths | `double`, read only; the engine recomputes the effective slot from the ctor's 500 base |
| `Health` / `HealthMilli` | thousandths | `double`, read only; the ctor starts at 5000 |
| `GetVariable` / `AddVariable` / `SetVariable` | thousandths | `double` script units; the raw members are the `...Milli` forms |
| `BaseFertility` | thousandths | raw `int`, **not converted by design**: the save's `fer` slot, ctor starts at 500 |
| `BaseHealth` | thousandths | raw `int`, **not converted by design**: the save's `health` slot (5.000 stores 5000), the base of the recompute |
| `Diplomacy`..`Learning` / `BaseDiplomacy`.. | thousandths | `int`: the total already divides by 1000; the base is an attribute point, not a script unit |
| `Score` / `ScoreMilli` | thousandths | `double`, read only: `ScoreMilli` is the raw row and `Score` converts with `ScriptUnits.FromMilliUnits` |
| `ModifierBlock` accessors (`Fertility`, `Health`, `Prestige`, ...) | thousandths | `float`, script units: converted to the engine's x1000 with half-away-from-zero rounding, so `-0.1` is stored as `-100` |

### Definition handles

A trait, culture and religion are **definitions**, not per-character instances: resolving a name is a registry lookup, so `me.HasTrait("genius")` inside a loop pays for it once per character. The definition handle resolves the name once and tests with no second lookup:

```csharp
Trait genius = Trait.Get("genius");             // one lookup; IsValid false for an unknown name
foreach (Character courtier in me.Courtiers)
    if (courtier.HasTrait(genius)) { ... }      // the id test, no registry lookup
```

| Type | `Get` answers | The test |
| --- | --- | --- |
| `Trait` | `IsValid` and `Id`, the engine trait id stored in the character's trait vector | `HasTrait(Trait)`: the vector scan by id |
| `Culture` | `IsValid` only - its script name is its identity | `HasCulture(Culture)`: pointer identity |
| `Religion` | `IsValid` and `Id`, the registry ordinal | `HasReligion(Religion)`: pointer identity |

`Get` never returns null: an unknown name answers a handle with `IsValid` false (and `Id` -1 for `Trait`/`Religion`) and one deduped warning line. A `Trait`, `Culture` or `Religion` a mod constructs to declare content is a registry record, not a resolved engine object, so it reads `IsValid` false and a test handed one answers false. A definition is one object for the whole load, so - unlike a `Character` - it may be cached and reused across calls.

## Global flags

`GlobalFlags` is the static class for the world's own flag store (`world+0x68`), which script reaches with `has_global_flag`, `set_global_flag` and `clr_global_flag`. There is no world handle in the managed surface, so these are static members beside `Characters`:

| Member | Meaning |
| --- | --- |
| `GlobalFlags.Has(name)` | `bool`: `has_global_flag`; probes the flag intern table without inserting, so a name that was never interned is false and stays absent. A null or empty name is false with no line |
| `GlobalFlags.Set(name)` | `set_global_flag`: interns the bare name and sets it in the world store, stamping or refreshing its date. A null or empty name writes nothing and logs no line |
| `GlobalFlags.Clear(name)` | `clr_global_flag`: clears the name from the world store, probing the intern table only; an unknown name is a no-op and interns nothing |

A global flag is keyed by the script name itself with the same byte-exact rules as a character flag: a plain `set_global_flag = foo` and `GlobalFlags.Set("foo")`/`Has("foo")` name the same interned id, and a flag written in a `.txt` decision, event or scripted effect is the flag C# reads and the other way round. The script's scoped form `set_global_flag = foo@<target>` is a different, engine-suffixed key. Global flags and character flags are separate stores: the same name can be held on the world and on a character independently, and a `global_` name prefix is not special for flags.

`has_global_flag` is presence-only: it scans the world store's ids and reads no date, and so is `GlobalFlags.Has`. `Set` stamps the date the engine's `had_global_flag` reads and the save writer persists; this surface has no `Had` member and no timed global flags in this release. The world's `flags={ ... }` save block carries the ids and their dates through a save and load, so a global flag survives a load. All three members are game-thread only: the world flag store has no lock, like the character flag store. An unresolved world pointer or an unreadable store answers false / writes nothing with one log line naming the call (once per process); an unbound host answers false / no-op.

## What a setter does

A generated Base property assignment stores what the right-hand side asked for. Each generated member has a mechanism and no setter compiles that does nothing:

- **raw** - a plain store, the way the game's save reader writes it (for example `PietyMilli`);
- **do** - no direct writer exists, so `TrySet<Name>` reads the current value and runs the engine's own `<key> = value - current` effect through Tier 2. It runs through the caller's context, so call it from a body; a failed getter read refuses it before any text is built;
- **refuse** - nothing is stored; one log line names the reason (`write-none`, `no-mutator`, `identity`, `derived`).

`TrySet<Name>` answers true when the store, the mutator or the effect succeeded and false for a refusal. The property setter discards that answer, so a refused assignment is silent to the caller and leaves one line in the dated core log:

```
base member 'Character.BaseFertility' set refused: no-mutator - nothing written
```

Of the generated `Character` members (`ck2net/Api/Entities/Character.g.cs`), three rows write: `PietyMilli`, `PrestigeMilli` and `ActivatePlot` (raw); five run an effect: `BaseDiplomacy`, `BaseMartial`, `BaseStewardship`, `BaseIntrigue`, `BaseLearning`; the rest refuse. Readable rows include `Age`, `Id`, `IsValid`, the raw `...Milli`/`...Q15` fields, `YearOfBirth`, `NumOfArtifacts`, `NumOfClaims`, `NumOfFriends`, `NumOfRivals`, `NumOfPlotBackers`, `MonthlyIncome`, `YearlyIncome`, `RealmSize`, `IsPregnant`, `IsDying`, `Immortal`, `IsPlayable`, `DiplomaticImmunity`, the five `Ai*` personality bytes, the `Is*` flags and more; the full list is in the file itself. A failed read comes back as a sentinel, never a neutral value: `int.MinValue`, `sbyte.MinValue`, `ushort.MaxValue`, `byte.MaxValue` or `false` - the same answer for an empty handle, a refusal and a fault. Boolean members also have `Try<Name>(out bool)` that reports whether the read succeeded; other getters answer only the sentinel.

## Scope navigation (v2)

A body's scope is a `Character`, and navigation starts there: one call resolves one navigation key to another scope.

```csharp
Character liege = me.Scope<Character>("liege");        // one link, typed; default() when empty
Scope     title = me.Scope("primary_title");           // erased: the pointer and the kind
if (me.TryScope("primary_title", out Title t)) { ... } // the bool form, same call
```

`Scope<T>` is one native call plus a kind compare and allocates nothing per call. `T` is `Character`, `Title`, `Province` or `BloodlineInstance`; any other type is an argument error. `Scope(key)` makes the same call and returns the erased handle. The key is the script spelling: any case is accepted (folded to lower), it must be ASCII and at most 511 bytes, and an empty key is refused like a typo.

| Native answer | Api result |
| --- | --- |
| the handle resolves, and its kind is `T` | the handle |
| the handle resolves, and its kind is another | `default(T)` and one warning line naming the key and both kinds |
| the key is a link but did not resolve | `default(T)`, no line |
| not a navigation key, or its arm writes no slot | `default(T)` and one warning line naming the key |

An empty relationship - `father` on a character with no father - is the third row and therefore silent. A typo, a value or trait word, or a key whose arm writes no slot this entry can hand back (`society`, `siege`, `wonder` and 14 others) is the fourth row and one line; the first 16 distinct refusals are remembered and not written again. `Scope` exposes `Kind` (`ScopeKind`), `IsValid` and `Pointer` (Tier 3). A handle of a kind other than the one asked for never comes back through the typed call.

### Handles

`IsValidScope` is the one place every handle asks: `Character` its validity bit (a null, destroyed or empty handle is invalid), `Title` the resolved title's validity test, `Province` the world's province table (the handle *is* the id), `BloodlineInstance` answers invalid until its entry ships. A build whose world pointer did not resolve answers invalid with one line for a province; a province or bloodline `Pointer` is the id, not an address. `ScopeKind` is `None`, `Character`, `Title`, `Province`, `Bloodline`, `Object`. Kind 5 (`Object`) is reserved and no scope link produces it; an event-target entry may hold it and the erased read reports it, with `IsValid` false and no typed handle. `Society` and `War` are not handles. Every handle is call-scoped like `Character`.

### Titles: id and name

A title is two objects: a record in the engine's paged title pool and the `CTitle` its data lives on. The pool slot is the id, so a title's identity is its index.

| Member | Meaning |
| --- | --- |
| `Id` | the pool slot, read when the handle was produced (`-1` on an empty handle or an object the pool does not own) |
| `Name` | the title text decoded from Windows-1252 to UTF-8, `null` - never `""` - when the record has no title data or a byte is undefined, with one log line |
| `IsValid` | the engine's own landed-title test |
| `Rank` | `TitleRank`: `Barony`, `County`, `Duchy`, `Kingdom`, `Empire`, or `None` for an empty title or a kind outside 1..5 |
| `Holder` | the character the title names as holder, as a `Character` handle; `default` for an unheld title. A dead holder is still answered; `IsValid` refuses it |
| `Province` | the county's province id; `0` for a title whose tier is not County. This is the id `DemesneProvinces` maps each held county through; a holding (barony) answers `0` here |
| `HasBuilding(name)` | `bool`: `has_building` in title scope, over the holding's building list |
| `AddBuilding(name)` | `bool`: `add_building = <name>`, through the engine's settlement writer. False for an unknown name, for a building whose holding type is not this title's, and for a non-title handle |
| `RemoveBuilding(name)` | `bool`: `remove_building = <name>`; a name the holding does not have is a no-op |
| `Get(id)` | resolves a title by pool id; a bad id is `default`, with one line naming it (first 16 distinct ids) |
| `SaveAsTarget(target)` | stores this title in the call's event-target table |
| `Pointer` | Tier 3: a pool record for `Get`, the `CTitle` for a walk or a scope link |

### Provinces: modifier effects and technology

A province handle is its id, so `Province.Id` is what the province-modifier effects key on. The effects resolve the province object from the world's province table and call the engine's writer.

| Member | Meaning |
| --- | --- |
| `Id` | the map's province id (the handle's value) |
| `IsValid` | the world's province table holds an entry at this id |
| `AddModifier(name, days = -1)` | `add_province_modifier = { name = X duration = Y }`; `days` is the duration, negative means no expiry (the default). An id outside the table or an unknown name writes nothing |
| `RemoveModifier(name)` | `remove_province_modifier = X`; removes the matching modifier by name |
| `TechLevel(name)` | `int`: this province's level in one technology by script name (`province.TechLevel("TECH_CONSTRUCTION")` is what `TECH_CONSTRUCTION >= N` compares). `-1` for an unknown technology or an id outside the table, with one log line for the name |
| `Culture`, `Religion` | `CultureInstance` / `ReligionInstance`: the province's culture and religion (with ordinal and group); invalid for an id outside the table or when the getter answers no valid object |
| `SameCultureAs(other)` | `bool`: this province's culture against `other`'s. An empty handle or either side with no live culture is false |
| `SameReligionAs(other)` | `bool`: this province's religion against `other`'s public faith. An empty handle or either side with no live faith is false (a deliberate fail-closed difference from the raw pointer compare) |
| `SaveAsTarget(target)` | stores this province id in the call's event-target table |
| `Pointer` | Tier 3: the province id as a value |

This game build defines `TECH_CONSTRUCTION` and **not** `TECH_TEMPLE_CONSTRUCTION` (commented out in the shipped file), so a port of a building that tests it reads `-1` and logs the name. `TECH_CASTLE_CONSTRUCTION` and `TECH_CITY_CONSTRUCTION` are the same array at other indices; only the name differs.

## Walking a character's sets

Script's `any_vassal`, `any_child`, `any_courtier` and the `num_of_*` family cannot say "all of my titles". C# exposes the sets as struct enumerators over handles (`TitleSpan`, `CharacterSpan`, `ProvinceSpan`, `TraitSpan`):

```csharp
int counties = 0;
foreach (Title title in me.Titles)
    if (title.Rank == TitleRank.County && title.Province > 0)
        ++counties;

if (me.Vassals.Count > 100) return false;      // bail before walking a large realm
if (me.Courtiers.Any(courtier => courtier.HasTrait("charitable"))) { ... }
```

Each span offers `Count` (the live count), `GetEnumerator` (a struct enumerator: `foreach` allocates nothing) and `ToArray()` (an opt-in snapshot: one array allocation). `CharacterSpan` also offers `Any(predicate)`: the same walk `Count` makes, no snapshot, stopping at the first passing element - use it for the `any_*` trigger form. `TitleSpan`, `ProvinceSpan` and `TraitSpan` have no `Any`; write a `foreach` (LINQ boxes the struct enumerator).

| Member | Element | The set |
| --- | --- | --- |
| `Titles` | `Title` | the realm's title vector (the engine's `num_of_titles`) |
| `Vassals` | `Character` | the realm's vassal vector (`num_of_vassals`) |
| `Children` | `Character` | the character's own child vector (`any_child`) |
| `Courtiers` | `Character` | the court head's realm court vectors (`any_courtier`) |
| `Siblings` | `Character` | the father's and mother's child vectors, deduped, self excluded (`any_sibling`) |
| `DynastyMembers` | `Character` | the dynasty's member vector, self excluded (`any_dynasty_member`) |
| `RealmCharacters` | `Character` | the realm's court, then each realm lord's court (`any_realm_character`) |
| `CourtiersOrVassals` | `Character` | the court head's realm court vectors and vassal vector (`any_courtier_or_vassal`) |
| `Traits` | `int` (a trait id) | the character's trait vector (`num_of_traits`) |
| `Artifacts` | `OwnedArtifact` | the character's owned artifact world-id list (`num_of_artifacts`), laid out as the `ArtifactSet` ABI row: `Id` (the 32-bit world id), `Type` (the definition script name), `IsActive`, `IsEquipped`. A dead id is skipped; `Count` reads the list word |
| `DemesneProvinces` | `Province` | computed: held county titles mapped through `Title.Province` |

**The trigger's set minus its scope exclusion, and the container does not inherit that.** `any_courtier` and `any_courtier_or_vassal` skip the script's `prev`, and `any_realm_character` skips `root`, because script has no other way to say "not the scope I came from". A C# receiver is an argument, so the container keeps the honest set - `c.Courtiers` may hold `prev`, `me.RealmCharacters` holds `me`. Filter the walk (`Where(c => c != me)`) when a port needs the trigger's exact set. **Courtiers are the host's court, not the character's own**: a courtier set reads the character whose court this one is in and walks that character's realm court vectors; an independent ruler's head is itself. `num_of_courtiers` is a different question (ruler-only, with an age and sex filter). An empty set answers 0, not a fabricated default.

**Siblings and dynasty members filter by liveness.** The engine's `any_sibling` and `any_dynasty_member` only offer a member whose record is live and inside the world date window; `Siblings` and `DynastyMembers` apply the same filter and exclude self. A destroyed character has empty sets. **There is no `Friends` container**: the cached friend vector and `is_friend` disagree for a dead friend, so friends are only the pair test `IsFriend(other)`; `any_friend` is not ported. `RealmCharacters` picks the character's own realm when it holds a title, else the court head's. `DemesneProvinces` walks held county titles in the realm title vector's order, not province-id order.

### The mutation contract

**A body may mutate the set it is walking.** The enumerator holds an index and the character handle, never a pointer into the container: each `MoveNext` asks for the live element at that index and the host re-reads the live bounds. A `push_back` that reallocates is safe (an appended element is visited when it lands at or after the current index); a removal shifts the rest and shrinks the end, so the walk ends at the live end and removing by index while indexing skips the element that moved into the hole. The walk visits the live set, not a snapshot; `ToArray()` is the snapshot. The engine's own bodies compute the count once at entry; the Api re-reads the end too, which is the one deliberate difference (a body that shrinks a set mid-walk is handled).

### Cost

A plain `foreach` allocates nothing per walk and costs one host call per element; LINQ adds a boxed enumerator and is several times slower per element. A 1000-title walk inside a trigger evaluated for 1000 characters is about 25 ms, and the engine may evaluate it every day tick. Check `Count` first and bail early.

### Picking one

`random_courtier`, `random_sibling`, `random_realm_character` and `random_courtier_or_vassal` are one element of a set the containers already walk. Draw from the scope's own stream and walk to the slot, as the Hearthlight sample's `Pick.TryPick` does (`samples/Hearthlight/Vocabulary/Pick.cs`):

```csharp
if (Pick.TryPick(me.Courtiers, me, out Character guest))
    guest.SaveAsTarget(GuestTarget);
```

`TryPick` reads `Count` once, returns false on an empty set before any draw (so an empty set never reaches `Random(0, 0)`), draws `scope.Random(0, count)` and walks to that slot. The draw is a wrap of `me.Random`, the host's RNG, not the engine's context stream; a scheduled fire's window draws from the engine stream. The span is the live set, so it can draw `prev` or `me` where the trigger would have skipped that element; filter first when a port needs the trigger's exact draw. `At(set, draw)` is the public overload for a handed-in draw. The other picks name their own set: `random_vassal` is the `Vassals` container; `random_demesne_title` is a filter over `Titles`; `random_ward` is a filter over courtiers whose guardian is the scoped character; `random_child` has no effect arm in this build, so no container is named for it. `random = { chance = 50 { ... } }`, `random_list` and `if = { limit = ... }` are just C# control flow in the fired scope; the Hearthlight sample's `Vocabulary/WeightedList.cs` is one `random_list` shape (weighted arms in order, optional factor triggers, one draw from `scope.Random(0, total)`, at most one arm's effect).

### Scored target walks (`score_value`)

`score_value = { ... }` inside a scope-change effect clause (`any_courtier = { ... }`, `any_child = { ... }`) is not a trigger clause, and there is **no Api member for an engine-backed inline `score_value`** today. A named score value referenced inside it can be overridden through the [Scripted score values](#scripted-score-values) surface; the inline block itself is not a named entry. A ported walk written as a C# predicate takes the first candidate that passes where the engine scores every candidate and keeps the highest, so a port of an authored `score_value` block writes a C# score function beside the walk (`OrderByDescending` is stable in .NET, so `FirstOrDefault` returns the earliest on a tie, as the engine does), transliterating the base value and `modifier`/`mult_modifier`/`additive_modifier` entries and their triggers. Where a clause depends on a scripted trigger the port does not carry, record the divergence rather than approximating silently.

## The world as ids

Script cannot say "the whole character set". The engine's `any_character` walks its whole character vector, and a full pass is 4-12 ms at 15k characters, so a per-character trigger that scans the world is 15,000 passes in one frame. The world is exposed as **ids, materialised once per game day**:

```csharp
int geniuses = 0;
foreach (CharacterId id in Characters.Ids)
{
    Character c = id.ById();          // the engine's by-id registry, ~0.2 us
    if (c.IsValid && c.HasTrait("genius"))
        ++geniuses;
}

CharacterId[] mine = Characters.ToArray();   // the day's ids, kept across calls

foreach (ProvinceId id in Provinces.Ids)     // the map's provinces, keyed by id
    if (id.ById().IsValid) { ... }
```

This is bucket A of the engine's factory (the one the engine's own bodies read), not every character the factory ever built. Reading `Count` is not a scan, so `Count` plus one `foreach` is one scan; two loops are two. **The array holds ids, not handles**: a character's id is a u32 assigned once at creation, so a stored list stays valid and is re-resolved with `Characters.ById(id)`; a dead character keeps its id, so `ById` answers an empty handle. A `ProvinceId` is the map id. `ById` needs no body context: it resolves on the game thread wherever a character is needed, inside a hook body or in `request.OnGameThread` work (see [Running outside a body](#running-outside-a-body)).

**One array per day, and the day is the engine's.** A save or load bumps a load epoch, so a freed world reallocated at the same address still rematerialises; a birth inside the day appears on the next day. **A second scan by the same caller in a day is attributed, not blocked:** it writes one line and still serves the array (one line per source, mod and day). The caller is the mod whose `Configure` or body is running. One walk per day, then the array read costs about 0.05 ms for 15k ids. The third source is the title pool: its array holds the allocated pool ids in pool id order (id 0 is a real title; the empty-title singleton is never yielded), the same set `Title.Get(id)` accepts. The pool reuses freed slots, so a pool change costs one new walk the way a new day does.

**The world as handle collections.** `net.Characters`, `net.Provinces` and `net.Titles` are the same three sources as handle collections, built to pair with the co-save bag:

```csharp
foreach (Character c in net.Characters)      // call-scoped handles, engine vector order
    if (c.IsValid && c.Has("visited")) { ... }

Character first = net.Characters.ById(id);
int count = net.Titles.Count;                // the day's allocated title count, no scan
```

| Collection | Members |
| --- | --- |
| `net.Characters` (`WorldCharacters`) | `Count`, `ById(int)`, `ById(CharacterId)`, `GetEnumerator()`, `GetAll<T>(key)`, `GetAllWithEntities<T>(key)` |
| `net.Provinces` (`WorldProvinces`) | `Count`, `ById(int)`, `ById(ProvinceId)`, `GetEnumerator()`, `GetAll<T>(key)`, `GetAllWithEntities<T>(key)` |
| `net.Titles` (`WorldTitles`) | `Count`, `ById(int)` (`Title.Get(id)`), `GetEnumerator()`, `GetAll<T>(key)`, `GetAllWithEntities<T>(key)` |

The collections are stateless `readonly struct`s with their own struct enumerator: a plain `foreach` allocates nothing and is one scan, and `Count` reads the day's id count without scanning. Each element resolves its handle on the spot (`Characters.ById(id)`, the province id, `Title.Get(id)`), so no handle is materialised up front. `WorldCharacters` includes the ids of dead characters (the engine's vector keeps them); their handles are empty (`IsValid` false) and `GetAll` skips them. `WorldProvinces` walks the province table order and `WorldTitles` the pool id order: the allocated pool slots whose entry array points back at the slot and whose id word is not the free marker - the same predicate `Title.Get(id)` accepts, so enumeration and `ById` agree. These handles are call-scoped like every handle; do not keep them past the call.

`GetAll<T>(key)` and `GetAllWithEntities<T>(key)` on a collection return the materialised snapshots of [The co-save](#the-co-save) in ascending id order and take the store's key-index fast path: only the ids that hold a value for the key are resolved, and the world is never scanned. The extension methods over any other collection (`me.Vassals`, a `List<Character>`) walk that collection in its own order.

**Game-thread only.** Every member of `net.Characters`/`net.Provinces`/`net.Titles` (`Count`, `ById`, `GetEnumerator`, the enumerator's `MoveNext`, `GetAll`/`GetAllWithEntities`) reads engine state or a handle and is callable only on the game thread: inside a hook body, a save/load callback or `request.OnGameThread(...)`. Called off the game thread each fails closed before touching the world source or a handle, with one log line naming the call: `Count` answers 0, `ById` the empty handle, enumeration yields nothing and `GetAll` an empty snapshot. An enumerator obtained on the game thread and stepped off-thread logs once and stops with `Current` answering `default`.

## The co-save

Each mod can keep its own typed state beside a save file without touching the save itself. The store is an in-memory bag partitioned by the calling mod: global keys on `net`, and per-entity keys on `Character`, `Province` and `Title`. At a game save the bag is written to `<save file>.cosave` beside the save, and the next load of that same save (matching checksum) restores it. Keys are private to the mod: there is no way to name or read another mod's section.

| Call | Meaning |
| --- | --- |
| `net.Get<T>(key)` | `default(T)` when the key is missing or unreadable |
| `net.Set<T>(key, value)` | stores `value` under `key`, replacing any earlier value; nothing is serialized until a game save |
| `net.TryGet<T>(key, out T value)` | true only when the key exists and yields a value (a stored `0`, `false` or `null` is a value); false for missing or unreadable |
| `net.Has(key)` | true when the key exists, including `0`, `false`, `null` and an unreadable blob |
| `me.Get<T>(key)`, `me.Set<T>(key, value)`, `me.TryGet<T>(key, out T value)`, `me.Has(key)` | the same four calls as extension methods on a `Character`, `Province` or `Title`, scoped by the handle's persistent id (`Character.Id`, `Province.Id`, `Title.Id`) |
| `entities.GetAll<T>(key)` | a materialised snapshot of the values the entities in the collection have for `key`, in collection order; entities without the key are skipped |
| `entities.GetAllWithEntities<T>(key)` | the same snapshot paired with each entity that holds the value |
| `net.Characters.GetAll<T>(key)`, `net.Provinces.GetAll<T>(key)`, `net.Titles.GetAll<T>(key)` | the same snapshots over a whole world in ascending id order, resolved from the store's key index without scanning the world (see [The world as ids](#the-world-as-ids)) |

```csharp
// Counter and state that survive a save/load of this campaign.
net.Set("counter", net.Get<int>("counter") + 1);
me.Set("visits", me.Get<int>("visits") + 1);
me.Set("state", new SaveState { Name = me.Name, Count = 3 });

// Every vassal that has a value for the key, as a materialised snapshot.
int total = 0;
foreach (int visits in me.Vassals.GetAll<int>("visits"))
    total += visits;
foreach ((Character vassal, int visits) in me.Vassals.GetAllWithEntities<int>("visits"))
    net.Log("visits " + vassal.Id + " = " + visits);
```

**Ownership is ambient.** A call belongs to the mod resolved from the runtime's ambient identity: the mod whose `Configure` is running, the body's mod inside a trigger, effect, event, decision, action or override, or the route's `ModId` inside `request.OnGameThread(...)`. A call outside all of those (a timer or a mod's own thread) has no calling mod and is refused with one log line: `Get` answers `default(T)` and `Set` writes nothing. A repeated refusal is deduped per process.

**Keys.** An opaque non-empty string, matched exactly and case-sensitively, at most 512 UTF-8 bytes. A null, empty or over-long key is refused with one line and writes nothing.

**Types.** Values are held live in memory and serialized with `System.Text.Json` using one shared option set: public properties with a public getter and setter, public fields, `[JsonIgnore]`, records and structs round-trip, and arrays, `List<T>`, `Dictionary<string, T>` and nested objects work as usual. `null` is a valid stored value. The declared `T` is both the stored type and the deserialization type: polymorphism is off unless the mod's own types opt in with `[JsonDerivedType]`, and a file's `type` field is diagnostic only and is never resolved with reflection. A delegate, stream, cycle or other unserializable value fails at save time, not at `Set`: that one value is omitted from the file with one log line naming mod, key and type, the rest of the file is written, and the in-memory entry is untouched. After a load an entry is a lazy JSON blob: the first `Get<T>` deserializes it and caches the value; a blob that no longer deserializes as `T` logs one line, answers `default(T)` from then on, and is written back unchanged at the next save. A live value read as a different `T` gets one conversion attempt through the serializer; failure logs one line and returns `default(T)` with the entry unchanged.

**Entity ids.** An entity handle contributes its persistent engine id (`Character.Id`, `Province.Id`, `Title.Id`); no handle or game pointer is stored. A character's data stays in the store and in the file after the character dies (no liveness check at load); `GetAll` skips an id that no longer resolves to a live entity. An empty or invalid handle is refused with one log line naming kind and key, `Get` answers `default(T)` and `Set` writes nothing: Character and Province id `<= 0`, Title id `< 0`, or a handle whose `IsValid` is false.

**Snapshots.** `GetAll<T>` and `GetAllWithEntities<T>` return a materialised `IEnumerable<T>` / `IEnumerable<(Entity, T)>` built completely during the call, not a lazy iterator. The snapshot holds plain values (and call-scoped handles for the pair form) and never touches the store again when enumerated later, so a snapshot can be returned from `request.OnGameThread(...)` and serialised on the HTTP thread through `HttpResult.Ok(values)`.

**Threading.** The store has one lock. Global `Get`/`Set`/`TryGet`/`Has` are safe from any thread that has an ambient mod. Entity `Get`/`Set`/`TryGet`/`Has`, the collective `GetAll`/`GetAllWithEntities` calls and the world collections `net.Characters`/`net.Provinces`/`net.Titles` are **game-thread only**: a handle is call-scoped, its id and validity are engine reads and a world collection reads the day's id array. Called off the game thread they fail closed before touching a handle or the world source, with one log line naming the call (and key): `Get` and `ById` answer `default`, `Set` writes nothing, `TryGet`/`Has` answer false, `Count` answers 0 and `GetAll`/`GetAllWithEntities` and enumeration return an empty result. An HTTP route handler runs on a server thread with no ambient mod and is not the game thread; **all HTTP route data access goes through `request.OnGameThread(...)`**, which carries the route's `ModId` and runs on the game thread (see [HTTP routes](#http-routes)). A bare handler's co-save or world call is refused with one log line and reads or writes nothing.

**The `.cosave` file.** At game save the bag is written to the absolute save path with `.cosave` appended: `save games/<name>.ck2.cosave`, `save games/autosave.ck2.cosave`, `save games/Autosaves/Autosave<N>.ck2.cosave`, `save games/alternate_start/<name>.ck2.cosave`. The file is one UTF-8 JSON document (no BOM) with `format` 1, an `identity` block, and `mods.<mod id>` sections holding `global` keys and `entities.<kind>.<id>.<key>` value records of `{ "type", "value" }`. Unknown mod sections loaded from a file stay in the store and are written back unchanged, so a temporarily disabled mod does not lose its data. The sections `ck2net.custom_modifier` (the custom-modifier blocks, see [Custom modifiers](#custom-modifiers)) and `ck2net.dynamic_modifier` (the dynamic-modifier presence, see [Dynamic modifiers](#dynamic-modifiers)) are CK2NET's own; both section names are reserved and a mod id that claims one is refused. The save file itself is only ever opened read-only; CK2SE never modifies it.

**At save and load.** The host listens to the game's save and load events on the game thread and runs the co-save work synchronously inside the game's own call. A save that returns success (`Written` with result 0) and an autosave (`AutoWritten`) write `<save>.cosave` after the game has closed the save file; any other save result does nothing. `LoadBegin` clears the store and computes the save's identity from the save file on disk; `LoadEnd` attaches the co-save beside that save or leaves the store empty (see the table below). A `LoadEnd` with no save path (a cloud or multiplayer load) clears the store with no warning, and returning to the menu ends the session and clears the store. The absolute save path is the game's active user directory (including an enabled mod's `user_dir` folder) joined with the relative `save games/...` path the game used, with backslashes, so with a modded active directory the co-save lands there and not under the base user directory. The co-save is always that absolute save path plus `.cosave`. A path outside `save games/`, an unresolved active user directory (one line per process), or a joined path of 1024 bytes or more (excluding the terminating NUL) logs one line and writes no co-save. The observer copies what it needs immediately, catches every failure with one log line, and never throws into the game's save or load call; without the managed host attached the native side only keeps its save guard, so saves and loads behave as they do without CK2SE. A save or load is synchronous on the game thread, so a save guard still set at a pump tick (a serialiser without a completion event) is cleared there with one log line instead of wedging the drain.

**Identity and comparison.** A co-save belongs to a save by the save's own `checksum="<32 hex>"` tag read from the file on disk (for a compressed ZIP save, the payload entry's tail; when that tag cannot be read the ZIP central directory's CRC32 and uncompressed size are the fallback). `saveName` and `saveSize` are recorded too. On load the pair `(scheme, checksum)` decides:

| Stored co-save | Current save | Result |
| --- | --- | --- |
| present and valid, same scheme and checksum, same save name | same file | every mod section is attached |
| present and valid, same scheme and checksum, different save name | renamed or copied save | attached, with one warning line naming both names |
| present and valid, checksum or scheme differs | any | refused with one line (`co-save refused: checksum <stored> != <current>`); the store stays empty and the file is untouched |
| missing | any | store empty, one warning line naming the save |
| unreadable, invalid JSON or wrong shape | any | store empty, one line; a partial file is never attached |
| `format` newer than this build | any | refused whole, one line, store empty |
| save unreadable or no identity | - | refused, one line, store empty |

**Lifecycle, ironman and cloud saves.** The store is cleared when a load begins, when a `LoadEnd` arrives with no path (cloud or multiplayer), and when the game session leaves the loaded game (return to menu); a new campaign starts from the emptied store. An ironman save writes no `.cosave` (one log line) and an ironman load clears the store without reading one (one log line). A load with no path clears the store with no warning.

**Writes and autosave rotation.** A write goes to `<cosave>.tmp` in the same folder, is flushed to disk, and replaces the co-save atomically; a successful write logs one line (`co-save: wrote '<absolute cosave path>' (<byte count> bytes)`), and a failed write logs one line and leaves the previous co-save intact. On load a leftover `.tmp` is deleted before the real file is read. When the game's fixed autosave writes `save games/autosave.ck2`, the co-save chain mirrors the game's own rotation before the new co-save is written: `olderautosave.ck2.cosave` is deleted if present, `oldautosave.ck2.cosave` moves to `olderautosave.ck2.cosave`, `autosave.ck2.cosave` moves to `oldautosave.ck2.cosave`, then the new `autosave.ck2.cosave` is written. Each rename and the drop log one line (`co-save: rotated '<old leaf>' -> '<new leaf>'`, `co-save: dropped '<older leaf>'`); a failed rotation logs one line and the new co-save is still written. The write, rotation and drop lines are logged at info level; the refusal, skip and failure lines are warnings. Numbered `Autosaves/Autosave<N>.ck2` saves have no rotation.

## The registry

`Trigger`, `Effect`, `OnAction`, `AddActionEvent`, `Decision`, `Namespace`, `Building`, `MinorTitle`, `JobTitle`, `JobAction`, `Trait`, `LawGroup`, `Law`, `OpinionModifier`, `EventModifier`, `CustomModifier`, `DynamicModifier`, `Nickname`, `Sprite`, `Artifact`, `Bloodline`, `GameRule`, `DefinedText`, the four override methods, `Log`, `ModPath`, `HttpApi`, `Characters`, `Provinces` and `Titles` live on the `ICk2Net` object `Configure` receives:

**Deferred or immediate.** The engine-facing members are two-phase: the call is validated and recorded during `Configure`, and applied after `Configure` returns, in `Configure` call order (one FIFO queue per mod; mods apply in load order, so an earlier mod's applied state is visible to the next mod's `Configure`). The argument, name, duplicate and body checks - including the "declares both Effect and EffectBody" line and the `EffectBody` compile that invokes the mod's lambda - run during `Configure`, so a throw still rejects the mod; apply only marshals and calls the host, and a per-operation failure at apply is logged without rejecting a `Configure` that returned normally. Native registration and refusal lines for these kinds therefore appear after `Configure` returns, still in the same tick. Content declarations (`Building`, `MinorTitle`, `JobTitle`, ..., `DefinedText`, `DefinitionClause`) keep their existing native pending queues and apply at the content window after every mod has configured. `Log`, `ModPath`, `HttpApi`, `Ui` and `Keybinds` are host-side surfaces with no engine state or callback and stay immediate; they are not rolled back for a rejected mod.

| Call | What script writes or does |
| --- | --- |
| `net.Trigger("ready", (Character me) => ...)` | `example_ready = yes` |
| `net.Trigger("piety_at_least", (Character me, int n) => ...)` | `example_piety_at_least = 10` |
| `net.Trigger("neglected_by", (Character me, Character other) => ...)` | `example_neglected_by = liege` |
| `net.Effect("pray", (Character me) => { ... })` | `example_pray = yes` |
| `net.Effect("drift", (Character me, int n) => { ... })` | `example_drift = 2` |
| `net.OnAction(OnActionKind.OnBirth, (ActionContext ctx) => { ... })` | nothing: the engine fires the action |
| `net.AddActionEvent(OnActionKind.OnYearlyPulse, "example.2")` | `events = { example.2 }` under `on_yearly_pulse` |

`Trigger` and `Effect` come in five overloads each, by the right-hand value: no value, `int`, `bool`, `string` and a scope (`Character`). They answer the script key `<mod id>_<name>`.

**The first parameter is the scope handle, and its type is the contract.** `(Character me)` means character scope only; used where the scope is a title, a province or nothing, the host logs one line and the trigger is false or the effect skipped. The parameter name is yours; only the type is read.

**The optional second parameter is the script's right-hand value**: `int` the number, `bool` the yes/no as written, `string` the literal text, or a scope type - `(Character me, Character other)` - the object the word on the right names, resolved as a scope link from the calling scope. A word that is not a navigation key, a link that does not resolve, and a link that produces another kind are each one log line and a false trigger / skipped effect - never a guessed handle.

The key must be written `key = <value>` in one statement: a block body, a missing `=`, or a value of another kind is one error line and the trigger answers false. A quoted string, a number, a title literal, `event_target:name`, `c_<id>` and the context tokens `this`/`prevprevprev`/`prevprevprevprev` carry no navigation id this build resolves as a scope value. A two-parameter lambda that ignores the value (`(me, v) => true`) does not compile: the value type is ambiguous, so write it.

**What the right-hand side does with no second parameter.** The value is not delivered. Write `= yes`; on a trigger `= no` is the inversion, the way `is_landed = no` works: the body is answered as if the key had written `= yes` and the answer is negated, so `NOT = { key = no }` equals `key = yes`. An effect has no answer to invert. Once a `bool` parameter is present there is no inversion: `= no` arrives as `false`. Triggers return `bool`, effects return `void`.

**A key may be registered at any time, and a word already parsed still finds it.** A word the engine did not recognise at parse time is resolved **when the clause evaluates**: the engine builds a raw-text owner for it, and CK2NET looks the first word up in the registry by name. An unregistered word still falls through to the engine's own diagnostic. The right-hand side is read back from the captured text: `= <number>`, `= yes|no`, the rest of the statement for a string (inner spaces survive, outer ones are trimmed), and a word for a scope value. Only `=` is a CK2NET key: any other operator (`>=`, `<`, `==`) is refused with one line naming it, and a block right-hand side is not a scalar value. Registrations made during `Configure` are recorded and applied immediately after `Configure` returns (while the host's native mod id is still set, inside the same mod load); the mod id is cleared after that apply, so a kept `ICk2Net` still cannot add a key afterwards (the registration is refused). `net.Log(line)` writes one info line to the dated core log exactly as given; the Api adds no prefix. `net.HttpApi` is the route surface; see [ck2net-http.md](ck2net-http.md) and [HTTP routes](#http-routes). `net.ModPath` is the mod root folder, the absolute directory that holds `descriptor.mod` (or the assembly's directory when the mod was loaded from a bare assembly path); it is the configuring mod's root, resolved before `Configure`. Read it there and capture the string (`string root = net.ModPath;`, then `File.ReadAllText(Path.Combine(root, "docs", "guide.md"))`) if an event body or HTTP handler reads files later, because the shared `ICk2Net` answers the last configured mod's root after `Configure`.

## Defining content

A registration answers the identifier the engine files the definition under, and that is what a reference elsewhere uses. A trigger is a function script calls. A decision and an event are objects the engine lists and opens, so they are defined rather than hooked: `net.Decision` and `net.Namespace(...).Event` build and register the object, which the engine reads like one parsed from `.txt`. Each call goes in `Configure`. Content definitions are a third shape: `net.Building`, `net.MinorTitle`, `net.JobTitle`, `net.JobAction`, `net.Trait`, `net.LawGroup`, `net.Law`, `net.OpinionModifier`, `net.EventModifier`, `net.CustomModifier`, `net.Nickname`, `net.GameRule` and `net.DefinedText` record one definition and its fields; the host applies them after `Configure` at the content append window, in deterministic mod order.

### Holding a content reference

Content declarations are deferred to the content append window after `Configure`, so the engine id of a definition (a trait's ordinal and the other id fields) does not exist while `Configure` runs. A `ContentRef` is the handle to hold instead: it is created from a kind and a name and needs no host call, so a static field can hold it before anything is declared or configured. One sealed type per content kind exists (`TraitRef`, `BuildingRef`, `CultureRef`, `ObjectiveRef`, `DefinedTextRef`, ...), each a `ContentRef` with its kind fixed; `new ContentRef(kind, name)` is the untyped form.

```csharp
public static class Traits
{
    public static readonly TraitRef Brave = new("brave");
    public static readonly TraitRef Hearthkeeper = new("hearthlight_probe_trait");
}

net.Trait(Traits.Hearthkeeper, t =>      // the reference is accepted where a name is: it converts to its name
{
    t.Order = 100;
    t.Opposites.Add(Traits.Brave);       // or t.Opposites = new[] { "brave" } as before
});

net.Objective("plot_hearthkeeper", o =>
{
    o.Order = 200;
    o.PotentialTraits.Add(Traits.Hearthkeeper); // resolved by name at apply time
});

net.Trigger("hearthkeeper_brave", me => me.HasTrait(Traits.Brave));
```

A reference converts implicitly to its name, so every member that takes a definition name accepts it: a declaration call, a builder setter, a name list such as `Trait.Opposites` or `Objective.PotentialTraits`/`GoodTraits`/`BadTraits`, and `Character.HasTrait` (which also has a `ContentRef` overload that scans the trait vector by the resolved id). The name is known immediately, so a reference works inside a builder lambda during `Configure` (for example `net.Namespace(...).Event(ordinal, body)`), with no null and no dependence on declaration order. The builder lambda still runs during `Configure`; the `Event` (and `Decision`) registration is queued and filed at apply. String declarations and name-taking members are unchanged; `new Trait(name)` and the other content definitions stay declaration objects and are not references.

**Prefill and `Trait.Get` are live-only.** `ReadContentFields` (the prefill behind `net.Thing(name, builder)`) and `Trait.Get` (and the other handle-shaped name resolvers) read only the live engine registry; they never read pending content declarations, native or managed. A definition declared in the same `Configure` is not applied until the content window, so `Trait.Get("name")` and a prefill for it are unresolved while `Configure` runs; use `TraitRef`/`ContentRef` for the same-window reference (its `Id` still answers `-1` until the window). `ContentLookup` and `ContentRef.Id`/`IsValid` are unchanged.

**`Id`, `IsValid` and the content window.** `ContentRef.Id` and `ContentRef.IsValid` ask the host by `(kind, name)` on every read and cache nothing. Before the content append window has run the reference answers `Id == -1` and `IsValid == false`. When the window applies a declaration successfully, the applier records the engine id on the manifest row and the reference answers that id with `IsValid == true`: a trait's ordinal, a building's ordinal, or another kind's id field (`Id` is `-1` with `IsValid == true` for a kind the engine does not number). `GET /game/content` shows the same id on the item. For a descriptor-backed kind, a reference to a shipped definition the registry already holds with no declaration answers its id after the window too; `defined_text` has no content descriptor, so only a declared and applied provider resolves (a shipped provider reference stays unresolved). The ABI entry is `ContentLookup` (ABI 209).

**A refused declaration.** A declaration the host refuses (a bad field, a create-only write on an existing definition, a duplicate order, ...) leaves its manifest row at stage `recorded` with no id; the reference stays unresolved (`IsValid == false`, `Id == -1`) and writes one warning line on the first unresolved read after the window, then nothing more. Reading a reference never throws, including when the host has no content ledger.

**Same-window references.** A reference used as a field value carries only the name to the apply pass. A field that names another definition declared in the same `Configure` resolves whatever order the kinds apply in: when the target kind has not appended yet, the field write is deferred until every kind in the window has appended, then resolved. The kind apply order and the assigned ordinals or save identities do not change. A name that is neither declared in the window nor shipped still refuses the declaration with one line, as before.

### Overriding an existing definition

`net.Thing(name, builder)` is both "define a new definition" and "modify the existing one": when `name` already resolves in the engine's registry (a shipped `.txt` definition or another `.txt` mod's), the builder does **not** start from defaults. The host reads the existing object's readable fields into the definition bag first, runs the builder on that bag, and writes back only the fields the builder set. A name the registry does not answer starts from defaults and is constructed and inserted as before. Nothing else changes: a declaration naming an existing definition skips construct/insert and writes onto the object the registry already answers.

```csharp
net.Building("ca_wall_1", b =>          // shipped building: prefilled from the parsed object
{
    b.GoldCost += 50;                   // reads the current 100.0 and sends back 150.0
});

net.Trait("brave", t =>
{
    t.Order = 101;
    t.AiHonor += 5;                     // current value + 5; every untouched field stays
});
```

**What is prefilled.** A descriptor field is readable when it is a plain scalar, enum, bool, float or `std::string`/loc-key or string-list stored at the declared offset: its current value is put in the bag before the builder runs. That includes create-only and loader/derived fields: the builder can read them (`t.Personality`, `l.Section`, `t.Random`), but setting one sends it and the applier refuses it on an existing object with one line naming the field (create-only or the loader owns it). **Untouched prefilled fields are not sent**: a field whose bag entry still comes only from the prefill is dropped before the declaration reaches the host, so reading a create-only field does not refuse the declaration by itself. A string-list a builder changes is written as the whole list: on an existing object the writer updates the kept elements in place, appends the rest and destroys the dropped tail, so the list is replaced, not appended to (the `game_rule` `Groups` list uses this; a building's `Prerequisites` and `NotIfXExists` are refused on an existing building, below).

**What is not readable.** Clauses (`Allow`, `GainEffect`, `Potential`, ...), weighted blocks (`ScoreBlock`, `DecisionScore`, `AiWillDo`, `DefaultSelection`, ...), option lists (`GameRule.Options`), job-title `Actions` lists, the selected `Law.Group` parent name, constant mode words (`Law.OnlyRulers` and its siblings) and the embedded `Modifiers` block cannot be read back into managed members. On an existing definition the builder sees their C# defaults (`null`, empty, 0); setting a clause delegate or weighted block still replaces or attaches it in place as before, and a modifier-block key still writes just the named slots onto the existing block, leaving the slots it does not name alone.

**Per-kind exceptions stay few and named.** A `law`'s `Section` is readable from `+0x910` but cannot change on an existing law, and its `Group` parent link is write-only and refused on an existing law. A `building`'s `Prerequisites` and `NotIfXExists` lists are readable (prefilled) but refused on an existing building with one line, because the finaliser's resolved pointer vector at `+0x6a8` would go stale. A `job_title`'s action list and cached-pointer flags, a `job_action`'s `Events` list and `LiegeModifier` name, a `trait`'s category/random/inherit-chance/derived fields and `Opposites`, a `culture`'s `Group`/`Parent`/`MaleNames`/`FemaleNames` (create-only; its remaining fields and embedded block are safe), a `culture_group`'s five graphical fields (write-only, safe on an existing group), a `religion`'s `Group`/`Parent`/`OriginalParent`/`Reformed`/`OriginalReformed`/`Intermarry` (create-only; its scalar/string/list fields and five named blocks write into the DB-visible clone), and an existing `game_rule`'s option list are create-only or not readable. A `succession_voting`'s weighted blocks and `candidate_trigger` are write-only; its `max_amount` row is readable (and prefilled into the bag), only inert on the builder because `SuccessionVoting` has no `MaxAmount` bag member to read it. `event_modifier`'s `Icon` is readable; its stat slots are the write-only `Modifiers` block of a definition (a standalone `new ModifierBlock()` value block reads its slots back). A new declaration (no existing object) still constructs and inserts and starts from defaults.

The ABI entry `ReadContentFields` (ABI 203) serves this read; the field table in `ck2net/gen/fields.csv` is its single source, and the definition is read at `Configure` so a later CK2NET declaration's override is not yet visible to another mod's builder.

### Decision

The decision stores no title and no description; both are localisation keys derived from the name: the title is `<name>_named` (falling back to `<name>`) and the description is `<name>_desc`.

```csharp
net.Decision("example_hearth", d =>
{
    d.Potential = me => me.IsLanded;
    d.Allow     = me => me.Wealth >= 100;
    d.Effect    = me =>
    {
        me.Wealth -= 100;
        me.FireEvent("example.1");  // the event registered under namespace example, ordinal 1
    };
});
```

`Potential` decides whether the row lists, `Allow` whether its button is live, `Effect` runs on the click; both conditions are optional and true when omitted.

`d.DiplomacyIcon = "GFX_decision_execute"` sets the gfx the row draws with; unset keeps the engine default. `Filter`, `AiTargetFilter` and `ButtonName` are sent after registration; a null or empty field skips, an unknown scope name logs one line and leaves its slot at the default. `IsHighPrio` (`is_high_prio`) writes the flag read by the `important_button` tooltip and flipped by the `important_decision` toggle.

`EffectTooltip` sets the effect's tooltip line: `EffectTooltip.Custom("study_usage")` makes the row's tooltip that localised line, and `EffectTooltip.Hidden` describes nothing. A managed effect body has no tooltip of its own, so this property supplies the line, independent of the effect; the same property exists on `EventOption`. `AllowTooltip` sets the line the `info_icon` conditions hover shows for the `Allow` condition: `d.AllowTooltip = "key"` wraps the registered allow clause in the engine's trigger `custom_tooltip`, the same class a script `custom_tooltip` inside `allow` builds, rendering the localised key with the engine's pass/fail bullet and indentation (an undefined key shows the key text). The wrapped condition keeps its answer. It needs an `Allow` condition (a decision with none logs a warning and refuses the wrap), and an empty string is refused. `Potential` is not part of the conditions hover, so it has no tooltip property. Event and option conditions have no tooltip line in this build (the engine's builder never describes those trigger blocks, and a C# trigger clause describes no line of its own), so the API adds no condition-tooltip property to `Event` or `EventOption`, and `?tooltips=1` shows no event condition text; a named trigger (`net.Trigger`) also shows no line.

When a tooltip wraps one statement of the effect rather than the whole effect, use `d.EffectBody` (or `o.EffectBody`) instead of `Effect`: it builds the effect from ordered statements. `body.Do(me => ...)` appends a plain statement; `body.Custom("key", inner => ...)` wraps its inner statements in a custom tooltip line; `body.Hidden(inner => ...)` wraps them in a hidden tooltip. A wrapper holds one child or several (all execute in order), and an empty body or wrapper is legal:

```csharp
d.EffectBody = effect =>
{
    effect.Do(me => me.SetFlag("do_not_disturb"));
    effect.Custom("example_tooltip_usage", tooltip =>
        tooltip.Hidden(hidden => hidden.Do(me => me.FireEvent("example.1"))));
};
```

`Effect` and `EffectBody` are alternatives for one effect: setting both logs one line and uses `EffectBody`, and a composed body cannot wrap an effect block that already holds clauses.

**An automatic effect tooltip cannot be reproduced from managed code.** In script, `tooltip = { X }` is parse-time sugar: the parser reads the block and the engine builds a localised line from the effect tokens. By the time a managed `me => ...` body runs, the parse is gone and the effect has already happened, so nothing can ask the engine to describe a native effect. Port it as `EffectTooltip.Custom(key)` or `EffectTooltip.Hidden` (or `.Custom`/`.Hidden` inside `EffectBody`), never as code inside the tooltip block; a `custom_tooltip = { text = ... hidden_tooltip = { ... } }` shape keeps its two wrappers through `EffectBody`. For a bulk port, every automatic tooltip becomes a key the port writes, or a recorded "no tooltip" divergence.

### Event

```csharp
EventNamespace example = net.Namespace("example");
string exampleTaxEvent = example.Event(1, e =>
{
    e.Title = "example_tax_event_title";
    e.Desc  = "example_tax_event_desc";
    e.Trigger = me => me.Wealth >= 100;  // the pre-trigger gate
    e.Option(o =>
    {
        o.Text    = "example_tax_ok";
        o.Trigger = me => me.IsLanded;  // the option gate
        o.Effect  = me => me.SetFlag("example_tax_paid");
    });
});
```

`example.Event(1, ...)` returns `"example.1"`, the script id the event is filed at. `Title`, `Desc` and `Text` are localisation keys, never the text itself. `Title` is optional; this host requires `Desc` exactly when the window opens. One description per event; the list form a `.txt` event may use to pick text per condition is not wired. Options are stored in declaration order and a pick runs only that option's effect; each option needs a text key and an event holds at most 16 options. The default kind is `character_event`. An event with **no option** is legal only when its window never opens (an invisible, hide-window event); this host refuses a visible event with no option as its own policy, because the window would open with nothing to click.

### Slots

Each clause slot takes a C# lambda with one parameter, the scope - no right-hand value.

| Slot | Type | If omitted |
| --- | --- | --- |
| `d.Potential` | `Character -> bool` | true, the row lists |
| `d.Allow` | `Character -> bool` | true, the button is live |
| `d.AllowTooltip` | localisation key (`string?`) for the `Allow` condition line | the condition describes no line |
| `d.Effect` | `Character -> void` | nothing |
| `d.EffectBody`, `o.EffectBody` | `EffectBody` statements: `Do`, `Custom`, `Hidden` | not used; `Effect` is the body |
| `e.Trigger` | `Character -> bool` | true, the event may fire |
| `e.Immediate` | `Character -> void` | nothing |
| `e.HideWindow` | `bool` | false, the window opens |
| `o.Trigger` | `Character -> bool` | true, the option may be picked |
| `o.Effect` | `Character -> void` | nothing |
| `d.EffectTooltip`, `o.EffectTooltip` | `EffectTooltip.Custom(key)` / `.Hidden` | unwrapped (describes nothing) |

`e.Trigger` is the pre-trigger gate the engine evaluates before the event fires; `o.Trigger` is evaluated on the option, and a false answer leaves that option out of the choice. A definition whose slots are all lambdas contains no script text at all, and a body may still call Tier 2 inside it.

### Firing

`me.FireEvent("example.1")` (the id `example.Event(1, ...)` returned) fires the event now, in the character the call names. The name resolves the way a script reference does: the engine's own id table first (a bare number, or `<namespace>.<ordinal>` against the block the parse or `net.Namespace` filed), then this build's records for a name no parse had. A vanilla event, another mod's `.txt` event and this mod's own fire the same way. A name in neither is one log line and no fire, naming both places it looked. An event that declares `MeanTimeToHappen` is also offered by the engine's daily MTTH roll.

The receiver is the body's scope, and it need not be the caller's: `courtier.FireEvent("example.1")` runs the event in the courtier while the calling body's own scope is unchanged - how a mod fires an event on a child from an effect on the parent.

**The fired event's chain is the one a script fire builds.** At the top of the fired event, THIS and ROOT are the receiving character, PREV is the fired event itself (a managed body's `me.Prev` reads it as empty; script's outermost `prev` resolves it as THIS), and FROM is **the firing body's base scope**, because that is who sent it. A name saved before the fire is still readable in the fired body. Firing on a character is the managed scope change:

```csharp
courtier.FireEvent("example.1");   // THIS, ROOT and PREV are that character; FROM is this body's base scope

Character sender = me.Target<Character>(ChosenChild);
courtier.FireEvent("example.1", chain => { chain.FROM = sender; });   // FROM = that child
```

**`FireEvent(name, chain => { chain.FROM = sender; })` names the FROM slot.** The callback exists for a port whose script block stood inside `FROM = { ... }` and now runs in a body on another scope. Only FROM is settable; the callback runs before the fire and anything it leaves unset keeps the defaults above. A sender that is not a live character is one log line and no fire. A dead handle is refused with one line, and the fire depth is capped (an option effect firing its own event past the cap is refused with one line).

`me.FireEvent("example.1", days: 3)` and `..., days: 1, random: 2)` are the delayed form, the port's `character_event = { id = X days = N random = M }`: the fire lands `days` to `days + random - 1` days from now, drawing from the same context stream as a script fire. A delayed fire is the one case where a host event id reaches a save, as the id text the engine has always written (`delayed_event = { event="<namespace>.<n>" ... }`). A negative `days` or `random` is refused with one line and returns false; `days: 0` fires now. The delayed form keeps the default chain (there is no callback).

The caller names the event, never its kind: the host reads the kind stored on the event and picks the window. `character_event`, `narrative_event`, `letter_event`, `long_character_event` and `society_quest_event` share one effect class (a character scope), so the call is identical; a `.txt` narrative or letter event keeps its own window, while a C# event is kind 0 unless `Event.Kind` is set. A `province_event` is the one kind with a different class (it asserts a province); that arm is not shipped, so it is refused by name. **The kind is the block name.** `e.Kind = EventKind.Narrative` writes the kind and picks the window: `Character` (0, the default, `character_event` -> `EventWindowCharacter`), `LongCharacter` (1, `long_character_event` -> `EventWindowLongCharacter`), `Narrative` (2, `narrative_event` -> `EventWindowNarrative`), `Letter` (3, `letter_event` -> `EventWindowLetter`), `Province` (4, `province_event` -> `EventWindowProvince`, refused to fire), `DiploResponse` (5, `diploresponse_event` -> `EventWindowLetter`), `Unit` (6, `unit_event` -> `EventWindowCharacter`), `SocietyQuest` (7, `society_quest_event` -> `EventWindowSocietyQuest`).

**Picture and border are written where the parser writes them.** `e.Picture = "GFX_evt_lovers"` appends one picture entry (with no trigger, so it always matches); `e.Border = "GFX_event_normal_frame_diplomacy"` assigns the border string. Both are name-keyed and applied after registration; only one picture entry is appended (the first value wins). The parser's own "Non-existent image" check is not repeated, so a name that resolves to nothing is written and not reported.

### An event's name

An event that keeps an id in a script namespace is named by that id: `example.1000`. The dot is the engine's own separator: its formatter splits the stored text there, a save writes `delayed_event = { event="emf_siege.100" ... }`, and the localisation keys a mod ships are spelled from it (`EVTDESC_example.1001`).

```csharp
EventNamespace example = net.Namespace("example");
string event1000 = example.Event(1000, e => { ... });   // filed and named example.1000
```

The handle derives the name; no member takes a name beside the ordinal. The ordinal is the block's own number, `0..99999`. A call on a namespace with no id range in this load is one refusal line. There is no bare-name registration form: `EventNamespace.Event(ordinal, ...)` is the only way to register an event, and every event name is `<namespace>.<ordinal>`. `EventNamespace` exposes `Name`, `Base` and `IsValid`: while the namespace claim is pending during `Configure`, `Base` is `-1` and `IsValid` is `true` for an accepted claim; after apply `Base` is the range base and `IsValid` is `true` (or `IsValid` becomes `false` if the range failed at apply; a refused or outside-`Configure` handle is invalid with `Base -1`). **An event's localisation keys are the author's.** The host derives no key from the name: `Title` and `Desc` are exactly the keys the engine's window reads, and a `.txt` may write a bare string (`desc = EVTDESC_puer.1001`) or a block. The `EVTDESC_`/`EVTNAME_` prefixes are the `.csv` convention, not something the engine builds, so a port writes the key its mod already ships.

### Event targets

`save_event_target_as = chosen_child` stores the current scope under a name, and `event_target:chosen_child` reads it back. The port declares the name once and passes the same value both ways:

```csharp
static readonly EventTarget ChosenChild = EventTarget.Declare("chosen_child");

me.SaveAsTarget(ChosenChild);                        // event A's immediate
Character child = me.Target<Character>(ChosenChild); // event B, fired from A
if (child.IsValid) { ... }

courtier.SaveAsTarget(ChosenChild);             // the picked courtier, not me: the handle is the subject
```

`EventTarget` is the name, not a handle: it may live in a field for the life of the process. The generic read names the handle once, at the call site, and answers a value of that kind, valid only for the duration of the call. A body that does not know what the mod saved uses the erased form and branches on the kind:

```csharp
Scope target = me.Target(ChosenChild);          // same one read, the kind the entry holds
if (target.Kind == ScopeKind.Province && target.IsValid) { ... }
```

A saved kind other than `T`'s is `default(T)` - the empty handle, exactly a script kind mismatch, never an error. The slot lives on the evaluation context, so a save is readable in the next body of the same chain: an event's `immediate` and its options share a context, a fire from a body builds the fired event's chain from that context, a delayed fire clones the context and the clone copies the table, and a body runs in the context it was invoked with - so `random_courtier = { save_event_target_as = chosen_child }` saves the courtier, and so does `courtier.SaveAsTarget(ChosenChild)`. Outside that chain the name is unset, as in script.

**A save names its character, title or province; a read names the target and nothing else.** Each handle saves itself (`courtier`, `title`, `province`) through the engine's arm, which picks the payload slot from the subject. A character save accepts any live character, a title save any live title, a province save any id the world's province table holds; a handle that is not live is one line and nothing is saved. A read is not tied to the receiver either: `from.Target<Character>(ChosenChild)` answers what `me.Target<Character>(ChosenChild)` answers. A title read materializes the title object (a `Title.Get` handle wraps the pool record, so their `Pointer`s differ in a game). A slot the entry names but this surface has no handle for - kind 5, `ScopeKind.Object` - is empty on the generic read and reported by the erased read (`IsValid` false). **Unset and dead are one answer: not resolved.** Every read answers the empty handle for a name nobody saved, a dead character and an entry that holds nothing; a name nobody ever saved logs the engine's `Undefined event target: <name>` line (the read never interns a name), and an engine fault is one "an engine call faulted" line.

### Keeping the original event ids

A mod that replaces a `.txt` source keeps that source's ids, so `puer.1000` still means what it meant. `net.Namespace("puer")` records a claim during `Configure` and takes or finds the engine's range for that name at apply, immediately after `Configure` returns (still after the script parse and before the next mod's `Configure`); each event is filed at the ordinal the original wrote. The range is the parse's own when the load declared `namespace = puer`, and one from the same counter when it did not. One mod owns a range: a second mod asking for the name at `Configure` gets an invalid handle and one line naming the owning mod's marker id (`[Ck2NetMod]` id; apply-time native refusal lines use the folder-derived mod id); a foreign handle passed to `Event` is refused at record with the native owner wording. An apply-time range failure logs the native refusal, leaves `Base == -1` with `IsValid == false`, and releases the claim so a later mod can try the name. A same-mod second `Namespace(name)` returns the same handle, queues no second operation and writes one ledger row; a different name is a separate claim. `EventNamespace.Event(ordinal, body)` derives the name and returns it during `Configure` (all name, owner, ordinal, time and option-body checks and the `EffectBody` compile run there); the event is queued and filed at apply, after the namespace op earlier in FIFO order. `base + ordinal` must be inside the 100000-id block. A namespace name is the part before the dot and follows the engine's spelling: the parser stores the `namespace =` token verbatim (`0x1406CC5B0#L409-L470`) and splits an event id on `.` (`0x1406C7DD0#L515-L540`), so letters of either case, digits and underscore are legal (vanilla ships `ADV`, `LoR`, `RoI` and other mixed-case names), no dot, and no leading digit or hyphen (the lexer reads those as a number) - at most 511 bytes; `NamespaceNameProblem` reports the first failing rule. That is a **convention of this plugin, not a rule of the engine**: the game has no notion of which mod a piece of content belongs to. `AddActionEvent` records its raw event name and resolves it at apply, so an event from the same `Configure` works when the `Event` call precedes it; a forward reference (the `AddActionEvent` before the `Event`) is refused at apply with the same "no event answers that name" line as before.

**A taken id is an override, not a refusal**: a C# event filed at an id a `.txt` mod already defined replaces that event, with one line naming what was replaced - the engine's own duplicate rule. A later registration at an id this Api already built (a second assembly or a reload) is an override too: the take-over moves the new definition onto the surviving object and the line names the replaced event and both mods. One case is still refused: an id the engine holds when the take-over address did not resolve. A save writes an event id as `namespace.ordinal` text, so the event filed at the same ordinal in the same namespace is the same event to anything reading that save.

### Lifecycle

A definition is built and registered once, on the first pump tick that finds the script registry ready (inside `Configure`); after `Configure` it is append-only - no update and no unregister - and it, its clauses and everything a slot captured live until the process exits. A slot's lambda is part of the engine object: **everything the lambda captures lives as long as the process does.** Capture constants; a captured `Character` handle is invalid once its call returns. The decisions container is initialised from the application object (its initialiser runs the shipped decision loader three times), so a decision that goes missing after a load is the first thing to check.

### Localisation

A definition supplies keys, so the mod folder needs the file that answers them:

```
localisation/example.csv
#CODE;ENGLISH;FRENCH;GERMAN;;SPANISH;;;;;;;;;x
example_hearth;Tend the Hearth;;;;;;;;;;;;;x
example_hearth_desc;Spend gold to tend the hearth beside the road.;;;;;;;;;;;;;x
example_tax_event_title;The Hearth Tax;;;;;;;;;;;;;x
example_tax_event_desc;The reeve has come for his money.;;;;;;;;;;;;;x
example_tax_ok;Pay;;;;;;;;;;;;;x
```

Semicolon-separated, one row per key: key, English, then the shipped columns, `x` last. A decision's keys are derived from the name, so spell the name exactly; the title tries `<name>_named` first. A name that derives a key no row supplies is a blank line in the window, not an error.

### Targeted decisions (title, settlement, third party)

`Decision.Section` is the decision's block word and its *scope*: `TitleDecisions` offers the decision on a title, `SettlementDecisions` on a settlement in the province view, and `TargettedDecisions`/`TargetedDecisions` on a third-party character. A decision whose section is anything but `Decisions` - or that fills any target slot - goes through the scoped registration; one that carries a target slot on a plain `decisions` block is refused with one line (this host's policy: the engine only warns, and only when `filter` is 0).

```csharp
net.Decision("example_welcome", d =>
{
    d.Section         = DecisionSection.TargettedDecisions;
    d.Filter          = "court";          // who may be picked, a scope word
    d.AiTargetFilter  = "court";          // who the AI evaluates
    d.FromPotential   = me => me.IsRuler && me.Age >= 16;   // the taker, before any target
    d.Potential       = me => me.HasTrait("possessed");     // the target
    d.Allow           = me => !me.InCommand;
    d.Effect          = me => me.SetFlag("cure_started");
});
```

Scope discipline: `from_potential` runs in the **deciding character's** scope before any target is enumerated; `potential`, `allow` and `effect` run in the **target's** scope, with the taker in `FROM`. `third_party_score` and `ai_acceptance` use the same `DecisionScore` shape as `ai_will_do`; `ai_acceptance` adds `YesThreshold` and `ShowMaybeForHuman`. The icon and filter keys are real parser arms: `DiplomacyIcon` (`diplomacy_icon`), `ButtonName` (`button_name`), `Filter` (`filter`), `AiTargetFilter` (`ai_target_filter`); `IconReligion` (`icon_religion`) is recorded, not sent. `AiChance` is one block: `AiChance.Factor`, `.Trigger`, `.Modifier`.

**Units differ on purpose**: a decision score block's base `Factor` is a 1.0-scale `float`, while each `EventTimeModifier.Factor` is a `float` in thousandths (1000 = 1.0x; the Api rounds to the int the engine stores); the same split applies to `EventOption.AiChance.Factor` (1.0-scale) versus its `Modifier` entries (thousandths). `Event.Immediate` runs **before** the engine walks the options, so it runs on every fire. `After` and `FailTriggerEffect` have no writer, and `MajorTrigger` is not that shape: those keys are not implemented. Everything else on the classes has no writer yet or is deliberately absent: `Decision.IconReligion`, `AiCheckInterval`, `HideInDecisionsList`, `IsInSociety`, `IsMercenary`, `OnlyIndependent`, `OnlyPlayable`, `OnlyRulers` and `Event.Gender`, `Event.Offmap`, the list-form entries and the other generated bag properties are recorded on the definition but never sent (see [What the host writes today](#what-the-host-writes-today)). `tooltip_info` is dropped: its three forms only feed the describe pass, so the player loses one hint line and nothing that runs; `EffectTooltip.Custom` already supplies that line.

### Generated content types (content kinds)

One type per content kind: `Ck2Net.Api.Building` (and `MinorTitle`, `JobTitle`, `JobAction`, `CouncilPosition`, `CouncilVoting`, `CbType`, `Mercenary`, `Government`, `RetinueSubunit`, `Wonder`, `WonderUpgrade`, `TradeRoute`, `OffmapPower`, `OffmapPolicy`, `OffmapStatus`, `Artifact`, `Bloodline`, `Objective`, `ExecutionMethod`, `Trait`, `CultureGroup`, `Culture`, `ReligionGroup`, `Religion`, `ReligionModifier`, `ReligionFeatureGroup`, `ReligionFeature`, `LawGroup`, `Law`, `OpinionModifier`, `EventModifier`, `Nickname`, `GameRule`, `DefinedText`, `SuccessionVoting`) is a field bag: base properties record `(script name, value)` pairs; a clause slot holds a delegate with one parameter, so a definition declared from C# carries no script text. `ContentDefinition.Values` is what a loader receives; `ContentDefinition.List` is the shared list helper: one live mutable wrapper per field that records a whole-array snapshot on every mutation, so generated list properties such as `b.Prerequisites.Add("ca_wall_1")` work on an unset definition and the setter still records an array snapshot.

The kinds this build applies are **building, minor_title, job_title, job_action, council_position, cb_type, mercenary, government, retinue_subunit, wonder, wonder_upgrade, trade_route, offmap_power (modify-only: no new power), offmap_policy, offmap_status, artifact, bloodline, objective, execution_method, holding_type (modify-only: no append), trait, culture_group, culture, religion_group, religion, religion_modifier, religion_feature_group, religion_feature, law_group, law, succession_voting, council_voting, opinion_modifier, event_modifier, game_rule, nickname and defined_text**. A kind whose save form includes the ordinal carries one set-only `Order` that records the deterministic append index the save depends on: `Building`, `Trait` and `Objective` have it; `MinorTitle`, `JobTitle`, `JobAction`, `OpinionModifier`, `EventModifier`, `Nickname`, `GameRule`, `Artifact`, `Bloodline` and `ExecutionMethod` do not. `Order` is required for a kind saved by ordinal - on a modify-existing declaration too - and each mod's orders must be unique (a duplicate refuses the kind). `objective` is saved by ordinal (`last_objective` on the character record, and the loader fan-out rewrites the stored ordinal to the category's own vector index), while `execution_method` is never saved. `law_group` is never saved (save=none), and `law`, `job_action`, `artifact` and `bloodline` are saved by name (save=name), so none of those carries `Order`.

**Fields each kind carries, and what an unknown one does:**

- `net.Building` checks each field at registration: a modifier-block key is recorded for the embedded block; a field not in the building descriptor is logged once per field at info level and left out, and the rest of the building still registers. The two clause rows (`potential`, `trigger`) are clause slots, not fields: sending one in the field bag is refused at `Configure` (`field '<x>' is a clause slot; set the clause body instead of a field`); the hand delegate or `net.DefinitionClause` sets it. A generated property whose `TrySet` refuses (`ConvertToCastle`, `ConvertToCity`, `ConvertToTemple`, `ConvertToTribal`) logs its refusal at assignment and records nothing.
- `net.MinorTitle` refuses the whole registration at `Configure` with one error line (`field '<x>' has no row in the minor_title content table, so nothing can place it`) when a recorded field is not in the minor-title descriptor; nothing of that title is queued. The four clause rows (`allowed_to_hold`, `allowed_to_grant`, `gain_effect`, `lose_effect`) are clause slots, not fields: sending one in the field bag is refused at `Configure` (`field '<x>' is a clause slot; set the clause body instead of a field`); the hand delegate or `net.DefinitionClause` sets it.
- The generic kinds (`net.OpinionModifier`, `net.EventModifier`, `net.GameRule`, `net.Nickname`) record their fields at `Configure`; the shared applier validates them at the append and refuses the whole kind at the first field not in its descriptor (`field '<x>' is not in the descriptor`), or marked loader-owned. A modifier-block key on `event_modifier` goes to the block; an unplaced modifier key is logged and left out; every other key is a descriptor field. A nickname's generated `Chance` property records `chance`, which no descriptor row carries, so setting it refuses the nickname at the append.
- `net.Trait` records a modifier-block key for the embedded block (and writes it on a new and on an existing trait), a descriptor field for any of its 74 rows, and refuses the engine-only keys it does not carry (`opinions`, `country`, `province`, `congenital`, `tolerates_<religion>`) with one line at `Configure`. Create-only fields are refused at the append on a shipped trait with one line; the remaining descriptor fields are written into it.
- `net.JobAction` records a modifier-block key for the embedded block at `+0x188`, a descriptor field for any of its 7 rows (`attribute`, `attribute_cap`, `events`, `liege_modifier`, `offmap`, `trigger`, `potential`), and refuses `display_on_map` at `Configure` with one line: the item parser `0x140334360` is absent from the corpus, so the 0xb8-byte item list is not guessed. `Events` and `LiegeModifier` are create-only; `Attribute`, `AttributeCap`, `Offmap` and the embedded block are safe on an existing action, and the two clause delegates go through the generic `DefinitionClause` seam in Replace mode.
- `net.CouncilPosition` records a descriptor field for its two scalar rows (`icon`, `may_request_law_change`), its `voting_patterns` name list, its two pointer-stored trigger clauses (`potential` at `+0x58`, `war_target` at `+0x180`) through `DefinitionClause` in Replace mode, and its two weighted blocks (`selection` at `+0x60`, `default_selection` at `+0xf0`) through the generic `SetContentWeightedBlock` entry; the keyed override map at `+0x1a0` (any other key) is refused at `Configure` with one line. `voting_patterns` resolves names through `FUN_1401AC900` on the council_voting registry at manager `+0x28` (a missing name stores the sentinel `DAT_141665E40`) and replaces the vector wholesale. The two clauses and two blocks are rewritable on an existing position; `Icon` and `MayRequestLawChange` are prefilled.
- `net.CultureGroup` records a descriptor field for any of its 6 rows (`graphical_cultures`, `graphical_culture`, `second_graphical_culture`, `unit_graphical_culture`, `unit_graphical_cultures`, `alternate_start`). `graphical_cultures`/`unit_graphical_cultures` resolve their names through `FUN_1407BA2E0` into the 8-byte pointer vector (`graphical_culture` replaces it with one pointer, `second_graphical_culture` appends one); `alternate_start` is a clause row installed through `net.DefinitionClause`, not a bag field.
- `net.Culture` records a modifier-block key for the embedded block at `+0x400`, a descriptor field for any of its 42 rows (`group`, `parent`, `modifier`, `secondary_event_pictures`, the free-text patronym/prefix/suffix keys, `tribal_name`, the flags, `grammar_transform` (`CultureGrammarTransform`), the six name chances, `male_names`/`female_names`, `graphical*`, `alternate_start`), and resolves `group` through the culture_group finder and `parent` through the culture finder. `Group`, `Parent`, `MaleNames` and `FemaleNames` are create-only; an unknown key on a kind with a modifier block is treated as an unplaced modifier key and logged, while `color` on `culture_group` (no modifier block) is refused at the append as not in the descriptor.
- `net.ReligionGroup` records a descriptor field for any of its 18 rows (`graphical_culture`, `alternate_start`, `male_names`/`female_names`, `piety_name`, `crusade_cb`, the booleans, `ai_convert_*`, `religious_clothing_*`, `interface_skin`, `merge_republic_interface`); its `alternate_start` clause row goes through `net.DefinitionClause("religion_group", name, "alternate_start", ...)`. A name the registry answers writes into the group in place.
- `net.Religion` records the five named modifier blocks as `ProvinceModifiers`, `CharacterModifiers`, `UnitModifiers`, `UnitHomeModifiers` and `CharacterModifier` (`ModifierBlock`s at `+0x338`, `+0x758`, `+0xbb8`, `+0xfd8`, `+0x13f8`; a key is recorded as `<block>.<slot>`, for example `ProvinceModifiers.Martial` records `province.martial`), and a descriptor field for any of its 96 rows (`group`, `parent`/`original_parent`/`reformed`/`original_reformed`, `intermarry`, the loc/text strings, the booleans, ints and lists). `group` resolves through the religion_group finder; `parent`, `original_parent`, `reformed`, `original_reformed` and `intermarry` are create-only. The five block keys are the base-aware writer; a bare `province` key is refused as not in the descriptor, and `color` is not a field (findings Q1).
- `net.ReligionModifier` records a descriptor field for any of its 21 rows (`opinion`/`authority`, `months`/`years`, the 17 reason and behaviour booleans). `authority` and `years` are width-0 aliases of the `opinion` (`+0x54`) and `months` (`+0x58`) slots: `authority` writes the same 4-byte integer and `years` stores `value * 12`. A name the registry answers writes into that object in place; an unknown key is refused at the append with one line naming the field. `DeposedAntipope` style name-cache effects do not exist: the loader caches `deposed_antipope` at manager `+0x238` and an appended name does not update that pointer.
- `net.ReligionFeature` declares a `religion_feature_group` and each child added through `g.Feature(name, body)` as a `religion_feature` child of that group. `Buttons` is the group string list at `+0x30`; `Features` is the hand nested list (the generated `feature-list` type, refused in the scalar field bag). On a child `Group` is the structural parent name (existing children must already sit in that group), `Picture` is the string at `+0x18`, `Flag` the raw int at `+0x1e0` (default 1; shared with the ai_will_do factor), and `Trigger`/`Potential`/`Effect`/`AiWillDo` are hand members installed through the DefinitionClause seam in Replace mode and `SetContentWeightedBlock` (int factor). A group or child the token registry already answers is written in place; an absent group or child is created.
- A host that is not the game refuses content by name: each descriptor's registry address is checked against the main module image, so in a non-game host the registry resolves to nothing and the kind answers 0 with one line naming it.

The native loader is wired for five kinds with clause slots (`net.Building`, `net.MinorTitle`, `net.JobTitle`, `net.Law` and `net.SuccessionVoting`) plus `Trait`'s potential slot, `JobAction`'s two embedded trigger slots and `CouncilPosition`'s two pointer-stored trigger slots, the bespoke `net.DefinedText` and the descriptor-driven `net.LawGroup`; for the other kinds `DeclareContent` records the declaration and setting a member records the field. Regenerate with `gen-content` in `tools/Ck2se/Tools`; `--check` runs before the ck2net build and fails on drift (see [generators.md](generators.md) and [build.md](build.md)).

### A building definition and its clauses

`net.Building("hl_wayside_hearth", b => { ... })` is the content kind that ships end to end: the definition is inserted into the engine's building registry at the content append window, then its two clause bodies are attached.

| Member | Key | Meaning |
| --- | --- | --- |
| `GoldCost` | `gold_cost` | `double`, script units (stored x1000) |
| `BuildTime` | `build_time` | `int`, plain days |
| `Holding` | `holding_type` | `HoldingCategory` enum, required (ctor argument) |
| `ExtraTechBuildingStart` | `extra_tech_building_start` | `double`, script units |
| `Prerequisites` | `prerequisites` | `IList<string>` of building names; each resolved before anything is built |
| `NotIfXExists` | `not_if_x_exists` | `IList<string>` of building names, each resolved before anything is built |
| `AddNumberToName` | `add_number_to_name` | `bool`; the ctor defaults to yes, which is why script spells `= no` |
| `LiegePiety` | `liege_piety` | `double`, script units |
| `LiegePrestige` | `liege_prestige` | `double`, script units |
| `MilitaryTechpoints` | `military_techpoints` | `double`, script units |
| `EconomyTechpoints` | `economy_techpoints` | `double`, script units |
| `CultureTechpoints` | `culture_techpoints` | `double`, script units |
| `Desc` | `desc` | `string`, a localisation key (not prose) |
| `UpgradesFrom` | `upgrades_from` | `string`, a building name resolved before build |
| `AiCreationFactor` | `ai_creation_factor` | `int`, as written |

The member is the script value in **both** directions: `b.GoldCost = 350` stores 350000 and answers 350; `build_time` is a plain integer. Script units are `double`; a value the engine itself stores as a 32-bit float (a decision's `Factor`) stays `float`. A generated building property not in the table (for example `Capital` or `AiFeudalModifier`) records its field; at registration the plugin logs it once and leaves it out, and the rest of the building still registers.

Two rules ride along: the cost triple is exclusive in the parser, but the loader writes what the mod recorded, so two costs both survive where the parse keeps the last; and `add_number_to_name` defaults to yes, which is why both originals spell `= no`. `upgrades_from` is a reference: the name is checked against the batch and the registry before anything is built, and one line naming the definition and the name refuses the kind when it misses (the same check `prerequisites` and `not_if_x_exists` get). **`desc` is a localisation key, not prose.** The UI reads the string back as a key (and builds the `_muslim` variant, falling back to the base key). The key is **not** derived from the building name: the base game's `ct_wall_1` points at `ca_wall_1_desc`, so a port must set the key and ship it in localisation. `monthly_character_piety` and `tech_growth_modifier_culture` are not fields of the building struct; they belong to the embedded modifier block.

The two clauses are the engine's own: `Potential` (`potential`, `Func<Character, bool>`) is the building's potential block at `+0x4f0` and `Trigger` (`trigger`, `Func<Character, bool>`) its trigger block at `+0x490`. Both run through the same clause class an event's trigger body uses, so `Check`/`Do`, `me.From`, scope navigation and every character member work unchanged. The descriptor carries the same two rows, so `net.DefinitionClause("building", name, "potential"/"trigger", ClauseInstall.Attach, ...)` works on a declared or shipped building through the generic clause seam; a hand delegate and an explicit clause install on one slot coexist under `Attach` and are replaced together under `Replace`. **The scope is the holding's province, not a character**: the parameter is **empty**; `me.From` is the **ruler**; `Character.ScopeProvince` reads the province id as a typed `Province`; `Character.FromfromTitle` reads the FROMFROM scope's title as a typed `Title` (on the AI/available-building path the second hop sits at its own top, so `FROMFROM` is false there). A second `net.Building` of the same name in this build is refused, as is a body without its state.

**A name the registry already answers is written into, not shadowed.** A `.txt` mod redefining a building gets the loader's own behaviour: the last object wins at lookup. To avoid one name answering two objects, a declaration whose name the registry already answers skips the insert and writes its fields onto the object that is there; the clause attach then resolves as it always did. The builder starts from the parsed object's readable fields (`GoldCost`, `BuildTime`, `Holding`, `Desc`, `Prerequisites`, ...), so `b.GoldCost += 50` reads the current value and writes back the new one. `Prerequisites` and `NotIfXExists` are prefilled into a live mutable list (so `b.Prerequisites.Add(...)` works with or without an existing definition) but changing either on an existing building is refused with one line naming the field: the finaliser's resolved prerequisite pointer vector at `+0x6a8` is not re-run, so the engine would keep resolving the parsed names while the strings showed the new ones. Changing those lists on a new declaration still works; on an existing building, deleting the definition and declaring it anew (or a `.txt` override) is the supported route until the pointer vector is re-resolved. The two clause delegates are write-only. Two declarations of one name from this build are still refused (one `Configure` asking twice is a mod bug).

### A minor title definition and its four clauses

`net.MinorTitle("hearthlight_keeper_of_the_hearth", t => { ... })` is the second content kind that ships end to end: the definition is inserted into the minor-title hash inside the title database at the content append window, and then its four clause bodies are attached.

| Member | Key | Meaning |
| --- | --- | --- |
| `GrantLimit` | `grant_limit` | `int` |
| `RealmInName` | `realm_in_name` | `bool` |
| `ShowAsTitle` | `show_as_title` | `bool` |
| `Message` | `message` | `bool` |
| `OpinionEffect` | `opinion_effect` | `int` |
| `MonthlySalary` | `monthly_salary` | `double`, script units, stored Q15 |
| `MonthlyPrestige` | `monthly_prestige` | `double`, script units, stored x1000 |

`MonthlySalary` is a second fixed-point store: the engine stores the number as `value * 0x8000`, rounded half away from zero. So `t.MonthlySalary = 0.05` stores **1638** and reads back 0.04998779296875 - "0.05" is the script's spelling, not an exact round trip. `MonthlyPrestige` is thousandths: `t.MonthlyPrestige = 0.02` stores **20**. On an existing minor title the builder reads these scalar fields prefilled and only the fields it sets are written back; the four clause delegates are write-only.

The four clauses are the engine's own: `AllowedToHold` (`allowed_to_hold`) and `AllowedToGrant` (`allowed_to_grant`) are pre-trigger blocks (`Func<Character, bool>`); `GainEffect` (`gain_effect`) and `LoseEffect` (`lose_effect`) are effect blocks (`Action<Character>`). The two `allowed_to_*` keys are read by the kind's own handler; the two effects are read by the shared title handler. The descriptor carries the same four rows, so `net.DefinitionClause("minor_title", name, "gain_effect", ClauseInstall.Attach, ...)` (and the other three slots, on a declared or shipped minor title) works through the generic clause seam; a hand delegate and an explicit clause install on one slot coexist under `Attach` and are replaced together under `Replace`. **The ordinal is the title's identity, not a decoration.** `has_minor_title` resolves the name in this hash and tests the character's ordinal byte array, and a title appended here continues above the highest shipped ordinal. `is_unique` is not carried: setting `IsUnique` logs a `no-mutator` refusal once, records nothing, and the declaration still registers with the engine default. `Message` is carried. Any other generated property not in the table records its field, and the registration is refused at `Configure` with one line - not a silent drop.

### A job title definition and its clauses

`net.JobTitle("hearthlight_harper", t => { ... })` defines a job title: the 0x380-byte definition is appended to the shared title database's job-title hash at `DAT_141667508 + 0x88` with the next u16 ordinal above every shipped one, and its six embedded clause blocks are filled after the append. Its `requires=job_actions` resolves to the `job_action` kind's manifest family, so an appended job action is applied before the title finaliser resolves the `Actions` names (a refused job action refuses the dependent title too).

| Member | Key | Meaning |
| --- | --- | --- |
| `IsChancellor`, `IsMarshal`, `IsTreasurer`, `IsSpymaster`, `IsSpiritual` | `is_chancellor`, `is_marshal`, `is_treasurer`, `is_spymaster`, `is_spiritual` | `bool`; the six cached-pointer flags (with `Viceroy`) update `DB+0x130..0x158` on append |
| `Viceroy` | `viceroy` | `bool` |
| `IsVoter` | `is_voter` | `bool`; appending a voter also adds it to the voter hash `DB+0xb0` and vector `DB+0xc0` |
| `IsOffmapHolder` | `is_offmap_holder` | `bool` |
| `LiftFow`, `LiftNeighborFow`, `ShowInCouncilScreen` | `lift_fow`, `lift_neighbor_fow`, `show_in_council_screen` | `bool`; `ShowInCouncilScreen` reads back `true` when unset (the ctor default is 1) |
| `Attribute` | `attribute` | `JobAttribute` enum: `Diplomacy`, `Martial`, `Stewardship`, `Intrigue`, `Learning`, `None` (the ctor default is 5) |
| `OpinionEffect` | `opinion_effect` | `int`, as written |
| `MonthlySalary` | `monthly_salary` | `double`, script units, stored Q15 (like `MinorTitle.MonthlySalary`) |
| `MonthlyPrestige`, `MonthlyPiety`, `Dignity` | `monthly_prestige`, `monthly_piety`, `dignity` | `double`, script units, stored x1000 |
| `TitleKey`, `TitleFemaleKey`, `Foa` | `title`, `title_female`, `foa` | `string`, localisation keys |
| `Actions` | `action` | `IList<string>` of job-action names; written as the 0x38-byte-node linked list and resolved by the finaliser against the engine's job-action registry |
| `Allow`, `DismissTrigger` | `allow`, `dismiss_trigger` | `Func<Character, bool>` trigger clauses (embedded blocks at `+0xb8`, `+0x2e8`) |
| `GainEffect`, `LoseEffect`, `RetireEffect`, `DeathEffect` | `gain_effect`, `lose_effect`, `retire_effect`, `death_effect` | `Action<Character>` effect clauses (embedded blocks at `+0x118`, `+0x178`, `+0x1d8`, `+0x238`) |

There is **no modifier block** in a job title: the base ctor never builds one and the parser rejects unknown keys, so only these rows are carried. Clause slots set on the body attach after the append (`Attach` order); an explicit `net.JobTitleClause` call can replace a slot. A field the loader caches or owns - the identity/ordinal, the `Actions` list and the flags mirrored into `DB+0x130..0x158` / `DB+0xb0` / `DB+0xc0` - is create-only: a declaration naming a shipped job title writes its other scalar/string fields into that object instead of inserting a second one, and refuses a create-only field with one line naming mod, kind, declaration and field. On an existing job title the builder reads the prefilled scalar and string fields (`Attribute`, `MonthlyPrestige`, `TitleKey`, ...), and only the fields it sets are written back; `Allow` and the other clause delegates are write-only, and reading a create-only flag does not refuse the declaration because an untouched prefilled field is not sent.

### A job action definition and its embedded modifier block

`net.JobAction("hearthlight_probe_action", a => { ... })` defines a `job_action` (the 30 shipped definitions in `common/job_actions/*.txt`): the 0x5c0-byte object is appended to `DAT_141665DD8`'s name hash and vector, its object finaliser resolves the `Events` names against the engine event manager, and its embedded modifier block and two trigger clauses are written in the same content window.

| Member | Key | Meaning |
| --- | --- | --- |
| `Attribute` | `attribute` | `JobAttribute` enum: `Diplomacy`, `Martial`, `Stewardship`, `Intrigue`, `Learning`, `None` (ctor default 2 = `Stewardship`) |
| `AttributeCap` | `attribute_cap` | `int` (ctor default `0x7fffffff`) |
| `Events` | `events` | `IList<string>` of event names; the finaliser resolves them into `+0x90` and clears `+0x78`; create-only |
| `Offmap` | `offmap` | `bool` |
| `LiegeModifier` | `liege_modifier` | `string`, an `event_modifier` name resolved to `event_modifier*` at `+0x178` (missing name stores 0); create-only first cut |
| `Trigger`, `Potential` | `trigger`, `potential` | `Func<Character, bool>` trigger clauses at `+0xb0` and `+0x110` |
| `Modifiers` | modifier vocabulary | the embedded 0x420-byte `event_modifier` block at `+0x188` (slots at `+0x188+0x28+4*slot`, has-value byte `+0x519`), 191 built-in slots plus the script-defined names |

`Attribute`, `AttributeCap`, `Offmap` write raw (`+0x170`, `+0x174`, `+0x180`); the `Modifiers` block writes through the shared writer with the per-kind block offset `+0x188` (the other block kinds stay at `+0`). `Trigger` and `Potential` are the engine's two embedded 0x60 trigger clauses (`vtable 0x140ff2d40`); the generated hand members install through `net.DefinitionClause("job_action", name, "trigger"/"potential", ClauseInstall.Replace, ...)` after the append and can also replace the clause on a shipped action. `display_on_map` is **refused** with one line naming the absent item parser (`0x140334360`): the 0xb8-byte item list (colour/tooltip/trigger) is not guessed. The engine's sentinel `DAT_141665DE0` (`"NO_TITLE"`) stays the no-action fallback; the applier only appends after it.

**Modifying a shipped job action.** A declaration naming an action the registry already answers skips construct/insert/finaliser and writes onto that object: `Attribute`, `AttributeCap`, `Offmap`, the two clauses and the embedded modifier block (`+0x188`) are safe, and `Modifiers.Martial = ...` merges the named slots without clearing the others. `Events` and `LiegeModifier` are create-only and are refused on an existing action with one line naming mod, kind, declaration and field; an untouched prefilled scalar is not sent, so reading one does not refuse the declaration. The object finaliser is not re-run on an existing action, so an event-list rewrite would be stale by design. `Event` names and the `liege_modifier` pointer resolve through the engine's event/modifier managers (`FUN_140874D00`); `event-modifier-name` is a write-only pointer field (unverifiable in the descriptor self-check, no prefilled readback).

### A trait definition and a shipped-trait modification

`net.Trait("hearthlight_probe_trait", t => { ... })` declares one trait, or writes into a shipped trait the registry already answers. `Trait` is one dual-role type: `Trait.Get("genius")` stays the resolved definition handle (`IsValid`, `Id`, `Pointer`), and the content constructor `new Trait(name)` (or `net.Trait(name, body)`) declares content - a declaration is not a resolved handle (`IsValid` false, `Id` -1, `Ordinal` 0 placeholder). Every declaration sets `Order`; a trait is saved by its ordinal, so the engine assigns the next index in the trait vector.

```csharp
net.Trait("hearthlight_probe_trait", t =>
{
    t.Order = 100;                       // required on every declaration, new or existing
    t.Personality = true;                // category flag -> loader fan-out
    t.Attribute = TraitAttribute.Martial; // 0..4; default Diplomacy (0)
    t.Combat = TraitCombat.Wedge;        // tactic enum; default None (5)
    t.Hidden = TraitVisibility.Hidden;   // 3; HiddenFromOthers = 2, SameTraitVisibility = 1
    t.Modifiers.Martial = 1f;            // embedded 0x420 block, value x1000
    t.Potential = me => me.IsLanded;     // embedded trigger at +0xf38 (Attach default)
    t.Opposites = new[] { "craven" };    // 0x38-byte node list; create-only
});

net.Trait("brave", t =>
{
    t.Order = 101;
    t.AiHonor += 5;                      // reads the shipped 10 and writes 15
    t.Modifiers.Martial = 3f;            // written onto the existing object; live at next recalc
});
```

The 0xfb0-byte trait object lives in the trait registry (`DAT_141667540`, a lazy singleton): name hash at `+0x00`, all-traits vector `+0x10`, 18 category vectors at `+0x10..+0x1a8` and 19 cached pointers at `+0x1c0..+0x250`. A new trait is constructed at the next ordinal above the shipped max (its `+0xe8c` id), inserted into the name hash and the all-traits vector, then the hand fan-out (`ContentAfterInsertTrait`) repeats the loader's vector/cached-pointer/special-name work and the object finaliser resolves the opposites list and the computed ruler-designer cost once. The engine stores character trait ids in a `vector<uint16>` (and the save writes `undefined2`), so the trait ordinal space is capped at **0xffff** - a declaration whose next ordinal exceeds it is refused with one line.

The generated bag carries the parser's safe fields and flags: the 12 opinion text keys (`MaleInsult`, ..., `ChildComplimentAdj`; the last shares `+0x520` with `FemaleComplimentAdj`), `Ai*`, all `*_Opinion` fields, `Birth`, `LeadershipTraits`, `BothParentHasTraitInheritChance`, `RulerDesignerCost`, `Combat`, `Attribute`, `CanHoldTitles`/`Customizer` (default true), `Random` (inverse byte: `yes` -> 0, `no` -> 1), the visibility enum members, `ReligiousBranch`, and the category flags. `Modifiers` is the generated modifier block (`Trait` is one of the twelve modifier-block kinds); script-defined modifier names use its string indexer. The hand members are `Potential` (`Func<Character, bool>?`), `PotentialInstall` (`ClauseInstall`, `Attach` by default, `Replace` destroys the shipped children first; installed through `SetDefinitionClause("trait", name, "potential", ...)` after the append), and `Opposites` (`IList<string>?`, a live mutable list that starts empty; written as the 0x38-byte node list at `+0xe08` and consumed by the finaliser into the derived `+0xe38` id vector).

**Modifying a shipped trait.** A declaration naming a trait the registry already answers writes into that object with no construct, no insert and no finaliser run. The builder starts from the trait's readable fields, so `t.AiHonor += 5` reads the shipped value; only fields the builder sets are sent back, so reading a create-only field such as `t.Personality` or `t.Attribute` does not refuse the declaration. `Potential` is write-only (`null` on the builder), `Opposites` is a write-only live list (empty on the builder; adding to it on an existing trait reaches the create-only refusal), and `Modifiers` is the write-only block (named slots merge onto the existing block). Safe fields are all modifier-block keys, AI/opinion/birth/leadership/inherit-chance/combat/ruler-designer-cost scalars, plain flags (`Blinding`, `CannotMarry`, `RebelInherited`, `Religious`, `PreventDecadence`, `SuccessionGfx`, `Vice`, `Virtue`, `IsIllness`, `Customizer`), the visibility aliases (`HiddenFromOthers` always stores code 2 and `SameTraitVisibility` always stores code 1 regardless of the enum value passed - they mirror the engine's fixed yes/no script keys) and the loc-key text fields; a modifier-block change reaches holders at their next character recalculation (the block is read live, not snapshotted), not instantly. Create-only fields are refused with one line naming mod, kind, declaration and field: `Personality`, `Lifestyle`, `Education`, `IsHealth`, `IsEpidemic`, `IsSymptom`, `Childhood`, `Leader`, `Random`, `InheritChance`, `CasteTier`, `ReligiousBranch`, `Incapacitating`, `InHiding`, `Pilgrimage`, `Immortal`, `CannotInherit`, `Inbred`, `Cached`, `Attribute` (on an education trait the loader already chose its category vector from it) and `Opposites`. The derived values (`+0xe38` opposite ids, category vectors, cached pointers, `+0xf98` cached holders, the computed ruler-designer cost) are never written directly; an explicit `RulerDesignerCost` sets the suppress flag `+0xee4 = 1` so the finaliser leaves it alone. Because the finaliser is not idempotent it is only run on newly constructed traits; a shipped trait's computed ruler-designer cost therefore stays at its load-time value unless a declaration supplies an explicit `RulerDesignerCost`. The omitted engine keys (`opinions`, `country`, `province`, `congenital`, `tolerates_<religion>`) are refused with one line. A trait registry whose highest ordinal is already 0xffff is refused at the kind's Bind even for a modify-only declaration (the applier's ordinal scan caps the kind before per-declaration validation).

### Culture groups and cultures (shape D pair)

`net.CultureGroup("hearthlight_probe_group", g => { ... })` and `net.Culture("hearthlight_probe_culture", c => { ... })` define the two kinds that share the `cultures` family: the 0x168-byte culture group is the shape D parent (pushed into `DB+0x10`, found by the linear scan `FUN_14045C690`), and the 0x830-byte culture is the child (constructed with `FUN_14045DD90`, linked into `group+0x10/+0x18/+0x20` and inserted into the culture name hash `FUN_140461EE0`, found by `FUN_140461F80`).

```csharp
net.CultureGroup("hearthlight_probe_group", g =>
{
    g.UnitGraphicalCultures.Add("westerngfx"); // resolved through FUN_1407BA2E0
});

net.Culture("hearthlight_probe_culture", c =>
{
    c.Group = "hearthlight_probe_group";       // structural parent, create-only
    c.Horde = true;
    c.GrammarTransform = CultureGrammarTransform.Greek;
    c.MaleNames.Add("Alfr_Alf");               // A_B -> alias map, three vectors
    c.Modifiers.Martial = 1.5f;                // embedded 0x420 block at +0x400
});
```

`CultureGroup` has the five graphical-culture properties, and an `alternate_start` clause row reachable through `net.DefinitionClause`; it is also a dual-role handle (`CultureGroup.Get(name)`, `IsValid`, `Pointer`). `Culture` keeps the existing dual-role handle (`Culture.Get(name)`, `IsValid`, `Pointer`) and its generated bag carries the culture fields: `Group` (the culture_group parent name, resolved through the culture_group finder; `$group` in the manifest ctor_args is the pointer the ctor receives), `Parent` (the parent culture name resolved through the culture hash; create-only), `Modifier` (an `event_modifier` name resolved to its pointer at `+0x188`), `SecondaryEventPictures` (a loc key), `MalePatronym`, `FemalePatronym`, `FromDynastyPrefix`, `FromDynastySuffix`, `BastardDynastyPrefix`, `TribalName` (loc key), the boolean block (`Prefix`, `Horde`, `DynastyTitleNames`, `FounderNamedDynasties`, `DisinheritFromBlinding`, `UsedForRandom`, `DukesCalledKings`, `CountTitlesHidden`, `BaronTitlesHidden`, `Seafarer`, `AllowLooting`, `AllowInRulerDesigner`, `Castes`, `NomadicInAltStart`, `Feminist`, `DynastyNameFirst`, `IsNameRandomized`), `GrammarTransform` (`CultureGrammarTransform`: `Spanish` 0, `French` 1, `Greek` 2, `Russian` 3, `None` 4), the six `*NameChance` ints, `MaleNames`/`FemaleNames` (`IList<string>`, the `A_B`/`A_B:weight` three-vector layout at `+0x1b8/+0x1e8/+0x1d0/+0x200` and `+0x208/+0x220/+0x238/+0x250`), and `Modifiers` (the embedded `character_modifier` block at `+0x400`, slots at `+0x400+0x28+4*slot`, has-value byte `+0x791`, 191 built-in slots plus script-defined names; the base-offset block writer is shared with `job_action` and the other block kinds). `corneredTileSpriteType` (sprite sub-object, no writer) and `flags`/`vars` (script variable container) are not carried; `alternate_start` is a clause row reachable through `net.DefinitionClause("culture", name, "alternate_start", ...)` for a culture and `net.DefinitionClause("culture_group", name, "alternate_start", ...)` for a culture group. Parent must name a culture already in the culture registry (shipped or otherwise already applied); an unresolved name refuses the declaration, and a culture declared in the same apply batch cannot be used as Parent.

A new culture group is constructed, pushed into the DB group vector and inserted before any culture that names it: `culture` declares `requires=culture_group` (the kind name, because both kinds share the `cultures` family), so the applier applies the groups first and refuses cultures when the group kind was refused. On a new culture the ctor derives the name strings `+0xe0`/`+0x100`; the applier then writes the fields, sets the culture's parent pointer `+0x128` onto the group found by name, links the 0x20-byte node into the group list, inserts into the name hash, and runs the after-insert alias fan-out (`ContentAfterInsertCulture`): every `A_B`/`A_B:weight` entry in `male_names` and `female_names` has pushed `B` into the DB alias map through `FUN_14045C770` and its three vectors + weight total are in place. `character_modifier` slots were written into the block at `+0x400` and its has-value byte cleared, and the block is named from the culture name (as the parser's `character_modifier` arm does).

**Modifying a shipped culture.** A declaration naming a culture the name hash already answers writes into that object: no construct, no insert, no alias fan-out and no block rename. Scalars, booleans, strings, `culture_group` and `culture` graphical lists, the event-modifier `Modifier` pointer and the embedded `Modifiers` block (named slots merge, unsupplied slots stay) are safe; `Group`, `Parent`, `MaleNames` and `FemaleNames` are create-only and are refused on an existing culture with one line naming mod, kind, declaration and field. The group list and name hash are not re-run. A `culture_group` declaration naming an existing group modifies it in place (there is no per-group construct, finaliser or re-insert to run on it); its five graphical fields plus `alternate_start` are safe. `color` is not a field (findings Q1: the token is in shipped files but no key handler or serializer reads it); a `culture_group` declaration naming `color` refuses at the append, while on `culture` (which carries a modifier block) an unknown key is an unplaced modifier key and is logged and left out.

### Religion groups and religions (shape D pair, source and clone)

`net.ReligionGroup("hearthlight_probe_religion_group", g => { ... })` and `net.Religion("hearthlight_probe_religion", r => { ... })` define the two kinds that share the `religions` family: the 0x1d0-byte religion group is the shape D parent (pushed into `DB+0x10`, found by the linear scan `FUN_140992720` with the `noreligiongroup` sentinel checked by name), and the 0x1a50-byte religion source is the child. The religion is not inserted directly: `FUN_140991270` assigns the next ordinal to the source `+0x100`, allocates a 0x1aa0 clone (`FUN_1409A4F40`/`FUN_1409A5000`, vtable `0x1410863c8`, source pointer at clone `+0x1a50`), and registers the **clone** in the name hash (`FUN_1409A66C0`), the `DB+0x28` vector and the `DB+0x58` order list. The group list (`group+0x10/+0x18/+0x20`) holds the **source** object; the finder `FUN_1409A6760` and every consumer answer the **clone**.

```csharp
net.ReligionGroup("hearthlight_probe_religion_group", g =>
{
    g.PietyName = "PIETY";
    g.AiConvertSameGroup = 3;
});

net.Religion("hearthlight_probe_religion", r =>
{
    r.Group = "hearthlight_probe_religion_group"; // structural parent, create-only
    r.Parent = "catholic";                        // create-only; resolved by FUN_14099D5C0
    r.Intermarry.Add("catholic");                 // create-only; FUN_14099EB30 on the clone
    r.Desc = "probe_desc";
    r.CanExcommunicate = true;
    r.NoHeadOfReligion = true;
    r.ProvinceModifiers.Martial = 1.5f;           // block at +0x338
    r.UnitModifiers.Martial = 0.25f;              // block at +0xbb8
});
```

`ReligionGroup` has the 18 generated fields plus the `alternate_start` clause row (`net.DefinitionClause("religion_group", name, "alternate_start", ...)`) and the dual-role handle (`ReligionGroup.Get(name)`, `IsValid`, `Pointer`). `Religion` has the 96 generated fields and five hand `ModifierBlock`s (`ProvinceModifiers` `+0x338`, `CharacterModifiers` `+0x758`, `UnitModifiers` `+0xbb8`, `UnitHomeModifiers` `+0xfd8`, `CharacterModifier` `+0x13f8`); their keys are `<block>.<slot>` (`province.martial`) and route to that block's own base-offset writer. The generated fields are the safe scalars/strings/lists, the four parent/reformed single strings, `intermarry`, `expel_modifier` (event-modifier pointer), `graphical_culture`, and `group` (the parent `religion_group` name). `color` (findings Q1), `features`, `holy_sites`, `authority`, `alternate_start` (lazy pointer at `+0xb80`), `crusade` and the clone-only `bloodline` (`clone+0x1a78`) are not carried.

A new religion group is constructed and pushed before any religion that names it: `religion` declares `requires=religion_group` (the kind name, because both kinds share the `religions` family), so the applier applies groups first and refuses religions when the group kind was refused. On a new religion the applier builds the 0x1a50 source with `FUN_1409940E0`, writes the block values and field values **on the source**, links `+0x2f8` to the group and the 0x20-byte node into the group list, then calls `FUN_140991270` (the clone insert). The clone copies the written source (strings deep-copied, the intermarry list copied, the five blocks copied) and receives the same ordinal as `+0x100`. In the object finaliser pass, after all religions in the batch are inserted, the applier resolves the clone and runs `FUN_14099D5C0` (the five single-string slots resolved into `+0x110/+0x118/+0x120/+0x128/+0x130`, `original_*` fallback, and parent inheritance into empty `crusade_name`/`scripture_name`/`priest_title`/`high_god_name` and the god-name lists) and `FUN_14099EB30` (intermarry names resolved into the clone's `+0xd0` religions and `+0xe8` groups, then the name list cleared) on the clone. `FUN_14099D5C0` runs once per religion after all inserts of the batch so a `parent` or `intermarry` name declared in the same batch resolves. The loader's own tail calls `FUN_14099EB30` on the source; the applier does not rely on it.

**Religion features.** `religion_features` is a two-level token-keyed registry inside the religion DB (`rva:0x17742a8` indirect = the religion DB; `DB+0x40/+0x48/+0x50` holds a vector of `0x48` groups, each with a `group+0x18/+0x20/+0x28` vector of `0x1e8` children), not the generic shape-D list. The two content kinds are `religion_feature_group` (shape A3, size `0x48`, loader `FUN_140992280` id 16765, ctor id 16771 `FUN_140992B70(DB, token)`, push id 2900, `id_field=0x10`, linear token scan, 3 shipped groups) and `religion_feature` (shape D child of `religion_feature_group`, size `0x1e8`, ctor id 17014 `FUN_1409C4570(obj, token)`, token finder id 16768 `FUN_1409927F0` across every group, `requires=religion_feature_group`, 40 shipped children). A group has no name string: its block-name token is at `+0x10`, `buttons` is the `std::vector<std::string>` at `+0x30` (key token `0x363d`) and the C# nested feature list is a hand member. A child has the interned token at `+0x10`, `picture` (token `0x1e4`) the `std::string` at `+0x18`, `trigger` (token `0x2877`) the embedded clause at `+0x38`, `potential` (token `0x2aa1`) the clause at `+0x98`, `effect` (token `0x59`) the effect block at `+0xf8`, `ai_will_do` (token `0x293e`) the int-factor weighted block at `+0x158` (factor `+0x1e0` default 1) and `flag` the raw int at `+0x1e0` (the same shared slot the weighted block's factor occupies). Both kinds are declared through `net.ReligionFeature(name, g => { ... g.Feature(featureName, f => { ... }); })`: `net.ReligionFeature` declares the group (`Buttons` is the group list, `Features` is the generated nested list), then declares each child with `Group = groupName`, resolving the group/child by interning the name to its token. A group or child name the registry already answers is written in place (existing child group membership is validated; a different group is refused); an absent group or child is created. `ContentConstruct` builds the group inline as `FUN_140992B70` does and the child through `FUN_1409C4570(obj, token)`; `ContentLinkParent` pushes the child into `group+0x18`; the child `trigger`/`potential`/`effect` clauses go through the DefinitionClause seam in Replace mode and `ai_will_do` through `SetContentWeightedBlock` (int factor). A supplied `AiWillDo` replaces the `+0x1e0` factor after `Flag`, so a declaration should set at most one of the two on a child. The group/child has no script/C# read path for its fields beyond the generic `ReadContentFields` prefill of scalar/string/string-list rows; the feature trigger (`has_religion_feature`) and the child blocks are otherwise observed only through the content window log (honest limit).

**Modifying a shipped religion.** A declaration naming a religion the name hash already answers writes into the **clone** the finder returns: no construct, no clone insert, no linker/finaliser pass. Safe fields are the scalars, flags, strings, loc keys, lists (`god_names`, `evil_god_names`, `male_names`, `female_names`, `interface_skin`), `expel_modifier`, `graphical_culture` and the five named modifier blocks (slots merge into the clone's block). `Group`, `Parent`, `OriginalParent`, `Reformed`, `OriginalReformed` and `Intermarry` are create-only and are refused on an existing religion with one line naming mod, kind, declaration and field; writing the clone does not update the source object's strings/`+0x100`/`+0xb8`. A `religion_group` declaration naming an existing group modifies it in place; the ctor-derived hard-coded name flags (`+0x12c..+0x133`) are not fields. The DB-level cached pointers `+0x78` (orthodox), `+0x80` (catholic) and `+0x88` (tengri_pagan) are set from the shipped clone vector by the loader tail and are not rebuilt for an appended religion. Head of religion is a landed title's `religious_head` (`title+0x6f0`, `FUN_140A84880`) gated by `reformer_head_of_religion`/`no_head_of_religion`; no religion field sets a head, so a new religion should set `NoHeadOfReligion` unless a landed title names it.

### A law group and a law definition

`net.LawGroup("hearthlight_hearth_law", g => { ... })` and
`net.Law("hearthlight_hearth_law_1", l => { ... })` declare the two halves of the game's law
registry: a law_group is the shape-D parent (0xd8 bytes in the decision manager at +0x268/+0x278)
and a law is the shape-D child (the shared 0x940 `CDecision` class at +0x218/+0x228 with the group
back-pointer at +0x398). A law declaration requires `law_group`: the applier applies the required
kind first even though `law` sorts before `law_group` in the generated table.

#### `LawGroup`

| Member | Key | Meaning |
| --- | --- | --- |
| `LawType` | `law_type` | `LawType` enum of the RHS token ids: `Realm` (`realm`, 0x2ba2), `Council` (`council`, 0x3352), `Obligations` (`obligations`, 0x3353) |
| `LeftValue`, `RightValue` | `left_value`, `right_value` | `string`, localisation-key strings |
| `SliderSprite` | `slider_sprite` | `string`, GFX name |
| `AllowedForCouncillors` | `allowed_for_councillors` | `bool`; a declared group with yes is appended to the council list at `manager+0x290` |

#### `Law`

| Member | Key | Meaning |
| --- | --- | --- |
| `Section` | `section` | `LawSection`: `Laws` (the default), `SuccessionLaws`, `GenderLaws`, `DeJureLaws`; the ctor's flags at `+0x910..+0x913` |
| `Group` | `group` | parent law_group name, resolved in the group registry (or the same batch); required for a new `Laws` or `DeJureLaws` law, optional for `SuccessionLaws`/`GenderLaws` (they attach the default law group) |
| `Icon` | `icon` | `int`, ctor default -1 |
| `ShowAsTitle`, `Major` | `show_as_title`, `major` | `bool` |
| `Default` | `default` | `bool`; the law's "default" marker also set by the weighted block's parse |
| `IsHighPrio` | `is_high_prio` | `bool`; written to `+0x91d` and mirrored to `+0x91e` |
| `HideInDecisionsList`, `IsInSociety`, `IsMercenary` | `hide_in_decisions_list`, `is_in_society`, `is_mercenary` | `bool`; an `IsMercenary` law also joins `manager+0x2a8` |
| `ShowThirdPartyScore`, `ShowThirdPartyPotential`, `Ai` | `show_third_party_score`, `show_third_party_potential`, `ai` | `bool` |
| `AiCheckInterval`, `DemesneSize`, `VassalLimit`, `ThirdParty` | `ai_check_interval`, `demesne_size`, `vassal_limit`, `third_party` | `int` |
| `AiTargetFilter`, `AiThirdPartyFilter`, `Filter`, `ThirdPartyFilter`, `ButtonName` | `ai_target_filter`, `ai_third_party_filter`, `filter`, `third_party_filter`, `button_name` | `int` (filters are scope/filter ids; `button_name` is the interned token id) |
| `OnlyRulers`, `OnlyIndependent`, `OnlyPlayable` | `only_rulers`, `only_independent`, `only_playable` | mode words sharing `+0x8b0`; the engine's parser ignores the RHS and writes the constants 1, 3 and 2 respectively, and the applier writes the same constant |
| `FeudalOpinion`, `CityOpinion`, `TempleOpinion`, `RelHeadOpinion`, `DynastyOpinion`, `VassalOpinion`, `ChildOpinion`, `OldestChildOpinion`, `YoungestChildOpinion`, `FreeInvestVassalOpinion`, `MaleDynastyOpinion`, `FemaleDynastyOpinion`, `TempleAllOpinion`, `TribalOpinion`, `UnreformedTribalOpinion` | the script keys | `int` opinion modifiers |
| `DiplomacyIcon` | `diplomacy_icon` | `string` |
| `IconReligion` | `icon_religion` | `long`, opaque pointer to the religion-group record (no name adapter) |
| `Modifiers` | the modifier block | the 191 built-in modifier slots (for example `CastleVassalMinLevy`), stored x1000 at `+0x28 + 4*slot` and clearing the has-value byte `+0x391` |
| `Potential`, `FromPotential`, `ThirdPartyPotential` | `potential`, `from_potential`, `third_party_potential` | `Func<Character, bool>?` pointer-stored trigger clauses at `+0x3b8`, `+0x3a8`, `+0x3b0` |
| `Allow`, `RevokeAllowed`, `ThirdPartyAllow` | `allow`, `revoke_allowed`, `third_party_allow` | `Func<Character, bool>?` embedded trigger clauses at `+0x428`, `+0x488`, `+0x3c8` |
| `Effect`, `RevokeEffect`, `PassEffect` | `effect`, `revoke_effect`, `pass_effect` | `Action<Character>?` embedded effect clauses at `+0x4e8`, `+0x5a8`, `+0x548` |
| `AiWillDo` | `ai_will_do` | `DecisionScore?` weighted block at `+0x608`, float factor at block `+0x88` |
| `DefaultSelection` | `default_selection` | `DecisionScore?` weighted block at `+0x698`, int factor at block `+0x88`; also sets the law byte `+0x921 = 1` |
| `ThirdPartyScore` | `third_party_score` | `DecisionScore?` weighted block at `+0x728`, int factor at block `+0x88` |
| `AiAcceptance` | `ai_acceptance` | `AcceptanceScore?` weighted block at `+0x7b8`, int factor at block `+0x88`, `YesThreshold` at `+0x90` and `ShowMaybeForHuman` at `+0x94` |

`DefaultSelection` is the weighted `default_selection` block at `+0x698` (int factor at `+0x88`,
trigger at `+0x28`, 0x68 entries at `+0x10`), not the generated byte at `+0x921`; the hand member
replaces the dead byte property. `ai_will_revoke` and `ai_vassal_will_do` (accepted and discarded
by the engine's parser) and `command_modifier` (a `0xc0` allocated object, out of scope) are refused
with one line when reached as scalar declaration fields.

**A name the registry already answers is written into.** A `net.Law` or `net.LawGroup` naming a
shipped definition skips the construct and insert and writes its scalar fields onto the existing
object; the builder reads the prefilled scalar and string fields first (`Section`, `Icon`,
`VassalOpinion`, `DiplomacyIcon`, ...), and `Section` can be inspected but setting it, or setting
`Group`, is refused with one line (the engine has no proved removal step for a law's group list,
and changing the section flags on a live object would not repair the section lists). `Group` is
write-only and cannot be read back; the clause and weighted-block members are `null` on the
builder and setting one still replaces or attaches that parsed clause in place. Each clause or
weighted block member supplied on the `Law`
body replaces that clause in place; a member left null is not sent, so the parsed clause it names
is left alone. A new law under one of the 12 cached law names (`agnatic_succession`,
`cognatic_succession`, ..., `request_sponsored_baptism`) also writes the cached pointer slot in the
decision manager; a new `crown_authority` group writes the default group pointer at
`manager+0x320`. The group link uses the engine's own `FUN_14046B770` and the default group
`DAT_141665E70` is attached when a succession or gender law carries no group.

### Law clauses and weighted blocks

A law carries thirteen clause and weighted members, all optional. The six trigger and three effect
clauses are either embedded compound blocks (`allow +0x428`, `revoke_allowed +0x488`,
`third_party_allow +0x3c8`, `effect +0x4e8`, `revoke_effect +0x5a8`, `pass_effect +0x548`) or
pointer-stored trigger blocks (`potential +0x3b8`, `from_potential +0x3a8`,
`third_party_potential +0x3b0`). The inline slots carry descriptor rows and install through the
same clause seam as `net.JobTitle` (`SetDefinitionClause`, `ClauseInstall.Replace`): the old children
are destroyed through their vtable slot 0, the vector is emptied and the managed clause becomes the
only child. A pointer slot with a parsed block keeps the block and clears its children the same way;
a null pointer allocates the handler's own 0x60 trigger block, runs its base ctor and installs the
managed clause inside it. The weighted blocks (`ai_will_do +0x608`, `default_selection +0x698`,
`third_party_score +0x728`, `ai_acceptance +0x7b8`) clear their old base-trigger children and 0x68
entries, then fill factor, trigger and entries through the shared `SetScoreBlock` code. `ai_will_do`
stores a float factor; the other three store an int. `DefaultSelection` also writes the law byte
`+0x921 = 1` exactly as the parser does, and `AiAcceptance` writes `YesThreshold` at block `+0x90`
(0 when not set) and `ShowMaybeForHuman` at `+0x94`: `true`/`false` writes 1/0, while null leaves
the existing `+0x94` byte (the engine ctor's or a parsed value) untouched.

On a new law the clauses install after the registry append. On an existing law only the clauses
supplied by the declaration are replaced; omitted members leave the parsed clause or weighted block
untouched. Pointer and weighted members are recorded through the native `SetLawClause` entry
(ABI 198) and applied after the content window; inline clauses use `SetDefinitionClause` (ABI 197)
and an explicit `net.DefinitionClause("law", name, "allow", ClauseInstall.Attach, ...)` can attach
instead of replace. `ai_will_revoke` and `ai_vassal_will_do` have no law field and are refused with
one line if reached.

### Succession voting definitions and weighted blocks

`net.SuccessionVoting("hearthlight_probe_voting", v => { ... })` records one definition in the
`succession_voting` registry (`DAT_1416674f0`): the A1 token-keyed registry whose vector is at
`+0x00/+0x08/+0x10`, hash count `+0x18`, bucket count `0x1ff` at `+0x1c` and bucket nodes at
`+0x20`; the object is `0x248` bytes (ctor `FUN_140a2dbe0`). The registry key is the **u32 token id
of the block name at object `+0x10`**, not a name string: the host interns the declared name with
`FUN_140c37d50` and finds it with `FUN_140a2e3a0`; a new object is built with the ctor's id and
inserted by prepending a 0x10-byte bucket node at `bucket[id % 0x1ff]` and pushing it into the
vector (no shared name-hash helper exists for this kind). The definition is never saved: only the
title's law selection is saved, so a C#-only voting name relies on the same interner/save rules as
an unregistered shipped name (`eldership_rules`, `byzantine_elective`, `hre_feudal_elective`).

| Member | Key | Meaning |
| --- | --- | --- |
| `CandidateVoteScore` | `candidate_vote_score` | `ScoreBlock?` embedded weighted block at `+0x18`; int factor at block `+0x88` (script units, default 1), base trigger `+0x28`, 0x68 entries `+0x10` |
| `ElectorSelection` | `elector_selection` | `ElectorSelection?` embedded weighted block subclass at `+0xa8` (keeps its vtable); same factor/trigger/entries, plus `MaxAmount` at block `+0x90` (object `+0x138`, default `0x7fffffff`) |
| `ElectorVoteStrength` | `elector_vote_strength` | `ScoreBlock?` embedded weighted block at `+0x140`; int factor at block `+0x88` |
| `ElectorStances` | `elector_stances` | `IList<ElectorStance>` over the vector at `+0x1d0` of owned 0xb8 stance objects (`Name` at `+0x90`, `Icon` at `+0xb0`, weighted block at `+0x00`) |
| `CandidateTrigger` | `candidate_trigger` | `Func<Character, bool>?` embedded trigger clause at `+0x1e8` (0x60, vtable `0x140ff2d40`); the voter is ROOT and the managed body reads the chain through the voter handle |

`ScoreBlock` carries `int Factor` (default 1), `Trigger` and `Modifier` (the shared
`EventTimeModifier` entries, raw int factor at entry `+0x60`); `ElectorSelection` adds
`int? MaxAmount`; `ElectorStance` adds `Name` and `Icon`.

**A name the registry already answers is written into.** A `net.SuccessionVoting` naming a shipped
definition (for example `feudal_elective`) skips the construct and insert and writes onto the
existing object. Its weighted blocks and `CandidateTrigger` are write-only (`null` on the
builder), and the one scalar descriptor row (`max_amount` at `+0x138`) is readable and prefilled
into the bag, but `SuccessionVoting` has no `MaxAmount` bag member to read it on the body - set
`ElectorSelection.MaxAmount` to write it.
Supplying a weighted block replaces that block wholesale: the old base-trigger
children and 0x68 entries are destroyed, then `SetScoreBlock` fills the int factor, base trigger
and entries (the block is inline and its vtable, including `elector_selection`'s subclass vtable,
is untouched); `MaxAmount` writes the plain int at `+0x138` only when supplied. Supplying a
non-empty `ElectorStances` list destroys the existing owned stance objects through vtable slot 0
with flag 1 and rebuilds the vector (a build failure leaves the old stances untouched). A supplied
`CandidateTrigger` goes through the clause seam in Replace mode; omitted members and an empty
stance list send nothing, so the parsed block, stances or trigger stay as loaded. A refused
declaration suppresses its own block, stance and clause changes.

The weighted blocks and stance list are recorded through the native
`SetSuccessionVotingBlock` (ABI 199) and `SetSuccessionVotingStances` (ABI 200) entries and applied
after the content window; `candidate_trigger` uses `SetDefinitionClause` (ABI 197), so
`net.DefinitionClause("succession_voting", name, "candidate_trigger", ClauseInstall.Attach, ...)`
attaches to the parsed body instead of replacing it. The registry schema is token-keyed and this
kind carries no `ModifierBlock`; `council_voting` is a separate kind and registry.

### Council position definitions and weighted blocks

`net.CouncilPosition("hearthlight_probe_position", p => { ... })` defines a `council_position` (the
five shipped definitions in `common/council_positions/*.txt`). The descriptor row is shape A1 on
the shared 0x50-byte registry manager `DAT_141665E38`: the positions hash/vector sit at manager
`+0x00` (registry root `rva:0x1665e38`, count `+0`, 0x1ff bucket count `+4`, buckets `+8`, vector
`+0x10/+0x18/+0x20`); the manager's second registry at `+0x28` is `council_voting`. The object is
`0x1b8` bytes (ctor `FUN_140407fd0`, id 8232), the script name is the `std::string` at `+0x10`, the
loader is `FUN_140408d00` (dir `0x32`), the name finder is `FUN_1401ac900` (id 4374), and there is
no finaliser and no save form.

| Member | Key | Meaning |
| --- | --- | --- |
| `Icon` | `icon` | `int` at `+0x50` (ctor default 1); the council UI icon |
| `MayRequestLawChange` | `may_request_law_change` | `bool` at `+0x54` (ctor default 1); gates council law-change requests |
| `Potential` | `potential` | `Func<Character, bool>?` pointer-stored trigger clause at `+0x58`; the parser lazily allocates a 0x60 trigger block (vtable `0x140ff2d40`) and the clause seam creates or reuses that block |
| `WarTarget` | `war_target` | `Func<Character, bool>?` pointer-stored trigger clause at `+0x180`; same 0x60 trigger block |
| `Selection` | `selection` | `ScoreBlock?` int-factor weighted block at `+0x60` (0x90 bytes, vtable `0x141004720`, factor at block `+0x88` default 1, base trigger at `+0x28`, entries at `+0x10`) |
| `DefaultSelection` | `default_selection` | `ScoreBlock?` int-factor weighted block at `+0xf0` (same layout, factor at object `+0x178`) |

The two pointer clauses and the two weighted blocks use the descriptor field offsets, not a
per-kind slot table: `Potential`/`WarTarget` go through `SetDefinitionClause` (ABI 197), which for
a `clause-trigger-pointer` field creates or reuses the 0x60 block at the field offset, validates the
`0x18e` class word and engine trigger vtable, and installs the managed child (Replace destroys the
old children first; Attach keeps them); `Selection`/`DefaultSelection` use the generic
`SetContentWeightedBlock` entry (ABI 204), which looks up the `weighted-block` descriptor row,
clears the block's old plugin-owned base-trigger children and 0x68 entries, and refills the int
factor, base trigger and entries through `SetScoreBlock` with `factorIsFloat=false`, leaving the
block vtable untouched. A field whose factor is a 32-bit float (like the `cb_type` worth blocks)
uses the parallel `SetContentWeightedBlockFloat` entry (ABI 205), which performs the same clear and
refill through `SetScoreBlock` with `factorIsFloat=true` and writes the float at `+0x88` instead of
a fixed-point int; the descriptor row type is the same `weighted-block` in both cases. All entries
apply after the content append window. Omitted members send nothing.

`VotingPatterns` (`voting_patterns`, `+0x188`) is the pointer vector of resolved `council_voting*`
objects from manager `+0x28`, written through the `council-voting-list` writer: each name resolves
through `FUN_1401AC900` on the carried `council_voting` registry and a missing name stores the
sentinel `DAT_141665E40`; the vector is replaced wholesale (matching the parser's resize-and-fill).
The parser's default-arm keyed override map (`+0x1a0`) is still **refused one line** and a
declaration key that is not one of the descriptor fields is refused as an override-map key.

**A name the registry already answers is written into.** The engine's own duplicate parse writes
into the existing object (`0x140408d00#L283-L341`), so a `net.CouncilPosition` naming a shipped
position (for example `loyalist`) skips construct and insert and writes only what the builder sets:
`Icon` and `MayRequestLawChange` are readable and prefilled, so only changed values are sent; the
pointer clauses and weighted blocks are write-only, so a supplied clause or block replaces that
field's block and omitted ones stay as parsed. No finaliser runs and the loader's
missing-localisation post-pass is warning-only (nothing to reproduce); the ctor resolves the
display string at `+0x30` from localisation at construction.

### Council voting definitions and the trigger map

`net.CouncilVoting("hearthlight_probe_pattern", v => { ... })` defines a `council_voting` pattern
(19 shipped definitions in `common/council_voting/*.txt`). It is **shape A1 on the second pair of
the shared 0x50 manager `DAT_141665E38`**: the positions occupy the first pair (`+0x00/+0x10`) and
`council_voting` is the second pair (registry root `rva:0x1665e38` indirect, **`add=0x28`**, hash at
manager `+0x28` count `+0`/bucket count `0x1ff` `+4`/buckets `+8`, vector
`+0x38/+0x40/+0x48`). Loader `FUN_140409450` (id 8247, W3, dir `0x33`), block parser
`FUN_1404078e0` (id 8227), hash insert `FUN_1401ac860` (id 4373), push `FUN_1400b21e0` (id 2710),
name finder `FUN_1401ac900` (id 4374) on manager `+0x28`, no finaliser, no save. **There is no ctor
function**: the loader builds the `0x60`-byte object inline (`0x140409450#L252-L311`) and
`ContentConstruct` replicates it: vtable `0x1410292D0`, class word `0x18E` at `+0x08`, name
`std::string` at `+0x10`, `icon` default 1 at `+0x30`, `pattern_type` default 3 at `+0x34`, zero
pointer vector `+0x38/+0x40/+0x48`, null `+0x50`. The applier's `Bind` accepts the descriptor's
`ctor_id = 0` only for this kind; duplicate names merge into the existing object like the loader.

| Member | Key | Meaning |
| --- | --- | --- |
| `Icon` | `icon` | `int` at `+0x30` (default 1, token `0xb3`) |
| `PatternType` | `pattern_type` | `PatternType` enum `for` 0 / `against` 1 / `abstain` 2 at `+0x34` (default 3 unset; token `0x330a`) |
| `Triggers` | `<block key>` | `IList<CouncilVotingTrigger>`: each entry has a `Name` (block key) and a `Trigger` delegate. A block key is interned (`FUN_140C37D50`) into a 0x70 wrapper (vtable `0x1410292C8`, key token at `+0x08`, inline trigger at `+0x10` vtable `0x140FF2D40`); the key `default` (token `0x2D9F`) is stored at object `+0x50` and every other key is appended to the pointer vector at `+0x38`. |

The trigger map is a new `trigger-map` field type (`Ck2NetValueType::TriggerMap`): the descriptor
row is `triggers` at `+0x38` and the writer refuses it in the scalar field bag. In C# each
`Triggers` entry is sent through the definition clause seam as field `triggers.<key>` in Replace
mode; `ApplyPendingDefinitionClauses` maps that prefix to the trigger-map row, builds or reuses the
matching 0x70 wrapper and installs the managed trigger child through the shared embedded-trigger
installer. Existing keys not named in the list are left alone (per-key overwrite/append, not a
wholesale map clear). A name the registry already answers writes `Icon`/`PatternType` into the
existing object and installs only the supplied trigger keys; there is no `Order` and no save form.
The wrappers' triggers are evaluated by the engine's council voting code, which was not traced in
the findings; the `Trigger` delegate receives the voter handle.

### Casus belli (cb_type) definitions and float weighted blocks

`net.CbType("hearthlight_probe_cb", cb => { ... })` defines a `cb_type` (the 107 shipped
definitions in `common/cb_types/*.txt`). The descriptor row is shape A1 on the 0xb0-byte heap
manager behind `DAT_141665d90`: name hash at `+0x00` (`0x1ff` buckets), main vector at
`+0x10/+0x18/+0x20`, the extra `is_permanent` vector at `+0x28/+0x30/+0x38` and 14 cached
pointers at `+0x40..+0xa8`; the object is `0xcd8` bytes (ctor `FUN_1401a9de0`, id 4361), the
script name is the `std::string` at `+0x10`, the loader is `FUN_1401abec0` (dir `0x20`, W4 task
`LoadCBsTask`), the name finder is `FUN_1401ac900` (id 4374), the hash insert is
`FUN_1401ac860` (id 4373), and there is no finaliser and no observed save form.

The object embeds **5 trigger clauses** (`+0x80/+0xe0/+0x140/+0x1a0/+0x200`, 0x60, vtable
`0x140ff2d40`), **18 effect blocks** (`+0x260..+0x8c0`, 0x60, vtable `0x14103e330`) and **5
float-factor weighted blocks** (`+0x920/+0x9b0/+0xa40/+0xad0/+0xc40`, 0x90, vtable `0x141072238`,
factor at block `+0x88` default `1.0f`). The scalar/bool fields sit at `+0xbb0..+0xcd4`; costs and
multipliers (`piety_cost`, `prestige_cost`, `battle_warscore_mult`, the two ticking multipliers,
`infamy_modifier`) are engine thousandths (script units via `ScriptUnits`). The display
localisation key is the script `name` key at `+0x60` (`TitleKey`); `Title`/`Description` read that
key when set and fall back to the block name. The 32 plain bools and 15 ints/enums are bag
properties; the `check_de_jure_tier` enum is `CbDeJureTier` (`none` 0, `baron` 1, `count` 2,
`duke` 3, `king` 4, `emperor` 5; parser mapping `0x140A4E9D0`).

| Member | Key | Meaning |
| --- | --- | --- |
| `TitleKey` | `name` | `string` localisation key at `+0x60` (parser case 0x1b); C# `Name` is the block identity |
| `Sprite` | `sprite` | `int` at `+0x38` (parser case 0x3d); `Sprite`/`sprite` is the shipped key |
| `TruceDays` | `truce_days` | `int` at `+0x3c` |
| `WarName` | `war_name` | loc-key at `+0x40` |
| `DiploViewRegion` | `diplo_view_region` | loc-key at `+0xc18` |
| `IsPermanent` | `is_permanent` | create-only bool at `+0xbb0`: the loader pushes the object into the manager's `+0x28` vector |
| `IsRevoltCb` | `is_revolt_cb` | create-only bool at `+0xbb4`: feeds the cached `+0x40`/`+0x48` pointer split with `CanCallVassals` |
| `CanCallVassals` | `can_call_vassals` | create-only bool at `+0xbc8` |
| `IsValid`, `IsValidTitle`, `CanUse`, `CanUseGui`, `CanUseTitle` | `is_valid`, `is_valid_title`, `can_use`, `can_use_gui`, `can_use_title` | `Func<Character, bool>?` embedded trigger clauses at `+0x80/+0xe0/+0x140/+0x1a0/+0x200` |
| `OnAdd` ... `OnInvalidationPosttitle` | eighteen `on_*` keys | `Action<Character>?` embedded effect blocks at `+0x260..+0x8c0` |
| `AttackerAiVictoryWorth`, `AttackerAiDefeatWorth`, `DefenderAiVictoryWorth`, `DefenderAiDefeatWorth`, `AiWillDo` | the five worth keys | `FloatScoreBlock?` float-factor weighted blocks at `+0x920/+0x9b0/+0xa40/+0xad0/+0xc40` |

The clauses install through `SetDefinitionClause` (ABI 197) in Replace mode after the content
window; the weighted blocks use `SetContentWeightedBlockFloat` (ABI 205), which clears the old
plugin-owned base trigger and entries and writes the 32-bit float factor at `+0x88` plus the base
trigger and 0x68-byte entries through `SetScoreBlock` with `factorIsFloat=true`. The generic
`weighted-block` descriptor row carries the offset; omitted members send nothing and leave the
parsed clause or block alone. `FloatScoreBlock` carries `float Factor` (default 1.0), `Trigger` and
`Modifier` (the shared `EventTimeModifier` entries). `third_party_portrait` is a sub-object
(`+0xb60`) with no writer in this build and is not a field: a declaration naming it is refused one
line. `threatening` is accepted and discarded by the parser and the `attacker_can_call_allies`
alias writes `can_call_allies`; neither is a field row.

**A name the registry already answers is written into.** A `net.CbType` naming a shipped casus
belli (for example `claim`) skips construct and insert and writes only what the builder sets; the
readable scalar/string fields are prefilled, so only changed values are sent. `is_permanent`,
`is_revolt_cb` and `can_call_vassals` are create-only: setting one on an existing cb is refused one
line because the `+0x28` vector and the cached pointer split are not rebuilt. The ctor-derived name
flags (`claim`, `other_claim`, `invasion`, `depose_liege`, `embargo_cb`, `viking_invasion`,
`cb_install_khan`, ...) are not field rows. On a new object the applier hand-writes the loader's
post-insert fan-out (`ContentAfterInsertCbType`, called once from `ContentAfterInsert` for new
objects only): `is_permanent` pushes into manager `+0x28`, and the flags write the cached pointers
at `+0x40..+0xa8` (`+0x40`/`+0x48` revolt cb split, `+0x50` bid_for_independence, `+0x58`
cb_faction_independence, `+0x60` depose_liege, `+0x68` claim, `+0x70` other_claim, `+0x78`
claim_on_liege, `+0x80` other_claim_on_liege, `+0x88` invasion, `+0x90` tribal_invasion, `+0x98`
embargo_cb, `+0xa0` viking_invasion, `+0xa8` cb_install_khan). The modify-existing path never
re-runs the fan-out; the cached pointer keeps the shipped object.

The census key-token-map syntax family (`FUN_1400d38a0`) was one token id ahead of the parser arms:
`name` is token 27 (0x1b) and `sprite` is token 61 (0x3d), so the census rows (and the cb_type
`File`/`Sprites` members) are corrected to the shipped key names. `third_party_portrait` and the
`on_*` effect execution paths, the `sprite`/`sort_priority` readers and the cb save form are open
(see the `cb_types`/`mercenaries` finding): a script `casus_belli` integer resolves a **vector
index**, so a save that stores an index would make append order observable; no save sample has a cb
instance yet.

### Mercenary definitions

`net.Mercenary("hearthlight_probe_merc", m => { ... })` defines a `mercenary` (the 107 shipped
definitions in `common/mercenaries/00_mercenaries.txt`). The descriptor row is shape A1 on the
0x28-byte heap manager behind `DAT_141666d38` (name hash at `+0x00`, 0x1ff buckets, main vector at
`+0x10/+0x18/+0x20`; the census called it A2 vector-only but the hash is real); the object is
`0x80` bytes (ctor `FUN_14082f990`, id 14899), the script name is the `std::string` at `+0x10`
(and the identity: `Name`), the loader is `FUN_140830620` (dir `0x22`, W3 direct call), the hash
insert is `FUN_140831770` (id 14912), the name finder is `FUN_140431cc0` (id 8446), the sentinel
`DAT_141666d40` is vector index 0 (not hash-inserted), and there is no finaliser, no fan-out and
no observed save form.

| Member | Key | Meaning |
| --- | --- | --- |
| `LevySize` | `levy_size` | `double` at `+0x38`, script units (stored x1000); also mutated at runtime by the engine |
| `LightInfantry`, `HeavyInfantry`, `Pikemen`, `LightCavalry`, `Knights`, `Archers` | the six unit keys | `double`, script units (stored x1000) at `+0x3c/+0x40/+0x44/+0x48/+0x4c/+0x50` |
| `Galleys` | `galleys` | `double` at `+0x58`, script units (stored x1000) |
| `NumSubunits` | `num_subunits` | `int` at `+0x5c` (plain raw int, ctor default 3) |
| `SpecialTroop` | `special_troop` | `string` at `+0x60`: the special-troops registry name (finder `FUN_1401ac900` on `DAT_1416674c0`), resolved to the type pointer; create-only |
| `SpecialTroopCount` | `special_troop_count` | `double` at `+0x54`, script units (stored x1000); create-only |

The unit counts and `levy_size` are thousandths: the C# properties are script units (via
`ScriptUnits`), so `m.Pikemen = 500` records `500000`. The engine parser's special-troop default
arm takes an arbitrary special-troop registry key whose value is its count; this build carries
that one slot as the `SpecialTroop` name (resolved through the registry, refused one line if the
name misses) plus `SpecialTroopCount` (a block with two special-troop keys keeps only the last).
Both special-troop rows are create-only: a declaration setting either on an existing mercenary
is refused one line because the slot is not re-resolved. The unknown `father` token
(`0x2725`) is a runtime/legacy link and is not a field.

**A name the registry already answers is written into.** A `net.Mercenary` naming a shipped
mercenary (for example `papal_guard_composition`) skips construct and insert and writes only what
the builder sets; the readable composition fields are prefilled, and the create-only special-troop
rows are refused if set. The runtime links at `+0x68..+0x78` (title pointer, id pair and the
engine-managed `+0x78`) and the identity name are never written. Appended objects continue above
the shipped vector; runtime band objects share the registry and are not carried as fields.

### Government definitions

`net.Government("hearthlight_probe_gov", GovernmentSection.Feudal, g => { ... })` defines a
`government` (the 12 shipped definitions in five section blocks under `common/governments`; the
five files are the sections, not five definitions). The descriptor row is shape A1 on the shared
0x328-byte decision manager `DAT_14176DAD8` (getter `FUN_14046AB90`, ctor `FUN_14046ABF0`), with
the government pair at manager `+0x240` hash and `+0x250` vector; the loader is `FUN_14046BE80`
(dir index `0x24`, W3 direct call `0x14046B930`), the object is `0x1978` bytes (the 0x940
decision/law base plus a government extension; ctor `FUN_1407AE330`, id 14070), the hash insert is
`FUN_14017C680` (id 4121) and the push `FUN_1400B21E0` (id 2710), the finder is `FUN_14017C760`
(id 4122, `add=0x240`, name at `+0x368`), the save form is the name (`gov=<name>`), and there is
no finaliser and no after-insert fan-out.

The ctor takes five section booleans packed into `0x196c` bits 0..4, which the generic 3-argument
constructor call cannot pass: `ContentConstruct` has a government wrapper that maps the five
`fields.csv` ctor fields (`feudal`, `republic`, `theocracy`, `tribal`, `nomadic`) to the ctor
call, zero-initialises the object first (the ctor's `+0x1971` partial-byte default otherwise reads
heap bits) and then links the default law group with `FUN_1404650A0(obj, DAT_141665E70)` the way the
loader does.

`Government.Section` (`GovernmentSection`: `Feudal`, `Republic`, `Theocracy`, `Tribal`, `Nomad`)
sets the five flags; a new government with no section defaults to feudal. The section flags are
create-only: a declaration naming an existing government with a section flag is refused one line
and the object is written in place instead. `net.Government(name, body)` takes the section through
`Section` (or the `net.Government(name, section, body)` overload) and the builder is prefilled
from the existing object's readable fields.

| Member | Key | Meaning |
| --- | --- | --- |
| `Section` | `feudal`, `republic`, `theocracy`, `tribal`, `nomadic` | the five ctor flags; one ctor section bit of `0x196c` |
| `FrameSuffix`, `TitlePrefix` | `frame_suffix`, `title_prefix` | `string` at `+0x18e8`/`+0x1908` |
| `Aggression`, `MaxLiegeLevy`, `MaxLiegeTax` | the three ints | `double` in script units (stored x1000) at `+0x193c`, `+0x1934`, `+0x1938` |
| `MaxConsorts`, `CommanderLimit`, `CapitalMoveDelay` | the three ints | `int` at `+0x1928`, `+0x192c`, `+0x1930` |
| `DemesneSize`, `VassalLimit` | `demesne_size`, `vassal_limit` | the inherited base `int` at `+0x908`, `+0x90c` |
| 40 bool flags | `merchant_republic`, `allow_looting`, `can_build_forts`, `can_grant_kingdoms_and_empires_to_other_government`, ... | bit-packed in `0x196c..0x1971`; written by the read-modify-write `bit-flag` writer (never a whole byte); `can_grant_kingdoms_and_empires_to_other_government` defaults 1 |
| `CanBuildHoldings` | `can_build_holdings` | alias that writes four bits together: `0x196e` bits 6/7 and `0x196f` bits 0/1 |
| `PreferredHoldings`, `AllowedHoldings*`, `BuildsWithPrestige`, `BuildsWithPiety` | the seven keys | `IList<string>` of holding-type names; each name is interned and mapped through `FUN_1409FA640` (0..9) into the int vector at `+0x940..+0x9d0` |
| `FreeRevokeOnTiers*` | the four keys | `IList<string>` of tier names; mapped through `FUN_140A4E9D0` (baron..emperor = 1..5) into `+0xc28..+0xc70` |
| 12 string lists | `accepts_liege_governments*`, `free_revoke_on_governments*`, `ignore_in_vassal_limit_calculation`, `vassal_call_to_arms`, `no_vassal_tax`, `forced_contract` | `IList<string>` (engine-string-list) at `+0xb08..+0xc10`; free-text names not validated at parse |
| `UnitModifier`, `UnitHomeModifier`, `CharacterModifier` | `unit_modifier.`, `unit_home_modifier.`, `character_modifier.` prefixes | hand `ModifierBlock` members for the three embedded 0x420 blocks at `+0xc88`, `+0x10a8`, `+0x14c8`; the base `Modifiers` block is the inherited 0x940 block at `+0` |
| `Potential`, `FromPotential`, `ThirdPartyPotential` | the three keys | inherited base pointer-stored trigger clauses at `+0x3b8`, `+0x3a8`, `+0x3b0`; installed through `DefinitionClause` |
| `Allow`, `RevokeAllowed`, `ThirdPartyAllow`, `Effect`, `PassEffect`, `RevokeEffect` | the six keys | inherited base embedded trigger/effect clauses at `+0x428`, `+0x488`, `+0x3c8`, `+0x4e8`, `+0x548`, `+0x5a8`; installed through `DefinitionClause` |
| `OffmapPower` | `offmap_power` | `string` surface for the interned token at `+0x1968`; **refused first cut** (no name-to-token writer/prefill carried) |

`color` (a 0x28 sub-object at `+0x1940` whose key handler is not decompiled) and the inherited
`group` key are refused one line too. On an existing government the safe scalar, string, bit-flag,
list and modifier-block fields are written in place; the section bits, the loader-derived per-file
index `+0x8c8`, the base derived localisation strings `+0x850/+0x870`, the law-group link `+0x398`
and the base section bytes are never written. A new government joins the `+0x240` name hash and
`+0x250` vector after the shipped definitions and is found by the same `FUN_14017C760` lookup the
character/title government pointer path uses.

### Retinue subunit definitions

`net.RetinueSubunit("hearthlight_probe_ret", r => { ... })` defines a `retinue_subunit` (the 73
shipped definitions in `common/retinue_subunits/00_retinue_subunits.txt`). The descriptor row is
**shape A2**: a heap `std::vector<RetinueSubunit*>` behind `DAT_141667448` (0x18 bytes, begin/end/cap
at `+0/+8/+0x10`) with **no name hash**. The loader is `FUN_1409D2970` (id 17107, W4, dir index
`0x1e`), the object is `0x4e0` bytes (ctor `FUN_1409D1AE0`, id 17095, name at `+0x10`), the insert
is the vector push `FUN_1400B21E0` (id 2710) and the finder is the linear name scan
`FUN_1409D2EB0` (id 17108) which compares the `std::string` at `+0x10` and returns the sentinel
`DAT_141667450` on a miss; the plugin's name check rejects that sentinel, so a miss is a null
pointer. The save form is the name (`retinue_type=<name>`, `save#L186726`); there is no finaliser
and no after-insert fan-out.

| Member | Key | Meaning |
| --- | --- | --- |
| `FirstType`, `SecondType` | `first_type`, `second_type` | `RetinueUnitType` enum at `+0x30`/`+0x34`: 0 light infantry, 1 heavy infantry, 2 pikemen, 3 light cavalry, 4 heavy cavalry, 5 archers, 6 special troops; the applier refuses a value outside 0..6 (the consumers index the unit-type table unchecked) |
| `FirstAmount`, `SecondAmount` | `first_amount`, `second_amount` | `int` at `+0x38`/`+0x3c`; unit creation multiplies them by 1000 |
| `HireCost`, `MaintenanceMultiplier` | `hire_cost`, `maintenance_multiplier` | `double` in script units, stored Q15 (`x32768`) at `+0x4c8`/`+0x4d0` through `FUN_140C34530` (the hire-cost reader shifts `>> 0xf`); `MaintenanceMultiplier = 0.75` records `24576`; the ctor defaults are `-DAT_1413D70F8`/`+DAT_1413D70F8` |
| `CostsPrestige`, `CostsPiety` | `costs_prestige`, `costs_piety` | `bool` flags sharing the int32 enum at `+0x4d8` (0 gold, 1 prestige, 2 piety): yes stores 1/2 through the `cost-flag` writer, no leaves the slot unchanged like the parser; both flags true in one declaration are refused (one enum slot) |
| `SpecialTroops` | `special_troops` | `string` special-troops registry name (`DAT_1416674C0`, finder `FUN_1401AC900`, sentinel `DAT_1416674B8`) resolved by the shared `special-troop-name` writer into the pointer at `+0x40`; **create-only** because the current name is not readable from the pointer |
| `Modifiers` | modifier keys (no prefix) | the embedded 0x420 `event_modifier` block at `+0x48` (has-value byte `+0x3d9`), carried by the `retinue_subunit` row in `kModifierBlockKinds` / `modifier-kinds.csv` with `blockOffset=0x48`; the ctor names it from the retinue name |
| `Potential` | `potential` | the embedded 0x60 trigger clause at `+0x468` (vtable `0x140FF2D40`); installed through `DefinitionClause` |

On an existing retinue the safe scalar, cost-enum, modifier-block and potential fields are written
in place (the linear scan finds it by name and no construct or insert runs); `special_troops` is
create-only, the identity name, vtable/class and the ctor-built block headers are never written.
A declaration naming both cost flags refuses one line, and an unplaced modifier key is one warning
line (recorded in the bag, not written). A new retinue is pushed onto the `DAT_141667448` vector
after the shipped definitions and is visible to the same linear scan immediately. Live checks still
to run: the fixed-point unit of the int64 costs (Q5; script-unit `double` assumes Q15, the shared
helper's decimal and integer path) and unit creation/upkeep through `create_retinue`.

### Wonder and wonder_upgrade definitions

`net.Wonder("hearthlight_probe_wonder", w => { ... })` and `net.WonderUpgrade("hearthlight_probe_upgrade", u => { ... })` define the two
`common/wonders` / `common/wonder_upgrades` kinds (32 and 163 shipped definitions). Both descriptor rows are **shape A3**:
a database object's plain vector at `+0x30/+0x38/+0x40` (no name hash), a reversed ctor `(object, ordinal, name)`
(`$ordinal,$name`), and no engine finder function in the corpus: `find=linear-scan` is a plugin-side walk of the
registry vector comparing the `std::string` at `+0x10`, so both modify-existing lookups and the content manifest work
without an engine finder id. The save form of both is **name** (`type="wonder_…"` / `upgrade_…`), so neither carries
`Order`; the ctor ordinal `+0x08` is the vector slot only. `wonder` declares `requires=wonder_upgrades` so the applier
applies upgrades before wonders and `available_upgrades` names resolve against the appended upgrades; a new object is
pushed at the vector end. `wonder_upgrade` registers the two named 0x398 modifier blocks at `+0x218`/`+0x5b0`
(`LocalModifier`/`OwnerModifier`, keys `local_modifier.<slot>`/`owner_modifier.<slot>`) and the int-factor weighted
block `AiWillDo` at `+0x170` (base trigger `+0x28`, factor `+0x88` default 1).

| Member | Key | Meaning |
| --- | --- | --- |
| `Wonder.Picture`, `Wonder.Model` | `picture`, `model` | `std::string` at `+0xd0`/`+0xf0` (model ctor default `wonder_generic`) |
| `Wonder.IsInWater`, `AllowCoastal`, `AllowConstruction`, `ShowModel` | the four spellings | flag bytes at `+0x219/+0x218/+0x21a/+0x21b` (defaults 0/0/1/1) |
| `Wonder.DefaultPictureStage` | `default_picture_stage` | int at `+0x21c`; the engine stores script value **+1** (ctor default 4 means script 3) and the writer applies the offset; the prefill read reports the stored value (limit) |
| `Wonder.Potential`, `Wonder.Active` | `potential`, `active` | embedded 0x60 trigger clauses at `+0x58`/`+0x128`, installed through `DefinitionClause` |
| `Wonder.Flags` | `flags` | **create-only** int-token list at `+0x110` (interned ids, deduplicated; collection data `+0x118`, cap `+0x120`, count `+0x124`) |
| `Wonder.AvailableUpgrades` | `available_upgrades` | **create-only** `wonder_upgrade*` collection at `+0xb8`; names resolve against `DAT_14185a708` (a miss stores sentinel `DAT_14185a830`) |
| `WonderUpgrade.Picture`, `BuildTime`, `GoldCostFlat`, `GoldCostTicking`, `ShowInHistory` | the five keys | string `+0x948`, int `+0x40`, milli ints `+0x44`/`+0x48` (`double` script units x1000), bool `+0x968` default 1 |
| `WonderUpgrade.Allow`, `Potential`, `Active` | `allow`, `potential`, `active` | embedded 0x60 trigger clauses at `+0x50`/`+0xb0`/`+0x110`, installed through `DefinitionClause` |
| `WonderUpgrade.AiWillDo` | `ai_will_do` | int-factor weighted block at `+0x170` (`ScoreBlock?`); supplied blocks replace the parsed block wholesale |
| `WonderUpgrade.Flags` | `flags` | **create-only** int-token list at `+0x200` |
| `WonderUpgrade.LocalModifier`, `OwnerModifier` | `local_modifier.<slot>`, `owner_modifier.<slot>` | the two embedded 0x398 modifier blocks at `+0x218`/`+0x5b0` (same vocabulary as government/religion blocks); bare keys route to the first block at `+0x218` |

On an existing wonder/upgrade the read/write fields and clauses are written in place (the linear scan finds the
object and no construct or insert runs); `flags` and `available_upgrades` are create-only and refused one line when
named on an existing definition. `wonder` `stage` (nested 0x7d0 sub-objects whose key handler `0x140BF75A0` has no
decompiled body) and `background_overrides` (custom 0x40 map at `+0x220`) are **refused first cut** with one line each;
the descriptor keeps their rows (`stage-list`, `string-map`) for the audit. The stage type is not a content kind; its
base row exists only for the `modifier-kinds.csv` evidence of its two modifier blocks at `+0x10`/`+0x3a8`.

### Trade route and offmap power/policy/status definitions

`net.TradeRoute("hearthlight_probe_trade_route", r => { ... })` defines a `common/trade_routes` definition (2 shipped): **shape A1**, registry `DAT_141667538` with name hash at `+0x10/+0x14/+0x18` and vector at `+0x20/+0x28/+0x30`, ctor `FUN_140A9ECE0` (id 18351), loader `FUN_140AA0E80` (id 18373, W1), identity name at `+0x18`, insert `FUN_140AA1A60` (id 18381, keyed on `registry+0x10`) then push, find `FUN_140AA1B20` (id 18382, on `registry+0x10`), save none. The 0x880 object stores `wealth`/`wealth_change`/`multiplier` x1000 (`Wealth`/`WealthChange`/`Multiplier` are `double` script units via `ScriptUnits`), the 0x398 `Modifiers` block at `+0x50` (the second block at `+0x3e8` has no key or reader), the create-only province-id int vector `Start` at `+0x798` (written through the int-list writer) and the embedded `TradePostDisplayTrigger` clause at `+0x818`. `Path` (repeated `path = { province ids }` 0x30-byte int-vector blocks at `+0x780`) is create-only and refused first cut. On an existing route the milli scalars, modifier block and clause write in place; `start` and `path` refuse create-only.

`net.OffmapPower("offmap_china", p => { ... })` modifies a shipped `common/offmap_powers` definition (1 shipped, `offmap_china`; **offmap_power is modify-only, a new power name is refused at Configure with one line naming the missing engine post-startup registration and the empty `temple_names` vector at `+0x468` that crashes at load**): **shape A2** bare vector `DAT_141667380` (loader `FUN_1408A1E70` id 15561, W3), ctor `FUN_1408A06C0` (id 15554) taking the interned block-name token id (`$id`, object `+0x20`), so the block key is the identity and the script `name` at `+0x28` is the display/localisation key (`DisplayName`, also `Title`). `find=token-scan` calls `FUN_1408A2500` (id 15563) with two arguments (`registry, id`); the product TokenSearch passes a third validity flag that function does not take, and the sentinel `DAT_14185A6D8` it answers on a miss is rejected as null so a new definition is not mistaken for an existing one. The bag carries `DisplayName`, `WindowName`, `ButtonName`, `CurrencyName`, `HolderTitle`, `GovernorTitle`, `Government`, `Sound`, `CurrencyGain`/`NonAggressionModifier` (interned token ids), `BeginningOfHistory` (date string parsed by `FUN_140622EE0` into `+0x4a8`), `Tier` (u32 enum, default 5), `CurrencyBelowZero` and `CurrencyResetOnDynastyChange`; the hand members are `Policies` and `Statuses` (create-only int-token vectors at `+0x2b8`/`+0x2d0`) and the four clauses `DiplomaticRange`, `TributeDecisionsTrigger`, `BoonDecisionsTrigger` and `DisplayTrigger` (embedded trigger blocks at `+0x2e8/+0x348/+0x3a8/+0x408`). The nested `holder_succession`, `temple_names`, `icon_triggers`, `buttons`, `monthly_currency_gain` and the `coa_religion` pointer are create-only and refused first cut. Save form name (`type="offmap_china"`, `save#L2878793`). After insert, `ContentAfterInsertOffmapPower` re-runs the engine's title pass (id 15558, resolving `+0x10/+0x18`) and government pass (id 15562, resolving `+0x488`) over the registry when their ids resolve; otherwise the pointers stay at the engine sentinels. On an existing power the strings, bools, tier, token ids and clauses write in place; `policies`/`statuses` and the refused nested lists refuse create-only; the identity token `+0x20` and the resolved pointers are never written as fields. A new power is refused at Configure before anything is constructed or inserted: the engine has no post-startup registration for a new offmap power (the startup loader `FUN_1408A1E70` builds the power and token objects before the token-object table exists; inserting a post-startup power leaves it with no token object and the offmap-ruler naming path `FUN_14089C8A0` dereferences its empty `temple_names` vector at `+0x468` and crashes on load).

`net.OffmapPolicy("hearthlight_probe_policy", p => { ... })` and `net.OffmapStatus("hearthlight_probe_status", s => { ... })` define `common/offmap_powers/policies` (3 shipped: `china_open`, `china_isolationist`, `china_expansionist`; the census count 9 is corrected to 3) and `.../statuses` (8 shipped). Both are **shape A1**: registry `DAT_14185A8C0` (policy, loader `FUN_14038DE10` id 7420, dir `0x41`) or `DAT_14185A8C8` (status, loader `FUN_14038E480` id 7423, dir `0x42`) with vector `+0/+8/+0x10` and name hash `+0x18/+0x1c/+0x20`; the shared 0x440 event-modifier ctor `FUN_1408700E0` (id 15264) builds the 0x420 block at `+0`, `ContentConstruct` applies the loader tail (flags vector zeroed, `+0x438 = 1`, vtable `0x14101fa98`), insert is `FUN_14017C680` (id 4121) then push, find is `FUN_14017C760` (id 4122), name at `+0x368`. `Frame` is the raw int at `+0x438` (default 1), `StaticModifierCap` the int at `+0x418` (default -1), `Flags` the int-token vector at `+0x420` (hand member; safe on existing, appends missing tokens), `IsVisible` the `+0x3b8` clause, and `Modifiers` the shared block at `+0` (already in `kModifierBlockKinds`). Save form name (`cur_policy`/`cur_status` strings). On an existing policy/status the safe fields and block write in place; the identity name/description at `+0x368/+0x398` are never rewritten.

### Artifact and bloodline definitions

`net.Artifact("hearthlight_probe_artifact", a => { ... })` defines a `common/artifacts` definition (416 shipped; the two `slots = { ... }` blocks are settings, not artifacts) and `net.Bloodline("hearthlight_probe_bloodline", b => { ... })` defines a `common/bloodlines` definition (247 shipped). Both are **shape A1** on a heap registry with the vector at `+0` and the **name hash at `+0x18`** (`DAT_141665D78` artifact: loader `FUN_14017BC00` id 4109, dir `0x3c`, W3, 0x68-byte registry whose `+0x28` holds the slots settings object; `DAT_141665D80` bloodline: loader `FUN_1401843B0` id 4203, dir `0x46`, W3, 0x28 bytes). Insert is `FUN_14017C680` (id 4121) then push `FUN_1400B21E0` (id 2710), find is `FUN_14017C760` (id 4122) on `registry+0x18`, name at `+0x368`, no finaliser. Both use the shared named block ctor `FUN_1408700E0` (id 15264; builds the 0x420 modifier block at `+0`, name `+0x368`, desc `+0x398`, `is_visible` clause `+0x3b8`, int `-1` at `+0x418`), and `ContentConstruct` applies the kind's loader defaults: artifact `0x480` object (vtable `0x141004F60`, active/allowed_gift pointers `+0x420/+0x428` zero, quality `+0x430`, flags int-token vector `+0x438`, indestructible/stacking/history bytes `+0x450/+0x451/+0x452` = 0/1/1, picture string `+0x458`, slot token `+0x478` default `0x18e`); bloodline `0x4c0` object (vtable `0x141005678`, flags vector `+0x420`, picture string `+0x438` default `GFX_bloodlines_placeholder_symbol`, stacking/allow_bastards/matrilineal_override `+0x458/+0x459/+0x45a` = 1/0/1, inheritance enum `+0x45c` = 0, active inline trigger `+0x460` built with `FUN_140AB6390` id 18599 and vtable `0x140FF2D40`). Artifact fields: `Picture`, `Quality`, `StaticModifierCap`, `Slot` (token id string through the `token-id-string` writer), `Stacking`, `History`, `Indestructible`; hand members `Flags` (create-only int-token list), `IsVisible` (`+0x3b8`), `Active` (`+0x420` pointer clause) and `AllowedGift` (`+0x428` pointer clause); `Modifiers` is the shared block. Bloodline fields: `Picture`, `Stacking`, `AllowBastards`, `MatrilinealOverride`, `Inheritance` (enum `BloodlineInheritance`: all_descendants 0, matrilineal 1, patrilineal 2, no_inheritance 3); hand members `Flags` (create-only int-token list) and `Active` (`+0x460`); `Modifiers` is the shared block. Save form is **name**: instances reference the definition with `type="<name>"` and `new_artifact=`/`artifact=`/`bloodline=`/`new_bloodline=` are saved-scope links to runtime instance world ids, so there is no ordinal and no `Order`. On an existing artifact/bloodline the scalars, modifier block and clauses write in place; `Flags` refuses create-only; the identity name/description are never rewritten. The artifact `slots` settings block is not an artifact and is not expressible through this kind (a `Slot` must name an existing slot token); `key` (a name alias the parser routes through `FUN_140870910`) is not carried.

### Objective and execution_method definitions

`net.Objective("hearthlight_probe_objective", o => { ... })` defines a `common/objectives` definition (90 shipped) and `net.ExecutionMethod("hearthlight_probe_method", m => { ... })` appends a `common/execution_methods` definition (35 shipped). Both are carried in `kinds.csv`/`fields.csv` and `ICk2Net`.

**Objective is shape C** behind the lazy 0xa0 manager `DAT_14176C2B0` (getter `FUN_1403699B0` id 7070, ctor `FUN_140369A30` id 7071), which holds four `{hash 0x28, vector 0x18}` pairs: `+0x00` Ambition, `+0x28` Plot, `+0x50` Faction and `+0x78` Focus. Loader `FUN_14036BE20` (id 7075, dir `0x1d`, W3), ctor `FUN_140367250` (id 7050, `$name`, builds the shared 0x420 modifier block at `+0` plus the compound slots and weighted blocks), sentinel `FUN_1403698F0` (id 7068, `no_objective`) at index 0 of every vector, parser `FUN_1403690E0` (id 7067). The descriptor's registry offsets cover pair 0; the hand fan-out `ContentAfterInsertObjective` picks the pair from the **block-name prefix before `_`** (`plot`/`faction`/`focus`, else Ambition), inserts `FUN_14017C680` (id 4121) and pushes `FUN_1400B21E0` (id 2710) into that pair, sets the category flag (`+0x888` plot, `+0x889` faction, `+0x88a` focus, `+0x88b` ambition) and writes the per-category vector index as i32 at `+0x398`. `ContentFindName` applies the same prefix rule across the four pair hashes so a modify-existing declaration of a shipped plot/faction/focus/ambition objective writes into the existing object. The object is `0x8a8` bytes: shared modifier block at `+0`, `modifier_name` `+0x3a0`, `diplomacy_icon` `+0x3e0`, `type` enum `ObjectiveType` at `+0x400` (0..14 mapped by `FUN_140369010`: character, spouse, rivals, friends, children, siblings, liege_titles, vassal_titles, realm_titles, independent_titles, realm_characters, realm_characters_plus, independent_rulers, liege_titles_w_claimant, rep_trade_posts), three trait-id vectors `+0x408`/`+0x420`/`+0x438` (`PotentialTraits`/`GoodTraits`/`BadTraits`, create-only, writer `trait-list` resolves names through `FUN_140AAB200` and reads the id at trait `+0xe8c`), int-factor weighted blocks `chance` `+0x450` and `membership` `+0x4e0` (through `SetContentWeightedBlock`), pointer triggers `abort` `+0x570`/`potential` `+0x578`/`target_potential` `+0x580`, inline triggers `allow` `+0x588`/`allow_join` `+0x5e8`/`player_allow` `+0x648`/`success` `+0x6a8`/`society_plot` `+0x708`, inline effects `effect` `+0x768`/`abort_effect` `+0x7c8`/`creation_effect` `+0x828`, twelve plot/focus bools `+0x88c..+0x8a0` (`intrigue_plot`, `vassal_intrigue_plot`, `military_plot`, `vassal_rank_plot`, `expectation_of_liege`, `murder_plot`, `exclusive`, `can_cancel` default 1, `ai_capital_kingdom_focus`, `rel_head_loyalist`, `cancel_on_leader_death`, `is_job_ambition`) and `warning_level` (milli, `+0x8a4`). Save is **ordinal** (`last_objective=<ordinal>` on the character record): `Order` is required on create and modify, and the loader fan-out rewrites `+0x398` to the category vector index. On an existing objective the safe scalars/strings, modifier block, weighted blocks and clauses write in place; the trait lists refuse create-only; the name/description, category flags and ordinal are never written. A name without a `plot_`/`faction_`/`focus_` prefix lands in Ambition.

**execution_method has no name identity.** It is shape A2: a plain `std::vector` at `&PTR_PTR_1413d6bf8 + 0x10/+0x18/+0x20` (rva `0x13d6bf8` direct), no name hash and no name field. Loader `FUN_140355DB0` (id 6933, W4, dir `0x37`), ctor `FUN_140354810` (id 6923, takes only the object), parser `FUN_1403564A0` (id 6935), no finder, no finaliser, no save; every shipped block is keyed `execution_method` (token `0x33d3`) and the key is not an identity. Object `0x168`: `death` token `+0x10` (`Death`, string through the `token-id-string` writer, default `0x2e5a` `death_execution`), inline trigger `+0x18` (`Trigger`), int-factor weighted block `weight_multiplier` `+0x78` (`WeightMultiplier`, factor at `+0x100` default 1, through `SetContentWeightedBlock`), inline effect `extra_effect` `+0x108` (`ExtraEffect`); no modifier block. `net.ExecutionMethod(name, body)` is **append-only**: the declaration `name` is only a mod-unique declaration key (never written to the object) that also lets the declaration's clause and weighted-block entries reach the new vector entry; `ContentFindName` returns the appended entry for that key and nothing else, so a declaration can never modify an existing method and a second declaration always appends a new vector entry. The two clauses and the weight block go through the same seam (`SetDefinitionClause` for `trigger`/`extra_effect`, `SetContentWeightedBlock` for `weight_multiplier`). `execution_method` is not in `kModifierBlockKinds`, so a modifier key is refused as `field '<x>' is not in the descriptor`.

### Holding type definitions (modify-only)

`net.HoldingType("tribal", h => { h.Trigger = me => ...; })` rewrites the trigger clause of one
of the **nine fixed** holding types (`castle`, `city`, `temple`, `trade_post`, `family_palace`,
`tribal`, `nomad`, `fort`, `hospital`; `game:common/holding_types/00_holding_types.txt#L1-L100`).
**A holding type cannot be added.** `DAT_1416674A0` is a pointer cell holding a fixed 9-pointer
array (`0x48` bytes) allocated once before parsing by `FUN_1409FFD70`; `FUN_1409FFDC0` builds the
nine `0x78` objects first (vtable `0x141020028`, class word `0x18E`, embedded `0x60` trigger
clause at `+0x10` with vtable `0x140FF2D40` built by `FUN_140AB6390`, slot index `+0x70`), then
maps nine interned block-name tokens (`0x29be` castle ... `0x33d5` hospital) to slots 0..8
through `FUN_140C37D50` + `FUN_1409FA640`; any other block name is parsed into a temporary `0x78`
object, freed and ignored (`0x1409FFDC0#L283-L321`). The trigger is evaluated live at
`0x1403F9BD0#L1256-L1268` and `0x1403FC880#L179-L191`; index 9 is the special none type
`DAT_14185A7C8`, not in the array.

| Member | Key | Meaning |
| --- | --- | --- |
| `Trigger` | `trigger` | the embedded trigger clause at `+0x10` (vtable `0x140FF2D40`, class word `0x18E`), installed through `DefinitionClause` |
| `TriggerInstall` | - | `ClauseInstall` mode: `Replace` by default (rewrites the slot's trigger); `Attach` keeps the parsed children and ANDs the managed body after them |

The descriptor row (`kinds.csv` `holding_type`) exists for the clause seam only: shape B,
`insert=slot`, `id_rule=slot_index`, `id_field=0x70`, registry `rva:0x16674a0;indirect=1` (the
cell holds the array; `0x1409FFD70#L10-L20`), `find=none`, one field row `trigger` at `+0x10`.
There is no finder and no append path: the applier refuses `insert=slot` (`slot insert is not
implemented in this build`) before any allocation, so a `DeclareContent` of `holding_type` builds
nothing. `net.HoldingType` sends no content declaration; it resolves the name with the token ->
slot lookup and records the clause install. A name that maps to slot 9 (or a null slot) is
refused one line (`... names no shipped holding type - a holding type cannot be added (the
fixed 9-slot array holds only the nine shipped types)`); nothing is installed and the nine
objects stay as parsed. A body with no `Trigger` sends nothing (it is not a declaration).

**Only `trigger` is carried.** The key handler `0x1409FFCE0` (vtable slot 4) has no decompiled
body (`vtable-classes.csv#L12386`); the shipped file sets only `trigger` and the object has no
other carried slot, so any other key is refused until the handler is decompiled.
`net.DefinitionClause("holding_type", name, "trigger", ClauseInstall.Attach/Replace, ...)` works
too (same seam and same name refusal). `holding_types` is not in the `/game/content` manifest:
the manifest lists append-window kinds and this one cannot be declared, so
`/game/content/holding_types` answers `400` unknown and a holding-type edit shows only as a
native log line. Live checks still to run: a modified `trigger` on one of the nine types (e.g.
`tribal`) observed through the build/barony UI (Q8/Q9).

### Installing a clause on an existing definition

`net.JobTitleClause("job_chancellor", JobTitleClauseField.Allow, ClauseInstall.Attach, me => ...)` installs a managed clause onto an existing job title. The cross-cutting form `net.DefinitionClause(kind, name, field, mode, body)` uses the same native seam (`SetDefinitionClause`) for any kind whose manifest carries an embedded compound clause field: building (`potential`, `trigger`), minor title (`allowed_to_hold`, `allowed_to_grant`, `gain_effect`, `lose_effect`), job title (`allow`, `dismiss_trigger`, `gain_effect`, `lose_effect`, `retire_effect`, `death_effect`), trait (`potential`), law (`allow`, `revoke_allowed`, `third_party_allow`, `effect`, `revoke_effect`, `pass_effect`), government (`potential`, `from_potential`, `third_party_potential` pointer-stored and `allow`, `revoke_allowed`, `third_party_allow`, `effect`, `pass_effect`, `revoke_effect` embedded), retinue_subunit (`potential`), wonder (`potential`, `active`), wonder_upgrade (`allow`, `potential`, `active`), trade_route (`trade_post_display_trigger`), offmap_power (`diplomatic_range`, `tribute_decisions_trigger`, `boon_decisions_trigger`, `display_trigger`), offmap_policy (`is_visible`), offmap_status (`is_visible`), artifact (`is_visible`, `active`, `allowed_gift`), bloodline (`active`), objective (`abort`, `potential`, `target_potential` pointer-stored and `allow`, `allow_join`, `player_allow`, `success`, `society_plot` trigger blocks with `effect`, `abort_effect`, `creation_effect` effect blocks), execution_method (`trigger`, `extra_effect`), holding_type (`trigger` - modify-only on one of the nine fixed slots), succession voting (`candidate_trigger`), council position (`potential`, `war_target` - pointer-stored fields, where the seam creates or reuses the 0x60 trigger block at the field offset instead of writing an embedded compound) and cb_type (`is_valid`, `is_valid_title`, `can_use`, `can_use_gui`, `can_use_title` and the eighteen `on_*` effect blocks). Any other kind or field is refused one line. Each call records a clause install at `Configure` and applies it after the content append window. A `net.Trait` body's `Potential` member goes through the same seam after its content declaration, with `PotentialInstall` choosing `Attach` or `Replace`.

| Mode | Trigger slot | Effect slot |
| --- | --- | --- |
| `ClauseInstall.Attach` | the original children stay and the managed predicate is ANDed after them | the original children run in order, then the managed effect |
| `ClauseInstall.Replace` | the original children are destroyed (each through its vtable slot 0 with flag 1), the vector is emptied, then the managed predicate is the only child | the original children are destroyed and the managed effect is the only child |

The target block is validated before it is touched: its class word at `+0x08` is 0x18E and its vtable is the engine trigger or effect clause class; a foreign block, an unknown field, a missing definition, an unknown mode or a body without state is one refusal line naming mod, kind, definition and field. `Replace` is destructive for the process lifetime: the parsed body is freed and no copy exists, so a later `Replace` overwrites the previous managed child. Attach is the safe default for a `net.JobTitle` body and for `net.JobTitleClause(..., ClauseInstall.Attach, ...)`.

### An opinion modifier definition and its opinion value

`net.OpinionModifier("library_pos", m => { m.Opinion = 5; })` appends to the opinion manager's opinion-modifier registry. Its one carried field is `Opinion` (`opinion`, `int`, script points); the engine's opinion total reads that value directly, so a definition appended this way is worth exactly what it declared. The engine's own handler also takes `authority` and the duration/flag keys (`months`/`years`, `inherit`, the four `*_reason` booleans, `crime`, `stacking`, `decay`, `obedient`, ...); none is a field row, so a declaration that names one is refused at the append like any other unlisted key - one line naming the field, and the whole `opinion_modifier` kind is refused, nothing appended. A definition continues above the highest shipped ordinal. On an existing modifier the builder reads the prefilled `Opinion`; untouched prefilled fields are not written back.

### A religion modifier definition: authority, duration and reason flags

`net.ReligionModifier("hearthlight_authority", m => { m.Authority = 5; m.Years = 2; m.PrisonReason = true; })` appends to the opinion manager's second registry, the name hash and vector at `DAT_141667390+0x268` (`+0x278`/`+0x280`; finder `FUN_1401AC900`, insert `FUN_1401AC860`, push `FUN_1400B21E0`). The 0x70-byte object is the shared modifier class (`FUN_1408B0CB0`): name `std::string` at `+0x10`, the loader's running ordinal at `+0x50` (the applier continues above the highest shipped ordinal, as for `opinion_modifier`), `opinion`/`authority` at `+0x54`, `months`/`years` at `+0x58` (`years` stores `value * 12`), and the reason/behaviour booleans at `+0x5c..+0x61` and `+0x65..+0x6f`. The 21 field rows carry both alias spellings: `opinion` and `months` are the width-4 rows, `authority` and `years` are width-0 aliases (`int32-alias` and `years-alias`). The ctor defaults are `months = -1` and `stacking = 1`; the name-hardcoded bytes `+0x62..+0x64` (`opinion_royal_marriage`, `opinion_friend`, `opinion_rival`) are not fields. A religion modifier is not written to saves. The `religion_authority` effect (`0x1405648B0`) resolves the modifier name through `FUN_1401AC900` on the same registry and appends an authority entry to the scope religion's `+0x1998` list (`FUN_14099BCF0`). The loader caches the `deposed_antipope` pointer at manager `+0x238`; an appended modifier with that name does not update the cache. On an existing modifier the builder reads the prefilled `Opinion`/`Months`/flag fields and writes only what it sets; an unknown key is refused at the append with one line naming the field.

### An event modifier definition: an icon and the shared modifier block

`net.EventModifier("hearthlight_hearth_glow", m => { m.Icon = 1; m.Modifiers.MonthlyCharacterPrestige = 0.05f; })` appends to the event-modifier manager. The icon is a field of the entry (`int`, default -1); every stat key is a slot in the embedded `ModifierBlock`. `Ck2Net.Api.ModifierBlock` exposes the 191 built-in slots as typed properties (`ck2net/Api/Entities/ModifierBlock.g.cs`), the script-defined names on the string accessor, and every value in script units: `-0.1` is stored as `-100` (half away from zero). `b.Modifiers.MonthlyCharacterPiety = -0.1` records `(-0.1, monthly_character_piety)` in the bag and the applier writes the slot in the same window as every other field.

A definition's `Modifiers` is a write builder: it reads back only what the current builder set, and a block on an existing definition starts empty. `new ModifierBlock()` is a standalone value block not bound to a definition: typed slots and script-defined keys store the engine's x1000 ints (half away from zero, `ModifierBlock.ToMilliUnits`) and read back in script units through the typed properties, the string accessor, `Get(string)` and `TryGet(string, out float)`; `GetMilli(int slot)` and `TryGet(int slot, out int)` read the stored int at one of the `ModifierBlock.SlotCount` (191) built-in slots, and an unset slot reads 0; `CopyMilli(Span<int>)` copies every slot's stored int in slot order into a buffer that holds `SlotCount` ints. On a definition builder `GetMilli` and `CopyMilli` answer the milli value of what that builder recorded. The builder's recording semantics are unchanged.

The eighteen kinds with a modifier block are `artifact`, `bloodline`, `building`, `culture`, `event_modifier`, `government`, `job_action`, `law`, `objective`, `offmap_policy`, `offmap_status`, `retinue_subunit`, `society`, `trade_route`, `trait`, `triggered_modifier`, `wonder_upgrade` and `wonder_stage`; all but `society`, `triggered_modifier` and the nested `wonder_stage` are declarable through `ICk2Net` in this build. Their blocks sit at offset 0 except `job_action`'s embedded event_modifier at `+0x188` (has-value byte `+0x519`), `culture`'s embedded `character_modifier` at `+0x400` (has-value byte `+0x791`), `retinue_subunit`'s embedded modifier at `+0x48` (has-value byte `+0x3d9`), `trade_route`'s modifier at `+0x50` (its second block at `+0x3e8` is unkeyed and not carried), government's three named blocks at `+0xc88`/`+0x10a8`/`+0x14c8` (`UnitModifier`, `UnitHomeModifier`, `CharacterModifier`) and wonder_upgrade's two named blocks at `+0x218`/`+0x5b0` (`LocalModifier`, `OwnerModifier`); the per-kind block offset in the writer handles them. A declaration naming a definition the registry already answers writes its `Modifiers` block values onto that existing object too, leaving the slots it does not name as loaded. The vocabulary keys the Hearthlight definitions use (member and script key):

| Member | Key |
| --- | --- |
| `Modifiers.TechGrowthModifierMilitary` | `tech_growth_modifier_military` |
| `Modifiers.TechGrowthModifierEconomy` | `tech_growth_modifier_economy` |
| `Modifiers.TechGrowthModifierCulture` | `tech_growth_modifier_culture` |
| `Modifiers.MonthlyCharacterWealth` | `monthly_character_wealth` |
| `Modifiers.MonthlyCharacterPrestige` | `monthly_character_prestige` |
| `Modifiers.MonthlyCharacterPiety` | `monthly_character_piety` |
| `Modifiers.Martial` | `martial` |
| `Modifiers.Intrigue` | `intrigue` |
| `Modifiers.Diplomacy` | `diplomacy` |
| `Modifiers.Stewardship` | `stewardship` |
| `Modifiers.Learning` | `learning` |
| `Modifiers.Fertility` | `fertility` |
| `Modifiers.Health` | `health` |
| `Modifiers.DiseaseDefence` | `disease_defence` |

A key with no row in this build's table (say `ambitious_opinion`, a script-defined key) is one log line per (kind, key) naming the kind, the definition and the field, and is not written - never a guessed slot. The refusal is per key, not per declaration, so every other key of the definition is still written. A kind's own handler still wins over the block: a law's `vassal_opinion` stays the law's field.

**Modifying a shipped event modifier.** A declaration naming a definition the event-modifier manager already answers writes into that existing object in place - no construct, no insert, no second definition:

```csharp
net.EventModifier("student_of_strategy", m =>
{
    m.Icon = m.Icon + 1;        // reads the prefilled icon (default -1 when unset)
    m.Modifiers.Martial = 2f;   // named block slot writes onto the existing block
});
```

On an existing modifier `Icon` is prefilled and readable; the `Modifiers` block is write-only, so `m.Modifiers` starts empty and naming a slot merges that slot onto the existing block without clearing the others. Safe fields are every modifier-block key (the 191 built-in slots and the script-defined names) and `Icon` (`int` at `+0x340`, read from the object, no cache). Any other field name is refused: the kind's descriptor carries only `icon`, so `is_visible`, `static_modifier_cap` and a rename (`key`) fail with `field '<x>' is not in the descriptor` and the whole `event_modifier` kind is refused (nothing appended or written); there is no create-only field among the fields this kind carries. Values are not snapshotted: an applied character modifier is a small instance holding the definition pointer, and each character recalculation reads the definition's block slots from that pointer. `AddModifier` only marks the character dirty, so a block change reaches holders at their next recalculation, not inside the same call. In-place writes keep the engine's cached definition pointers (engine fields hold pointers to named modifiers, e.g. the static `very_easy_player` entry) valid, and the name at `+0x368` and its localisation text are not writable through this kind, so nothing cached goes stale. A new event modifier's display name and description are localisation lookups keyed by the name (`<name>` and `<name>_desc`), performed once in the constructor.

`common/event_modifiers/*.txt` and `common/static_modifiers.txt` are parsed into this **one** registry with the same 0x420-byte entry shape, so a `static_modifiers.txt` name such as `very_easy_player` is findable by the same name lookup and reachable through `net.EventModifier`. Static modifiers are global game-feature and provincial modifiers by role, not character modifiers: changing a block value affects the game-feature/provincial consumers that hold the cached pointer, and `add_character_modifier` is not their authored use. Do not rename or duplicate a shipped static modifier; engine code keeps cached pointers to those definitions.

### A game rule definition

`net.GameRule("hearthlight_hearth_rule", rule => { ... })` records one game rule. `has_game_rule` (and `Character.HasGameRule`) asks the rule's selected option id and compares it with the option name's token id, so an option's `name` is the word the rule value carries.

```csharp
net.GameRule("hearthlight_hearth_rule", rule =>
{
    rule.TitleKey = "HEARTHLIGHT_RULE_TITLE";
    rule.Groups.Add("RULE_GROUP_HEARTHLIGHT");
    rule.AddOption("generous", "HEARTHLIGHT_RULE_GENEROUS", "HEARTHLIGHT_RULE_GENEROUS_DESC");
    rule.AddOption("strict", "HEARTHLIGHT_RULE_STRICT", "HEARTHLIGHT_RULE_STRICT_DESC");
});
```

| Member | Key | Meaning |
| --- | --- | --- |
| `TitleKey` | `name` | the title's localisation key (the read-only `Title` returns the same) |
| `Groups` | `group` | the rule's groups; a rule may sit in several |
| `AddOption(name, text, desc)` | `option` | one option: `name` is the option's id (the word `has_game_rule` compares), `text` and `desc` are localisation keys |

At least one option is required: a rule with no option is refused by the applier. An appended record carries a fresh, hence largest, token id, so binary search stays valid. On an existing rule the builder reads the prefilled `TitleKey` and `Groups` (a live list, so `rule.Groups.Add("RULE_GROUP_X")` records the new group list); `Options` is write-only, so `AddOption` on an existing rule still appends to the parsed option vector and a duplicate option name is refused.

### defined_text providers

`net.DefinedText("GetHearthGuest", d => { ... })` registers a `defined_text` provider. The name is the `[GetXxx]` reference key the localisation renderer resolves by linear scan. Each entry carries its text, an optional `when` predicate (`Func<Character, bool>`) and a weight factor (1 by default); `d.Fallback(...)` sets the text when no entry qualifies; `d.Random` keeps the engine's weighted choice (`true`, the default) or answers the first qualifying entry (`false`, the `.txt` file's `use_first_valid = yes`). No CSV localisation file is required.

Text has two forms, told apart by the overload:

- **Static text** (`Entry(string, when:, weight:)`, `Fallback(string)`): the string is the entry's localisation key. When a deployed CSV has a row for it, the engine resolves it as before; when none exists, the engine renders the string verbatim, so any phrase can be an inline literal with no CSV row. An entry with a null `when` qualifies unconditionally; an entry with no weight gets weight 1.
- **Computed text** (`Entry(Func<Character, string>, when:, weight:)`, `Fallback(Func<Character, string>)`): the callback runs on the game thread during rendering with the entry's scope character (a renderer with no scope passes an empty handle) and its returned string replaces the key before the engine localises it. The callback should return a phrase or a CSV key; the same rules below apply to its answer.

```csharp
net.DefinedText("GetHearthGuest", d =>
{
    d.Entry("Kindly Traveller", when: me => me.HasTrait("kind") || me.HasTrait("charitable"), weight: 2);
    d.Entry(me => $"Proud wanderer, age {me.Age}", when: me => me.HasTrait("proud"), weight: 1);
    d.Entry("Quiet Traveller", when: me => !me.IsAi);
    d.Fallback("a stranger");
    d.Random = false;
});
```

The host builds the engine's provider and its entries and appends them to the live localisation vector; a host that is not the game refuses the entry by name. A mod provider must not collide with a shipped provider or another declaration of the same name: either is refused with one log line. Computed text needs a detour on the engine's provider evaluator (`0x140462F60`) and calls the trampoline first so the entry's trigger clause, weighted selection and RNG advance still run; when the trampoline is missing the hook logs once and refuses, and a computed entry or fallback is then refused at registration while static text still works. A callback that throws is caught in managed code, logged once for its provider entry, and falls back to the provider's fallback text or an empty string, as a failed clause does.

Formatting caveats. The engine localises a defined_text result with an **empty `$VAR$` table** and then expands `[...]` recursively (depth cap 100):

- A `$` in raw literal text stays literal; `$NAME$` is not substituted. One exception: static text that names a real CSV key whose value contains `$...$` expands those variables against the empty table and renders `NO_TEXT_FOR_KEY <name>`.
- A literal `[` in the result is parsed as a command, so text that must render a bracket should not rely on the literal bracket surviving.
- An unknown literal key costs one `"<key>" not defined!` log line per distinct literal on first use and one permanent localisation-store entry per distinct literal; a CSV key avoids both.
- Entry text is expanded in the renderer's scope-view context (engine context kind `0xc`), not in a concrete character context, and this holds for static and computed text alike: a computed answer is fed into the same `[...]` recursion. The bracket pass splits the body on `.` and resolves a bare `[Command]` against the command table of the context's current kind (`0x140380E60`), which for an entry is the view table (`0x14165E570`): only the universal scope commands (GetFromRelation, GetFromReverseRelation, GetPrevRelation, GetDate, GetDateText, GetYear, GetMonth, GetDay, GetWeekday, GetWarName, GetDiploGiftSize, the insult and compliment relations, GetScopes) and named `defined_text` providers resolve there. Any character command must name its scope explicitly (`[This.GetBestName]`, not `[GetBestName]`): the `This` segment goes through the scope-name dispatch (`0x1403811D0` into `0x1406D9D20`) and converts the view into the concrete kind-0 character scope, while a bare character command matches neither table and renders empty.

### Printing a character's name and title in text

Event and decision text and defined_text entry text expand `[Scope.Command]` references through the engine's own name builders, so a styled name comes out the way the game prints it. Always name the scope (`[This.GetTitledName]`, `[Root.GetTitledName]`, `[From.GetTitledName]`): a bare `[GetTitledName]` renders empty in defined_text text (see Formatting caveats above).

| Command | Renders |
| --- | --- |
| `GetTitledName` | style word, name and realm: `King John of Aquitaine` (the `TITLED_NAME` template) |
| `GetTitledNameWithNick` | the same with the character's nickname |
| `GetTitledFirstName` | style word and name: `King John` (the `TITLED_FIRST_NAME` template) |
| `GetTitledFirstNameNoRegnal` | the same without the regnal number |
| `GetBestName` | the game's best styled name: highest title, regnal number, nickname, family suffix |
| `GetBestNameWithoutRegnalNumber` | the same without the regnal number |
| `GetFirstName` | the stored given name |
| `GetFirstNameWithNick` | the given name with the nickname |
| `GetFullName` | given name and family/dynasty form |
| `GetDynName` | given name and dynasty name |
| `GetTitle` | the style word alone (`King`, `Jarl`, `Emir`) |
| `GetHighestTitle` | the style word of the highest held title |
| `PrimaryTitle.GetRulerTitle` | the style word of the primary title alone |
| `PrimaryTitle.GetName` | the primary title's realm name alone (`Aquitaine`) |

The engine builds these (GetBestName `0x1401E58E0`, GetTitledName `0x1401E34D0`), and the style word is keyed by culture, religion and gender in localisation (`duke_norse` is Jarl, `count_english` Earl, `king_female` Queen). A C# `Character.DisplayName` composed from `Character.Name` + `Character.PrimaryTitle.Name` + `Rank` and a tier table would disagree with them on exactly the cases the label matters: style words, regnal numbers, nicknames, the dynasty suffix, the highest-title pick and the current game language. The surface therefore offers the pieces `Character.Name` (the stored given name) and `Character.PrimaryTitle` (the `Title` handle, with `Title.Name` and `Title.Rank`), and these commands for rendered text, not a `DisplayName` member. A computed defined_text callback can return a string containing them (the Hearthlight sample returns `[This.GetBestName], a proud wanderer, age ...`) and the engine expands it; a C# string that the engine never renders (a log line, HTTP, UI) has only the raw pieces.

### Nicknames

A nickname is its name: `net.Nickname("nick_hearthlight_hospitable", _ => { })`. The empty block `nick_the_cuckoo = {}` is a complete definition, and the text comes from the localisation key of the same name. This kind carries **no fields**: the generated `Chance` property and any other key are unknown to the descriptor and refuse the kind. The three optional keys the `.txt` accepts (`allow`, `chance`, `is_prefix`) are not carried; a mod that writes one is refused rather than silently ignored. A name the registry already holds is refused. Grant the nickname with `Character.GiveNickname`.

## Sprites and the sprite-type registry

`net.Sprite(name, source)` declares one image sprite as a sprite type the engine resolves by name like a `.gfx` `spriteType`; `net.Sprite(name, source, body)` adds builder options. Both return `name`. The image format is detected from the file content: png, jpeg, gif and webp still images and animated gif and animated webp files are accepted.

```csharp
net.Sprite("GFX_evt_feast", "gfx/event/feast.png");
net.Sprite("GFX_evt_ember", "gfx/event/ember.jpg");
net.Sprite("GFX_evt_glow", "gfx/event/glow.webp");
net.Sprite("GFX_evt_spark", "gfx/event/spark.gif");
net.Sprite("GFX_evt_banner", "gfx/event/banner_anim.webp", s =>
{
    s.PlayOnShow = true;   // default true: play while the sprite is visible
    s.LoopCount = 2;       // default -1: use the container loop count; 2 repeats twice (3 plays)
});
```

The builder is `Ck2Net.Api.Sprite`: `Name` and `Source` (the declaration identity), `PlayOnShow` (default `true`) and `LoopCount` (default `-1`). It is not a `.txt` content kind and has no generated bag. A still image ignores both options. `PlayOnShow = false` holds an animated sprite on its first frame until something else starts it. `LoopCount = -1` uses the image container's loop count: `0` in the container means loop forever, and a container with no loop metadata (a GIF with no NETSCAPE extension, for example) plays once and holds the last frame. `0` loops forever and `n > 0` repeats n times, meaning n + 1 plays. The sample `samples/Hearthlight` declares one sprite of each format and shows each as an event picture.

**Name rule.** The sprite name is 1 to 511 bytes of printable ASCII `0x21..0x7E` with no `/` or `\`. Mixed case is allowed and expected: `.gui` layouts and event `picture` fields reference names such as `GFX_evt_feast`, and the engine compares the sprite-type map key case-sensitively. This is deliberately not the lowercase script-key rule that triggers, effects, decisions and events use; a name such as `GFX_evt_Test` is accepted, while `bad name`, `a/b`, `a\b` and a 512-byte name are refused. A null `name`, `source` or `body` throws `ArgumentNullException`; another name or path violation, or a `LoopCount` below `-1`, throws `ArgumentException` during `Configure`, which rejects the mod. The plugin re-checks the same predicates and refuses an invalid declaration with one log line, including an options block with a non-zero reserved word, an unknown options version or transformKind, a loop count below `-1`, or a negative loop count with the loop flag set.

**Path rule.** `source` is 1 to 512 Unicode scalar values (UTF-8 code points, so a supplementary-plane character counts once), relative to the configuring mod's root (`net.ModPath`), with `/` or `\` accepted; the plugin normalises `\` to `/` for the log. A rooted path (drive letter or leading separator), a `..` segment, a control character, an empty path or a path longer than 512 scalar values is refused with `ArgumentException`; the plugin mirrors the same check. The image format is detected from the file's content: the extension is advisory, so a `.png` holding a GIF decodes as GIF. A missing or unreadable file is not a `Configure` error; the worker fails it later with one warning line. The file must stay inside the mod root and clear of reparse points and the game install.

**Overrides and prefill.** A declaration whose name the engine sprite-type map already holds replaces that definition: a shipped `.gfx` sprite type, a `.gfx` sprite type a mod ships, or an earlier CK2NET sprite, including one declared by an earlier mod in load order. Before the builder body runs, the host reads the previous definition's builder options (ABI `ReadSpriteOptions`) and the builder starts from them, so options the body leaves unset keep the previous values:

```csharp
net.Sprite("GFX_religion_icon_strip", "gfx/hearthlight/lantern.png", s =>
{
    // s.PlayOnShow and s.LoopCount already hold the previous definition's values here.
    s.LoopCount = 0;       // set only what should change; untouched options keep the old values
});
```

- Previous CK2NET sprite: its declared `PlayOnShow` and `LoopCount` values. At `Configure` time an earlier pending or queued declaration of the name is the previous definition, so an override can inherit options from a declaration that later fails at the worker instead of the live `.gfx` type.
- Previous `.gfx` `frameAnimatedSpriteType`: `play_on_show` (`+0x18d`) and `looping` (`+0x18c`). `looping = yes` maps to `LoopCount = 0` (forever); `looping = no` has no builder value (the builder cannot ask for exactly one play), so `LoopCount` stays `-1` and follows the new image's container count. `noOfFrames` (`+0x98`), the seconds-per-frame (`+0x188`) and `textureFile` (`+0x78`) are not carried: `source` replaces the image, so frames and delays come from the new image.
- A plain or other `.gfx` sprite type (plain `spriteType`, `textSpriteType`, `resizeableSpriteType`, `corneredTileSpriteType`, `tileSpriteType`, a stub type) has no animation fields: the builder keeps its defaults (`PlayOnShow = true`, `LoopCount = -1`).

`source` is still required: `net.Sprite(name, source)` always supplies an image and replaces the previous one; a null or empty source is refused as before, and there is no form that keeps the previous texture. The new type is inserted under the same key; the engine map prepends on insert and its lookup returns the newest node, so every later lookup resolves the new type: event `picture` fields and `.gui` layouts through the sprite builder, the `GFX_` helper detour, and the direct `spriteType+0x78` reader. A later mod in load order overrides an earlier mod's CK2NET sprite or a `.gfx` sprite; overriding a shipped name from a mod is the common case. A same-mod duplicate stays refused: a name the same mod already registered is refused with one warning line (`this mod already registered that name - refused, nothing registered`), and a duplicate inside one `Configure` is not thrown at `Configure`; both declarations reach the sprite worker and the later upload is refused there. Each mod's declaration is dropped with its pending queue if that mod's `Configure` is rejected.

**Old objects and retained memory.** An override never frees the type object it replaced. The engine map is a prepend-only hash chain whose teardown destroys every node, so the old object stays in the chain until shutdown and is destroyed with the map like any other sprite type. Instances created before the override keep pointing at the old type and its texture, and keep rendering; an animated CK2NET instance keeps its per-frame schedule because the old definition stays in the plugin's definition set. An overridden CK2NET sprite's texture slot and its `ck2net/sprite/<oldmod>/<name>` key stay registered for the process lifetime, since the old type and its live instances still reference them. Overriding the same name repeatedly therefore retains one old type object and one texture slot per replaced CK2NET definition until shutdown; the decode and strip buffers are freed after upload as usual. The texture handler table holds 10000 slots, each override of a CK2NET sprite consumes one more retained slot, and a full table refuses with one warning line and nothing registered.

**The `GFX_` helper.** The engine's `GFX_` interface helper resolves a base name to the sprite `GFX_<base>`; CK2NET detours it so a CK2NET sprite name resolves from the sprite-type map before the filesystem probe. A base whose `GFX_<base>` is a registered CK2NET sprite, plain or animated, answers found (1) without touching the engine's texture-interface slot; every other base, including one naming a `.gfx` sprite or an unknown name, takes the original helper unchanged, so the engine's own resolution and its miss line still apply. After a CK2NET sprite overrides a shipped `GFX_<base>` type, the map answers the CK2NET type and the helper resolves it through this detour.

**Lifecycle.** `net.Sprite` runs during `Configure`: the managed side marshals the name, the source and the options struct and calls the native `DeclareSprite` entry, which records the declaration in a native pending queue. After every mod has configured, the content window hands the declarations to the sprite worker in mod load order and declaration order. The worker decodes and prepares the image off the game thread and the game thread uploads and registers the sprite type on a later pump tick, so a sprite is visible once its registration completes. There is no unregister or reload of a name, and a game reload does not re-run `Configure` or the content window; a declaration with an existing name is an override (above). `HasSprite` answers whether a CK2NET sprite of that exact name is pending or registered; a refused declaration answers 0. Once registered, the sprite resolves wherever the engine looks up a sprite type, including event `picture` fields and `.gui` layouts.

**Limits.** Decoder limits: each image side up to 8192 pixels, up to 64,000,000 pixels per image, up to 4096 frames, up to 64,000,000 total raw pixels across an animation, and a file up to 256 MiB. A decoder limit refusal logs one warning line `source ... failed: limit exceeded (<which limit>) - nothing registered` (for example `image dimensions exceed the pixel side limit`, `decoded image exceeds the megapixel limit`, `animation exceeds the frame count limit`, `animation exceeds the total raw-pixel budget` or `image file exceeds the 256 MiB file limit`) without quoting the offending dimensions or cap numbers (except the 256 MiB file message itself); nothing is registered. The uploaded texture strip must fit the device's maximum texture width and height (`frameWidth * frames` by `frameHeight`). When the game's forcing-power-of-two texture option is enabled, a single-frame image is padded to the next power of two on each axis, while a multi-frame (animated) strip whose width is not a power of two is refused with one warning line quoting the strip dimensions and frame count, and nothing is registered. Strip, device-limit, power-of-two and texture-slot refusals quote the relevant dimensions, frame count or slot count.

**Animation mapping.** `PlayOnShow = false` holds an animated sprite on its first frame (the engine's frame field is 1-based) until something else starts it; the default `true` plays while it is visible. `LoopCount = -1` uses the image container's loop count; a container with no loop metadata (a GIF with no NETSCAPE extension, for example) plays once and holds the last frame. `LoopCount = 0` loops forever, `n > 0` repeats n times, meaning n + 1 plays, and a finished animation holds its last frame (the engine writer that restarts a finished instance was not found, so the last frame stays). Per-frame delays come from the image file: a non-positive delay becomes 100 ms and delays below 10 ms are clamped to 10 ms. Still images ignore both options. Per-frame timing overrides, explicit frame counts, ping-pong playback and interactive frame control are not carried.

**Caveats.** Registration inserts the sprite type in the engine map before finalising it (the loaded flag, then vtable slot 0x30). If that finalise faults, the plugin logs one error line and the type still stays in the map, so `HasSprite` answers 1 and the name is held: the engine map has no remove. The uploaded texture is kept in the engine's texture-handler table for the process lifetime, so every registered sprite holds its texture and slot memory until shutdown; an overridden CK2NET sprite keeps its old type and texture slot too (see "Old objects and retained memory"), and the decode and strip buffers are freed after upload, but a large animated strip keeps its texture slot memory for the rest of the run. The per-instance frame query used by the plugin test harness is a test-build-only seam and is not present in the shipped plugin.

## What the host writes today

Event registration goes through `RegisterEventNamespace` and `RegisterEventAt`: the name, namespace and ordinal, the title key, the description key, the event trigger, the `hide_window` bit, the option list (each option's text, effect and trigger), the immediate body, the picture and border, the event kind, `mean_time_to_happen` and its modifier entries, `is_triggered_only`, and each option's `ai_chance`. The Api records `Decision` and `EventNamespace.Event` during `Configure` and calls these entries and their `Set*` follow-ups after `Configure` returns, in call order; their registration and refusal lines are logged at apply, after `Configure` returns. `RegisterDecision` marshals the potential, allow and effect bodies; a decision that declares a section or a target slot goes through `RegisterDecisionScoped`, which also writes the section placement, the five target slots and the third-party filters. Second calls after registration write the remaining fields: `SetDecisionFields` (`filter`, `ai_target_filter`, `button_name`), `SetDecisionHighPriority` (`is_high_prio`), `SetDecisionConditionTooltip` (`AllowTooltip`), and on events `SetEffectTooltip`, `SetEffectStatements` (`EffectBody`), `SetEventImmediate`, `SetEventTriggeredOnly`, `SetEventKind`, `SetEventVisuals`, `SetEventTime`, `SetEventTimeModifiers`, `SetEventOptionScore`.

| Field | Used to | State in this build |
| --- | --- | --- |
| `ai_check_interval` | pace the AI's own use | recorded, not sent |
| group, icon, button_name | place the row and choose its art | `diplomacy_icon`, `button_name` and `is_high_prio` are sent; `icon_religion` and `group` are recorded only |
| picture, border | choose the image | `Event.Picture` and `Event.Border` are sent |
| a second title or desc entry | pick text per condition | not wired (`TitleEntries`/`DescEntries`/`PictureEntries` are lists the registration never reads) |
| `weight_multiplier` | weight an MTTH event | refused at registration |

`mean_time_to_happen` is written onto the event; a non-triggered-only event with no religion scope and none of `only_playable` / `is_part_of_plot` / `only_rulers` lands in the daily vector the character tick walks; a triggered-only one is never offered; `weight_multiplier` is refused. A script fires one of these events only through a `namespace.ordinal` reference (or a saved id), which is why the preserved namespace matters; otherwise the host fires it from C# by the name `Event` returned. `is_triggered_only` is the author's when the definition writes it: `true` keeps the event out of the pool and `false` puts it in, in both cases after the MTTH has been written; when the definition does not mention it, MTTH set means pool and no MTTH means triggered-only. `true` beside a live MTTH block logs one line (the MTTH is carried but never offered). Clearing it is refused when the engine's courtier-MTTH gate is 0 or did not resolve.

`Event.Kind` (0..7) is written by event name; a kind outside 0..7 is one line and leaves the field alone. `EventOption.AiChance` goes through `SetEventOptionScore`: base factor, optional trigger and modifier entries, addressed by event name and option declaration index. `EffectTooltip` on a decision or an option goes through `SetEffectTooltip`: `custom_tooltip` (key) or `hidden_tooltip`, refusing a foreign definition or a block not holding exactly the registered clause. `Decision.AllowTooltip` goes through `SetDecisionConditionTooltip`, wrapping the one allow clause in the trigger `custom_tooltip` class; a C# trigger clause describes no line of its own, so a condition line is always this wrapper, never auto-generated text.

### The event and decision types (generated)

`net.Namespace(...).Event` and `net.Decision` fill `Ck2Net.Api.Event`, `Ck2Net.Api.EventOption` and `Ck2Net.Api.Decision`, generated from the census of every key the engine's `events/` and `decisions/` accept. `ICk2Net` has no `Event` method; events register only through `EventNamespace.Event`.

| Registered slot | Read from | What the native side does |
| --- | --- | --- |
| title key, description key, `hide_window` | `Event.Title`, `.Desc`, `.HideWindow` | builds the text entries and sets the hide-window bit |
| `is_triggered_only` | `Event.IsTriggeredOnly` | sets or clears the triggered-only bit, after the MTTH; unset leaves the derivation to the time block |
| event trigger | `Event.Trigger` | one trigger clause in the pre-trigger block |
| options (text key, effect), option trigger | `Event.Options`, `EventOption.Trigger` | one option object per entry in declaration order |
| option ai_chance | `EventOption.AiChance` | weighted `CEventModifier` on the option |
| immediate | `Event.Immediate` | the textless option-shaped container |
| potential, allow, effect | `Decision.Potential`, `.Allow`, `.Effect` | the decision's three clauses |
| allow condition tooltip | `Decision.AllowTooltip` | wraps the allow clause in the trigger `custom_tooltip` class after registration |
| ai_will_do, revoke_allowed | `Decision.AiWillDo`, `.RevokeAllowed` | the weighted block and its clause |
| section, from_potential, third_party_*, ai_acceptance, third-party filters | `Decision.Section`, `.FromPotential`, `.ThirdPartyPotential`, `.ThirdPartyAllow`, `.ThirdPartyScore`, `.AiAcceptance`, `.ThirdPartyFilter`, `.AiThirdPartyFilter`, `.ThirdParty` | section pair, the five target slots, and the third-party filters through the scope map |
| filter, ai_target_filter, button_name, icon | `Decision.Filter`, `.AiTargetFilter`, `.ButtonName`, `.DiplomacyIcon` | written after registration: scope words through the parser's map, `button_name` as an interned token id, the icon gfx name |

`Event.Options` is an `IList<EventOption>`; `e.Option(o => ...)` appends one and answers it. `Event.MeanTimeToHappen` is an `EventTimeBlock` (`Months`, `Days`, `Years`, `Factor` and the `Modifier` list); `Event.MeanTimeToHappenModifier` is the same list under its own name. `EventTimeModifier.Factor` is a `float` in thousandths (`1000f` is 1.0x) and `Trigger` an optional `Func<Character, bool>`. `Event.WeightMultiplier` is refused at registration: a definition declaring both `MeanTimeToHappen` and `WeightMultiplier`, or only `WeightMultiplier`, logs one line and registers nothing.

`Decision.AiWillDo` is a `DecisionScore` (`Factor` float 1.0-scale, `Trigger`, `Modifier`); `Decision.ThirdPartyScore` the same; `Decision.AiAcceptance` an `AcceptanceScore` with `YesThreshold` and `ShowMaybeForHuman` in addition. `Decision.Section` takes a `DecisionSection`: `Decisions`, `PlotDecisions`, `DynastyDecisions`, `VassalDecisions`, `HolyOrderDecisions`, `TargettedDecisions`/`TargetedDecisions`, `TitleDecisions`, `SettlementDecisions`, `TradePostDecisions`, `FortDecisions`, `HospitalDecisions`, `SocietyDecisions`, `OffmapDecisions`. `Decision.Modifier(name, value)` records a fallback pair in the bag and is not sent.

## Failures

A definition that cannot be built - a slot that throws while the host builds the clause, or a name this mod already used - is one log line with the mod id and the definition name, and it is skipped the way a failing hook is; the rest of `Configure` runs. Because the host builds the whole object before registering anything, a skipped definition leaves no row, no id and no window behind. An exception thrown from a trigger or effect body is caught by the host in managed code and written as one log entry in the dated core log: mod id, hook name, script key, scope id, then the exception detail and the managed stack trace. A trigger that throws evaluates to false; an effect that throws is skipped. A native fault is contained as a failed call: the read answers `-2` and the getter turns that into its own sentinel (`int.MinValue`, `sbyte.MinValue`, `byte.MaxValue` or `false`). What escapes: a stack overflow, an allocation that exhausts the process, the fail-fast codes such as heap corruption, and a fault in a trigger's evaluate, which is not contained.

A mod whose `Configure` throws is rejected: the loader logs `ck2net: mod '<id>' was rejected: ...` then `ck2net: mod '<id>' skipped` and unloads the mod's load context. Because engine-facing registrations are deferred, nothing was applied yet: the managed runtime discards the mod's pending queue and releases every managed state it held (queued bodies, compiled statement plans, content clause and defined_text callback states, pending score names and namespace claims), and the native plugin trims every deferred content declaration, clause, weighted block, law/succession-voting block and defined-text record made during that `Configure` back to its mark with one line naming how many registrations and content records were dropped, so a rejected mod's content is never applied at the append window. No engine table, override, score value, decision, event or namespace was touched by a rejected `Configure`, and no rollback code is needed for them. Host-side surfaces (`Log`, `ModPath`, `HttpApi`, `Ui`, `Keybinds`) are immediate and are not dropped.

## Determinism

No `System.Random`, no `DateTime.Now`, no `Guid.NewGuid`, no clock or tick count, no threads, `Task` or `Timer`: a body runs synchronously to completion, and a mod that rolls its own dice is outside anything the host can make reproducible. `me.Random(min, max)` returns an `int`, `min` inclusive and `max` exclusive. The host keeps one process-global 64-bit splitmix64 state, seeded once from the first caller's character id; every character shares it and each call advances it. A fresh process that loads the same save and makes the same calls in the same order replays the same sequence (the state itself is not saved). An empty range (`max <= min`) is a mod error: one log line and `min`. The stream is game-thread only: a call from another thread is refused with one log line and answers `min` without touching the state. A script fire's context stream is separate; see [Picking one](#picking-one).

## Three escape hatches

In ascending order of reach and descending order of safety:

| Tier | Surface | What it costs |
| --- | --- | --- |
| 1 | typed members: `me.HasTrait("brave")`, `me.Piety` | none; the recommended path |
| 2 | `me.Check(nameOrText)` / `me.Do(nameOrText)`: a shipped trigger/effect by name, else an expression | name: the engine's lookup and evaluation, no parse; expression: one parse per call |
| 3 | `me.Pointer` and `unsafe` | every promise in this document |

**Tier 2** has one entry point per side and two behaviours. Given a bare name, `Check`/`Do` resolve it in the engine's own `scripted_triggers` / `scripted_effects` table and evaluate the block the engine parsed at load: no text is parsed, no clause is built, and the cost is one hash lookup and one evaluation. The name is exactly what the mod wrote in `common/scripted_triggers` or `common/scripted_effects` (no mod prefix). A name the engine's factory would claim earlier - a native key arm, a trait or a technology - goes to the parser instead, so a named trigger or effect can never answer differently from the same name written in script. Anything that is not a bare name - `piety >= 50`, `OR = { ... }`, an effect block - falls through to the engine's parser: one parse per call, no compile-time checking, and a typo that only fails at runtime.

```csharp
// Tier 2, the normal use: the engine's own scripted trigger and effect, by name.
if (me.Check("can_be_mercenary_leader_potential_trigger") && me.HasTrait("zealous"))
{
    me.Do("reset_religion_features_effect");
}

// Last resort: an expression nobody named. Prefer the typed form on the same line.
if (me.Check("piety >= 50")) { ... }   // me.Piety >= 50
me.Do("wealth = 100");                 // me.Wealth += 100
```

Build an expression string from typed values with `+`; interpolation needs `{{` and `}}` for the script's own braces. Each call evaluates on a clone of the calling body's context, so `ROOT`, `FROM` and `PREV` are the body's own; outside a hook call or a `Character.InScope` scope there is no evaluation context and the call refuses with one line. The failure answers are fixed:

- an unresolved name is not an error: it may be an expression, so it goes to the parser, and only the parser's rejection answers false / runs nothing;
- a syntax error, an unknown trigger key, a missing context and an engine fault all make `Check` false and `Do` run nothing, with one line of ours; the engine's parser may print its own line too;
- a refusal is logged once per distinct (mod, text hash, reason), with the running count (`[refusal #12]`); a successful parse names its keys, one line per key first reached, bounded to 8192 keys; a clause that is simply false answers false and logs nothing;
- `Do` is strict: a text holding the empty sentinel is refused as a whole, so one typo runs none of it - a deliberate departure from the engine's partial execution;
- `Check` reads one clause. Two statements are not a block - wrap them in `AND = { }` or `OR = { }`.

**Tier 3** is `me.Pointer` (and the `Pointer` on every other handle), the raw game object for the author who is also a maintainer. Nothing validates it, no layout is promised across a build, and a read through it is not a member answer: no row, no witness, and none of the containment above wraps it. No promise in this document holds.

## Names

The script key is `<mod id>_<name>`: the id in `[Ck2NetMod("example")]` and the string passed to `Trigger` or `Effect`. Only the mod id prefixes the keys; CK2's `namespace` plays no part. Do not pick an id and name that together spell a shipped key. Keys are lower-case, at most 511 characters, and neither the id nor the name may begin with a digit or a hyphen: the lexer turns such a word into a number, so the key never reaches the registry. After the first character, digits are legal; a dot is legal in an event id but not in a key. The host matches exactly and case-sensitively, so write it lower-case in the registration and the `.txt`. Decision names use the same rule. The `KeyTextProblem` / decision-name check reports the first failing rule (empty, leading digit, leading hyphen, upper-case letter, character outside `[a-z0-9_.]`, longer than 511 bytes).

A namespace name is not a script key: CK2 stores the `namespace =` token verbatim and splits an event id at the dot, and the namespace table matches case-sensitively, so a namespace name may hold letters of either case, digits and underscore (`[A-Za-z0-9_]`), at most 511 bytes, with no leading digit or hyphen and no dot. Vanilla ships upper-case and mixed-case names (`ADV`, `LoR`, `RoI`, `SoA`, ...), and a mixed-case name such as `LF_Core_Genetics` is accepted. `NamespaceNameProblem` reports the first failing rule (empty, leading digit, leading hyphen, dot, character outside `[A-Za-z0-9_]`, longer than 511 bytes). An event name is `<namespace>.<ordinal>` (`LoR.830`, `LF_Core_Genetics.7`) or a plain host-side name; it follows `[A-Za-z0-9_.]` with no leading digit or hyphen and at most 511 bytes (upper-case is legal because the namespace part may hold it), and `EventNameProblem` reports the first failing rule.

## A second context, same registry

**A hook is a named context plus a registration.** `Trigger` and `Effect` are two contexts; `OnAction` is the third, the engine's on_action context, which carries a scope and a name instead of a right-hand value. It shares the scope handle, the failure policy, the naming rule and the registry.

```csharp
net.OnAction(OnActionKind.OnBirth, (ActionContext ctx) =>
{
    if (ctx.Scope.IsValid)
        ctx.Scope.SetFlag("newborn");
});
```

`ctx.Scope` is the character the engine fired the action for; `ctx.Action` is the name the body was registered under. `OnActionKind` names every action the build defines - `on_birth`, `on_death`, `on_yearly_pulse` and the rest of `common/on_actions/00_on_actions.txt`, the interaction response lists such as `OFFER_PEACE_INTERACTION_ACCEPT_EVENT` included - and that is the whole set, because the engine owns the fire points. The string overloads (`net.OnAction("on_birth", ...)`, `net.AddActionEvent("on_birth", "example.2")`) are the escape hatch for an action a later engine build adds. The host resolves the name once at apply (immediately after `Configure` returns), so a typo is one log line and no listener rather than a fire that never comes. The listener is a detour on the engine's single `COnAction::Fire`: it reads the action's name, runs every listener registered under it in registration order, then calls the original - which lets a listener coexist with a parsed on_action of the same name. A body that fires another action re-enters, and the host caps the nesting at 8. A body that throws is logged like every other body and the fire continues.

**A listener body is not the action's own `events` list.** An entry in that list is a `CEvent*` the engine walks in order and gates on the event's own trigger, while a body's `me.FireEvent(name)` calls the fire directly and never reads that gate. A ported `events = { X }` line therefore goes through `AddActionEvent`, not a listener body: it appends the event after everything the parse resolved, so the engine evaluates its trigger exactly as the source did. `net.AddActionEvent(OnActionKind.OnYearlyPulse, "example.2")` is the whole call and answers the event name it appended; the name is resolved at apply, after any `Event` queued earlier in the same `Configure`, so a same-`Configure` event works when its `Event` call precedes the `AddActionEvent` (a forward reference is refused with the same missing-event line); a refusal logs one line with its reason. Ordering: the inline block runs before the list when its children are non-empty; an action whose block declares only `events`/`random_events` leaves it empty, and a listener's body runs before both. An appended action event survives save load and return-to-menu; the console `reloadevents` command rebuilds `on_action` event lists from script, so it drops a mod-appended entry for the rest of the process.

## Overriding a key

A mod can replace or wrap a trigger or effect key the engine already ships or a `.txt` mod defined, instead of introducing a new `<mod id>_<name>` key. The override names the script key exactly (no mod prefix) and is registered in `Configure`:

```csharp
net.OverrideTrigger("is_landed", (Character me) => false);              // replace the engine's answer
net.WrapTrigger("is_landed", (Character me, Func<bool> original) =>
    me.HasTrait("zealous") || original());                              // wrap around the original
net.OverrideEffect("add_trait", (Character me) => me.AddVariable("seen", 1));
net.WrapEffect("add_trait", (Character me, Action original) =>
{
    me.AddVariable("traits_added", 1);
    original();
});
```

| What you call | What script writes | What runs |
| --- | --- | --- |
| `OverrideTrigger(key, body)` | `key = <value>` (trigger) | `body` instead of the engine's clause; the engine's own Evaluate slot is not called |
| `WrapTrigger(key, body)` | `key = <value>` (trigger) | `body` around the engine's clause; calling the second argument (`Func<bool>`) invokes the engine's original Evaluate slot and returns its answer |
| `OverrideEffect(key, body)` | `key = <value>` (effect) | `body` instead of the engine's clause; the engine's own Execute slot is not called |
| `WrapEffect(key, body)` | `key = <value>` (effect) | `body` around the engine's clause; calling the second argument (`Action`) invokes the engine's original Execute slot |

**What can be overridden.** Any key the dispatch census resolves to one clause class, and any loaded `scripted_trigger` / `scripted_effect` key the engine's own scripted table answers for its side. An override resolves the key's class when it is registered: a native arm key is looked up in the generated table; a key the census does not file as an arm is looked up as a bare local name in the engine's scripted-trigger/effect tables through the same precedence `Check`/`Do` uses. A key whose class is unresolvable, ambiguous, is an arm whose factory overwrites the constructor's vtable, or is on a side the census cannot resolve (`both` effect sides, base-ctor classes) is **refused with one log line at registration and nothing is patched**. A duplicate override of the same key and side is refused with one line naming the mod that already claimed it; an override registered outside a mod's `Configure` is refused the same way.

**How it works.** The registered class vtable is copied once per (shape, class); the copy's trigger Evaluate (slot 6) or effect Execute (slot 12) is replaced with a detour that reads the clause's word from its name, runs the matching override's body, and calls the saved original slot for every other clause of that class. The engine's own vtable is never written. The body runs with the clause module's attribution, scope resolution and effect fault containment. The C# body overloads are scope-only: the value of the script statement is not delivered to the override body (a wrapper reaches the original through its second argument). `CallOriginalTrigger` and `CallOriginalEffect` are the entries the wrapper delegate uses; outside an active wrapper they return false / do nothing.

**Precedence.** Overrides are recorded during `Configure` and applied in `Configure` call order (FIFO) immediately after `Configure` returns. CK2NET's override beats an engine-shipped or `.txt`-defined key because the detour runs before the original slot. For a `.txt` mod's `scripted_trigger` / `scripted_effect`, the engine has already applied its own rule (the later definition in load order wins) by the time `Configure` runs; a wrapper's original is that surviving definition. Between two CK2NET mods overriding the same key and side, the first registration wins and the second is refused with a line naming the first mod - the first-wins check runs at apply in call order, so the result does not depend on configure order beyond that deterministic first claim.

**Cost.** One class vtable copy and one slot patch per class, at registration. Per evaluation of any clause of an overridden class: one name read and one name compare per key overridden in that class, then either the matched body or a direct call of the saved original. The name work applies to every clause of that class, not only the overridden key, which is the trade for catching clauses the engine parsed before `Configure` ran. If a reserve fails, one warning line is logged and later clauses of an overridden class keep the engine vtable.

Scripted score values use a related but separate object-level seam: see [Scripted score values](#scripted-score-values).

## Scripted score values

A scripted score value in `common/scripted_score_values/*.txt` is a named bag of modifier objects that a weighted block copies by pointer at parse time. CK2NET can take over one of those shared modifiers (override or wrap its contribution) or add a new name for blocks parsed after `Configure`:

```csharp
net.ScoreValue("interesting_courtier_selection_score", s =>
    s.Multiply = me => 2.0);                                                     // replace with value * f(me)
net.ScoreValue("another_existing_score", s => s.Add = me => 3.0);                // replace with value + f(me) (needs an existing .txt name)
net.ScoreValue("another_existing_score", s => s.Set = me => 10.0);               // replace with f(me) (needs an existing .txt name)
net.ScoreValue("interesting_courtier_selection_score", s =>
    s.Wrap = (Character me, double original) => original * 2.0);                 // original factor or points
net.ScoreValue("interesting_courtier_selection_score", s =>
    s.AddAfter = me => 1.5);                                                     // keep original math, then add points
net.ScoreValue("my_new_score", s => s.Multiply = me => 1.25);                    // define a new name
net.ScoreValue("my_plain_score", s => { });                                      // neutral define (1.0 multiplier)
bool known = net.HasScoreValue("interesting_courtier_selection_score");          // exact-name map probe
```

`net.ScoreValue(name, body)` hands a `Ck2Net.Api.ScoreValue` builder to `body` during `Configure`; the chosen operation is queued and applied after `Configure` returns, in call order. `ScoreValue.Exists` is read-only and prefilled before the body runs: whether the engine's score-value name map already holds the exact name or a mode-5 define for the same name is already queued in this `Configure`. It does not inspect the modifier list - a `.txt` definition whose block has no script modifier still prefills `Exists` true and is refused at apply by the anchor rule. Set at most one of the five delegate members; none is neutral (a new name is defined as a 1.0 multiplier; an existing definition is left untouched). A body that sets two members is refused with an `ArgumentException` (the host rejects the mod with that line). `Multiply` is also how a new name is defined (mode 5); `Add`, `Set`, `Wrap` and `AddAfter` need an existing `.txt` definition with at least one modifier. `HasScoreValue(name)` answers `true` for a pending mode-5 define queued in this `Configure` or for the live engine map (`false` for a queued mode-1..4 call on a missing name); the pending set is cleared after apply and on discard. Modes 1-4 on a missing name stay not-found and are refused at apply with the existing line.

| Builder state | What runs |
| --- | --- |
| `s.Multiply = me => f` (existing name) | Replaces the anchor's contribution with `value * f(me)` at the anchor's position; the original modifier math does not run |
| `s.Add = me => f` | Replaces it with `value + f(me)` |
| `s.Set = me => f` | Replaces it with the absolute `f(me)` |
| `s.Wrap = (me, original) => g` | `g(me, original)` receives the anchor's original `+0x60` value divided by 1000 (a factor such as `1.5` when the anchor class is multiplicative, points such as `0.25` when it is additive) and returns the replacement applied the same way |
| `s.AddAfter = me => f` | Runs the original anchor apply slot, then adds `f(me)` |
| `s.Multiply = me => f` (new name) | Defines a new name in the engine map with one host multiplier modifier, for weighted blocks parsed after `Configure` |
| none set (new name) | Neutral define: the new name is a 1.0 multiplier |
| none set (existing name) | Leaves the definition untouched (no host registration) |
| `HasScoreValue(name)` | Whether the engine's score-value name map holds the exact name (or a mode-5 define is pending in the current `Configure`) |

A 23-slot modifier class vtable is copied through slot 22; the host reads slot 23 for every class and never calls it (the extra read is inside the guarded copy and safe for the 23-slot classes).

**The anchor is a `.txt` definition with at least one modifier.** At apply (after `Configure` returns) the host finds the named score value (`FUN_1409E3b50` style map lookup), takes its first modifier object as the anchor, copies the anchor's **own** class vtable (additive class `0x141072180` or multiplicative class `0x141072330`; no engine vtable is written), patches slots 19 and 20 (`+0x98` float apply for `ai_chance`/`ai_will_do`, `+0xA0` int apply for MTTH, `weight_multiplier`, `third_party_score`, `ai_acceptance`, `random_list` weights and scope-change `score_value`), and writes the host copy's address into the anchor object's first word (`*(void**)anchor`). A score value whose block holds no modifier has nothing shared to hook: registration is refused with one log line telling the author to add a placeholder modifier (`modifier = { factor = 1 }`) in the `.txt`. A name absent from the map is refused the same way. For a whole replace (multiply/add/set) the score value's other modifiers are neutered too, by the same host-copy mechanism and per their own class, because every referencing block copied all of their pointers. Wrap and add-modifier keep the other modifiers live.

**Units and stopping.** Factor `1.0` is neutral; points `1.0` is one point (one day for an MTTH base). The int family keeps the engine's thousandths math: the base is `points * 1000` and `points * 1000` is added, a multiply is `(int)((long long)value * (long long)(factor * 1000) / 1000)` (truncating like the engine), and `factor * 1000` is truncated to the engine's integer thousandths. The float family stays float with no int truncation: `value * (float)factor` or `value + (float)points`. After a host modifier writes its value, the engine's `stop when value <= 0` rule still applies (`keepGoing = 0` for a non-positive result). A body that throws, faults or returns a non-finite value is treated as identity (`factor` 1, points 0, or the original scalar for a wrap) with one log line; a missing scope character is identity too.

**Scope.** The body receives the evaluation context's character (`ctx + 0x48`): the option's character for `ai_chance`, the event character for MTTH, the candidate being scored in a scope-change `score_value` walk, and the AI's scope for the hardcoded acceptance blocks. `FROM`/`ROOT` are whatever that context holds, the same rule as every managed body.

**Wrap caveat for state-computed modifiers.** Wrap delivers the anchor's `+0x60` scalar and applies the returned value as multiply (multiplicative class `0x141072330`) or add (any other class). That equals the engine math for the multiplicative class and for `additive_modifier` (`0x141072180`); for the five state-computed `additive_*` classes (`0x1410723E8`, `0x141072560`, `0x141072620`, `0x1410726E0`, `0x1410724A8`) the original apply computes from game state and may not derive from `+0x60`, so wrap on those classes is approximate. Add-modifier calls the saved original apply slot and is unaffected.

**Global effect.** All referencing blocks share the identical modifier object pointers, so a registration changes every block that references the name - including the eight hardcoded AI acceptance blocks (`ask_for_excommunication_chance` and the rest). There is no per-block or per-caller scoping. Precedence between two mods naming the same score value is first registration wins, and the second is refused with one line naming the first mod. The anchor's class and position decide the ordering: additive classes are prepended at parse time, so an additive anchor sits at the front of the referencing block's modifier vector; a multiplicative anchor stays where the parse placed it.

**Rollback and failure.** A rejected mod's `Configure` never applies its score-value operations, so no anchor, entry or vtable is taken over and its bodies are never reachable; its pending define name is dropped with the queue. An operation applied at apply that the host refuses (missing name, duplicate, no anchor) releases its state and logs one line; a `Configure` that returned normally stays configured, matching every other deferred kind. While a live registration stands, a second mod's attempt is refused first-wins in apply order; the pending-set rule keeps `ScoreValue.Exists` and `HasScoreValue` right for a same-`Configure` follow-up on a defined name.

**Late load and scope-change `score_value`.** `Configure` runs after the script parse; the score-value operation applies right after `Configure` returns and no engine parse happens between the two, so the late-load limit is unchanged. A `.txt` reference to a name that did not exist at parse time was logged and dropped by the engine, so a name defined only with `ScoreValue` works only for blocks parsed after registration (a CK2NET-built weighted block or a later parse), not for shipped `.txt` files. A `score_value = { ... }` inline block in a scope-change effect (`any_courtier = { score_value = { ... } }`) is not a named map entry and cannot be overridden by name; a **named** score value referenced inside that inline block goes through the same map and is affected normally. A score value's own definition cannot reference another score value at top level.

**Stale tooltips.** Slots 17, 21 and 22 and the ai_chance tooltip builder still read the anchor's original `+0x60` factor/points, so a tooltip shows the original numbers after an override. That is accepted in this build.

## Custom modifiers

A custom modifier is a declared modifier key whose per-character value lives in C#, not in the engine's modifier list. `net.CustomModifier` declares the key at `Configure`: it declares the engine's `event_modifier` definition (the shared base block and an optional icon; the key is the localisation key) the way `net.EventModifier` does. Each character may then hold a custom block for that key, kept in CK2NET's own co-save section. At every character recalculation the declared base block and the character's custom block merge additively into one source block, so the value reaches the stat totals and prints its own line in the attribute and monthly prestige/piety breakdowns.

```csharp
// Configure: the definition (base +2 martial, icon 3) and the key's shared base block.
net.CustomModifier("example_arms_mastery", b => b.Martial = 2, 3);

// An event body: the character's own custom block, in script units.
me.SetCustomModifier("example_arms_mastery", b => b.Martial = 10);      // merged: base 2 + custom 10 = +12 martial
me.ChangeCustomModifier("example_arms_mastery", b => b.Martial -= 3);   // b is the current custom block
me.RemoveCustomModifier("example_arms_mastery");
bool held = me.HasCustomModifier("example_arms_mastery");
```

| Member | What it does |
| --- | --- |
| `net.CustomModifier(key, baseBody, icon = -1)` | Declares one custom modifier at `Configure`: the definition named after `key` (also its localisation key), the shared base block `baseBody` writes (`Action<ModifierBlock>`, script units; null for a base with no values) and an optional tooltip icon (below 0 writes no icon) |
| `me.SetCustomModifier(key, body)` | Replaces this character's custom block for `key` with a fresh block `body` writes; `true` when the block was stored |
| `me.ChangeCustomModifier(key, body)` | Hands the character's stored custom block to `body`, which reads and mutates it, and stores the result; `true` when the character had one and the changed block was stored, `false` with no change and no line when it had none |
| `me.RemoveCustomModifier(key)` | Drops the character's custom block for `key`; `true` when one was present and was removed |
| `me.HasCustomModifier(key)` | `true` when the character holds a stored custom block for `key` - the custom modifier's presence |

**Declaration.** The call is `EventModifier` with the base body applied to the definition's `Modifiers` block, and the icon set when one is given; the definition applies at the content append window with every other declaration. The declaration also keeps the base block beside the definition: the definition is never added as an engine modifier instance, and the engine's own definition block is not read back. A key is declared once per process across both surfaces: a second declaration of a key already declared (by the same mod or another, as a custom modifier or as a dynamic one) is refused with one warning line naming both mods and declares nothing; a declaration outside a mod's `Configure` is refused with one line; a null key throws `ArgumentNullException` and a blank key throws `ArgumentException`.

**The merge is additive, per slot, in the engine's x1000 ints.** `merged[slot] = base[slot] + custom[slot]`. A slot the custom block does not set holds 0 in the block's value form, so its custom contribution is 0 and the base stands; a custom 0 therefore cannot cancel a base value - a negative custom value lowers a base. `SetCustomModifier` replaces the whole custom block (it does not merge into the previous one) and never rewrites the base. The merged block is one source block per character and key: the tooltip shows one line named after the key with the summed value. The `ModifierBlock` a surface body writes is a standalone value block: typed slots and script keys store the engine's x1000 ints and read back in script units. Both the base block and the custom block carry the 191 built-in slots only. An income modifier changes the number only: the wealth tooltip has no breakdown, so no line is promised for it.

**Not an engine modifier.** `AddModifier` is never called for a custom key, so the character holds no engine modifier instance: `has_character_modifier` (and `Character.HasModifier`) answers false for the key, the engine's held-modifier list does not show it, and a custom modifier has no expiry. Nothing adds the declared definition as an instance either: a stray `AddModifier` of a custom key would have the recalculation sum the definition's base a second time.

**Invalidation.** A stored block sets no engine stale bit, so every successful `SetCustomModifier`, `ChangeCustomModifier` and `RemoveCustomModifier` calls `InvalidateModifiers` on the same character in the same call chain ([Modifier invalidation](#modifier-invalidation)): the new total is current when the call returns. The request is automatic; nothing else has to ask for it. `ChangeCustomModifier` and `RemoveCustomModifier` with nothing to change do nothing and request nothing.

**Refusals.** Every surface member answers `false` and writes nothing, with one deduped warning line, for a key no `net.CustomModifier` declared (the same refusal repeated for the same call and key logs once), an empty key, a call off the game thread, and an empty or invalid character handle. A `SetCustomModifier` or `ChangeCustomModifier` body that throws stores nothing: the character keeps its previous block.

**One internal provider for both surfaces.** CK2NET registers one modifier provider of its own (`ck2net_custom_modifier`) during the `Configure` of the first mod that declares a custom or a dynamic modifier. For the character being recalculated it contributes one `(key, merged block)` pair per held custom key and one `(key, evaluated block)` pair per held dynamic key ([Dynamic modifiers](#dynamic-modifiers)), in declaration order across both surfaces; a character with no custom block for a key gets no pair, so the base block alone is never contributed. The line is named after the key (the definition's localisation key). Mods do not register a provider for either surface.

**Persistence.** The per-character custom blocks live in CK2NET's own section of the co-save (`ck2net.custom_modifier`; the section name is reserved and a mod id that claims it is refused), keyed by character id and declared key, each value one `System.Int32[]` of `ModifierBlock.SlotCount` (191) stored ints. They are written with the game save and restored by the same load, like every other co-save entry. The values the provider contributes come from an in-memory mirror, never from the co-save: the provider runs on whichever thread recalculates the character and never touches the co-save. The mirror warms when the co-save load attaches its sections, so a loaded character contributes from the first recalculation after the load with no gap, and lazily on the first game-thread surface call for a load whose warm did not run on the load seam. A session reset, a load begin and an ironman load clear the mirror with the store.

**Threading.** The four surface members are game-thread only: a call off the game thread is refused with one line and changes nothing. The provider body reads only the mirror and the character handle's id, so it is safe on the thread that recalculates the character.

## Dynamic modifiers

A dynamic modifier is a declared modifier key whose slots are functions evaluated per character at every recalculation. `net.DynamicModifier` declares the key and its slot lambdas at `Configure`; no engine `event_modifier` definition is created. Each character then holds only **presence** for the key, kept in CK2NET's own co-save section. At every character recalculation the CK2NET provider evaluates each declared lambda for the character being recalculated into one source block, so the value follows the character's state without any per-character write and prints its own line in the attribute and monthly prestige/piety breakdowns.

```csharp
// Configure: each slot is a Func<Character, float> evaluated per character at every recalculation.
net.DynamicModifier("example_spellcraft_learning", b =>
{
    b.Learning = ch => ch.Learning * 0.5f;
    b.MonthlyCharacterPrestige = ch => 1.5f;
});

// An event body: presence only, no value argument.
me.AddDynamicModifier("example_spellcraft_learning");
me.RemoveDynamicModifier("example_spellcraft_learning");
bool present = me.HasDynamicModifier("example_spellcraft_learning");
```

| Member | What it does |
| --- | --- |
| `net.DynamicModifier(key, body)` | Declares one dynamic modifier at `Configure`: the key (also each contributed block's display name and localisation key) and the slot lambdas `body` sets on a `DynamicModifierBlock` (191 built-in slots, one `Func<Character, float>` each, script units; a null slot is unset and contributes 0) |
| `me.AddDynamicModifier(key)` | Records the character's presence for `key`; `true` when presence was newly added, `false` with no change and no line when it was already present |
| `me.RemoveDynamicModifier(key)` | Clears the character's presence for `key`; `true` when presence was present and removed, `false` with no change and no line when it was not |
| `me.HasDynamicModifier(key)` | `true` when the character holds presence for `key` |

**Declaration.** `DynamicModifierBlock` exposes the same 191 built-in slots as `ModifierBlock` (generated from the same slot table), each a `Func<Character, float>?` in script units. Nothing is written to the engine's modifier registry and no `event_modifier` is declared, so a dynamic key has no definition hover and no engine instance. A key is declared once per process across both surfaces: a second declaration of a key already declared - on the same surface or on the other one - is refused with one warning line naming both mods and declares nothing; a declaration outside a mod's `Configure` is refused with one line; a null key or null body throws `ArgumentNullException` and a blank key throws `ArgumentException`. A body that throws rejects the `Configure` before the key is declared.

**Presence only, no value-editing member.** A dynamic modifier has only `AddDynamicModifier`, `RemoveDynamicModifier` and `HasDynamicModifier`: there is no `Set` or `Change` member and no stored per-character value. Its values come only from the slot lambdas, re-evaluated for the character at every recalculation.

**Evaluation.** For each dynamic key the character holds, the CK2NET provider body evaluates every non-null slot lambda as `lambda(character)`, converts the script-unit result to the engine's x1000 int (`ModifierBlock.ToMilliUnits`), and returns one `(key, block)` contribution per held key. The block is built fresh at each recalculation: a slot whose lambda is null contributes 0, and a null slot in one key does not affect another. The stats show one line named after the key when a slot is non-zero.

**Merge rule.** A key is declared as one surface: `net.CustomModifier` and `net.DynamicModifier` cannot both declare the same key (the second declaration is refused with one line), so a dynamic key has no base block of its own and no per-key merge. Across keys and definitions, every contribution is a separate source block: the engine's recalculation sums every source block per slot, so a dynamic key's slots add up with any other modifier contributing the same slot (another dynamic key, a custom modifier, a base definition, a trait, a character modifier); nothing overwrites or cancels.

**A lambda that throws.** A slot lambda that throws is treated as 0 for that slot and the recalculation continues: the other slots of the block still evaluate and the block is still contributed. One warning line per key and slot names the key, the slot's script key and the exception; the line is not repeated on later recalculations for that key and slot. A lambda follows the provider's read-only contract: a pure function of the character (read handles, `HasTrait`/`HasFlag`, attribute reads); it runs on whichever thread recalculates the character, must not mutate the game, fire events, write the co-save or request a recalculation.

**Not an engine modifier.** `AddModifier` is never called for a dynamic key: `has_character_modifier` (and `Character.HasModifier`) answers false, the engine's held-modifier list does not show it, and it has no expiry.

**Invalidation.** Presence sets no engine stale bit, so a successful `AddDynamicModifier` or `RemoveDynamicModifier` calls `InvalidateModifiers` on the same character in the same call chain ([Modifier invalidation](#modifier-invalidation)): the evaluated values are current when the call returns. A call that changes nothing (`false` on a second `Add` or `Remove`) requests nothing. A lambda that reads a stat whose change already set the stale bit is refreshed by that recalculation without a surface call.

**Refusals.** Every surface member answers `false` and writes nothing, with one deduped warning line, for a key no `net.DynamicModifier` declared (a key declared only as a custom modifier is not a declared dynamic key; the same refusal repeated for the same call and key logs once), an empty key, a call off the game thread, and an empty or invalid character handle.

**One internal provider for both surfaces.** CK2NET registers one modifier provider of its own (`ck2net_custom_modifier`) during the `Configure` of the first mod that declares a custom or a dynamic modifier; it contributes both surfaces' blocks in declaration order ([Custom modifiers](#custom-modifiers)). Mods do not register a provider for either surface.

**Persistence.** The per-character dynamic presence lives in CK2NET's own section of the co-save (`ck2net.dynamic_modifier`; the section name is reserved and a mod id that claims it is refused), keyed by character id and declared key, each value one `System.Boolean` (`true`). Only presence is saved; the values are not - they are recomputed from the lambdas at the first recalculation after the load. The provider reads an in-memory mirror of the presence, never the co-save, and the mirror warms at the co-save load seam and lazily on the first game-thread surface call, the same way as the custom blocks ([Custom modifiers](#custom-modifiers)). A session reset, a load begin and an ironman load clear the mirror with the store.

**Threading.** The three surface members are game-thread only: a call off the game thread is refused with one line and changes nothing. The provider body and the slot lambdas run on whichever thread recalculates the character; they read only the mirror and the character handle.

## Modifier providers

A modifier provider is a pure function of a character that answers the modifier blocks the character should receive from C#, one `(name, block)` pair each. `Configure` registers it once; the host keeps the provider for the process so the character recalculation can ask every registered provider for its contributions.

```csharp
net.ModifierProvider("catalog", me =>
{
    var block = new ModifierBlock();
    block.Martial = 2;
    block["monthly_character_prestige"] = 0.05f;
    return new[] { ("cf_arms_mastery", block) };
});
```

| Member | What it does |
| --- | --- |
| `net.ModifierProvider(id, body)` | Registers the provider `body` under `id` for this mod and answers `id` |
| `body(Character me)` | `Func<Character, IReadOnlyList<(string Name, ModifierBlock Block)>>`: zero or more `(name, block)` pairs for that character. The name is the modifier definition name (its localisation key); the block is a `new ModifierBlock()` value |

**Two-phase, like every engine-facing registration.** The call is checked during `Configure` (a null id, an id outside the script-key text rule and a null body throw an `ArgumentException`), recorded, and the host entry is called after `Configure` returns, in call order with the other deferred members. The id follows the script-key text rule of [Names](#names): lower-case `[a-z0-9_.]`, no leading digit or hyphen, at most 511 bytes. An id is unique per mod: the second registration of the same id by the same mod is refused at apply with one log line and the first stands; another mod may use the same id. A refused registration releases its state and a rejected `Configure` registers nothing. There is no unregister.

**What reaches the host.** The registered body is the managed thunk the host calls per character: it evaluates `body`, and for each pair hands the host the name and the block's `ModifierBlock.SlotCount` (191) built-in slots in slot order as the engine's x1000 ints. `ModifierBlock.CopyMilli(Span<int>)` reads all 191 stored ints out at once; `GetMilli` and `TryGet` read one slot. An entry with no name or no block is skipped and the provider logs one line; a body that returns null delivers nothing; a body that throws delivers nothing and logs one line for that provider (once per provider, not once per character) naming the mod and the provider id.

**What the character recalculation does with it.** The engine's character recalculation (`0x1401B9300`, one call per recalculated character: the world-day pass, trait changes, effect bodies) is detoured after the engine's own reset and sum of the record's total modifier block. The detour calls its trampoline first, then asks every registered provider for that character. Each returned `(name, block)` becomes one source block of the engine's base modifier class: the display name at `+0x348` is the name localised as a localisation key with the key itself as the fallback, the 191 slots hold the block's x1000 ints, the has-value byte is cleared and the collapse flag is set. The block is appended to the total block's source list (`record+0x614+0x10`) and its slots are added into the cached total (`record+0x63c+4*slot`), so the name prints as its own line in the attribute and monthly prestige/piety breakdowns and the total equals the sum of the lines. Only the built-in slots are delivered: a script-defined key set on the block is not part of a contribution. A later contribution carrying the same name in the same pass merges into the block already pushed, giving one line per name per recalculation. A contribution touching slots 90/91/155/156 (fertility, health and their penalties) also rewrites the effective fertility and health fields from the total with the recalculation's own formula.

**Attribute byte arrays.** A provider value in an attribute slot (85..89, or its negative penalty slot 150..154) is current wherever the cached block slot is read: the hover breakdown and the script-visible attribute compare both read the block. The character sheet's displayed attribute goes through the engine attribute getter (`0x1401AD600`), which adds the two cached attribute byte arrays (`record+0x9d4`, `record+0x9bc`) on top of the base and the block's slot, and the engine's own recalculation writes those arrays before the detour runs. The arrays are therefore one recalculation behind the total and never include a provider's contribution, so a post-hook provider value may not reach the character sheet number through that getter.

**Ownership and the call contract.** A pushed block lives until that character's next recalculation, which clears the source list and releases every entry; a block whose push is refused is released immediately, so nothing leaks and nothing the list still holds is freed here. The provider runs on the thread that recalculates the character, and the world-day pass may recalculate on a day-phase worker thread: a provider body must be a read-only, re-entrant function of the character (read handles, `HasTrait`/`HasFlag`, attribute reads) and must not mutate the game, fire events, write the co-save or request a recalculation. A provider body that triggers a recalculation gets no second dispatch on that thread. A character without a record, or a process with no registered provider, costs no provider call. The hook needs the recalculation entry, the modifier block class and its helpers in the address library; when any is missing or the trampoline is absent it logs one line and refuses, and providers are then never called.

## Modifier invalidation

A character's stat totals are a cache: the engine's character recalculation (`0x1401B9300`) sums every source block into the record's total block (`record+0x614`) and the readers read that one cached block. The recalculation runs only when the record's stale bit `record+0xd6d & 0x10` is set and the dirty flush (`0x1401B8100`) runs. The engine's own `add_character_modifier` and `remove_character_modifier` set the bit and a companion byte and leave the flush to the daily per-character update, so a write made from C# is not in the totals until something requests the recalculation.

```csharp
me.InvalidateModifiers();
```

| Member | What it does |
| --- | --- |
| `me.InvalidateModifiers()` | Requests this character's modifier recalculation in the same call chain: sets the stale bit `record+0xd6d |= 0x10` and the companion byte `character+0x1c8 = 1` (the two the engine's own add and remove writers set, `0x1401B8160#L113-L118`, `0x1401B8410#L42-L49`), then calls the engine's dirty flush `0x1401B8100`, which runs the recalculation only when the bit is set (`0x1401B8100#L17-L20`). Answers `true` when the request was accepted and the flush ran the recalculation; `false` otherwise |

**What happens after a call.** The recalculation rebuilds the total from every source, so the result includes the character's modifiers, traits and every registered modifier provider's contributions (`0x1401B9300`). It is the same recalculation the daily update runs; a mod that writes a value the total depends on calls this to see the new total immediately instead of on the next day. The call is not a script key: it has no `.txt` word.

**Refusals.** The entry is game-thread only, like every write that touches the totals: a call off the game thread is refused with one log line and requests nothing. A dead or empty handle, a character without a record (it has no total block to rebuild), a load where the engine's dirty flush did not resolve and a fault each answer `false` with one log line and change nothing.

## Scope stack and event chain

Two different structures fill the context's chain slots; they are not one list of members. **The scope stack** is about THIS, `Prev` and `Root`. Each time the engine enters a scope it pushes it; `Prev` is one level up the stack, `Root` is the bottom, and THIS is the body's current scope. Worked example: a province trigger entering `owner` then `top_liege` has THIS = `top_liege`, `Prev` = `owner`, `PREVPREV` = `ROOT`. In C# the body's `me` parameter is THIS; there is no `This` member. **The event chain** is a different structure: `From` is who fired this event or decision (the caller), `Fromfrom` is that caller's caller, up to four hops. It is meaningful only when another event or decision fired this one - an event fired by an on_action has no event-chain `From`, it has what the action supplies. `ROOT_FROM` in script is shorthand for `ROOT = { FROM = { } }`, not `Fromfrom = { FROM = { } }`.

| Member | Structure | Reads, and when it is empty |
| --- | --- | --- |
| `Root` | scope stack, bottom | the context's root slot, then that context's character. Empty when the slot is null, or when the target has no character (a character-scoped root whose slot self-links answers THIS) |
| `Prev` | scope stack, one level up | the context's prev slot, then its character. Empty when the slot is null or self-links (top of the stack) |
| `From` | event chain, one hop | the context's from slot, then its character. Empty when the slot is null or self-links. For a fired event this is the caller (see [Firing](#firing)) |
| `Fromfrom` | event chain, two hops | the from slot twice, then the second hop's character. The self hop fails and a context with no character answers empty |
| `FromfromTitle` | event chain, two hops, title slot | the same two hops, then the second hop's title pointer; empty on a null hop, self hop or null slot |

### What a managed body sees

A managed body does not push a scope stack and is not entered by the parse: the engine calls its clause's Evaluate or Execute with its current evaluation context. The host takes `me` from that context's character slot and reads the chain slots above through the call's context; nothing in the host sets those slots for the managed body. So inside a managed body `me.Prev` is whatever the engine had in the prev slot at that moment, `me.Root` whatever it had in the root slot, and `me` is the context's character. A fresh context's copy starts all three chain slots pointing at itself, and the building browser's stack literals set them explicitly: with a self-link, `Prev` and `From` read as the empty handle, and a character-less root (the building province) makes `Root` empty too. A reused context can carry old chain pointers; a managed body has no stack of its own and must not assume one was pushed for it. What the engine actually put there is the clause kind's value in the tables below.

### Does a fire from C# fill the event chain's From?

Yes. `Character.FireEvent` builds the same pre-arm context a script `character_event = { id = X }` does: a shallow clone of the calling context with its character slot set to the receiving character, its root and prev slots self-linked, and its from slot a chain copy of the firing body's base scope. At the top of the fired event, THIS and ROOT are the receiving character, PREV is the fired event itself at the top (a managed body's `me.Prev` reads that self-link as the empty handle; script's outermost `prev` resolves it as THIS), and FROM is the firing body's base scope - the event chain's caller. A fire from a C# body is such a fire: the receiver is THIS/ROOT, not FROM. `chain => { chain.FROM = sender; }` replaces the FROM node's character; THIS/ROOT/PREV keep the default, and the delayed form keeps the default chain. An on_action fire is not this path: it has no event-chain FROM and supplies what the action supplies.

### What each clause kind puts in the slots

`Prev` stays the scope stack's one-up slot; the tables name `Root` (the scope stack's bottom) and `From` (the event chain's caller, with `Fromfrom` one hop further).

| Clause kind | ROOT (scope stack bottom) |
| --- | --- |
| Event (clauses inside a fired event) | the receiving character (the on_action case has what the action supplies) |
| Decision | decision taker |
| Targeted decision | targeted decision target (the taker is in FROM) |
| Objective | objective plotter |
| CB | CB claimant |
| Building | building province - a province-scoped root, not a character scope, so `Character.Root` answers the empty handle and `ScopeProvince` carries the province |
| job_action | job_action councillor |

| Clause kind | FROM (event chain caller) | FROMFROM |
| --- | --- | --- |
| Event | event sender - the firing event/decision's base scope, or an explicit `chain.FROM`; an on_action fire has no event-chain FROM, it has what the action supplies | the sender's own FROM (the caller's caller) |
| Targeted decision | targeted decision taker | - |
| Objective | objective target | - |
| CB | CB defender | - |
| Building | building baron - the ruler character context | the holding: the FROM context's title, the holding title (`FromfromTitle`); `Fromfrom` as a Character is empty there |
| job_action | job_action ruler | - |

## Threading

A hook body runs on the game thread, synchronously to completion. The HTTP server runs handlers on its own threads; a handler must not touch game objects or handles from there. Use `request.OnGameThread(() => ...)` to marshal work to the pump tick and wait for a copied plain value; the job carries the route's mod id as its caller attribution, resolves characters with `Characters.ById(id)` without a body context, and runs context-dependent calls inside `Character.InScope` (see [Running outside a body](#running-outside-a-body)). `me.Random` is game-thread only: the state advances in call order on the game thread, and a call from another thread is refused with one log line answering `min` without touching the stream. Co-save entity calls, collective lookups and the world collections (`net.Characters`, `net.Provinces`, `net.Titles`) are game-thread only; global `net.Get`/`Set`/`TryGet`/`Has` run under the store lock but still need an ambient mod, so an HTTP route reaches them through `request.OnGameThread(...)` as well (see [The co-save](#the-co-save) and [The world as ids](#the-world-as-ids)). The full HTTP thread-safety contract is in [ck2net-http.md](ck2net-http.md).

## HTTP routes

`net.HttpApi` is a view of the host's HTTP route table, usable in `Configure`: `MapGet`, `MapPost`, `MapPost<TBody>`, the async variants and `Group(prefix)`. A handler returns `HttpResult.Ok(...)`, `Created`, `Accepted`, `NoContent`, `BadRequest`, `NotFound`, `Conflict`, `Unavailable` or `Error`; `HttpRequest` carries `Route`, `Query`, `RouteValue`, `QueryValue`, `Body<T>`, `IsOnGameThread` and `OnGameThread`. Registration outside `Configure` is refused; a duplicate method and template is refused with one line naming the mod that registered it first. Routes answer from the moment the managed host starts, while mod `Configure` waits for the script registry.

```csharp
net.HttpApi.MapGet("/example/status", request =>
    HttpResult.Ok(new { ready = true }));

// ExampleBody is a plain class with a public Value property.
net.HttpApi.MapPost<ExampleBody>("/example/echo/{tag}", (request, body) =>
    HttpResult.Ok(new { tag = request.RouteValue("tag"), value = body.Value }));
```

The route reference, the built-in `/game/*` routes, the port and bind rules and the threading contract are in [ck2net-http.md](ck2net-http.md).

## Keybinds

`net.Keybinds` is the keybind surface backed by `ck2keybind.dll`. It lists the GUI, engine and mod actions, reads and changes chord overrides, drives native chord capture, and lets a mod register its own actions. Chords use the canonical grammar `CTRL+ALT+SHIFT+KEY`; `""` is unbound, `SHIFT+V` and `V` are different chords, and the reserved toggle chord (`F10` by default) cannot be assigned to an action.

```csharp
using Ck2Net.Api;

[Ck2NetMod("mymod")]
public sealed class MyMod : Ck2NetMod
{
    public override void Configure(ICk2Net net)
    {
        KeybindApi keys = net.Keybinds;

        // Register a custom action during Configure. The id carries the mod-id prefix;
        // the action appears in the keybindings page and is rebindable like a built-in one.
        KeybindActionHandle? open = keys.RegisterAction(
            id: "mymod_open_panel",
            label: "Open my panel",       // literal or a localisation key
            defaultChord: "CTRL+ALT+P",
            handler: () => net.Log("mymod: panel opened by keybind"));

        if (open is null)
            net.Log("mymod: custom keybind refused: " + keys.LastError);

        // Rebind a built-in action, then return to its shipped chord.
        KeybindResult result = keys.SetChord("mapmode_realms.shortcut", "CTRL+SHIFT+W");
        if (result != KeybindResult.Ok)
            net.Log("mymod: bind refused: " + keys.LastError + " (" + result + ")");

        keys.ToggleRequested += () => net.Log("mymod: toggle pressed");
        keys.CaptureCompleted += capture =>
            net.Log("mymod: capture " + capture.ActionId + " " + capture.Result + " " + capture.Chord);
    }
}
```

| Member | Meaning |
| --- | --- |
| `Available`, `LastError`, `ToggleChord` | whether `CK2KEYBIND` is loaded, the last refusal text, and the reserved toggle chord |
| `Actions` | snapshot of every action row: `Id`, `Group`, `Label`, `Kind`, `Source`, `Property`, `DefaultChord`, `CurrentChord`, `IsOverride`, `Divergent`, `DeclarationCount`; refreshed after each successful change and after a native config reload |
| `SetChord(actionId, chord)` | sets an override; the default chord clears it and `""` binds unbound |
| `ResetChord(actionId)`, `ResetAll()` | remove one override or every override (the toggle stays) |
| `MenuOpen` | native menu-open flag that gates key suppression and capture |
| `BeginCapture(actionId)`, `CancelCapture()` | arm or cancel native capture; the menu must be open |
| `CaptureCompleted` | `KeybindCapture { ActionId, Chord, Result }`; the result is never applied automatically, call `SetChord` |
| `ToggleRequested`, `BindingsChanged` | events raised on the game thread after a toggle press, a successful change or a native config reload |
| `RegisterAction(id, label, defaultChord, handler)` | registers a custom action during `Configure`; returns a handle with `Id`, or `null` on refusal |

`RegisterAction` refuses an id without the `<modId>_` prefix, an invalid id or chord, a duplicate (first wins), and registration outside `Configure`; every refusal returns `null` with one log line and `LastError`. A null or empty `id` or a null `handler` throws `ArgumentNullException` before any native call. Custom actions use the `<modId>_<name>` id grammar (`[a-z0-9_]`, at most 63 bytes), appear with `Kind = Mod`, `Source = group = <modId>` and `Property = "custom"`, and are rebindable, resettable and persisted by id like built-in actions.

All keybind calls run on the game thread: HTTP route handlers reach them through `request.OnGameThread(...)`. Native callbacks and custom action handlers are queued to the next game-thread pump tick, never run inline from the native callback or on an HTTP thread. When `CK2KEYBIND` reloads `keybinds.json` (including the active-user-directory reload after mods mount), its native `bindingsChanged` callback is queued the same way; the host then refreshes the `Actions` snapshot and raises `BindingsChanged`. A handler exception is logged once and contained; the action stays registered. While the menu is open or a capture is armed, custom actions do not fire. Without the native plugin the game keeps running, `Available` is false and the surface answers empty or `Unavailable`.

Module details (action table, chord grammar, input engine, flat C ABI, persistence): [ck2keybind/README.md](../ck2keybind/README.md).

## Reading a memory image

`Ck2Net.Surface` can also answer the same member questions from a **memory image**: one minidump of the process, read offline, with no game running. This is a maintainer and reverse-engineering tool, not part of using the API.

```
dotnet run --project ck2net\Surface\Ck2Net.Surface.csproj -c Release -- --image [image directory]
dotnet run --project ck2net\Surface\Ck2Net.Surface.csproj -c Release -- --run <out.csv> [image dir]
dotnet run --project ck2net\Surface\Ck2Net.Surface.csproj -c Release -- --diff <old.csv> <new.csv>
dotnet run --project ck2net\Surface\Ck2Net.Surface.csproj -c Release -- --expect <run.csv> [witness.csv]
```

An image directory holds the capture and its `image.json` manifest; no capture is in this repository (a directory argument or `CK2NET_IMAGE` names one you made). Without one, `--image` reports a skip. Fixed character fields, titles and hand rows are served; writes, live registries, walks, vtable calls, registrations, fires and game-thread entries are refused by name, one line per (entry, reason). A read failure is named (`not in the image` or `runs past the end of the dumped range`), never answered as zero. Values are evidence of what a member holds, not proof of where it lives.

## Testing without the game

No game is needed to build or test a mod. From the repository root:

```
ck2se build               # build everything, stage dist\
ck2se test                # build + every Tier A (game-free) suite
ck2se host                # host, Api, fixtures, sample
ck2se host --run          # + fixture runs, sample run, sample witness
```

From PowerShell prefix the commands with `.\` (`.\ck2se test`). `ck2se test` runs the Surface `--self-test` and `--validate`, the compatibility harness, the host fixture runs, the sample witnesses, and the other Tier A suites. `ck2se host --run` loads the built sample from `build\ck2net-fixtures\mods\hearthlight` and writes its log to `%TEMP%\hearthlight-host-run.log`. These harnesses prove load, registration and shape; only a run inside the game proves live behaviour. Test tiers, requirements and output layout are in [testing.md](testing.md) and [build.md](build.md). To run a mod in the game, start the game through `CK2SE.exe` with `-mod <mod>` (the bare mod name, last on the command line) so CK2NET loads its assembly, and tick the mod in the CK2 launcher's mod list so the game mounts its localisation and script files too. The `CK2NET` plugin itself is a core plugin and needs no `-mod` entry. See [README.md](../README.md) for install and launch.

## Host ABI

[ABI.md](ABI.md) is the generated table of the native/managed host contract. A mod author never needs it; it is for maintaining the host. Append rows to `ck2net/gen/abi.csv` and regenerate with `gen-abi`; `ck2se build` runs the check (see [generators.md](generators.md) and [releasing.md](releasing.md)).

## Legal and licensing

CK2SE and CK2NET are unofficial, fan-made projects, not affiliated with or endorsed by Paradox Interactive. Crusader Kings II is a trademark of Paradox Interactive. Game files and assets are not part of this repository; users must own a legitimate copy of the game. CK2SE and CK2NET are licensed under the MIT + NO CLAUDE License (MITNC-1.0); see [LICENSE](../LICENSE) and [NOTICE](../NOTICE).
