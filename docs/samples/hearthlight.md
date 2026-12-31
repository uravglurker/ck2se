# Hearthlight

A small original Crusader Kings II mod whose decisions, events, triggers, effects
and content are C# compiled against `Ck2Net.Api` and loaded by the `CK2NET`
plugin. Every name, key and line of text is the sample's own, and the deployed
folder holds no behaviour `.txt` and no `.gfx` sprite definition, only a
localisation csv and five solid-colour images under `gfx/hearthlight`. The theme
is a ruler's wayside hearth: a lit hearth beside the road, the travellers who
rest there and the court around it.

- mod id: `hearthlight` (prefixes every script trigger and effect key)
- assembly: `Hearthlight.dll`
- event namespace: `hearthlight` (`hearthlight.1` to `hearthlight.10`)

## Feature map

| Feature | File |
| --- | --- |
| `Configure`, registration order, startup log line | `HearthlightMod.cs` |
| Shared content names, flags and variables | `HearthKeys.cs` |
| Events: trigger, immediate, options, option triggers, `AiChance`, event targets, delayed fires, chain `FROM`, `HideWindow`, `IsTriggeredOnly`, `MeanTimeToHappen` and modifiers, picture/border, `EffectBody` with custom tooltip, `EffectTooltip` custom and hidden | `Events/HearthEvents.cs` |
| Sprites declared from C#: png, jpeg, webp, animated gif (explicit `PlayOnShow`/`LoopCount`) and animated webp, with no `.gfx` sprite definition | `Sprites/HearthSprites.cs` |
| Events 6 to 10: one event picture per declared sprite, each with its option | `Events/HearthSpriteEvents.cs` |
| Solid-colour images for the five sprites: `lantern.png`, `ember.jpg`, `glow.webp`, `spark.gif` (500 ms / 1500 ms), `flicker.webp` (800 ms / 2000 ms) | `gfx/hearthlight/` |
| Personal decision and targeted decision with `FromPotential`, filters, `EffectBody` custom/hidden tooltips, `DiplomacyIcon`, `IsHighPrio`, `AiWillDo` weights | `Decisions/HearthDecisions.cs` |
| Triggers (bool, int, scope-parameter), effects (plain, scope-parameter), on_action listener and event list | `Hooks/HearthHooks.cs` |
| Buildings: `Potential`, `Trigger`, `ScopeProvince.TechLevel`, `From`/`FromfromTitle`, upgrade link, modifier block | `Content/HearthBuildings.cs` |
| Event modifiers (icon and modifier block) | `Content/HearthEventModifiers.cs` |
| Opinion modifiers (used through `AddOpinion`) | `Content/HearthOpinionModifiers.cs` |
| Minor title: grant/hold conditions, gain/lose effects, salary and prestige | `Content/HearthMinorTitles.cs` |
| Nickname | `Content/HearthNicknames.cs` |
| Game rule (read through `HasGameRule`) | `Content/HearthGameRules.cs` |
| `defined_text` providers (inline text, scope-to-string entry with a trigger, `[macro]` brackets in the text, weights, fallback, `Random`; no CSV rows) | `Content/HearthDefinedText.cs` |
| Localisation for the keyed content, including `[GetHearthGuest]` in event 2 | `localisation/hearthlight.csv` |
| Helper vocabulary: drawing from a `CharacterSpan`, weighted list | `Vocabulary/Pick.cs`, `Vocabulary/WeightedList.cs` |
| Unit tests for the helper vocabulary | `samples/HearthlightTests/` |
| Build, unit tests, test-host run and sample witness | root `ck2se` CLI (`test`, `host --run`) |
| Launcher descriptors and mod entry point | `descriptor.mod`, `launcher.mod`, `mod.json` |

