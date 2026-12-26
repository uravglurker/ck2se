# CK2KEYBIND

`CK2KEYBIND.dll` is the native keybind plugin loaded by CK2SE beside `CK2NET.dll`
and `CK2UI.dll`. It owns the action table, chord grammar, user overrides and the
flat C ABI the CK2NET host binds to. The module is game-free to build and test.

## Files

| Path | Purpose |
| --- | --- |
| `include/ck2keybind_abi.h` | Flat C ABI: ABI version 1, callbacks version 3, POD structs, enums and function table with pinned sizes and offsets. |
| `src/ck2keybind_core.h`, `src/ck2keybind_core.cpp` | Pure core: chord parser/formatter/validator, generated action table model, overrides and effective chords, conflicts, JSON persistence model, custom action registry, capture and dispatch state. |
| `src/ck2keybind_store.h`, `src/ck2keybind_store.cpp` | Config path building, bounded read and atomic `keybinds.json` replace (temp + `MoveFileExW`), plus the legacy-path helper. |
| `src/ck2keybind_abi.cpp` | `Ck2keybind_AbiVersion`, `Ck2keybind_GetApi`, runtime state and the append-only function table. |
| `src/ck2keybind_input.h`, `src/ck2keybind_input.cpp` | Pure game-free input front end: modifier folding, descriptor and chord resolution, GUI name map, matcher decisions, toggle/menu/capture gates, pan planner, carrier queue and keyboard-state view. |
| `src/ck2keybind_hooks.cpp` | SDL2 export resolution and hooks (`SDL_PollEvent`, `SDL_GetKeyboardState`), CK2AL hook installation and refusal logging, pump tick (pan, active user-dir refresh), key-tap flag poll, carrier and arrow injection. |
| `src/ck2keybind_dispatch.cpp` | Matcher detours for the guiButton and checkbox shortcut matchers and the menu-open key gate; control identity and descriptor reads. |
| `src/ck2keybind_plugin.cpp` | CK2SE plugin exports (`Ck2sePlugin_Version` data, `Ck2sePlugin_Load`), interface checks, user-dir resolution, hook installation and the config path log line. |
| `src/ck2keybind_action_table.h` | Generated action table (`ck2keybind/gen/` inputs, `gen-keybind-actions`); do not edit by hand. |
| `test/ck2keybind_core_test.cpp` | Game-free CTest suite for the pure core, input front end, persistence model and store. |
| `test/ck2keybind_plugin_test.cpp` | Game-free CTest harness for the shipped DLL: exports, load refusal, ABI table, calls and custom actions. |
| `CMakeLists.txt` | `CK2KEYBIND` target, `tests/abi/CK2KEYBIND.dll` copy and both CTest executables. |

## Build and load

- C++20, x64, `/W4`, static CRT (`/MT`), compiling against `ck2se/include/ck2se_plugin_api.h` and the vendored `nlohmann/json`.
- Target `CK2KEYBIND` writes `build/bin/<Config>/plugins/CK2KEYBIND.dll` with the release version resource generated from `ck2se/version.rc.in`.
- `Ck2sePlugin_Version` declares name `CK2Keybind`, author `CK2SE contributors`, CK2 3.3.3.0 compatibility and the release `VERSION`.
- `Ck2sePlugin_Load` requires the Logging, Trampoline (v2) and AddressLibrary interfaces. The UserDirectory interface is queried: the active user directory (`GetActiveUserDirectory` on v2, else `GetUserDirectory`) selects the config path and the base user directory is checked for a legacy `keybind.txt`, which is only reported as ignored. Missing UserDirectory logs a warning and falls back to `%LOCALAPPDATA%\CK2SE`. When the active directory changes after the mod mount, the first pump ticks re-probe it, reload `keybinds.json` from the new path and fire `bindingsChanged` so the host refreshes its action snapshot.
- The config file is `<user dir>\ck2options\keybinds.json`; the chosen path is logged once. Load then installs the input hooks and logs one `hooked:` line per installed hook, a `refusal:` line per refused hook and one `armed:` summary. A refused hook leaves that feature inert without failing the load, so the game-free harness and a partial chain still answer the ABI.

## Action table and chords

