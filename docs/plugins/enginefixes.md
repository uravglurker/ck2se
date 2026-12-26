# EngineFixes

`enginefixes.dll` is the native CK2SE plugin for engine display fixes. It loads
beside `CK2NET.dll` and `CK2UI.dll`, resolves its interfaces and reads a per-user
JSON config. This page documents the high-DPI display mode and the resizable
windowed window feature.

## Config

The config file is `<CK2 user directory>\ck2options\enginefixes.json`: UTF-8
with optional BOM, LF or CRLF, at most 64 KiB, read-only for now.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `version` | number | `1` | Config format version. |
| `high_dpi` | boolean | `true` | Enable the high-DPI display mode (process DPI awareness and automatic UI scale). |
| `dpi_scale_percent` | integer | `100` | Multiplier in percent on top of the display DPI factor for the automatic UI scale (`25..400`). |
| `resizable_window` | boolean | `true` | Enable true render resize for the plain windowed window (windowed, not fullscreen or borderless). |

The stretch-mode `window_mouse_remap` key is removed; a file that still has it
is accepted and the key is ignored like any other unknown key.

A missing file uses the defaults. Malformed, oversize or unreadable content uses
the defaults with one warning log line naming the reason. Unknown keys are
ignored. A non-boolean value for a known boolean key falls back to that key's
default with one warning; a non-integral or out-of-range `dpi_scale_percent`
uses `100` with one warning. On load the plugin logs the config path and each
feature's effective `on`/`off` state and scale percent, then
`load: enginefixes ready`.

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
  entry points are resolved dynamically from `user32.dll` and `shcore.dll`; one
  log line names the call that succeeded or why each failed. A failure never
  fails `Load`; the game's own `IsProcessDPIAware` check still runs. With
  `high_dpi=false` no awareness call is made.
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
- **Logging.** Each apply logs one line with the user scale, DPI, percent,
  effective scale, render size, cap and clamp flags, whether the font threshold
  is crossed (`fonts=scaled` when `effective >= gui_scale_font_replacement`, at
  which point the engine substitutes the `fontname_gui_scaled` bitmap font) and
  the window handle with its DPI source. Load logs `hooked: graphics
  constructor ...` and `dpi: armed ...`. A missing `system_settings` id, a
  refused hook or a missing trampoline logs one refusal line and leaves the
  feature inert; `Load` still succeeds. `high_dpi=false` logs that DPI is off,
  calls nothing and installs no hook.
- **Limits.** Moving the window to a monitor with a different DPI needs a
  restart: the engine and SDL 2.0.5 have no `WM_DPICHANGED` handling and the
  startup scale is fixed. Text does not resample; the engine only switches to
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
  resize is skipped and the engine's own device-lost handling in the trampoline
  recovers first.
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
  trampolineless second hook rolls back the pump hook. Every engine read, walk
  and call is SEH-guarded and resource walks are bounded. If `Reset` fails (or
  its call faults), the plugin logs one `window: resize to WxH failed at
  <step> (TestCooperativeLevel hr=...)` line, restores the old present size and
  `Graphics` fields, and marks that size failed so it is not retried until the
  client size changes. If the device is still usable the old backbuffer objects
  and resources are rebuilt; if it is lost, the ready flag is cleared so the
  engine's own device-lost path runs on its next check without a spin or sleep
  loop (the window falls back to vanilla stretch for that size).
- **Mouse.** There is no mouse hook any more: the render target now matches the
  client pixel grid, so the engine's mouse getter pixel coordinates already
  match element coordinates (which the engine scales by `Graphics+0x1e8`). The
  getter keeps its vanilla decoration arithmetic (including the hard-coded
  4 px left border), which is unchanged from unmodded windowed mode; live click
  accuracy should still be confirmed at resized and scaled sizes.
- **UI reflow.** `Graphics+0x1e0/+0x1e4` is updated, so tooltips and windows
  opened after the resize anchor against the new logical size. Already-open
  windows do not reflow: a window computes its anchor offset (centre/right/
  bottom orientations add half the logical size) once in its constructor and
  stores the resulting coordinates in its elements, so anchored elements of
  open windows keep their old coordinates until the window is closed and
  reopened. The engine exposes no separate relayout entry point, so this is a
  documented limitation rather than a patched one.
- **Limits.** The minimum render size is `1024x720`; with `gui_scale > 1` the
  logical size follows `render/scale` and can drop below `1024x720` near the
  render floor. Each applied resize is a device reset plus resource rebuild, so
  rapid drags are coalesced until the size settles. Text is not resampled.
- **Modes.** Fullscreen and borderless are never modified: their settings bytes
  or present `Windowed` flag make the plugin skip the target, and the window
  flags stay vanilla. With `resizable_window=false` no resize hooks are
  installed and the window behaviour is vanilla.

## Build target

CMake target `ENGINEFIXES` compiles `enginefixes/src` against
`ck2se/include/ck2se_plugin_api.h` and the vendored `nlohmann/json` (C++20, x64,
`/W4`, `/MT`). It writes `build/bin/<Config>/plugins/enginefixes.dll` with the
generated version resource, copies it to
`build/bin/<Config>/tests/abi/enginefixes.dll` for the shared plugin ABI check,
and `ck2se build` stages it to `dist/plugins/enginefixes.dll`. Module details
and tests: [enginefixes/README.md](../../enginefixes/README.md).
