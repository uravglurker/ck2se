# EngineFixes

`enginefixes.dll` is the native CK2SE plugin for engine display fixes. It loads
beside `CK2NET.dll` and `CK2UI.dll`, resolves its interfaces and reads a per-user
JSON config. This page documents the resizable windowed window feature; the
high-DPI feature is documented when it lands.

## Config

The config file is `<CK2 user directory>\ck2options\enginefixes.json`: UTF-8
with optional BOM, LF or CRLF, at most 64 KiB, read-only for now.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `version` | number | `1` | Config format version. |
| `high_dpi` | boolean | `true` | Enable the high-DPI display mode. |
| `resizable_window` | boolean | `true` | Enable the resizable windowed window. |
| `window_mouse_remap` | boolean | `true` | Remap mouse coordinates from the stretched window to the render size. Ignored when `resizable_window` is false. |

A missing file uses the defaults. Malformed, oversize or unreadable content uses
the defaults with one warning log line naming the reason. Unknown keys are
ignored. A non-boolean value for a known key falls back to that key's default
with one warning. On load the plugin logs the config path and each feature's
effective `on`/`off` state, then `load: enginefixes ready`.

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
