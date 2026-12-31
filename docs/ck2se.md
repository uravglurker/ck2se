# CK2SE and CK2AL

**CK2SE** is a script extender for **Crusader Kings II 3.3.3**. `CK2SE.exe` starts the game suspended, injects the core DLL `ck2se.dll`, verifies the game build, resolves engine addresses through **CK2AL**, installs hooks, and loads native plugin DLLs through a C ABI. **CK2AL** is the CK2 address library: a frozen `id -> offset` database for one pinned game build, resolved at runtime. CK2NET, the C# mod layer, is itself a core plugin.

Related documents:

- Root [README.md](../README.md) - install, run, warning and repository overview.
- [ck2net.md](ck2net.md) - CK2NET C# mod layer: API manual.
- [ck2net-http.md](ck2net-http.md) - CK2NET local HTTP control API.
- [ck2net-templates.md](ck2net-templates.md) - CK2NET mod scaffold and template.
- [testing.md](testing.md) - testing against a running game and test tiers.
- [ck2al.md](ck2al.md) - CK2AL files, id policy, byte layout, resolver contract and tests.
- [plugins/wasd-pan.md](plugins/wasd-pan.md) - native plugin example and tutorial; the example is `examples/wasd_pan/`.
- [build.md](build.md), [releasing.md](releasing.md), [generators.md](generators.md), [publication-gate.md](publication-gate.md) - build entrypoint, release rules, generators and the publication gate.
- [ABI.md](ABI.md) - generated native/managed host ABI of the CK2NET scripting layer.
- [LICENSE](../LICENSE) and [NOTICE](../NOTICE) - licensing.

## Supported game build

CK2SE supports one game build: **Crusader Kings II 3.3.3** (Steam app 203770), x64. `CK2game.exe` must be exactly **24,236,024 bytes** with SHA-256 `a0cc8e92287ac900b0552f5cca20df5acedf4773244923a77b15bcdbe143b13d`. The executable is PE32+ x64, image base `0x140000000`, entry RVA `0xDC4990`, 10 sections. The build stamp is compiled into the core (`ck2se/core/init.h`) and repeated in the CK2AL header with a 24-byte PE fingerprint: machine `0x8664`, link timestamp `1632246590`, size of image `0x1918000`, checksum `0x1721B89`, entry RVA `0xDC4990`, 10 sections.

