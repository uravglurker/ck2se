# CK2UI

`CK2UI.dll` is the native CK2SE plugin behind the web UI (`docs/ck2net-webui.md`).
It is loaded through normal plugin discovery beside `CK2NET.dll` and exposes the
flat C ABI the CK2NET host binds to. The module is game-free to build and test;
the WebView2 Runtime is needed only when the browser UI actually starts.

## Files

| Path | Purpose |
| --- | --- |
| `include/ck2ui_abi.h` | Flat C ABI for the CK2NET host: ABI version, POD structs, UTF-8 strings, callbacks and function table. |
| `src/ck2ui_core.h`, `src/ck2ui_core.cpp` | Pure geometry, anchors, stack-order and local source/URL rules (no Windows or STL boundary types). |
| `src/ck2ui_engine.cpp` | Plugin state: callback queue, origin, availability, view table, lifecycle, geometry/anchors, client-area layout, event pump. |
| `src/ck2ui_browser.cpp` | STA browser worker: WebView2 environment, hidden host windows, composition controllers, WinRT visual tree, Windows.Graphics.Capture, frame slots. |
| `src/ck2ui_render.cpp` | D3D9 Present hook (CK2SE trampoline id 22318), device resolution, client area, EndScene vtable seam, texture upload and view quads. |
| `src/ck2ui_plugin.cpp` | CK2SE plugin exports (`Ck2sePlugin_Version` data, `Ck2sePlugin_Load`), load checks, logging sink, Present hook install. |
| `src/ck2ui_abi.cpp` | `Ck2ui_AbiVersion`, `Ck2ui_GetApi` and the append-only function table. |
| `test/ck2ui_plugin_test.cpp` | Game-free CTest harness for exports, load refusal, the ABI table, disabled-runtime fail-closed behavior and pure geometry/stack/URL tests. |
| `CMakeLists.txt` | Pinned SDK acquisition, Windows SDK discovery and the `CK2UI` target. |

## Build and dependencies

- C++20, x64, `/W4`, static CRT (`/MT`), compiling against `ck2se/include/ck2se_plugin_api.h`.
- Target `CK2UI` writes `build/bin/<Config>/plugins/CK2UI.dll` with the release version
  resource generated from `ck2se/version.rc.in`.
- **WebView2 SDK**: pinned to NuGet `Microsoft.Web.WebView2` `1.0.4402.50`
  (SHA-256 `ce932a5fc2e49a050839434eec3d31f8ff0b7cb8e2ffcc79cb541b256f4b1f2b`).
  Configure downloads the `.nupkg` from nuget.org once with
  `file(DOWNLOAD ... EXPECTED_HASH SHA256=...)`, keeps it at
  `build/third_party/webview2/1.0.4402.50.nupkg`, extracts it to
  `build/third_party/webview2/1.0.4402.50/` and links
  `build/native/x64/WebView2LoaderStatic.lib`. Later configures reuse the cached
  extraction offline; an intact cached archive is re-extracted offline after
  `build/third_party` is kept. `CK2UI_WEBVIEW2_CACHE_DIR` moves the cache.
- **C++/WinRT headers** come from the installed Windows SDK (`Windows Kits\10\Include\<ver>\cppwinrt`);
  CMake discovers the highest version holding `winrt\windows.graphics.capture.h`.
  Override with `-DCK2UI_WINRT_INCLUDE_DIR=<sdk>\Include\<ver>\cppwinrt`.
- Linking `WebView2LoaderStatic.lib` statically has no runtime dependency: the DLL
  loads without the WebView2 Runtime installed.

## Plugin load and runtime startup

`Ck2sePlugin_Version` is the plugin metadata data export (`CK2UI`, author
`CK2SE contributors`, compatibility with CK2 3.3.3.0, plugin version from `VERSION`).
`Ck2sePlugin_Load` requires the Logging, Trampoline (v2) and AddressLibrary interfaces,
installs the Present hook (CK2SE id 22318) and logs `load: CK2UI ready`. No WebView2
or WinRT call runs at load; when the runtime is missing the plugin still loads and
reports unavailable.

The browser runtime starts lazily when the host supplies its loopback origin through
`SetOrigin`. The WebView2 user data folder is `<CK2 user directory>\ck2net\ui-cache\webview2`
(or under `%LOCALAPPDATA%\CK2UI` when no user directory resolves). A dedicated STA thread initializes the
dispatcher queue, a D3D11 capture device, the WebView2 environment and its hidden
view hosts. Availability moves from `Starting` to `Available` once the environment
exists, or to `Unavailable` with one logged reason when Windows is older than 10
version 2004 (build 19041), the WebView2 Runtime is absent, or environment creation
fails. Once `Unavailable`, views refuse creation and `Show`; the state is terminal
for the process. `CK2UI_DISABLE_BROWSER=1` is a diagnostic/test override that reports
`Unavailable` without loading WebView2.

## Flat C ABI

`include/ck2ui_abi.h` is versioned (`CK2UI_ABI_VERSION` 1, `CK2UI_CALLBACKS_VERSION` 1).
Every struct is standard-layout and trivially copyable, asserted with fixed sizes and
offsets; no STL type crosses the boundary. All strings are NUL-terminated UTF-8 and
are borrowed only for the call or callback that receives them. Enum constants match
the managed ordinals in `ck2net/Api` and the internal M2 backend seam.

Exports: `Ck2ui_AbiVersion()` returns 1; `Ck2ui_GetApi()` returns the process-wide
`const Ck2UiApi*` table. `Ck2UiApi` is 216 bytes in ABI 1: `SetOrigin` is appended
last at offset 208, so a host checks `abiVersion` and `structSize` before using it.
The table is append-only within an ABI version.

