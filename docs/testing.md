# Testing against a running game

How to launch CK2SE and drive a real game over the local HTTP API (`http://127.0.0.1:1066`): get into a session, check a change live, read the log, close cleanly. The route contract is [ck2net-http.md](ck2net-http.md); the C# mod API is [ck2net.md](ck2net.md); the worked sample is [Hearthlight](samples/hearthlight.md); build verbs and layout are in [build.md](build.md).

## Launch and get into a game

What you need: Crusader Kings II 3.3.3 (`CK2game.exe` 24,236,024 bytes; another build is refused and the core logs why - see [ck2se.md](ck2se.md)), a build from `ck2se build` (see [build.md](build.md)), and `curl.exe` (not the PowerShell alias). Send `-H "Content-Type: application/json"` on POSTs that carry a body.

1. **Build and deploy once.** `ck2se build` produces `dist\`; `ck2se deploy` copies it to `--install-dir`, or run `CK2SE.exe` straight from `dist\` (the dated core log and plugin files land under `<CK2 user dir>\ck2se\{logs,config,cache}`, see [user-data.md](user-data.md)). `ck2se configure` saves the install folder and toolchain defaults. Requirements are in [build.md](build.md).

   ```
   ck2se configure        # optional: save game path, mod folder, install folder
   ck2se build
   ck2se deploy           # or run dist\CK2SE.exe directly
   tasklist /FI "IMAGENAME eq CK2game.exe"
   ```

   `tasklist` must list no `CK2game.exe` (one game at a time; see [Rules](#rules)).

2. **Start the game through `CK2SE.exe`.** Without `--game` the launcher finds `CK2game.exe` in this order: the remembered `gameExe` in `%LOCALAPPDATA%\CK2SE\config.json` (or `CK2SE_CONFIG`), beside `CK2SE.exe`, in its parent folder, in a Steam library (registry entries and `steamapps\libraryfolders.vdf`), then a file picker whose choice is saved. `--game` overrides every source; `--dry-run` prints the checks and launches nothing. Other arguments are passed to `CK2game.exe` unchanged; `-mod <name>` (bare mod name, last on the command line) enables a mod for CK2SE/CK2NET.

   ```
   <InstallDir>\CK2SE.exe
   <InstallDir>\CK2SE.exe --game "<path to CK2game.exe>" --wait -mod hearthlight
   <InstallDir>\CK2SE.exe --timestamps
   <InstallDir>\CK2SE.exe --dry-run
   ```

   `CK2SE.exe` starts `CK2game.exe` suspended, injects `ck2se.dll`, waits for the core handshake (at most 30 s), resumes the game, then stays open printing new core log lines as they arrive until the game exits (returning its exit code). The console colorizes levels, plugin status and section headers when attached to a terminal (plain when redirected or `NO_COLOR` is set), prints just the message by default (no `info`/`warn`/`error` labels) with blank lines separating sections and plugin blocks, formats plugin loading as a compact report with collapsed mod-skip warnings, and hides timestamps and level labels unless `--timestamps` / `-ts` is passed; the dated log file keeps the raw timestamped lines unchanged. A second launch from the same install is refused with exit code 14 while that game runs or another launcher is injecting. The game's first screen is the in-process launcher; `CK2game.exe` stays running.

3. **Wait for the HTTP host.** The managed host and listener start on the first launcher pump tick, before Play. Poll until `/game/ping` answers:

   ```
   curl.exe -s http://127.0.0.1:1066/game/ping
   curl.exe -s http://127.0.0.1:1066/game/status
   ```

   Expected `{"ok":true,"service":"ck2net"}` and `{"phase":"launcher"}`. The listener is loopback-only; `CK2NET_HTTP_PORT` (1..65535) overrides the port for a test instance. A busy port logs `ck2net: HTTP API failed to start on 127.0.0.1:1066: ...` and the game keeps running.

4. **Press Play, then wait for the main menu.** `POST /game/launch` answers `200 {"ok":true,"phase":"launcher","launch":"started"}`. Poll `/game/status` until it reports `{"phase":"mainMenu"}` (about 10-30 s while the app builds and mods configure). Do not send a second launch: once Play is accepted the launcher is exiting or the world exists (`409`), and a 503 means the game thread did not answer within its 5 s timeout or the Play path is unavailable.

   ```
   curl.exe -s -X POST http://127.0.0.1:1066/game/launch -H "Content-Type: application/json" -d "{}"
   ```

5. **Load a save, then pause.** `POST /game/load` accepts only a `mainMenu` session. From the launcher or `inGame` it answers 409 (the in-game refusal leaves the live session unchanged).

   A relative `save` name resolves under the active save folder (`<active user dir>\save games`; with mods carrying `user_dir` the folder includes the combined mod folders); `.ck2` is appended when absent. Path traversal, rooted paths, wildcards and colons are 400; a missing save is 404. A 202 means the save loaded and the session did not reach `inGame` within the 20 s wait: `launch: unavailable` means the frontend launch could not be armed (load it from the menu yourself), `launch: pending` means the session is still loading - poll `/game/status` until `inGame`.

   ```
   curl.exe -s -X POST http://127.0.0.1:1066/game/load -H "Content-Type: application/json" -d "{\"save\":\"autosave\"}"
   curl.exe -s http://127.0.0.1:1066/game/status
   curl.exe -s -X POST http://127.0.0.1:1066/game/time -H "Content-Type: application/json" -d "{\"pause\":true}"
   ```

   A `mainMenu` load answers `200 {"ok":true,"save":"save games/<rel>","phase":"inGame"}` once status reports `inGame` within the route's 20 s wait; a slower world load (a large mod set takes minutes) answers `202` `launch: pending` and the session still starts - poll `/game/status`. In `inGame`, `/game/status` answers `{"phase":"inGame","paused":bool,"pausedByEvent":bool,"speed":1..5,"date":"YYYYMMDD","player":{"id":int,"name":"..."}}`, with fields omitted when unknown.

   `paused` is the effective pause (manual pause or a displayed event window); `pausedByEvent` reports the event window. `/game/time {"pause":false}` resumes the clock (events can pop), so restore `{"pause":true}` when done. `speed` is 1..5; `pauseOn` is a one-shot auto-pause date (`"YYYYMMDD"`, `null`/`""` clears). Starting a new game still needs your click in the game menu; the API cannot create one.

6. **Reset or restart between probes.** From `inGame`, `POST /game/return-to-menu` runs the engine's Quit to Menu action and answers `200 {"ok":true,"phase":"mainMenu"}` (20 s deadline); then `POST /game/load` again. A 409 means the game was not `inGame`; a 503 means the transition did not finish or the engine state was unavailable. For a code or mod change, restart: `POST /game/quit`, wait for the process to exit, then launch again. Mod and plugin files are read at process start; a live session does not pick up a rebuilt DLL or mod script.

7. **Quit cleanly.** `POST /game/quit` returns `200 {"ok":true,"phase":"launcher|mainMenu|inGame","quit":"requested"}` before the exit is queued; see [Closing the game](#closing-the-game).

## Rules

- One `CK2game.exe` at a time. `CK2SE.exe` refuses a second launch from the same install (exit code 14) and port 1066 is exclusive.
- Never touch a `CK2game.exe` session you did not start: do not kill it and do not launch a second. Before launching, run `tasklist /FI "IMAGENAME eq CK2game.exe"`. Close only the game you started.
- Never modify a game installation file. CK2SE may live inside the game folder and writes only its own files under `<CK2 user dir>\ck2se\{config,logs,cache}` ([user-data.md](user-data.md)) and the remembered `gameExe` in `%LOCALAPPDATA%\CK2SE\config.json`. `deploy` refuses a target inside a game installation.
- Never edit `settings.txt` by hand; the game writes it. Enable a mod with `-mod <name>` on the `CK2SE.exe` command line (last, bare mod name) and tick it in the launcher's Mods tab for the game's own localisation and script files. `CK2NET` is a core plugin in `<InstallDir>\plugins\`; there is no separate `ck2net` mod.
- Use a save you can lose: the game writes its own autosaves, logs and settings while it runs. Never save over a save you care about.
- Core `:1066` routes carry generic controls; a mod's own probes live under that mod's prefix. No engine call runs on an HTTP thread: use `request.OnGameThread(...)` and await it; copy only plain values across.
- Record the exact commands, response bodies and log lines you relied on in your pull request or issue.

## Build, deploy and test

`ck2se build` builds everything and stages the install tree under `dist\`; it is game-free. `ck2se deploy` is a separate explicit verb. `ck2se start` runs the build tree's launcher (`build\bin\<Config>\CK2SE.exe` with its own `ck2se.dll` and plugins) without deploying (it runs from `build\bin`, not `dist\` or an installed copy); it builds first when the build-tree runtime (launcher, core, address library, `plugins\managed\`) is incomplete. The launcher stays open, prints new core log lines as they arrive until the game exits:

```
ck2se build
ck2se start                # launch the built launcher; stays open printing the core log until the game exits
ck2se start --timestamps   # same, showing [timestamp] and level labels on each log line (alias: -ts)
ck2se start --dry-run      # print the build + launcher plan, launch nothing
ck2se start -- -mod mymod  # pass arguments through to the launcher/game
ck2se deploy --dry-run     # list every file deploy would place; writes nothing
ck2se deploy               # place the staged release files in --install-dir
ck2se test                 # build + every Tier A (game-free) suite
ck2se release              # build + Tier A + zip/checksums + artifact checks
```

`deploy` copies the staged tree (`CK2SE.exe`, `ck2se.dll`, `ck2al-3-3-3-0.bin`, `plugins\ck2net.dll`, `plugins\ck2ui.dll`, `plugins\enginefixes.dll`, `plugins\ck2keybind.dll`, `plugins\managed\*`, `README.md`, `LICENSE`, `NOTICE`) into `--install-dir` (default: saved `install.dir`, else `<Documents>\Paradox Interactive\Crusader Kings II\ck2se`). It refuses a target inside a game installation, the CK2 user folder (`settings.txt`), and a missing `dist\`. The Hearthlight sample and `wasd_pan` example are developer material, not in the archive and not placed by `deploy` ([samples/hearthlight.md](samples/hearthlight.md), [plugins/wasd-pan.md](plugins/wasd-pan.md)). `build`, `test`, `package` and `release` write nothing outside the repository apart from `%TEMP%\hearthlight-host-run.log`; only `deploy`, `new-mod --deploy` and `configure` write user folders or the user config.

## Test tiers

| Tier | Needs | Command | In CI |
| --- | --- | --- | --- |
| A | Windows x64, Visual Studio 2022 (MSVC v143, C++20), Windows SDK with C++/WinRT headers, CMake 3.21+, .NET 10 SDK, git; first configure fetches the pinned WebView2 SDK from nuget.org (cached under `build\third_party\webview2\` for offline builds). No game. | `ck2se test` (stays game-free even with saved `game.exe` or `CK2_GAME_EXE`) | yes |
| B | a CK2 3.3.3 `CK2game.exe`, read-only; never launched | `ck2se test --game <path to CK2game.exe>`, or `ck2se test --game` (uses `CK2_GAME_EXE` or saved `game.exe`) | no |
| C | a running game launched through `CK2SE.exe` (HTTP API on `127.0.0.1:1066`) | live diagnostic verbs below | never |

**Tier A** (`ck2se test`) runs `build` then every game-free suite. The suites run concurrently and their output prints in the fixed suite order; each suite runs the same checks as a separate step. The suites are: ctest (the registered native tests, including the `plugin_fixtures_setup` fixture, plugin ABI and mod-plugin harnesses, launcher discovery and launcher process checks, and the `ck2keybind_core_test` and `ck2keybind_plugin_test` keybind suites), `ToolsTests` and `BuildTests`, `samples/HearthlightTests`, `Ck2Net.Surface --self-test` and `--validate`, the v1 `CompatHarness`, `ck2se host --run` (the `test-host.exe` fixtures, the Hearthlight sample run and witness, the CK2UI bridge fixture over a test-only ABI stand-in, and the CK2KEYBIND bridge fixture over a test-only ABI stand-in), the `ck2net_plugin_test` harness in `--skip-image` mode, `registry_gate_test`, and the publication gate. The test-host HTTP route checks shorten their timeout bounds through the harness-only `CK2NET_TEST_TIMEOUT_SCALE` environment variable (the game never sets it) so the timeout paths are still proven on a real deadline, with a 75 ms floor on a scaled bound so the pump thread still runs inside it on a loaded runner; the fixture groups run in isolated per-group harness folders with their own loopback ports and fixture copies.

It writes only under `build\`, `dist\`, project `bin\`/`obj\` and `%TEMP%\hearthlight-host-run.log`. Details are in [build.md](build.md).

**Tier B** (`ck2se test --game <CK2game.exe>`, or `ck2se test --game` for `CK2_GAME_EXE` / saved `game.exe`) runs every Tier A suite, then: `ck2al_resolve_test.exe` against `ck2al\dist\ck2al-3-3-3-0.bin`, the game executable, a scratch tampered copy and `ck2al\gen\ledger.csv`; `Ck2se.Tools ck2al-ledger-test <CK2game.exe>`; `Ck2se.Tools ck2al-generate --exe <CK2game.exe> --check` (recomputes in memory, writes nothing); `ck2net_plugin_test` in image-gated mode (size, SHA-256 and image base checked first; a bad image fails); `Ck2Net.Surface --self-test` with `CK2_GAME_EXE` set (checks derived localisation keys against the game's `localisation\` files).

**Tier C** live diagnostics (all accept `--dry-run` to print their plan and change nothing):

- `ck2se smoke --game <CK2game.exe>` starts `dist\CK2SE.exe --wait`, waits `--menu-wait-seconds` (default 45), captures the game window to `--shot` (default `dist\smoke.png`), copies the log tail to `--log-tail`, and posts `WM_CLOSE` unless `--no-close`. `--shot-mode window|screen|auto` (default `auto`): `window` uses `PrintWindow`, `screen` is the full desktop plus `<shot>-window.png`, `auto` falls back to screen only when no window can be captured. In a non-interactive session a screen capture shows the desktop, not the game.
- `ck2se check-loaded` reports whether `CK2game.exe` is running, whether `ck2se.dll` and its plugins are in the process module list, and the tail of the core log (`--game` names another process, `--log` another log).
- `ck2se tamper-al --mode badsha|badmagic|badsize|remove` copies or breaks the address library under `dist\` to prove the core's log-and-disable path; rebuild with `ck2se build` to restore it. `--source` and `--dest` override the library paths.
- `ck2se wasd-read-table` reads the input scancode table and initialised flag from a running game (read-only; `--table-rva`/`--flag-rva` override the defaults). `wasd_pan` v3 pans by events and does not patch the table; the expected values are the vanilla arrow scancodes (80/79/82/81).

`Ck2Net.Surface` is built to `ck2net\Surface\bin\Release\net10.0\Ck2Net.Surface.dll`; run `dotnet run --project ck2net\Surface\Ck2Net.Surface.csproj -c Release -- <mode>` with `--self-test`, `--validate [dir]`, `--list`, `--fixture <dir>`, `--sample-witness <sample dir> <log>`, or the memory-image modes `--image`, `--run`, `--diff`, `--expect` ([ck2net.md](ck2net.md), "Reading a memory image"). The harnesses prove load, registration and shape; only a run inside the game proves live engine behaviour.

## Routes

Base URL `http://127.0.0.1:1066`. Errors are JSON `{"status":code,"error":"..."}`: 400 validation, 404 unknown route/event/character/save/title/rule/DLC, 409 wrong phase or refused state, 503 engine unavailable / game-thread timeout (default 5 s) / renderer not ready, 500 unexpected handler. The core registers 32 `/game/*` action/data templates in `ck2net\Host\Managed\CoreRoutes.cs`, plus the `/game/assets` and `/ui` static routes. The full contract, per-route request and response shapes and thread rules are in [ck2net-http.md](ck2net-http.md); this is the map by job:

