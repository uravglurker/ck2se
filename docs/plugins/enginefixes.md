# EngineFixes

`enginefixes.dll` is the native CK2SE plugin for engine display fixes. It loads
beside `CK2NET.dll` and `CK2UI.dll`, resolves its interfaces and reads a per-user
JSON config. This page is the module stub; the feature documentation for
high-DPI mode and the resizable windowed window will follow with those features.

## Config

The config file is `<CK2 user directory>\ck2options\enginefixes.json`: UTF-8
with optional BOM, LF or CRLF, at most 64 KiB, read-only for now.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `version` | number | `1` | Config format version. |
| `high_dpi` | boolean | `true` | Enable the high-DPI display mode. |
| `resizable_window` | boolean | `true` | Enable the resizable windowed window. |

A missing file uses the defaults. Malformed, oversize or unreadable content uses
the defaults with one warning log line naming the reason. Unknown keys are
ignored. A non-boolean value for a known key falls back to that key's default
with one warning. On load the plugin logs the config path and each feature's
effective `on`/`off` state, then `load: enginefixes ready`.

## Build target

CMake target `ENGINEFIXES` compiles `enginefixes/src` against
`ck2se/include/ck2se_plugin_api.h` and the vendored `nlohmann/json` (C++20, x64,
`/W4`, `/MT`). It writes `build/bin/<Config>/plugins/enginefixes.dll` with the
generated version resource, copies it to
`build/bin/<Config>/tests/abi/enginefixes.dll` for the shared plugin ABI check,
and `ck2se build` stages it to `dist/plugins/enginefixes.dll`. Module details
and tests: [enginefixes/README.md](../../enginefixes/README.md).
