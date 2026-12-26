# EngineFixes

`enginefixes.dll` is the native CK2SE plugin for engine display fixes. It loads
beside `CK2NET.dll` and `CK2UI.dll`, resolves its interfaces and reads a per-user
JSON config. This page documents the high-DPI display mode and the resizable
windowed window feature.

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
silent interface logs one warning and falls back to `%LOCALAPPDATA%\CK2SE`.

Load reads the config, logs one line naming the path and each effective feature
state (`load: enginefixes config '<path>' (high_dpi=on, dpi_scale_percent=100,
resizable_window=on)`), then applies each enabled feature. A missing CK2AL id,
refused hook or missing trampoline inside a feature logs one refusal line and
leaves that feature inert; it never fails `Load`, which ends with
`load: enginefixes ready`. With both features off `Load` installs nothing and
the game stays vanilla.

## Config

The config file is `<CK2 user directory>\ck2options\enginefixes.json`: UTF-8
with optional BOM, LF or CRLF, at most 64 KiB, read-only (the plugin never
writes it).

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `version` | number | `1` | Config format version marker; the parser accepts it and does not reject other values. |
| `high_dpi` | boolean | `true` | Enable the high-DPI display mode (process DPI awareness and automatic UI scale). |
| `dpi_scale_percent` | integer | `100` | Multiplier in percent on top of the display DPI factor for the automatic UI scale (`25..400`). |
| `resizable_window` | boolean | `true` | Enable true render resize for the plain windowed window (windowed, not fullscreen or borderless). |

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
- **Automatic UI scale.** The plugin detours the `Graphics` constructor (CK2AL
  id 22291). The engine bakes `gui_scale` when `Graphics` is constructed
  (logical size, transforms and the font-replacement flag are derived from
  `GraphicsSettings+0x70/+0x7c` once at startup), so the settings value must be
  in place before the constructor runs. The detour acts only for the game's
  global `GraphicsSettings`: CK2AL data id 202274 `system_settings` resolves to
  a pointer slot whose value is the system-settings object, and the
  `GraphicsSettings*` is at `+0x10` of that object. The launcher's stack-local
  settings are skipped. It reads
  the user scale, `gui_scale_min` and `gui_scale_max` (`+0x70/+0x74/+0x78`) and
  the render size (`+0x48/+0x4c`), then computes:

  `effective = clamp(user * dpi/96 * dpi_scale_percent/100, gui_scale_min, gui_scale_max)`

  rounded to 0.001 and capped so `render_w / effective >= 1024` and
  `render_h / effective >= 720` (the logical layout floor). The cap never drops
  below `gui_scale_min`; a zero or unknown render size skips the cap. The detour
  writes the effective scale at `settings+0x70`, calls the trampoline, then
  restores the user value so the in-game slider and `settings.txt` keep it and
  the DPI scale does not compound across restarts. A failed read or write leaves
  the constructor untouched and calls the trampoline directly.
