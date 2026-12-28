# EngineFixes

`enginefixes.dll` is the native CK2SE plugin for engine display fixes. It loads
beside `ck2net.dll` and `ck2ui.dll`, resolves its interfaces and reads a per-user
JSON config. This page documents the high-DPI display mode (automatic UI scale
and automatic refresh rate), the resizable windowed window feature and the
edge-pan bounds, pointer mapping, focus gate, camera aspect sync and full
disable option.

## Load and interfaces

`Ck2sePlugin_Version` is exported as data and declares name `EngineFixes`,
author `CK2SE contributors`, version from `VERSION` and CK2 3.3.3.0
compatibility. `Ck2sePlugin_Load` requires the Logging, Trampoline and
AddressLibrary interfaces: a missing Logging interface returns `false`, and a
missing Trampoline or AddressLibrary interface logs
`load: the trampoline interface (v2) is missing - EngineFixes refuses to load`
(or the address library equivalent) and returns `false`. UserDirectory is
optional: the config path uses the active user directory
(`GetActiveUserDirectory` on v2, else `GetUserDirectory`), and a missing or
silent interface logs one warning and falls back to the `%LOCALAPPDATA%\CK2SE`
tree (the config path is then `%LOCALAPPDATA%\CK2SE\config\enginefixes.json`).

Load reads the config, logs one line naming the path and each effective feature
state (`load: enginefixes config '<path>' (high_dpi=on, auto_scale=on,
auto_refresh_rate=on, dpi_scale_percent=100, resizable_window=on,
window_rebuild=on, edge_pan_focus=on, disable_edge_panning=off)`), then applies
each enabled feature. A missing CK2AL id,
refused hook or missing trampoline inside a feature logs one refusal line and
leaves that feature inert; it never fails `Load`, which ends with
`load: enginefixes ready`.

With every feature off (the explicit all-options-off config defined under
Config) `Load` is inert: it validates the required interfaces, reads the
config, logs the config line, four info lines reporting the disabled feature
groups and `load: enginefixes ready`, and returns `true`. It requests no hook,
makes no address-library lookup, makes no DPI awareness call, opens no registry
key, starts no thread or timer, writes or backs up no file (including
`settings.txt`) and touches no game state; the game stays vanilla.

## Config

The config file is `<CK2 user directory>\ck2se\config\enginefixes.json`: UTF-8
with optional BOM, LF or CRLF, at most 64 KiB, read-only (the plugin never
writes it).

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `version` | number | `1` | Config format version marker; the parser accepts it and does not reject other values. |
| `high_dpi` | boolean | `true` | Enable the high-DPI display mode: process per-monitor DPI awareness and the `Graphics` constructor hook (automatic UI scale when `auto_scale` is on, launcher window scaling when `auto_scale` is on, plus game-window capture for resize/monitor sampling). |
| `auto_scale` | boolean | `true` | Automatically set the effective UI scale from the OS display scaling of the monitor the game window is on, on boot, on every committed resize and on a monitor move (requires `high_dpi=true`; `false` leaves the user `gui_scale` untouched). |
| `auto_refresh_rate` | boolean | `true` | Automatically set the game `refreshRate` (`GraphicsSettings+0x54`) to the current refresh rate of the monitor the game window is on, on boot, on every committed resize/monitor move and when the display mode changes (requires `high_dpi=true`; `false` leaves the game refresh rate untouched). |
| `dpi_scale_percent` | integer | `100` | Manual multiplier in percent applied on top of the OS display DPI factor (`dpi/96`) for the automatic UI scale on every path (boot, resize settlement/monitor move, launcher); `25..400`, e.g. `125` = x1.25. |
| `resizable_window` | boolean | `true` | Enable true render resize for the plain windowed window (windowed, not fullscreen or borderless). |
| `window_rebuild` | boolean | `true` | Rebuild the main-menu frontend and the in-game HUD in place at the new logical size after a committed resize/DPI/monitor change, and suppress the main-menu Steam promo browser (`rtt_view`) so the menu stays static and the rebuild is safe; when off the resize keeps the current UI and the vanilla promo browser stays. |
| `edge_pan_focus` | boolean | `true` | Only allow map cursor edge pan while the game window is focused (the foreground window belongs to the game process). With `resizable_window` on, the camera edge-bounds sync and client-pointer mapping stay active when this is off; only the focus gate is disabled. |
| `disable_edge_panning` | boolean | `false` | Disable cursor edge pan on the map entirely: the camera edge-pan rect is widened on every camera update so the cursor never pans the map, focused or unfocused; keyboard pan (arrows/WASD) stays active. Overrides `edge_pan_focus` (which becomes redundant when this is on). |

**All options off (inert contract).** The DLL is inert only when an explicit
`enginefixes.json` disables every feature flag:

```json
{
  "version": 1,
  "high_dpi": false,
  "auto_scale": false,
  "auto_refresh_rate": false,
  "resizable_window": false,
  "window_rebuild": false,
  "edge_pan_focus": false,
  "disable_edge_panning": false
}
```

`dpi_scale_percent` has no effect when `high_dpi=false` (any valid integer is
accepted; an invalid one still logs its parser warning) and `version` is not
validated; unknown keys are ignored without a warning. A missing config file or
an omitted key falls back to its default, which enables `high_dpi`,
`auto_scale`, `auto_refresh_rate`, `resizable_window`, `window_rebuild` and
`edge_pan_focus`, so all-options-off requires the explicit file (or all seven
keys) above.

What each off flag turns off:

- `high_dpi=false`: no process DPI awareness call (the process stays at its
  vanilla awareness), no `Graphics` constructor hook, no launcher scaling and
  no game-window capture. `auto_scale` and `auto_refresh_rate` have no effect
  without it.
- `auto_scale=false`: with `high_dpi=true`, the constructor hook still installs
  for game-window capture while the launcher path stays vanilla, but no
  automatic `gui_scale` is computed, injected or persisted at boot, resize or
  monitor move; with `high_dpi=false` it has no additional effect.
- `auto_refresh_rate=false`: with `high_dpi=true`, the plugin never writes
  `settings+0x54` or queries display modes or monitor refresh rates; with
  `high_dpi=false` it has no additional effect.
- `resizable_window=false`: no event pump, frame-ready or sprite draw hooks, no
  SDL window-size/minimum-size lookups, no client-size/DPI/monitor sampling and
  no mouse getter hook; resize behaviour is vanilla. The constructor hook still
  installs only when `high_dpi=true`.
- `window_rebuild=false`: no frontend/in-game UI rebuild and no Steam promo
  browser suppression hooks; a resize keeps the current UI and the vanilla
  promo browser stays. It has no effect when `resizable_window=false`.
- `edge_pan_focus=false`: the focus gate is off. With `resizable_window=true`
  the camera update hook and mouse getter still install for edge-bounds sync and
  client-pointer mapping; with `disable_edge_panning=true` the focus flag is
  redundant.
- `disable_edge_panning=false`: cursor edge pan stays vanilla (subject to
  `edge_pan_focus`). The camera update hook still installs when
  `resizable_window=true` or `edge_pan_focus=true`.

In the all-off state the only observable activity is the config read, the
standard interface validation (Logging, Trampoline and AddressLibrary are still
required for `Load` to succeed), the info log lines (`load: enginefixes config
...`, `dpi: high_dpi is off - no DPI awareness call and no gui_scale hook
(auto_scale=off)`, `refresh: auto_refresh_rate is off - the game refreshRate is
left untouched`, `window: resizable_window is off - no resize hooks installed`,
`edge_pan: edge_pan_focus is off - no edge-pan hook installed`,
`load: enginefixes ready`) and the `Ck2sePlugin_Version`/`Ck2sePlugin_Load`
exports. No hook request, address-library lookup, DPI call, registry access,
thread/timer, file write, UI/font cache change or game-state access occurs.

No `enginefixes.json` is shipped in the repository: the file is read from the
user directory and an absent file (or absent keys) means the defaults above
(`disable_edge_panning=false`, `edge_pan_focus=true`, etc.). The
`disable_edge_panning` key follows the same tolerant parsing as the other
booleans: absent/false keeps cursor edge pan, true disables it, and a
non-boolean value logs one warning and falls back to `false`.

The stretch-mode `window_mouse_remap` key is removed; a file that still has it
is accepted and the key is ignored like any other unknown key, without a
warning.

