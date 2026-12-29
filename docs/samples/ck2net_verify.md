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

The shipped modifier `student_of_strategy` is defined in the game's
`common/event_modifiers/00_event_modifiers.txt` lines 2492-2495 (`icon = 2`, `martial = 1`).

The declared event modifier is `ck2net_verify_probe_modifier` (`Icon = 1`,
`Modifiers.MonthlyCharacterPiety = 0.05f`), registered in `Configure` through
`net.EventModifier`.

The game-free test-host stand-in runs the sample's probe effects against its fixture character:
the shipped `student_of_strategy` modifier steps are answered there, while the trait probe has
no trait registry and the declared event modifier is not in the stand-in's fixed modifier
registry, so both probes report a fail detail that names the missing live state. The test-host
run proves load, registration, the script keys and the sample witness; run the probes in a live
game for the full pass/fail result.

## HTTP routes

The mod registers two routes through `net.HttpApi`; no engine call runs on the HTTP thread.

- `GET /ck2net_verify/probes` lists the registry in registration order:

  ```json
  [ { "id": "traits", "title": "Character trait add and remove round trip" },
    { "id": "character_modifiers", "title": "Character modifier add and remove, including a declared event modifier" } ]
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
samples\ck2net_verify\bin\Release\net10.0\ck2net_verify.dll  -> <ModsRoot>\ck2net_verify\ck2se\net\ck2net_verify.dll
samples\ck2net_verify\bin\Release\net10.0\ck2net_verify.deps.json -> <ModsRoot>\ck2net_verify\ck2se\net\ck2net_verify.deps.json
samples\ck2net_verify\mod.json                               -> <ModsRoot>\ck2net_verify\ck2se\net\mod.json
```

Enable the assembly when launching through CK2SE with `-mod ck2net_verify` (bare mod name,
last on the command line), and tick CK2NET Verify in the launcher's Mods tab so the game
mounts its localisation. `CK2NET` is a core plugin beside `ck2se.dll`; there is no separate
`ck2net` mod.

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

Both probes must answer `"pass": true` in the live game. The modifier probe's detail also
records whether `add_character_modifier` accepted the declared event modifier
`ck2net_verify_probe_modifier`; when it does not, the probe reports `"pass": false` with the
observed booleans in `detail`.
