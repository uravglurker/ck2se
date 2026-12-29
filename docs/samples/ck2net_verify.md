# CK2NET Verify

A verification sample mod for CK2NET: a probe registry, its HTTP routes, script keys that
mirror the probes, and one declared event modifier. Each probe proves a small capability on
a live character and reports pass or fail with a short detail line.

- mod id: `ck2net_verify` (prefixes every script trigger and effect key)
- assembly: `ck2net_verify.dll`
- no events or decisions; the probe registry is the content

## Feature map

| Feature | File |
| --- | --- |
| `Configure`, probe registration, declared event modifier, startup log line | `Ck2NetVerifyMod.cs` |
| Probe contract (id, title, run, pass/fail result) and registry | `Probes/Probe.cs`, `Probes/ProbeRegistry.cs` |
| Trait probe | `Probes/TraitProbe.cs` |
| Character modifier probe, including the declared event modifier check | `Probes/CharacterModifierProbe.cs` |
| Job title probe, declared job title and shipped-title clause attach/replace | `Probes/JobTitleProbe.cs` |
| Law definition probe, declared law_group/law and shipped-law scalar write | `Probes/LawDefinitionProbe.cs` |
| Law clauses probe, declared-law clauses/weighted blocks and shipped-law clause replacement | `Probes/LawClausesProbe.cs` |
| Succession voting probe, declared definition and shipped definition modification (registration only) | `Probes/SuccessionVotingProbe.cs` |
| Scripted score value probe, placeholder .txt override and defined name resolution | `Probes/ScriptedScoreValueProbe.cs` |
| Placeholder scripted score value anchor in `common/scripted_score_values` | `common/scripted_score_values/ck2net_verify_scores.txt` |
| HTTP routes `GET /ck2net_verify/probes` and `POST /ck2net_verify/run` | `Probes/ProbeRoutes.cs` |
| Script keys under `ck2net_verify_` | `Hooks/VerifyHooks.cs` |
| Localisation for the declared event modifier | `localisation/ck2net_verify.csv` |
| Launcher descriptors and mod entry point | `descriptor.mod`, `launcher.mod`, `mod.json` |
| Build, test-host run and sample witness | root `ck2se` CLI (`test`, `host --run`) |

## Probes

| Id | Area | Title | What it proves | Needs the live game |
| --- | --- | --- | --- | --- |
| `traits` | traits | Character trait add and remove round trip | On the target character: `AddTrait("brave")` then `HasTrait("brave")` is true and `Traits` contains the trait id; `RemoveTrait("brave")` then `HasTrait("brave")` is false; the character's prior state is restored at the end | yes |
| `character_modifiers` | character modifiers | Character modifier add and remove, including a declared event modifier | On the target character with the shipped modifier `student_of_strategy`: `AddModifier(name, 5)` then `HasModifier` true; remove returns and `HasModifier` false; `AddModifier(name)` (permanent) then `HasModifier` true; remove and clean up, restoring any prior state. Then probes whether `AddModifier` accepts the mod's `net.EventModifier` declaration and `HasModifier` sees it; a refused declaration fails the probe with the detail and is not reported as a pass | yes |
| `job_titles` | job titles | Job title declaration, shipped-title clause attach and replace | Calls `HasJobTitle` with the declared job title `ck2net_verify_probe_job` and the shipped `job_chancellor`; the declared title's fields, action list and clauses and the two shipped-title installs (`Allow` Attach, `GainEffect` Replace) were recorded at `Configure`. Passes when the character holds at least one of the two names, so the engine's resolution path is observed; when it holds neither the probe reports a fail detail saying the live state needs a granted job title (the registration and clause installs still happen and are logged) | yes |
| `law_definition` | law definitions | Law group and law declaration with scalar fields, plus a shipped-law scalar write | Calls `HasLaw` with the declared law `ck2net_verify_probe_law` and the modified shipped law `crown_authority_2`; the declared law_group/law (section Laws, group, icon/major/show_as_title/opinions/levy, section flags) and the scalar write onto the shipped law were recorded at `Configure`. Passes when the character holds at least one of the two laws, so the engine's law registry is observed; when it holds neither the probe reports a fail detail saying the live state needs a title holding the law (the declarations still happen and are logged) | yes |
| `law_clauses` | law clauses | Law clause/weighted-block registration on a declared law and a shipped law (execution not observed) | Calls `HasLaw` with the declared law `ck2net_verify_probe_law` and the shipped `crown_authority_2`; the declared law's `Potential`/`Allow`/`Effect` clauses and `AiWillDo`/`DefaultSelection` weighted blocks and the shipped law's `Allow`/`Effect` clause replacements were recorded at `Configure`. Passes when the character holds at least one of the two names; the detail states explicitly that only registration was recorded and clause execution was not observed by this probe. When the character holds neither law the probe reports a fail detail saying the live state needs a title holding one of the laws (the declarations and clause installs still happen and are logged) | yes |
| `succession_voting` | succession voting | Succession voting definition and shipped definition modification (registration only) | Reports fail with a detail that `Configure` recorded the declared `ck2net_verify_probe_voting` (score blocks, elector selection with max_amount, one stance and candidate_trigger) and the shipped `feudal_elective` modification (elector_selection replacement and candidate_trigger Attach), and that this build has no read surface observing the token-keyed registry or evaluating a replaced block - so only registration is recorded and engine resolution needs the live game | yes |
| `scripted_score_values` | scripted score values | Scripted score value override and definition (name-map resolution; evaluation not observed) | Calls `net.HasScoreValue` on the `.txt` placeholder `ck2net_verify_probe_score` (overridden in `Configure` with a multiply body) and the defined `ck2net_verify_probe_defined_score` (`net.ScoreValue`); passes when both resolve in the engine name map and states explicitly that evaluation inside a weighted block needs a block parsed in the live game and was not observed by this probe | yes |

