# ENGINEFIXES

`enginefixes.dll` is the native engine fixes plugin loaded by CK2SE beside
`CK2NET.dll` and `CK2UI.dll`. This module resolves its interfaces, reads the user
config and installs the resizable windowed window hooks. The high-DPI mode is
built on this skeleton in later work. The module is game-free to build and test.

## Files

| Path | Purpose |
| --- | --- |
| `src/enginefixes_config.h`, `src/enginefixes_config.cpp` | Pure core: version-1 JSON config model (`high_dpi`, `resizable_window`, `window_mouse_remap`), tolerant parser, logging sink, user-dir path helper and bounded `enginefixes.json` read. |
| `src/enginefixes_window.h` | Pure resizable-window helpers: client-to-render mouse remap math and the per-frame resize tracker. |
| `src/enginefixes_plugin.cpp` | CK2SE plugin exports (`Ck2sePlugin_Version` data, `Ck2sePlugin_Load`), interface checks, user-dir resolution, config load and the resizable window hooks. |
| `test/enginefixes_core_test.cpp` | Game-free CTest suite for config defaults, tolerance rules, parse, the bounded store read path, mouse remap math and resize tracking. |
| `test/enginefixes_plugin_test.cpp` | Game-free CTest harness for the shipped DLL: exports, data-version shape, load refusals, load against a fake interface host and the resize hook install/refusal/off paths. |
| `CMakeLists.txt` | `ENGINEFIXES` target, `tests/abi/enginefixes.dll` copy and both CTest executables. |

## Build and load

- C++20, x64, `/W4`, static CRT (`/MT`), compiling against
  `ck2se/include/ck2se_plugin_api.h` and the vendored `nlohmann/json`.
- Target `ENGINEFIXES` writes `build/bin/<Config>/plugins/enginefixes.dll` with
  the release version resource generated from `ck2se/version.rc.in` and copies
  the shipped DLL to `build/bin/<Config>/tests/abi/enginefixes.dll` for the
  shared plugin ABI check. `ck2se build` stages it to `dist/plugins/enginefixes.dll`.
- `Ck2sePlugin_Version` declares name `EngineFixes`, author `CK2SE contributors`,
  CK2 3.3.3.0 compatibility and the release `VERSION`.
- `Ck2sePlugin_Load` requires the Logging, Trampoline (v2) and AddressLibrary
  interfaces. The UserDirectory interface is queried: the active user directory
  (`GetActiveUserDirectory` on v2, else `GetUserDirectory`) selects the config
  path; missing UserDirectory logs a warning and falls back to
  `%LOCALAPPDATA%\CK2SE`. Load reads the config, logs one line with the config
  path and each feature's effective `on`/`off` state, installs the resize hooks
  when `resizable_window` is on, and ends with `load: enginefixes ready`.
- With `resizable_window=true` the plugin hooks the event pump (CK2AL id 24172)
  to sample the SDL client size and, when `window_mouse_remap=true`, the mouse
  getter (CK2AL id 23031) to remap cursor pixels into the fixed startup render
  size. Missing data ids, refused hooks or missing trampolines log one refusal
  line and leave the feature inert; `Load` still succeeds.

## Config

`<user dir>\ck2options\enginefixes.json` is versioned JSON, UTF-8 with optional
BOM, LF or CRLF, at most 64 KiB. It is read-only for now.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `version` | number | `1` | Config format version. |
| `high_dpi` | boolean | `true` | Enable the high-DPI display mode. |
| `resizable_window` | boolean | `true` | Enable the resizable windowed window. |
| `window_mouse_remap` | boolean | `true` | Remap mouse coordinates from the stretched window to the render size. Ignored when `resizable_window` is false. |

A missing file is the defaults. Malformed, oversize or unreadable content falls
back to defaults with one warning line naming the reason. Unknown keys are
ignored. A non-boolean value for a known key falls back to that key's default
with one warning.

## Test

`ck2se build` builds `enginefixes.dll` and copies it to
`build/bin/<Config>/tests/abi/enginefixes.dll`. `ck2se test` runs
`enginefixes_core_test` (defaults, parse tolerance, BOM/CRLF, bounded store
read, mouse remap and resize tracker math) and `enginefixes_plugin_test` (exports,
`Ck2sePlugin_Version` is data, load refusals, config path and state log lines,
user-dir fallbacks, resize hook install, refusal and config-off paths), plus
`plugin_abi_test`'s version-shape check.
