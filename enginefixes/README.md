# ENGINEFIXES

`enginefixes.dll` is the native engine fixes plugin loaded by CK2SE beside
`ck2net.dll` and `ck2ui.dll`. This module resolves its interfaces, reads the user
config and installs the high-DPI mode, resizable windowed window and edge-pan
focus gate hooks. The module is game-free to build and test.

## Files

| Path | Purpose |
| --- | --- |
| `src/enginefixes_config.h`, `src/enginefixes_config.cpp` | Pure core: version-1 JSON config model (`high_dpi`, `auto_scale`, `auto_refresh_rate`, `dpi_scale_percent`, `resizable_window`, `window_rebuild`, `edge_pan_focus`, `disable_edge_panning`), tolerant parser, logging sink, user-dir path helper and bounded `enginefixes.json` read. |
| `src/enginefixes_dpi.h` | Pure high-DPI helpers: `ComputeGuiScale` (DPI factor, percent, clamp, 1024x720 logical cap, rounding), `ComputeLauncherScale` (launcher 1000x600 logical size, DPI factor, percent, max-scale clamp, work-area fit cap, physical window size), `DisplayScaleFactor` (monitor DPI / 96), `IsAutoScaleActive` (`high_dpi` + `auto_scale` decision), `ChooseDpi` fallback selection, the DPI-awareness fallback policy, the verified-awareness query/classification and compat-layer matching/log-text builders with injectable function pointers. |
| `src/enginefixes_refresh.h` | Pure refresh-rate helpers: rate range (`1..1000` Hz), rational-to-Hz rounding, candidate priority/selection (`QueryDisplayConfig` path/mode rationals, `EnumDisplaySettings` integer, test override), the boot apply decision (windowed/borderless vs fullscreen mode-list check) and the post-init keep/re-apply decision. |
| `src/enginefixes_window.h` | Pure true-resize helpers: client size clamp, monitor-change predicate, coalesced resize coordinator with optional DPI and monitor targets, render/logical size and transform offset derivation, the 32-float transform block, view reflow math, the viewport field builders, the bitmap-font layout cache helpers (logical size packing, pinned font node/object vtable checks) and the window/menu_settings helpers (pinned windowType element and window definition vtables, dying-element flag, menu_settings controller entry adjustment, alert icon entry layout, map icon context/cell offsets and vtable, combat/flank controller and unit-panel/subunit-entry layouts, persistent rightClickMenu/browser_window/goto_box/ledger controller and delegate offsets, retired window class and subwindow walk limits). |
| `src/enginefixes_edgepan.h` | Pure edge-pan helpers: foreground-process predicate and decision to suppress cursor edge pan and raise/restore `window_active_flag` around an unfocused camera update (`DecideEdgePanGate`, with `disable_edge_panning` suppressing in every focus state), the camera edge bounding rect (`ComputeEdgeBounds`: 0,0-anchored render W/H with plausibility limits; `SuppressedEdgeBounds`: +/-`kEdgeSuppressExtent` for a gated call) and the client-pointer mapping decision (`ShouldUseClientPointer`). |
| `src/enginefixes_plugin.cpp` | CK2SE plugin exports (`Ck2sePlugin_Version` data, `Ck2sePlugin_Load`), interface checks, user-dir resolution, config load, DPI awareness in `Load`, the `Graphics` constructor hook (DPI scale when `auto_scale` is on, monitor refresh rate when `auto_refresh_rate` is on, HWND capture, and the launcher window scaling path for the launcher's stack-local settings), the monitor refresh-rate query/apply path (DisplayConfig rationals / `EnumDisplaySettingsExW` fallback, boot apply, settled resize/monitor-move apply and 1 s pump poll), the resizable window hooks (pump size/DPI/monitor sampling plus the frame-ready resize/device-reset path with the menu settle wait), main-menu Steam promo browser (`rtt_view`) suppression through the store window opener and its `extend_browser_window` handler with the browser guard kept as fallback, frontend rebuild on the committed change (teardown, engine layout-cache and bitmap-font cache refreshes, controller clear, build, stale menu_settings window cleanup in the store registry), the in-game HUD rebuild on the committed change (definition-map/bitmap-font/topbar-cache refresh, old top-level window cleanup including alert icons, the map icon context cells, flank designer windows, persistent rightClickMenu/browser_window/goto_box/ledger reopen, the old unit-panel/reorg controllers, in-game menu_settings and the old-generation window retire pass, leave/enter with the constructor-owned pointers preserved, gates and completion marker), the camera update hook that syncs the camera edge bounding rect from the live render size on every call and gates cursor edge pan on the game window being focused (or suppresses it in every state with `disable_edge_panning`), and the mouse getter hook that maps the hardware cursor through `ScreenToClient` on the game window (client coordinates after maximize/restore/monitor moves). |
| `test/enginefixes_core_test.cpp` | Game-free CTest suite for config defaults, tolerance rules (`auto_scale`, `auto_refresh_rate`, `window_rebuild`, `edge_pan_focus` and `disable_edge_panning` included), parse, the auto_scale decision helper and display scale factor, the `dpi_scale_percent` manual multiplier on top of the monitor factor (192 DPI + 125 = 2.5, bounds and user slider), the refresh-rate helpers (range, rational rounding, candidate priority, fullscreen mode-list decision, runtime fullscreen gate/keep decision, post-init keep/re-apply), the edge-pan focus gate predicates and decision (including the `disable_edge_panning` on/off x focused/unfocused gate matrix), the camera edge bounds rect and client-pointer decision, DPI scale math and DPI-change recompute, launcher scale and work-area fit math, awareness policy with fake function pointers, verified-awareness outcomes, compat-layer matching, awareness log text, the bounded store read path, resize clamp, coordinator coalescing/failure/DPI/monitor state, the monitor-change predicate, non-16:9 resize layout, view reflow, transform block and viewport fields, the bitmap-font and window/menu_settings vtable matchers. |
| `test/enginefixes_plugin_test.cpp`, `test/fake_sdl2.cpp` | Game-free CTest harness for the shipped DLL and a tiny fake `SDL2.dll`: exports, data-version shape, load refusals, load against a fake interface host, DPI/awareness, `auto_scale` off at boot and active boot/resize re-derivation with `dpi_scale_percent` 125 (and launcher 150), `disable_edge_panning` load/log/hook paths, its detour suppressing the edge rect in every state while keeping/raising the flag for keyboard pan, its no-edge-rect fallback and fail-closed unreadable-flag path, `auto_refresh_rate` on (windowed boot apply/restore, fullscreen mode-list check and resolved-rate keep, runtime rate change on a settled resize, and the fullscreen + `resizable_window=true` pump-poll cases keeping a refused-mode engine value and an engine-resolved keep value), off (vanilla setting untouched) and refusals, edge-pan gate and resize hook install/refusal/off/rollback paths, the edge-pan detour suppressing the edge rect and keeping or raising/restoring a clear engine flag for unfocused calls while focused calls stay untouched, the camera detour syncing the edge bounds from the live render size and leaving invalid cameras untouched, the mouse getter detour fallbacks and its install/refusal/no-trampoline paths, `window_rebuild` off (install and resize paths), promo browser suppression hook install/refusal/trampoline paths (rtt_view refused, other windows forwarded, extend handler skipped while rtt_view is null), and a fake Graphics/device harness for frontend rebuild success, vtable/precondition refusal, pending-launch/swap deferral, Steam-browser deferral, menu settle wait/release, the rebuild-unavailable resize path, the fullscreen/borderless skip, teardown/build fault containment and log lines, the stale menu_settings window cleanup and its refusals, plus an in-game idler harness for the HUD rebuild success/gate/refusal/fault paths, including alert icon, map icon cell, flank designer, persistent window reopen, unit-panel/reorg, in-game menu_settings and old-generation retire cleanup and their refusals. |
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
  path and each feature's effective `on`/`off` state and scale percent, applies
  the high-DPI mode when `high_dpi` is on, installs the resize hooks when
  `resizable_window` is on, installs the edge-pan support (camera update and,
  with an armed resizable window, mouse getter) when `resizable_window`,
  `edge_pan_focus` or `disable_edge_panning` is on, and ends with
  `load: enginefixes ready`.
- **Edge-pan bounds and pointer.**

  CK2 3.3.3's camera update (CK2AL id 11749) tests the pointer against four
  int32 edge fields at `camera+0xac4..0xad0` (left, top, right, bottom).
  `FUN_140620170` (CK2AL id 11748) fills them once at view construction from
  `Graphics+0x1d8/+0x1dc` (left/top = 0, right/bottom = render W/H); the camera
  update reads them every frame and nothing refreshes them after a resize, so
  the frontend/new-game map kept its startup edge hot zone on the old window
  size. Separately the mouse getter (CK2AL id 23031) maps `GetCursorPos`
  through `GetWindowRect(GetActiveWindow)` with hard-coded decoration offsets
  (left `+4`, top caption+frame); a maximized window's rect starts off screen,
  so the left screen edge mapped to a positive pointer x and pan-left never
  triggered.

  Whenever the camera update hook is installed, its detour first writes the
  camera edge rect from the camera's own `Graphics*` (`camera+0x0`,
  `Graphics+0x1d8/+0x1dc`) before calling the engine. This follows every
  committed resize, UI rebuild, maximize/restore and monitor move, on the
  in-game map and the frontend/new-game views, including views created after
  the resize. With an armed resizable window the plugin also installs a mouse
  getter detour: when the engine's active-window cursor branch applies it maps
  the hardware cursor through `ScreenToClient` on the game window and writes
  client pixels; any unreadable state, missing window/cursor or failed mapping
  falls back to the original getter. The CK2KEYBIND synthetic pointer hook is
  upstream and bypasses this detour, so injected client coordinates stay
  untouched; the focus gate below still runs as before. All camera/mouse reads
  and writes are `VirtualQuery`-checked and SEH-guarded, the camera is left
  untouched on an invalid render size or missing `Graphics*`, and a refused
  mouse hook logs one warning while the camera bounds sync stays active.
