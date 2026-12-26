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
| `resizable_window` | boolean | `true` | Enable the resizable windowed window. |
| `window_mouse_remap` | boolean | `true` | Remap mouse coordinates from the stretched window to the render size. Ignored when `resizable_window` is false. |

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
views).

The plugin implements "stretch" mode: the window is treated as a viewer for the
fixed startup backbuffer.

- **Resize sampling.** With `resizable_window` on, the plugin detours the
  per-frame event pump (CK2AL id 24172) and samples the SDL window client size
  through `SDL_GetWindowSize`, resolved from the loaded `SDL2.dll` at the first
  sample. The `SDL_Window*` comes from the CK2AL data id 202273 (`sdl_window`).
  The first non-zero sample only seeds the tracker; a zero size (minimized) is
  ignored; repeated samples of the same size are coalesced; a changed size logs
  one `window: client WxH, render WxH` line. No engine state is modified.
- **Mouse remap.** With `window_mouse_remap` on as well, the plugin detours the
  mouse getter (CK2AL id 23031). After the trampoline fills client-pixel
  coordinates, when the client size differs from the render size (CK2AL data id
  202272 `graphics`, render size at `Graphics+0x1d8/+0x1dc`) each coordinate is
  scaled by `render/client`, rounded and clamped to `[0, render-1]`. The engine's
  own `gui_scale` placement scaling stays untouched, so the cursor follows the
  stretched image and composes with the high-DPI `gui_scale` feature.
- **Failures.** The data ids are resolved at load and the hooks are installed
  through `InstallByID`; a missing id, a refused install or a missing trampoline
  logs one refusal line and leaves the feature inert without failing `Load`.
  If the mouse hook is refused after the pump hook was installed, the pump hook
  is uninstalled.
- **Limits.** The image stretches to the window (non-uniform if the aspect ratio
  differs; there is no letterboxing) and text blurs when scaled. The existing
  window-decoration offset arithmetic in the mouse getter is approximate on
  resizable frames; the remap runs after it.
- **Modes.** Exclusive fullscreen and borderless desktop-fullscreen window flags
  are never modified; their client and render sizes match, so sampling observes
  them and the remap is an identity. With `resizable_window=false` no resize
  hooks are installed and the window behaviour is vanilla.

## Build target

CMake target `ENGINEFIXES` compiles `enginefixes/src` against
`ck2se/include/ck2se_plugin_api.h` and the vendored `nlohmann/json` (C++20, x64,
`/W4`, `/MT`). It writes `build/bin/<Config>/plugins/enginefixes.dll` with the
generated version resource, copies it to
`build/bin/<Config>/tests/abi/enginefixes.dll` for the shared plugin ABI check,
and `ck2se build` stages it to `dist/plugins/enginefixes.dll`. Module details
and tests: [enginefixes/README.md](../../enginefixes/README.md).
