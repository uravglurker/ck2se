# CK2NET HTTP API

CK2NET hosts a local HTTP API inside the game process on **127.0.0.1:1066** (loopback only, never `0.0.0.0`). The
listener starts once when `ck2net.host` initializes, on the first pump tick, launcher phase included, so `/game/*`
routes answer before the launcher's Play button is pressed. If the port is busy or the listener fails to start, the
host writes one log line naming the port and error (`ck2net: HTTP API failed to start on 127.0.0.1:<port>: ...`) and
the game keeps running. Tests can set `CK2NET_HTTP_PORT` to another port (1..65535; absent or invalid uses 1066). A
successful start logs `ck2net: HTTP API listening on http://127.0.0.1:<port>`.

Related documents:

- [ck2net.md](ck2net.md) - the C# mod API manual (`net.HttpApi` and mod registration).
- [ABI.md](ABI.md) - the generated native/managed host ABI table.
- [samples/hearthlight.md](samples/hearthlight.md) - the worked sample mod used in the examples.
- [build.md](build.md) - build, test and deploy commands.

## Registering a route

Mods register routes in `Configure` through `net.HttpApi`. Handlers run on Kestrel server threads and never call
engine functions directly: game work is marshalled to the game thread through `request.OnGameThread(...)` and awaited
(see "Game-thread dispatch" below).

```csharp
net.HttpApi.MapGet("/mymod/greet/{name}", request =>
    HttpResult.Ok(new { greeting = "hi " + request.RouteValue("name") }));

net.HttpApi.MapPost<EchoBody>("/mymod/echo/{tag}", (request, body) =>
    HttpResult.Ok(new { tag = request.RouteValue("tag"), value = body.Value }));

// Task-returning handler: the game work runs on the pump thread, the handler awaits its result.
net.HttpApi.MapGetAsync("/mymod/paused", async request =>
{
    bool paused = await request.OnGameThread(() => /* read a plain engine global */ false);
    return HttpResult.Ok(new { paused });
});
```

`MapGet`/`MapPost` take a path template with `{param}` route values. `MapGetAsync` and the two `MapPostAsync`
overloads (with/without body type) register Task-returning handlers the dispatcher awaits; sync handlers are wrapped.
`MapPost<TBody>`/`MapPostAsync<TBody>` bind the JSON body to `TBody` before the handler runs (empty body: `400 request
body is required`; invalid JSON: `400 invalid JSON body: ...`). `request.RouteValue(name)`, `request.QueryValue(name)`
and `request.Body<T>()` read route values, the query string and the body. A trailing `{name...}` template segment is a
catch-all: it matches one or more remaining path segments and exposes them joined by `/` as one route value. `Group(prefix)`
returns a prefix view of the same map.

Handlers return an `HttpResult`; a handler exception becomes a 500 JSON response, not process death. Core CK2NET
registers its 32 `/game/*` action/data templates through the same registry (as mod `ck2net`), plus the static
`/game/assets` templates (`/game/assets`, `/game/assets/{root}`, `/game/assets/{root}/{path...}`) and the two `/ui`
templates (`/ui/{mod}` and `/ui/{mod}/{path...}`, see [ck2net-webui.md](ck2net-webui.md)). A duplicate method + template is
refused with one log line naming the mod that registered it first and the mod refused; the first wins. Registration
outside `Configure` is refused with one log line and returns false. Routes answer from the moment the managed host
starts (before Play in the launcher phase), while mod `Configure` waits for the script registry handshake.

## Game-thread dispatch

Engine state may only be read or written on the game thread. The dispatcher is the one path an HTTP handler uses to
get there:

- `request.OnGameThread<T>(Func<T> work, TimeSpan? timeout = null)` returns `Task<T>`; the `Action` overload returns
  `Task`. `work` is a synchronous delegate on the game thread (pump tick); default timeout 5 s. The handler awaits it
  with `await`. **No `.Result` or `.Wait()` on the game thread**: a blocking wait on the pump thread stalls the frame
  and deadlocks if the awaited task needs the same thread. HTTP handler threads await too, so a timeout answers
  instead of hanging a thread.
- **Re-entrancy rule.** Called on the game thread (inside `OnGameThread` work or any managed callback on the pump
  thread), `OnGameThread` runs `work` inline on that thread and returns a completed task; it never queues work and
  waits on itself. `request.IsOnGameThread` is true only on that thread.
- **Only plain copied values cross the boundary.** The native queue stores an opaque token per job (capacity 256; a full
  queue is refused without blocking). The delegate stays managed; its result or exception is copied into plain C#
  before the awaiting handler resumes (thread pool; no `SynchronizationContext`). Never put a `Character`, `Title`,
  `Province`, `Scope` handle or raw pointer into the delegate's result or shared data; copy plain ids, numbers and
  strings on the game thread.