- With `edge_pan_focus=true` (default) the plugin also gates cursor edge pan.
  CK2 3.3.3 gates cursor edge pan on `window_active_flag`
  (CK2AL data id 202271), which the SDL pump sets on SHOWN/MOVED/MAXIMIZED/
  RESTORED/RESIZED/FOCUS_GAINED and mouse-down and clears only on
  FOCUS_LOST/MINIMIZED; a window started in the background never gets
  FOCUS_LOST, so the byte stays set and the camera pans from the global
  hardware cursor while the game is unfocused. The detour checks the live
  focus state: the foreground window
  belongs to the game process (`GetForegroundWindow` plus
  `GetWindowThreadProcessId` against `GetCurrentProcessId`).
  `SDL_GetKeyboardFocus` is not used: live it reported the game window as
  keyboard focused while another process owned the foreground. The engine
  applies keyboard arrow pan inside the same `window_active_flag` branch as
  cursor edge pan, so clearing the byte also disabled keyboard pan while
  unfocused. When unfocused the detour therefore suppresses only cursor edge
  pan for the call: it widens the camera edge rect to +/-1048576 (no pointer
  coordinate hits the 2 px edge tests), raises the byte to 1 when it is clear,
  calls the trampoline and restores the edge rect and byte afterwards; keyboard
  pan stays live while unfocused. When focused the trampoline runs untouched
  (vanilla edge pan in fullscreen, borderless and windowed). If the camera
  edge rect cannot be synced or written the detour falls back to clearing the
  stale byte for the call and restores it afterwards. A missing data id
  202271, refused hook or missing trampoline logs
  one error line and leaves the gate inert; an unreadable or unwritable flag
  byte skips the gate and warns once. With `edge_pan_focus=false` and an armed
  resizable window the camera bounds sync and mouse getter hooks still install
  without focus gating and log `edge_pan: edge_pan_focus is off - focus gating
  disabled; edge-pan bounds and pointer mapping stay active with
  resizable_window`; only when `edge_pan_focus` is off and no resizable window
  is armed does it log `edge_pan: edge_pan_focus is off - no edge-pan hook
  installed` and install nothing. A missing data id 202271 logs `edge-pan
  support stays inert`.