A missing file uses the defaults silently. Malformed, oversize or unreadable
content uses the defaults with one warning log line naming the reason:
`enginefixes: malformed JSON; using defaults`,
`enginefixes: config is larger than 64 KiB; using defaults`, or
`enginefixes: could not read the config (<error>); using defaults`. Unknown keys
are ignored. A non-boolean value for a known boolean key falls back to that
key's default with `enginefixes: '<key>' is not a boolean; using default
true|false`; a non-integral `dpi_scale_percent` logs `enginefixes: '<key>' is
not an integer; using default 100` and an out-of-range one logs `enginefixes:
'<key>' is outside 25..400; using default 100`.

## High-DPI display mode

CK2 3.3.3 is only system-DPI-aware (a dynamic `SetProcessDPIAware` in `main`,
no manifest) and draws the UI at `gui_scale = 1.0` in physical pixels. On a
125/150/200% display the UI is therefore too small, and on a mixed-DPI desktop
Windows stretches the window.

With `high_dpi=true` (default):

- **Process awareness.** `Ck2sePlugin_Load` runs while the game process is
  still suspended and before the first game instruction, so it sets awareness
  there: `SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)`,
  falling back to `SetProcessDpiAwareness(PROCESS_PER_MONITOR_DPI_AWARE)`, then
  `SetProcessDPIAware`. An already DPI-aware process is left untouched. The
  entry points are resolved dynamically from `user32.dll` and `shcore.dll`.
  After the attempt the plugin reads the real awareness
  (`GetProcessDpiAwareness` from `shcore.dll`, plus
  `GetThreadDpiAwarenessContext`/`GetAwarenessFromDpiAwarenessContext` and
  `AreDpiAwarenessContextsEqual` against the per-monitor-v2 pseudo-handle) and
  logs the true outcome from that query, not from a success return. The legacy
  `IsProcessDPIAware` answer is logged alongside but is not trusted as
  verification. One log line names the verified call, or why each failed. A
  failure never fails `Load`; the game's own `IsProcessDPIAware` check still
  runs. With `high_dpi=false` no awareness call is made.
- **Compatibility override requirement (known issue).** Windows blocks any
  awareness change when the executable has a DPI compatibility override in
  `HKCU` or `HKLM\Software\Microsoft\Windows NT\CurrentVersion\AppCompatFlags\Layers`
  (the "Disable display scaling on high DPI settings" checkbox, stored as
  `~ DPIUNAWARE`). Under that layer `SetProcessDpiAwarenessContext` and
  `SetProcessDpiAwareness` fail with access denied and `SetProcessDPIAware`
  returns true while the process stays unaware. The plugin reads (never
  modifies) the Layers key for the running image path, matched
  case-insensitively, and when the process is actually unaware it logs one
  warning naming the override value and hive when found, the fix (clear
  "Disable display scaling on high DPI settings" in the game executable's
  Properties -> Compatibility -> Change high DPI settings and restart), and
  that high-DPI mode is inactive until then. Remove any DPI override on
  `CK2game.exe` or high-DPI awareness cannot apply. If the query reports the
  process aware only at system or per-monitor level the log reports verified
  awareness without claiming per-monitor v2.
- **Automatic UI scale (`auto_scale`).** `high_dpi=true` installs a detour on the
  `Graphics` constructor (CK2AL id 22291) regardless of `auto_scale`; the hook
  captures the game window handle and, only when `auto_scale=true`, derives the
  automatic UI scale. `auto_scale` and `high_dpi` are separate settings:
  - `high_dpi=false` makes no awareness call and installs no constructor hook;
    the process stays vanilla and `auto_scale` is inactive (logged as
    `dpi: high_dpi is off - no DPI awareness call and no gui_scale hook
    (auto_scale=on is inactive without high_dpi)`). The automatic scale is
    tied to process DPI awareness: a DPI-unaware process sees virtualized
    monitor metrics and the OS stretches its window, so the scale is not
    derived there.
  - `high_dpi=true, auto_scale=false` keeps the awareness call and the
    constructor hook (for the game-window capture the resize/monitor sampler
    uses) but never overrides the user `gui_scale`: at boot the trampoline
    runs with the settings value as-is and logs once
    `dpi: auto_scale is off - user gui_scale is left untouched; the Graphics
    constructor hook only captures the game window`. Resizes and monitor moves
    still refresh the UI layout, at the user's scale.
  - `high_dpi=true, auto_scale=true` (the default) derives the effective scale.

  The engine bakes `gui_scale` when `Graphics` is constructed (logical size,
  transforms and the font-replacement flag are derived from
  `GraphicsSettings+0x70/+0x7c` once at startup), so the settings value must be
  in place before the constructor runs. The detour acts only for the game's
  global `GraphicsSettings`: CK2AL data id 202274 `system_settings` resolves to
  a pointer slot whose value is the system-settings object, and the
  `GraphicsSettings*` is at `+0x10` of that object. The launcher's stack-local
  settings and 1000x600 window take the launcher path instead (next). It reads
  the user scale, `gui_scale_min` and `gui_scale_max` (`+0x70/+0x74/+0x78`) and
  the render size (`+0x48/+0x4c`), then
  computes the composed scale (the user slider and `dpi_scale_percent` still
  multiply the monitor's OS scaling factor `dpi/96`, so `user=1.0` and
  `dpi_scale_percent=100` give the pure OS factor):

  `effective = clamp(user * dpi/96 * dpi_scale_percent/100, gui_scale_min, gui_scale_max)`

  rounded to 0.001 and capped so `render_w / effective >= 1024` and
  `render_h / effective >= 720` (the logical layout floor). The cap never drops
  below `gui_scale_min`; a zero or unknown render size skips the cap. The detour
  writes the effective scale at `settings+0x70`, calls the trampoline, then
  restores the user value so the in-game slider and `settings.txt` keep it and
  the DPI scale does not compound across restarts. A failed read or write leaves
  the constructor untouched and calls the trampoline directly.

  **`dpi_scale_percent` is the manual multiplier on top of the OS scale.** It
  multiplies the monitor factor `dpi/96` on every automatic UI scale path: the
  boot `Graphics` constructor (game and launcher), every committed resize
  settlement, a monitor move, and the in-game rebuild re-derive (the same
  settlement path). The game's own `gui_scale` slider (`settings.txt`) also
  multiplies (`user * dpi/96 * dpi_scale_percent/100`). Worked example: a 192
  DPI monitor (200%) with `dpi_scale_percent` set to `125` gives
  `1.0 * 2.0 * 1.25 = 2.5` (the launcher likewise becomes 2500x1500 at scale
  2.5); at 144 DPI (150%) with `150` it gives `2.25`. The value is accepted as
  an integer `25..400` (default `100`); a non-integral, non-numeric or
  out-of-range value falls back to `100` with one warning. The percent still
  passes through `gui_scale_min`/`gui_scale_max` and the 1024x720 logical floor:
  `25` at 192 DPI is a raw 0.5 clamped up to the minimum, `400` at 96 DPI is a
  raw 4.0 clamped to the maximum (3.0 by default). With `auto_scale=false` or
  `high_dpi=false` the automatic scale (and with it `dpi_scale_percent`) is
  inactive and the user scale stays untouched.
- **Launcher window scaling.** CK2 3.3.3 creates the launcher window before the
  game window: 1000x600, `SDL_WINDOW_SHOWN` only (not resizable, centered on the
  display), with a stack-local `GraphicsSettings` whose size is 1000x600 and
  `gui_scale` 1.0; the launcher's `Graphics` is constructed from that stack
  object, same constructor hook. With `high_dpi=true` and `auto_scale=true` the
  hook recognises the non-game settings object and applies the launcher scale:
  `scale = clamp(dpi/96 * dpi_scale_percent/100, 1.0, gui_scale_max)` rounded
  down to 0.001 (never below 1.0, so a 100% display is vanilla; 192 DPI with
  `dpi_scale_percent` `125` gives 2.5), further capped
  so `1000x600 * scale` fits inside the launcher monitor's work area
  (`GetMonitorInfoA` work rect of `MonitorFromWindow`; primary-screen
  `GetSystemMetrics` fallback). The render size is
  `round(1000 * scale) x round(600 * scale)` (2000x1200 at 200%), so the
  launcher logical layout stays 1000x600 (`render / scale`), exactly as the
  vanilla window; the hook writes the scaled size `+0x48/+0x4c` and scale
  `+0x70` into the stack settings, calls `SDL_SetWindowSize` and centers the
  window in the work area with `SDL_SetWindowPosition`, verifies the client
  size through `SDL_GetWindowSize` (all three resolved from `SDL2.dll`), calls
  the trampoline, then restores the stack settings (the launcher has no user
  value to persist). A work area smaller than `1000x600`, a scale of 1.0, a
  failed resize verification, unreadable settings, a missing CK2AL data id
  202273 (`sdl_window`), unavailable SDL entry points or a missing work area
  leave the launcher vanilla and call the trampoline unchanged. `auto_scale=false`
  and `high_dpi=false` also leave the launcher vanilla. Limits: the launcher
  window is sized and centered once at construction (no resize handling after
  that) and is still not user-resizable; the fit cap and centering apply to the
  client area, so when the fit cap binds (a work area below `1000x600 * scale`)
  the native title bar and borders can extend past the work area; the
  launcher's font substitution follows the same `gui_scale_font_replacement`
  threshold as the game; a non-binary scale such as 1.21 can round the logical
  size by one pixel.
- **DPI detection.** `GetDpiForWindow` on the window handle passed to the
  constructor, else `GetDpiForMonitor(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), MDT_EFFECTIVE_DPI)`,
  else the primary monitor via `MonitorFromPoint({0,0}, MONITOR_DEFAULTTOPRIMARY)`,
  else 96. A DPI outside 48..960 counts as invalid. The engine carries the
  window handle as 32 bits; the log records when upper bits were dropped. Every
  read is SEH-guarded.
- **Logging.** Load logs the verified awareness outcome. A verified per-monitor
  v2 process logs `dpi: per-monitor v2 awareness ok via
  SetProcessDpiAwarenessContext(PER_MONITOR_AWARE_V2) - verified (actual:
  GetProcessDpiAwareness=2, thread_context=2 (per-monitor v2),
  IsProcessDPIAware=1)` (the per-monitor and system fallback lines carry the
  same `- verified (actual: ...)` suffix, an already-aware process logs
  `dpi: process is already DPI aware - no awareness call made (actual: ...)`,
  and a successful v2 call whose thread context is not confirmed per-monitor
  v2 logs `... reported success but the thread context is not confirmed as
  per-monitor v2 - the process is DPI aware anyway (actual: ...)`).
  When a call reports success but the actual query is unavailable the plugin
  warns `dpi: <call> reported success but the actual process awareness could
  not be queried (actual: ...) - treating awareness as applied but
  unverified`. When the process is actually unaware after the attempt it warns
  `dpi: process is still DPI unaware (actual: ...) after the awareness attempt
  (<call summary>) - found DPI compatibility override "~ DPIUNAWARE" for
  CK2game.exe in HKCU\Software\Microsoft\Windows NT\CurrentVersion\AppCompatFlags\Layers;
  clear "Disable display scaling on high DPI settings" in CK2game.exe
  Properties -> Compatibility -> Change high DPI settings and restart the game
  - high-DPI mode is inactive until then` (without a detected override the line
  says no DPI compatibility override was found and gives the same fix), and
  `dpi: no awareness call succeeded (SetProcessDpiAwarenessContext ...,
  SetProcessDpiAwareness ..., SetProcessDPIAware ...) - continuing without a
  change (actual: ...)` when no call succeeded and the query failed. Load then
  logs the constructor hook line `hooked: graphics constructor (id 22291) at
  <target>, trampoline <trampoline>` and, with auto_scale on, `dpi: armed -
  auto_scale=on, gui_scale = clamp(user * dpi/96 * percent/100, min, max) with a
  1024x720 logical floor (dpi_scale_percent=..., GetDpiForWindow=yes|no,
  GetDpiForMonitor=yes|no, MonitorFromWindow=yes|no)` (with `auto_scale=off`
  the armed line says `dpi: armed - auto_scale=off, user gui_scale is left
  untouched (...)`). Each apply logs `dpi: gui_scale user=... dpi=... percent=...
  effective=... render=...x... cap=... fonts=scaled|normal hwnd=0x...
  dpi_source=window|monitor|default96`,
  with optional `min_clamp`/`max_clamp` flags, `cap=none` or `cap=<value>`
  (`(min)` when held at the minimum scale), `fonts=scaled` when
  `effective >= gui_scale_font_replacement` (at which point the engine
  substitutes the `fontname_gui_scaled` bitmap font), and `upper-bits-dropped`
  when the 32-bit window handle lost bits. A failed restore of the user value
  warns `dpi: could not restore the user gui_scale after Graphics construction`.
  The launcher apply logs `dpi: launcher gui_scale dpi=... percent=...
  effective=... logical=1000x600 render=...x... work=...x...
  centered=(X,Y)` with optional `max_clamp`/`fit_clamp` flags; a 1.0 scale logs
  `dpi: launcher scale is 1.000 (dpi=... percent=...) - the launcher window
  stays 1000x600`; an unavailable launcher resize logs one warning
  `dpi: launcher scaling skipped (<reason>) - the launcher window stays
  vanilla`, and a failed resize or unwritable settings logs
  `dpi: launcher window resize to WxH failed ...` or `dpi: launcher
  GraphicsSettings is not writable - the launcher stays vanilla`. A missing
  `sdl_window` data id 202273 logs `dpi: CK2AL data id 202273 (sdl_window) is
  missing - the launcher window stays vanilla` at load and does not affect the
  game scaling.
  Refusals log one line and leave the feature inert: `dpi: CK2AL data id 202274
  (system_settings) is missing - high-DPI gui_scale stays inert`,
  `dpi: graphics constructor hook (id 22291) was refused - high-DPI gui_scale
  stays inert`, or `... has no trampoline - ...`. `high_dpi=false` logs
  `dpi: high_dpi is off - no DPI awareness call and no gui_scale hook
  (auto_scale=on is inactive without high_dpi)` (or `(auto_scale=off)`), makes
  no awareness call, installs no hook and leaves the process vanilla.
- **Per-monitor DPI and monitor moves.** The `Graphics` constructor hook
  captures the game HWND (32-bit low part). With `high_dpi=true` and
  `resizable_window=true` the resize pump sampler queries `GetDpiForWindow` on
  it each frame (fallback: the window monitor's `GetDpiForMonitor`, the
  primary-monitor DPI, then 96) and identifies the window's current monitor with
  `MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST)` and `GetMonitorInfoA`
  (the `MONITORINFOEXA.szDevice` name, for example `\\.\DISPLAY1`). A changed
  DPI or a changed monitor name counts as a new settle target just like a size
  change, so a move to another monitor refreshes the UI even when the client
  size and DPI are unchanged. When a settled target applies, with auto_scale
  active the plugin re-derives the effective `gui_scale` from the current user
  `gui_scale`, the sampled monitor DPI, `dpi_scale_percent` (the manual
  multiplier on top of the monitor factor on every settlement, including
  monitor moves), `gui_scale_min/max` and the 1024x720 logical floor (on every
  committed resize settlement, not only when the sampled DPI changed), writes
  `Graphics+0x1e8`
  (and the font flag `Graphics+0x26c`), resets the device and rebuilds the
  main-menu frontend or the in-game HUD at the new logical size (see below). It
  logs the `dpi: gui_scale ...` line, for a monitor move `window: monitor moved
  <old> -> <new> (scale S, dpi D) - refreshing the UI`, the `window: resized
  to ...` line and the `window: ui rebuild ...` line; moving back refreshes and
  restores again. A sample from the same monitor with the same size and DPI is
  a no-op, an unknown monitor identity never counts as a change, repeated moves
  settle and apply like any other target, and a monitor change sampled between
  the pump tick and the apply revalidates and waits for fresh samples. A failed
  target is not retried until the size, DPI or monitor changes. With
  `auto_scale=false` the monitor move still refreshes the UI at the user's
  scale (the scale is never recomputed); with `high_dpi=false` no game HWND is
  captured, so monitor identity is unknown and only client-size resizes apply.
  When the window crosses a mixed-DPI boundary the window manager usually
  changes the client size too (non-client border metrics differ per monitor);
  the monitor move settles first at the pre-move client size and the following
  client-size change settles again, so one move can cause two rebuilds.
- **Limits.** A DPI compatibility override on `CK2game.exe`
  ("Disable display scaling on high DPI settings", `~ DPIUNAWARE` in
  `AppCompatFlags\Layers`) blocks process awareness; clear it or high-DPI
  awareness cannot apply and the log warns about it. Text does not resample; the engine only switches to
  the `fontname_gui_scaled` alternate bitmap font at the font-replacement
  threshold. The in-game UI scale slider shows the user value, not the
  DPI-computed effective scale. With `high_dpi=false` the process stays
  vanilla and `auto_scale` is inactive; monitor-move detection needs the
  captured game window, so it is also inactive without `high_dpi`.
- **Modes.** Fullscreen, borderless and windowed all use the same
  `GraphicsSettings`; window creation flags are untouched. UI placement
  multiplies logical coordinates by `Graphics+0x1e8` and the mouse reader
  returns client pixels, so the scale stays in pixel space and mouse or
  placement offsets are unchanged. With `high_dpi=true` and `auto_scale=true`
  the launcher window and its stack-local `Graphics` are scaled by the same
  display DPI (see Launcher window scaling above) and sized/centered within the
  work area; with `high_dpi=false` or `auto_scale=false` the launcher keeps the
  vanilla 1000x600 scale. With `high_dpi=false` `auto_refresh_rate` is inactive
  as well (the Graphics constructor hook is the only place both automatic
  settings apply).

## Automatic refresh rate

CK2 3.3.3 reads `refreshRate` from `settings.txt` into
`GraphicsSettings+0x54`. Where the engine consumes it:

- **Fullscreen device creation.** `Graphics::Init` (CK2AL id 22293) puts
  `settings+0x54` into the create arguments (`+0x10`) only when the fullscreen
  byte is set; the device builder (CK2AL id 25024) copies it to
  `D3DPRESENT_PARAMETERS.FullScreen_RefreshRateInHz` (`renderer+0x68`). A zero
  rate makes the builder enumerate the adapter modes for the configured
  resolution and pick the highest refresh. After device creation the effective
  rate is written back to `settings+0x54`.
- **Windowed and borderless.** The create arguments leave the refresh at 0 and
  the present parameters carry `Refresh=0`; D3D9 ignores `Refresh` for a
  windowed swap chain. Vsync (`settings+0x41`) only selects
  `D3DPRESENT_INTERVAL_ONE` (sync to the monitor the window is on through the
  desktop compositor) or `IMMEDIATE`. The engine's device reset reuses the same
  present parameters and no frame limiter reads the refresh rate. `Graphics::Init`
  also writes the effective windowed refresh (0) into `settings+0x54`.
- **Options and settings.txt.** After device creation the engine builds the
  adapter mode/refresh table (CK2AL id 23737, logged as `Usable res: W H R`) and
  the Options video page selects the refresh list entry by comparing
  `settings+0x54`; Apply writes the selected entry back to `settings+0x54` and
  saves `settings.txt` (serialiser CK2AL id 23735, property `refreshRate` token
  `0x60`).

With `auto_refresh_rate=true` (default, requires `high_dpi=true`):

- **Reading the monitor rate.** The current display refresh rate of the monitor
  the game window is on is read from `QueryDisplayConfig`
  (`QDC_ONLY_ACTIVE_PATHS`): the active path whose source GDI device name
  matches the window monitor's `MONITORINFOEXA.szDevice`; the path target
  `refreshRate` rational is preferred, then the target mode's `vSyncFreq`
  rational, then `EnumDisplaySettingsExW` `ENUM_CURRENT_SETTINGS`
  `dmDisplayFrequency` (an empty device name reads the primary display). A
  rational is rounded to the nearest whole Hz (`164991/1000` -> 165,
  `59973/1000` -> 60) and must be `1..1000` Hz. Every call is SEH-guarded and
  the entry points are resolved dynamically from `user32.dll`; an unavailable
  API, missing display path or out-of-range value is a refusal that leaves the
  setting untouched and logs one warning naming the reason.
- **Boot.** In the `Graphics` constructor detour, before the trampoline runs,
  the rate is written to `settings+0x54` so fullscreen device creation requests
  the monitor's rate. For fullscreen the configured resolution must be listed
  by the monitor at that rate (`EnumDisplaySettingsExW` mode enumeration);
  otherwise the apply is refused and the user value is kept rather than risking
  the engine's desktop-resolution fallback. After the constructor returns,
  `Graphics::Init` has rewritten `settings+0x54`; in windowed and borderless
  the plugin re-applies the monitor rate (the engine's own value was 0), while
  in fullscreen a non-zero rate the engine resolved is kept and a mismatch is
  logged. After a boot refusal the plugin records the value the engine itself
  resolved into `settings+0x54` together with the monitor device, so the
  refused monitor rate is never written back and a later `settings.txt` save
  persists the engine-resolved rate (not the refused one). The launcher's
  stack-local settings are skipped.
- **Monitor moves and display-mode changes.** With `resizable_window=true` the
  existing pump sampler's monitor-change trigger re-reads the window monitor's
  rate at every committed resize/monitor move, before the fullscreen/borderless
  skip, and the pump also re-reads it at most once per second so a display-mode
  change on the same monitor is picked up. In windowed and borderless the
  setting is written only when the rate or the monitor changed; moving to a
  monitor with a different refresh rate updates it, and moving back restores
  the first monitor's rate. An unchanged rate is a silent no-op. In fullscreen
  the runtime path applies the same configured-resolution mode-list check as
  boot and never overwrites a valid fullscreen value that differs from the
  monitor reading: `settings+0x54` in fullscreen is the device mode
  `Graphics::Init` resolved (including a monitor rate the boot check refused
  and the engine resolved itself), so it is kept until the next windowed update
  or start. Because the boot path records the effective setting and monitor
  device, the first pump tick after boot is a no-op in every case.
- **User value.** Unlike `gui_scale`, the loaded `settings.txt` value is not
  restored after the constructor: the engine itself overwrites
  `settings+0x54` during `Graphics::Init` (0 in windowed mode, the resolved
  rate in fullscreen), so there is no persistent user value to keep. With
  `auto_refresh_rate=true` the setting holds the monitor's rate in windowed
  and borderless (the fullscreen value is the engine-resolved device mode
  above), which is what the Options refresh list shows and what a later
  `settings.txt` save writes; a manual refresh selection in Options is
  re-applied to the monitor's rate on the next sample. With
  `auto_refresh_rate=false` the plugin never touches `settings+0x54` and the
  game's own handling stays vanilla.
- **Modes and limits.** In windowed and borderless the setting drives the
  Options refresh selection and saved value only; D3D9 ignores `Refresh` for a
  windowed swap chain and the windowed present follows the engine's `vsync`
  setting (`PresentationInterval` `ONE` or `IMMEDIATE`) through the OS
  windowed present path, which can fall below the monitor rate (see the
  measured limit below), so there is no live present-rate change to make. The
  observable device-creation effect is fullscreen boot (`RefreshRate=<rate>`
  in the engine device log and `D3DPRESENT_PARAMETERS.FullScreen_RefreshRateInHz`).
  `high_dpi=false` leaves the feature inactive (no constructor hook).
  Monitor-move tracking needs `resizable_window=true` (the pump sampler); the
  1 s display-mode poll runs there too. A running fullscreen device is not
  recreated when the monitor mode changes; its engine-resolved `settings+0x54`
  value is kept at runtime, and a windowed session or the next start
  re-evaluates the monitor rate.
- **Frame rate in windowed mode (measured limit).** The engine has no frame
  limiter: the main loop sleeps only for a not-ready device and the render
  frame presents through `IDirect3DDevice9::Present` (wrapper `0x140C4D7A0`)
  with the present parameters built once (`PresentationInterval` `ONE` when
  `vsync` is on in `settings.txt`, `IMMEDIATE` when off); `settings+0x54`
  (`refreshRate`) does not pace frames. Measured on the 3840x2160 165 Hz
  primary display, windowed `borderless=no`, `vsync=yes`, loaded save:
  - **165 fps observations** (`Present` avg 4-5 ms per 6 ms frame, frame
    interval 6 ms): the main menu at 1024x768 and 3840x2051; a freshly loaded
    (paused) save at 3840x2051; the save un-paused at 1024x768, 1024x720,
    2560x1440, 3200x1800, 3840x1600 and 3840x2000 while focused with the
    window fresh from a resize (or relaunch); and the save un-paused at
    3840x2051 while the game window was not the foreground window.
  - **~60 fps observation** (`Present` avg 13-14 ms, frame interval 16-17 ms,
    58-61 fps): the save un-paused, the game window the foreground window and
    the render surface `3840x2051` (and `3840x2040` / `3840x2050`). While the
    game ran at 60 the display mode stayed 3840x2160@165 (`QueryDisplayConfig`
    and `EnumDisplaySettingsExW`; `Win32_VideoController` 164), GPU use was
    ~40% at low clocks and CPU use ~0.15 core. `3840x2040` at foreground ran
    164-165 fps for about 3 s before dropping to 60, so 3840x2000..2040 is only
    an approximate size bracket, not a hard edge.
  - **Latched behaviour.** Once the 60 Hz cadence has engaged it can stay
    latched across resizes: a foreground 3840x2051 window at 60 fps stayed at
    59-60 fps after resizing to `3840x2000` and to `2560x1440` (`Present`
    13-15 ms, interval 16-17 ms), and returned to 165 fps when the window lost
    foreground (at 3840x2051, before a later resize). Losing foreground at
    3840x2050 also returned 165 fps in the same second. A freshly sized
    3840x2000 window ran 165 fps focused, so the size workaround holds for a
    fresh window or a relaunch, not as an in-place recovery.
  - **Event state.** With registered mod events firing in the loaded save
    (CK2NET event queue active), 3840x2051 logged 144-159 fps for about 8 s with 30-52 ms
    hitches and then 27-31 fps for 38 s with `Present` avg 30 ms and frame
    interval 31-36 ms (foreground, then background). The engine event-window
    pause state during that window was not captured in the saved log (a status
    read afterwards showed `pausedByEvent=true`), so this slow state is
    recorded as observed without an isolated cause; `auto_refresh_rate` does
    not affect it.
  - **Vsync-off measurement.** With the D3D9 device created at
    `PresentationInterval=IMMEDIATE` (diagnostic-only device creation, vsync
    byte restored afterwards; no shipped code), the same 3840x2051 un-paused
    foreground scene rendered 446-661 fps (`Present` 0-2 ms, interval 1-2 ms,
    MSAA 4x). The engine, CPU and GPU are therefore not the bottleneck and the
    60 Hz cadence is in the OS windowed D3D9 present path for a large
    foreground window; the measurement did not separate DWM composition from
    the driver (DWM composition timing could not be read on the test host).
    The plugin leaves `vsync` and the present interval alone and cannot remove
    that cadence from code.
  - **Workarounds and limits.** `vsync=no` in Options lets the same scene run
    uncapped (tearing possible). A windowed client below the bracket (for
    example `3840x2000`, freshly sized or after a restart) can run 165 fps
    focused, but resizing an already-latched 60 fps window smaller does not
    reliably restore 165 fps; losing foreground or restarting does (observed
    at 3840x2050 and 3840x2051). Fullscreen device creation uses the
    `RefreshRate=<rate>` mode set by this feature with the same `vsync`
    present interval (frame rate not measured); 60 Hz displays and smaller
    windows are unaffected. `auto_refresh_rate` semantics are unchanged: the
    setting and fullscreen device creation follow the monitor rate, while
    windowed frame pacing is the engine's vsync and the OS present path.
- **Test override.** `CK2SE_ENGINEFIXES_REFRESH_HZ` overrides the detected
  rate for the game-free harness: a positive `1..1000` is the detected rate,
  another positive number in the override buffer is refused by the range
  check, a negative one simulates an unavailable query, and unset, non-numeric
  or over-long text runs the real query.
- **Logging.** Load includes `auto_refresh_rate=on|off`. A successful arm logs
  `refresh: armed - the game refreshRate follows the window monitor's current
  refresh rate on boot and on monitor or display-mode changes
  (auto_refresh_rate=on, QueryDisplayConfig=yes|no, EnumDisplaySettings=yes|no)`;
  with the key off it logs `refresh: auto_refresh_rate is off - the game
  refreshRate is left untouched`; with `high_dpi=false` it logs `refresh:
  high_dpi is off - no Graphics constructor hook, auto_refresh_rate=on is
  inactive without high_dpi` (or the off line). Each apply logs `refresh:
  monitor <device> detected <Hz> Hz (<num>/<den>, <source>) - settings
  refreshRate <old> -> <new> (<mode>, boot|monitor move|display mode change)`
  (source `QueryDisplayConfig(path)`, `QueryDisplayConfig(mode)`,
  `EnumDisplaySettings` or `override`; mode `windowed`, `borderless` or
  `fullscreen`). Refusals log one warning: `refresh: could not read the refresh
  rate of monitor <device> (<reason>) - settings refreshRate stays <value>`,
  `refresh: monitor <device> has no <W>x<H>@<Hz> Hz display mode - settings
  refreshRate stays <value> for fullscreen device creation` (from boot or a
  settled fullscreen check), `refresh: settings refreshRate is not writable -
  staying at <value>`, or `refresh: Graphics init resolved settings
  refreshRate <Hz> Hz instead of the monitor's <Hz> Hz - keeping <Hz>`. A
  missing constructor hook logs the refusal naming both `high-DPI gui_scale and
  auto_refresh_rate`.