A different size or hash is refused: the reason is logged to the dated core log and the game runs without CK2SE. A Steam update can replace `CK2game.exe`, so the same applies after an update. See [What CK2SE writes](#what-ck2se-writes).

## Repository layout

| Path | Contents |
| --- | --- |
| `ck2se/loader/` | `CK2SE.exe`: argument parsing, PE checks, runtime prerequisite checks, injection, init handshake (`main.cpp`, `game_discovery.h`, `runtime_prerequisites.h`) |
| `ck2se/core/` | `ck2se.dll`: init order, host/AL probe, hook engine, plugin loader, event bus, save hooks, user directory, config, registry gate |
| `ck2se/include/` | plugin ABI (`ck2se_plugin_api.h`), hook API (`ck2se_hook.h`), game event payloads (`ck2se_game_events.h`) and engine layout mirrors; a release install ships the two plugin ABI headers under `include/` |
| `ck2se/templates/ck2plugin/` | native plugin project template (`ck2se new-plugin`): source skeleton, `plugin.cmd`/`plugin.ps1`, descriptors, README |
| `ck2se/test/` | game-free tests and fixture plugins (`plugin_abi_test.cpp`, `mod_plugins_test.cpp`, `plugins/abi_fixture.cpp`, `plugins/broken_plugin.cpp`) |
| `ck2se/third_party/` | vendored `nlohmann/json` (MIT) |
| `examples/wasd_pan/` | example plugin (not shipped), tutorial in [plugins/wasd-pan.md](plugins/wasd-pan.md) and offline test |
| `ck2al/gen/` | function index, globals, frozen ledger and generated CSV views |
| `ck2al/include/ck2al.hpp` | header-only resolver |
| `ck2al/dist/ck2al-3-3-3-0.bin` | shipped address library, committed |
| `ck2al/gen/test/` | native resolver test and runner |
| `ck2net/` | CK2NET scripting layer and its native plugin |
| `ck2ui/` | Native web UI plugin (`ck2ui.dll`): flat host ABI, view engine, WebView2 capture and D3D9 render, module notes |
| `enginefixes/` | Native engine fixes plugin (`enginefixes.dll`): high-DPI mode, resizable windowed window, edge-pan focus gate, module notes |
| `ck2keybind/` | Native keybind plugin (`ck2keybind.dll`): action table, chord grammar, overrides and persistence, flat host ABI, module notes |
| `ck2options/` | Bundled CK2 Options mod: C# mod source (`Keybindings/`), presets, web UI source and committed `ui/` build; `ck2se build` stages it under `mods/ck2options/` |
| `tools/Ck2se/Tools/` | generator tools: `ck2al-generate`, `ck2al-ledger-test` and the CK2NET generators |
| `tools/publication-gate/` | tracked-file and artifact content scan |

Build commands, requirements and output layout are in [build.md](build.md); release versions and contract versions (including the plugin ABI version) are in [releasing.md](releasing.md). Run generation and tests through the root `ck2se` CLI as documented in [CONTRIBUTING.md](../CONTRIBUTING.md).

## Startup and injection

### Launcher

`CK2SE.exe` (`ck2se/loader/main.cpp`) starts `CK2game.exe` suspended, injects `ck2se.dll`, waits for the core handshake, resumes the game, then stays open printing new core log lines as they arrive until the game exits, returning the game's exit code. Started directly (no terminal), it owns a console window for the game's lifetime.

Options: `--game <path>` (or `--game=<path>`), `--dll <path>` (or `--dll=<path>`), `--dry-run`, `--wait` (accepted for compatibility; waiting is the default), `--timestamps` (alias `-ts`; show the core log timestamp and level label on each console log line), `--no-messagebox`, `--dep-dry-run` (preview the missing-dependency Yes/No prompts without installing or launching anything), `-h` / `--help` (or `/?`), and an optional positional game path. `-mod` takes the next argument as its name and forwards both tokens; every other argument is passed to `CK2game.exe` unchanged and in order (`CK2game.exe` reads the bare `-mod <name>` form, last on the command line). `--timestamps` is consumed by the launcher and never forwarded to the game.

The launcher console uses color (levels, plugin names and loaded/rejected status, section headers, launcher fields) when stdout is a terminal, including Windows Terminal, cmd, PowerShell and mintty/Git Bash; it stays plain when stdout is redirected or `NO_COLOR` is set. Log lines print just the message by default, with warn/error carried by color; timestamps and `info`/`warn`/`error` labels stay hidden unless `--timestamps`/`-ts` is given. Plugin loading is a compact status report (name, mod, version, author, loaded/rejected outcome and rejection reason, with summary counts), repeated mod-descriptor skip warnings collapse into one counted warning line, and blank lines separate section headers, plugin blocks and summary groups. The log file itself is unchanged: every raw line is still written there with its timestamp.

Without `--game` or a positional path, the launcher resolves `CK2game.exe` in this order:

1. `gameExe` in `%LOCALAPPDATA%\CK2SE\config.json` (override with `CK2SE_CONFIG`; the same per-user JSON config the `ck2se` CLI uses) while that path still exists.
2. `CK2game.exe` next to `CK2SE.exe`.
3. `CK2game.exe` in the parent folder of `CK2SE.exe` (drop-in subfolder).
4. Steam libraries: registry `SteamPath`/`InstallPath` entries, `steamapps\libraryfolders.vdf`, and the common `SteamLibrary`/`Steam` folders on each fixed drive.
5. A `GetOpenFileNameW` file picker; the chosen `CK2game.exe` is saved as `gameExe` in that config for later runs.

`--game` overrides every source. `--dry-run`, `--no-messagebox` and a non-interactive session never open the picker.

Before launching, the launcher requires the .NET 10 ASP.NET Core Runtime (x64) and the Microsoft Edge WebView2 Runtime. The .NET check mirrors CK2NET's hostfxr resolution: `DOTNET_ROOT` when non-empty, otherwise `%ProgramFiles%\dotnet`, with a versioned `hostfxr.dll` under `host\fxr` and a 10.x `Microsoft.NETCore.App` and 10.x `Microsoft.AspNetCore.App` under `shared`. Any 10.x.y satisfies the runtimeconfig's 10.0.0 `LatestMinor` requirement and the highest version is picked; another major (9.x), a missing marker assembly (`System.Private.CoreLib.dll`, `Microsoft.AspNetCore.dll`) or the missing ASP.NET Core framework fails the check. The WebView2 check reads `pv` for client `{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}` under `HKCU\Software\Microsoft\EdgeUpdate\Clients`, `HKLM\SOFTWARE\WOW6432Node\Microsoft\EdgeUpdate\Clients` and `HKLM\SOFTWARE\Microsoft\EdgeUpdate\Clients`; an absent, empty or `0.0.0.0` value counts as not installed. When both are present the check is local, fast and silent.

When either is missing, an interactive launch (a visible desktop session) asks with a Yes/No dialog whose first paragraph is `You need .NET 10 runtime installed in order to start CK2SE. Would you like to install it?` or `You need the WebView2 Runtime installed in order to start CK2SE. Would you like to install it?`, followed by a paragraph saying what it is for (`The .NET 10 runtime is what CK2SE uses to run C# mods and scripts.` or `The WebView2 Runtime is what CK2SE uses to show web-based UI.`) and then the detection reason (.NET first, then WebView2). Yes downloads the official installer into `%TEMP%` (`aspnetcore-runtime-10.0.16-win-x64.exe` from `builds.dotnet.microsoft.com`, or the WebView2 Evergreen Bootstrapper from `https://go.microsoft.com/fwlink/p/?LinkId=2124703`), runs it with `ShellExecuteExW` (the installer raises its own UAC prompt), waits for it to exit, deletes the download and re-checks. If the runtime is present the launch continues; No, a failed download or start, or a re-check that still misses refuses to start with exit code 15 and a dialog or stderr error naming the reason and the manual download URL. With `--no-messagebox` or in a non-interactive session (a service, or any process without a visible window station) the launcher refuses without a dialog and prints the error to stderr. `--dry-run` prints both checks as fields or would-refuse warnings and launches nothing.

`--dep-dry-run` previews the missing-dependency prompts: it shows the .NET 10 Yes/No dialog and then the WebView2 Yes/No dialog as if both were missing, ignores the answers, never downloads or runs an installer, never launches the game, prints `dependency dry run: prompts shown, nothing installed or launched` and exits 0. `--dep-dry-run` takes precedence over `--dry-run`. With `--no-messagebox` or in a non-interactive session it prints the dialog title and prompt text to stderr instead of showing dialogs and still exits 0.

Before launching, the launcher checks the game executable and core DLL: both must exist and be valid x64 PE images (Windows executables), and the core must be a DLL. A second launch is refused with exit code 14 while a game from the same install is running or another launcher is injecting.

To start the game, the launcher starts `CK2game.exe` suspended (`CREATE_SUSPENDED | CREATE_UNICODE_ENVIRONMENT`, working directory = game folder), then creates the init signal events `Local\CK2SE.Core.Ready.<pid>` and `Local\CK2SE.Core.Failed.<pid>`. It injects the full core DLL path with `VirtualAllocEx` + `CreateRemoteThread(LoadLibraryW)`.

The launcher waits up to 60 s for the injection thread and up to 30 s for `Ready` or `Failed`. The thread's exit code is the `HMODULE` `LoadLibraryW` returned; a nonzero value means the module loaded. After the thread exits the launcher looks for `ck2se.dll` in the target's module list, retrying transient Toolhelp snapshot failures (`ERROR_BAD_LENGTH`, `ERROR_PARTIAL_COPY`, raised while the target loads modules) for up to 500 ms, and polls the list for up to 2 s before reporting a failed load. On ready, failed or timeout it logs the outcome and calls `ResumeThread` anyway, so a failed or silent core never strands the game. After resuming, the launcher follows the run's dated core log (`<CK2 user dir>\ck2se\logs\CK2SE-<date>-<time>.log`, with `%LOCALAPPDATA%\CK2SE\logs` as fallback), printing new lines as they arrive, and exits with the game's exit code when `CK2game.exe` exits.

`--dry-run` performs the file, PE and process checks, prints the resolved source and game path, and launches nothing.

### Core initialisation

`ck2se.dll` (`ck2se/core/init.cpp`) initialises on a detached thread created from `DLL_PROCESS_ATTACH`; the loader thread is never blocked, and `DLL_PROCESS_DETACH` writes one log line. A process-wide instance guard allows one core per process: a second initialisation is refused and an already running, enabled core stays enabled.

1. Open a dated core log `CK2SE-<YYYY-MM-DD-HHMMSS>.log` under `<user directory>\ck2se\logs`, falling back to `%LOCALAPPDATA%\CK2SE\logs` and then `%TEMP%\ck2se\logs`. If none is writable, the core disables itself.
2. Read the host image path with `QueryFullProcessImageNameW`, its size and its streaming SHA-256 (`BCrypt`, the Windows hashing library), and compare with the compiled-in CK2 3.3.3 stamp. A mismatch logs both expected and actual size and hash and disables the core.
3. Probe for `ck2al-3-3-3-0.bin`, first beside `CK2game.exe` then beside `ck2se.dll`, and load it with the runtime module base. CK2AL re-hashes the host itself. A refused file logs the reason and both build stamps and disables the core; an absent file leaves the core enabled in **log-only mode** (plugins load, no id lookup and no install-by-id). An accepted library must declare game version `3.3.3.0`; a PE-fingerprint difference is a warning because the SHA-256 already matched.
4. Mark the core enabled, publish the address lookup for plugins, register the hook engine's id resolver, install the core's save/load hooks, and load **core plugins** from `plugins\*.dll` next to `ck2se.dll`, sorted by case-insensitive filename.
5. Signal `Ready`. The launcher resumes the game.
6. Wait up to 3 s after the signal for the game to publish its user directory, resolve it, read the engine registry-table readiness signal used by CK2NET content registration, and load **mod plugins** from enabled mods. A mod plugin whose declared name matches a loaded core plugin is refused (`rejected - a core plugin with this name is already loaded - mod copy refused`) so a stale mod-shipped copy cannot run beside the core plugin. Then dispatch `PostLoad` and `PostPostLoad`.
   `CK2SE_EnabledNetFolders` lists the CK2NET mod folders the host loads: the bundled mods' `<ck2se.dll folder>\mods\<id>\ck2se\net` folders first (sorted case-insensitively by name), then the enabled CK2 mods' `ck2se\net` folders in mod order. A bundled mod needs no launcher descriptor; the `mods\` folder is beside `ck2se.dll` and `plugins\`.

Any return path that does not reach `Ready` signals `Failed`. A disabled core patches nothing and loads no plugins; the game runs normally. Core hooks are installed before the game executes an instruction; the wait after `Ready` is only for mod plugin discovery.

The dated core log is the diagnostic record: timestamped lines, UTF-8 paths written as UTF-8 text, and each plugin line prefixed with the plugin name (and mod name for mod plugins). The core version comes from the `VERSION` file through the build. See [user-data.md](user-data.md) for the full `ck2se\{config,logs,cache}` layout.

### User directory and configuration

One resolver (`ck2se/core/user_directory.cpp`) answers every user-directory path; it never assumes `%USERPROFILE%\Documents`:

1. The directory the game itself published at `CK2game.exe + 0x1855808`. A capture thread records the first non-empty absolute path it reads (once), and the core waits up to 3 s after the init signal for it to be an existing directory. Using the game's own value means `-userdir=` and `userdir.txt` move CK2SE without CK2SE implementing either option.
2. Before the game publishes a value: `-userdir=` (or `userdir=`) on the injected process command line, then `userdir.txt` next to `CK2game.exe` (first line, resolved against the game directory), then the user's `Documents` known folder (`SHGetFolderPathW(CSIDL_PERSONAL)`) joined with `Paradox Interactive\Crusader Kings II`.

The source used is logged. The mod directory is `CK2SE_MOD_DIR` when set (logged as an override), otherwise `<user directory>\mod`.

`GetUserDirectory` and `GetModDirectory` answer the base user directory and mod directory. `GetActiveUserDirectory` (UserDirectory interface v2) reads the live published value fresh on the calling thread. Before the game mounts mods it equals the base directory; afterwards it includes the `user_dir` mount (the parent of the active save folder). It returns 0 unless the value is an existing directory. Path functions write UTF-8 into a caller buffer and use a two-call convention when the buffer is too small.

A plugin named `<name>.dll` may ship `<name>.json` (UTF-8 JSON, at most 1 MiB). The first existing file wins: `<user directory>\ck2se\config\plugins\<name>.json` (the player's override), else `<name>.json` beside the DLL.

A core plugin in `plugins\` ships `foo.json` in the same folder. A plugin a mod ships puts it in `<mod>\ck2se\plugins` beside the DLL. The user-directory copy is the player's override, not part of installing the plugin. A core plugin loads before the user directory is normally resolved, so it effectively reads the file beside the DLL; a mod plugin checks both.

A missing file is not a load failure: one log line and every lookup misses. Invalid JSON is logged with the parser's byte offset. A file over 1 MiB or an unreadable one is warned. Any of these is treated as absent without falling through to the second location.

Keys are case-sensitive dotted object paths with optional array indexes (`model.name`, `models[0].name`). `GetString` answers strings and stringifies numbers and booleans; `GetInt` accepts an integer or an integral float; `GetBool` accepts a JSON boolean; `GetSourcePath` returns the path actually used.

## Hook engine

The hook engine (`ck2se/core/hook.cpp`, `hook_pool.cpp`, `hook_guard.cpp`, `hook_decode.cpp`) is hand-written x64 code; the public API is `ck2se/include/ck2se_hook.h`. No third-party detour library is used: CK2SE builds the patch, trampoline, relay, stubs and guard itself.

### Patch and trampoline

A target is patched once with a 5-byte `jmp rel32` (a relative jump) to a relay inside a branch pool allocated within reach of the target. The trampoline copies the displaced target instructions, relocates RIP-relative and rel32 operands, and ends with a `jmp rel32` back to `target + displaced`. Refusals: unknown instruction encoding, an unrelocatable one-byte `rel8` operand, no fall-through within the minimum displaced length, displaced length over 24 bytes or 12 instructions, a branch pool out of range, a protection change failure, or a thread-freeze failure. Patching and restoring freeze the other threads and flush the instruction cache.

Pool chunks are 64 KiB (256 slots of 256 bytes), allocated near the target (within `0x7FFF0000`), up to 16 chunks; stub pages hold 32-byte trampoline stubs and 0x500-byte link stubs. A slot is reused only for the target it was built for; uninstalling a target retires its slot because the trampoline bytes depend on the target.

A hook calls the trampoline, never the target. `hook_original<Fn>(handle)` returns the handle's trampoline typed as the caller's function pointer; it runs the rest of the chain (later listeners, then the original). Calling the hooked target directly re-enters the patch.

### Sharing and ownership

One address is patched once; each additional install adds a listener in registration order. The relay always lands on the first listener's link stub; each listener's trampoline continues to the next listener's link stub and the last falls through a tail stub to the real trampoline and the original. The relay admits each call through a per-target call gate, and relinking or restoring the chain runs only while that gate has no call in flight, so a concurrent call traverses one stable chain and never visits a reinstalled listener twice. Install and uninstall hold the engine lock while the gate's writer waits for in-flight calls to drain. A detour must not call a hook API (`hook_install`, `hook_uninstall`, `hook_query_stats`, `hook_set_*`, or an id install): the current hop counts as an in-flight call and the API takes the engine lock, so it can cross-deadlock with a writer waiting on that hop, and uninstalling the target it is running in would wait on its own call. The same detour on the same target is refused (`RefusedAlreadyHooked`). Uninstall removes one listener; the target is restored only when the last listener leaves. The engine returns and logs a reason for refusals: invalid arguments, unknown encodings, too-short or too-long displaced instruction ranges, out-of-range pool chunks, no free listener or target slot, pool exhaustion, protection or thread-freeze failures, an unresolved id, or a missing id resolver.

Through `Ck2seTrampolineInterface`, every install and uninstall is bound to the calling plugin handle (`GetPluginHandle` must equal the handle passed in, and the plugin must be loaded). A plugin can uninstall only its own listeners. If a plugin's `Load` fails, the core uninstalls the hooks it installed and drops its messaging and save-event listeners.

### Fault containment

Every listener hop is guarded, even when it is the only listener on the target: the link stub saves the integer and XMM registers, arms a per-thread dispatch guard, and calls the detour. Guard state is per thread: 512 nested guarded hops, 432 bytes per slot (about 216 KiB of thread-local storage, TLS). Beyond 512 hops the hop runs unguarded, faults there are not contained, and `OutputDebugStringA` reports the exhaustion once. That hop also drops its call-gate reader count before it runs, so the gate does not hold a writer off while it is in flight.

A vectored exception handler, installed once and never removed, runs before SEH (structured exception handling, the Windows `__try`/`__except` mechanism; a plugin's own handler does not see a contained fault). It logs the fault, skips the faulting listener and continues the chain for:

- access violations, illegal instructions, divide-by-zero, bounds and misalignment faults, in-page errors and privileged instructions;
- a native C++ throw (`0xE06D7363`), only when the exception record can be identified as a native throw.

Managed exceptions (`0xE0434352`, `0xE0434F4D`), a CLR throw record and noncontinuable exceptions pass through. The last hop disarms the guard before the original runs, so a fault in the original is not contained. The fault report path allocates nothing: it formats into stack buffers and writes through the log's critical section. The stubs register no unwind information, so a catch above a detour is unsound. A native C++ throw caught inside a detour is also unsupported: the VEH sees the noncontinuable throw before C++ unwinding, reports it, and releases the hop's guard and call gate so the throw can unwind past the stub; a catch inside the detour then runs with the guard popped and the gate released.

A contained-fault line names the target, exception, access kind and address, the instruction module and offset, and where it fell (the hooked target's own bytes, the host image, an engine stub, another module or unmapped memory):

```
detour at 0x7ff648f937f0 faulted: access violation (0xc0000005) writing 0x0 at module.dll+0x112d in another module; call skipped, chain continued
```

### Limits and API

| Limit | Value |
| --- | ---: |
| listener handles (`HookHandle`s) | 256 |
| patched targets | 64 |
| listeners per target | 32 |
| guarded hops per thread | 512 |
| branch-pool chunks | 16 x 64 KiB |
| displaced bytes per hook | 5 to 24 |

`ck2se_hook.h` exports `HookHandle` (40 bytes: target, detour, trampoline, id, token, reserved), `HookStats`, `HookFaultDetails`, `HookFaultSite`, `HookFaultAccess`, `HookResult`, `hook_install`, `hook_install_by_id`, `hook_install_with_fault_context`, `hook_install_by_id_with_fault_context`, `hook_uninstall`, `hook_query_stats`, `hook_result_text`, `hook_set_address_resolver`, `hook_set_fault_reporter` and the templated `hook_original`. Every struct is standard-layout and trivially copyable, with layout `static_assert`s.

### Hook sharing and its cost

Each listener adds one guarded hop; plan with that ratio. Over 2,000,000 calls (`hook_bench`), release measured ~43-50 ns/call with one listener and ~43-55 ns/call with three; the per-call gate's atomic operations dominate short chains. The absolute numbers include the harness's synchronization, so quote the delta, not the absolute. Reproduce with `ctest --preset release -R hook_bench`.

## Plugin ABI

A plugin is a native DLL compiled against `ck2se/include/ck2se_plugin_api.h` (which includes `ck2se_hook.h`) with the same MSVC x64 C++20 static-CRT (`/MT`) toolchain as the core. A checkout keeps the headers in `ck2se\include\`; a release install ships them in `include\` (`include\ck2se_plugin_api.h`, `include\ck2se_hook.h`). `ck2se new-plugin` scaffolds a standalone C++ plugin project that builds and deploys against either header location (see [plugins/wasd-pan.md](plugins/wasd-pan.md)). Nothing STL crosses the DLL boundary: every interface struct is standard-layout and trivially copyable, checked by `static_assert`, starts with `interfaceVersion` and is append-only.

### Exports and version data

Every plugin exports two symbols:

```cpp
CK2SE_PLUGIN_EXPORT Ck2sePluginVersionData Ck2sePlugin_Version = /* ... */;
CK2SE_PLUGIN_EXPORT bool Ck2sePlugin_Load(const Ck2seInterface* ck2se);
```

`Ck2sePlugin_Version` is a **data** symbol read with `GetProcAddress` before `Load`. The loader has no separate data-vs-function check: a function export fails the `dataVersion` range test (from 1 through `kCk2sePluginVersionDataVersion`). `Ck2sePlugin_Load` is called only after version negotiation passes.

`Ck2sePluginVersionData` is 460 bytes (`kCk2sePluginVersionDataVersion = 1`):

| Field | Meaning |
| --- | --- |
| `dataVersion` | `kCk2sePluginVersionDataVersion`; `< 1` or newer than the core supports is refused |
| `pluginVersion` | the plugin's own version, packed with `MakeVersion` |
| `minimumCk2seVersion` | packed; the core refuses a plugin that needs a newer core |
| `compatibleBuilds[16]` | zero-terminated list of packed CK2 builds; must contain the running build `3.3.3.0` |
| `name[256]` | plugin name, non-empty, NUL-terminated when shorter than 256 |
| `author[128]` | informational only |

`MakeVersion(major, minor, patch, build)` packs `(major << 24) | (minor << 16) | (patch << 8) | build`. The ABI constants are `kCk2seVersion = MakeVersion(0, 5, 0, 0)` (the plugin ABI version, independent of the release version) and `kCk2RuntimeVersion = MakeVersion(3, 3, 3, 0)`.

`Ck2seInterface` is 24 bytes: `ck2seVersion` (`kCk2seVersion` at core build time), `runtimeVersion` (the host CK2 build, packed; `3.3.3.0` is `0x03030300`), `QueryInterface(id)` (interface for an id, or `nullptr` if absent) and `GetPluginHandle()` (handle of the plugin whose entry point is on this thread). `GetPluginHandle()` is valid inside `Load` and messaging callbacks; cache it during `Load`. `PluginHandle` is an opaque `uint32`; `0` is a real handle and `kPluginHandle_Invalid` (`0xFFFFFFFF`) is the only invalid value.

### Interfaces

Interface ids are permanent and never reused; `QueryInterface` returns `nullptr` for an unknown or reserved id.

| Id | Name | Version | Members | Notes |
| ---: | --- | ---: | --- | --- |
| 1 | Logging | 1 | `Log` | one line to the dated core log, prefixed with the plugin name, 2047 bytes maximum |
| 2 | Messaging | 1 | `RegisterListener`, `Dispatch` | the event bus; see [Messaging](#messaging) |
| 3 | Trampoline | 2 | `InstallByID`, `Uninstall`, `InstallByAddress` | hook engine; per-plugin ownership; v2 appends `InstallByAddress` |
| 4 | Script | - | - | reserved: answers `nullptr` until the script surface ships |
| 5 | AddressLibrary | 1 | `LookupByID` | CK2AL id lookup; 0 for unknown id, no library or host stamp mismatch |
| 6 | UserDirectory | 2 | `GetUserDirectory`, `GetModDirectory`, `GetActiveUserDirectory` | v2 appends `GetActiveUserDirectory` |
| 7 | Config | 1 | `GetString`, `GetInt`, `GetBool`, `GetSourcePath` | the plugin's own `<dll base name>.json` |
| 10 | SaveEvents | 1 | `Register` | the save/load observer; see [Save events](#save-events) |

Ids 8 and 9 are not defined by this core. Interface structs are append-only, so for a v2 interface the earlier prefix stays valid at the same offsets; check `interfaceVersion` before calling appended members. The version constants are exported as `kInterfaceVersion_*`.

### Load, rejection and lifecycle

The loader reads the version data, checks the name, `dataVersion`, `minimumCk2seVersion` and `compatibleBuilds`, loads the plugin config, creates a plugin record and handle, and calls `Load` inside both an SEH frame (a Windows `__try`/`__except` guard) and a C++ catch. Nothing else is checked at load: a plugin DLL needs no PE stamp, version resource or signature; those artifact checks apply only to files the release ships. A plugin is rejected, logged with the reason, its record removed and its DLL left loaded, when:

- `Ck2sePlugin_Version` or `Ck2sePlugin_Load` is missing, or `LoadLibraryExW` fails;
- `dataVersion` is unsupported, or the name is empty;
- `minimumCk2seVersion` is newer than the core;
- `compatibleBuilds` is empty or does not include the running CK2 build;
- `Load` returns `false`, throws a C++ exception, or raises a fault.

A rejected plugin's neighbours load normally. After a failed `Load`, hooks installed by that plugin are uninstalled and its record, messaging and save-event listeners are dropped. A plugin must not throw from `Load`, a detour or a callback, and must not call into the game before `Load` returns `true`.

After the load phases, when at least one plugin loaded, the core sends `PostLoad` (0) followed by `PostPostLoad` (1) through the Messaging interface under sender `kSender_Ck2se` (`"CK2SE"`). Core plugins load while the game main thread is still suspended; mod plugins load after the user-directory wait, when the game is running; `PostLoad` and `PostPostLoad` follow after all plugins.

### Messaging

`RegisterListener(listener, sender, handler)` registers one handler for messages dispatched under the named sender. `listener` must equal the calling plugin's handle and must be a loaded plugin; a plugin may register only one handler per sender string.

`Dispatch(sender, messageType, data, dataLength, receiver)` sends synchronously; `sender` must equal the calling plugin's handle. Both `RegisterListener` and `Dispatch` are accepted only while the plugin's entry point or a messaging dispatch is the current context: during `Load` or a messaging callback (save-event callbacks do not set the plugin context). Message ids below `kMessage_UserFirst` (`0x10000`) are extender-reserved and refused. `receiver`, when non-empty, filters delivery to the named plugin (`nullptr` or `""` delivers to every listener of that sender).

`Ck2seMessage` is 24 bytes: `sender` (originating plugin, or `kPluginHandle_Invalid` for the core), `messageType`, `dataLength` in bytes, and `data` (non-owning, valid only for the callback). The callback runs on the dispatching thread and must not throw. A listener that throws or faults is logged and skipped; other listeners continue. Ids 2-4 (`kMessage_OnActionFired`, `kMessage_EventFired`, `kMessage_OptionChosen`) are defined but not emitted by the core: it has no detour on `CEvent::Fire` or `COnAction::Fire`. `ck2se_game_events.h` defines payload layouts for the event/on_action messages (`Ck2seEventFiredPayload`, `Ck2seOnActionFiredPayload`); there is no OptionChosen payload.

### Save events

The SaveEvents interface (id 10) exposes the seven hooks the core installs on the game's save and load path, by CK2AL id and hook point:

| Event | Id | Hook point | CK2AL id |
| --- | ---: | --- | ---: |
| `kSaveEvent_Serialiser` | 1 | save serialiser entry `0x140C369D0` | 22048 |
| `kSaveEvent_MagicSerialiser` | 2 | magic serialiser entry `0x140C36F10` | 22049 |
| `kSaveEvent_Written` | 3 | named-save call return `0x140680E40` | 12269 |
| `kSaveEvent_Written` | 3 | console save body return `0x140681100` (idler table byte `0x238`; console command `save_without_ironman`) | 12270 |
| `kSaveEvent_LoadBegin` | 4 | load entry `0x14077E900` | 13709 |
| `kSaveEvent_LoadEnd` | 5 | payload loader return `0x14077ED90` | 13711 |
| `kSaveEvent_AutoWritten` | 6 | autosave body return `0x14065B490` | 12069 |

The hooks read the world pointer from the global at relative address (RVA) `0x1666CA0`, the serial counter at `world+0x434` and the ironman byte at `world+0x500`. Each event is a `Ck2seSaveEvent` (0x40 bytes) carrying `event`, `flags`, `result` (the hooked call's return for return events), `serial`, `ironman`, `reserved`, `world`, `stream_path` (the relative path the game passed), `save_name` (its basename), `write_dir` (`PHYSFS_getWriteDir()` from `PHYSFS.dll` when present) and `resolved_path` (`write_dir` joined with `stream_path`). Flag bits: `kSaveFlag_PathTruncated` (1), `kSaveFlag_NoWriteDir` (2), `kSaveFlag_WorldUnreadable` (4), `kSaveFlag_SerialUnreadable` (8), `kSaveFlag_PathUnreadable` (16).

`Register(plugin, callback)` is accepted only for the calling plugin handle and only when all seven hooks installed; one observer per plugin and callback, 16 listener slots in total. The callback runs inside the hooked game call on the game's thread: never store the event or its string pointers, and do not block, allocate or throw. A faulting listener is caught and logged; the game call continues. When no listener is registered, the detours do not read paths or allocate. If any of the seven hook installs is refused, the core uninstalls the ones it installed, logs one decline line, and save-event registration is refused; the game runs normally without save events. The core starts the save hooks before loading plugins so `Register` works during `Load`.

### Plugin discovery

Core plugins are `plugins\*.dll` next to `ck2se.dll`, loaded in case-insensitive filename order; a non-PE, a missing export or any rejection above is logged and skipped. Mod plugins live at `<mod>\ck2se\plugins\*.dll`. The core scans every `*.mod` descriptor directly in the resolved mod directory and reads its `name` and `path` keys. A relative `path` resolves against the parent of the mod directory (normally the user directory, hence `path = "mod/MyMod"`); an absolute `path` is used as-is. Descriptors follow CK2's format: UTF-8 with an optional BOM, falling back to the system code page when the bytes are not UTF-8; `#` comments, optional quotes, trimmed whitespace, last repeated key wins; line endings LF or CRLF; files over 1 MiB are skipped. Mods are ordered by folder name and files by filename, both case-insensitively. Every mod-plugin log line names the mod.

The enabled set comes from the first source present:

1. `CK2SE_MODS`: semicolon- or comma-separated names or paths.
2. `-mod <name>`, `-mod <path>` or `-mod=<path>` on the injected game process command line (the CK2 game's own form, last on the line).
3. `last_mods=` in `settings.txt` in the resolved user directory (a quoted list; the last occurrence wins).

Entries match a descriptor by resolved path, file name or bare mod name (the descriptor file name without `.mod`), case-insensitively, with `/` or `\`. A descriptor with no `path`, or a `path` that does not exist, is one warning and skipped; a mod with no `ck2se\plugins` folder is skipped silently; when a set is known, a mod that ships a `ck2se\plugins` DLL but is not listed is skipped with one "not enabled" log line. With no set known, every descriptor is scanned and one log line says so. A missing `settings.txt` or no `last_mods=` means "no list written yet"; an unreadable `settings.txt` is warned and falls back to scanning every descriptor. Two descriptors naming one folder load its plugin once; two mods with the same file name load two plugins.

`CK2SE_MOD_DIR` overrides the mod directory (not the base user directory); `CK2SE_MODS` overrides the enabled set above `-mod` and `settings.txt`. Both are logged. Descriptor and matching edge cases are covered by `ck2se/test/mod_plugins_test.cpp`.

CK2NET mods are not CK2SE core plugins: they live under `<mod>\ck2se\net` and are loaded by the CK2NET plugin, itself a core plugin `plugins\ck2net.dll` (see [ck2net.md](ck2net.md)).

### Installed plugins

| Plugin | What it does | Config |
| --- | --- | --- |
| `CK2NET` | Native host of the CK2NET scripting layer; loads the managed host and mod plugins. | none |
| `CK2UI` | Native web UI host (WebView2 composition capture, D3D9 draw, JS bridge, pointer/keyboard input, active/keyboard ownership, tooltip suppression, view table/anchors/client area): flat C ABI for CK2NET, lazy runtime startup, reports `Unavailable` with one logged reason when Windows or the WebView2 Runtime is unsuitable. | none |
| `enginefixes` | Native engine fixes: high-DPI mode with automatic gui_scale, resizable windowed window in stretch mode with mouse remap and frontend rebuild, cursor edge-pan focus gate ([plugins/enginefixes.md](plugins/enginefixes.md)). | `ck2se\config\enginefixes.json` |
| `CK2KEYBIND` | Native keybind engine: action table (101 GUI + 6 engine actions), chord grammar and validation, conflicts, `keybinds.json` overrides under the active user dir, mod-defined custom action registry and flat C ABI for CK2NET; SDL input front end, toggle/menu/capture gates, camera pan, engine taps and live matcher dispatch (guiButton/checkbox detours, carrier F12). | none |

`ck2net.dll`, `ck2ui.dll`, `enginefixes.dll` and `ck2keybind.dll` are built into `build\bin\<Config>\plugins` and ship. The `wasd_pan` example is source-only under `examples/wasd_pan/` (tutorial in [plugins/wasd-pan.md](plugins/wasd-pan.md)); it is not built, staged or shipped.

Every plugin logs through the core's Logging interface into the run's dated log under `<user directory>\ck2se\logs`, which also names every load and rejection. The core also exports `CK2SE_Initialize()` and `CK2SE_IsEnabled()`.

## Extension surfaces

| Surface | Exposed by | Current state |
| --- | --- | --- |
| Code hooks | Trampoline interface (id 3): `InstallByID`, `InstallByAddress`, `Uninstall` | 5-byte detours with a near branch pool, shared listeners, guarded listener faults and byte-for-byte restore on the last uninstall; every CK2AL function id resolves for `InstallByID`; the example plugin `wasd_pan` hooks two ids plus `SDL_GetKeyboardState` by address |
| Typed engine structures | Public headers under `ck2se/include/` | layout mirrors (`ck2se_abi.h`, `c_character.h`, `c_trigger.h`, `c_clause.h`, `c_compound_trigger.h`, `c_generic_no_arg_effect.h`, `c_excommunicate_effect.h`) and title-id mask constants (`ck2se_title_pool.h`), with `static_assert`ed sizes and offsets; `headers_test` checks the seven layout headers and `ck2se_headers_standalone` compiles each header alone |
| Events and lifecycle | Messaging interface (id 2), SaveEvents (id 10), `ck2se_game_events.h` | `PostLoad` / `PostPostLoad`, plugin-to-plugin messages, six save/load events; event/on_action payload layouts and message ids 2-4 are defined but not emitted by the core |
| Script keyword registration | Core `Script` interface (id 4) is reserved and answers `nullptr` | CK2NET's native plugin registers triggers, effects and overrides over the engine key table through its clause-creator and effect-factory detours; the key census and generators are in `ck2net/gen/census` and [generators.md](generators.md) |
| State across saves | SaveEvents + UserDirectory | CK2SE observes the game's save/load path and locates the user folder; it defines no save-file format of its own |

## What CK2SE writes

CK2SE never modifies, moves or patches game files, mod files or `settings.txt`. It reads `.mod` descriptors, `settings.txt`, `<mod>\ck2se\plugins` DLLs and plugin `<name>.json` files. The only files it writes:

- `<CK2 user dir>\ck2se\logs\CK2SE-<YYYY-MM-DD-HHMMSS>.log`: one dated log per run (fallbacks `%LOCALAPPDATA%\CK2SE\logs`, then `%TEMP%\ck2se\logs`); if none is writable the core disables itself.
- `<CK2 user dir>\ck2se\logs\CK2SE-refused-<YYYY-MM-DD-HHMMSS>.log`: one line when the instance guard refuses a second core initialisation.
- Plugin configs under `<CK2 user dir>\ck2se\config` (`enginefixes.json`, `keybinds.json`, `plugins\<plugin>.json`), CK2NET caches under `<active user dir>\ck2se\cache`, and the CK2UI WebView2 profile under `<CK2 user dir>\ck2se\cache\webview2`; see [user-data.md](user-data.md).
- `gameExe` in `%LOCALAPPDATA%\CK2SE\config.json` (override with `CK2SE_CONFIG`; the same per-user JSON config the `ck2se` CLI uses), saved when the launcher's file picker resolves the game.
- `%TEMP%\ck2se-dotnet10-aspnetcore-runtime.exe` and `%TEMP%\ck2se-webview2-bootstrapper.exe` while a first-run prerequisite install runs; the launcher deletes them afterwards.

It may live in the game folder, the folder holding `CK2game.exe`.

## Diagnostics

The dated log under `<CK2 user dir>\ck2se\logs` is the first place to look. If a run right after a regeneration logs `address library rejected: ...`, the bin is stale, not a broken build: the core reads the game exe's folder first and the DLL's folder second, so a hand-placed copy shadows the refreshed one, and an old format-1 bin logs `BadFormatVersion: unsupported CK2AL format version` and disables the core (`CK2SE disabled: address library does not describe this build`). `address library not found - log-only mode` means no bin was found. A rebuild refreshes `dist\` from the staged tree and a bin copied elsewhere is not refreshed: after a `dist` change, replace any hand-placed bin or delete it.

## Tests

Build commands, test tiers and live-game recipes are in [build.md](build.md) and [testing.md](testing.md). `ck2se test` runs the game-free Tier A suites; `ck2se test --game <path>` adds Tier B; `ck2se smoke` and the tamper/check-loaded verbs are Tier C.