| Job | Routes |
| --- | --- |
| Session | `GET /game/ping`, `/game/status`; `POST /game/launch`, `/game/load`, `/game/return-to-menu`, `/game/quit`, `/game/time`, `/game/screenshot` |
| Events | `POST /game/event/{namespace}/{id}`; `GET /game/events/active`; `POST /game/events/choice` |
| Decisions | `GET /game/decisions`; `POST /game/decisions/{name}` |
| Characters | `GET /game/character/{id}`, `/game/character/{id}/opinion/{otherId}`, `/game/character/{id}/minor-titles`; `POST /game/character/{id}/play`, `/game/character/{id}/minor-title` |
| Titles and rulers | `GET /game/title/{id}`, `/game/minor-titles`, `/game/rulers`; `POST /game/title/{id}/building` |
| Console | `POST /game/console` |
| Input | `POST /game/input/key`, `/game/input/text`, `/game/input/mouse` (synthetic SDL key/text/mouse injection over CK2KEYBIND; works unfocused and in any phase; mouse `x`,`y` are client/render pixels matching `/game/screenshot` `native`) |
| Content, rules, DLC | `GET /game/content`, `/game/content/{kind}`, `/game/gamerules`, `/game/gamerules/{name}`, `/game/dlc`, `/game/dlc/{name}` |
| Mod routes | a mod registers its own prefix in `Configure` through `net.HttpApi` (`MapGet`, `MapPost`, the async variants, `Group(prefix)`); core `/game/*` routes stay generic |

