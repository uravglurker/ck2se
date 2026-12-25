# CK2KEYBIND

`CK2KEYBIND.dll` is the native keybind plugin loaded by CK2SE beside `CK2NET.dll`
and `CK2UI.dll`. It owns the action table, chord grammar, user overrides and the
flat C ABI the CK2NET host binds to. The module is game-free to build and test.

## Files

| Path | Purpose |
| --- | --- |
| `include/ck2keybind_abi.h` | Flat C ABI: ABI version 1, callbacks version 2, POD structs, enums and function table with pinned sizes and offsets. |
| `src/ck2keybind_core.h`, `src/ck2keybind_core.cpp` | Pure core: chord parser/formatter/validator, generated action table model, overrides and effective chords, conflicts, JSON persistence model, custom action registry, capture and dispatch state. |
| `src/ck2keybind_store.h`, `src/ck2keybind_store.cpp` | Config path building, bounded read and atomic `keybinds.json` replace (temp + `MoveFileExW`), plus the legacy-path helper. |
| `src/ck2keybind_abi.cpp` | `Ck2keybind_AbiVersion`, `Ck2keybind_GetApi`, runtime state and the append-only function table. |
| `src/ck2keybind_plugin.cpp` | CK2SE plugin exports (`Ck2sePlugin_Version` data, `Ck2sePlugin_Load`), interface checks, user-dir resolution and the config path log line. |
| `src/ck2keybind_action_table.h` | Generated action table (`ck2keybind/gen/` inputs, `gen-keybind-actions`); do not edit by hand. |
| `test/ck2keybind_core_test.cpp` | Game-free CTest suite for the pure core, persistence model and store. |
| `test/ck2keybind_plugin_test.cpp` | Game-free CTest harness for the shipped DLL: exports, load refusal, ABI table, calls and custom actions. |
| `CMakeLists.txt` | `CK2KEYBIND` target, `tests/abi/CK2KEYBIND.dll` copy and both CTest executables. |

## Build and load

- C++20, x64, `/W4`, static CRT (`/MT`), compiling against `ck2se/include/ck2se_plugin_api.h` and the vendored `nlohmann/json`.
- Target `CK2KEYBIND` writes `build/bin/<Config>/plugins/CK2KEYBIND.dll` with the release version resource generated from `ck2se/version.rc.in`.
- `Ck2sePlugin_Version` declares name `CK2Keybind`, author `CK2SE contributors`, CK2 3.3.3.0 compatibility and the release `VERSION`.
- `Ck2sePlugin_Load` requires the Logging, Trampoline (v2) and AddressLibrary interfaces. The UserDirectory interface is queried: the active user directory (`GetActiveUserDirectory` on v2, else `GetUserDirectory`) selects the config path and the base user directory is checked for a legacy `keybind.txt`, which is only reported as ignored. Missing UserDirectory logs a warning and falls back to `%LOCALAPPDATA%\CK2SE`.
- The config file is `<user dir>\ck2options\keybinds.json`; the chosen path is logged once. No SDL or engine hooks are installed yet; the input layer and matcher hooks build on this module and its ABI.

## Action table and chords

- Built-in actions come from the generated table: 101 GUI actions (224 declarations, 230 group-path rows, 7 unbound declarations) and 6 engine actions, 107 total. Action ids are exact `<element>.<property>` for GUI actions, fixed `engine.*` for engine actions, and mod-defined `<modId>_<name>` for custom actions.
- A chord is a physical scancode (SDL2 values) plus a modifier set (`CTRL`, `ALT`, `SHIFT`, `GUI`). Canonical text is `CTRL+ALT+SHIFT+KEY`, `""` is unbound, `SHIFT+V` is distinct from `V`, and the Windows key/GUI modifier cannot be named.
- Validation returns the single-line error texts of the design contract and a result code; conflicts are reported separately and never reject `SetChord`.
- Effective chord rules: a user override replaces the chord for every declaration of an action; without an override a GUI action matches each declaration's own shipped chord and a divergent group's `defaultChord` is display/reset metadata only; engine and custom actions use their default chord.
- `SetChord(actionId, defaultChord)` removes the override; `ResetChord` removes the override; `ResetAll` clears every override (including dormant unregistered ids) but leaves the toggle chord.