## Resizable windowed window

Plain windowed mode already creates the game window with `SDL_WINDOW_RESIZABLE`,
so the OS border drag and title-bar maximize/restore work at the window-manager
level. The engine does not react to the resulting client size: it keeps the
startup backbuffer, layout and mouse space (the D3D9 present parameters are
never rewritten and the pump's `RESIZED` handler is a no-op guard on the game
views). A D3D9 windowed `Present` with a fixed backbuffer just stretches it.

With `resizable_window=true` the plugin implements true render resize: on a
settled client size change it updates the engine size/transform/viewport state,
resets the D3D9 device with the new backbuffer size and lets the frame draw at
the new size, so the picture stays at native pixels.

- **Resize, DPI and monitor sampling.** With `resizable_window` on, the plugin
  detours the per-frame event pump (CK2AL id 24172) and samples the SDL window
  client size through `SDL_GetWindowSize` (resolved from `SDL2.dll` at the first
  sample; `SDL_Window*` from CK2AL data id 202273), the window DPI through
  `GetDpiForWindow` on the captured game HWND (fallback: the window monitor's
  `GetDpiForMonitor`, the primary monitor, then 96) and the window monitor
  identity through `MonitorFromWindow` plus `GetMonitorInfoA`
  (`MONITORINFOEXA.szDevice`). Zero or negative sizes (minimized) are ignored
  and a sample never touches engine state. The new client size is clamped up to
  the `1024x720` floor (the engine's settings clamp) and must stay unchanged,
  together with the tracked DPI and monitor name, for two pump samples before
  it becomes a target, so a drag that changes size every frame resets the count
  and only one reset runs per settled size; a move to a different monitor
  restarts the count the same way even when size and DPI are unchanged (an
  empty monitor name, unknown, never counts as a change). A target equal to the
  applied or last-failed size/DPI/monitor is not retried. The apply-time check
  re-reads the live window, client size, DPI and monitor so a launcher-window
  sample or a move between the pump sample and the apply is never applied stale;
  it revalidates and waits for fresh samples.
  When the active view is the main-menu frontend and the frontend rebuild is
  enabled and available, a settled resize also waits until that frontend view
  has been active for 5 s (and at least 30 pump frames), so a resize during the
  menu's first opening frames is held without committing layout; one `window:
  resize to WxH waits for the main menu to finish opening` line is logged while
  it waits (`CK2SE_ENGINEFIXES_MENU_SETTLE_MS` overrides the wait for game-free
  tests, `0` disables it).
- **DPI scale recompute.** With `high_dpi=true` and `auto_scale=true`, every
  committed resize settlement (a size change, a DPI change or a monitor move)
  re-derives the effective `gui_scale` from the user value, the sampled monitor
  DPI, `dpi_scale_percent` (the manual multiplier still composes with each
  monitor's OS factor), `gui_scale_min/max` and the 1024x720 logical floor
  (same formula as startup). It writes `Graphics+0x1e8` (and the font flag
  `Graphics+0x26c` when the threshold result changes), logs the `dpi: gui_scale
  ...` line, then uses the new scale for the logical size, transform block and
  frontend/ingame rebuild. Pre-commit failures restore the old scale and flag.
  With `auto_scale=false` no recompute runs and the layout uses the Graphics'
  current scale; with `high_dpi=false` the sampled DPI is not used either.
- **Frame seam.** The plugin detours the shared frame-ready entry (CK2AL id
  22327), which every game render path calls before drawing and before its own
  device check, including the in-game frame render (CK2AL id 12080) and the
  main-menu render path. The launcher does not call it. Before the trampoline
  runs, when a settled target differs from the current `Graphics` render
  size/DPI, the plugin checks `IDirect3DDevice9::TestCooperativeLevel`; if the
  device is not ready the resize is skipped and the plugin logs one
  `window: resize to WxH waits for the device (TestCooperativeLevel hr=...)`
  line until the device is ready, so the engine's own device-lost handling in
  the trampoline recovers first.
- **Apply sequence.** Fullscreen and borderless are skipped (they are only
  handled when the settings bytes `+0x58/+0x59` are both clear and the present
  parameters' `Windowed` flag is set). For plain windowed the plugin derives
  render/logical sizes and the two transform offsets exactly as
  `Graphics::Init` does: `logical = (int)(render / scale)`,
  `offsetX = (renderW - logicalW) * 0.5`,
  `offsetY = (logicalH - renderH) * 0.5`. It publishes the new
  `Graphics+0x1d8/+0x1dc` render size, `+0x1e0/+0x1e4` logical size, the scale
  `+0x1e8`/font flag `+0x26c` when changed, the 32 transform floats at
  `+0x1ec..+0x268` (using the effective scale), the `+0x270` projection matrix
  rebuilt with CK2AL id 7558, the viewport object fields at `Graphics+0x608`
  and renderer viewport rect at `+0x70..+0x84`, and the D3D9 present size at
  renderer `+0x30/+0x34`. It then runs the engine's reset sequence: release
  the managed resource lists (`Graphics+0x108`/`+0x660` through CK2AL id
  5576), the managed vector (`+0x620` through id 22350) and cached
  backbuffer/depth-stencil (id 22319); call the reset wrapper (id 25029,
  `IDirect3DDevice9::Reset` with the updated present parameters); re-query
  backbuffer/depth-stencil (id 22320); re-create managed resources (ids
  22351/22352); apply viewport/render state (id 22310); set `Graphics+0x638`
  to `0x101`; rebuild the active UI when applicable (below); and reflow the
  remaining registered render views (`Graphics+0x188` list, 0x418-byte views)
  from the old to the new render size (viewport rect plus base camera aspect
  `+0x1a0`), skipping the view created by the rebuild. One `window: resized to
  WxH (logical LWxLH, scale S, dpi D, client CWxCH)` line is logged per applied
  change, followed by one `window: ui rebuild <status> render WxH logical LWxLH
  scale S dpi D client CWxCH` line.
- **Frontend rebuild (`window_rebuild`).** After the device reset commit, when
  the last pump sample's active view is the main-menu frontend (pinned vtable
  `base+0x1064B80`; slots `+0x20`/`+0x28` verified against CK2AL ids 13092 /
  13094 before any call), the plugin checks the frontend preconditions (store
  `[0x62]`, app `[0x6d]` and Graphics `[0xb7]` non-null, pending launch
  `+0x1425 == 0`, pending view swap `app+0xe0 == 0`, derived ToolTip `[0xb5]`
  and root window `[0x271]` non-null). **Steam promo browser suppression:** the vanilla main-menu
  controller opens the Steam HTML promo browser in a top-level `rtt_view`
  window (controller vector entry 0, `+0x18`) through the store window opener
  (CK2AL id 22693, `FUN_140C662A0`) and its `extend_browser_window` button
  handler (CK2AL id 13329, `FUN_14072E4B0`) dereferences that field without a
  null check. With `window_rebuild=true` the plugin hooks both: the opener
  detour returns null for the `rtt_view` definition and calls the trampoline
  for every other window, so the promo window, the browser element and its
  Steam HTML surface/callbacks are never created (no promo video or promo
  links; logged once as `window: main-menu Steam promo browser (rtt_view)
  suppressed`); the handler detour skips the click while the controller's
  `rtt_view` field is null and calls its trampoline when a browser exists.
  Install logs `hooked: store window opener (id 22693) ...`, `hooked:
  extend_browser_window handler (id 13329) ...` and `window: main-menu Steam
  promo browser (rtt_view) suppression armed - the promo browser is never
  created and resizes rebuild the menu`. A missing id, refused hook or missing
  trampoline logs one error, uninstalls any partial hook and leaves the
  vanilla promo browser in place. **Browser guard fallback:** rebuilding the
  frontend while a Steam HTML promo browser is open was observed to leave its
  Steam HTML paint callback firing against an unbound destination (access
  violation at `CK2game.exe+0xd53c49` inside `SteamAPI_RunCallbacks`), so if a
  `rtt_view` window exists anyway (suppression refused or the browser opened by
  another path) the rebuild is deferred: the plugin logs one `window: main-menu
  UI rebuild deferred - Steam browser window is open; Graphics resized only`
  line and one `window: ui rebuild browser-deferred render ...` line and keeps
  the committed Graphics resize; the current menu layout stays at its old
  logical size until the next reload/restart. With the promo browser
  suppressed the rebuild runs: it refreshes the engine layout caches (the per-view window
  context logical size at `frontend+0x5c0+0xd8`, every fullscreen window
  definition `def+0xd8` in the old window tree using the `fullscreen` byte
  `def+0x370`, every fullscreen window definition in the store's named GUI
  definition tree (`store+0x58`, the same bounded ternary-search-tree walk as the
  in-game rebuild: pinned window-definition vtable `base+0x10E0750`, `fullscreen`
  byte `def+0x370`, child windows inherit the parent definition's cached size
  through `FUN_140C7FFF0`, so the in-game HUD definitions that were never
  instantiated at the menu and the dialogs opened later inherit the new logical
  size too; an unreadable store definition map logs `window: ui rebuild refused -
  window definition map is unreadable`, disables rebuilding for the session and
  leaves the current UI in place (no teardown or rebuild)), and the bitmap-font
  layout caches: every `bitmapfont` object
  registered in the `Graphics+0x620` resource-node vector caches the logical
  screen size at `object+0x48`, copied from `Graphics+0x1e0` when the font is
  loaded and used by the text draw `FUN_140CCDE10` for its 2D ortho scale and
  for screen-anchored centering; the plugin walks the vector, recognises the
  font by the pinned node (`base+0x1059880`) and object (`base+0x10597A8` or
  `base+0x10E6288`) vtables, writes the new logical size and logs `window:
  font layout caches refreshed (N) logical LWxLH`, skipping other resource
  nodes, and refuses the rebuild if the vector or cache is unreadable); hides
  + kills the open `rightClickMenu` (`frontend[0x7d]`) and
  zeroes the pointer; calls the frontend leave slot `+0x28` (CK2AL id 13094);
  zeroes the 8 controller-vector qwords at
  `frontend+0x1408`; calls the enter/build slot `+0x20` (CK2AL id 13092); frees
  the tooltip overlay singleton (CK2AL id 22858); zeroes the frontend tick time
  fields `+0x1428/+0x1430` (the build replaces the timer singleton and a stale
  timestamp stalls the menu entrance animation); and verifies the rebuilt view
  `[0xf4]` and root `[0x271]` are non-null. **Stale menu_settings cleanup:**
  every frontend build constructs the `menu_settings` controller twice (two
  `FUN_140725A30` 0xcd8 allocations in `FUN_14070EBB0`) and stores each as
  controller-vector entry 3 (`frontend+0x1408` array +0x18, the controller's
  `+0xcc8` subobject), so the second overwrites the first without destroying
  it; each controller opens a hidden `menu_settings` window in its
  constructor and keeps it at controller `+0x990`, while the teardown only
  destroys the controller still in the vector. Right after the tooltip
  overlay free (before the tick reset and the rebuilt-view/root verification)
  the plugin reads the live controller from entry 3, its window at `+0x990`
  and the shared window definition at `window+0xc8` (pinned window definition
  vtable `base+0x10E0750`, windowType element vtable `base+0x10E7D80`), then
  walks the store's registered-element vector (`store+0x90/+0x98`, bounded
  to 32768 entries, every pointer VirtualQuery-validated) and hides + kills
  every other registered window element with the same definition that is not
  the live window and not already dying (element flags `+0x5c >= 0x80`),
  skipping non-window elements and windows with other definitions; it logs
  `window: ui rebuild closed N stale menu_settings window(s)`. An unreadable
  live controller/window, definition or registry, or a failed kill logs
  `window: ui rebuild failed at cleanup - stale menu_settings window state is
  unreadable or could not be closed` (status `failed-cleanup`) and disables
  rebuilding for the session without running the tick reset or view/root
  verification. Any refused vtable/precondition
  mismatch, unreadable main-menu browser state or fault (`window: ui rebuild
  failed at teardown|build`) logs and disables rebuilding for the session;
  there is no retry loop. Pending launch/view swap defers (`window: ui rebuild
  deferred ...`) without disabling.
  With `window_rebuild=false` the plugin logs `window: frontend rebuild is off
  - resize keeps the current UI` and emits status `off`.
- **In-game HUD rebuild (`window_rebuild`).** When the last pump sample's active
  view is the in-game idler (pinned vtable `base+0x105AA20`), the committed
  resize rebuilds the HUD while the world/session stays alive. The idler enter
  (`+0x20`, CK2AL id 12088) and leave (`+0x28`, CK2AL id 12092) slots are
  verified against the pinned RVAs (`base+0x661910` / `base+0x667DD0`) and the
  HUD builder subobject vtable (`base+0x105B468`, slot 0 = `base+0x68A440`)
  before any call. Preconditions (fail closed): store, app, map view and HUD
  root non-null; single-player byte `idler+0x328 == 0`; event wait count
  `idler+0x16c8 == 0`; succession dialog hidden (view at `idler+0x6728` with
  vtable `base+0x108D470`, gui window visible bit at `view+0x138` element
  `+0x5d`); the HUD root's window definition (`root+0xc8`) has the pinned
  window-definition class vtable (`base+0x10E0750`). The single-player,
  event-wait and visible-succession checks defer the rebuild (one `window:
  in-game HUD rebuild deferred - multiplayer session` or `... - event window
  or dialog is open` line, one `window: in-game HUD rebuild deferred; Graphics
  resized only` line the first time per run, and status `in-game-deferred` in
  the `window: ui rebuild` line); the resize still applies and a later resize
  retries once the gate clears. The other precondition mismatches are
  refusals and disable the rebuild for the session.
  Every engine window caches the size it was opened at: the window's draw
  object (`window+0x870`) stores the render size at `+0x148/+0x14a`, the
  window stores the logical/reference size at `window+0x8b8/+0x8bc` (copied at
  open from `Graphics+0x1e0`), and base text display objects snapshot the
  logical size at construction (`object+0x148`, `FUN_140D204F0`). A window
  that survives leave/enter therefore keeps its pre-resize layout, so the
  rebuild kills and reopens the persisted families below (or refreshes their
  caches).
  Before the teardown it refreshes every fullscreen window definition's cached
  logical size (`def+0xd8/+0xdc`): the instantiated window tree and the store's
  named GUI definition tree (`store+0x58`, a ternary search tree of named
  definitions walked with a bounded iterative traversal; window definitions are
  recognised by their vtable). The embedded per-view window context logical
  size (`idler+0x57e8+0xd8/+0xdc`) is refreshed too. This keeps the rebuilt
  windows and dialogs opened after the rebuild laid out against the new
  logical screen size.
  It then hides + kills the old top-level windows that would otherwise be
  duplicated or keep a stale layout: the outliner controller's `outliner` and
  `outliner_configuration` windows (`idler+0x6748` controller, window pointers
  at `+0x0/+0x28`) and the `multi_unitpanel` (`idler+0x5400`), `dragged_window`
  (`idler+0x59f8`) and diplomacy message icons (`idler+0x6738`) windows.
  It also kills the war icon box window: the idler enter creates the war icon
  box controller at `idler+0xa79` (byte `0x53c8`, vtable `base+0x10D84A0`),
  whose constructor opens the top-level `waricon_box` window
  (`controller+0x88`) through the store window opener and whose per-tick
  refresh (`FUN_140bf4bf0`) embeds one `waricon` window per war (the green
  warscore percentage beside the minimap) in that box and keeps per-war
  entries (vector at `controller+0x98/+0xa0`, stride `0x50`, bounded to 64)
  whose `+0x10` holds the open war overview controller (`FUN_140beea80`,
  vtable `base+0x10D84B0`, top-level `waroverview` window at `+0x48`). Leave
  neither destroys the controller nor kills its windows and enter overwrites
  the controller pointer, so without this cleanup every in-game rebuild left
  the old war score label drawn at the previous logical layout (duplicated
  green percentages in the middle of the map, one per rebuild) and an open
  war overview window stale. The rebuild reads `idler+0x53c8` before leave,
  verifies the controller vtable, walks the entry vector bounded and validated
  to hide + kill every open war overview window, then hides + kills
  `controller+0x88` (the same window the engine's controller destructor
  kills, which owns the embedded waricon entries) and clears
  `idler+0x53c8`; an unreadable field/entry vector, a box or war overview
  controller vtable mismatch or a failed kill refuses/fails the rebuild
  before leave.
  It also kills the alert icon windows: the alert icon controller
  (`idler+0x6708`) is constructed with the idler and survives leave/enter, so
  the rebuild validates the controller layout (`+0x04` active count `0..0x45`,
  positive step `+0x08`) and each window's element class, hides + kills the
  open `alerticon_window` entries (0x45 entries stride 0x508, window at entry
  `+0x28`), clears the entry pointers and resets the active count so the next
  tick reopens the active alerts at the new render/logical size.
  It kills the open map icon windows too: the map icon context (`app+0x208`,
  vtable `base+0x105A0C0`, element vector `+0x258/+0x260`, bounded to 16384
  elements) keeps one window per icon category in nine cells of each map
  element: the six `unit_mapicon` cells at `+0x438`, `+0x440`, `+0x450`,
  `+0x458`, `+0x460` and `+0x498`, `combat_mapicon` at `+0x448`,
  `combat_incoming_icon` at `+0x4a8` and `trade_center_icon` at `+0x4b0`.
  Each open window is validated, hidden + killed and its cell cleared so the
  next render reopens it with draw objects built at the new size.
  The combat controller (`idler+0x53f8`, vtable `base+0x1022068`) and its two
  flank sub-controllers (`+0x278/+0x280`, vtable `base+0x10D69C8`) open
  top-level `flank_designer_window`s at flank controller `+0x38`; the rebuild
  validates the controller classes, hides + kills every open flank designer
  window and clears the window and sub-controller handles so the next open
  builds fresh windows.
  The persistent constructor-owned windows are killed and reopened through
  the store openers with the same context and child bindings the idler
  constructor uses, keeping the owner handle valid (per-frame code
  dereferences it without a null check): `rightClickMenu` (`idler+0x67b0`,
  reopened through the named opener slot `+0x50`, hidden), `browser_window`
  (`idler+0x53b8`, reopened through the context opener slot `+0x58` with the
  idler window context at `idler+0x57e8`, its `back`/`forward`/`reload`/
  `close` buttons rebound to the idler delegates
  `+0x1448/+0x14e8/+0x1588/+0x1628`), the `goto_box` controller
  (`idler+0x6758`, vtable `base+0x106B488`, window at controller `+0x140`;
  reopened through the context opener, its `goto`/`cancel`/`goto_edit` buttons
  rebound to controller delegates `+0x10/+0x68/+0xc0`, its `provinces` child
  enabled (`+0x1e9`) and its subobject (`+0x168`, slot `+0x70`) refreshed,
  hidden) and the ledger controller (`idler+0x6978`, vtable `base+0x106FE78`,
  window at controller `+0x40`; reopened through the context opener, its
  `prev`/`next`/`close` buttons rebound to controller delegates
  `+0x120/+0x178/+0x1d0`, hidden, ready byte `+0x51` set). The replacement is
  opened, validated, rebound and hidden where the constructor keeps it hidden
  before the old window is hidden + killed; a failed rebind, hide or state
  write kills the replacement and fails closed.
  The old enter-created unit-panel (`idler+0x53f0`, vtable `base+0x10D6C28`,
  window `+0x38`, three entry lists at heads `+0x48/+0x78/+0x60` with counts
  `+0x58/+0x88/+0x70`, list nodes holding the entry at `+0x00` and next at
  `+0x10`; each subunit entry, vtable `base+0x10D69D8`, owns a
  `subunit_entry` window at `+0x38`) and reorg (`idler+0x53e8`, vtable
  `base+0x10D6C98`, window `+0x30`)
  controller windows are hidden + killed and their handles cleared, because
  enter replaces both controller pointers without destroying the old
  controllers or their windows.
  The in-game Options (`menu_settings`) controller at `idler+0x6710` (vtable
  `base+0x1066168`) owns its window at controller `+0x990`: the rebuild hides
  the live window before leave (leave destroys the controller and kills the
  window) and kills stale same-definition `menu_settings` windows in the store
  registry (the same bounded, validated sweep as the frontend cleanup), logging
  `window: in-game HUD rebuild closed N stale menu_settings window(s)` when it
  closes any.
  After the explicit teardown cleanups the rebuild snapshots the alive
  registered old-generation windows; after enter it retires the old copies
  whose shared definition was reopened fresh during the rebuild by hiding +
  killing them and leaving unrelated, dying and non-window registry entries
  alone. It handles both the base window class (element vtable
  `base+0x10E7D80`, definition `base+0x10E0750`) and the special full-screen
  view subclass (`base+0x10599D0` / `base+0x1059DC0`), and walks the subwindow
  vector (`+0x780/+0x788`, 0x28-byte entries with the child at `+0x20`,
  bounded) so descendants owned by a killed parent are not killed twice. This
  keeps the store registry count flat across resizes (the old enter-owned
  controller windows would otherwise accumulate); it logs `window: in-game
  HUD rebuild closed N stale old-generation window(s)` when it retires any. An
  unreadable registry, definition or subwindow vector or a failed kill fails
  cleanup with `window: in-game HUD rebuild failed at cleanup - old-generation
  window state is unreadable or could not be closed` (status `failed-cleanup`)
  and disables the rebuild.
  Leave frees the constructor-owned menu banner handle (`idler+0x6620`) and
  far object (`idler+0x2600`) that enter reads again, so the rebuild hides
  those two pointers from leave and restores them right after. After leave it
  empties the controller vector (`idler+0x3340 = idler+0x3338`, entries were
  freed by leave) and zeroes the dead root pointer (`idler+0x5388`) and the
  freed controller slots `+0x430`, `+0x438`, `+0x6608`, `+0x6680`; calls
  enter; verifies the rebuilt map view (`idler+0x57d0`) and HUD root
  (`idler+0x5388`) are non-null; resets the date text cache
  (`idler+0x57c8 = 0`) so the top bar shows the current date; and, on the
  second pump tick after enter, resets the top-bar layout state
  (`idler+0x6a48/+0x6a49 = 0`, extension vector end = begin at
  `idler+0x6a50/+0x6a58`) so the per-tick resource-row layout
  (`FUN_14066b170`) re-applies once to the rebuilt elements once they have
  been laid out. Without that reset the new top bar keeps its raw definition
  positions and the resource icons/texts are shifted or overlap. The camera of the recreated map view
  returns to its default position.
  Pointer fields and writes in this path are validated with `VirtualQuery`
  before access (`Safe*` helpers, `WriteBytes` and the vtable calls), so an
  invalid pointer is a clean refusal: an invalid pointer, unreadable state
  (gate state, font layout cache, definition map, store registry, outliner,
  war/alert/map icon or flank/combat controller state, persistent window,
  unit-panel/reorg controller, menu settings, idler fields), a class/vtable
  mismatch or a failed reopen logs one `window: in-game HUD rebuild refused -
  <family> ...` line and disables the rebuild for the session; a failed
  hide/kill of a teardown target logs `window: in-game HUD rebuild failed at
  teardown - <family> ...` (status `failed-teardown`); a failed old-generation
  cleanup logs `window: in-game HUD rebuild failed at cleanup - ...` (status
  `failed-cleanup`). All three fail closed and disable the rebuild for the
  session without retry; the resize itself still applies. A
  fault raised inside an engine call is contained by the core hook guard's
  first-chance VEH, which
  logs `detour at <target> faulted ...; call skipped, chain continued` and
  abandons the whole detour (the plugin's own `__try/__except` does not run
  inside detoured calls in a live process). The plugin sets an in-progress
  marker around each resize attempt and checks it against the pump tick serial
  on the next frame: an attempt that did not complete logs `window: previous
  resize attempt did not complete (a fault aborted its detour inside the core
  hook guard) - resizing and UI rebuild are disabled for this session` and
  stops further resizes and rebuilds (no retry loop).
  The bitmap-font layout caches (the `Graphics+0x620` resource-node vector,
  as in the frontend rebuild) are refreshed alongside the definition map, so
  dialogs opened after the rebuild and the top-bar number/date text are laid
  out against the new logical size.
  Limits: each rebuild leaves the leaked objects below; a reload at the new
  size stays exact.
  Leave does not free the enter-created controller objects or the succession
  view, so each rebuild still leaks those controller objects; the old
  top-level HUD windows (the explicit families above and the retired
  old-generation copies) are hidden + killed and the store registry count
  stays flat across resizes. Avoid repeated resizes in long sessions. Live
  verification ran at 192 DPI (scale 1.5)
  only: the scale 1.0 path, a resize with the unit panel open and the
  succession-dialog gate (covered by the game-free harness only) were not
  exercised live.
- **Minimum window size.** On the first plain-windowed game frame the plugin
  asks SDL for a `1024x720` minimum window size (`SDL_SetWindowMinimumSize`,
  resolved from `SDL2.dll`; skipped if unavailable) so the OS drag stops at the
  floor. If the window is already below the floor, the clamp keeps the render
  at `1024x720`.
- **Failures.** Data ids, reset-sequence function ids and rebuild function ids
  are resolved at load; a missing id, refused hook or missing trampoline logs
  one refusal line and leaves the affected feature inert without failing `Load`
  (a missing rebuild id disables the UI rebuild but keeps the resize). Refusal
  lines name the item, for example `window: CK2AL data id 202273 (sdl_window) is
  missing - resizable window stays inert`, `window: CK2AL id <id> (<role>) is
  missing - resizable window stays inert`, `window: CK2AL id <id> (<role>) is
  missing - ui rebuild disabled`, `window: event pump hook (id 24172) was
  refused - ...` or the `frame-ready hook (id 22327)` equivalent.
  `SDL_GetWindowSize` unavailable logs `window: SDL_GetWindowSize is unavailable
  - resize tracking stays inert`. Every engine read, walk and call is
  SEH-guarded and walks are bounded. If a resize fails before `Reset` takes
  effect (field write, resource release or device reset), the plugin logs one
  `window: resize to WxH failed at <step> (TestCooperativeLevel hr=..., dpi D,
  client CWxCH) - keeping OWxOH` line, restores the old present size and
  `Graphics` fields (including scale/font flag), and marks that target failed
  so it is not retried until the client size/DPI changes. After a
  resource-release or reset failure, if the device is still usable the old
  backbuffer objects and resources are rebuilt; if it is lost the ready flag is
  cleared so the engine's own device-lost path runs without a spin loop. A
  failure after `Reset` succeeded (resource re-create, viewport, device flags
  or view reflow) keeps the committed layout and logs one `window: resize to
  WxH committed but <step> failed (TestCooperativeLevel hr=..., dpi D, client
  CWxCH) - keeping WxH` line. An unusable scale logs `window: resize to WxH
  skipped - Graphics gui_scale <scale> is unusable` and marks the target
  failed.
- **Arming log.** A successful install logs `hooked: event pump (id 24172) at
  <target>, trampoline <trampoline>`, `hooked: frame ready (id 22327) ...`,
  `hooked: gfx sprite draw (id 24907) ...`, `hooked: sprite draw (id 23207) ...`
  and `window: armed - windowed client resizes re-render at the new size
  (minimum 1024x720, settled over 2 pump samples; fullscreen and borderless
  untouched; frontend rebuild on|off|unavailable)`.
- **Mouse.** The plugin installs no mouse hook: the render target matches the
  client pixel grid, so the engine's mouse getter pixel coordinates already
  match element coordinates (which the engine scales by `Graphics+0x1e8`, or
  the recomputed scale after a DPI move). The getter keeps its vanilla
  decoration arithmetic (including the hard-coded 4 px left border), which is
  unchanged from unmodded windowed mode.
- **2D sprite projection.** The 2D sprite classes cache their 4x4 ortho
  matrix at construction; the plugin hooks both sprite draw paths, CK2AL id
  24907 (textSpriteType/gfx sprites, ortho scale at sprite `+0x2b8/+0x2cc`,
  `Graphics*` at `+0x268`) and id 23207 (plain spriteType icons, ortho scale
  at `+0xec/+0x100`, `Graphics*` at `+0x50`), and refreshes the two scales
  from the sprite's live `Graphics` render size before each draw. They stay as
  a safety net for anything not rebuilt; a refused or trampolineless sprite
  hook rolls back the other hooks and leaves the feature inert. The obsolete
  GUI manager-walk/anchor reflow (CK2AL id 22700) was removed.
- **Limits.** The minimum render size is `1024x720`; with `gui_scale > 1` the
  logical size follows `render/scale` (the DPI recompute caps it at the
  1024x720 logical floor). Each applied resize is a device reset plus resource
  rebuild and rapid drags are coalesced until the size settles. Bitmap fonts
  are not resampled; the alternate `fontname_gui_scaled` font is chosen at
  load time, so crossing the font threshold at runtime is not applied to
  already-loaded fonts. With `window_rebuild=true` the main-menu Steam promo
  browser is never created, so the menu is static (no CK3 promo video or promo
  links) on Steam installs; with `window_rebuild=false` the promo browser is
  vanilla. If suppression cannot be installed the vanilla promo browser stays
  and a frontend rebuild while it is open is deferred: the Graphics size/scale
  still applies and the menu layout stays at its old logical size until the
  next reload. The engine build constructs the `menu_settings` controller
  twice and overwrites controller-vector entry 3, so each build still leaks
  the first controller object (0xcd8 bytes, with the bindings it stores);
  the stale `menu_settings`/Options windows it opened are hidden + killed by
  the frontend rebuild cleanup, so they do not accumulate in the store
  registry (the startup build's stale window is closed by the first rebuild).
  The rebuilt frontend and HUD refresh
  the bitmap-font layout caches too, so dialog labels, the top-bar
  number/date text and the bottom-left version label lay out against the new
  logical size at any logical height above the 1024x720 floor. A reload or
  restart at the new size remains exact. One per-element cache is not
  refreshed: base text display objects snapshot the logical size at
  `object+0x148` when they are constructed (`FUN_140D204F0`), so a text element
  created before a rebuild and surviving it in a window that was neither
  rebuilt nor reopened can keep the old logical layout; dialogs and the
  rebuilt HUD/menu elements (and the reopened persistent windows and
  alert/map icon windows) are created after the rebuild and are exact.
- **Modes.** Fullscreen and borderless are never modified: their settings bytes
  or present `Windowed` flag make the plugin skip the target, and the window
  flags stay vanilla. With `resizable_window=false` the plugin logs `window:
  resizable_window is off - no resize hooks installed`, installs no hooks and
  the window behaviour is vanilla. With `window_rebuild=false` the resize still
  renders at the new size but keeps the existing UI (`window: ui rebuild off
  ...`).

## Edge-pan bounds, pointer mapping and focus gate

CK2 3.3.3's map camera scrolls when the cursor is near the map view's display
edge. The camera update (CK2AL id 11749) compares the pointer against four
int32 fields at `camera+0xac4..0xad0` (left, top, right, bottom);
`FUN_140620170` (CK2AL id 11748) fills them once at view construction from
`Graphics+0x1d8/+0x1dc` (left/top = 0, right/bottom = render W/H) and nothing
refreshes them after a resize. EngineFixes' camera update detour therefore
re-syncs the four fields from the camera's own `Graphics*` (`camera+0x0`) on
every call before the trampoline, so the edge hot zone always follows the
current render size: after a resize or UI rebuild, on the in-game map and the
frontend/new-game views, after maximize/restore/monitor moves, and for views
created after the resize. An invalid render size, a missing `Graphics*` or an
unreadable camera leaves the engine bounds untouched; all accesses are
`VirtualQuery`-checked and SEH-guarded.

The same camera update detour syncs the camera controller's base camera
aspect on every call. The engine initialises a controller's base camera
(`camera+0x10`) aspect at `camera+0x190` once at construction from
`Graphics+0x1d8/+0x1dc` and never refreshes it, while each frame the controller
camera is copied into the live view camera, so a resize left the map
projection on the startup aspect. Before the trampoline runs, when the camera
is not in ortho mode (`camera+0x1a0 == 0`) and the stored aspect differs from
the current render W/H aspect, the plugin writes the new aspect and rebuilds
the projection matrix through `camera_projection`, CK2AL id 23891 (called on
the embedded base camera with `ortho=0`). An unchanged render aspect is a
no-op; each applied sync logs `window: camera aspect synced to render WxH
(aspect)` (for example `window: camera aspect synced to render 2560x1080
(2.370370)`). An invalid render size, unreadable camera fields or a missing
`Graphics*` leaves the camera untouched. A fault in the projection call
restores the previous aspect so the camera is never left half-synced, and a
missing id 23891 logs one warning at install (`edge_pan: CK2AL id 23891
(camera_projection) is missing - camera aspect stays synced without a
projection rebuild`) while the aspect still follows the render size without a
projection rebuild. Ortho-mode controllers are never aspect-synced (the shared
ortho early return); the map and frontend controllers are perspective, so this
only affects a controller that switches ortho mode at runtime, which would
stay stale.

The engine's mouse getter (CK2AL id 23031) maps `GetCursorPos` through
`GetWindowRect(GetActiveWindow)` with hard-coded decoration offsets (left
`+4`, top caption+frame). A maximized window's rect starts off screen (its
resize border is outside the visible client), so the left screen edge mapped
to a positive pointer x and never reached the camera's left threshold while
the other three screen edges did. With an armed `resizable_window` the plugin
also detours the getter: while the engine's active-window cursor branch
applies (`window_active_flag` set) it maps the hardware cursor through
`ScreenToClient` on the game window and returns client pixels; any failure
(missing/unreadable flag, no game window, cursor or mapping failure) falls back
to the original getter. The CK2KEYBIND synthetic pointer hook is upstream and
bypasses this detour, so injected client coordinates are unchanged.

The camera update also gates cursor edge pan on the engine's
`window_active_flag` byte (CK2AL data id 202271), but the SDL event
pump sets that byte on SHOWN, MOVED, MAXIMIZED, RESTORED, RESIZED and
FOCUS_GAINED window events and on mouse button down, and clears it only on
FOCUS_LOST or MINIMIZED. A game window that starts in the background and
never receives input focus never gets a FOCUS_LOST event, so the byte stays
set. The camera
update then reads the global hardware cursor (`GetCursorPos` minus
`GetActiveWindow`) while the game is unfocused, and the map pans continuously
whenever the desktop cursor sits at a screen edge or corner. Background and
automated CK2 sessions can show this camera drift; during automated live
tests keep the cursor away from screen edges, or rely on this gate.

With `edge_pan_focus=true` (default) the camera detour decides focus on each
call from live state rather than the event-driven byte: the foreground window
belongs to the game process (`GetForegroundWindow` plus
`GetWindowThreadProcessId` against `GetCurrentProcessId`). SDL 2.0.5's
`SDL_GetKeyboardFocus` was checked and rejected as a signal: in a live
background session it reported the game window as keyboard focused while
another process owned the foreground, the same stale event state that leaves
`window_active_flag` set. The engine applies both the cursor edge pan and the
keyboard arrow pan inside its `window_active_flag` branch, so simply clearing
the byte also killed keyboard pan while unfocused. When the game is unfocused
the detour therefore suppresses only the cursor edge pan: for that call it
widens the camera edge rect (`camera+0xac4..0xad0` to +/-1048576, so no
pointer coordinate satisfies the 2 px edge tests), raises
`window_active_flag` to 1 when the engine byte is clear, calls the trampoline
and restores the saved edge rect and byte afterwards. The keyboard pan keeps
working while unfocused and the mouse getter sees the active flag only for
that call. When the game is focused the trampoline runs untouched and edge pan
and keyboard pan stay vanilla in fullscreen, borderless and windowed modes.
If the camera edge rect cannot be synced or written (no `Graphics*`, invalid
render size, bad camera address) the detour falls back to clearing the stale
flag for the call and restoring it afterwards, so the cursor gate still holds
in that degraded path. The focus gate runs on the camera update detour
regardless of whether the viewer is the in-game map or a menu view.

With `disable_edge_panning=true` the camera update detour disables cursor edge
pan entirely: the edge-rect suppression above runs on every call, focused and
unfocused alike, so the cursor can never pan the map from the screen edge. The
keyboard arrow/WASD pan stays live: the flag is kept set for the call (raised
when the engine byte is clear and restored afterwards) and only the camera edge
rect is widened and restored. `disable_edge_panning` overrides `edge_pan_focus`
(the focus gate is redundant when cursor edge pan is always disabled); the
camera update hook installs when `disable_edge_panning` is on even with
`edge_pan_focus=false` and `resizable_window=false`, and with `resizable_window`
on the mouse getter hook still installs as usual. The gate is fail-closed: if
`window_active_flag` is unreadable it still widens the camera edge rect for the
call (warning once, flag untouched), and without a writable edge rect it falls
back to clearing the flag for the call and restoring it (if the flag is
unreadable too, the call runs unchanged). With
`disable_edge_panning=false` (default) the behavior is exactly the
`edge_pan_focus` gate above.

- **Logging and refusals.** A successful install logs `hooked: camera update
  (id 11749) at <target>, trampoline <trampoline>`, and with an armed
  resizable window `hooked: mouse getter (id 23031) at <target>, trampoline
  <trampoline>`. With `disable_edge_panning=true` it logs `edge_pan: armed -
  disable_edge_panning=on, cursor edge pan is disabled in every window state
  (edge_pan_focus=on|off), keyboard pan stays active`. With
  `disable_edge_panning=false` and `edge_pan_focus=true` it logs `edge_pan:
  armed - cursor edge pan is gated while the game window is not the foreground
  window`; with `disable_edge_panning=false` and `edge_pan_focus=false` and an
  armed resizable window it logs `edge_pan: edge_pan_focus is off - focus
  gating disabled; edge-pan bounds and pointer mapping stay active with
  resizable_window`. Only when `edge_pan_focus` is off, `disable_edge_panning`
  is off and no resizable window is armed does it log `edge_pan: edge_pan_focus
  is off - no edge-pan hook installed` and install nothing. A missing CK2AL
  function id 23891 logs one warning `edge_pan: CK2AL id 23891
  (camera_projection) is missing - camera aspect stays synced without a
  projection rebuild` and keeps the camera hook installing; a missing CK2AL
  data id 202271 logs `edge_pan: CK2AL data id 202271 (window_active_flag) is
  missing - edge-pan support stays inert`; a refused camera hook or missing
  trampoline logs `edge_pan: camera update hook (id 11749) was refused -
  edge-pan support stays inert` or `... has no trampoline - edge-pan support
  stays inert`. A refused mouse getter hook or missing trampoline logs one
  warning (`... mouse getter hook (id 23031) was refused - pointer mapping
  stays vanilla` / `... has no trampoline - pointer mapping stays vanilla`)
  and keeps the camera bounds hook installed. `Load` still succeeds. If the
  flag byte is unreadable or not writable at run time the focus gate is
  skipped for that call and one warning `edge_pan: window_active_flag is
  unreadable - skipping the focus gate` (or `is not writable`) is logged; with
  `disable_edge_panning=true` the unreadable flag still suppresses the edge
  rect for the call (only the flag raise/restore is skipped) and the same
  warning is logged once.
- **Limits.** The focus gate covers only cursor edge pan; with
  `edge_pan_focus=false` the engine focus behavior is vanilla while the bounds
  and client-pointer mapping hooks stay active with `resizable_window`.
  `disable_edge_panning=true` disables only the cursor edge pan, not keyboard
  pan, and the launcher/menu views are covered too because the hook is on the
  shared camera update. The engine's `window_active_flag` is restored after
  every call that raised it, and the camera edge rect is restored to the synced
  render rect after every suppressed call, so other readers see the unmodified
  values. The mouse getter override maps the hardware cursor only; synthetic
  CK2KEYBIND input and the unfocused SDL mouse path are unchanged. Camera
  aspect sync runs on every camera update hook install (`edge_pan_focus`,
  `disable_edge_panning` or `resizable_window`), and ortho-mode controllers
  are never aspect-synced, so a controller that switches ortho mode at runtime
  would keep a stale aspect.

## Build and test

CMake target `ENGINEFIXES` compiles `enginefixes/src` against
`ck2se/include/ck2se_plugin_api.h` and the vendored `nlohmann/json` (C++20, x64,
`/W4`, `/MT`). It writes `build/bin/<Config>/plugins/enginefixes.dll` with the
generated version resource, copies it to
`build/bin/<Config>/tests/abi/enginefixes.dll` for the shared plugin ABI check,
and `ck2se build` stages it to `dist/plugins/enginefixes.dll`.

Build and run the game-free tests:

```
ck2se build --target ENGINEFIXES   # build only the plugin
ck2se test                         # full Tier A gate
ctest --preset release -R enginefixes   # just the two enginefixes suites
```

`enginefixes_core_test` covers the config parser and tolerance rules
(including `auto_scale`, `auto_refresh_rate`, `window_rebuild`,
`edge_pan_focus` and `disable_edge_panning` default/true/false/non-boolean/
independence), the auto_scale decision helper (`high_dpi`/`auto_scale`
combinations) and monitor display factor, the manual `dpi_scale_percent`
multiplier across monitor factors and its 25/400 bounds (192 DPI + 125 = 2.5,
user slider composition), the refresh-rate helpers (rate range,
rational rounding, candidate priority, fullscreen mode-list decision, runtime
fullscreen gate/keep decision, post-init keep/re-apply decision), the
monitor-change helper and the resize coordinator's monitor target
(settle, apply, no-op, failure, apply-time revalidation), the promo window name
matcher (`rtt_view` exact 8-byte match), the bitmap-font layout cache helpers
(logical size packing and the pinned node/object vtable checks), the
windowElement/window-definition vtable matchers, the dying-flag threshold and
the menu_settings controller-entry adjustment, the edge-pan focus gate and
foreground-process predicates, the `disable_edge_panning` gate matrix
(disable on/off x focused/unfocused x flag set/clear x focus gate on/off),
the camera edge bounds rect and client-pointer
mapping decision, DPI scale math (including DPI-change recompute
and the logical floor), launcher scale (including 192 DPI + 125 = 2.5 and the
percent bounds) and work-area fit math, awareness
fallback policy, verified-awareness outcome classification, compat-layer
flag/path matching and the awareness log lines,
bounded config read, resize clamp, resize coordinator with DPI targets,
non-16:9/scale layouts, view reflow, transform block and viewport fields;
`enginefixes_plugin_test` covers the shipped DLL's exports, load refusals,
config log lines (including `disable_edge_panning=off|on`), the real process
DPI awareness transition, launcher window
scaling (window resized and centered in the work area, scaled render size and
scale seen by the trampoline including `dpi_scale_percent`, stack settings
restored, launcher log line, the
forced 1.0 work-area fallback) and its `auto_scale=false` vanilla path, hook
install/refusal/off/rollback paths, `auto_scale` off at boot (hook kept, user
scale untouched) and active (boot scale from the window monitor DPI plus
re-derivation on every settled resize, both multiplied by
`dpi_scale_percent` 125), `auto_refresh_rate` on (windowed boot
apply/restore, fullscreen mode-list check and resolved-rate keep, runtime rate
change on a settled resize, and the fullscreen + `resizable_window=true` cases
where the pump poll keeps a refused-mode engine value and an engine-resolved
keep value), off (vanilla setting untouched), refusals (unavailable,
out-of-range and unsupported-fullscreen readings) and the `high_dpi=false`
inactive log, `window_rebuild` off, the promo browser
suppression hooks and their refusals (the rtt_view definition refused without
the trampoline, other windows forwarded, the extend handler skipped while
rtt_view is null and forwarded when present), the edge-pan gate
install/off/refusal/fallback paths and its detour suppressing the edge rect
and keeping or raising/restoring a clear engine flag between focused and
unfocused states, the `disable_edge_panning=true` load path (hook install with
focus gate and resizable window off, `disable_edge_panning=on` log line), its
detour suppressing the edge rect in every state while keeping/raising the
flag for keyboard pan, the no-edge-rect flag fallback, the fail-closed
unreadable-flag path and the non-boolean fallback, the camera detour syncing
the edge bounds from the live
render size and leaving invalid cameras untouched, the camera aspect sync
(unchanged/same-aspect no-op, 21:9 -> 4:3 and back with the projection rebuild
and log line, ortho mode left untouched, projection-call fault restoring the
old aspect, and the missing id 23891 warning with aspect-only sync), the
mouse getter detour
fallbacks and its refusal/no-trampoline
paths, a fake
SDL2/Graphics/device harness for frontend rebuild success (including the
store definition-map refresh of fullscreen definitions outside the old window
tree), vtable, precondition and unreadable-definition-map refusal, deferral,
Steam-browser deferral, the menu settle wait,
the `window_rebuild` off and rebuild-unavailable resize paths, the
fullscreen/borderless skip, teardown/build fault containment and log lines, the
stale menu_settings window cleanup (stale/dying/other-definition/non-window
registry entries, live-window preservation, unreadable-registry and missing
live-controller refusals with disable-without-retry), and
an in-game idler harness
for the HUD rebuild: pinned idler/definition vtable checks, hide+kill of the
old outliner/config/owned windows, the waricon_box window and an open
waroverview window at their byte offsets, the war icon controller field
cleared, null war icon controller skip, war icon state/entry-vector/controller
vtable and war overview controller refusals and kill failures,
alert icon window cleanup and its refusals, the map icon context nine-cell
cleanup and its refusals, flank designer window cleanup and its refusals,
persistent rightClickMenu/browser_window/goto_box/ledger reopen (delegate
rebind, hidden state, refusals and kill failures), unit-panel/reorg controller
window cleanup and entry-list validation, the in-game menu_settings window hide
and stale registry cleanup, the old-generation retire pass (base and special
window classes, subwindow descendants not killed twice, 21:9 -> 4:3 -> 21:9
round trip, registry/definition/tree refusals and kill failures),
menu banner/far object preservation, root/controller clearing, fullscreen
definition map refresh, the bitmap-font layout cache refresh (both font
vtables, a non-font resource node skipped, unreadable vector refusal on both
rebuild paths), topbar state and date cache reset, the single-player/event-wait/
succession-dialog gates, unreadable-state and missing-map refusals, leave and
enter faults and the disable-without-retry behaviour.
Module details and the file table:
[enginefixes/README.md](../../enginefixes/README.md).