Representative calls (POSTs with a body send `-H "Content-Type: application/json"`; ids are placeholders - take real ones from `/game/status`):

```
curl.exe -s "http://127.0.0.1:1066/game/events/active?tooltips=1"
curl.exe -s -X POST http://127.0.0.1:1066/game/events/choice -H "Content-Type: application/json" -d "{\"event\":\"e1-1\",\"option\":0}"
curl.exe -s "http://127.0.0.1:1066/game/decisions?character=42&tooltips=1"
curl.exe -s -X POST http://127.0.0.1:1066/game/decisions/hearthlight_tend_the_hearth -H "Content-Type: application/json" -d "{}"
curl.exe -s -X POST http://127.0.0.1:1066/game/event/hearthlight/2
curl.exe -s -X POST http://127.0.0.1:1066/game/console -H "Content-Type: application/json" -d "{\"command\":\"help\"}"
curl.exe -s -X POST http://127.0.0.1:1066/game/input/key -H "Content-Type: application/json" -d "{\"key\":\"SPACE\",\"modifiers\":[\"shift\"]}"
curl.exe -s -X POST http://127.0.0.1:1066/game/input/text -H "Content-Type: application/json" -d "{\"text\":\"hello\"}"
curl.exe -s -X POST http://127.0.0.1:1066/game/input/mouse -H "Content-Type: application/json" -d "{\"x\":285,\"y\":40,\"action\":\"click\"}"
curl.exe -s "http://127.0.0.1:1066/game/character/42?fields=flags,modifiers,gold"
curl.exe -s http://127.0.0.1:1066/game/content
```