## Persistence

`keybinds.json` is versioned JSON (`version`, `toggle`, `overrides`), UTF-8 with optional BOM, LF or CRLF, at most 64 KiB. Only overrides are stored. A missing file is an empty config; malformed or oversize content falls back to defaults with one log line; `version > 1` is ignored and left untouched; invalid or reserved override entries are dropped individually while the rest are kept. Overrides for unregistered ids stay in memory and in the file, and bind when a custom action with that id registers. Saves write `keybinds.json.tmp` and replace the target with `MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH`; a failed replace keeps the in-memory change, logs the Win32 error and leaves the old file intact. The legacy `keybind.txt` is never opened, imported or deleted.

## Flat C ABI

`include/ck2keybind_abi.h` is versioned (`CK2KEYBIND_ABI_VERSION` 1, `CK2KEYBIND_CALLBACKS_VERSION` 2). Every struct is standard-layout and trivially copyable with pinned sizes and offsets: `Ck2KeybindActionInfo` 520 bytes (`source` appended at 488), `Ck2KeybindCustomAction` 40 bytes, `Ck2KeybindCallbacks` 40 bytes (`actionTriggered` appended at 32 in callbacks version 2), `Ck2KeybindApi` 120 bytes (`RegisterCustomAction` appended last at 112). All strings are NUL-terminated UTF-8 borrowed only for the call; all functions run on the game thread.

Exports: `Ck2keybind_AbiVersion()` returns 1; `Ck2keybind_GetApi()` returns the process-wide `const Ck2KeybindApi*`. Members: `SetCallbacks`, `Availability`, `LastError`, `ActionCount`, `ActionAt`, `SetChord`, `ResetChord`, `ResetAll`, `MenuOpen`, `SetMenuOpen`, `BeginCapture`, `CancelCapture`, `ToggleChord`, `RegisterCustomAction`. `Availability` is `0` before `Load` and `1` after; operations before `Load` return `Unavailable` with `CK2KEYBIND is not available`.

Callbacks run on the game thread with no plugin lock held. `SetCallbacks` accepts callbacks version 1 (32-byte prefix, no `actionTriggered`) and version 2 (full 40 bytes), rejecting unknown versions and short structs. Callbacks version 1 blocks custom action registration (`NotAllowed`). `BeginCapture` returns a `Ck2KeybindResult` ordinal; `ToggleChord` copies the canonical toggle chord into the caller buffer and returns 1 on success.

## Custom actions

`RegisterCustomAction` accepts `Ck2KeybindCustomAction` (struct size at least 40): id lowercase `[a-z0-9_]` 1..63 bytes starting with `<modId>_` and naming the action, label at most 95 bytes, default chord validated with the chord grammar (`""` binds unbound). Custom actions are appended after the built-in rows, capped at 64 (`Full`), refuse duplicates first-wins (`Duplicate`, one log line naming the first owner), and refuse invalid ids/prefixes (`NotAllowed`), invalid chords (`InvalidChord`) and the toggle chord (`Reserved`). Registration is append-only with no unregister. A persisted override for the id binds at registration and is reported as `isOverride`; reset returns the action to its registered default. `ActionInfo` reports `kind = Mod`, `group = source = modId`, `property = "custom"`, `declarationCount = 0`.

## Test

`ck2se build` builds `CK2KEYBIND.dll` and copies it to `build/bin/<Config>/tests/abi/CK2KEYBIND.dll` for the shared plugin ABI check. `ck2se test` runs `ck2keybind_core_test` (grammar matrix, action table shape, effective chords, override merge/reset, JSON round-trip and tolerance, store atomic replace with an injected failure, conflicts, custom registry, capture and dispatch) and `ck2keybind_plugin_test` (loads the DLL, checks exports and load refusals, ABI layout, chord/reset/menu/capture calls, callbacks versions and custom registration), plus `plugin_abi_test`'s version-shape check.