- **Scope.** The pump tick carries no evaluation body or body attribution, but a queued job carries the route's mod id
  as its caller attribution (`WorldSourceCount` warnings and scope/Check/Do/FireEvent logs name the mod). A job needing
  only plain process-wide state (date, paused, speed, launch/load triggers) can use the verified engine entry directly.
  `Characters.ById(id)` resolves a character without a body context, and typed field reads/writes work directly;
  context-dependent calls (`FireEvent`, `Check`/`Do`, scope navigation and event targets) run inside
  `character.InScope(() => ...)` from [ck2net.md](ck2net.md#running-outside-a-body). Without that scope `Check`, `Do`
  and `FireEvent` refuse outside a body attribution, and handles are call-scoped. Built-in `/game/*` routes own that
  resolution; the dispatcher itself never makes a scope.
- **Timeout, cancellation and teardown.** A timeout, stopped/never-ticking pump, full queue, unattached host or shutdown
  before the job starts raises `GameThreadUnavailableException`, answered as `503` JSON `{"status":503,"error":"the
  game thread did not run the request within ... s"}` (also `HttpResult.Unavailable(message)`). A timed-out job loses
  its pending entry: the pump later ignores the abandoned token and the work never runs. Running work cannot be
  recalled; its result is discarded. A client disconnect (`request.CancellationToken`/`RequestAborted`) cancels the
  wait and removes the pending entry so queued work never runs, and rethrows `OperationCanceledException`; no 503 is
  written because the client is gone (an already-aborted token throws before queueing). Host shutdown
  (`Ck2NetHost_Shutdown`) clears the executor and captured pump thread id (`IsGameThread` false afterwards; a
  game-thread `OnGameThread` call then fails with `GameThreadUnavailableException` instead of running inline) and
  faults waiters for queued jobs; a job already running is no longer pending, is not faulted, and its waiter gets its
  result/exception or its own timeout.
- **Save guard (one writer).** Everything drains on the game thread, so engine mutation never interleaves with a frame.
  The drain is also held while a save/load is serialising: the plugin observes CK2SE's `SaveEvents` interface
  (serialiser/magic-serialiser/load begin sets the guard; written/auto-written/load end clears it) and leaves queued
  tokens for the next tick while set. The guard is checked once per tick before the drain loop: a flag set mid-drain
  (a drained job triggering a save) does not stop tokens already being drained that tick; the next tick sees it. A
  save/load is synchronous on the game thread, so a pump tick cannot run while the guard is legitimately held: a guard
  still set at tick start (an unhooked or faulted save path) is cleared there with one log line, so an unpaired begin
  cannot wedge the drain. `SaveEvents` is registered at plugin load; if the core lacks the interface the plugin logs
  one line and relies on the synchronous save path (the pump does not tick inside the hooked serialiser).
  A save drops character variables stored at 0 (see [ck2net.md](ck2net.md), "The scope handle"), so mod state
  accumulated outside the save must not assume a zero variable survives a reload.

### ABI

Append-only table words 159-192 cover the HTTP/control surface; full signatures and contracts are in [ABI.md](ABI.md) (ABI version 109, from `ck2net/gen/abi.csv`).
Dispatch 159-160; status/time/session 161, 163, 164, 166, 167, 168, 171, 172, 190, 191; events/choices 169, 186, 170,
192; decisions 173, 189, 174; characters/titles/data 175, 176, 177, 178, 179, 181, 182, 183, 184, 185, 187. Words 188
(SetDecisionHighPriority), 193 (SetDecisionConditionTooltip), 194 (PushCharacterScope) and 195 (PopCharacterScope) are
managed API only, not routes; legacy words 162, 165 and 180 are retained (routes use 192, 172 and 192). `ck2net.host`
registers the executor thunk at initialize and clears it on shutdown.

## Where the pump ticks

The engine runs the pump once per frame and once per launcher loop iteration. The plugin installs its pump detour at
load (before `main`), so the dispatch drain is live from the first launcher frame; **the pump ticks while paused and
on the main menu**. The managed host (and with it the HTTP listener) starts on the first pump tick, launcher phase
included, before the script-registry handshake, so `/game/launch` answers before Play. Mod `Configure` stays gated on
the registry handshake (runs on the first tick that finds the registry ready).

## GET /game/ping

Liveness probe, registered first on the core route table. No body or query; runs on the HTTP thread. `200` JSON: `{
"ok": true, "service": "ck2net" }`.

## GET /game/status

Reports the game phase and, in a loaded session, session state. `200` JSON:

```json
{ "phase": "launcher" | "mainMenu" | "inGame" | "unknown",
  "paused": true, "pausedByEvent": true, "speed": 3, "date": "10660915",
  "player": { "id": 4242, "name": "Ada" } }
```

`phase` is always present. `paused`, `pausedByEvent`, `speed`, `date`, `player` are present only when `phase` is
`"inGame"` and the field is known; otherwise omitted (never `null`). `paused` is effective paused: the manual pause is
on **or** a waiting event stops time (`pausedByEvent` true; single-player only, false in multiplayer). `pausedByEvent`
is omitted when the event state is unknown. `speed` is 1..5, `date` zero-padded `YYYYMMDD`, `player.name` UTF-8
truncated at a character boundary to 255 bytes (an unreadable name, or a non-empty name that cannot fit one UTF-8 character, omits `player`). Unreadable fields are
omitted, never guessed. Examples: `{"phase":"launcher"}`; `{"phase":"inGame","paused":true,
"pausedByEvent":true,"speed":3,"date":"10660915","player":{"id":4242,"name":"Ada"}}`; `{"phase":"unknown"}`.

**Thread path and fallback.** The handler awaits `request.OnGameThread(...)` with a 250 ms wait; each read publishes a
snapshot in read order. If the game thread misses the 250 ms wait (stalled pump, save-held drain, full queue, shutting
down), the reply is the last snapshot, or `{"phase":"unknown"}` if none; a timeout never turns status into a 503. No
engine read runs on an HTTP thread. `POST /game/character/{id}/play`, `POST /game/time`, `POST /game/load` and `POST
/game/return-to-menu` publish their post-change read before replying, so an immediate status read reports the new
state.

## POST /game/event/{namespace}/{id}

Fires `namespace.id` (e.g. `/game/event/hearthlight/1` fires `hearthlight.1`) for testing. Optional JSON object body:
`{ "character": 42, "controller": "player" }`.

- `{namespace}` non-empty; `{id}` decimal digits only; else `400`. `character` is a positive 32-bit plain JSON integer
  receiver (absent/`null`/empty/`{}` = active player; else `400`).
- `controller` is exact lowercase `"auto"` (default), `"player"` or `"ai"` (absent/`null`/empty/`{}` = `auto`; else
  `400`). `auto`/`ai`: a visible event on a human-controlled receiver opens its window; on a non-human receiver the
  engine AI-chooses silently before `200`. Hidden events are AI-resolved in every mode; `ai` behaves as `auto` (the
  human-control bit is tested first).
- `player` passes the local human record (console `event` shape): a visible event on a targeted non-active character
  opens its window; on the active player as usual. Hidden/`notification` events still take the AI arm in every mode.
- **Direct-fire caveat:** the route calls the engine fire directly with the immediate flag: it skips the event's own
  trigger and the on_action pre-trigger. Immediate clause and receiver handling match the console `event <ns>.<id>
  [charId]` command. The active player does not change on a targeted fire; `me` is the target.

Validation runs on the HTTP thread; simultaneous POSTs queue FIFO on the game thread. `200` JSON `{ "ok": true,
"event": "namespace.id", "character": 42 }` (`character` = receiver id). Status codes: `400` bad
namespace/id/character/controller (`event id must be decimal digits`, `controller must be auto, player or ai`, ...);
`409` `the game is not in a loaded session (phase: launcher|mainMenu|unknown)`; `404` `no event named namespace.id` or
`no live character with id <id>`; `409` `the player character is not available` (only without `character`) or `event
namespace.id cannot be fired by this route`; `503` engine/target unavailable, a `player` fire's human record
unresolved, or faulted; dispatcher `503` on timeout; client abort cancels.

## POST /game/time

Pauses/resumes, sets speed, and arms a one-shot auto-pause date. JSON object body; fields optional, at least one
supplied; validated on the HTTP thread:

```json
{ "pause": true, "speed": 3, "pauseOn": "10661015" }
```

- `pause`: JSON boolean (`true` pauses, `false` resumes); else `400`. `speed`: plain JSON integer 1..5 (`3.0`, `3e0`,
  strings refused); else `400` (HTTP `s` is stored as engine index `s - 1`).
- `pauseOn`: `"YYYYMMDD"`, `null` or `""`. Omitted leaves it alone; `null`/`""` clears it. Otherwise an 8-digit date on
  the engine's 365-day calendar (year `0001`..`9999`, months 01..12, February 28 days, no leap day); else `400`. Empty
  body, `{}` with no fields or invalid JSON is `400`; unknown properties are ignored.
- `pauseOn` fires once: on the first pump tick whose game date is `>=` the target, the game pauses, the date clears, and
  one log line is written (`game time: pauseOn <target> reached at game date <today> - the game is paused`). It never
  unpauses on its own. It clears without firing when the phase leaves `inGame`, the session world/idler changes, a
  load begins, or via `pauseOn: null`/`""`; the check is skipped while the save guard holds.

`200` JSON echoes the effective state after the write (a status read in the same game-thread job publishes the status
snapshot before the reply):

```json
{ "ok": true, "paused": false, "pausedByEvent": false, "speed": 3, "pauseOn": "10661015" }
```

`paused` is effective paused (manual pause **or** event-wait stop); `pausedByEvent` is omitted when unknown, like
`/game/status`. When a waiting event stops time and `{"pause":false}` clears the manual pause byte, the reply is
`{"ok":true,"paused":true,"pausedByEvent":true,...}`; clearing pause never skips or auto-answers an event. `pauseOn`
is `null` when nothing is armed. Status codes: `400` validation failure, empty/no-field body, invalid JSON, or an
engine refusal (`the game refused the time request`; nothing applied); `409` `the game is not in a loaded session
(phase: launcher|mainMenu|unknown)`; `503` pump timeout, or a loaded session's paused byte or speed index
unreadable/out of range. Concurrent requests queue FIFO and complete in turn.

## POST /game/load

Loads a save through the engine's main-menu Load Game path; answers once the game thread has run it. Body `{ "save":
"autosave" }`. `save` is a name or path relative to the active save games folder: `"autosave"`, `"autosave.ck2"`,
`"Autosaves/Autosave1.ck2"` and `"save games/autosave.ck2"` name the same file. The folder is the active user
directory the engine publishes plus `save games` (with an enabled mod `user_dir`, that mod's folder; otherwise `<user
dir>\save games`); it is read per request on the game thread, never cached.

Validated on the HTTP thread before any game work is queued: `/` and `\` separate segments; an optional leading `save
games/` is stripped; `.ck2` is appended when missing. Refused `400`: rooted path, colon, Windows-invalid (`* ? " < >
|`) or control char, empty, `.`/`..` or trailing dot/space segment, or over 240 UTF-8 bytes. The file must exist, be a
regular readable file, and have no reparse point (symlink/junction) at the file or any directory segment inside the
save folder; else `404` and no load runs. The save's top-level `player={ id=... type=... }` block (compressed save
`meta` entry or plain `CK2txt` header, first 8 KiB) is required; otherwise `503`.

From `mainMenu`: the route loads, restores the saved player and installs the launch session plus the frontend launch
flag in one game-thread job, then polls status up to 20 s (250 ms read wait, 15 ms between) until the next tick's
launch reaches `inGame`; that poll publishes the status snapshot. `200` JSON `{ "ok": true, "save": "save
games/autosave.ck2", "phase": "inGame" }`. If the launch cannot be armed, the phase stays `mainMenu` and `202` answers
`{ "ok": true, "accepted": true, "save": "save games/autosave.ck2", "phase": "mainMenu", "launch": "unavailable" }`.
A launch still running when the 20 s wait ends is not a failure - the loading-screen world load takes minutes with a
large mod set - and `202` answers the same accepted JSON with `"launch": "pending"` and `phase` set to the last status
phase the poll read (`mainMenu` when every read stalled); the session starts on a later tick, so the caller polls
`GET /game/status` until `phase` is `inGame`.

From `inGame`: refused before any engine call; the live session is untouched. `409` JSON `{ "status": 409, "error": "a
save cannot be loaded while a game session is in progress (phase: inGame): the engine has no in-game load; the live
session is unchanged" }`. Use `POST /game/return-to-menu` first. A valid `inGame` request still passes the HTTP-thread
checks (bad path `400`, missing save `404`, no header `503`) before that refusal.

Status codes: `400` empty/invalid/non-object body, missing/non-string/empty `save`, or refused path (unknown
properties ignored); `404` `no save file named '<save>' under the save games folder`; `409` `the game is not in a menu
or a loaded session (phase: launcher|unknown)`, the `inGame` refusal, or `the game is not in the main menu to start
the loaded session` (defensive); `200`/`202` above; `503` no readable `player={id,type}` header, saved player
unavailable/restore faulted, active save folder unresolved (`the save games folder is unavailable: the game's active
user directory did not resolve`), loader unresolved/faulted, or dispatcher timeout (a missed 250 ms poll read retries
until the wait ends).

Check order: path `400`, file-existence `404` and the `player={id,type}` header `503` checks run before the phase
refusal (`409`); the existence check reads the active save folder as the engine currently publishes it. That folder
is not fully active until the game is past the launcher: an enabled mod `user_dir` mount does not appear in the
launcher phase, and `<user dir>\save games` may not exist there yet. From the launcher phase, a save name that does
not resolve in that folder therefore answers `404` before any `409`; the launcher-phase `409` above applies only
once the path resolves to a readable save file.

Notes: the loader and arm run in one job, so `200` means the observable `inGame` session, while `202` with `launch:
pending` means the world load is still running and the session starts on a later tick without another request.
Concurrent loads queue FIFO and serialize (the later wins). The file is re-checked on the game thread right before the
loader opens it; a swap in that window can still reach the engine as a missing/different stream. `LoadBegin`/`LoadEnd`
clear an armed `pauseOn` and set/clear the save guard; the load runs inside the drain loop. The native side logs one
line per outcome.

## POST /game/launch

Presses Play in the in-process launcher, like clicking Play. No body is read; runs on the game thread. `200` JSON
`{"ok":true,"phase":"launcher","launch":"started"}` when accepted (the app then builds to `mainMenu`); `409` JSON `the
game is already past the launcher` (`mainMenu`/`inGame`), `the game is not in a launchable phase (phase: unknown)`, or
`the launcher is already launching or exiting` (a second call while pending/exiting never presses Play again); `503`
JSON `the launcher Play path is unavailable: ...` when the launcher UI was not seen, the handler did not resolve, or
it faulted; dispatcher `503` on a stalled pump; client abort cancels with no response.

## POST /game/quit

Requests a clean engine exit through the menu's `SDL_QUIT` path, not a process kill. No body is read; runs on the game
thread. The handler arms the quit (checking phase and exit support), answers `200`, then a second game-thread job
pushes `SDL_QUIT` after the response is written; the process ends on the next pump tick. `200` JSON
`{"ok":true,"phase":"launcher|mainMenu|inGame", "quit":"requested"}` when armed (a second call while armed answers the
same `200` and its commit pushes the event); `503` JSON `the game state is unavailable: the phase could not be read`,
or `the clean exit path is unavailable: the engine's SDL_PushEvent did not resolve`; dispatcher `503` if the pump does
not run the arm job (nothing armed). A client abort while the 200 is written skips the commit; the quit stays armed
and the next POST arms/commits.

## POST /game/return-to-menu

Returns an `inGame` session to the main menu through the engine's Quit to Menu action, so `POST /game/load` can load
again without restarting. No body is read; runs on the game thread. The handler calls the engine entry, then polls
status (250 ms read wait, 15 ms between polls) until the phase is `mainMenu` and answers only then; each poll read
publishes the status snapshot. `200` JSON `{ "ok": true, "phase": "mainMenu" }`.

Status codes: `409` JSON `the game is not in a loaded session (phase: launcher)` or `(phase: mainMenu)`; `503` JSON
`the game state is unavailable: the phase could not be read`, `the return-to-menu path is unavailable: the engine's
quit-to-menu entry did not resolve or faulted`, `the session did not return to the main menu within 20 s`, or
dispatcher `503` on a stalled pump/full queue. A request while the first transition is pending on the same live
session does not call the engine entry again.

## POST /game/screenshot

Captures the currently presented frame and writes a PNG at 720p, 1080p or native backbuffer size, atomically
overwriting any file at that path. Body (both required strings): `{ "res": "720p", "path": "shot.png" }`. `res` is
exactly `"720p"` (1280x720), `"1080p"` (1920x1080) or `"native"` (actual backbuffer size). `path` must end in `.png`
(case-insensitive, at least one character before it; `.png` is never appended); unknown properties are ignored. `200`
JSON `{ "ok": true, "res": "720p", "path": "D:\\Screenshots\\shot.png", "width": 1280, "height": 720 }`;
`width`/`height` are the PNG dimensions (`native` = source frame size). The `native` image grid is also the
coordinate grid for `POST /game/input/mouse`: take `(x, y)` straight from a `native` screenshot (origin top-left,
client/render pixels; at 192 DPI with EngineFixes `gui_scale` 1.5 the grid is still the physical render/client
pixels, so no logical/gui_scale scaling is applied).

Path rules (checked on the HTTP thread and again natively): `path` is UTF-8, non-empty, at most 512 bytes. Refused
`400`: NUL/control chars, wildcard chars (`* ? " < > |`), a colon outside a leading `X:` drive prefix, empty/`.`/`..`
segments, a trailing separator, Windows reserved device names (`CON`, `PRN`, `AUX`, `NUL`, `COM1`-`COM9`,
`LPT1`-`LPT9`, with or without extension), rooted paths without a drive letter, UNC paths and device paths. A relative
path resolves under `<active user dir>\Screenshots\<path>` (both separators; the active user directory includes a mod
`user_dir` mount, not the save folder); `Screenshots` is created when writing, and a missing nested subfolder is a
`500` write failure. An absolute path must be a local drive path (`X:\...`) not at or under the game install
directory, with its parent already existing. Reparse points on any existing segment, or a reparse-point `Screenshots`
root, are refused `400`.

The Present hook copies the backbuffer before the original Present: the image is the complete frame and needs no
window focus or foreground state as long as frames present. No phase gate (launcher, mainMenu, inGame all present
through the same path). Before the first Present or with no valid renderer/device, `503`; a device lost/resetting
while armed answers `503` and skips the capture. `native` copies 1:1; `720p`/`1080p` preserve aspect ratio inside the
target with centered black bars, resampling and WIC PNG encoding on a background thread, forcing opaque alpha. The
encoder writes a temp file in the destination directory then replaces the target with one `MoveFileExW`; on failure
the temp file is deleted and an existing target is left untouched.

Threading: the HTTP thread validates the body (relative path: reads the active user directory on the game thread, 500
ms wait, for the reply path), submits on the game thread (500 ms wait), then polls every 15 ms (250 ms wait per poll)
until done or a 3 s deadline; on deadline, client abort or an unavailable poll it cancels the job. A second request
while a job is armed or encoding answers `409`; a finished job is reaped by the next submit. An encode already in
progress after cancel may still write its file; a later poll of the abandoned id answers unknown.

Status codes: `400` malformed body, bad/missing/empty `res` or `path`, unknown `res`, a path not ending `.png`, or a
refused path (including under the game install, a reparse point, or a native refusal); `409` JSON `another screenshot
is in progress`; `503` JSON `the renderer has not presented a frame yet`, `the renderer is lost or resetting; retry`,
`the game's active user directory did not resolve`, `no frame was captured within 3 s; the capture was cancelled`, or
`the screenshot job is no longer active`; `500` JSON `the screenshot frame could not be captured`, `screenshot was
captured but could not be written`, or an unexpected handler error; dispatcher `503` on stalled pump/shutdown; client
abort cancels with no response.

## GET /game/events/active

Lists displayed events waiting for a choice, in display order, with live rendered text. `200` JSON:

```json
{ "ok": true, "events": [
  { "id": "e1-1", "event": "hearthlight.2", "eventId": 1040002, "kind": "character",
    "title": "A Wayside Hearth", "description": "The guests have gathered by the fire.",
    "character": { "id": 42, "name": "Ada" }, "province": 7, "windowVariant": 0,
    "options": [ { "index": 0, "text": "Share the meal" }, { "index": 1, "text": "Bid them farewell" } ] }
] }
```

- `id` is an opaque plugin-owned string, stable for the same window across GETs and unique among active events; pass it
  to `POST /game/events/choice`.
- `event`/`eventId` are the engine's identity fields copied unchanged when present. For a runtime CK2NET-registered
  event (engine fields empty), the host's registered name/id fill them (an engine value wins); a script-loaded event's
  fields can carry its source file and line rather than `namespace.id`/numeric id. Both are omitted when neither side
  knows the identity.
- `kind` is `character`, `long_character`, `narrative`, `letter`, `province`, `diploresponse`, `unit` or `society_quest`
  (omitted when unknown). `title`/`description` are the rendered text of the window elements (UTF-8, `""` when
  absent), never re-resolved from localisation keys. `character` (`{"id","name"}`) is the receiver when readable;
  `province` is a best-effort id; both omitted otherwise. `windowVariant` is `0` for a normal event window.
- `options` is in on-screen order: `{ "index": <0-based>, "text": "<rendered label>" }`; hidden or filtered options are
  not listed. `index` is the value `POST /game/events/choice` takes. `tooltip` is omitted by default; with
  `?tooltips=1` each scripted option carries `"tooltip": "<rendered text>"` (`""` when it has no tooltip line, e.g.
  `hidden_tooltip`), a default acknowledgement option omits it, and if the builder did not resolve it is omitted for
  every option (still `200`). `tooltips` accepts `1`/`0`/`true`/`false` (case-insensitive); else `400` on the HTTP
  thread.
- Default acknowledgement windows with zero scripted options still list one option `{ "index": 0, "text": "<drawn
  label>" }`: a message window's `Message_Ok` (live label, fallback `"OK"`) or the succession dialog's
  `proceed_button` (fallback `"So be it"`). The succession entry has no `event`/`eventId`/`kind`/`windowVariant`; its
  title/description come from `header_label`/`dead_desc_text`. A zero-option window whose button is hidden/absent
  keeps `options: []`.
- Tokens are never reused: stable while the window lives, refreshed on a new showing or after a consumed choice. The
  token table clears when the world/idler changes, the phase leaves `inGame`, or on save/load. Cap: 32 displayed
  windows (beyond it, `503`). Rendered strings are clamped to 4096 bytes before decoding (truncated, not failed).

Status codes: `200` with `events: []` when inGame has no displayed events (including before the window list exists);
`400` malformed `tooltips`; `409` JSON naming the phase when not `inGame` (launcher, mainMenu, unknown), matching
`/game/event` and `/game/time`; `503` engine unavailable/fault, list too large (4 MiB cap), or dispatcher timeout.
The native read runs on the game thread and copies plain ints and UTF-8 strings only.

## POST /game/events/choice

Answers one displayed option for an event id from `GET /game/events/active`. Body: `{ "event": "<id from
/game/events/active>", "option": 0 }`. `event` must be a non-empty string and `option` a non-negative plain JSON
integer (`1.0`, `"0"`, `null` and negative values refused). Malformed JSON or wrong types are `400` JSON on the HTTP
thread and nothing is queued. `200` JSON `{ "ok": true, "event": "e1-1" }`.

- `404` JSON for an unknown, already consumed or stale id (event closed, dismissed/replaced, or session changed);
  nothing is selected.
- `400` JSON when `option` is outside the current visible option list; the token stays valid.
- `409` JSON naming the phase when not `inGame` (launcher, mainMenu, unknown).
- `503` JSON when the engine is unavailable, refused the command or faulted, or the dispatcher timed out.
- The token is consumed before the engine call: a second POST for the same id answers `404`. On success the window's
  ready state clears; it disappears from the next GET and any chained event appears as a fresh entry. If an engine
  failure after consumption leaves the window live, that window is hidden from GET and unselectable until the engine
  closes it; retrying does not work.
- When option 0 is a default acknowledgement option (Message_Ok or succession proceed entries above), the route replays
  that drawn button's engine action instead of a scripted option; status mapping unchanged. Native selection runs on
  the game thread; only plain values cross.

## GET /game/decisions

`GET /game/decisions[?character=<id>][&tooltips=1]` lists decisions with the engine's evaluated `potential` and
`allow` and, for targeted decisions, valid target ids. `?character=<id>` is a positive decimal character id (default
active player); `?tooltips=1` adds row hover strings. `200` JSON:

```json
{ "ok": true, "character": { "id": 42, "name": "Ada" }, "decisions": [
  { "name": "hearthlight_tend_the_hearth", "kind": "personal", "potential": "true", "allow": "true",
    "tooltips": { "description": "Tend the wayside hearth...",
      "effects": "Spend gold and piety to light the hearth.",
      "conditions": "\u00a7YConditions\u00a7W:\n   (\u00a7G*\u00a7!) Requires 10 gold, 5 piety, no command and no active regent.",
      "highPriority": "Mark decision as important" } },
  { "name": "hearthlight_welcome_traveller", "kind": "targeted", "potential": "true",
    "allow": "false", "targetCount": 0, "targets": [] }
] }
```

- `name` is the script key; `kind` is `personal`, `plot`, `society`, `offmap`, `dynasty`, `vassal`, `holy_order`,
  `targeted` (`targetted_decisions`/`targeted_decisions`), `title`, `settlement`, `trade_post`, `fort` or `hospital`.
- `potential`/`allow` are `"true"`, `"false"` or `"error"`. Character-scoped kinds use the engine's evaluators in a
  clean character context; `"error"` means the clause faulted or did not resolve. Non-character kinds (`title`,
  `settlement`, `trade_post`, `fort`, `hospital`) need a title/holding scope: listed with
  `"potential":"error","allow":"error"` and no target fields.
- For `targeted`, `potential` is `from_potential` in the deciding character's scope; when true, candidates come from the
  engine's enumerator and each is evaluated in its own scope with FROM = deciding character. `targetCount` is total
  candidates, `targets` their ids capped at 64, `allow` is `"true"` if at least one target is valid, `"false"` if
  none, `"error"` if evaluation faulted and none was valid. Candidate ids are not de-duplicated: a character in two
  source vectors is listed twice, matching the engine. `targets` is the clause-passing subset of the filter
  candidates, not the set `POST /game/decisions/{name}` accepts (POST never checks the filter).
- `character` is the resolved listing character (`id`, `name`).
- With `?tooltips=1`, each character-scoped decision carries `tooltips` with up to four rendered strings: `description`
  (name row hover), `effects` (select button hover), `conditions` (info icon hover, with localised
  `CONDITIONS`/`MODIFIERS` headers and `U+00A7` colour codes as the UI renders them), `highPriority`
  (`HIGH_PRIO_ON`/`HIGH_PRIO_OFF`: "Mark decision as important" / "Mark decision as not important"). A C# `Decision.Allow` condition
  describes nothing unless the mod sets `Decision.AllowTooltip` (an engine trigger tooltip). Non-character sections
  omit `tooltips`. Tooltip text can differ between reads. If the native runtime did not resolve or a builder faults,
  `tooltips` is omitted for affected decisions (all when unwired); the list still answers `200`. `tooltips` accepts
  `1`/`0`/`true`/`false` (case-insensitive); else `400` on the HTTP thread.

Status codes: `200` above (per-decision faults are `"error"` in a `200`); `400` bad `character=` (`character must be a
positive integer id`), bad `tooltips=` (`tooltips must be true or false`) or malformed query; `404` `no live character
with id <id>`; `409` JSON naming the phase when not `inGame`; `503` route bodies unresolved, manager/active player
unavailable, 2048-decision cap or 8 MiB buffer cap (`the decision list is too large to read`), or dispatcher timeout.
The native read runs on the game thread and copies plain values and UTF-8 strings only; buffer grows up to 8 MiB.

## POST /game/decisions/{name}

Takes a decision for the active player through the engine's click path. Optional JSON body (or `?target=<id>`) names a
target for a targeted decision: `{ "target": 42 }`; empty body or `{}` is a self decision. A non-integer, zero,
negative, string or boolean target is `400` on the HTTP thread. `{name}` is required and at most 256 characters (`POST
/game/decisions` or a trailing slash gets the dispatcher's `404`/`405`). `200` JSON `{ "ok": true, "decision":
"hearthlight_tend_the_hearth", "character": 42 }`, `target` present only when supplied. `200` means the engine
accepted the command, not that its effect finished; read state again after a tick.

Gating: the route finds the decision by name and evaluates the same gates the list reports (targeted: `from_potential`
for the taker, then `potential` and `allow` for the target; self: `potential` and `allow` for the player). A false or
faulting gate answers `409` and submits nothing. The take path never checks the target filter or the GET candidate
list (a live target outside the filter is accepted when its clauses pass). A targeted decision with no target answers
`400`.

Status codes: `400` name too long/empty, malformed body, bad target, or targeted without target; `404` `no decision
named <name>` or `no live character with id <id>`; `409` not `inGame`, or `decision <name> is not currently allowed
for this character[ and target]`; `503` engine unavailable, route bodies unresolved, manager missing, command
refused/faulted, or dispatcher timeout.

## GET /game/character/{id}

`GET /game/character/{id}[?fields=a,b,c]` returns one live character's copied plain values. `{id}` is a positive
decimal character id. Without `fields=` all fields return; `fields=` narrows to the named fields (plus `"ok":true`).
Canonical names are camelCase; snake_case (`is_female`, `in_command`, `primary_title`, `capital_holding`, ...) is
accepted case-insensitively. `200` JSON:

```json
{ "ok": true, "id": 42, "name": "Ada", "age": 33, "birthday": "10620715",
  "isFemale": false, "isAlive": true, "isLanded": true, "inCommand": false, "tier": 3,
  "culture": "norse", "religion": "catholic",
  "primaryTitle": { "id": 108000, "name": "k_norway", "tier": 3 },
  "liege": { "id": 5, "name": "King Olaf" },
  "capitalHolding": { "id": 160001, "name": "c_oslo", "tier": 2 },
  "traits": ["genius", "brave"], "modifiers": ["studying_hard"],
  "flags": ["do_not_disturb"], "gold": 150, "prestige": 2.5, "piety": 1.2, "score": 4.3,
  "diplomacy": 8, "martial": 9, "stewardship": 10, "intrigue": 7, "learning": 12 }
```

- `id`, `name`, `age`, `birthday` (`YYYYMMDD` or `null`), `isFemale`, `isAlive`, `isLanded`, `inCommand`, `tier` (1..5),
  `culture`, `religion` (script keys).
- `primaryTitle` (`{id,name,tier}` or `null`), `liege` (`{id,name}` or `null`; an independent ruler may resolve to
  itself), `capitalHolding` (`{id,name,tier}` or `null`).
- `traits`, `modifiers`: script names (`genius`, `studying_hard`). `flags`: the character's interned flag names
  verbatim, so `set_character_flag = do_not_disturb` and `SetFlag("do_not_disturb")` both report
  `"do_not_disturb"` (a script `flag@target` entry keeps its target suffix). Console `set_char_flag <flag>
  [charId]` stores its argument verbatim; pass the plain `<flag>` name to match a plain script flag or `HasFlag`.
- `gold` is the Q15 treasury / 32768; `prestige`, `piety`, `score` are thousandths / 1000, unrounded. `diplomacy`,
  `martial`, `stewardship`, `intrigue`, `learning` are engine attribute totals (floored at 0).

Status codes: `200` above; `400` bad id, empty `fields=`, unknown field (`unknown field '<name>'`) or malformed query;
`404` `no live character with id <id>`; `409` JSON naming the phase when not `inGame`; `503` route unwired/unresolved,
engine fault, buffer cap (8 MiB), or dispatcher timeout. Native read runs on the game thread. Field counts are capped
when decoded (2048 traits / 4096 modifiers / 4096 flags); an over-cap list comes back empty, not an error.

## GET /game/character/{id}/opinion/{otherId}

Reads character `{id}`'s opinion of `{otherId}` (what `opinion = { who = X }` compares) plus active opinion-modifier
rows on that pair. Both ids are positive decimal character ids. `200` JSON:

```json
{ "ok": true, "id": 42, "other": 7, "opinion": 37,
  "modifiers": [ { "name": "hearthlight_shared_meal", "value": 10, "count": 1 } ] }
```

`opinion` is the combined engine total clamped to -100..100, and 100 when both ids are the same character (traits,
religion and relations contribute, not only modifiers). `modifiers` lists active rows only: definition script `name`,
opinion `value`, stacked `count`; no active rows gives `"modifiers":[]` (row expiry/origin not exposed). Status codes:
`400` bad id/other id; `404` either id has no live character (`no live character with id <id>`); `409` not `inGame`;
`503` route unwired, engine fault, buffer cap (1024 rows / 8 MiB), or dispatcher timeout.

## GET /game/title/{id}

Returns one landed title's plain values and built building list. `{id}` is a positive decimal title id or literal
`capital` for the active player's capital holding; `?capital=true` selects `capital` regardless of the path id,
`?capital=false` forces the numeric id. `capital` uses the `capital_holding` link, the same link
`Character.CapitalHolding` exposes (see [ck2net.md](ck2net.md)). `200` JSON:

```json
{ "ok": true, "id": 160001, "name": "c_oslo", "tier": 2, "holder": 42, "province": 274,
  "buildings": [ { "building": "hl_wayside_hearth", "present": true } ] }
```

- `id` is the resolved title id; `name` the title key (`""` unreadable); `tier` is 1..5 (barony..empire, `0` unknown);
  `holder` the holder character id or `null`.
- `province` is the county province id, read only when `tier` is 2 County; every other tier answers `0`. A
  barony/holding answers `0` (including `capital`) because the engine's title-to-province getter reads a barony's
  province through its county, not the barony itself. Matches `Title.Province` (ABI 56).
- `buildings` lists built buildings in engine vector order: `{ "building": "<script name>", "present": true }`
  (`present` always true; absent buildings not listed); cap 4096.

Status codes: `400` id neither positive decimal nor `capital`, bad `?capital=`, malformed query; `404` `no live title
with id <id>` or `no capital holding for the active player`; `409` not `inGame`; `503` route unwired
(pool/record/building vector or capital context unresolved), buffer cap, or dispatcher timeout.

## POST /game/title/{id}/building

Grants or removes one building on a title's holding without the UI. `{id}` is the same target as the GET (`capital`,
positive decimal id, or any id with `?capital=true`). Body `{ "building": "hl_wayside_hearth", "add": true }`;
`building` is a non-empty script name (trimmed, max 256 characters), `add` a JSON boolean (`true` grants, `false`
removes). `200` JSON `{ "ok": true, "id": 160001, "building": "hl_wayside_hearth", "add": true, "present": true }`;
`id` is the resolved title id, `present` the state read back (`true` after grant, `false` after remove). Repeated
grants/removes of the same state converge without error. Pre-write refusals (unknown building, unwired
registry/writer, holding-type refusal) change nothing; a post-write read-back mismatch answers `503` and the write may
have happened.

Status codes: `400` bad target id/capital query, empty/missing/invalid body, missing/over-long `building`, non-boolean
`add` (HTTP thread); `404` unknown title/capital or `no building named <name>`; `409` not `inGame`; `503` route
unwired, engine refused/faulted, read-back mismatch, or dispatcher timeout.

## GET /game/minor-titles

Three routes share one native call: `GET /game/minor-titles` lists every minor title the title database declares; `GET
/game/character/{id}/minor-titles` lists those a live character holds (same shape plus `"character": <id>`); `POST
/game/character/{id}/minor-title` grants or revokes one. `200` JSON for a list:

```json
{ "ok": true, "count": 2,
  "titles": [ { "name": "title_regent", "ordinal": 24, "allowedToHold": true, "allowedToGrant": true } ] }
```

The character list includes only titles whose ordinal byte is nonzero for that character. `ordinal` is the
definition's ordinal; `allowedToHold`/`allowedToGrant` say whether the definition carries that clause (its truth is
evaluated by the engine, not this route). Write body `{ "title": "title_court_healer", "grant": true }`; `title` is
non-empty, at most 256 non-space printable ASCII chars, `grant` a JSON boolean. `200` JSON `{ "ok": true, "character":
4242, "title": "title_court_healer", "ordinal": 62, "held": true }`; `ordinal` the resolved definition's, `held` the
state read back (`true` after grant, `false` after revoke). A title already in the requested state is untouched and
answers the same state. A grant runs the engine's own title grant, so the title definition's reward side effect
applies (for example `title_court_healer` raises the character's prestige by +20); revoking restores the held state
but does not revert that reward. Callers staging state with this route should expect the grant's side effect to
persist.

Status codes: `200` above; `400` bad character id, empty/missing/invalid JSON body, bad `title` or non-boolean
`grant`; `404` unknown character (`no live character with id <id>`) or unknown title on a write (`no minor title named
<title>`); `409` JSON naming the phase when not `inGame`; `503` route unwired, database/vector unreadable, writer
refused/faulted, read-back mismatch, buffer cap, or dispatcher timeout.

## GET /game/rulers

`GET /game/rulers[?government=<type>&independent=<bool>&limit=<n>]` searches live landed rulers; walks characters,
never titles, so a ruler with several titles appears once. Query values (validated on the HTTP thread):
- `government=<type>`: case-insensitive match on the definition's script name (e.g. `merchant_republic_government`,
  `feudal_government`, any mod government) or group name (`feudal`, `republic`, `theocracy`, `tribal`, `nomadic`);
  1..64 chars from `[A-Za-z0-9_]`; else `400`. Unknown type matches nothing (`200`, zero rulers).
- `independent=<bool>`: `true`/`false`/`1`/`0`; restricts to independent (`liege` link self) or non-independent; else
  `400`. `limit=<n>`: integer 1..1000 (default `100`); else `400`.
- Bare `GET /game/rulers` lists independent rulers (`independent=true`). With `government=` present and `independent=`
  absent, every matching landed ruler is searched, vassals included (so a patrician vassal can be found); add
  `independent=true/false` to narrow.

`200` JSON:

```json
{ "ok": true, "count": 1, "total": 1,
  "rulers": [
    { "id": 10, "name": "Doge Ordelafo", "age": 44, "isFemale": false, "tier": 4,
      "primaryTitle": { "id": 108000, "name": "k_venice", "tier": 4 },
      "realm": { "id": 10, "name": "Doge Ordelafo" },
      "independent": true, "government": "merchant_republic_government",
      "governmentGroup": "republic", "isPatrician": false }
  ] }
```

`count` = returned (`<= limit`); `total` = matching before the cap; ordered by character id ascending. `id`, `name`,
`age`, `isFemale`, `tier` are character fields; `primaryTitle` is `{id,name,tier}` or `null`; `realm` is `{id,name}`
of the top liege (itself when independent) or `null`; `independent` is the liege-link self test;
`government`/`governmentGroup` are engine definition/group names (`none` when no group); `isPatrician` is the engine's
test (find patricians via a republic government with `isPatrician:true`).

Status codes: `400` malformed `government`, non-boolean `independent`, `limit` outside 1..1000; `409` JSON naming the
phase when not `inGame`; `503` route unwired, world vector unreadable, engine fault, buffer cap, or dispatcher
timeout. No `404` (no id in the route; unmatched government is an empty `200`).

## POST /game/character/{id}/play

Switches the active local player to character `{id}` through the engine's console `play <id>` handler. No body is read
(empty or any JSON body ignored); `{id}` a positive decimal id. `200` JSON `{ "ok": true, "player": { "id": 10,
"name": "Doge Ordelafo" } }`; `player` is the active-player pair `GET /game/status` reports after the switch (the same
job publishes the status snapshot). After the switch, routes resolving the active player follow the new one: events
fire in the new player's scope, decisions evaluate/take for the new player (`?character=`/`target` still override),
`/game/title/capital` resolves the new capital; the previous character becomes AI-controlled. `inGame` only (the
`mainMenu` console reset branch is not run).

Status codes: `400` bad id (HTTP thread); `404` `no live character with id <id>`; `409` not `inGame`; `503` console
play handler/by-id lookup unresolved (refused before any engine call), handler faulted, engine validity/playability
gates leave the player unchanged, or dispatcher timeout.

## POST /game/console

Runs one console line through the engine's console executor on the game thread, as if typed into the console window,
and returns the engine's result text. Fastest setup path (`add_trait <trait> [charId]`, `cash`/`wealth <n>`,
`marry_anyone`, `play <id>`, `game_paused <true|false>`, `game_speed <n>`, `event <ns>.<id> [charId]`; `help` lists
this build's commands). Body `{ "command": "wealth 1000" }`.

`command` is a required JSON string: empty/all-space `400` (`command is required`); non-string/ null/absent `400`; any
char outside printable ASCII `0x20..0x7E` `400` (`command must be printable ASCII`); over 512 chars/bytes `400`
(`command is too long (max 512 bytes)`); empty/invalid/ non-object JSON `400`. The line is sent verbatim (spaces not
trimmed; each space ends a token, empty tokens kept). Outside `inGame`: `409` JSON naming the phase, no engine call.
`200` JSON `{ "ok": true, "command": "wealth 1000", "output": "Command broadcasted" }`; `ok` is the engine's result
flag, `output` its result text (Windows-1252 to UTF-8, may be empty). An unknown command, wrong argument count or
other engine refusal is `200` with `ok:false` and the engine's error text in `output` (e.g. `Unknown command`); only
malformed requests are `400`. `ok:false` is not proof that nothing happened: a command can take effect and still
report the engine's result flag false (e.g. `charinfo` answers `200` `ok:false` with output `More info about
characters, titles, events, etc. is now enabled.`).

Kind 0/1 commands (`play`, `add_trait`, `charinfo`, `give_title`, `nickname`, `game_speed`, `game_paused`, ...) run
synchronously and have taken effect when the reply arrives. Kind 2 (`event`, `decision`, `age`,
`add_diplomacy`/`add_stewardship`/`add_learning`/`add_intrigue`/`add_martial`, `cash`/`wealth <n>`, `piety`,
`prestige`, `kill`, `capital`, ...) answer `Command broadcasted` and queue the command for a later tick: `200
{"ok":true,"output":"Command broadcasted"}` means queued, not applied - read state again after a tick. Engine gates
apply unchanged (Ironman: `Commands disabled during Ironman mode`; multiplayer cheats; developer-only). `set_char_flag
<flag> [charId]` stores the name verbatim: pass the plain `<flag>` name that `HasFlag` and plain script
`has_character_flag = <flag>` use, and the suffixed key only for a script's `flag@target` form. `clr_char_flag`
uses the same key.
`gold`/`add_gold`/`give_minor_title` are not console commands here (`200 ok:false` "Unknown command"); use `POST
/game/character/{id}/minor-title`. This build's console save command is `save_without_ironman <name>`; `save` is
`Unknown command`. Only run commands you mean on that save.

Status codes: `200` above; `400` malformed command/body (HTTP thread, no job); `409` not `inGame`; `503` JSON `the
console command could not be run: the console engine is unavailable` (no console window/table, human record or
executor unresolved, or faulted), `the console output is too large to read` (64 KiB buffer; the line already ran once
and is not run again), or dispatcher timeout. A command executes at most once per POST; concurrent POSTs queue FIFO
and serialize.

## POST /game/input/key

Pushes a synthetic key through CK2KEYBIND into the engine's own SDL input path on the game thread, so UI tests drive hotkeys, menus and shortcuts without OS input or window focus. Body is a JSON object; `key` is required and `action`/`modifiers` are optional:

```json
{ "key": "F10", "action": "tap", "modifiers": ["ctrl", "shift"] }
```

- `key` is one case-insensitive chord-vocabulary key name: single letters `A`-`Z` (the physical letter key; use `modifiers` for Shift), digits `0`-`9`, `ESCAPE`, `ENTER`, `SPACE`, `TAB`, `BACKSPACE`, `DEL`, `INSERT`, `HOME`, `END`, `PAGE_UP`, `PAGE_DOWN`, `LEFT`, `RIGHT`, `UP`, `DOWN`, `F1`-`F12`, `KP_ENTER`, `MINUS`, `EQUALS`, `LEFT_BRACKET`, `RIGHT_BRACKET`, `BACKSLASH`, `SEMICOLON`, `APOSTROPHE`, `GRAVE`, `COMMA`, `PERIOD`, `SLASH`. It must be 1..32 printable ASCII characters; an unknown name is `400` (`unknown key '<name>'`). Unknown properties are ignored.
- `action` is `"tap"` (default when omitted/null), `"down"` or `"up"`; anything else is `400`.
- `modifiers` is an array of `"ctrl"`, `"shift"`, `"alt"` (omitted/null = none; duplicates OR); else `400`. Modifiers travel in the SDL event's `SDL_Keymod` and as the matching modifier scancodes in the `SDL_GetKeyboardState` view while the key is held; the engine's GUI event struct has no modifier field, so vanilla GUI matching stays modifier-blind (Shift controls the character text it emits) while CK2KEYBIND's exact-set chords see the full combination.
- `tap` pushes `SDL_KEYDOWN` (plus `SDL_TEXTINPUT` for a character key) and holds the key in the keyboard-state view for two pump ticks, then pushes `SDL_KEYUP` and releases the hold; no sleeps. `down` pushes `SDL_KEYDOWN` (+ text) and holds until an `up` for the same key (the event's modifiers come from the hold when one exists); `up` pushes `SDL_KEYUP` and releases the hold. A character key is a letter, digit, printable punctuation key or `SPACE`: it delivers `SDL_TEXTINPUT` with the unshifted/shifted glyph (Shift picks the shifted glyph; Ctrl/Alt/Gui emit no text), so the engine pump builds a character event (`is_character=1`); named keys deliver code events (`is_character=0`). Pushed `SDL_KEYDOWN`/`KEYUP`/`TEXTINPUT` events flow through the normal `SDL_PollEvent` chain, so the CK2KEYBIND menu-open/capture gates and CK2UI keyboard capture treat them exactly like hardware keys. The engine pump drains SDL's queue regardless of window focus; SDL_PushEvent enqueues into that queue without needing foreground focus. Pointer/mouse injection is `POST /game/input/mouse`.

Validated on the HTTP thread before any game-thread job (bad body/key/action/modifiers are `400` and reach no game work; key-name resolution, UTF-8 and injection limits are checked natively). `200` JSON describes what was pushed:

```json
{ "ok": true, "key": "F10", "action": "tap", "modifiers": [],
  "scancode": 67, "events": { "keydown": 1, "keyup": 0, "text": 0 },
  "scheduledKeyups": 1, "character": false }
```

`scancode` is the resolved SDL2 scancode; `events` counts the SDL events queued by this call; `scheduledKeyups` counts key releases still pending on later pump ticks; `character` is true when the key also queues `SDL_TEXTINPUT`. `200` reports what was accepted into SDL's queue, not what the engine later consumes (an open menu or armed capture may swallow it exactly as for real keys). Status codes: `400` malformed body, missing/non-string/empty/over-long key, non-printable key, bad action or modifier, unknown key (native), or a native invalid-key refusal; `503` CK2KEYBIND unavailable (DLL missing, ABI mismatch, not loaded, plugin reports unavailable), `SDL_PushEvent` unresolved, the SDL_GetKeyboardState/event-pump hooks for a hold or tap unavailable, `SDL_PushEvent` refused the event, the synthetic hold table is full (32 keys), an engine fault, or dispatcher timeout. Fail-closed: nothing is rolled back after a partial push.

## POST /game/input/text

Types committed text into the focused field through CK2KEYBIND's SDL path, one `SDL_TEXTINPUT` per UTF-8 codepoint. Body `{ "text": "hello" }`.

`text` is a required JSON string: empty/null/missing, a non-string, a NUL character, invalid UTF-8, or over 1024 UTF-8 bytes is `400`. Validated on the HTTP thread; the native call pushes the events on the game thread. Like real typing, the events pass through the normal `SDL_PollEvent` chain (menu/capture/CK2UI capture gates apply), and the engine pump reads the first codepoint of each event (ASCII and 2-byte UTF-8 codepoints on this build; an event carries one codepoint up to 4 UTF-8 bytes). `200` JSON:

```json
{ "ok": true, "text": "hello", "events": { "keydown": 0, "keyup": 0, "text": 5 } }
```

Status codes: `400` malformed body or invalid text, or a native invalid-text refusal; `503` CK2KEYBIND unavailable, `SDL_PushEvent` unresolved/refused, engine fault, or dispatcher timeout. To focus a field or confirm/execute, use `POST /game/input/key` for named keys such as `ENTER`, `TAB`, `BACKSPACE` and `ESCAPE`.

## POST /game/input/mouse

Moves a virtual pointer and injects synthetic SDL mouse events through CK2KEYBIND on the game thread, so UI tests
click, hover, drag and scroll without taking over the user's cursor or window focus. Body is a JSON object; `x` and
`y` are required, the rest optional:

```json
{ "x": 285, "y": 40, "action": "click", "button": "left", "clicks": 1, "delta": 0 }
```

- `x`/`y` are client-area/render pixels, origin top-left, the exact pixel grid of `POST /game/screenshot` `native`
  at the current render/client size (take coordinates straight off a native screenshot; identical to the old
  `clientclick` helper's client coordinates). They are passed raw to the engine, whose hit testing works in scaled
  pixel space (`gui_scale` is already multiplied into element placements), so no logical/gui_scale conversion is
  applied. At 192 DPI with EngineFixes `gui_scale` 1.5 a 2560x1080 screenshot is still 2560x1080 coordinates. After
  a window resize, coordinates are in the new render/client pixel grid that `native` returns. Required JSON
  integers; negative, non-integer, missing/non-string body is `400`; a point outside `[0, width) x [0, height)` of
  the sampled render grid is `400` (never clamped).
- `action` is `"move"` (hover/tooltip), `"click"` (default), `"down"`, `"up"` or `"wheel"`; anything else is `400`.
- `button` is `"left"` (default), `"right"` or `"middle"`; anything else is `400`.
- `clicks` is an integer 1..8 (default 1). A `click` pushes one down/up pair per click without an intervening
  motion, so a second press reaches the engine's double-click path; the SDL event's clicks byte reports the index.
- `delta` is the wheel notch count, an integer -32..32; required and non-zero for `"wheel"`, ignored otherwise.
  Positive is wheel-up/away from the user (SDL 2.0.5 convention).

The native call sets a virtual pointer position in the engine mouse getter (`0x140C842F0`) and in the
`SDL_GetMouseState` view, pushes a leading `SDL_MOUSEMOTION` (so hover routing, the pump's double-click latch and
CK2UI's pointer routing/tooltip gate see it) and queues the button/wheel events for the pump tick after next, so the
engine's view tick refreshes its hovered control from the new pointer position before the press arrives; they then
enter SDL's queue through the normal `SDL_PollEvent` path. The real OS cursor is never moved (`SetCursorPos`/
`mouse_event` are not called) and the window does not need focus (works unfocused, background and focused). Events
carry a sentinel `which`; a real mouse event clears the virtual pointer and drops pending events so the user regains
control. An unfocused edge click does not start a cursor edge pan because EngineFixes' `edge_pan_focus` gate clears
the window-active flag around the camera update. `200` JSON:

```json
{ "ok": true, "x": 285, "y": 40, "action": "click", "button": "left", "clicks": 1, "delta": 0,
  "events": 1, "scheduled": 2, "renderWidth": 2560, "renderHeight": 1080, "pointerActive": true }
```

`events` counts the SDL mouse events pushed immediately by this call (the leading motion); `scheduled` counts the
button/wheel events queued for a later pump tick (`move`: 0; `click`: `2 * clicks`; `down`/`up`/`wheel`: 1);
`renderWidth`/`renderHeight` are the render grid used for bounds; `pointerActive` is true while the virtual pointer
is active. Same coordinate/action/button/clicks/delta
validation happens on the HTTP thread (`400`, no game-thread work) and again natively. Status codes: `400` malformed
body, missing/bad coordinates, unknown action/button, bad clicks/delta, a native `InvalidPointer` refusal, or an
out-of-bounds point; `503` CK2KEYBIND unavailable (DLL missing, ABI mismatch, not loaded), the render grid not sampled
yet (no Present frame), the mouse-getter/`SDL_GetMouseState`/`SDL_PushEvent` seam unresolved, `SDL_PushEvent` refused
the event, an engine fault, or dispatcher timeout. Fail-closed: a partial push is not rolled back; the reply is
`503`.

## GET /game/content

`GET /game/content` and `GET /game/content/{kind}` return the plugin's registration manifest: per mod and content kind
the declared/recorded/applied counts and item names/ids, whether content append and event-index rebuild ran, and each
mod's namespace ranges. Read-only; no body context and no game phase (launcher, mainMenu, inGame answer alike). Kind
filter: path segment (`/game/content/events`) or query (`/game/content?kind=events`); path wins; case-insensitive on
the canonical name or singular alias; the reply reports the canonical name; anything else is `400` on the HTTP thread.
Without a filter every mod's `kinds` array holds all forty-one kinds in this order, zero-filled; a filter narrows
only `kinds`, while `namespaces` stays. `holding_type` is modify-only (a fixed 9-slot array; only its `trigger` clause
can be rewritten) and is deliberately not a manifest kind: it never appears in `kinds`, `/game/content/holding_types`
is an unknown filter (`400`), and its clause install/refusal is a native log line only.

| canonical | alias | kind |
| --- | --- | --- |
| `events` | `event` | direct (`RegisterEvent`/`RegisterEventAt`) |
| `event_blocks` | `event_block` | direct (the mod's event id block) |
| `decisions` | `decision` | direct (`RegisterDecision`/`RegisterDecisionScoped`) |
| `buildings` | `building` | append window (`building`) |
| `event_modifiers` | `event_modifier` | append window (`event_modifier`) |
| `opinion_modifiers` | `opinion_modifier` | append window (`opinion_modifier`) |
| `minor_titles` | `minor_title` | append window (`minor_title`) |
| `job_titles` | `job_title` | append window (`job_title`) |
| `job_actions` | `job_action` | append window (`job_action`) |
| `council_positions` | `council_position` | append window (`council_position`) |
| `cb_types` | `cb_type` | append window (`cb_type`) |
| `mercenaries` | `mercenary` | append window (`mercenary`) |
| `culture_groups` | `culture_group` | append window (`culture_group`) |
| `cultures` | `culture` | append window (`culture`) |
| `religion_groups` | `religion_group` | append window (`religion_group`) |
| `religions` | `religion` | append window (`religion`) |
| `religion_modifiers` | `religion_modifier` | append window (`religion_modifier`) |
| `religion_feature_groups` | `religion_feature_group` | append window (`religion_feature_group`) |
| `religion_features` | `religion_feature` | append window (`religion_feature`) |
| `law_groups` | `law_group` | append window (`law_group`) |
| `laws` | `law` | append window (`law`) |
| `governments` | `government` | append window (`government`) |
| `retinue_subunits` | `retinue_subunit` | append window (`retinue_subunit`) |
| `wonders` | `wonder` | append window (`wonder`) |
| `wonder_upgrades` | `wonder_upgrade` | append window (`wonder_upgrade`) |
| `trade_routes` | `trade_route` | append window (`trade_route`) |
| `offmap_powers` | `offmap_power` | append window (`offmap_power`) |
| `offmap_policies` | `offmap_policy` | append window (`offmap_policy`) |
| `offmap_statuses` | `offmap_status` | append window (`offmap_status`) |
| `artifacts` | `artifact` | append window (`artifact`) |
| `bloodlines` | `bloodline` | append window (`bloodline`) |
| `objectives` | `objective` | append window (`objective`) |
| `execution_methods` | `execution_method` | append window (`execution_method`) |
| `succession_voting` | `succession_voting` | append window (`succession_voting`) |
| `council_voting` | `council_voting` | append window (`council_voting`) |
| `game_rules` | `game_rule` | append window (`game_rule`) |
| `nicknames` | `nickname` | append window (`nickname`) |
| `defined_text` | `defined_text` | bespoke builder after the applier |
| `traits` | `trait` | append window (`trait`) |
| `on_actions` | `on_action` | direct (`RegisterAction` listener / `AddActionEvent`) |
| `namespaces` | `namespace` | direct (`RegisterEventNamespace`) |

`200` JSON example (Hearthlight sample):

```json
{ "ok": true, "configured": true, "appendRan": true, "eventIndexRebuildRan": true,
  "eventIndexDirty": false, "modCount": 1, "mods": [ { "mod": "hearthlight",
    "kinds": [ { "kind": "events", "declared": 5, "recorded": 5, "applied": 5,
      "appendState": "not_applicable",
      "items": [ { "name": "hearthlight.1", "id": 1040001, "stage": "applied" } ] },
      { "kind": "buildings", "declared": 2, "recorded": 2, "applied": 2,
        "appendState": "appended", "items": [ { "name": "hl_wayside_hearth", "stage": "applied" } ] } ],
    "namespaces": [ { "name": "hearthlight", "kind": "namespace", "base": 1040000, "next": 1040005 },
      { "name": "hearthlight", "kind": "event_block", "base": 1050000, "next": 1050000 } ] } ] }
```

- Top-level `kind` only with a filter. `configured` is true once `Configure` finished; `appendRan` once the applier pass
  ran after registration (separate). `eventIndexRebuildRan` is true once a dirty event-index rebuild completed;
  `eventIndexDirty` is true while it waits (e.g. the index builder did not resolve).
- `declared` counts declaration attempts, `recorded` those accepted into the host registry/append window, `applied`
  those that reached the engine. Items upgrade in place: `stage` is `declared` (1), `recorded` (2) or `applied` (3);
  unknown `id` omits `id`. Events carry their event id; namespaces/event blocks their base id; others names only.
- A refused append leaves `recorded` positive and `applied` zero; if the append never ran, `applied` is zero everywhere.
  `appendState` per kind (shared by every mod): `not_applicable` (direct), `not_run`, `appended`, `refused`, `partial`
  (objects appended, finaliser failed), `none` (append ran with nothing declared).
- `namespaces`: explicit `namespace` entries (`base`, `next` one past the highest event id the owner registered in the
  block, or `base` when none) and the mod's `event_block` (`base`, `next` the first unused id).

Status codes: `200` above; `400` unknown `kind` (HTTP thread); `503` route unwired (`ReadContent` null or host not
bound), plugin unavailable/fault, manifest too large (8 MiB cap), or dispatcher timeout. No `404`/`409`: no id and no
phase check.

## GET /game/gamerules

`GET /game/gamerules` lists every rule in the engine's game-rule database with its selection and options; `GET
/game/gamerules/{name}` (or `?name=`) answers one rule by script name (the token `has_game_rule` compares). `200` JSON
(list wraps rules in `rules` plus `ok`/`count`):

```json
{ "ok": true, "name": "childhood_event_targets", "ruleId": 404,
  "title": "CHILDHOOD_TARGETS", "dlc": "The Reaper's Due", "active": true,
  "value": "realm", "valueId": 405, "valueIndex": 1, "valueText": "RULE_CHILDHOOD_TARGETS_REALM",
  "options": [ { "index": 0, "name": "dynasty", "id": 407, "text": "RULE_CHILDHOOD_TARGETS_DYNASTY",
    "desc": "RULE_CHILDHOOD_TARGETS_DYNASTY_DESC", "achievements": true, "altStartAchievements": true } ] }
```

- `name` is the rule's script token name, `ruleId` its id. `value`/`valueId` are the selected option's script name/id
  (what `has_game_rule = { name = <rule> value = <option> }` compares); `valueIndex` its 0-based position in
  `options`; `valueText` its localisation key; these are omitted when no option is selected.
- `title` is the title localisation key; `dlc` the DLC gate name when present; `active` the engine's participating flag
  (false for a DLC-gated rule whose DLC is absent; its value then reads the default option). `title`/`dlc` omitted
  when empty. `options` in vector order: `index`, `name`, `id`, `text`, `desc`, `achievements`,
  `altStartAchievements`.

Status codes: `200` above; `400` name over 256 bytes or with whitespace/control/path-separator chars (HTTP thread), or
invalid request; `404` `no game rule named <name>`; `503` route unwired, DB/world/reader/token names unresolved or
faulted, buffer cap, or dispatcher timeout. No phase check: before a world exists (launcher) this answers `503`.

## GET /game/dlc

`GET /game/dlc` lists every DLC row in the engine's registry with whether the game holds it; `GET /game/dlc/{name}`
(or `?name=`) answers one DLC by name from the engine's own `HasDlc` test. `200` JSON for the list: `{ "ok": true,
"count": 19, "activeCount": 1, "dlc": [ { "name": "Ruler Designer", "active": false }, { "name": "The Reaper's Due",
"active": true } ] }`. The single lookup answers `200` with the requested spelling in `name`, the canonical list name
in `dlc`, and `active`: `{ "ok": true, "name": "Reapers", "dlc": "The Reaper's Due", "active": true }`. The `has_dlc`
aliases resolve before the list lookup: `Reapers` -> `The Reaper's Due`, `Mystics` and `Monks and Mystics` -> `Monks
And Mystics`; any other name is exact and case-sensitive.

Phase note: the route has no phase check, but `active` comes from the engine's `HasDlc` test and the game initialises
DLC ownership only after Play. In the launcher phase the route answers `activeCount` 0 with every row `active:false`;
after Play (`mainMenu` or `inGame`) the same rows report the real ownership (e.g. `activeCount` 17). Callers that
need real ownership wait for `mainMenu` or `inGame`.

Status codes: `200` above; `400` name over 256 UTF-8 bytes or with control characters (HTTP thread), or invalid
request; `404` `no DLC named <name>`; `503` route unwired, registry or `HasDlc` test unresolved/faulted, buffer cap,
or dispatcher timeout.

## GET /game/assets/&lt;root&gt;/&lt;path&gt;

`GET` or `HEAD /game/assets/<root>/<path>` serves game and active-mod content read-only; the roots, allowed
extensions, content types and overlay order are the contract in [ck2net-webui.md](ck2net-webui.md), Section 3:

| Root | Base folders (per active mod, then game install) | Served types |
| --- | --- | --- |
| `gfx` | `gfx\` | `.png`, `.jpg`, `.jpeg`, `.webp`, `.gif` pass through; `.dds`, `.tga`, `.bmp` convert to `image/png` (see below) |
| `sound` | `sound\` | `.wav`, `.ogg`, `.mp3` with single-range serving |
| `music` | `music\` | `.ogg`, `.mp3`, `.wav` with single-range serving |
| `fonts` | `fonts\` then `gfx\fonts\` | `.ttf`, `.otf`, `.woff`, `.woff2` (mods first; game install after) |
| `data` | `localisation\`, `common\`, `history\`, `interface\`, `map\` | `.txt` `text/plain`, `.csv` `text/csv`, `.json` `application/json`, `.yml`/`.gui` `application/octet-stream` |

Active configured mods are checked in reverse load order (a later mod wins over an earlier mod); the game install is
checked last. The game install root is the directory of the running executable (`CK2game.exe`); `CK2NET_GAME_DIR`
takes precedence when set and is a trusted operator/test override (process environment, never page input). User
directories are never a source. Paths are decoded and checked from the raw request target like `/ui/`; every base
path component under an owner root is checked for reparse points; traversal, encoded separators, drives, reserved
names, reparse-point escapes, directories and directory listings answer `404` JSON; unknown roots, disallowed
extensions and missing/unloaded-mod files do too (a malformed target such as an encoded NUL is refused by the HTTP
parser with `400` before routing). Asset success and `304` responses carry
`Cache-Control: private, max-age=3600` and an `ETag` from the serving owner (mod id/root or game install root), root/path, size
and write time; every response under `/game/assets` (including dispatcher 404/405/500 errors and route 404/416
errors) carries `X-Content-Type-Options: nosniff`. A matching `If-None-Match` answers `304` with the cache headers.
Size caps are 32 MiB for images, data and fonts and 64 MiB for audio; oversize files answer `404` with one
deduplicated log line per source. Audio roots advertise `Accept-Ranges: bytes`; a single `Range: bytes=start-end`
(also `start-` and `-suffix`) answers `206` with `Content-Range`, clamped end and the byte slice; malformed,
multi-range or unsatisfiable ranges answer `416` JSON with `Content-Range: bytes */<size>`. `HEAD` answers the same
headers and `Content-Length` without reading or allocating the body. Other methods answer `405`; no write route
exists.

`gfx` DDS/TGA/BMP conversion runs on demand off the game thread and decodes DDS with uncompressed masked/ARGB
formats plus DXT1/DXT3/DXT5 (legacy fourCC and DX10 BC1/BC2/BC3), 24/32-bit and RLE TGA (bottom/top/right origin)
and uncompressed 8/16/24/32-bit BMP to RGBA PNG; decoded images are capped at 8192 pixels per side and 64
megapixels. Conversion holds the decoded RGBA buffer and encoded PNG in memory (a legal 64 MP image is up to about
256 MiB of RGBA, so two concurrent conversions can be memory-heavy even though source files are capped at 32 MiB).
Converted responses use `image/png` and an `ETag` that includes the `png-v1` format; a matching
`If-None-Match` answers `304` without converting. Corrupt or undecodable images answer `404` with one deduplicated
log line per source. The PNG cache lives at `<active user dir>\ck2se\cache\assets\`, keyed by owner, root/path, source
size, source mtime and format, with a 128 MiB LRU limit; a request converts under a two-conversion concurrency limit
and stores the result in the cache before returning it (best-effort if the disk write fails); if the active user
directory does not resolve conversion answers `503` JSON (non-converted assets are unaffected). Tests can set
`CK2NET_ASSET_TEST_DELAY_MS` to delay each conversion inside its concurrency slot.

## GET /ui/&lt;mod&gt;/&lt;path&gt;

`GET` or `HEAD /ui/<mod>/<path>` serves an active mod's `<mod>\ui\<path>` files read-only; the path rules, content
types, directory index, ETag/Cache-Control headers and 404 rules are the contract in
[ck2net-webui.md](ck2net-webui.md), Section 3. Only configured mods are served, in the load order the host
configured them; the mod root is the folder the host loaded the mod from (`<mod>\ck2se\net` maps to `<mod>`, a folder
passed directly as in the host fixtures is its own root). Served files carry `Content-Type` by extension,
`X-Content-Type-Options: nosniff`, `Cache-Control: no-cache` and an `ETag` from the relative path, size and write
time; `If-None-Match` matching the tag answers `304` with the cache headers and no body. `HEAD` answers the same
headers and `Content-Length` without a body. Renamed or escaped paths (including encoded traversal, separators, drive
letters, reparse points), a directory without `index.html`, a missing file and an unknown or unloaded mod answer `404`
JSON; no directory listing or write route exists, and other methods answer `405`.

## Response shape

`Ok` (200), `Created` (201) and `Accepted` (202) serialize the value as JSON; `NoContent` is 204 with no body.
`Bytes` is 200 with raw bytes, a media type and optional headers; `Binary(statusCode, content, contentType, headers)`
is the general raw-bytes form used for `206 Partial Content`; `NotModified` is 304 with optional headers and no body. The
error helpers `BadRequest` (400), `NotFound` (404), `Conflict` (409), `Unavailable` (503), `Error(string)` (500) and
`Error(status, message)` write `{"status":400,"error":"..."}` with the matching status. Unmatched routes answer 404 in
the same shape, a wrong method 405 (`{"status":405,"error":"method <M> not allowed for <path>"}`), and an invalid JSON
body 400. JSON property names are camelCase and body binding is case-insensitive (System.Text.Json web defaults). The
dispatcher trims a trailing slash from the request path, matches literal path segments case-insensitively, picks the
most specific template when more than one matches (literal segments outrank `{param}`), matches a `HEAD` request to a
`GET` route and sends the same headers and `Content-Length` without the body, and URL-unescapes route values. Query
keys are case-insensitive. A handler exception becomes `500` JSON `{"status":500,"error":"internal
server error"}` with one log line `ck2net: HTTP route <METHOD> <template> threw: <Type>: <message>`; a
`GameThreadUnavailableException` becomes `503` JSON with its message.

## Threading and concurrency contract

Route handlers run on Kestrel server/thread-pool threads and may run concurrently with each other and with the game
thread. A handler may touch its own `HttpRequest` (route/query values, body, cancellation token) and local state; any
shared mod field is the mod's to synchronise (`Interlocked`, a lock), because parallel handlers share it. A handler
must not call engine entry points, use a game handle, or register routes/mods on the HTTP thread;
`request.IsOnGameThread` is false there. Engine state and anything derived from it is reached by awaiting
`request.OnGameThread(...)` with plain copied values, never `.Result`/`.Wait()` on the game thread; a timeout, full
queue, closed pump or shutdown raises `GameThreadUnavailableException`, answered as 503 JSON by the host.

**Exceptions are contained.** A handler exception - synchronous, after an `await` on a thread-pool continuation, or
escaping game-thread work it awaited - is caught by the host pipeline, which writes one `ck2net: HTTP route <METHOD>
<template> threw: <Type>: <message>` log line and answers `500` JSON while the process stays up. A handler wanting the
detail in the body catches its own. A client abort cancels the handler task and is not logged. The game-thread pump
callback catches every exception from the work it runs and faults the awaiting handler; it never kills the pump
thread. An exception on a mod-created thread outside a route handler is not contained.

**Registration is Configure-only and the route table is read-only after startup.** A mod's `Configure` and its
route/mod registrations run on the host's registration thread (the game thread) while `Configure` is on the stack.
Registration entry points (`net.Trigger`/`Effect`/`Decision`/`Namespace`/content/overrides and
`net.HttpApi.MapGet`/`MapPost`) refuse outside that context with one log line naming the refused route or definition;
route registrations return false and add nothing. `HttpRouteRegistry` serialises registrations under a lock and
publishes an immutable array snapshot; each request reads one snapshot with `Volatile.Read`, so a request in flight
sees the table before or after a registration, never half-built. Mod loading is serialised under one lock on the host
registration thread; `Ck2NetHost_LoadMod` from another thread is refused with one log line.

**Game-thread only:** engine state, scope handles, `Check`/`Do`/`FireEvent`, and `me.Random`. `me.Random`'s splitmix64
state (`TableRandom`) advances in call order on the game thread - the replay promise in [ck2net.md](ck2net.md)
("Determinism") assumes that order. A call off the game thread is refused before touching the state: one `me.Random
called off the game thread - refused; ...` log line (once per process), answering `min` (the empty-range answer) and
leaving the stream unchanged.

| Host-managed state | Rule |
| --- | --- |
| `Ck2NetRuntime._modId` | ThreadStatic registration context set only by `BeginMod`/`EndMod` on the configuring thread; other threads see empty and refuse registration. |
| `Decisions`, `Bodies` | Registration-only maps written during `Configure` before any body runs; thunks read them frozen on the game thread. |
| report rings | One lock (`ReportGate`) around the 16-entry dedupe and append; one warning per key across threads. |
| bound host table (`_table`, `_bound`, `_registry`) | Bound once on the host thread before the listener starts; `_bound` is volatile so server threads see the table and registry. `Rebind` is harness-only and not called while requests are in flight. |
| `ModLoader.Configured`, active mod roots | Mod loads serialised under `LoadGate`; one configuring thread at a time. Configured mod ids and resolved roots are published as one immutable array snapshot with `Volatile.Write`/`Volatile.Read` for the static UI route. |
| `HttpRouteRegistry` | Lock around duplicate check and table copy; immutable snapshot published and read with `Volatile.Read`/`Volatile.Write`. |
| `GameThreadDispatcher` | Pending token table and `_nextId` under one lock; `_attached`, `_closed` and `_pumpThreadId` are volatile; each job keeps the route's mod id as its caller attribution and restores the previous value on the pump thread; `Execute` catches all work exceptions and faults the waiter. |
| `TableRandom` state | Game-thread only with an off-thread refusal; the state is never touched off-thread. |
| Save folder | Not cached in managed state: `POST /game/load` reads it per request on the game thread into a local string; the native plugin's stored folder is written and read on the game thread only. |
| `HttpServer` statics | Start/stop fields under one lock; the listener thread is a named background thread. |
