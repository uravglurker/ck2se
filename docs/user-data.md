# User data layout

Every file CK2SE components generate inside the CK2 user directory lives under one
root, `<CK2 user dir>\ck2se\`, split by purpose:

```
<CK2 user dir>\
  ck2se\
    config\
      enginefixes.json
      keybinds.json
      plugins\<plugin>.json
    logs\
      CK2SE-<YYYY-MM-DD-HHMMSS>.log
      CK2SE-refused-<YYYY-MM-DD-HHMMSS>.log
    cache\
      assets\
      ui\<mod>.json
      webview2\
```

- **config** holds user-editable configuration: plugin configs and the EngineFixes
  and CK2KEYBIND files. The player's plugin override is
  `<CK2 user dir>\ck2se\config\plugins\<plugin>.json`; `<plugin>.json` beside the DLL
  stays the shipped default.
- **logs** holds one dated file per run. The core opens
  `CK2SE-<YYYY-MM-DD-HHMMSS>.log` (the timestamp is local time; a same-second
  collision adds `-1`, `-2`, ...). Every component logs through the core Logging
  interface into that file. A refused duplicate initialisation writes its own
  `CK2SE-refused-<YYYY-MM-DD-HHMMSS>.log` beside the run log without touching the
  live run's log.
- **cache** holds transient data that can be deleted at any time: converted asset
  PNGs in `cache\assets`, per-mod UI geometry in `cache\ui\<mod>.json`, and the
  CK2UI WebView2 user-data profile in `cache\webview2`.

The CK2 user directory is the one the core resolves (see [ck2se.md](ck2se.md),
"User directory and configuration"): the game's published value, falling back to
`-userdir=`, `userdir.txt` next to `CK2game.exe`, or the Documents folder joined
with `Paradox Interactive\Crusader Kings II`.

When the user directory cannot be resolved or written, the fallback tree is
`%LOCALAPPDATA%\CK2SE\{config,logs,cache}` (the launcher's `config.json` already
lives at `%LOCALAPPDATA%\CK2SE\config.json`). The core log falls back to
`%TEMP%\ck2se\logs` only when `%LOCALAPPDATA%` is also unwritable.

Writers:

| Component | Path |
| --- | --- |
| core log | `<user dir>\ck2se\logs\CK2SE-<YYYY-MM-DD-HHMMSS>.log` |
| core refusal log | `<user dir>\ck2se\logs\CK2SE-refused-<YYYY-MM-DD-HHMMSS>.log` |
| plugin config override | `<user dir>\ck2se\config\plugins\<plugin>.json` |
| EngineFixes | `<active user dir>\ck2se\config\enginefixes.json` (read only) |
| CK2KEYBIND | `<active user dir>\ck2se\config\keybinds.json` |
| CK2NET asset cache | `<active user dir>\ck2se\cache\assets\` |
| CK2NET UI geometry | `<active user dir>\ck2se\cache\ui\<mod>.json` |
| CK2UI WebView2 profile | `<user dir>\ck2se\cache\webview2\` |

The layout is a clean break: components do not dual-write to the former
`ck2options\`, `ck2net\` or `webui\` folder names, and those folders are simply
abandoned. The launcher's own `%LOCALAPPDATA%\CK2SE\config.json` keeps its
location.
