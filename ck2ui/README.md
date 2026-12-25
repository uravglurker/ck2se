# CK2UI

`CK2UI.dll` is the native CK2SE plugin behind the web UI (`docs/ck2net-webui.md`).
It is loaded through normal plugin discovery beside `CK2NET.dll` and exposes the
flat C ABI the CK2NET host will bind to. The module is game-free: no game file is
read and no WebView2 runtime is needed to build, load or test it.

## Files

| Path | Purpose |
| --- | --- |
| `include/ck2ui_abi.h` | Flat C ABI for the CK2NET host: version, POD structs, UTF-8 strings, callback and function table. |
| `src/ck2ui_plugin.cpp` | CK2SE plugin exports: `Ck2sePlugin_Version` (data), `Ck2sePlugin_Load` and the load checks/log lines. |
| `src/ck2ui_abi.cpp` | `Ck2ui_AbiVersion`, `Ck2ui_GetApi` and the fail-closed stub table. |
| `src/ck2ui_webview2.cpp` | Build-time compile/link check for the pinned WebView2 SDK and Windows SDK C++/WinRT headers; not called at load in this change. |
| `test/ck2ui_plugin_test.cpp` | Game-free CTest harness for exports, load refusal, ABI table shape and stub results. |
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

## Plugin load

`Ck2sePlugin_Version` is the plugin metadata data export (`CK2UI`, author
`CK2SE contributors`, compatibility with CK2 3.3.3.0, plugin version from `VERSION`).
`Ck2sePlugin_Load` requires the Logging, Trampoline (v2) and AddressLibrary interfaces;
when any is missing it logs the refusal (when logging is available) and returns
`false`. A successful load logs `load: CK2UI ready` and does not touch WebView2 or
WinRT; browser creation is lazy and belongs to a later change.

## Flat C ABI

`include/ck2ui_abi.h` is versioned (`CK2UI_ABI_VERSION` 1, `CK2UI_CALLBACKS_VERSION` 1).
Every struct is standard-layout and trivially copyable, asserted with fixed sizes and
offsets; no STL type crosses the boundary. All strings are NUL-terminated UTF-8 and
are borrowed only for the call or callback that receives them. Enum constants match
the managed ordinals in `ck2net/Api` and the internal M2 backend seam.

Exports: `Ck2ui_AbiVersion()` returns 1; `Ck2ui_GetApi()` returns the process-wide
`const Ck2UiApi*` table. `Ck2UiApi` is 216 bytes in ABI 1: `SetOrigin` is appended
last at offset 208, so a host checks `abiVersion` and `structSize` before using it.
The table is append-only within an ABI version; appended members grow `structSize`,
and a shorter table is refused by the host.

Host context and notifications:

| Member | Seam |
| --- | --- |
| `Availability`, `LastError`, `Phase`, `DevToolsEnabled` | Host status mirrors of `IUiBackend`. |
| `ClientArea` | Last backbuffer size; `(0, 0)` before attached. |
| `SetCallbacks` | Copies `Ck2UiCallbacks` and returns `user` plus callbacks for availability, client area, view shown/ready/message/closed/failed, keyboard capture and geometry. |
| `ViewCreate`, `ViewConfigure`, `ViewDestroy` | Allocate an opaque `Ck2UiView`, send its effective `Ck2UiViewConfig`, and release it. |
| `ViewShow`, `ViewHide`, `ViewClose`, `ViewReload`, `ViewNavigate` | View lifecycle (`Close` releases the document, registration remains until `ViewDestroy`). |
| `ViewSetRect`, `ViewMoveTo`, `ViewResize`, `ViewSetAnchors` | Geometry and anchor updates. |
| `ViewFocus`, `ViewReleaseKeyboard` | Active view and keyboard capture requests. |
| `ViewSend` | Bridge message (`type`, JSON payload). |
| `ViewSetAudioEnabled`, `SetAudio`, `AllowRemoteOrigin`, `ViewOpenDevTools` | Per-view and per-mod audio, remote origins and developer tools. |
| `SetOrigin` | Host listener origin (`http://127.0.0.1:<port>`), borrowed for the call; views navigate under `origin + "/ui/<mod>/"` and bridge checks use it. |

Callbacks run on the game thread and must return promptly without blocking. The
host does not call back into the table from inside a callback; it may queue the
work and call the API after the callback returns, so a plugin may hold its internal
lock while invoking a callback without deadlocking. Geometry notifications carry
`source` with `Player`/`Explicit` distinct from `Bounceoff`/`Clamp` so the managed
model only re-derives anchor margins for explicit and player updates. `document` is
the host document generation; zero means the notification is not tied to a
document.

The stub backend in this change reports `Availability = Unavailable`, an empty
`ClientArea`, `Phase = Unknown`, devtools disabled and a non-empty `LastError`.
`SetCallbacks` accepts a valid current callback struct; `SetOrigin` accepts an exact
loopback `http://127.0.0.1:<port>` origin and refuses malformed or non-loopback
values; every view or mod command returns `0` (refusal, no state change),
`ViewCreate` clears its out handle, and `ViewDestroy` is a no-op. No callbacks fire.
Callback and origin state is mutex-protected because the table accepts calls from
any thread. Browser, capture, compositing and input work fills the same append-only
table; adding a member appends after `SetOrigin` and grows `structSize`.

## Test

`ck2se build` builds `CK2UI.dll` and copies it to `build/bin/<Config>/tests/abi/CK2UI.dll`
for the plugin ABI harness. `ck2se test` runs `ck2ui_plugin_test` (loads the DLL,
checks `Ck2sePlugin_Version` is data, exercises load refusals/readiness, the ABI
stub table including `SetOrigin` validation, and the 216-byte table layout) and the
shared plugin ABI check.
