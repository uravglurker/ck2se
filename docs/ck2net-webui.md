# CK2NET web UI API

CK2NET can host mod-shipped web user interfaces inside the game: transparent, shaped panels drawn as
part of the game frame, with pointer and keyboard input routed between the game and the page. A mod
ships a static web app under its own `<mod>\ui\` folder and controls it from C# through `net.Ui`.
The host renders the page off-screen and composites the result into the game's backbuffer each
frame, so the UI works in exclusive fullscreen, borderless and windowed modes and is part of
screenshots.

This document is the accepted API contract for the CK2NET web UI. It defines the mod-facing
contract, runtime rules and examples. Section 10 records the design decisions behind the contract
and marks the items that still need live validation.

Related documents: [ck2net.md](ck2net.md) (the C# mod API), [ck2net-http.md](ck2net-http.md) (the
local HTTP API and `/game/*` routes), [ABI.md](ABI.md) (native host table, maintainers only).

## 1. Overview and concepts

### Requirements

| Requirement | Meaning |
| --- | --- |
| In-engine draw | The UI is drawn into the game frame at Present. No separate OS window overlays the game. |
| All screen modes | Exclusive fullscreen, borderless and windowed all show the same UI. |
| Supported systems | Windows 10 version 2004 or later x64, or Windows 11, with the WebView2 Runtime installed (built into Windows 11). WebView2 itself supports Windows 10 1709 and later; the 2004 floor comes from the Windows.Graphics.Capture path used for in-engine capture, not from WebView2. |
| Mod-shipped apps | A mod ships static HTML, CSS, JavaScript and assets in `<mod>\ui\`. Any build toolchain that outputs static files can be used. |
| Mod assets and data | A page can load mod web assets, game and mod images, audio, mod web fonts, and read game/mod data through same-origin host routes. Game bitmap fonts are covered in Section 3. |
| Localhost-only serving | Assets and app data are served only on loopback `127.0.0.1:<port>` (`1066` by default), same-origin with `/game/*`. No listening on non-loopback interfaces. |
| Mod control in C# | Registration, visibility, geometry, placement, anchors, input policy, z-order and messages are controlled through `Ck2Net.Api`. |
| Placement and resolution | `UiApi.ClientArea` reports the logical client size (backbuffer pixels / game UI scale); `UiApi.Layout` helpers compute bars, drawers, centered, anchored and fractional rects; opt-in view anchors and `ClientAreaChanged` keep layouts correct on resolution or UI scale changes. |
| Graceful absence | If the host browser runtime is unavailable, the game still runs; views report failure and log one line each. |

### Concepts

| Concept | Meaning |
| --- | --- |
| View | One registered web page: an independent DOM and JavaScript realm with its own rectangle, input policy and z-order. Every UI element is a view. |
| Window | A convention for a view with `Movable`, `Resizable` and/or `Tossable` enabled. The host handles pointer drag, resize and toss according to those properties; the page or mod draws its own buttons and controls. |
| Widget | A small view, usually click-through or draggable/tossable, drawn over the game (for example an overlay badge). |
| HUD element | A fixed, pinned view positioned against the game framebuffer (for example a top bar). |
| Interactive view | A view with `ClickThrough = false`: it can receive pointer input, become active, suppress game tooltips and, when `KeyboardCapture = true`, own keyboard capture. |
| Passive view | A view with `ClickThrough = true`: drawn only. Pointer and keyboard input pass through it as if it were not there, and it can never own keyboard capture. |
| Active view | At most one view globally. Set by a pointer press on an interactive view, `Focus()`, `ck2ui.focus()`, or the start of keyboard capture in a view. Cleared by `blur()`, hiding/closing the active view, or a pointer press outside every interactive view. |
| Layer / z-order | Every view sits in one of three bands: hardcoded bottom, auto, hardcoded top. See Section 5. |
| Bounceoff | A view property that reserves its rectangle: other views that overlap it are pushed out of its space. |
| Keyboard capture | Exclusive ownership of keyboard input by one view while an editable or control element in that view is focused. While captured, the game sees no key input. |
| Assets | Mod web files under `<mod>\ui\`, plus game and active-mod images, audio, data and mod web fonts served by host routes (Section 3). |
| Client area / placement | `UiApi.ClientArea` (client size in game UI units) and `UiApi.Layout` (`UiLayout`) compute rectangles; opt-in `HorizontalAnchor`/`VerticalAnchor` re-lay out views when the client area changes (Section 4). |
| Bridge | The `window.ck2ui` JavaScript object injected into each local view document: lifecycle, focus, geometry and message calls between the page and C#. |
| Lifetime | The span from registering a view in `Configure`, through page load, show/hide, navigation, close and failure recovery, to mod or host teardown. |

### Goals and non-goals

Goals:

- Let a mod ship a modern static web app (React, Vue, Svelte, plain HTML/CSS/JS) and render it
  in-engine over the game with per-pixel alpha and arbitrary CSS shapes.
- Give mods full control of layout, visibility, z-order, input policy and messages from C# during
  `Configure` and at runtime, with a documented end-to-end workflow (Section 2).
- Give pages same-origin access to mod HTTP routes and to game/mod images, audio, data and mod
  web fonts.
- Keep the game playable: pointer input is routed to the topmost interactive view, keys belong to
  at most one editable-focused view, and everything else stays with the game.

Non-goals:

- Replacing CK2's own GUI system or `.gui` scripting; CK2NET web views are an additional mod surface.
- Loading remote web applications or acting as a general-purpose browser.
- Letting page JavaScript call native code or access the filesystem directly. Page JavaScript can
  call the public same-origin HTTP routes (mod routes and `/game/*` routes), so game state changes
  happen through the mod's C# code or through those public HTTP routes.
- Providing automatic pausing, game-state synchronization or a fixed widget/theme library. Pausing
  and game behavior remain mod policy.
- Sharing one view or DOM between mods. Each mod owns its own views and ids.

## 2. Mod author workflow

There are five steps from an idea to a working web view. The same loop is shown as one complete
mod below.

| Step | What the mod author does |
| --- | --- |
| 1. Add mod endpoints | Register data/action routes with `net.HttpApi` in `Configure` (see [ck2net-http.md](ck2net-http.md)). |
| 2. Build the app externally | Use any TS/React/static toolchain and copy its output into `<mod>\ui\`, with the entry page at `<mod>\ui\index.html` (or a subfolder such as `<mod>\ui\panel\index.html`). Relative asset URLs resolve under `/ui/<mod>/...`. |
| 3. Serve the page | The host serves `<mod>\ui\` automatically at `http://127.0.0.1:<port>/ui/<mod>/...`. No page-serving endpoint is needed. |
| 4. Show the view when required | Register the view with `net.Ui.View(...)` and call `Show()` from a mod effect or event. |
| 5. Use the 1066 API from the page | The page calls mod routes (for example `/hearth/greeting`) and built-in `/game/*` routes (for example `/game/status`) with `fetch`, and loads assets from `/game/assets/...`. |

### Complete quickstart

C# mod (`hearth`):

```csharp
using Ck2Net.Api;

[Ck2NetMod("hearth")]
public sealed class HearthMod : Ck2NetMod
{
    private UiView _panel = null!;

    public override void Configure(ICk2Net net)
    {
        // Step 1: mod HTTP endpoints (handlers run on HTTP threads; use request.OnGameThread
        // for engine state). This one serves plain mod data to the page.
        net.HttpApi.MapGet("/hearth/greeting", request =>
            HttpResult.Ok(new { text = "Welcome from the mod route", at = "hearth" }));

        // Steps 2-4: the built app lives under <mod>\ui\; register and control the view.
        _panel = net.Ui.View("panel", view =>
        {
            view.Source = "index.html";                 // served at /ui/hearth/index.html
            view.Rect = net.Ui.Layout.Center(420, 260);
            view.ZMode = UiZMode.Auto;
            view.Movable = true;
            view.Draggable = true;
            view.KeyboardCapture = false;
        });

        // Show when script calls effect hearth_open_panel; hide with hearth_close_panel.
        net.Effect("open_panel", (Character me) => _panel.Show());
        net.Effect("close_panel", (Character me) => _panel.Hide());
    }
}
```

Built page (`<mod>\ui\index.html`, after step 2 copies the static build output there):

```html
<!DOCTYPE html>
<html>
<head>
  <meta charset="utf-8">
  <title>Hearth panel</title>
  <style>
    html, body { margin: 0; height: 100%; background: transparent; font: 13px sans-serif; color: #fff; }
    .panel { box-sizing: border-box; height: 100%; padding: 12px; border-radius: 10px;
             background: rgba(18, 22, 32, 0.92); }
  </style>
</head>
<body>
  <div class="panel">
    <h3>Hearth</h3>
    <p id="mod-line">Loading mod data...</p>
    <p id="game-line">Loading game status...</p>
    <img id="icon" alt="" style="width: 48px; height: 48px">
    <button id="click">Play click</button>
    <audio id="click-sound" src="/game/assets/sound/click_01.wav" preload="none"></audio>
  </div>
<script>
  // Step 5: same-origin calls to a mod route and a built-in /game/* route.
  fetch("/hearth/greeting").then(r => r.json()).then(d => {
    document.getElementById("mod-line").textContent = d.text;
  });
  fetch("/game/status").then(r => r.json()).then(d => {
    document.getElementById("game-line").textContent = "Phase: " + (d.phase || "unknown");
  });

  // Mod web assets and game assets use the same origin.
  document.getElementById("icon").src = "/game/assets/gfx/interface/minishield.dds";

  // Audio starts only after a user gesture in this view.
  document.getElementById("click").addEventListener("click", function () {
    document.getElementById("click-sound").play();
  });
  window.ck2ui.ready();
</script>
</body>
</html>
```

Build and deploy notes:

- A route that changes game state from `request.OnGameThread` work resolves the character with `Characters.ById(id)`
  (no body context needed) and wraps calls that use an evaluation context (`FireEvent`, `Check`/`Do`, scope
  navigation, event targets) in `character.InScope(() => ...)`. See [ck2net.md](ck2net.md#running-outside-a-body).
  Reading a holder pointer from `Title.Get(titleId).Holder` still works as a global read but is no longer the way to
  reach a character's scope from a route.
- Build the web app externally, then copy its output so the entry file is `<mod>\ui\index.html`
  (or a subfolder such as `<mod>\ui\panel\index.html` and `Source = "panel/index.html"`). Use
  relative asset URLs (`./assets/app.js`) or absolute `/ui/<mod>/assets/app.js` URLs; both resolve
  from the page's served location.
- With the CK2NET mod template, put the static app under the project's `ui\` folder: `mod.cmd
  deploy` (and `ck2se new-mod --deploy`) copies it to `<ModsRoot>\<id>\ui\` preserving
  subdirectories, and a project with no `ui\` files deploys no `ui` folder. Pick a short mod id
  (`ck2se new-mod <folder> --id <id>`) when the project folder name is long, because the id is
  part of every `/ui/<id>/...` URL and script-key prefix.
- `Source` and `Navigate` accept only paths under the owning mod's `/ui/<mod>/` tree. Serving the
  page from a mod-owned HTTP endpoint instead of the static `/ui/<mod>/` route is not part of this
  contract; the accepted rule is recorded in Section 10 (item 23).
- During development, open `http://127.0.0.1:<port>/ui/<mod>/index.html` in a normal browser while
  the game runs; the same routes and `/game/*` calls work. Include the host-shim script
  `<script src="/game/ui-dev-shim.js"></script>` before the app (or guard calls with
  `if (window.ck2ui)`) for a stub bridge. Section 3 covers the shim and assets in detail.
- Native HTML popup controls do not render in the in-engine frame. WebView2 shows a native `<select>`
  dropdown or a native context menu in a separate popup window outside the view's captured
  composition visual, so CK2UI does not composite it and a native `<select>` appears dead in game.
  Build in-page dropdowns, listboxes and menus from ordinary page elements instead. The host
  disables WebView2's default context menu (`AreDefaultContextMenusEnabled(FALSE)`), so pages that
  want a right-click menu handle the `contextmenu` event themselves.

## 3. Content, assets and serving

### Origin and port

All URLs and bridge origin checks derive from the actual HTTP listener origin:

- `UiApi.Origin` is the listener origin, for example `http://127.0.0.1:1066`.
- `UiApi.BaseUrl` is `Origin + "/ui/<mod id>/"`.
- The default port is `1066`; `CK2NET_HTTP_PORT` (1-65535) overrides it exactly as described in
  [ck2net-http.md](ck2net-http.md). Pages should use relative URLs (`/ui/...`, `/game/...`,
  `/hearth/...`) so they work on any port. The bridge's origin check uses the live origin, not a
  compiled-in port.
- The managed host passes the live origin to CK2UI through `Ck2UiApi::SetOrigin`, appended to the
  flat C ABI (version 1); view sources stay local paths under `/ui/<mod>/` in the ABI and the plugin
  builds the loopback URL from that origin.

### Mod web assets: `/ui/<mod>/...`

A mod's static files live under `<mod>\ui\`. The host serves them read-only:

| Rule | Behaviour |
| --- | --- |
| URL | `GET` or `HEAD` `http://127.0.0.1:<port>/ui/<mod>/<path>` maps to `<mod>\ui\<path>`. |
| Same origin | `/ui/<mod>/...`, `/game/*`, `/game/assets/*` and mod routes share the same origin. |
| Path safety | Paths are normalized and confined to the mod's `ui` directory. `..`, absolute paths, drive letters, alternate separators and encoded traversal are refused with 404. Reparse points/symlinks that leave the directory are refused. |
| Directories | A directory path serves its `index.html` when present; listings are never produced. |
| Content types | Web types (`.html`, `.js`, `.mjs`, `.css`, `.json`, `.svg`, `.png`, `.jpg`, `.jpeg`, `.webp`, `.gif`, `.ico`, `.woff`, `.woff2`, `.ttf`, `.otf`, `.map`, `.wasm`, `.txt`) and audio (`.wav`, `.ogg`, `.mp3`). Unknown extensions are `application/octet-stream`. |
| Active mods only | Only mods loaded by the current session are served. A missing mod or file is 404 and never exposes another mod's files. |
| No writes | No upload or write route exists. |
| Caching | Responses carry `ETag` (`path` + size + mtime) and `Cache-Control: no-cache`, so a rebuilt app is picked up on reload while unchanged files still get 304 responses. |
| Source | `Source` or `Navigate` values are relative paths under the mod's UI root (for example `"index.html"` or `"panel/index.html"`) or an absolute URL equal to `BaseUrl + path`. Other values are refused with one log line. |

### Game and mod content assets: `/game/assets/...`

Pages can load game and active-mod content through the built-in, read-only route
`GET /game/assets/{root}/{path...}`:

| Root | Serves files from | Allowed extensions | Output |
| --- | --- | --- | --- |
| `gfx` | `gfx\` | `.dds`, `.tga`, `.bmp`, `.png`, `.jpg`, `.jpeg`, `.webp`, `.gif` | Browser-safe images (see conversion below). |
| `sound` | `sound\` | `.wav`, `.ogg`, `.mp3` | Original bytes with range support. |
| `music` | `music\` | `.ogg`, `.mp3`, `.wav` | Original bytes with range support. |
| `fonts` | Mod `fonts\` or `gfx\fonts\` in active mods; game install if present | `.ttf`, `.otf`, `.woff`, `.woff2` | Original bytes with font content types. |
| `data` | `localisation\`, `common\`, `history\`, `interface\`, `map\` | `.txt`, `.csv`, `.json`, `.yml`, `.gui` | Text bytes (`text/plain`, `text/csv`, `application/json`, `application/octet-stream` for `.yml`/`.gui` as configured). |

Bitmap game fonts: CK2 3.3.3 has no `fonts\` directory and no scalable webfonts. Its text uses
bitmap `.fnt` descriptors with `.tga`/`.dds` atlases under `gfx\fonts\` (for example
`Arial12.fnt` + `Arial12.tga`, `Mapfont.fnt` + `Mapfont.dds`). Those bitmap fonts are not CSS
webfonts and the `fonts` root does not serve them. Mods should ship any web fonts they need under
`<mod>\ui\` or in a mod `fonts\` folder; converting game bitmap fonts into browser fonts is outside
this contract (Section 10, item 27).

Resolution and rules:

- Lookup checks active mods first (later load order wins, matching the game's override order), then
  the game install. Only active mods and the game install are read; user directories and arbitrary
  paths are never served. The game install root is the running executable's directory; the
  `CK2NET_GAME_DIR` environment override is trusted operator/test configuration that takes
  precedence when set and is never selected by page input.
- `{path}` is resolved under the root and path-checked like `/ui/`: no traversal, drives, alternate
  separators, reparse-point escapes or directory listings. Unknown root or disallowed extension is
  404. Every base path component under an owner root is checked for reparse points before it is
  used.
- Read-only: the game install and mod folders are never written. Converted images are cached under
  the CK2 user directory (`ck2se/cache/assets/`), never inside the game or mod folders.
- `X-Content-Type-Options: nosniff` is set on every response. Content types are fixed by extension,
  never guessed from page input.

Image conversion (project: `gfx`):

| Input | Handling |
| --- | --- |
| `.dds` | Decode DXT1/DXT3/DXT5 and uncompressed ARGB formats; serve as `image/png` with alpha preserved. |
| `.tga`, `.bmp` | Decode 24/32-bit and RLE TGA, uncompressed BMP; serve as `image/png`. |
| `.png`, `.jpg`, `.jpeg`, `.webp`, `.gif` | Serve unchanged with the matching content type. |

- Conversion runs on demand off the game thread, keyed by source owner, path, size, mtime and format.
  Repeated requests hit a disk cache with an in-memory LRU index (128 MiB limit). Limits: 2 concurrent conversions,
  maximum source 32 MiB, maximum decoded image 8192 x 8192 pixels and 64 megapixels. Oversize source
  files (the per-root caps below) are 404 with one deduplicated log line per source; corrupt images
  are 404 with one deduplicated log line per source when conversion runs (M5).
- Composed character portraits in CK2 are built from several portrait layers and definitions rather
  than one image file. The `gfx` route exposes the raw layer textures and `data` exposes the
  definition files; a host-side composed-portrait route is outside this contract (Section 10,
item 21).

Audio and range serving:

- `sound` and `music` responses support single-range `Range: bytes=start-end` requests
  (`206 Partial Content`, `Content-Range`, `Accept-Ranges: bytes`; malformed or unsatisfiable ranges
  are `416`). `HEAD` is supported.
- Success and `304` responses under `/game/assets` send `ETag` (owner identity, path, size and
  mtime) and `Cache-Control: private, max-age=3600`, with `304` on `If-None-Match`.
- Maximum file size is 64 MiB for audio and 32 MiB for images/data/fonts. No directory listings.

### Audio playback policy

| Aspect | Behaviour |
| --- | --- |
| Playback path | Pages use standard HTML `<audio>`/`<video>` or Web Audio against `/ui/...` and `/game/assets/{sound,music}/...`. |
| Autoplay | Audio starts only after the user has interacted with that view at least once (a pointer press or key press inside it). Before that, play requests are blocked by the browser policy and the page is expected to handle the rejected promise. A keyboard-capture start caused by an autofocus is not a user gesture. |
| Hidden and closed views | `Hide()` suspends/mutes audio for that view; `Close()` stops it. `Show()` restores output only while a gesture policy allows. |
| Controls | `UiApi.Audio.SetMuted(bool)` and `SetVolume(0.0-1.0)` control per-mod master mute/volume for this mod's views; other mods have independent `UiAudio` instances. `UiView.AudioEnabled` (default `true`) and `SetAudioEnabled(bool)` enable or mute one view. |
| Feasibility | Whether audio is actually audible from the offscreen/composition host must be validated. If the host cannot output audio, playback stays disabled, one log line explains it, and mods use the native game audio API instead. Output validation is tracked in Section 10 (item 22). |
| Limits | Audio decoding and mixing follow browser defaults; no additional track limit is imposed by CK2NET. |

### Development in a browser

- Open `http://127.0.0.1:<port>/ui/<mod>/index.html` in a normal desktop browser while the game
  runs. Mod routes and `/game/*` routes answer on the same origin, so `fetch` works.
- Load `/game/ui-dev-shim.js` before the app in a browser wrapper (or guard with
  `if (window.ck2ui)`). The shim defines `window.ck2ui` with the same method names as a stub:
  `ready`/`show`/`focus`/`setRect`/`send`/`on` resolve or no-op locally, so layout and data flow can
  be developed without the in-game view.
- `OpenDevTools()` and `ck2ui.openDevTools()` work only when the host developer flag is enabled;
  otherwise they return `false`/do nothing and log once. No remote debugging port is opened by
  default. The flag and shim path are recorded in Section 10 (item 14).

### Local-host trust model

All mods share the one localhost origin `http://127.0.0.1:<port>`. Consequently any page served by
the game can fetch any other active mod's `/ui/<other>/` files and routes, as well as every public
`/game/*` route, with the same origin and no authentication. The host does not isolate mods at the
HTTP layer; trust is local-host trust between installed mods and local processes. Cross-mod access
and page access to `/game/*` routes follow the accepted rules recorded in Section 10 (items 24
and 25).

## 4. C# API surface

The API lives in `Ck2Net.Api` beside `HttpApi` and is reached through `ICk2Net.Ui`. It follows the
existing style: a sealed API object on `ICk2Net`, registration only inside `Configure`, builder
callbacks for configuration, non-blocking methods returning `bool` where a request can be refused,
and one deduplicated log line per refusal.

### Entry points and types

```csharp
namespace Ck2Net.Api
{
    public interface ICk2Net
    {
        // Existing members...
        UiApi Ui { get; }
    }

    public sealed class UiApi
    {
        public string ModId { get; }
        public string Origin { get; }               // e.g. "http://127.0.0.1:1066", live listener port
        public string BaseUrl { get; }              // Origin + "/ui/<mod id>/"
        public UiAvailability Availability { get; }
        public string? LastError { get; }
        public GamePhase Phase { get; }             // reuses the existing GamePhase enum
        public int BridgeVersion { get; }
        public IReadOnlyList<UiView> Views { get; }
        public UiAudio Audio { get; }
        public UiSize ClientArea { get; }            // last known logical client size; Empty before attached
        public UiLayout Layout { get; }              // snapshot bound to ClientArea at read time

        public UiView View(string id, Action<UiView> configure);
        public bool AllowRemoteOrigin(string origin);
        public event Action? AvailabilityChanged;
        public event Action<UiSize>? ClientAreaChanged;
    }

    public sealed class UiAudio
    {
        public bool Muted { get; }
        public double Volume { get; }               // 0.0-1.0
        public void SetMuted(bool muted);
        public void SetVolume(double volume);       // clamped to 0.0-1.0
    }

    public sealed class UiView
    {
        // Identity and configuration. Property setters are accepted only while the configure
        // callback of UiApi.View is running; later writes throw InvalidOperationException.
        public string Id { get; }
        public string Source { get; set; }           // default "index.html"
        public UiRect Rect { get; set; }
        public int MinWidth { get; set; }            // default 32
        public int MinHeight { get; set; }           // default 32
        public int MaxWidth { get; set; }            // default 4096
        public int MaxHeight { get; set; }           // default 4096
        public bool Resizable { get; set; }          // default false
        public bool Movable { get; set; }            // default false
        public bool Draggable { get; set; }          // default false
        public bool Tossable { get; set; }           // default false
        public double Opacity { get; set; }          // default 1.0
        public bool ClickThrough { get; set; }       // default false
        public UiZMode ZMode { get; set; }           // default UiZMode.Auto
        public int Z { get; set; }                   // default 0, used by hardcoded modes
        public bool Bounceoff { get; set; }          // default false
        public bool KeyboardCapture { get; set; }    // default true (ignored when ClickThrough is true)
        public bool Pinned { get; set; }             // default false
        public bool VisibleOnStart { get; set; }     // default false
        public bool AudioEnabled { get; set; }       // default true
        public UiHorizontalAnchor HorizontalAnchor { get; set; } // default None
        public UiVerticalAnchor VerticalAnchor { get; set; }     // default None

        // Event binding. Set only while the configure callback is running; called on the game thread.
        public Action<UiView>? Ready { get; set; }
        public Action<UiView, UiMessage>? Message { get; set; }
        public Action<UiView, UiCloseReason>? Closed { get; set; }
        public Action<UiView, bool>? KeyboardChanged { get; set; }

        // Read-only runtime state
        public UiViewState State { get; }
        public bool Visible { get; }
        public bool IsReady { get; }
        public UiRect CurrentRect { get; }
        public string? LastError { get; }

        // Runtime control (non-blocking; safe from any thread)
        public bool Show();
        public bool Hide();
        public bool Close();
        public bool Reload();
        public bool Navigate(string source);
        public bool SetRect(UiRect rect);
        public bool MoveTo(int x, int y);
        public bool Resize(int width, int height);
        public bool Focus();
        public bool ReleaseKeyboard();
        public bool Send(string type, object? data = null);
        public bool SetAudioEnabled(bool enabled);
        public bool SetAnchors(UiHorizontalAnchor horizontal, UiVerticalAnchor vertical);
        public bool OpenDevTools();
    }

    public readonly struct UiRect
    {
        public static UiRect Empty { get; }   // (0, 0, 0, 0)
        public UiRect(int x, int y, int width, int height);
        public int X { get; }
        public int Y { get; }
        public int Width { get; }
        public int Height { get; }
        public bool IsEmpty { get; }   // Width <= 0 or Height <= 0
    }

    public readonly struct UiSize
    {
        public static UiSize Empty { get; }   // (0, 0)
        public UiSize(int width, int height);
        public int Width { get; }
        public int Height { get; }
        public bool IsEmpty { get; }   // width <= 0 or height <= 0
    }

    public readonly struct UiInsets
    {
        public UiInsets(int all);
        public UiInsets(int left, int top, int right, int bottom);
        public int Left { get; }
        public int Top { get; }
        public int Right { get; }
        public int Bottom { get; }
    }

    public enum UiAnchor
    {
        TopLeft, Top, TopRight, CenterLeft, Center, CenterRight,
        BottomLeft, Bottom, BottomRight
    }

    public enum UiHorizontalAnchor { None, Left, Right, Stretch, Center }
    public enum UiVerticalAnchor { None, Top, Bottom, Stretch, Center }

    public sealed class UiLayout
    {
        public UiSize ClientArea { get; }
        public static UiLayout For(UiSize clientArea);

        public UiRect Fill(int margin = 0);
        public UiRect Fill(UiInsets insets);
        public UiRect TopBar(int height, int margin = 0);
        public UiRect BottomBar(int height, int margin = 0);
        public UiRect LeftDrawer(int width, int margin = 0);
        public UiRect RightDrawer(int width, int margin = 0);
        public UiRect Center(int width, int height, int offsetX = 0, int offsetY = 0);
        public UiRect Center(UiSize size, int offsetX = 0, int offsetY = 0);
        public UiRect Anchored(UiAnchor anchor, int width, int height, int margin = 0);
        public UiRect Anchored(UiAnchor anchor, int width, int height, UiInsets margin);
        public UiRect Fraction(double left, double top, double width, double height);
        public UiRect Percent(double left, double top, double width, double height);
        public UiRect Clamp(UiRect rect, int margin = 0);
        public UiRect Clamp(UiRect rect, UiInsets insets);
    }

    public sealed class UiMessage
    {
        public string Type { get; }
        public string Json { get; }   // JSON value sent by the page; "null" when none
    }

    public enum UiZMode { Auto, HardcodedTop, HardcodedBottom }
    public enum UiViewState
    {
        Registered, Loading, Shown, Hidden, Closed, RuntimeFailed, RegistrationFailed
    }
    public enum UiAvailability { Starting, Available, Unavailable }
    public enum UiCloseReason { ModRequest, PageRequest, HostShutdown, Failed }
}
```

`GamePhase` is the existing enum used by the game status surface (`Unknown`, `Launcher`,
`MainMenu`, `InGame`), public in `Ck2Net.Api`, so `UiApi.Phase` does not add a duplicate enum. `UiAudio` affects all views of its owning mod and tolerates calls from any
thread; each mod has an independent instance and the other mods' audio controls do not affect
this mod's views.

### Client area, placement helpers and resolution

**Client area.** `UiApi.ClientArea` is the game's current client size in game UI units (logical
pixels: the backbuffer size divided by the game's live `gui_scale`), the same coordinate space as
`UiRect` and `SetRect`. Page CSS pixels are the same logical unit: the WebView2 rasterization
scale and the view's physical backbuffer size follow the game's live `gui_scale`, which
`enginefixes` drives from the display DPI (`high_dpi`/`auto_scale`/`dpi_scale_percent`), so text
is crisp and the window matches the game UI at any DPI scale. `UiSize.Empty` is `(0, 0)` and
`UiRect.Empty` is `(0, 0, 0, 0)`; `IsEmpty` is true when either dimension is `<= 0`.

- While the UI plugin is loaded it reports the backbuffer description as soon as it attaches
  (before mods run `Configure`), so `ClientArea` is valid at `Configure` in a normal run. If the
  plugin is not loaded (for example `Availability` is `Unavailable` because the plugin DLL is
  missing), `ClientArea` is `UiSize.Empty` (0 x 0). A browser runtime that is missing while the
  plugin is loaded still leaves the client area readable.
- Every change of backbuffer size (resolution change, window resize, device reset) or of the
  game's live `gui_scale` (display DPI change, monitor move, `enginefixes` scale change) updates
  `ClientArea` before any layout is recomputed. `ClientAreaChanged` fires on the game thread with
  the new `UiSize` when the value first becomes known and on every later change; it does not fire
  when the size is unchanged. It fires after automatic anchor layout has been applied (below), so
  handlers reading `CurrentRect` see the re-laid rects and may call helpers with the new area.
- Client area reads are thread-safe snapshots; event handlers and layout changes run on the game
  thread.

**Placement helpers.** `UiLayout` is a pure, side-effect-free rectangle calculator. `UiApi.Layout`
returns a snapshot bound to `ClientArea` at the moment the property is read; re-read it after a
resolution change or call `UiLayout.For(uiSize)` for an explicit size (useful for tests and
precomputed defaults). A cached `UiLayout` keeps its old size. When `ClientArea` is empty, when a
helper's margin/inset box leaves no positive available width or height, or when the requested
width or height is zero or negative (after clamping), the helper returns `UiRect.Empty`; helpers
never throw and never log.

All results are clamped to the client area. Negative sizes and margins are treated as 0 before
the formulas. Integer division is mathematical floor division (`floor(value / 2)`), so a center
with an odd remainder puts the extra pixel on the right/bottom. Fractional rounding uses round
half away from zero. For every formula below, `l,t,r,b` are the helper's effective margins/insets
(each >= 0), and the helper first checks the available box `aw = W - l - r`, `ah = H - t - b`: if
`aw <= 0` or `ah <= 0` it returns `UiRect.Empty`. Successful results always have `w <= W`, `h <= H`,
`0 <= x <= W - w` and `0 <= y <= H - h`.

| Helper | Formula / meaning |
| --- | --- |
| `Fill(margin = 0)` | `l = t = r = b = max(0, margin)`; after the `aw`/`ah` check, `x = l`, `y = t`, `w = aw`, `h = ah`. |
| `Fill(insets)` | Each inset clamped to >= 0; after the `aw`/`ah` check, `x = l`, `y = t`, `w = aw`, `h = ah`. |
| `TopBar(height, margin = 0)` | `l = r = t = b = m = max(0, margin)`; after the `aw`/`ah` check, `h = clamp(height, 0, ah)`; if `h <= 0` return Empty; `x = m`, `y = m`, `w = aw`. |
| `BottomBar(height, margin = 0)` | Same margins and `h`/`w` as `TopBar`; if `h <= 0` return Empty; `x = m`, `w = aw`, `y = H - m - h`. |
| `LeftDrawer(width, margin = 0)` | Same margins and `aw`/`ah` as `TopBar`; `w = clamp(width, 0, aw)`; if `w <= 0` return Empty; `x = m`, `y = m`, `h = ah`. |
| `RightDrawer(width, margin = 0)` | Same margins and `w`/`h` as `LeftDrawer`; if `w <= 0` return Empty; `x = W - m - w`, `y = m`, `h = ah`. |
| `Center(width, height, offsetX = 0, offsetY = 0)` | `w = clamp(width, 0, W)`, `h = clamp(height, 0, H)`; if `w <= 0` or `h <= 0` return Empty; `x = clamp(floor((W - w) / 2) + offsetX, 0, W - w)`, `y = clamp(floor((H - h) / 2) + offsetY, 0, H - h)`. Offsets move the result until it reaches the client edge. `Center(UiSize, offsetX, offsetY)` is the same. |
| `Anchored(anchor, width, height, margin)` | Uses side margins `l,t,r,b` (all equal to `margin`, or the four `UiInsets` fields, each >= 0); checks `aw > 0`, `ah > 0` first as above. `w = clamp(width, 0, aw)`, `h = clamp(height, 0, ah)`; if `w <= 0` or `h <= 0` return Empty. Horizontal position from `anchor`: left column `l`; center column `l + floor((aw - w) / 2)`; right column `W - r - w`. Vertical position from `anchor`: top row `t`; middle row `t + floor((ah - h) / 2)`; bottom row `H - b - h`. |
| `Fraction(left, top, width, height)` | Fractions are clamped to `[0, 1]`. Using `round(x)` half away from zero: `x0 = round(W * left)`, `x1 = round(W * (left + width))`, `y0 = round(H * top)`, `y1 = round(H * (top + height))`, all clamped to `[0, W]`/`[0, H]`; `w = max(0, x1 - x0)`, `h = max(0, y1 - y0)`; if `w <= 0` or `h <= 0` return Empty, else `(x0, y0, w, h)`. Adjacent fractions share an edge with no gap. |
| `Percent(left, top, width, height)` | `Fraction(left / 100.0, top / 100.0, width / 100.0, height / 100.0)`. |
| `Clamp(rect, margin)` / `Clamp(rect, insets)` | Checks `aw > 0`, `ah > 0` first as above (returns Empty when margins/insets consume the area). `ax = l`, `ay = t`, `rw = clamp(rect.Width, 0, aw)`, `rh = clamp(rect.Height, 0, ah)`; if `rw <= 0` or `rh <= 0` return Empty; `rx = clamp(rect.X, ax, ax + aw - rw)`, `ry = clamp(rect.Y, ay, ay + ah - rh)`. |

Examples: on a 1920 x 1080 client area `Layout.TopBar(44, 8)` is `(8, 8, 1904, 44)`;
`Layout.LeftDrawer(300, 16)` is `(16, 16, 300, 1048)`; `Layout.Center(300, 190)` is
`(810, 445, 300, 190)`. On an odd width the center rounds down (extra pixel right/bottom).

**Declarative view anchors.** `UiView.HorizontalAnchor` and `UiView.VerticalAnchor` opt a view
into automatic re-layout when the client area changes. Both default to `None` (existing manual
geometry: rect changes only by mod/player actions and clamping). Each axis is independent:

| Anchor | Rule on a client-area change (new width `W'`) |
| --- | --- |
| `None` | Axis keeps its current position/size; only the normal client clamp applies. |
| `Left` / `Right` / `Top` / `Bottom` | Fixed size; the distance from the anchored edge captured as its margin stays fixed (`x = leftMargin` or `x = W' - rightMargin - width`, and likewise vertically). |
| `Stretch` | Opposite edges stretch: `width' = max(0, W' - leftMargin - rightMargin)`, `x = leftMargin` (and likewise vertically). |
| `Center` | Fixed size recentered on that axis: `x = floor((W' - width) / 2)`, `y = floor((H' - height) / 2)`. |

- **Margin capture.** Margins come from the view's explicit rect: a non-empty `Rect` assigned in
  the configure callback, or the rect from a later accepted geometry update (`SetRect`, `MoveTo`,
  `Resize`, player drag/resize). `leftMargin = max(0, X)`, `rightMargin = max(0, W - X - Width)`,
  `topMargin = max(0, Y)`, `bottomMargin = max(0, H - Y - Height)`. `Center` stores no margin.
  The default 320 x 240 rect never seeds anchors: a view whose `Rect` assignment was ignored as
  empty (or that never assigned a rect) waits for the first accepted non-empty geometry update
  before capturing margins. Calling `SetAnchors` at runtime always captures from the current rect
  instead. If the client area is not known yet, capture and first layout wait for the first known
  `ClientArea`. Mods whose helper returned `UiRect.Empty` at `Configure` can react to
  `AvailabilityChanged` or `ClientAreaChanged` and call `SetRect` with a non-empty rect, which
  seeds the anchors.
- **Explicit geometry updates.** `SetRect`, `MoveTo`, `Resize` and player drag/resize still work
  on anchored views: they set the current requested rect and re-derive the anchor margins for the
  anchored axes from that requested rect (subject to the normal min/max bounds). On an axis
  anchored `Center`, an explicit move changes the current position, but the view recenters on the
  next client-area change because no margin is stored on that axis. Anchors never change band,
  z-order, `Pinned`, `ClickThrough`, input or keyboard rules.
- **Bounds and bounceoff order.** On a client-area change the host computes each anchored view's
  requested rect (size clamped to `MinWidth..MaxWidth` / `MinHeight..MaxHeight`, then size and
  position clamped to the client area), then runs the bounceoff solver (Section 5) over visible
  views, then clamps the result and updates `CurrentRect`. Anchor layout precedes bounceoff; a
  bounceoff push is not accumulated into anchor margins, so the next client-area change starts
  again from the captured margins. A hidden view's anchored rect is computed and clamped when
  hidden but bounceoff only involves visible views; `Show()` resolves it against current
  obstacles as usual.
- **Persistence.** Geometry persistence (Section 5) applies only when both anchors are `None`.
  Anchored views ignore and do not write `ck2se/cache/ui/<mod>.json`; their geometry is code-defined by
  the anchors and margins. `SetAnchors(None, None)` makes the current rect ordinary and eligible
  for persistence from then on. Bounceoff pushes and player drags on anchored views persist only
  after anchors are disabled.
- **Automatic layout and the event workflow.** Automatic re-layout runs before
  `ClientAreaChanged`, so mods using `HorizontalAnchor`/`VerticalAnchor` need no event handler.
  Mods with custom layout read `UiApi.Layout` (or `ClientArea`) in `ClientAreaChanged` and call
  `SetRect`; because runtime methods queue, the new rect applies on the next update. Use
  `SetRect(net.Ui.Layout.Center(...))` inside the handler, or precompute via
  `UiLayout.For(newSize)`.
- If the plugin was not loaded at `Configure`, helper calls return `UiRect.Empty` and assigning
  it to `Rect` keeps the view's default/current rect; mods can react to `AvailabilityChanged`
  (plugin present or runtime becoming ready) or `ClientAreaChanged` and call `SetRect` with a
  computed rect once the client area is known.

### Registration in Configure

```csharp
[Ck2NetMod("hearth")]
public sealed class HearthMod : Ck2NetMod
{
    public override void Configure(ICk2Net net)
    {
        net.Ui.AllowRemoteOrigin("https://cdn.example.com"); // optional

        UiView bar = net.Ui.View("topbar", view =>
        {
            view.Source = "hud/topbar.html";
            view.Rect = net.Ui.Layout.TopBar(44, 8);
            view.HorizontalAnchor = UiHorizontalAnchor.Stretch;
            view.VerticalAnchor = UiVerticalAnchor.Top;
            view.ZMode = UiZMode.HardcodedTop;
            view.Z = 100;
            view.Pinned = true;
            view.KeyboardCapture = false;
            view.VisibleOnStart = true;
        });
    }
}
```

| Rule | Behaviour |
| --- | --- |
| Where | `UiApi.View` and `UiApi.AllowRemoteOrigin` are accepted only while a mod's `Configure` is running. Calls elsewhere log one refusal line and return a failed result. |
| Id | Lower-case ASCII identifier: `a`-`z`, `0`-`9`, `_`, 1 to 48 characters. Scoped to the owning mod; `hearth/topbar` is the host name. |
| Duplicate id | Refused. The first registration wins; the second logs one line, does not run its configure callback and returns a handle in `RegistrationFailed` state. |
| Invalid configuration | An out-of-range value is clamped and logged once. A callback exception is logged once and the view is registered in `RegistrationFailed` state; `Configure` continues. |
| Append-only | There is no unregister. `Close()` releases the native document; the registration remains for the life of the process. |
| Order | Registration order is the initial auto-band order and the `createSeq` tie-break within bands. |
| Lazy creation | Registration creates no page. The page is created on the first accepted `Show()` (or `VisibleOnStart`) once the UI runtime is available. |
| Configure timing | `Configure` runs after the script registry handshake. Views can be registered and shown only after that point; `VisibleOnStart` views are shown automatically when both the view is registered and `Availability` is `Available`. |
| Callbacks | `Ready`, `Message`, `Closed` and `KeyboardChanged` are invoked on the game thread. Keep them short; never block waiting on another UI call or an HTTP handler. |
| Remote origins | `AllowRemoteOrigin` accepts an exact `https` origin (scheme, host, optional port; no path, query, wildcard or trailing slash), max 8 per mod. Malformed or non-`https` values are refused with one log line and return `false`; duplicates return `true` without effect. Allowed origins apply only to resources and frames below the top-level local document; top-level navigation and the bridge stay local. |

### View properties

Configuration properties are written only inside the `configure` callback. After `Configure`
returns, the setters throw `InvalidOperationException`; use the runtime methods instead.
Out-of-range configuration values are clamped and logged once.

| Property | Default | Meaning |
| --- | --- | --- |
| `Source` | `"index.html"` | Local page under `<mod>\ui\`. |
| `Rect` | explicit non-empty rect for anchors; otherwise centered, 320 x 240 | Position and size in game UI units (logical pixels: one CSS pixel in the page). The physical backbuffer size is the logical rect multiplied by the game's live `gui_scale` (the game's own UI scale, including `enginefixes`' DPI-derived scale). `X`/`Y` are the top-left corner. Clamped to the game client area on show. Set from `UiApi.Layout` helpers for common placements. Assigning `UiRect.Empty` (or any rect with `Width <= 0` or `Height <= 0`) is ignored with no log and keeps the default/current rect; an ignored empty assignment does not seed anchors (Section 4). |
| `HorizontalAnchor`, `VerticalAnchor` | `None` | Opt-in declarative re-layout on client-area change: `None`, `Left`/`Right`/`Stretch`/`Center` horizontally and `None`/`Top`/`Bottom`/`Stretch`/`Center` vertically. Margins are captured from an explicit non-empty `Rect` (the default rect never seeds anchors); anchored views bypass geometry persistence. See "Client area, placement helpers and resolution". |
| `MinWidth`, `MinHeight`, `MaxWidth`, `MaxHeight` | 32, 32, 4096, 4096 | Allowed geometry range for mod updates and player resize. |
| `Resizable` | `false` | The player may resize by dragging view edges/corners within min/max bounds. Ignored for player input when `ClickThrough` or `Pinned` is true. |
| `Movable` | `false` | The player may move the view by dragging a drag region. |
| `Draggable` | `false` | The whole view surface acts as a drag region when the press is not handled by an interactive page element. Enabling it also enables `Movable` for drag purposes. |
| Tossable | `false` | Releasing a drag imparts velocity: the view glides and decelerates, bounces off game client edges, and stops or slides along bounceoff obstacles (Section 5). Enabling it also enables `Draggable` and `Movable`. |
| `Opacity` | `1.0` | Host opacity multiplier `0.0`-`1.0` applied to the page's own per-pixel alpha. |
| `ClickThrough` | `false` | `true` makes the view passive: pointer input passes through, it cannot become active, never suppresses tooltips and can never own keyboard capture (any `KeyboardCapture` setting is ignored). `Movable`, `Draggable`, `Resizable` and `Tossable` have no player effect on a passive view; only mod geometry calls move or resize it. |
| `ZMode` | `Auto` | `Auto`, `HardcodedTop` or `HardcodedBottom`. See Section 5. |
| `Z` | `0` | Order within a hardcoded band; higher is above lower. Ignored in `Auto`. |
| `Bounceoff` | `false` | Reserves the view's rectangle; other views are pushed out of it. See Section 5. |
| `KeyboardCapture` | `true` | Opt-out for keyboard capture. When `false`, the view never takes keyboard focus or keys and focusable controls do not open the keyboard gate. Pointer interaction is unaffected. Ignored when `ClickThrough` is `true`. |
| `Pinned` | `false` | Mod-set flag. Within its band, pinned views sort above non-pinned views; the host does not start player drag, resize or toss on a pinned view. No automatic close control exists; see Section 5 and Section 10. |
| `VisibleOnStart` | `false` | `Show()` is queued as soon as the view is registered and the runtime is available. |
| `AudioEnabled` | `true` | Whether the view may output audio. Toggled at runtime with `SetAudioEnabled(bool)`. |

### Runtime methods

All runtime methods are non-blocking, return `false` when refused (with one deduplicated log line
unless the method row says otherwise), and are safe to call from any thread. They never wait for
the browser. `true` means the request was accepted, not that the browser finished it.

| Method | Meaning |
| --- | --- |
| `Show()` | Shows the view. Creates the page for `Registered`, `Closed` or `RuntimeFailed` states (`RuntimeFailed` is retried, clearing `LastError`); shows an existing hidden page directly. Rejected (`false`) for `RegistrationFailed`, while `Availability != Available`, or when a resource limit is reached. `VisibleOnStart` uses the same path without returning a result. |
| `Hide()` | Hides the view; keeps the document alive and warm. Releases keyboard capture and tooltip suppression. |
| `Close()` | Hides the view and releases its native document. `Closed` fires with `ModRequest`; a later `Show()` loads `Source` (or the last successful `Navigate` target) again. |
| `Reload()` | Reloads the current document in place. Requires a live document (`Shown` or `Hidden`); otherwise returns `false`. Page state resets; `Ready` fires again. |
| `Navigate(string source)` | Validates and loads another local source in the live document. Requires `Shown` or `Hidden`; otherwise returns `false`. `Ready` fires again. |
| `SetRect(UiRect)`, `MoveTo(x, y)`, `Resize(w, h)` | Queues a geometry change, clamped to bounds and the client area, then resolved against bounceoff. `SetRect` with an empty rect (`Width <= 0` or `Height <= 0`) returns `false` and does nothing (no queue, no log). `Resize` with `width <= 0` or `height <= 0` returns `false` and does nothing (no queue, no log). `MoveTo` has no empty-rect case; `x`/`y` are stored and clamped when applied. While `ClientArea` is empty (plugin not loaded), accepted non-empty updates are stored as the requested rect and clamped/applied when the client area becomes known. On an anchored view the requested rect also re-derives the anchor margins for anchored axes (automatic re-layout still wins on the next client-area change). |
| `SetAnchors(horizontal, vertical)` | Enables, changes or disables declarative anchors at runtime, capturing margins from the current rect. Returns `false` only for a `RegistrationFailed` view (no other refusal; there is no anchor limit); accepted in `Registered`, `Loading`, `Shown`, `Hidden`, `Closed` and `RuntimeFailed` states and applied on the next layout/show (a `RuntimeFailed` view uses the anchors when a later `Show()` retries). `SetAnchors(None, None)` keeps the current rect and re-enables normal geometry persistence. |
| `Focus()` | Makes the view the active view and bumps it if it is `Auto`; sends the page a `focus` event. Ignored for `ClickThrough` views. Does not by itself capture the keyboard. |
| `ReleaseKeyboard()` | Releases keyboard capture if this view owns it and blurs the focused editable element. No-op otherwise. |
| `Send(string type, object? data = null)` | Sends a bridge message to the page, serialized as JSON. Refused when there is no live document (never shown, `Closed`, `RuntimeFailed` after document release, `RegistrationFailed`) or the payload exceeds the size limit. Messages for a hidden but live view are queued per the bridge rules. |
| `SetAudioEnabled(bool)` | Enables or mutes audio for this view. |
| `OpenDevTools()` | Opens developer tools for the view only when the host developer flag is enabled; otherwise returns `false` and logs once. |

### State machine, events and lifecycle rules

| State | Meaning |
| --- | --- |
| `Registered` | Accepted in `Configure`; no page created yet. `Show()` allowed. |
| `Loading` | Page is being created/loaded; no frame shown yet. `Show()` is a no-op accepted; `Hide()` moves to `Hidden` (load continues in the background, page stays live). |
| `Shown` | Page presented and visible. |
| `Hidden` | Document is live but not visible and not presenting frames. `Show()` returns to `Shown` without reloading. |
| `Closed` | No document; the page was released by `Close()` (including closing after `RuntimeFailed`). A failure itself enters `RuntimeFailed`, not `Closed`. `Show()` creates a fresh document. |
| `RuntimeFailed` | Page load failed, navigation failed or the browser crashed; the document is gone, `LastError` is set, `Closed` fires with `Failed`. An explicit `Show()` clears the error and retries. |
| `RegistrationFailed` | Permanent: invalid configuration, duplicate id or limit exceeded. `Show()`, `Hide()`, `Reload()`, `Navigate()` return `false` for the lifetime of the process; `LastError` explains why. |

- From `Registered`, `Closed` or `RuntimeFailed`, `Show()` moves to `Loading` and then to `Shown`
  when the first frame is presented.
- A page that never calls `ck2ui.ready()` still becomes visible: it moves `Loading` -> `Shown` on
  the first frame, but the `Ready` event never fires and C# `Ready` never runs. A page that calls
  `ck2ui.ready()` before the first frame fires `Ready` when it is called and moves to `Shown` when
  the first frame arrives.
- `Visible` is true when `Show()` was accepted and the view has not been hidden/closed/failed;
  it is true in `Loading` and `Shown`, false otherwise. `IsReady` is true after `ck2ui.ready()`
  for the current document and resets on reload, navigation and new documents.
- `Show()` while `Loading` or already `Shown` returns `true` without changing state. `Show()`
  while `Hidden` returns to `Shown` and does not recreate the document.
- `Close()` from `Shown`, `Hidden` or `Loading` releases the document and enters `Closed`; from
  `Registered` or `Closed` it is a no-op returning `true`; from `RuntimeFailed` it clears the error
  and enters `Closed`. From `RegistrationFailed` it returns `false`.

| Event | When | Notes |
| --- | --- | --- |
| `Ready` | The page called `ck2ui.ready()` for the current document. | Fires at most once per document, again after `Reload()`/`Navigate()`. Handlers must be idempotent. Runs on the game thread. |
| `Message` | The page called `ck2ui.send(type, data)`. | `UiMessage.Type` is the page's type string; `UiMessage.Json` is its JSON data (`"null"` when omitted). Runs on the game thread. |
| `Closed` | The document was closed by `Close()`, by `ck2ui.close()`, by host shutdown, or because it failed. | Does not fire for `Hide()`. |
| `KeyboardChanged` | This view started or stopped owning keyboard capture. | `true` on capture, `false` on release, including release by Escape, outside click, hide, close, navigation or another view taking ownership. Runs on the game thread. |

## 5. Z-order and stacking

Every view draws in exactly one band. Bands are global across all mods.

Rank order within the stack is ascending by the tuple:

`(band, pinned, z or lastActiveSeq, createSeq)`

where `band` is `HardcodedBottom` (0) < `Auto` (1) < `HardcodedTop` (2); `pinned` is `0` for
non-pinned, `1` for pinned (pinned views sort above non-pinned views within the same band); in
hardcoded bands the third key is `Z`; in `Auto` it is `lastActiveSeq`; and `createSeq`
is registration order (later registration above earlier on equal keys).

| Band | Ordering | Interaction effect |
| --- | --- | --- |
| `HardcodedBottom` | Pinned above non-pinned, then `Z` (higher above), then registration order (later above earlier). | None. Interacting with the view never changes its order. |
| `Auto` | Pinned above non-pinned, then activation order (`lastActiveSeq`): last added or interacted on top; initially registration order, so the last registered view starts on top. | Pointer press on the view, `Focus()`, `ck2ui.focus()`, or the start of keyboard capture in that view (autofocus counts) bumps it to the top of its pinned group in the auto band. |
| `HardcodedTop` | Pinned above non-pinned, then `Z` (higher above), then registration order (later above earlier). | None. Interacting with the view never changes its order. |

**Global order and hit-testing.** From bottom to top: all `HardcodedBottom` views, then all `Auto`
views, then all `HardcodedTop` views; within each band pinned views are above non-pinned views.
Bands never interleave, regardless of activation history or how many times a view was bumped.
Views draw in global order bottom to top (higher draws later). Pointer routing considers
interactive (`ClickThrough = false`) views only, from top to bottom; the first whose rectangle
contains the pointer receives the pointer. Passive views are skipped for hit-testing while keeping
their draw position.

**Auto bump triggers.** Only `Auto` views bump. The complete trigger list is: a pointer press that
lands on the view, programmatic `Focus()`, bridge `ck2ui.focus()`, and the start of keyboard
capture in that view (including an editable element that receives DOM focus automatically, such as
autofocus). Hover does not bump. A bump updates `lastActiveSeq` to the next sequence value. A
pointer press on a `ClickThrough` view is not an interaction with it; the press is routed to the
topmost interactive view below it (or to the game) and bumps that view if it is `Auto`.

**Show, hide, close, resize, remove.**

- `Show()` of an `Auto` view places it on top of the auto band (its pinned group), as if newly
  added. Showing a hidden hardcoded view (`HardcodedBottom` or `HardcodedTop`) never changes its
  band or its `Z` position.
- `Hide()` removes the view from the stack; other views keep their relative order. Showing an
  `Auto` view again updates `lastActiveSeq` so it appears on top of the auto band as above.
- `Close()` behaves like `Hide()` for stacking and destroys the document; a later `Show()`
  re-enters as above.
- Hiding, closing, failing or moving the topmost interactive view immediately exposes the next
  interactive view under the pointer; tooltip suppression ends if no interactive view covers the
  pointer and no view holds pointer capture (Section 6).
- A geometry change can change which views overlap but never changes z-order.
- Two views with identical rectangles: the higher in the global order draws above and receives
  pointer input; the lower gets nothing until the upper is hidden, closed, moved away, made
  `ClickThrough` or made passive.

### Bounceoff

A visible view with `Bounceoff = true` reserves its rectangle. Other views are not allowed to
overlap a reserved rectangle.

| Rule | Behaviour |
| --- | --- |
| Who moves | The non-bounceoff view is pushed out; bounceoff views are immovable obstacles and keep their rectangles. |
| What is resolved | Every geometry result: pointer drag, toss, resize, `SetRect`/`MoveTo`/`Resize`, client-area anchor layout (Section 4), `Show()` placement and initial placement. |
| Two or more bounceoff views | Colliding bounceoff views do nothing: neither is pushed and both keep their rectangles. They may overlap each other. |
| Direction and tie-break | Candidate push-outs are tested in a fixed order: left, right, up, down. The smallest displacement that removes the overlap wins; on equal displacement the earlier candidate wins, so horizontal candidates (left, right) win ties over vertical candidates (up, down). |
| Infeasible placement | If no overlap-free position is found, keep the view's last valid overlap-free rectangle. If the view has never had one (for example its initial placement), use its clamped requested rectangle, accept the overlap, and log once. The solver never oscillates between candidates. |
| Dragging and resizing | A dragged or resized non-bounceoff view is pushed along the obstacle boundary and cannot enter the reserved space; the requested size is kept and the view is pushed (it is not shrunk). |
| Moving a bounceoff view | If a bounceoff view moves or resizes (by the mod, or by the player when it is movable/resizable), non-bounceoff views are pushed out of its new rectangle. |
| Toss and velocity | Bounceoff views are immovable solid obstacles. On intersection, the moving view is resolved to the nearest boundary of the obstacle and the velocity component into the obstacle is cleared; it slides along the tangent and settles at rest. No overlap ever occurs. |
| Hide / close | Hiding, closing or failing a bounceoff view releases the space immediately. Previously pushed views stay where they are. |
| Persistence | A pushed position is an ordinary geometry change and follows the persistence rules below. |
| Hit-testing | Bounceoff does not affect pointer routing or z-order; it only constrains geometry. |

### Persistence

- Player move/resize results and mod `SetRect` results are saved per mod and view id under the
  CK2 user directory in `ck2se/cache/ui/<mod>.json` (`x`, `y`, `width`, `height`).
- On registration, a saved rectangle overrides the default `Rect` from `Configure`. Calling
  `SetRect` from the mod always wins over the saved value and updates it.
- Anchored views (`HorizontalAnchor != None` or `VerticalAnchor != None`) are code-defined: saved
  geometry is neither read nor written while any anchor is active; `SetAnchors(None, None)` makes
  the current rect ordinary and saved from then on. Client-area anchor re-layout, anchor margin
  updates and bounceoff pushes on anchored views are not persisted.
- Z-order, band membership, auto activation order, `Pinned`, `VisibleOnStart`, `Opacity`,
  `ClickThrough`, `Bounceoff`, `KeyboardCapture`, `AudioEnabled` and anchors are code-defined and
  never persisted. Auto activation order resets to registration order on each run.
- Saved geometry is clamped to the current client area and current min/max bounds on load.
- A saved rectangle for a view id that no longer exists is ignored.

## 6. Input, focus and keyboard

### Pointer routing

For each pointer event the host maps the game's physical client pointer position onto the scaled
view rects and walks the interactive views from top to bottom in global z-order.

| Pointer situation | Result |
| --- | --- |
| Pointer inside the topmost interactive view | Move, button and wheel events are forwarded to that view and suppressed from the game. Hover moves are forwarded even without a button. The game receives no click, drag, wheel or camera input there. |
| Pointer over a passive (`ClickThrough`) view | Treated as absent: the next interactive view below is tried, otherwise the game receives the event. |
| Pointer outside every interactive view | The game receives the event unchanged, unless a view currently holds pointer capture (below). |
| Primary press that lands on an interactive view | That view captures the pointer until the button is released, even if the pointer leaves the view rectangle. All pointer events for the duration of the press go to the view and are suppressed from the game (this covers drags, resizes, widget moves and a button released outside the view). |
| Press started on the game, pointer then enters a view | The press belongs to the game; the view sees no synthetic press and does not capture the pointer. The next press inside the view is routed to it. |
| Drag or resize in progress | The active view holds pointer capture until button-up even when the pointer leaves the rectangle. The game receives no pointer events during the drag. |
| Wheel inside an interactive view | Consumed and forwarded to the view; the game does not zoom or scroll. |

While a view holds pointer capture, the tooltip gate treats the pointer as over that view: game
tooltips stay suppressed until capture ends, even if the pointer is outside the view rectangle or
over the game. Other events over the game keep their normal routing; only the captured press and
its moves belong to the view.

When the pointer is over any interactive view, game tooltips are suppressed: the game's tooltip
frame is skipped, an existing tooltip is hidden, and tooltips return normally when the pointer
leaves every interactive view (and no view holds pointer capture). Passive views do not suppress
tooltips.

Dragging, resizing and tossing:

- `Movable` without `Draggable`: the player drags the view by a drag region (the area not claimed
  by interactive controls, or an element marked with the page's drag attribute; the attribute name
  is recorded in Section 10, item 6).
- `Draggable`: a press on the view that is not consumed by an interactive page control starts a
  view drag directly. This is the widget behaviour.
- `Resizable`: edge and corner zones resize the view; the page receives no press in those zones.
- `Tossable`: on release, drag velocity starts a glide; speed below the minimum stops the view and
  speed above the maximum is clamped. The glide bounces off game client edges and is stopped or
  deflected by bounceoff obstacles per Section 5.
- `Pinned`: the host does not start player drag, resize or toss on a pinned view; mod geometry
  calls still work.
- `ClickThrough`: the host never starts player drag, resize or toss on a passive view.
- Clicking an interactive control inside a view is still an interaction for `Auto` bumping and
  active state even when the view is not `Movable`.

Cursor shape: over an interactive view the host shows the page's CSS cursor (for example pointer,
text, resize arrows); over the game the game's own cursor. During a host drag or resize the host
shows the move or resize cursor. Cursor details are recorded in Section 10 (item 19).

### Keyboard capture

**Only an editable-focused, interactive, eligible view captures keys, and click-through views can
never own the keyboard. Only one view owns the keyboard at any time.**

| Rule | Behaviour |
| --- | --- |
| Eligible view | `ClickThrough = false`, `KeyboardCapture = true`, visible (`Shown`) with a live document, and the page reports that an editable or control element has DOM focus. Click-through views and views with `KeyboardCapture = false` are never eligible, regardless of focus. |
| Trigger | The page reports DOM focus on an `input`, `textarea`, `select` or `contenteditable` element. Merely clicking a non-editable area, hovering, `Focus()` or autofocusing a non-editable view does not capture keys. DOM focus on an editable element (including via autofocus) is the trigger; starting capture also counts as an interaction that bumps an `Auto` view and makes the view active. |
| What the game sees during capture | No key-down/key-up edges, no text input, and polled keyboard state reads as no keys held. Game hotkeys and shortcuts stay quiet. Pointer routing is unchanged. |
| One owner | If another eligible view starts capturing, the previous owner is released and blurred first, then the new view captures. Two views never own keys at the same time. |
| Keyboard opt-out | `KeyboardCapture = false` means the view never captures keyboard focus or keys; controls do not open the keyboard gate and keys stay with the game. `ClickThrough = true` forces the same behaviour. |
| Escape release | Pressing Escape while a view owns capture: the page's focused element sees the keydown first (the page may handle or prevent it), then the host blurs the focused element, ends capture and sends the page `keyboard { captured: false }`. The game never sees that Escape. Keys from the next event onward go to the game. |
| Outside-click release | A pointer press outside the capturing view releases capture first. The press then follows normal pointer routing: delivered to the view under the pointer or to the game. The releasing click itself is not swallowed. A press that began on the capturing view itself is not an outside click and does not release capture. |
| Host release | Capture ends on `ReleaseKeyboard()`, `ck2ui.releaseKeyboard()`, `Hide()`, `Close()`, `Reload()`, `Navigate()`, a runtime failure, or another view taking capture. `blur()` clears active state only and does not release capture. `KeyboardChanged(false)` fires and the page receives `keyboard`. |
| What the page receives | Only the capturing view receives key events: key down/up, text input and IME composition where the browser supports it. Keys are never broadcast to other views. |
| Focus vs capture | `Focus()`/`ck2ui.focus()` and the `focus` event mean "this view is active" (and bump if `Auto`). They do not capture the keyboard and do not open the game's keyboard gate. `keyboard` and `KeyboardChanged` report actual capture. |
| Pausing | While keys are captured the game keeps running; pausing is the mod's policy. |

Capture release relies on the page reporting DOM focus loss (an editable element losing focus,
including on a click on a non-editable area inside the owning view). Focus-loss behavior and the
fallback of releasing capture natively on in-view non-editable clicks are recorded in Section 10
(item 28).

### Active view

There is at most one active view globally across all mods. `Focus()`, `ck2ui.focus()`, a pointer
press on an interactive view, or the start of keyboard capture sets it active. `blur()` clears it
if this view is active; it does not hide the view and does not release keyboard capture by itself.
Hiding, closing or failing the active view clears it; a pointer press outside every interactive
view also clears it. `ClickThrough` views can never become active. The bridge `getState().active`
reports whether this view is the active one.

## 7. JavaScript bridge

Every top-level local view document gets one frozen object, `window.ck2ui`, injected before page
scripts run. It exists only in top-level documents served from `Origin + "/ui/<own mod>/"`. Remote
documents, cross-origin frames and other subframes never receive the bridge. Same-origin frames
(including frames of another mod's `/ui/...` content) do not get their own bridge. Because the
origin is shared, scripts in any same-origin frame can read and call `window.parent.ck2ui` by
normal same-origin rules; the outer page cannot prevent that except by sandboxing the frame
without `allow-same-origin` (which gives it an opaque origin) or by not embedding untrusted
same-origin documents. Pages should sandbox embedded frames without `allow-same-origin` unless
they trust the framed document.

### Surface

```js
window.ck2ui = {
  apiVersion: 1,          // integer bridge version
  mod: "hearth",          // owning mod id
  id: "panel",            // view id

  ready(),                        // signal the page is ready for the current document
  show(id),                       // Promise<boolean>: show another view of the same mod
  hide(),                         // hide this view (document stays alive)
  close(),                        // Promise<boolean>: close this view (releases the document)
  focus(),                        // Promise<boolean>: make this view active and bump if Auto
  blur(),                         // clear active state if this view is active
  releaseKeyboard(),              // release keyboard capture if this view owns it

  getRect(),                      // Promise<{x, y, width, height}>
  setRect({x, y, width, height}), // Promise<boolean>: request a geometry change
  getState(),                     // Promise<{shown, active, keyboard, editable, rect, zMode, z}>

  send(type, data),               // send {type, data} to C#
  on(event, handler),             // subscribe to a host event; returns an unsubscribe function
  off(event, handler),            // remove a subscription
  openDevTools(),                 // open developer tools (only when the host dev flag is on)
};
```

| Call | Behaviour |
| --- | --- |
| `ready()` | Tells the host the app has mounted. The host fires C# `Ready` and sets `IsReady`; repeated calls are harmless and only the first per document fires `Ready`. A page that never calls it still renders and receives messages, but `Ready` never fires. |
| `show(id)` | Shows another view registered by the same mod. Resolves `false` if the id is unknown, belongs to another mod, or is refused. |
| `hide()` | Requests `Hide()` for this view; document stays alive. |
| `close()` | Requests `Close()` for this view; resolves once accepted, then the document is torn down. |
| `focus()` / `blur()` | `focus()` requests active state and auto bump; resolves `false` for `ClickThrough` and failed views. `blur()` clears active state only. |
| `releaseKeyboard()` | Releases keyboard capture if this view owns it; no-op otherwise. |
| `getRect()` / `setRect(rect)` | Read or request geometry in game UI units (CSS pixels). `setRect` follows the same bounds, clamping and bounceoff rules as `SetRect`; fractional values are rounded. Resolves `false` if the view is not shown or the request is refused. |
| `getState()` | Resolves `{ shown, active, keyboard, editable, rect, zMode, z }`: visibility, active state, keyboard ownership, whether an editable element has DOM focus, rectangle, and the current band mode (`"auto"`, `"top"`, `"bottom"`) and `Z` value. |
| `send(type, data)` | Sends a message to C#. `type` is a non-empty string up to 64 characters; `data` is JSON-serialized and defaults to `null`. Oversize messages are dropped with one log line per view. |
| `on` / `off` | Subscribe to host events; handlers get one plain object. Unknown event names are ignored and logged once. |
| `openDevTools()` | Requests `OpenDevTools()`; works only when the host developer flag is enabled. |

### Host events

| Event | Payload | When |
| --- | --- | --- |
| `shown` | `{}` | The view became visible. |
| `hidden` | `{}` | The view was hidden. |
| `focus` | `{}` | The view became active. |
| `blur` | `{}` | The view stopped being active. |
| `keyboard` | `{ captured: boolean }` | This view started or stopped owning keyboard capture. |
| `rect` | `{ x, y, width, height }` | The view's rectangle changed (player drag/resize, bounceoff push, mod geometry call). |
| `message` | `{ type, data }` | The mod called `view.Send(type, data)`. |
| `closing` | `{ reason: "mod" \| "page" \| "shutdown" \| "failed" }` | Best-effort notice before the document closes or navigates away. |

### Messages, lifecycle and security

- **C# to page.** `view.Send(type, data)` serializes `data` with `System.Text.Json` web defaults
  and delivers `{ type, data }` to `message` handlers. `type` is non-empty, up to 64 characters.
  Delivery is asynchronous and ordered per view. Messages for a hidden but live view are queued up
  to 128 messages and delivered in order after `Show()`; when the queue is full new sends return
  `false` and log once. Sends with no live document are refused.
- **Page to C#.** `ck2ui.send(type, data)` delivers `UiMessage { Type, Json }` to the view's
  `Message` callback on the game thread. `Json` is `"null"` when `data` is omitted.
- **Lifecycle.** Load -> bridge injection before page scripts -> page mounts and calls `ready()` ->
  C# `Ready` and messages flow. `Reload()`/`Navigate()` tear down the old document (standard
  `beforeunload`/`pagehide` and best-effort `closing`), load the new one and repeat; `Ready` fires
  again for the new document and the view handle stays the same. `Close()` sends `closing` when
  possible, tears the document down and fires C# `Closed`; a later `Show()` creates a fresh
  document.
- **Origin check.** The bridge is injected only into a top-level document whose URL is under
  `Origin + "/ui/<own mod>/"`. The host verifies the top-level source URL before injection and
  before accepting any bridge message; messages from any other document are dropped.
- **No native execution.** The bridge exposes only the calls above: no `eval`, no arbitrary C#
  invocation, no filesystem, process or registry access from page code. Game state changes go
  through the mod's C# callbacks, mod HTTP routes or the public `/game/*` routes the page can
  already call with `fetch`.
- **Message validation.** Messages must be JSON objects with a string `type`. Unknown types, bad
  field types, malformed JSON and oversize payloads are rejected and logged once per view. Limits:
  64 KiB per message, 256 incoming / 128 outgoing queued messages per view; excess is dropped.
- **Navigation control.** `location.href`, redirects, `window.open` and link clicks are checked
  against the same rules as `Source`/`Navigate`: top-level documents stay under
  `Origin + "/ui/<own mod>/"`. Resource and frame loads are allowed from local `/ui/...` paths,
  including frames and subresources from other active mods' `/ui/<other mod>/` trees under the
  local-host trust model (Section 3; those frames do not receive the bridge), `/game/assets/`,
  and exact `https` origins listed with `AllowRemoteOrigin`; remote content is permitted only
  below the top-level local document. Anything else is cancelled and logged once. New windows are
  never opened; external links are handled by the mod's C# code, not by launching an external
  browser.
- **Developer tools.** `OpenDevTools()`/`ck2ui.openDevTools()` and dev builds are disabled unless
  the host developer flag is enabled; no remote debugging port is opened by default.
- **Isolation boundary.** Views are separate documents; `show(id)` and messages are scoped to the
  owning mod. HTTP is shared at the origin level per the local-host trust model in Section 3.

## 8. Lifecycle, threading and errors

### Phases and readiness

| Stage | What happens |
| --- | --- |
| Host starts | On the first pump tick the HTTP listener starts on `127.0.0.1:<port>` (default 1066, `CK2NET_HTTP_PORT` overrides). The UI runtime starts lazily when first needed. |
| Mod Configure | Runs after the game's script registry is ready. Views and remote origins are registered here; `VisibleOnStart` views are queued. No page is created yet. |
| Launcher / main menu / in-game | `UiApi.Phase` reports `GamePhase` (`Launcher`, `MainMenu`, `InGame`, `Unknown`). Views can be shown in any phase where the game presents frames; rendering uses the same in-engine path. No phase hides views automatically. Loading or starting a save does not recreate views; pages persist until hidden, closed, failed or process exit. Pausing and menu policy are mod choices. |
| Mod stops / game exits | Host shutdown closes every open view (`Closed` with `HostShutdown`), stops browser helpers, removes the bridge and releases the HTTP listener. Bridge calls after shutdown are refused. |

`Availability` starts `Starting`; it becomes `Available` when the runtime is ready, or `Unavailable`
with `LastError` when it cannot start (for example a missing or too-old runtime, logged once with
the minimum requirement). Registration succeeds regardless of availability: views registered while
unavailable remain `Registered`. Explicit `Show()` while unavailable returns `false`; `VisibleOnStart`
views are shown automatically if availability becomes `Available`. `AvailabilityChanged` fires on
the game thread. `Phase` values come from the existing `GamePhase` enum used by the game status
surface; no second phase enum is introduced.

### Threading

| Thread | What runs there |
| --- | --- |
| Game thread | Engine callbacks, mod script bodies, `Configure`, and all C# UI event handlers (`Ready`, `Message`, `Closed`, `KeyboardChanged`, `ClientAreaChanged`, `AvailabilityChanged`). |
| HTTP server threads | `HttpApi` handlers and asset serving. Use `request.OnGameThread` for engine state; UI methods may be called directly because they only queue requests. Image conversion runs off the game thread. |
| Browser/UI thread | Plugin/browser-owned; runs the browser, renders frames and talks to the host. Mod code never runs here. |

Rules:

- All view methods and `UiAudio` controls are non-blocking and safe from any thread. They queue a
  request and return a `bool` acceptance result; they never wait for the browser or invoke
  callbacks inline.
- Callbacks run on the game thread with no active script scope or character handle. Use plain
  values stored by the mod, or route game work through the mod's own effects or HTTP bridge.
- Never block the game thread waiting on a UI operation, a page `Promise` or an HTTP handler.
  There is no synchronous round-trip to the page.
- `State`, `Visible`, `IsReady`, `CurrentRect`, `ClientArea` and `LastError` reflect the last
  accepted state and are safe from any thread. A `Show()` accepted this tick may still read
  `Loading` until progress is reported. Anchor re-layout on a client-area change is applied by the
  host before `ClientAreaChanged` is raised on the game thread.

### Errors, logging and versioning

- `UiApi.Availability`/`LastError` report runtime status; `UiView.State`/`LastError` report view
  status as defined in Section 4.
- Failures log one line through the host log with mod id and view id, deduplicated so repeated
  identical failures do not flood the log: missing runtime, page load failure, asset 404 or
  conversion failure, invalid navigation, duplicate id, limit reached, rejected message, browser
  crash, audio unavailable.
- Missing runtime: no download or install is attempted; the host logs one line naming the minimum
  requirement and marks `Unavailable`.
- Page console/script errors are the page's own concern via developer tools; the host logs browser
  process failures and failed loads. Exception in a mod C# callback is caught, logged once per
  view and callback kind, and does not break the UI host.
- **Bridge version.** `ck2ui.apiVersion` and `UiApi.BridgeVersion` are an integer, currently `1`.
  Additive members stay within a version; removing or changing a member increments it. Pages
  feature-detect optional members and check `apiVersion`.
- **C# API.** Follows the existing `Ck2Net.Api` compatibility policy: additive members are
  compatible; a removed or renamed type is reported by the loader with its replacement.
- **Host runtime.** The browser runtime is updated by the OS or shipped with CK2SE; the host pins
  its SDK and enforces its minimum runtime check. Mods must not depend on a specific browser build
  or user-agent string. Message payload shapes are mod-owned.

### Implementation shape (maintainer-facing)

The implementation is a separate CK2SE plugin DLL shipped in the published ck2se repository and
integrated and exposed as part of the CK2NET API (`Ck2Net.Api` -> `ICk2Net.Ui` and the types in
Section 4). It is loaded through normal CK2SE plugin loading, not a game install modification.

| Part | Owns |
| --- | --- |
| CK2SE web UI plugin DLL (`plugins/ck2ui.dll`, `ck2ui/`) | Engine and platform work: frame/Present hooks, D3D9 texture upload and compositing, WebView2 composition/capture and WinRT/D3D11, input gating and keyboard focus, tooltip suppression, view table, z-rank, bounceoff solver, anchor layout and client-area reporting. It exports a flat C ABI of POD structs and UTF-8 strings (`ck2ui/include/ck2ui_abi.h`, `Ck2ui_GetApi`/`Ck2ui_AbiVersion`, append-only table with `SetOrigin` last); no C++ STL types cross the DLL boundary, matching CK2SE plugin rules. The module builds and loads game-free with the pinned WebView2 SDK; the runtime starts lazily when the host origin is set and reports `Unavailable` (with one logged reason) when Windows 10 2004+ or the WebView2 Runtime is missing. |
| CK2NET managed host | The mod-facing managed API (`UiApi`, `UiView`, `UiLayout`, anchors/configuration), HTTP listener routes (`/ui/<mod>/...`, `/game/assets/...`, dev shim), image conversion cache, the CK2UI bridge over the flat C ABI, geometry persistence, and delivery of plugin events and messages to mod callbacks on the game thread. |

- `UiApi.Availability` reports `Unavailable` with one log line when the plugin DLL or the browser
  runtime is missing; the game keeps running and `Show()` remains refused. The host loads
  `ck2ui.dll` from the plugin directory beside the managed host (`CK2NET_UI_PLUGIN` overrides the
  path as operator/test configuration), resolves and checks the ABI and callback versions, and
  attaches the bridge before mod `Configure` runs; registered views are synced when the plugin
  later becomes `Available`.
- `UiApi.ClientArea` and the anchor/bounceoff re-layout are owned by the plugin's view table and
  exposed through the host; the pure `UiLayout` math lives on the managed side so helpers work
  regardless of browser readiness.
- Geometry persistence (`ck2se/cache/ui/<mod>.json` in the active user directory) is host-side: the
  bridge loads clamped saved rects for unanchored views, saves accepted mod/player/bounceoff
  geometry changes, and bypasses anchored views until `SetAnchors(None, None)`.
- The `UiApi` surface is the only public contract between mods and the plugin; the plugin's flat
  C ABI and host marshalling are implementation details.
- The native plugin owns one STA browser thread with a hidden host window, WebView2 composition
  controller, WinRT visual tree and Windows.Graphics.Capture session per view. Present (CK2SE id
  22318) resolves the game device, reports the backbuffer client area and patches the device
  EndScene slot while views are visible; EndScene uploads frames to D3D9 textures and draws the
  visible stack bottom to top with premultiplied alpha. Document creation is lazy on first Show;
  Close releases the page, Reload/Navigate replace it, and each document gets the injected
  `window.ck2ui` bridge whose `ready()` call supplies the real Ready handshake (replacing the
  earlier DOM-ready marker). Pointer/keyboard routing, active/keyboard ownership, the bridge,
  host/page messages, page events and tooltip suppression are implemented in the plugin;
  `Ck2UiCallbacks` is callbacks version 2 with `viewRequest` appended for page-initiated Show/Hide
  (without that callback installed, page show/hide resolve false). Bounceoff resolution, host
  drag/resize/toss chrome and cursor mapping, audio output, remote origins, devtools, the dev
  shim and IME composition forwarding remain follow-up work (remote resource URLs are blocked
  until remote origins are allowed). The browser worker and its frame slots live for the process
  lifetime because the plugin API has no unload export; D3D9 device reset handling is defensive
  but unvalidated live.

### Resource limits

Initial limits (tunable; exceeding a limit refuses the request and logs once):

| Resource | Limit |
| --- | --- |
| Views per mod | 16 registered; all may be shown; the global cap limits the total. |
| Views per session | 48 registered in total; further registrations end in `RegistrationFailed`. |
| View dimensions | 32 to 4096 pixels per side. |
| Page scale | 1 CSS pixel = 1 game UI unit; WebView2 rasterization scale and view geometry follow the game's live `gui_scale` (`Graphics+0x1e8`), so DPI scaling set by `enginefixes` applies. |
| Messages | 64 KiB per message; 256 incoming / 128 outgoing queued messages per view. |
| Render rate | At most 30 frames per second per view while content changes; idle views stop presenting frames. Hidden views stop presenting. |
| Asset requests | 32 MiB images/data, 64 MiB audio; decoded image at most 8192 x 8192 pixels and 64 megapixels; 2 concurrent conversions; 128 MiB conversion cache; single byte range per audio request. |
| Audio | Browser default mixing; per-mod `UiAudio` master mute/volume and per-view `AudioEnabled`. |

## 9. Worked examples

All examples use mod id `hearth` and files under `<mod>\ui\`. Callbacks run on the game thread
with no script scope; use plain values or route game work through registered effects or events.
C# snippets omit `using Ck2Net.Api;` except where shown; 9.4 shows `using System.Text.Json;` for
`JsonDocument`.
Each page starts with the same transparent shell (`<meta charset="utf-8">` and CSS
`html, body { margin: 0; height: 100%; background: transparent; }`); only the body markup and
script are shown.

### 9.1 HUD top bar (hardcoded top, pinned)

A fixed top bar above every other view, clickable but never taking the keyboard and never moved by
the player. The page draws its own controls; there is no host close button.

```csharp
[Ck2NetMod("hearth")]
public sealed class HearthMod : Ck2NetMod
{
    private UiView _bar = null!;

    public override void Configure(ICk2Net net)
    {
        _bar = net.Ui.View("topbar", view =>
        {
            view.Source = "hud/topbar.html";
            view.Rect = net.Ui.Layout.TopBar(44, 8);   // full width, 44 high, 8 px margins
            view.HorizontalAnchor = UiHorizontalAnchor.Stretch;
            view.VerticalAnchor = UiVerticalAnchor.Top;
            view.ZMode = UiZMode.HardcodedTop;
            view.Z = 100;
            view.Pinned = true;
            view.Movable = false;
            view.Resizable = false;
            view.KeyboardCapture = false;
            view.VisibleOnStart = true;
            view.Message = (v, message) =>
            {
                if (message.Type == "open-menu")
                    net.Log("hearth: top bar menu clicked");
            };
        });
    }
}
```

```html
<div id="bar" style="display:flex;align-items:center;gap:10px;height:100%;padding:0 14px;
  box-sizing:border-box;border-radius:12px;background:rgba(12,16,24,.82);color:#fff">
  <strong>Hearth</strong>
  <button id="menu">Menu</button>
</div>
<script>
  document.getElementById("menu").addEventListener("click", function () {
    window.ck2ui.send("open-menu", { source: "topbar" });
  });
  window.ck2ui.ready();
</script>
```

### 9.2 Auto popup that bumps on click and takes no keyboard

A pointer press bumps the popup above other auto views. `KeyboardCapture = false` keeps keys with
the game even if the page contains focusable elements.

```csharp
[Ck2NetMod("hearth")]
public sealed class HearthMod : Ck2NetMod
{
    private UiView _popup = null!;

    public override void Configure(ICk2Net net)
    {
        _popup = net.Ui.View("popup", view =>
        {
            view.Source = "popup/index.html";
            view.Rect = net.Ui.Layout.Center(300, 190);// centered dialog
            view.HorizontalAnchor = UiHorizontalAnchor.Center;
            view.VerticalAnchor = UiVerticalAnchor.Center;
            view.ZMode = UiZMode.Auto;
            view.Movable = true;
            view.Draggable = true;
            view.Resizable = true;
            view.KeyboardCapture = false;
            view.Closed = (v, reason) => net.Log("hearth: popup closed: " + reason);
        });
        net.Effect("open_popup", (Character me) => _popup.Show());
        net.Effect("close_popup", (Character me) => _popup.Hide());
    }
}
```

```html
<div id="panel" style="box-sizing:border-box;height:100%;padding:14px;border-radius:10px;
  background:rgba(20,24,34,.92);color:#fff">
  <button id="close" style="float:right">x</button>
  <h3>Hearth</h3>
  <p>Click this panel to bring it to the front.</p>
</div>
<script>
  // A pointer press already bumps an Auto view; focus() is optional and explicit.
  document.getElementById("panel").addEventListener("pointerdown", function () {
    window.ck2ui.focus();
  });
  document.getElementById("close").addEventListener("click", function () {
    window.ck2ui.hide();
  });
  window.ck2ui.ready();
</script>
```

### 9.3 Bounceoff left drawer with a movable, tossable tile

The fixed left drawer reserves its space and stretches with the window height. The draggable tile
cannot overlap it: it is pushed along the drawer boundary, slides and settles when tossed, and its
final rectangle is persisted. Two overlapping bounceoff views would not push each other.

```csharp
[Ck2NetMod("hearth")]
public sealed class HearthMod : Ck2NetMod
{
    public override void Configure(ICk2Net net)
    {
        net.Ui.View("drawer", view =>
        {
            view.Source = "drawer/index.html";
            view.Rect = net.Ui.Layout.LeftDrawer(300, 16); // full-height left drawer
            view.HorizontalAnchor = UiHorizontalAnchor.Left;
            view.VerticalAnchor = UiVerticalAnchor.Stretch;
            view.ZMode = UiZMode.HardcodedBottom;
            view.Bounceoff = true;
            view.VisibleOnStart = true;
        });
        net.Ui.View("tile", view =>
        {
            view.Source = "tile/index.html";
            view.Rect = net.Ui.Layout.Center(180, 120);
            view.ZMode = UiZMode.Auto;
            view.Movable = true;
            view.Draggable = true;
            view.Tossable = true;                 // implies Draggable and Movable
            view.KeyboardCapture = false;
            view.VisibleOnStart = true;
        });
    }
}
```

```html
<!-- drawer/index.html -->
<div style="box-sizing:border-box;height:100%;padding:14px;border-radius:10px;
  background:rgba(16,30,48,.9);color:#fff">Reserved space.</div>
<script>window.ck2ui.ready();</script>
```

```html
<!-- tile/index.html -->
<div style="box-sizing:border-box;height:100%;display:flex;align-items:center;
  justify-content:center;border-radius:12px;background:rgba(224,33,138,.9);color:#fff">
  Drag me
</div>
<script>window.ck2ui.ready();</script>
```

### 9.4 Interactive text-entry view

Keys are captured only while the text field is focused. Escape or an outside click returns keys to
the game; the page releases capture itself after submitting.

```csharp
using System.Text.Json;
using Ck2Net.Api;

[Ck2NetMod("hearth")]
public sealed class HearthMod : Ck2NetMod
{
    private UiView _rename = null!;

    public override void Configure(ICk2Net net)
    {
        _rename = net.Ui.View("rename", view =>
        {
            view.Source = "rename/index.html";
            view.Rect = net.Ui.Layout.Center(380, 140); // centered dialog
            view.HorizontalAnchor = UiHorizontalAnchor.Center;
            view.VerticalAnchor = UiVerticalAnchor.Center;
            view.ZMode = UiZMode.Auto;
            view.Movable = true;
            view.KeyboardCapture = true;              // default; explicit for clarity
            view.Ready = v => v.Send("set-title", new { title = "New dynasty name" });
            view.Message = (v, message) =>
            {
                if (message.Type != "submit")
                    return;
                using JsonDocument doc = JsonDocument.Parse(message.Json);
                string title = doc.RootElement.GetProperty("title").GetString() ?? "";
                net.Log("hearth: submitted title '" + title + "'");
                // Apply game state here through the mod's own plain state or effects.
            };
        });
        net.Effect("rename_open", (Character me) => _rename.Show());
    }
}
```

```html
<div style="box-sizing:border-box;height:100%;padding:12px;border-radius:10px;
  background:rgba(18,22,32,.94);color:#fff">
  <div id="label">Rename</div>
  <input id="name" autocomplete="off" spellcheck="false">
  <div>Click the field to type. Escape returns keys to the game.</div>
  <button id="ok">OK</button>
</div>
<script>
  var name = document.getElementById("name");
  var ok = document.getElementById("ok");
  window.ck2ui.on("keyboard", function (e) {
    document.body.classList.toggle("typing", !!e.captured);
  });
  window.ck2ui.on("message", function (m) {
    if (m.type === "set-title")
      name.value = (m.data && m.data.title) || "";
  });
  function submit() {
    window.ck2ui.send("submit", { title: name.value });
    window.ck2ui.releaseKeyboard();
  }
  ok.addEventListener("click", submit);
  name.addEventListener("keydown", function (e) {
    if (e.key === "Enter") submit();
  });
  window.ck2ui.ready();
</script>
```

Flow: `rename_open` shows the view; `Ready` sends the initial title without focusing the field.
Clicking the input gives it DOM focus, which opens the keyboard gate and fires `keyboard { captured:
true }`; the view becomes active and bumps in the auto band; the game receives no keys. Escape (the
page sees the Escape keydown first, then the host blurs the input and sends `keyboard { captured:
false }`) or an outside click releases capture and returns keys to the game. OK sends the submit
message, releases capture and the mod receives `Message` on the game thread. If the page had used
`autofocus`, capture would start as soon as the field received DOM focus on load.

### 9.5 Resolution changes and custom layout

Anchors handle the common cases (top bar, drawer, centered dialog). For custom placement, subscribe
to `ClientAreaChanged` and recompute with `UiApi.Layout`; `SetRect` queues the result. This
click-through readout has no anchors and owns its geometry in the event handler:

```csharp
using Ck2Net.Api;

[Ck2NetMod("hearth")]
public sealed class HearthMod : Ck2NetMod
{
    private UiView _readout = null!;

    public override void Configure(ICk2Net net)
    {
        _readout = net.Ui.View("readout", view =>
        {
            view.Source = "readout/index.html";
            view.Rect = net.Ui.Layout.Anchored(UiAnchor.TopRight, 240, 36, 12);
            view.ClickThrough = true;
        });

        net.Ui.ClientAreaChanged += area =>
        {
            // Custom rule: 25% wide panel at the top right on wide screens, fixed strip otherwise.
            UiRect rect = area.Width >= 1600
                ? net.Ui.Layout.Percent(75.0, 2.0, 23.0, 6.0)
                : net.Ui.Layout.Anchored(UiAnchor.TopRight, 240, 36, 12);
            _readout.SetRect(rect);
        };
    }
}
```

Handlers run on the game thread after automatic anchor layout; `area` is the new client size and
`net.Ui.Layout` is already bound to it (or use `UiLayout.For(area)`). Because `SetRect` queues, the
new rect appears on the next update. Prefer `HorizontalAnchor`/`VerticalAnchor` when the rule is
edge-anchored, stretched or centered; use the event for arithmetic beyond those helpers. Anchors
and the event both leave z-order, bounceoff, persistence and input rules unchanged; a
click-through view's geometry updates the same way as any other view.

## 10. Design decisions and validation record

This section records the design decisions behind the contract in Sections 1-9 and marks the items
that still need live validation. Entries marked `Validation pending` are checks to confirm against
a real runtime, not open contract choices. Entries marked `Open detail` are implementation details
the contract leaves to the implementation; they do not change the API surface.

| # | Topic | Decision | Validation and notes |
| --- | --- | --- | --- |
| 1 | API names | `ICk2Net.Ui`, `UiApi`, `UiView`, `UiRect`, `UiSize`, `UiInsets`, `UiLayout`, `UiAnchor`, `UiHorizontalAnchor`, `UiVerticalAnchor`, `UiZMode`, `UiViewState`, `UiMessage`, `UiAudio`; JS object `window.ck2ui`; bridge version `1`. | Accepted names. |
| 2 | Native view-per-window vs shared shell document | Each `UiView` is its own top-level browser document with independent DOM/JS realms, separate z rectangles and failure isolation. The API is the contract; the internal host architecture stays an implementation detail. | Accepted. |
| 3 | Engine backend and runtime policy | The API is engine-neutral. The host uses the OS WebView2 Runtime when present; the supported in-engine configuration is Windows 10 2004+ x64 or Windows 11. WebView2 itself supports Windows 10 1709+; 2004+ is the Windows.Graphics.Capture floor for the capture path. A bundled alternative engine could back the same API. | Validation pending: confirm the capture path on the minimum supported OS build. |
| 4 | Pinned feature | `Pinned` is a mod-set flag; within its band pinned views sort above non-pinned (`(band, pinned, z or lastActiveSeq, createSeq)`), and the host does not start player drag/resize/toss on pinned views. No automatic close/pin buttons are provided by the host; pinned changes ordering only and never crosses bands. | Accepted. |
| 5 | Close/hide affordances | No automatic host close, pin or title-bar chrome; the page draws its own buttons calling `ck2ui.close()`/`ck2ui.hide()`. `Close()` releases the page and a later `Show()` recreates it; `Hide()` keeps it warm. | Accepted. |
| 6 | Drag region marker and toss parameters | `Draggable` makes the whole non-control surface draggable (`Draggable` implies `Movable`; `Tossable` implies `Draggable`). For `Movable` without `Draggable`, the page marks a handle region with an attribute. Toss uses drag release velocity, clamped speed bounds and friction. | Open detail: exact drag attribute name, host-drawn handle choice and toss speed/friction constants. |
| 7 | Non-editable keyboard capture | Only DOM-focused editable/control elements capture keys; non-editable pages cannot request capture. | Accepted: explicit non-editable keyboard capture is not provided. |
| 8 | Focus/IME validation | The host gates game keys, routes keys only to the capturing view and releases on Escape/outside click/navigation. | Validation pending: verify browser focus, IME and game-window-activation behavior with the chosen engine and runtime. |
| 9 | Per-pixel hit-testing | Hit-testing uses view rectangles; transparent areas inside an interactive view still consume pointer input. | Accepted for this contract; per-pixel or DOM-element hit-testing is a possible later extension. |
| 10 | Z-order across mods, ties and persistence | One global stack across mods; ties use registration order (later above); auto order resets each run; `Z`, band and activation order are never persisted (only geometry is). Showing an `Auto` view puts it on top; showing a hidden hardcoded view leaves its band/`Z` unchanged. Bands are absolute and never interleave. | Accepted. |
| 11 | Bounceoff validation and scope | Rules in Section 5: horizontal-first fixed order left/right/up/down, last valid rect fallback with clamped overlap + one log when none exists, solid obstacles for toss, two+ bounceoff no-op, cross-mod applicable, including mod `SetRect` and initial placement. Client-area anchor layout runs before the solver, and pushes are not accumulated into anchor margins (Section 4). | Validation pending: solver performance live. |
| 12 | Remote origins | Local-only by default; `AllowRemoteOrigin` (Configure-only, exact HTTPS origin, max 8, duplicates no-op) permits resources/frames below the top-level local document; top-level navigation and bridge stay local. | Accepted. |
| 13 | Bridge message API | `ck2ui.send(type, data)` and `view.Send(type, data)` with JSON text delivered in `UiMessage` (`Type`, `Json`); 64 KiB limit; `on`/`off` events; promise-based calls where a result is needed. | Accepted: raw JSON text, not typed generics. |
| 14 | Dev workflow artifacts | Host serves `/game/ui-dev-shim.js` for browser testing and a developer flag gates `OpenDevTools()`. Pages use relative URLs so any listener port works. | Open detail: how the developer flag is configured. `OpenDevTools()` is per view. |
| 15 | Resource limits | 16 views per mod, 48 global, 32-4096 px sides, 64 KiB messages, 256/128 queues, 30 fps per changing view, asset size/conversion caps in Section 3. | Accepted and tunable; exceeding a limit refuses the request and logs once. |
| 16 | Geometry persistence | Saved per mod in the CK2 user directory under `ck2se/cache/ui/<mod>.json`; saved rect overrides `Rect` on load; code `SetRect` wins and updates it; clamping on load. Anchored views (`HorizontalAnchor`/`VerticalAnchor` not both `None`) neither read nor write saved geometry; `SetAnchors(None, None)` makes the current rect ordinary and persistent from then on. | Accepted; there is no mod opt-out or reset verb in this contract. |
| 17 | Phase behavior | Views may show in launcher, main menu and in-game; no automatic hide on phase change; pages persist across save load/start; mods decide pause and phase policy. `UiApi.Phase` reuses the existing `GamePhase` enum, which is public in `Ck2Net.Api`. | Accepted; no phase-change callback in this contract. |
| 18 | Mod unload and reload | Registrations are append-only for the process; `Close()` releases pages; host shutdown closes everything. | Accepted; hot-reload unregistration is not in this contract. |
| 19 | Tooltip and cursor details | Tooltips suppressed while the pointer is over any non-click-through view, and while a view holds pointer capture (Section 6 covers that capture case); page CSS cursors shown over views; host sets move/resize cursors during host drags. | Accepted. |
| 20 | Screenshot inclusion | In-engine drawing puts views in the game frame, so `/game/screenshot` includes them. | Accepted; no per-view opt-out in this contract. |
| 21 | Asset serving and conversion | Host route `GET /game/assets/{root}/{path}` with roots `gfx`, `sound`, `music`, `fonts`, `data`; DDS/TGA/BMP converted to PNG on demand with cache; audio served with byte ranges; raw defs/data via `data`; raw portrait layers only. | Validation pending: live asset serving and conversion checks. A composed-portrait route is not in this contract. |
| 22 | Audio output | Pages play via `/ui/` and `/game/assets/{sound,music}/`; audio requires a user gesture in the view; `Hide`/`Close` stop it; per-mod `UiAudio` master mute/volume and per-view `AudioEnabled`. If the host cannot output sound, playback stays disabled with one log line and mods use the native game audio API. | Validation pending: verify audible output from the offscreen/composition host. |
| 23 | Static `/ui/<mod>/` vs mod-owned page endpoint | `Source`/`Navigate` only load the built app from host-served `<mod>\ui\` at `/ui/<mod>/...`; a mod-owned HTTP route cannot serve a view document. | Accepted. Mod-owned page endpoints are not in this contract. |
| 24 | Pages calling `/game/*` routes | Pages may call any public same-origin `/game/*` route (including state-changing ones such as `/game/console`, `/game/quit`, `/game/load` and `/game/events/choice`). | Accepted; no restricted subset is enforced in this contract. |
| 25 | Cross-mod same-origin access | Local-host trust: all active mods share the origin, so a page can fetch another active mod's `/ui/<mod>/` files and routes; the bridge itself is scoped to the owning mod and top-level document. | Accepted. |
| 26 | `GamePhase` exposure | The existing `GamePhase` enum is public in `Ck2Net.Api` and returned from `UiApi.Phase`; no separate `UiPhase` enum is added. | Accepted. |
| 27 | Bitmap game fonts | CK2 3.3.3 ships only bitmap fonts (`gfx\fonts\*.fnt` + `.tga`/`.dds`), not scalable fonts; the `fonts` root serves mod web fonts and game-install scalable fonts if any exist, and mods ship web fonts under `<mod>\ui\` or mod `fonts\`. | Accepted; bitmap font conversion and raw `.fnt`/atlas serving are not in this contract. |
| 28 | Capture release on in-view non-editable clicks | The contract relies on the page reporting DOM focus loss (`focusout`) when an editable element loses focus, including when the player clicks a non-editable area or control inside the same owning view. | Validation pending: confirm `focusout` fires on in-view non-editable clicks in the target runtime and whether native release is needed as a fallback. |
| 29 | Anchors and resolution-change layout | Opt-in `HorizontalAnchor`/`VerticalAnchor` (default `None`) re-layout on client-area changes: edge anchors keep margins, opposite edges `Stretch`, `Center` recenters, unanchored axes only clamp. Margins are captured from an explicit non-empty `Rect` (the default rect never seeds anchors; a skipped empty `Rect` defers capture until the first non-empty geometry update, or `SetAnchors` uses the current rect) and re-derived by explicit geometry updates (centered axes recenter on the next change); anchored views bypass geometry persistence; anchor layout precedes bounceoff and pushes are not accumulated. | Validation pending: anchor re-layout and bounceoff ordering live. |
| 30 | Placement helper surface | `UiLayout` pure helpers (`Fill`, `TopBar`, `BottomBar`, `LeftDrawer`, `RightDrawer`, `Center`, `Anchored`, `Fraction`, `Percent`, `Clamp`) with floor division for centering, round-half-away-from-zero for fractions, results clamped to the client area, `UiApi.Layout` snapshot at read time and `UiLayout.For(uiSize)` explicit size; `UiRect.Empty` is returned when the client area or available margin box is empty or the requested size is zero. | Accepted. The pure `UiLayout` math is managed and covered by game-free tests; additional helpers (grid, safe-area, thirds) are not in this contract. |