- With `disable_edge_panning=true` cursor edge pan is disabled entirely:
  focused and unfocused, the camera detour widens the edge rect on every call
  (the same suppression) and raises/restores `window_active_flag` when clear so
  keyboard arrow/WASD pan stays live. It overrides `edge_pan_focus` (the focus
  gate is redundant), installs the camera hook even with `edge_pan_focus=false`
  and `resizable_window=false`, and fails closed when the flag byte is
  unreadable (the edge rect is still suppressed, warning once). It logs
  `edge_pan: armed - disable_edge_panning=on, cursor edge pan is disabled in
  every window state (edge_pan_focus=on|off), keyboard pan stays active`.
  `disable_edge_panning=false` (default) keeps the `edge_pan_focus` behavior.
- With `high_dpi=true` the plugin calls `SetProcessDpiAwarenessContext` for
  per-monitor v2 awareness with `SetProcessDpiAwareness` and
  `SetProcessDPIAware` fallbacks while the game is still suspended, then reads
  the actual process/thread awareness (`GetProcessDpiAwareness`,
  `GetThreadDpiAwarenessContext` plus `AreDpiAwarenessContextsEqual`) and logs
  the true verified outcome; an unverifiable success warns, and a still-unaware
  process warns naming a detected DPI compat override (`DPI UNAWARE` in
  `AppCompatFlags\Layers` for the running exe path, matched case-insensitively,
  read-only) and the fix (clear "Disable display scaling on high DPI settings"
  in the executable's Properties -> Compatibility -> Change high DPI settings).
  Without the override the process must become per-monitor v2 aware; a DPI
  compatibility override blocks awareness and high-DPI mode is inactive until
  it is cleared. With `high_dpi=true` the plugin hooks
  the `Graphics` constructor (CK2AL id 22291) and captures the game window.
  `auto_scale` controls whether the hook derives the automatic UI scale: with
  `auto_scale=true` (default) and for the game's global `GraphicsSettings`
  (CK2AL data id 202274 `system_settings` resolves to the slot holding the
  system-settings object; the `GraphicsSettings*` is at `+0x10` of that object)
  the detour writes `clamp(user * dpi/96 * dpi_scale_percent/100,
  gui_scale_min, gui_scale_max)` capped so the logical size stays at least
  1024x720, calls the trampoline and restores the user value at
  `settings+0x70`. `dpi_scale_percent` is the manual multiplier applied on top
  of the OS factor `dpi/96` on every automatic UI scale path (this boot
  constructor, every committed resize settlement/monitor move re-derive and
  the launcher); e.g. 192 DPI with `dpi_scale_percent` 125 gives `2.0 * 1.25 =
  2.5`, and the percent is accepted as an integer `25..400` (default `100`,
  out-of-range or non-integral falls back to `100` with one warning). DPI comes
  from `GetDpiForWindow`, then the window monitor's
  DPI, then the primary monitor DPI, then 96. With `auto_scale=false` the
  awareness call and the constructor hook (window capture) still run but the
  user `gui_scale` is never overridden. `high_dpi=false` makes no awareness
  call, installs no hook and logs that `auto_scale` is inactive without
  `high_dpi`. Each apply logs one line; a missing id, refused hook or missing
  trampoline logs one refusal line and leaves the feature inert; `Load` still
  succeeds. With `high_dpi=true` and `auto_scale=true` the constructor hook
  also scales the launcher window, which is created 1000x600 (not resizable)
  before the game window with its own stack-local `GraphicsSettings`: the
  launcher scale is `clamp(dpi/96 * dpi_scale_percent/100, 1.0,
  gui_scale_max)` (never below 1.0) capped to the launcher monitor's work
  area; the plugin writes the scaled render size (`1000x600 * scale`, rounded)
  and scale into the launcher settings before the trampoline, resizes and
  centers the launcher SDL window through `SDL_SetWindowSize` /
  `SDL_SetWindowPosition` (verified with `SDL_GetWindowSize`, all resolved
  from `SDL2.dll`), restores the stack settings after construction and logs
  `dpi: launcher gui_scale ...`. The launcher logical layout stays 1000x600
  (render/scale), so at 200% the window is 2000x1200 at scale 2.0. A scale of
  1.0, `auto_scale=false`, `high_dpi=false`, a missing `sdl_window` data id
  (202273), unavailable SDL entry points, unreadable settings or work area or
  a failed resize leaves the launcher vanilla. The fit cap and centering use
  the client area, so when the cap binds the native window decorations can
  extend past the work area. With `resizable_window=true`
  the pump also samples the window's
  monitor (`MonitorFromWindow` + `GetMonitorInfoA` device name) and DPI; every
  settled resize and monitor move re-derives `gui_scale` when `auto_scale` is
  active and refreshes the UI even when size and DPI are unchanged (frontend
  rebuild at the main menu, HUD rebuild in-game). Fonts switch to
  `fontname_gui_scaled` at the threshold rather than resampling, and the in-game
  slider shows the user value; a monitor move across mixed DPI can settle twice
  (the move, then the client-size change from the different border metrics).
  Details and log lines are in
  [docs/plugins/enginefixes.md](../docs/plugins/enginefixes.md).
- With `auto_refresh_rate=true` (default, requires `high_dpi=true` because the
  Graphics constructor hook is the apply seam) the plugin sets the game
  `refreshRate` (`GraphicsSettings+0x54`) to the current refresh rate of the
  monitor the game window is on. The engine reads `settings+0x54` for fullscreen
  device creation (`D3DPRESENT_PARAMETERS.FullScreen_RefreshRateInHz`, zero when
  windowed/borderless; D3D9 ignores `Refresh` for a windowed swap chain, where
  the present follows the engine `vsync` setting through the OS windowed
  present path, which can fall below the monitor rate) and for the Options
  refresh list/save. The
  rate is read with `QueryDisplayConfig` active-path rationals (path target
  refresh, then target mode vSync), falling back to `EnumDisplaySettingsExW`
  current mode, rounded to the nearest whole Hz and validated `1..1000` Hz
  (`CK2SE_ENGINEFIXES_REFRESH_HZ` overrides it in the game-free harness). At
  boot the detour writes the rate before the constructor; fullscreen requires
  the configured resolution to be listed at that rate on the monitor, otherwise
  the user value is kept. After the constructor windowed/borderless re-apply the
  rate (the engine's `Graphics::Init` zeroed the field) and fullscreen keeps a
  non-zero rate the engine resolved; the loaded value is not restored because
  the engine itself rewrites the field. The boot path records the effective
  setting and monitor device (including the engine-resolved value after a
  refusal), so the first pump tick is a no-op. With `resizable_window=true`
  every committed resize/monitor move and a 1 s pump poll re-read the window
  monitor rate and update the setting, so moves between monitors with different
  refresh rates follow and an unchanged rate is a no-op; in fullscreen the
  runtime path applies the same mode-list check as boot and never overwrites a
  valid fullscreen value that differs from the monitor reading (the running
  device mode). `auto_refresh_rate=false` and `high_dpi=false` leave the
  setting vanilla and log the off/inactive state. The feature does not pace
  frames: the engine has no frame limiter and windowed rendering presents
  through D3D9 `Present` with `PresentationInterval=ONE` (`vsync=on`) or
  `IMMEDIATE` (`vsync=off`). Measured on a 3840x2160 165 Hz display with a
  loaded save: 165 fps in the main menu, in a freshly loaded paused save, in a
  1024x768..3840x2000 window fresh from a resize/relaunch while focused, and at
  3840x2051 while the game window is not foreground; ~60 fps (Present blocking
  13-14 ms per 16-17 ms frame, display still 165 Hz) when the game is un-paused
  at foreground `3840x2040`..`3840x2051` (2040 ran 165 fps for about 3 s before
  dropping). Once latched the 60 fps cadence can persist across resizes down to
  `3840x2000` and `2560x1440`; losing foreground or restarting returns 165 fps.
  With the CK2NET test-mod events firing, `3840x2051` also logged 27-31 fps
  (Present 30 ms, interval 31-36 ms; event-pause state not captured). With the
  device created at `IMMEDIATE` (diagnostic only) the same scene renders
  446-661 fps, so the limiter is the OS windowed present path (not separated
  into DWM vs driver), which the plugin does not override. Workarounds:
  `vsync=no` in Options (tearing possible), a freshly sized window below the
  bracket (for example `3840x2000`) or a restart, or fullscreen. Details in
  [docs/plugins/enginefixes.md](../docs/plugins/enginefixes.md).
- With `resizable_window=true` the plugin hooks the event pump (CK2AL id 24172)
  to sample and coalesce the SDL client size, DPI and monitor identity
  (`MonitorFromWindow` + `GetMonitorInfoA` device name), and the shared
  frame-ready entry (CK2AL id 22327, called by every game render path before
  drawing) to apply a settled target: render/logical sizes, effective scale/font
  flag,
  transform block, viewport, present parameters, managed-resource
  release/re-create and the D3D9 device reset sequence. Fullscreen and borderless
  are skipped, a failed reset restores the old state and falls back to the
  engine's device-lost recovery, and the `1024x720` minimum window size is
  requested once per plain-windowed window. With `window_rebuild=true` the
  plugin also suppresses the main-menu Steam promo browser: the store window
  opener and the `extend_browser_window` handler are hooked by CK2AL id so the
  opener returns null for the `rtt_view` definition (no Steam HTML promo
  browser, video or promo links is created; the handler is skipped while the
  controller's `rtt_view` field is null) and any other window or handler call
  goes to its trampoline. A refused or unavailable hook logs one error and
  leaves the vanilla promo browser, where the browser guard still defers a
  rebuild. The committed change rebuilds the main-menu frontend in place when
  no main-menu Steam promo browser window (`rtt_view`) is open: refreshes the
  per-view window context, fullscreen window-definition (old window tree and
  the store's named definition tree, so HUD windows opened by a save load
  after a menu resize inherit the new logical size; an unreadable store
  definition map refuses the rebuild) and bitmap-font layout
  caches (the `Graphics+0x620` resource-node vector, pinning the font node and
  object vtables and logging `window: font layout caches refreshed (N)`),
  hides+kills the stale right-click menu, calls teardown/build through the
  verified frontend vtable, clears the controller vector, frees the tooltip
  overlay, closes the stale `menu_settings`/Options windows in the store
  registry (bounded, validated walk keyed by the shared `menu_settings`
  definition; the engine build creates the controller twice and orphans the
  first controller and its hidden window, so one stale window per build is
  hidden + killed and logged as `window: ui rebuild closed N stale
  menu_settings window(s)`; a cleanup refusal returns before the tick reset
  and the new view/root verification), resets the tick time fields, and
  verifies the new view/root; any refusal or fault disables the rebuild for
  the session without retry. A
  resize while a Steam browser window is open is deferred (Graphics resized
  only, logged), and a frontend resize waits until the active menu view has
  been up for 5 s when the frontend rebuild is enabled and available. The
  session stays alive. With `window_rebuild=true` an in-game resize also
  rebuilds the HUD in place: it verifies the pinned idler vtable/enter/leave
  slots and HUD builder subobject, gates on single-player, no waiting event
  and a hidden succession dialog (deferred, not disabled: the resize applies
  and a later resize retries), refreshes every fullscreen window
  definition's cached logical size in the store's named definition tree and
  the bitmap-font layout caches, and kills and reopens whatever survives
  leave/enter because every window caches the size it was opened at (the
  draw object at `window+0x870` keeps the render size at `+0x148/+0x14a`,
  the window keeps the logical/reference size at `window+0x8b8/+0x8bc`, and
  text display objects snapshot the logical size at construction). It
  hides+kills the old outliner/outliner-configuration/multi_unitpanel/
  dragged_window/diplomacy-icons windows, the waricon_box window of the war
  icon box controller (idler+0x53c8, controller+0x88, which owns the per-war
  warscore labels) and any open waroverview windows of its validated per-war
  entries, the open alerticon windows of the alert icon controller
  (idler+0x6708; entry windows cleared and the active count reset so the tick
  reopens them), the open map icon windows in the nine cells of the map icon
  context (app+0x208: six unit_mapicon cells plus combat_mapicon,
  combat_incoming_icon and trade_center_icon), and the flank_designer_window
  windows of the combat controller's flank sub-controllers (idler+0x53f8 ->
  +0x278/+0x280, window at +0x38). It kills and reopens the persistent
  constructor-owned windows through the store openers keeping the owner
  handle valid: rightClickMenu (idler+0x67b0), browser_window (idler+0x53b8,
  back/forward/reload/close buttons rebound to the idler delegates), goto_box
  (controller idler+0x6758, window +0x140, goto/cancel/goto_edit buttons and
  the provinces state rebound) and ledger (controller idler+0x6978, window
  +0x40, prev/next/close buttons rebound); kills the old enter-created
  unit-panel (idler+0x53f0) and reorg (idler+0x53e8) controller windows and
  clears their handles; hides the in-game menu_settings window (controller
  idler+0x6710, window +0x990) before leave and closes stale same-definition
  menu_settings windows in the store registry; snapshots the alive
  old-generation windows before leave and, after enter, retires (hides+kills)
  the old copies whose definition was reopened fresh (base window class and
  the special full-screen view subclass, subwindow descendants not killed
  twice), keeping the store registry count flat across resizes. It clears
  the war icon controller field, preserves the menu banner and far object
  across leave, empties the controller vector and zeroes the dead root and
  controller slots, calls enter, verifies the rebuilt map view/root, resets
  the date text cache and the top-bar layout state so the per-tick
  resource-row layout re-applies, and refreshes the embedded window context
  logical size. Any refusal (unreadable state, class/vtable mismatch or
  failed reopen), teardown failure or cleanup failure fails closed (status
  refused, failed-teardown or failed-cleanup) and disables the rebuild for
  the session without retry; the resize itself still applies. Plugin-side
  reads/writes are VirtualQuery-validated; a live fault inside an engine call
  is contained by the core hook guard (the plugin's `__try/__except` does not
  run inside detoured calls live), and an in-progress marker detects an
  aborted attempt on the next pump tick and disables resizing/rebuild for the
  session without retry. Limits: the camera resets to its default position
  and each rebuild still leaks the enter-created controller objects (the old
  top-level HUD windows, including the retired old generation, are killed so
  the store registry stays flat); the font cache refresh keeps dialog labels,
  the top-bar text and the version label laid out at the new logical size,
  and a reload stays exact. Each frontend build still leaks the orphaned
  first `menu_settings` controller object (0xcd8 bytes) because the engine
  build overwrites controller-vector entry 3 without destroying it; the stale
  Options windows are closed by the rebuild cleanup instead of accumulating.
  Base text display objects also snapshot the logical size at creation
  (`object+0x148`, `FUN_140D204F0`) and are not refreshed, so only text
  elements created before a rebuild and surviving it in a window that was
  neither rebuilt nor reopened can keep the old layout. Live checks ran at
  192 DPI (scale 1.5) only; the scale 1.0 path, a unit-panel-open resize and
  the succession-dialog gate are harness-covered only. Registered render
  views are rescaled to the new render size and both sprite draw paths (CK2AL
  ids 24907 and 23207) refresh their cached 2D ortho scale from the live
  `Graphics` render size as a safety net. Missing data/function ids, refused hooks or
  missing trampolines log one refusal line and leave the affected feature inert;
  `Load` still succeeds. Behaviour and log lines are in
  [docs/plugins/enginefixes.md](../docs/plugins/enginefixes.md).

## Config

`<user dir>\ck2se\config\enginefixes.json` is versioned JSON, UTF-8 with optional
BOM, LF or CRLF, at most 64 KiB. It is read-only for now.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `version` | number | `1` | Config format version marker; the parser accepts it and does not reject other values. |
| `high_dpi` | boolean | `true` | Enable the high-DPI display mode: process per-monitor DPI awareness and the `Graphics` constructor hook (automatic UI scale when `auto_scale` is on, plus game-window capture for resize/monitor sampling). |
| `auto_scale` | boolean | `true` | Automatically set the effective UI scale from the OS display scaling of the monitor the game window is on (boot, every committed resize and monitor move); requires `high_dpi=true`, `false` leaves the user `gui_scale` untouched. |
| `auto_refresh_rate` | boolean | `true` | Automatically set the game `refreshRate` (`GraphicsSettings+0x54`) to the current refresh rate of the monitor the game window is on (boot, every committed resize/monitor move and display-mode change); requires `high_dpi=true`, `false` leaves the game refresh rate untouched. |
| `dpi_scale_percent` | integer | `100` | Manual multiplier in percent applied on top of the OS display DPI factor (`dpi/96`) for the automatic UI scale on every path (boot, resize settlement/monitor move, launcher); `25..400`, e.g. `125` = x1.25 (192 DPI + 125 -> 2.5). |
| `resizable_window` | boolean | `true` | Enable true render resize for the plain windowed window. |
| `window_rebuild` | boolean | `true` | Rebuild the main-menu frontend and the in-game HUD at the new logical size after a committed resize/DPI/monitor change and suppress the main-menu Steam promo browser (`rtt_view`); when off the resize keeps the current UI and the vanilla promo browser stays. |
| `edge_pan_focus` | boolean | `true` | Only allow map cursor edge pan while the game window is focused (the foreground window belongs to the game process). With `resizable_window` on, the camera edge bounds sync and client-pointer mapping hooks stay installed when this is off; only the focus gate is disabled. |
| `disable_edge_panning` | boolean | `false` | Disable cursor edge pan entirely, focused and unfocused: the camera edge-pan rect is widened on every camera update while keyboard pan (arrows/WASD) stays active. Overrides `edge_pan_focus`; a non-boolean value warns and falls back to `false`. |

No `enginefixes.json` is shipped in the repository: it is read from the user
directory and an absent file (or absent keys) uses the defaults above
(`disable_edge_panning=false`). The old stretch-mode `window_mouse_remap` key
is removed and ignored like any
other unknown key. A missing file is the defaults. Malformed, oversize or
unreadable content falls back to defaults with one warning line naming the
reason. Unknown keys are ignored. A non-boolean value for a known boolean key
falls back to that key's default with one warning; a non-integral or
out-of-range `dpi_scale_percent` uses `100` with one warning.

## Test

`ck2se build` builds `enginefixes.dll` and copies it to
`build/bin/<Config>/tests/abi/enginefixes.dll`. `ck2se test` runs
`enginefixes_core_test` (defaults, parse tolerance including `auto_scale`,
`auto_refresh_rate`, `window_rebuild`, `edge_pan_focus` and
`disable_edge_panning`, the auto_scale decision helper and display scale
factor, the `dpi_scale_percent` manual multiplier across monitor factors and
bounds, the refresh-rate helpers (range,
rational rounding, candidate priority, fullscreen mode-list, runtime
fullscreen gate/keep and post-init decisions), the promo window name matcher
(`rtt_view` exact 8-byte),
BOM/CRLF, edge-pan focus predicates and decision (including the
`disable_edge_panning` gate matrix), camera edge bounds rect and
client-pointer decision, DPI
scale math and DPI-change recompute, launcher scale (including 192 DPI + 125)
and work-area fit math,
awareness fallback policy, verified-awareness classification, compat-layer
matching, awareness log text,
bounded store read, resize clamp, coordinator coalescing/failure/DPI/monitor
state, the monitor-change predicate, non-16:9 resize layout, view reflow,
transform block and viewport fields, the
bitmap-font layout cache packing and vtable matchers, the window/menu_settings
vtable matchers, dying-flag threshold and controller-entry adjustment) and
`enginefixes_plugin_test` (exports, `Ck2sePlugin_Version` is data, load
refusals, config path and state log lines, real process DPI awareness
transition and verified log, user-dir fallbacks, high-DPI, launcher window
scaling (recenter in the work area, stack settings restored, logs, forced
1.0 work-area fallback) and its `auto_scale=false` vanilla path, `auto_scale`
off at boot and active boot/resize re-derivation with `dpi_scale_percent` 125,
`disable_edge_panning` load/log/hook paths (detour suppressing the edge rect
in every state, keeping/raising the flag for keyboard pan, no-edge-rect
fallback, fail-closed unreadable flag, non-boolean fallback),
`auto_refresh_rate` on/off/refusals,
the runtime rate change on a settled resize and the fullscreen +
`resizable_window=true` pump-poll cases keeping a refused-mode engine value
and an engine-resolved keep value, edge-pan and resize
hook install/refusal/off/rollback paths, the edge-pan detour suppressing the
edge rect and keeping or raising/restoring a clear engine flag for unfocused
calls, the camera detour syncing camera edge bounds from
the live render size (and leaving invalid cameras untouched), the mouse getter
detour fallbacks and its refusal/no-trampoline paths, `window_rebuild` off (install and resize paths), promo browser suppression hook
install/refusal/trampoline paths, fake SDL2/Graphics harness
for frontend rebuild success (including the store definition-map refresh of
in-game HUD definitions), vtable/precondition/definition-map refusal, deferral,
Steam-browser deferral, the menu settle wait, the rebuild-unavailable and
fullscreen/borderless resize paths and fault containment, the stale
`menu_settings` window cleanup (stale/dying/other-definition/non-window entries,
live window kept, unreadable-registry and missing-live-controller refusals),
the bitmap-font
layout cache refresh (both font vtables, non-font nodes skipped, unreadable
vector refusal on both rebuild paths), and an
in-game idler harness for the HUD rebuild success/gate/refusal/fault paths
(including the waricon_box window cleanup, open waroverview window cleanup,
their unreadable-state/entry-vector/controller-vtable refusals and kill
failures)),
plus `plugin_abi_test`'s version-shape check.