The shipped modifier `student_of_strategy` is defined in the game's
`common/event_modifiers/00_event_modifiers.txt` lines 2492-2495 (`icon = 2`, `martial = 1`).

The declared event modifier is `ck2net_verify_probe_modifier` (`Icon = 1`,
`Modifiers.MonthlyCharacterPiety = 0.05f`), registered in `Configure` through
`net.EventModifier`.

The declared job title is `ck2net_verify_probe_job`: `TitleKey`/`TitleFemaleKey`, `Attribute`
`Martial`, script-unit `MonthlySalary`/`MonthlyPrestige`/`Dignity`, `OpinionEffect`, `IsVoter`,
one action (`action_improve_relations`) and `Allow`/`GainEffect` clauses. The shipped
`job_chancellor` gains a managed `Allow` clause with `ClauseInstall.Attach` (the original body
stays and ANDs with `me.IsLanded`) and a managed `GainEffect` clause with
`ClauseInstall.Replace` (the original body is destroyed and replaced by a flag write). The
Replace is destructive for the process lifetime, as documented in `ck2net.md`.

The declared law group is `ck2net_verify_probe_law_group` (`LawType.Realm`, left/right keys,
slider sprite) and the declared law is `ck2net_verify_probe_law` (`Section.Laws`, group
`ck2net_verify_probe_law_group`, `Icon = 5`, `ShowAsTitle`, `Major`, `Default`, `IsHighPrio`,
`Ai`, `AiCheckInterval = 120`, `DemesneSize = 4`, `VassalLimit = 2`, opinions and
`Modifiers.CastleVassalMinLevy = 0.02f`). It also carries managed `Potential`, `Allow` and
`Effect` clauses and `AiWillDo` (`Factor = 0.5f`) and `DefaultSelection` (`Factor = 1.0f`)
weighted blocks. The shipped `crown_authority_2` gets a scalar write onto its existing object
(`VassalOpinion = 15`, `CityOpinion = 12`) and replacements for its `Allow` and `Effect`
clauses (`me => me.IsLanded` and a flag write). The group and law are linked through
`FUN_14046B770`, with the 13 ctor flags written from `Section`.

The declared succession voting definition is `ck2net_verify_probe_voting`:
`CandidateVoteScore` (`Factor = 2`), `ElectorSelection` (`Factor = 1`, `MaxAmount = 5`),
`ElectorVoteStrength` (`Factor = 3`), one `ElectorStance` (`Name = "ck2net_verify_probe_stance"`,
`Icon = 1`, `Factor = 1`) and a `CandidateTrigger` (`me => me.IsLanded`). The shipped
`feudal_elective` gets an `ElectorSelection` replacement (`Factor = 1`, `MaxAmount = 7`) and a
`candidate_trigger` Attach through `net.DefinitionClause("succession_voting", "feudal_elective",
"candidate_trigger", ClauseInstall.Attach, me => me.IsLanded)`.

The sample's `.txt` placeholder is `ck2net_verify_probe_score` with one
`modifier = { factor = 1 }` anchor in `common/scripted_score_values/ck2net_verify_scores.txt`.
`Configure` overrides it with `net.OverrideScoreValue` (multiply by 2 when landed, 1 otherwise)
and defines `ck2net_verify_probe_defined_score` with `net.ScoreValue` (factor 1.5). The placeholder
is the anchor the override takes over; without a modifier in its definition the registration is
refused with one log line. A name defined only in C# works only for weighted blocks parsed after
`Configure`; shipped `.txt` references were dropped at parse. The sample does not ship a block
referencing either name, so the probe checks map resolution (`HasScoreValue`) rather than
evaluation.