Host context and notifications:

| Member | Seam |
| --- | --- |
| `Availability`, `LastError`, `Phase`, `DevToolsEnabled` | Host status mirrors of `IUiBackend`. `Phase` stays `Unknown` and devtools disabled for now. |
| `ClientArea` | Last backbuffer size from Present; `(0, 0)` before attached. |
| `SetCallbacks` | Copies `Ck2UiCallbacks`; callbacks for availability, client area, view shown/ready/message/closed/failed, keyboard and geometry are delivered on the game thread by the Present event pump. |
| `ViewCreate`, `ViewConfigure`, `ViewDestroy` | Create an opaque view (requires `Available`), send its effective config/source and release it. |
| `ViewShow`, `ViewHide`, `ViewClose`, `ViewReload`, `ViewNavigate` | View lifecycle and document generation (`Close` releases the browser document, registration remains until `ViewDestroy`). |
| `ViewSetRect`, `ViewMoveTo`, `ViewResize`, `ViewSetAnchors` | Geometry and anchor updates with min/max and client-area clamping. |
| `ViewFocus`, `ViewReleaseKeyboard` | Active view and keyboard requests (focus bumps an `Auto` view; keyboard capture is not implemented yet). |
| `ViewSend`, `ViewSetAudioEnabled`, `ViewOpenDevTools`, `AllowRemoteOrigin`, `SetAudio` | Stored/refused: message bridge, audio output, devtools and remote origins stay fail-closed until their backend work lands; `ViewSetAudioEnabled` stores the per-view flag. |
| `SetOrigin` | Host listener origin (`http://127.0.0.1:<port>`), borrowed for the call; views load `origin + "/ui/<mod>/" + source` and starts the runtime. |

Callbacks run on the game thread with no plugin lock held. The host does not call
back into the table from inside a callback; it may queue the work and call the API
after the callback returns. Geometry notifications carry `source` with
`Player`/`Explicit` distinct from `Bounceoff`/`Clamp` so the managed model only
re-derives anchor margins for explicit and player updates. `document` is the host
document generation; zero means the notification is not tied to a document. Native
view geometry follows the managed rules: default 320 x 240 centered when no explicit
rect is given, size clamped to min/max, rect clamped to the client area, `None`/edge/
`Stretch`/`Center` anchors relaid out on client-area changes with margins captured
from explicit geometry, and `SetAnchors(None, None)` keeping the current rect.

## Rendering path

- A single STA browser worker owns the WebView2 environment and one hidden host
  window, composition controller, WinRT visual tree and Windows.Graphics.Capture
  session per view. Capture frames arrive as B8G8R8A8 premultiplied pixels and are
  published to a latest-frame slot per view.
- Present resolves the game device through the wrapper object, reports the backbuffer
  size as client area, pumps game-thread callbacks and patches the device EndScene
  vtable slot while any view is visible. EndScene uploads each view's latest frame to
  a D3D9 texture and draws visible views bottom to top as textured quads in global
  stack order `(band, pinned, z or lastActiveSeq, createSeq)` with premultiplied
  alpha (`ONE`/`INVSRCALPHA`), vertex opacity, a saved state block and a backbuffer
  render-target/scene-ordinal guard.
- The visible page background is transparent (`DefaultBackgroundColor` alpha 0);
  `Hide` stops capture and hides the controller while keeping the document warm;
  `Close` releases the controller and document; a later `Show` creates a fresh one.
- A small injected document script posts `ck2ui:ready` on DOM ready so the host gets
  `Ready`; a later change replaces this marker with the full `window.ck2ui` bridge.

## Deferred in this module

- Pointer routing, drag/resize/toss, keyboard capture and input injection.
- Tooltip suppression while the pointer is over an interactive view or a view holds
  pointer capture (the hover/tooltip gate is plugin-owned but not wired yet).
- The full `window.ck2ui` bridge, page messages, active/focus state and host events.
- Bounceoff solver (flags are stored, layout is clamped only).
- Audio output, remote origins, developer tools and message sending (ABI calls stay
  fail-closed for these surfaces).
- Live in-game validation of the composition/capture and D3D9 draw path against the
  real game. The game-free harness runs with `CK2UI_DISABLE_BROWSER=1`, so it covers
  exports, load refusal, ABI, pure geometry/anchors/order/URL logic and the pure
  capture visibility policy, but browser/render host code is not executed there.

## Process-lifetime objects and device reset

- CK2SE has no plugin unload export today, so the browser worker thread, its heap
  worker state, per-view frame slots and view table tombstones remain for process
  lifetime; `Stop`/`Shutdown` are not reachable from a loaded plugin. Restart or
  unload support would need explicit teardown.
- D3D9 device reset/loss is handled defensively: the backbuffer descriptor refreshes
  the client area, texture lock failures release and recreate the texture, and a
  state-block Capture/Apply failure releases the block for recreation on the next
  frame. Live device loss against the game remains unvalidated.

## Test

`ck2se build` builds `CK2UI.dll` and copies it to `build/bin/<Config>/tests/abi/CK2UI.dll`
for the plugin ABI harness. `ck2se test` runs `ck2ui_plugin_test` (loads the DLL,
checks `Ck2sePlugin_Version` is data, exercises load refusals/readiness, the ABI table
under a disabled runtime, and pure geometry/anchor/stack/URL checks) and the shared
plugin ABI check.