- **DPI detection.** `GetDpiForWindow` on the window handle passed to the
  constructor, else `GetDpiForMonitor(MonitorFromPoint({0,0}, MONITOR_DEFAULTTOPRIMARY), MDT_EFFECTIVE_DPI)`,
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
  <target>, trampoline <trampoline>` and `dpi: armed - gui_scale = clamp(user *
  dpi/96 * percent/100, min, max) with a 1024x720 logical floor
  (dpi_scale_percent=..., GetDpiForWindow=yes|no, GetDpiForMonitor=yes|no)`. Each
  apply logs `dpi: gui_scale user=... dpi=... percent=... effective=...
  render=...x... cap=... fonts=scaled|normal hwnd=0x... dpi_source=window|monitor|default96`,
  with optional `min_clamp`/`max_clamp` flags, `cap=none` or `cap=<value>`
  (`(min)` when held at the minimum scale), `fonts=scaled` when
  `effective >= gui_scale_font_replacement` (at which point the engine
  substitutes the `fontname_gui_scaled` bitmap font), and `upper-bits-dropped`
  when the 32-bit window handle lost bits. A failed restore of the user value
  warns `dpi: could not restore the user gui_scale after Graphics construction`.
  Refusals log one line and leave the feature inert: `dpi: CK2AL data id 202274
  (system_settings) is missing - high-DPI gui_scale stays inert`,
  `dpi: graphics constructor hook (id 22291) was refused - high-DPI gui_scale
  stays inert`, or `... has no trampoline - ...`. `high_dpi=false` logs
  `dpi: high_dpi is off - no DPI awareness call and no gui_scale hook`, makes no
  awareness call, installs no hook and leaves the process vanilla.
- **Limits.** Moving the window to a monitor with a different DPI needs a
  restart: the engine and SDL 2.0.5 have no `WM_DPICHANGED` handling and the
  startup scale is fixed. A DPI compatibility override on `CK2game.exe`
  ("Disable display scaling on high DPI settings", `~ DPIUNAWARE` in
  `AppCompatFlags\Layers`) blocks process awareness; clear it or high-DPI
  awareness cannot apply and the log warns about it. Text does not resample; the engine only switches to
  the `fontname_gui_scaled` alternate bitmap font at the font-replacement
  threshold. The in-game UI scale slider shows the user value, not the
  DPI-computed effective scale. With `high_dpi=false` the process stays
  vanilla.
- **Modes.** Fullscreen, borderless and windowed all use the same
  `GraphicsSettings`; window creation flags are untouched. UI placement
  multiplies logical coordinates by `Graphics+0x1e8` and the mouse reader
  returns client pixels, so the scale stays in pixel space and mouse or
  placement offsets are unchanged. The launcher window keeps the default scale.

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

- **Resize sampling and coalescing.** With `resizable_window` on, the plugin
  detours the per-frame event pump (CK2AL id 24172) and samples the SDL window
  client size through `SDL_GetWindowSize`, resolved from the loaded `SDL2.dll`
  at the first sample. The `SDL_Window*` comes from the CK2AL data id 202273
  (`sdl_window`). Zero or negative sizes (minimized) are ignored and a sample
  never touches engine state. The new client size is clamped up to the
  `1024x720` floor (the engine's settings clamp) and must stay unchanged for two
  pump samples before it becomes a target, so a drag that changes size every
  frame resets the count and only one reset runs per settled size. A target
  equal to the applied or last-failed size is not retried.
- **Frame seam.** The plugin detours the shared frame-ready entry (CK2AL id
  22327), which every game render path calls before drawing and before its own
  device check, including the in-game frame render (CK2AL id 12080) and the
  main-menu render path. The launcher does not call it. Before the trampoline
  runs, when a settled target
  differs from the current `Graphics` render size, the plugin checks
  `IDirect3DDevice9::TestCooperativeLevel`; if the device is not ready the
  resize is skipped and the plugin logs one
  `window: resize to WxH waits for the device (TestCooperativeLevel hr=...)`
  line until the device is ready, so the engine's own device-lost handling in
  the trampoline recovers first.
- **Apply sequence.** Fullscreen and borderless are skipped (they are only
  handled when the settings bytes `+0x58/+0x59` are both clear and the present
  parameters' `Windowed` flag is set). For plain windowed the plugin reads the
  scale at `Graphics+0x1e8` and derives render/logical sizes and the two
  transform offsets exactly as `Graphics::Init` does:
  `logical = (int)(render / scale)`,
  `offsetX = (renderW - logicalW) * 0.5`,
  `offsetY = (logicalH - renderH) * 0.5`. It publishes the new
  `Graphics+0x1d8/+0x1dc` render size, `+0x1e0/+0x1e4` logical size, the 32
  transform/projection floats at `+0x1ec..+0x268`, the `+0x270` projection
  matrix rebuilt by the same helper `Graphics::Init` calls (CK2AL id 7558), the
  viewport object fields at `Graphics+0x608` and the renderer viewport rect at
  `+0x70..+0x84`, and writes the new width/height into the D3D9 present
  parameters at renderer `+0x30/+0x34`. It then runs the engine's reset
  sequence: release the managed
  resource lists (`Graphics+0x108`/`+0x660` through CK2AL id 5576), the managed
  vector (`+0x620` through id 22350) and the cached backbuffer/depth-stencil
  (id 22319); call the reset wrapper (id 25029, `IDirect3DDevice9::Reset` with
  the updated present parameters); re-query the backbuffer/depth-stencil
  (id 22320); re-create the managed resources (ids 22351/22352, after the
  sizes were published so they pick up the new size); apply the viewport and
  render state (id 22310); and set `Graphics+0x638` to `0x101` so the views
  rebuild their cached device resources. One `window: resized to WxH (logical
  LWxLH, scale S, client CWxCH)` line is logged per applied size.
- **Minimum window size.** On the first plain-windowed game frame the plugin
  asks SDL for a `1024x720` minimum window size (`SDL_SetWindowMinimumSize`,
  resolved from `SDL2.dll`; skipped if unavailable) so the OS drag stops at the
  floor. If the window is already below the floor, the clamp keeps the render
  at `1024x720`.
- **Failures.** The data id and the reset-sequence function ids are resolved at
  load; a missing id, a refused hook or a missing trampoline logs one refusal
  line and leaves the feature inert without failing `Load`, and a refused or
  trampolineless second hook rolls back the pump hook. Refusal lines name the
  missing item, for example `window: CK2AL data id 202273 (sdl_window) is
  missing - resizable window stays inert`, `window: CK2AL id <id> (<role>) is
  missing - resizable window stays inert`, `window: event pump hook (id 24172)
  was refused - ...` or the `frame-ready hook (id 22327)` equivalent.
  `SDL_GetWindowSize` unavailable logs `window: SDL_GetWindowSize is unavailable
  - resize tracking stays inert`. Every engine read, walk and call is SEH-guarded
  and resource walks are bounded. If a resize fails before `Reset` takes effect
  (field write, resource release or device reset), the plugin logs one
  `window: resize to WxH failed at <step> (TestCooperativeLevel hr=..., client
  CWxCH) - keeping OWxOH` line, restores the old present size and `Graphics`
  fields, and marks that size failed so it is not retried until the client size
  changes. After a resource-release or reset failure, if the device is still
  usable the old backbuffer objects and resources are rebuilt; if it is lost,
  the ready flag is cleared so the
  engine's own device-lost path runs on its next check without a spin or sleep
  loop (the window falls back to vanilla stretch for that size). A failure
  after `Reset` succeeded (resource re-create, viewport or device-flag write)
  keeps the committed layout and logs one `window: resize to WxH committed but
  <step> failed (TestCooperativeLevel hr=..., client CWxCH) - keeping WxH`
  line. An unusable `Graphics` scale logs `window: resize to WxH skipped -
  Graphics gui_scale <scale> is unusable` and marks the size failed.
- **Arming log.** A successful install logs `hooked: event pump (id 24172) at
  <target>, trampoline <trampoline>`, `hooked: frame ready (id 22327) ...`,
  `hooked: gfx sprite draw (id 24907) ...`, `hooked: sprite draw (id 23207) ...`
  and `window: armed - windowed client resizes re-render at the new size
  (minimum 1024x720, settled over 2 pump samples; fullscreen and borderless
  untouched)`.
- **Mouse.** The plugin installs no mouse hook: the render target matches the
  client pixel grid, so the engine's mouse getter pixel coordinates already
  match element coordinates (which the engine scales by `Graphics+0x1e8`). The
  getter keeps its vanilla decoration arithmetic (including the hard-coded
  4 px left border), which is unchanged from unmodded windowed mode; live click
  accuracy should still be confirmed at resized and scaled sizes.
- **Render views and 2D sprite projection.** Every registered render view
  (`Graphics+0x188` list, 0x418-byte views) is snapshotted and rescaled to the
  new render size (viewport rect plus base camera aspect at `+0x1a0`), and
  restored on failure. The 2D sprite classes cache their 4x4 ortho matrix at
  construction; the plugin hooks both sprite draw paths, CK2AL id 24907
  (textSpriteType/gfx sprites, ortho scale at sprite `+0x2b8/+0x2cc`,
  `Graphics*` at `+0x268`) and id 23207 (plain spriteType icons, ortho scale at
  `+0xec/+0x100`, `Graphics*` at `+0x50`), and refreshes the two scales from the
  sprite's live `Graphics` render size before each draw. The draw still calls
  the trampoline; a refused or trampolineless sprite hook rolls back the other
  hooks and leaves the feature inert.
- **UI anchor reflow.** The plugin captures the GUI manager through the
  existing manager-walk hook (CK2AL id 22700) and, after a committed resize
  (and on the following frames while late elements appear), walks the visible
  element list (`manager+0xa8..+0xb0`): window and control cached logical sizes
  are updated to the new logical size (`+0x890/+0x894` and `+0x17c/+0x180`),
  window orientation positions are recomputed into the stored packed offset
  (`window+0x44c`), and screen-level icon elements are re-anchored from their
  base point and orientation (`PlaceAnchor` in `enginefixes_window.h`), with
  their cached logical size updated. The icon re-anchor subtracts the logical
  size delta the engine still adds to screen-level icon coordinates, so the
  frame lands at the new layout instead of keeping startup offsets. Layout
  fields are snapshotted for rollback and every dereference is SEH-guarded.
- **Limits.** The minimum render size is `1024x720`; with `gui_scale > 1` the
  logical size follows `render/scale` and can drop below `1024x720` near the
  render floor. Each applied resize is a device reset plus resource rebuild, so
  rapid drags are coalesced until the size settles. Text is not resampled.
  Screen-level icon detection uses the render-wrapper hierarchy depth (four
  levels below the GUI root) observed for the frontend screen; a UI screen
  whose icon wrapper nesting differs could keep the engine offset. UI reflow
  runs after the device reset has committed, so a failure there is reported as
  a committed-layout failure rather than restoring the old anchors.
- **Modes.** Fullscreen and borderless are never modified: their settings bytes
  or present `Windowed` flag make the plugin skip the target, and the window
  flags stay vanilla. With `resizable_window=false` the plugin logs `window:
  resizable_window is off - no resize hooks installed`, installs no hooks and
  the window behaviour is vanilla.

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

`enginefixes_core_test` covers the config parser and tolerance rules, DPI scale
math, awareness fallback policy, verified-awareness outcome classification,
compat-layer flag/path matching and the awareness log lines, bounded config
read, resize clamp, resize coordinator and layout helpers;
`enginefixes_plugin_test` covers the shipped DLL's exports, load refusals,
config log lines, the real process DPI awareness transition and the
hook install/refusal/off paths. Module details and the file table:
[enginefixes/README.md](../../enginefixes/README.md).