- Built-in actions come from the generated table: 101 GUI actions (224 declarations, 230 group-path rows, 7 unbound declarations) and 6 engine actions, 107 total. Action ids are exact `<element>.<property>` for GUI actions, fixed `engine.*` for engine actions, and mod-defined `<modId>_<name>` for custom actions.
- A chord is a physical scancode (SDL2 values) plus a modifier set (`CTRL`, `ALT`, `SHIFT`, `GUI`). Canonical text is `CTRL+ALT+SHIFT+KEY`, `""` is unbound, `SHIFT+V` is distinct from `V`, and the Windows key/GUI modifier cannot be named.
- Validation returns the single-line error texts of the design contract and a result code; conflicts are reported separately and never reject `SetChord`.
- Effective chord rules: a user override replaces the chord for every declaration of an action; without an override a GUI action matches each declaration's own shipped chord and a divergent group's `defaultChord` is display/reset metadata only; engine and custom actions use their default chord.
- `SetChord(actionId, defaultChord)` removes the override; `ResetChord` removes the override; `ResetAll` clears every override (including dormant unregistered ids) but leaves the toggle chord.

## Input engine

- Installed hooks: `SDL_PollEvent` and `SDL_GetKeyboardState` by address (chained with any other listener on the SDL exports), the event pump (CK2AL 24172, per-frame tick), the F10/F11 key poll (12049, screenshot/map-export app flags), the guiButton matcher (24152), the checkbox matcher (22606) and the GUI key dispatch gate (22702). Definitions are never rewritten; the property applier (24217) and string assign (2685) are not hooked.
- `SDL_PollEvent` observes raw key events and builds a chord from the physical scancode plus the exact folded modifier set (CTRL, ALT, SHIFT, GUI; caps/num lock ignored). Modifier-only scancodes (224..231) never compose a chord: a lone modifier during capture stays armed.
- Resolution checks the toggle first (reserved, before the menu-open gate); any other chord resolves to every matching engine, GUI and custom action in one pass (conflicts trigger all and are reported by the page). A matched chord consumes its raw events and paired text input. GUI chords queue one pending chord and inject an F12 carrier `KEYDOWN`/`KEYUP` pair. The pump (CK2AL 24172) only enqueues key events into the active root's queue and the view tick drains that queue through 22700 -> 22702 after the pump returns; the pump also polls the injected F12 `KEYDOWN` and `KEYUP` in the same call. The 22702 detour therefore recognises the carrier event (`type == 1`, `code == 0x45`, `is_character == 0`), pops the pending chord FIFO there, keeps the chord live only for that `original()` call and clears it afterwards; stale carriers (menu opened before the drain, or expired on the next pump tick) are dropped. The matcher detours resolve each control's element name (the live string at `+0x10`, else the definition's string at `+0x30 + 0x10`, because window-child controls leave the live copy empty) and bound descriptor (`+0x9C..` / `+0x124..`), compare the pending chord against the action override or the control's own per-declaration vanilla chord, call the original matcher with a synthetic descriptor event, and propagate consumption (`+0x20`). Table controls ignore raw key events; non-table controls keep vanilla behaviour and never see the carrier.
- Toggle: a toggle-chord press is consumed and hidden from the keyboard-state view until key-up; the callback fires on the game thread. With no toggle callback installed the chord is not consumed and vanilla keeps F10. While the menu is open every key and text event is swallowed except the toggle and native capture, the state view returns zeros, GUI key events are dropped, and engine actions are inactive.
- Native capture: `BeginCapture` (menu open only) keeps modifiers armed; ESCAPE or `CancelCapture` reports Cancelled, the toggle and Windows-key chords report Invalid, and the chosen chord is reported only to the callback (never auto-applied). Closing the menu cancels an armed capture.
- Engine actions: the four camera pan actions are held chords driven by the live key state and exact modifier set; activation pushes an arrow `KEYDOWN` and deactivation pushes an arrow `KEYUP` through `SDL_PushEvent`, and the keyboard-state view hides the base scancode and presents the arrow as held. Menu open, chord change or unbinding releases active directions. The screenshot and map-export taps set the same app flags the 12049 poll writes (`+0x6796`, `+0x6798`).
- Custom actions consume their chord with no carrier and call `actionTriggered` on the game thread from the SDL hook.

## Persistence

`keybinds.json` is versioned JSON (`version`, `toggle`, `overrides`), UTF-8 with optional BOM, LF or CRLF, at most 64 KiB. Only overrides are stored. A missing file is an empty config; malformed or oversize content falls back to defaults with one log line; `version > 1` is ignored and left untouched; invalid or reserved override entries are dropped individually while the rest are kept. Overrides for unregistered ids stay in memory and in the file, and bind when a custom action with that id registers. Saves write `keybinds.json.tmp` and replace the target with `MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH`; a failed replace keeps the in-memory change, logs the Win32 error and leaves the old file intact. The legacy `keybind.txt` is never opened, imported or deleted.

## Flat C ABI

`include/ck2keybind_abi.h` is versioned (`CK2KEYBIND_ABI_VERSION` 1, `CK2KEYBIND_CALLBACKS_VERSION` 3). Every struct is standard-layout and trivially copyable with pinned sizes and offsets: `Ck2KeybindActionInfo` 520 bytes (`source` appended at 488), `Ck2KeybindCustomAction` 40 bytes, `Ck2KeybindCallbacks` 48 bytes (`actionTriggered` appended at 32 in callbacks version 2, `bindingsChanged` at 40 in callbacks version 3), `Ck2KeybindApi` 120 bytes (`RegisterCustomAction` appended last at 112). All strings are NUL-terminated UTF-8 borrowed only for the call; all functions run on the game thread.

This table is loaded by the managed CK2NET host directly (`NativeLibrary.Load` on `CK2KEYBIND.dll`, then `Ck2keybind_AbiVersion` and `Ck2keybind_GetApi`); it is not part of the CK2NET native/managed host table (`ck2net/gen/abi.csv`, [docs/ABI.md](../docs/ABI.md)). The host mirror pins the sizes above and rejects a mismatched version or short table by logging one reason and answering `Unavailable`.

Exports: `Ck2keybind_AbiVersion()` returns 1; `Ck2keybind_GetApi()` returns the process-wide `const Ck2KeybindApi*`. Members: `SetCallbacks`, `Availability`, `LastError`, `ActionCount`, `ActionAt`, `SetChord`, `ResetChord`, `ResetAll`, `MenuOpen`, `SetMenuOpen`, `BeginCapture`, `CancelCapture`, `ToggleChord`, `RegisterCustomAction`. `Availability` is `0` before `Load` and `1` after; operations before `Load` return `Unavailable` with `CK2KEYBIND is not available`.

Callbacks run on the game thread with no plugin lock held. `SetCallbacks` accepts callbacks version 1 (32-byte prefix, no `actionTriggered`), version 2 (40-byte prefix, no `bindingsChanged`) and version 3 (full 48 bytes), rejecting unknown versions and short structs. Callbacks version 1 blocks custom action registration (`NotAllowed`). `bindingsChanged` fires on the game thread whenever the config is reloaded from disk (including the active-user-directory reload). `BeginCapture` returns a `Ck2KeybindResult` ordinal; `ToggleChord` copies the canonical toggle chord into the caller buffer and returns 1 on success.

## Custom actions

`RegisterCustomAction` accepts `Ck2KeybindCustomAction` (struct size at least 40): id lowercase `[a-z0-9_]` 1..63 bytes starting with `<modId>_` and naming the action, label at most 95 bytes, default chord validated with the chord grammar (`""` binds unbound). Custom actions are appended after the built-in rows, capped at 64 (`Full`), refuse duplicates first-wins (`Duplicate`, one log line naming the first owner), and refuse invalid ids/prefixes (`NotAllowed`), invalid chords (`InvalidChord`) and the toggle chord (`Reserved`). Registration is append-only with no unregister. A persisted override for the id binds at registration and is reported as `isOverride`; reset returns the action to its registered default. `ActionInfo` reports `kind = Mod`, `group = source = modId`, `property = "custom"`, `declarationCount = 0`.

## Test

`ck2se build` builds `CK2KEYBIND.dll` and copies it to `build/bin/<Config>/tests/abi/CK2KEYBIND.dll` for the shared plugin ABI check. `ck2se test` runs `ck2keybind_core_test` (grammar matrix, action table shape, effective chords, override merge/reset, JSON round-trip and tolerance, store atomic replace with an injected failure, conflicts, callback versions, custom registry, capture and dispatch, descriptor/chord mapping, matcher decisions, front-end gates, pan planner and carrier queue) and `ck2keybind_plugin_test` (loads the DLL, checks exports and load refusals, hook requests and refusal logging, ABI layout, chord/reset/menu/capture calls, callbacks versions, the active-directory reload and its `bindingsChanged` callback, and custom registration), plus `plugin_abi_test`'s version-shape check.