The game-free test-host stand-in accepts the sample's `net.JobTitle`, `net.JobTitleClause`,
`net.Law` (including `SetDefinitionClause` for inline law clauses and `SetLawClause` for
pointer/weighted members) calls at the table boundary and logs them, but it has no live title
database or law registry, so it proves load, registration, the script keys and the sample
witness only. The job-titles probe itself is a live-game check: run it against a character that
holds a job title. The live game answers its full pass/fail result and shows the append and
clause-install lines in the core log. The law-definition and law-clauses declarations also go
through the sample's content path at the table boundary; the probes themselves are live-game
checks and report the same honest detail when the character's realm holds neither law. The
`law_clauses` probe checks only that the registrations were recorded and that `HasLaw` resolves
the names; it does not observe clause execution and says so in its detail.

## HTTP routes

The mod registers two routes through `net.HttpApi`; no engine call runs on the HTTP thread.

- `GET /ck2net_verify/probes` lists the registry in registration order:

  ```json
  [ { "id": "traits", "title": "Character trait add and remove round trip" },
    { "id": "character_modifiers", "title": "Character modifier add and remove, including a declared event modifier" },
    { "id": "job_titles", "title": "Job title declaration, shipped-title clause attach and replace" },
    { "id": "law_definition", "title": "Law group and law declaration with scalar fields, plus a shipped-law scalar write" },
    { "id": "law_clauses", "title": "Law clause/weighted-block registration on a declared law and a shipped law (execution not observed)" },
    { "id": "succession_voting", "title": "Succession voting definition and shipped definition modification (registration only)" },
    { "id": "scripted_score_values", "title": "Scripted score value override and definition (name-map resolution; evaluation not observed)" } ]
  ```

- `POST /ck2net_verify/run` runs every probe on the game thread (`request.OnGameThread`) and
  returns an array:

  ```json
  [ { "id": "traits", "title": "Character trait add and remove round trip",
      "pass": true, "detail": "trait 'brave' (id ...): had=False, ..." } ]
  ```

  The target character id is optional: send `{"character": 42}` in the JSON body or
  `?character=42` on the query string. With neither, the route uses the active player
  character (the first live non-AI character). Character-scoped probes resolve it with
  `Characters.ById` and run inside `Character.InScope`. A non-positive or malformed id is
  `400`; an unknown character id, or no active player when no id is given, is `404`.

```
curl.exe -s http://127.0.0.1:1066/ck2net_verify/probes
curl.exe -s -X POST http://127.0.0.1:1066/ck2net_verify/run -H "Content-Type: application/json" -d "{\"character\":42}"
curl.exe -s -X POST "http://127.0.0.1:1066/ck2net_verify/run?character=42"
```

## Script keys

| Key | Kind | Behaviour |
| --- | --- | --- |
| `ck2net_verify_probe_liege_live` | trigger | `Character.Scope<Character>("liege").IsValid`: whether the scope character has a live liege |
| `ck2net_verify_probe_trait_has` | trigger, string value (`= brave`) | `Character.HasTrait` for the named trait |
| `ck2net_verify_probe_modifier_has` | trigger, string value (`= student_of_strategy`) | `Character.HasModifier` for the named modifier |
| `ck2net_verify_probe_traits` | effect (`= yes`) | Runs the `traits` probe on the scope character and writes one core log line `ck2net_verify: probe 'traits' pass\|fail - <detail>` |
| `ck2net_verify_probe_modifiers` | effect (`= yes`) | Runs the `character_modifiers` probe on the scope character and writes the same log line with the probe's area |
| `ck2net_verify_probe_job_titles` | effect (`= yes`) | Runs the `job_titles` probe on the scope character and writes the same log line with the probe's area |
| `ck2net_verify_probe_law_definition` | effect (`= yes`) | Runs the `law_definition` probe on the scope character and writes the same log line with the probe's area |
| `ck2net_verify_probe_law_clauses` | effect (`= yes`) | Runs the `law_clauses` probe on the scope character and writes the same log line with the probe's area |
| `ck2net_verify_probe_succession_voting` | effect (`= yes`) | Runs the `succession_voting` probe on the scope character and writes the same log line with the probe's area |
| `ck2net_verify_probe_scripted_score_values` | effect (`= yes`) | Runs the `scripted_score_values` probe on the scope character and writes the same log line with the probe's area |

## Build and test

```
ck2se test
```