`GET /game/content` and the `/game/input/*` routes work in any phase (input only needs CK2KEYBIND and drives the game without window focus); event, decision, character, title, console and time routes need `inGame`. `/game/events/active?tooltips=1` adds each scripted option's tooltip; `/game/decisions?tooltips=1` adds the four rendered hover strings per character-scoped decision. The Hearthlight sample registers no extra routes; the host fixture mod `ck2net\Host\test-mods\Http` shows a mod registering routes (it runs under `ck2se host --run`).

## Verification recipes

Start with the preflight: `/game/ping`, `/game/status`, and a paused loaded save. Record the exact command, status and full response body, plus the matching log line (with timestamp or `grep -n` line number).

- **A new effect or trigger:** build and test (`ck2se test`); stage a mod event or decision that calls it (Hearthlight registers `hearthlight_hearth_ready`, `hearthlight_hearth_level_at_least`, `hearthlight_host_has_hearth`, `hearthlight_light_the_hearth`, `hearthlight_share_meal`; a plain `.txt` in an enabled mod can call them).

  Read the pre-state with `GET /game/character/{id}?fields=flags,modifiers,traits,gold` (or `/opinion/{otherId}`, `/title/{id}`), fire the event or take the decision, and re-read. For a trigger, read `GET /game/decisions?character=<id>&tooltips=1` and check `potential`/`allow` (`"true"`, `"false"` or `"error"`). Evidence: pre/post GET bodies, the action's 200 body and its log line (`event fire '...'`, `decision take '<name>': submitted execute_decision_command ...`).