The sample exercises scope navigation (`Title`, `Character`, `Regent`,
`CapitalHolding`, `From`, `Target<Character>`, `Titles`, `Courtiers`, `Vassals`,
`FromfromTitle`, `ScopeProvince`), character reads/writes (wealth, piety,
prestige, flags, variables, traits, opinion modifiers, nickname, minor-title
test), ten events (five hearth events: MTTH, triggered-only, hidden chain,
yearly pulse, explicit `FROM` reply; events 6 to 10 each show one of the five
declared sprite pictures), a personal and a targeted decision, the content kinds
above, and `Pick.TryPick` / `WeightedList.Roll` (a script `random_list` in C#),
both unit tested.

## Build and test

```
ck2se test
```

`ck2se test` builds everything, runs `HearthlightTests`, loads the built sample
through `test-host.exe` and checks its declarations with
`Ck2Net.Surface --sample-witness`; the only write outside the repository is
`%TEMP%\hearthlight-host-run.log`. From PowerShell prefix with `.\`.

Hearthlight is developer material: it is not in the release archive and
`ck2se deploy` does not copy it. `ck2se deploy` installs the runtime files into
`--install-dir` (default `<Documents>\Paradox Interactive\Crusader Kings II\ck2se`).
To run it in a game from a source checkout, build (`ck2se build`), deploy the
runtime (`ck2se deploy`) and copy the sample's mod files into `<ModsRoot>`
(default `<Documents>\Paradox Interactive\Crusader Kings II\mod`):

```
samples\Hearthlight\launcher.mod                         -> <ModsRoot>\hearthlight.mod
samples\Hearthlight\descriptor.mod                       -> <ModsRoot>\hearthlight\descriptor.mod
samples\Hearthlight\localisation\hearthlight.csv         -> <ModsRoot>\hearthlight\localisation\hearthlight.csv
samples\Hearthlight\gfx\hearthlight\lantern.png          -> <ModsRoot>\hearthlight\gfx\hearthlight\lantern.png
samples\Hearthlight\gfx\hearthlight\ember.jpg            -> <ModsRoot>\hearthlight\gfx\hearthlight\ember.jpg
samples\Hearthlight\gfx\hearthlight\glow.webp            -> <ModsRoot>\hearthlight\gfx\hearthlight\glow.webp
samples\Hearthlight\gfx\hearthlight\spark.gif            -> <ModsRoot>\hearthlight\gfx\hearthlight\spark.gif
samples\Hearthlight\gfx\hearthlight\flicker.webp         -> <ModsRoot>\hearthlight\gfx\hearthlight\flicker.webp
samples\Hearthlight\bin\Release\net10.0\Hearthlight.dll  -> <ModsRoot>\hearthlight\ck2se\net\Hearthlight.dll
samples\Hearthlight\bin\Release\net10.0\Hearthlight.deps.json -> <ModsRoot>\hearthlight\ck2se\net\Hearthlight.deps.json
samples\Hearthlight\mod.json                             -> <ModsRoot>\hearthlight\ck2se\net\mod.json
```

For a new mod, `ck2se new-mod <folder> --deploy` scaffolds, builds and copies it
into `--mods-root` without touching the runtime install. `ck2se host --run`
loads the built sample from `build\ck2net-fixtures\mods\hearthlight` and runs
the witness in-repo.

Enable the assembly when launching through CK2SE with `-mod hearthlight` (bare
mod name, last on the command line), and tick Hearthlight in the launcher's
Mods tab so the game mounts its localisation. Enabled only by `-mod`, the CK2NET
content runs but event and decision text shows raw localisation keys. `CK2NET`
is a core plugin beside `ck2se.dll`; there is no separate `ck2net` mod.

Overriding the Api folder for a build:

```
dotnet build samples\Hearthlight\Hearthlight.csproj -p:Ck2NetApiDir="<folder holding ck2net.api.dll>"
```

`CK2SE_DIR` is accepted too; `CheckApi` stops the build with that instruction
when no Api copy resolves.

Unit tests alone:

```
dotnet run --project samples\HearthlightTests\HearthlightTests.csproj
```

They cover `Pick.Slot` (empty-set guard and wrap rule) and `WeightedList`
(weights, factor triggers, truncation, draws past the total) without a host or the
game; the test project is never in the deployed folder.

## Running it in game

Start a landed ruler and build `hl_wayside_hearth` in the capital holding. The
personal decision **Tend the Wayside Hearth** unlocks after 10 gold and 5 piety
are available; it lights the hearth and fires `hearthlight.1`, which picks a
courtier, opens `hearthlight.2` and can fire the hidden chain `hearthlight.3`
after a delay. **Welcome a Traveller** is offered on court characters once the
hearth stands. The yearly on_action fires `hearthlight.4` for a ruler with the
hearth, rewarding a vassal through `hearthlight.5`.

Script keys: `hearthlight_hearth_ready`, `hearthlight_hearth_level_at_least`,
`hearthlight_host_has_hearth`, `hearthlight_light_the_hearth` and
`hearthlight_share_meal`. The game rule `hearthlight_hearth_rule` selects
`generous` or `strict`; generous speeds `hearthlight.1` and satisfies
`hearthlight.4`'s trigger without the piety gate. Building and mod names use the
sample's own `hl_` prefix.

Sprites: fire events 6 to 10 directly (`POST /game/event/hearthlight/6` to `10`)
to see the five declared sprites in their event windows. They are declared from
C# in `Sprites/HearthSprites.cs`; the mod ships no `.gfx` file. Events 1 to 5 use
base-game pictures; events 6 to 10 use the sample's own solid-colour images under
`gfx/hearthlight`, no third-party art. The log carries one `registered` line per
sprite naming its kind (plain or animated), frame count and texture slot.