`ck2se test` builds the sample, loads it through `test-host.exe` and checks its declarations
with `Ck2Net.Surface --sample-witness`; the test-host log is
`%TEMP%\ck2net-verify-host-run.log`. From PowerShell prefix with `.\`.

CK2NET Verify is developer material: it is not in the release archive and `ck2se deploy` does
not copy it. `ck2se deploy` installs the runtime files into `--install-dir`
(default `<Documents>\Paradox Interactive\Crusader Kings II\ck2se`). To run it in a game
from a source checkout, build (`ck2se build`), deploy the runtime (`ck2se deploy`) and copy
the sample's mod files into `<ModsRoot>` (default
`<Documents>\Paradox Interactive\Crusader Kings II\mod`):

```
samples\ck2net_verify\launcher.mod                           -> <ModsRoot>\ck2net_verify.mod
samples\ck2net_verify\descriptor.mod                         -> <ModsRoot>\ck2net_verify\descriptor.mod
samples\ck2net_verify\localisation\ck2net_verify.csv         -> <ModsRoot>\ck2net_verify\localisation\ck2net_verify.csv
samples\ck2net_verify\common\scripted_score_values\ck2net_verify_scores.txt -> <ModsRoot>\ck2net_verify\common\scripted_score_values\ck2net_verify_scores.txt
samples\ck2net_verify\bin\Release\net10.0\ck2net_verify.dll  -> <ModsRoot>\ck2net_verify\ck2se\net\ck2net_verify.dll
samples\ck2net_verify\bin\Release\net10.0\ck2net_verify.deps.json -> <ModsRoot>\ck2net_verify\ck2se\net\ck2net_verify.deps.json
samples\ck2net_verify\mod.json                               -> <ModsRoot>\ck2net_verify\ck2se\net\mod.json
```

Enable the assembly when launching through CK2SE with `-mod ck2net_verify` (bare mod name,
last on the command line), and tick CK2NET Verify in the launcher's Mods tab so the game
mounts its localisation and `common/scripted_score_values`. `-mod` alone loads the managed
assembly; when the game already has a `last_mods=` list it does not mount the mod's `.txt`
files, and the score-value override is refused (`score value
'ck2net_verify_probe_score' ... is not defined in common/scripted_score_values - refused`).
`CK2NET` is a core plugin beside `ck2se.dll`; there is no separate `ck2net` mod.

Overriding the Api folder for a build:

```
dotnet build samples\ck2net_verify\ck2net_verify.csproj -p:Ck2NetApiDir="<folder holding ck2net.api.dll>"
```

`CK2SE_DIR` is accepted too; `CheckApi` stops the build with that instruction when no Api
copy resolves.

## Running it in game

After starting a game session with the mod loaded, list the probes and run them against the
player character (or pass a character id):

```
curl.exe -s http://127.0.0.1:1066/ck2net_verify/probes
curl.exe -s -X POST http://127.0.0.1:1066/ck2net_verify/run
```

The six observable probes must answer `"pass": true` in the live game once their prerequisites hold
(a character holding a job title for `job_titles`, a character whose realm holds one of the two laws
for `law_definition` and `law_clauses`, the placeholder `.txt` mounted for `scripted_score_values`).
The two law probes pass when the target character's realm holds either the declared law or the
modified shipped `crown_authority_2`; `job_titles` passes when the target holds either the declared
job title or `job_chancellor`. Those are separate roles: when the active player holds neither, pass
a character id whose precondition holds, or switch the active player with
`POST /game/character/{id}/play`.
The `succession_voting` probe reports the registration-only boundary and needs the live game for any
engine resolution check; it always answers `"pass": false` in this build, and its detail is static
(it does not inspect the registry, so it reports the same boundary even when a declaration is
omitted).
Known live failure: declaring the shipped `feudal_elective` `ElectorSelection` replacement
(`net.SuccessionVoting("feudal_elective", v => { v.ElectorSelection = new ElectorSelection
{ Factor = 1, MaxAmount = 7 }; })`) crashes `CK2game.exe` during the launch tick after
`POST /game/load`, after `ck2net: game load launch: ... armed the frontend launch`. The declared
`ck2net_verify_probe_voting` definition and the `candidate_trigger` Attach load cleanly. Until the
shipped-block replacement is fixed, omit that one declaration in a diagnostic run to exercise the
other probes.
The modifier probe's detail also records whether `add_character_modifier` accepted the declared
event modifier `ck2net_verify_probe_modifier`; when it does not, the probe reports
`"pass": false` with the observed booleans in `detail`. The job-title probe passes when the
target character holds the declared job title or `job_chancellor`; otherwise its detail says
which side answered false and that a granted job title is needed to observe the live resolution.
The law-definition probe follows the same rule for the declared law and the modified shipped
law `crown_authority_2`.