- **A new decision:** preconditions can be staged through routes: `POST /game/title/capital/building {"building":"hl_wayside_hearth","add":true}`, `POST /game/character/{id}/minor-title {"title":"title_court_healer","grant":true}`.

  Flags use the script name on both sides: script `set_character_flag = foo`, a decision `SetFlag("foo")` and `HasFlag("foo")`/`has_character_flag = foo` are the same flag (the interned key is `foo`; the character's own store holds it). Use `set_char_flag foo` / `clr_char_flag foo` from the console to write the same key, and `GET /game/character/{id}?fields=flags` to read the interned names.

  Take with `POST /game/decisions/{name}` (body `{"target":<id>}` or `?target=<id>` for a targeted decision); the 200 means the command was accepted, not that the effect finished - re-read `/game/decisions` and the affected character/title on the next request. Hearthlight's `hearthlight_tend_the_hearth` sets `hearthlight_hearth_lit`; clear it with `clr_char_flag`.
- **A new event:** confirm registration with `GET /game/content/events` (`declared`, `recorded`, `applied`, `appendState`; `recorded > applied` shows a refused or unrun append). A direct fire (`POST /game/event/hearthlight/2`) skips the event's own trigger and the on_action pre-trigger; it returns `200 {"ok":true,"event":"hearthlight.2","character":<id>}`.

  Read `GET /game/events/active?tooltips=1` and answer with `POST /game/events/choice {"event":"<id>","option":<0-based>}`. Optional body fields: `{"character":<id>}` fires in another character's scope; `"controller":"auto|player|ai"` (default `auto`) chooses the fire mode. `auto`/`ai` let a visible event on a non-active (AI) receiver resolve synchronously (no window); `player` opens its window for any non-active human target; hidden events (`HideWindow`, e.g. `hearthlight.3`) never open a window and take the AI arm in every mode. Bad `controller` or `character` is 400 on the HTTP thread; unknown event/target is 404. Re-read `/game/character/{id}` and `/game/events/active` after firing.
- **A new content kind or definition:** check `GET /game/content` (or `/game/content/<kind>`), then verify the runtime surface: buildings via `GET /game/title/{id}` and `POST /game/title/{id}/building`; modifiers and opinion via `/game/character/{id}` and `/game/character/{id}/opinion/{otherId}`; game rules via `GET /game/gamerules/{name}`; DLC via `GET /game/dlc/<name>`; minor titles via the three minor-title routes. The log names the registration outcome (`registered event '<name>' (mod '<mod>'): ...`, `content append: <n> kind(s) ...`, `ck2net: mod '<id>' configured (...)`).
- **A new route:** register it through `net.HttpApi` (`CoreRoutes` for a core `/game/*` route, a mod's `Configure` for `/mymod/*`); handlers never call engine functions on the HTTP thread - use `request.OnGameThread(...)` and await it, copy only plain values ([ck2net-http.md](ck2net-http.md)). `ck2se test` proves registration, binding, loopback-only, duplicate refusal and fixture routes in-process; the generator gates in `ck2se build` fail on a hand-edited ABI or table. Then `ck2se deploy` and exercise it live with `curl.exe`: one success body, one malformed body (400 on the HTTP thread), one wrong-phase call (409), one unknown id (404), plus the log line.
- **A mod or `.gui` change:** deploy with `ck2se new-mod ... --deploy` or a manual copy ([samples/hearthlight.md](samples/hearthlight.md)); `deploy` places only the staged release files. Enable it with `-mod <name>` and tick it in the launcher's mod list for the game's own localisation and script files (`settings.txt` `last_mods=`).

  A mod that is not enabled is not loaded: no `ck2net: mod '<id>' configured (...)` line. Mod and plugin files are read at process start, so restart (`POST /game/quit`, relaunch, `/game/launch`, `/game/load`). Verify via `GET /game/content`, the route that exercises it, and `POST /game/screenshot` when the interface is the subject (a relative screenshot path lands under `<active user dir>\Screenshots\`; check the resolved `path` in the 200 body).

**Direct-fire and known artefacts** (not bugs):

- **Trigger and on_action skipped:** direct fire calls `CEvent::Fire` with `run_immediate = 1`, so the event's own trigger and the on_action pre-trigger do not run; stage preconditions yourself. An event whose immediate kills its receiver can let the Succession dialog replace the active player: fire such events last, on a throwaway target via `{"character":<id>}`, or reset with `/game/return-to-menu` + `/game/load`.
- **Empty FROM and event targets:** a direct fire has no event chain, so FROM is empty and an immediate reading `FROM`/`me.From` sees an invalid handle. An immediate that picks a candidate (`random_courtier_or_vassal`, `random_courtier`, `random_sibling`, `Pick.TryPick`) saves nothing when no candidate exists, and a later `event_target:<name>` / `Target<T>(...)` read answers the empty handle.
- **Hidden events:** a hidden or notification event creates no window and takes the engine's AI option arm in every controller mode.
- **Async console commands:** the engine's synced kind-2 commands (`event <ns>.<id> [charId]`, `decision`, `age`, stat setters, `cash`/`wealth <n>`, `kill`, ...) answer `"Command broadcasted"` and run on a later tick; re-read `/game/events/active` or `/game/character/{id}` after a tick. Synchronous commands (`play <id>`, `add_trait`, `charinfo`, `give_title`, `game_speed`, `game_paused`, ...) have taken effect when the reply arrives. `gold`, `add_gold` and `give_minor_title` are not commands in this build; `help` lists this build's real command names. This build's console save command is `save_without_ironman <name>`; `save` is `Unknown command`.
- **Flags:** console `set_char_flag`/`clr_char_flag` write the interned name verbatim; plain script flags and C# `SetFlag`/`HasFlag` use the same key, the script name itself (the `flag@target` script form is a different, suffixed key). `GET /game/character/{id}?fields=flags` reports the interned names verbatim.

**Capturing evidence:** capture status and body with `curl.exe -s -w "\nHTTP %{http_code}\n" ...` and paste the exact command (including the JSON body) and reply. Log lines carry `[YYYY-MM-DDTHH:MM:SS.mmmZ] LEVEL ...`; each launch writes a new dated log file under `ck2se\logs`, leaving earlier ones in place. State what was verified live versus only in the game-free harness, and do not hide a failing response behind a later retry. A compact proof block:

```
Changed: <files>
Verified: curl.exe ... -> 200 {...}; <log> line <n> [<timestamp>] INFO ...
Harness: ck2se test -> passed
Risks/left stale: ...
```

## Read the logs

`<CK2 user dir>\ck2se\logs\CK2SE-<YYYY-MM-DD-HHMMSS>.log` (one dated file per run; `%LOCALAPPDATA%\CK2SE\logs` is the fallback when the user directory is not writable) holds core and plugin load, CK2NET lines, HTTP route warnings and the session/route lines. See [user-data.md](user-data.md). The game's own logs are under the CK2 user directory `logs\` (`error.log`, `system.log`).

Grep for the layer you are checking:

- `grep -n "plugin '"` - loads and rejections (`plugin 'CK2NET': ... Load returned true`, `plugin '<name>': rejected - <reason>`).
- `grep -n "ck2net:"` - host startup, `mod '<id>' configured`, HTTP listener.
- `grep -n "game "` - launch, load, quit, return-to-menu, time.
- `grep -n "event fire\|active event choice\|decision take"` - route actions.
- `grep -n "console:\|screenshot:\|title building:\|minor title:"` - specific writers.

Each route in [ck2net-http.md](ck2net-http.md) lists its request and response shape and status codes. A mismatched `ck2net.dll`/managed-host pair or a `build mismatch` / `address library rejected` line disables the core.

## Closing the game

Close only a `CK2game.exe` you started, and prefer the clean exit:

```
curl.exe -s -X POST http://127.0.0.1:1066/game/quit
```

It answers `200 {"ok":true,"phase":"launcher|mainMenu|inGame","quit":"requested"}` before the exit is queued, then the plugin pushes `SDL_QUIT` through `SDL_PushEvent` on the game thread and the game exits through its own menu-quit path. The log shows `game quit: clean exit armed on the game thread (phase ...)` and `game quit: pushed SDL_QUIT (0x100) through SDL_PushEvent on the game thread ...`. A 503 means the phase or `SDL_PushEvent` was unavailable; the game is still running.

Wait up to about 10 s and check `tasklist /FI "IMAGENAME eq CK2game.exe"`: the process should be gone and port 1066 free. Only if it is still up, close the process you started with `taskkill /PID <pid>` (look up the pid with `tasklist /FI "IMAGENAME eq CK2game.exe" /FO LIST`), then `taskkill /F /PID <pid>` if needed. Never kill a game you did not start. To reload without a restart, use `POST /game/return-to-menu`, not `taskkill`.

## Troubleshooting

- **`CK2game.exe` already running:** if you started it, quit with `POST /game/quit`; if not, it is somebody's live session - do not kill it or start a second.
- **Nothing answers on `127.0.0.1:1066`:** run `netstat -ano | findstr ":1066 "` to see if anything listens. Check that `<InstallDir>\plugins\ck2net.dll` and `<InstallDir>\plugins\managed\` exist (`deploy` places them; `build` only stages them under `dist\`), and look in the log for `plugin 'CK2NET': rejected - ...`, `managed host: did not start ...`, `build mismatch` or `address library rejected`. The listener starts on the first launcher pump tick, so give it a moment.
- **Port 1066 busy:** the log has `ck2net: HTTP API failed to start on 127.0.0.1:1066: ...`; a game you started, `test-host.exe --http` or `ck2se host --run` holds it. Close what you own, or set `CK2NET_HTTP_PORT` for a test instance. An old mod-shipped copy of the plugin (`mod\ck2net\ck2se\plugins\ck2net.dll`) is refused with `rejected - a core plugin with this name is already loaded - mod copy refused`; untick that mod and delete its folder.
- **Request hangs or answers 503:** no pump tick is draining the queue (between launcher exit and game-loop start during `/game/launch`, a save/load, or a session transition). Wait and retry.
- **Missing routes, old ABI or unexpected refusals:** stale deploy - rebuild (`ck2se build`) and redeploy (`ck2se deploy`), or run from `dist\`. A mismatched `ck2net.dll`/managed-host pair is rejected at bind and the log names both ABI versions.
- **`POST /game/load` answers 404 for a real save:** check the active save folder `<active user dir>\save games`; with mods carrying `user_dir` it includes the combined mod folders. A 409 from `inGame` is the intentional refusal: use `POST /game/return-to-menu` first. A 202 is not a failure: `launch: unavailable` means the menu frontend launch could not be armed (load it from the menu), `launch: pending` means the save is loaded and the session is still loading (poll `GET /game/status` until `inGame`).
- **`POST /game/screenshot` answers 503:** retry after the launcher or menu has drawn (or after alt-tabbing back from an exclusive-fullscreen device loss). A relative path that lands elsewhere means the active user dir differs - use the resolved `path` in the 200 body.
- **A new mod or plugin change is not live:** files are read at process start - quit, relaunch, `/game/launch`, `/game/load`. Confirm the deployed files and that the mod is enabled (`-mod <name>` or the launcher list, recorded in `settings.txt` `last_mods=`); the log has `ck2net: mod '<id>' configured (...)` when it loaded.
- **The core log is missing:** look under `<CK2 user dir>\ck2se\logs` for a dated `CK2SE-*.log`; `%LOCALAPPDATA%\CK2SE\logs` (and then `%TEMP%\ck2se\logs`) is the fallback when that folder is not writable.
- **The launcher refuses to start:** run `<InstallDir>\CK2SE.exe --dry-run`; it prints the game path, size, PE checks, core DLL location, log path and any running game or launcher without launching anything.
- **Known log noise with large mod sets:** `unknown word ...`. It is not caused by a test.

