# Building CK2SE

CK2SE builds its native targets (C++, CMake, Visual Studio 17 2022 x64) and managed targets (C#, .NET 10 SDK). `ck2se`, built from `tools/Ck2se/Build` and bootstrapped by the committed `ck2se.cmd` shim, is the single entrypoint: toolchain discovery, generator gates, build, tests and staging. CI calls it.

From cmd run `ck2se <verb>`; PowerShell `.\ck2se <verb>`; Git Bash `./ck2se.cmd <verb>`. The shim finds `dotnet` (`PATH`, `%DOTNET_ROOT%`, `%ProgramFiles%\dotnet`), builds the CLI when missing or stale, and forwards arguments and exit code. `--rebuild-tool` (or `CK2SE_REBUILD_TOOL=1`) forces a rebuild. No install step is needed.

Related: [testing.md](testing.md), [releasing.md](releasing.md), [generators.md](generators.md), [publication-gate.md](publication-gate.md).

## Quick start

```
ck2se --help           # print usage (a bare `ck2se` prints the same)
ck2se all              # build, then Tier A tests
ck2se build
ck2se test
ck2se release          # build + Tier A + release zip, checksums and checks
ck2se configure        # once: game path, mod folder, install folder, toolchain
ck2se configure --show # config path, saved values, defaults
```

`ck2se test` is the CI gate and needs no game; only `--game` enters Tier B ([testing.md](testing.md)). `ck2se release` is the one-command releasable build from a clean checkout; tagging is in [releasing.md](releasing.md).

### Verbs

| Verb | What it does |
| --- | --- |
| `configure` | Save per-machine defaults once: game path, mod folder, install folder, toolchain overrides. Writes only the user config file. |
| `cmake-configure` | Resolve the toolchain and run `cmake --preset default`. |
| `build` | Generator gates, native and managed builds, template check, stage `dist\`. |
| `start` | Launch `build\bin\<Config>\CK2SE.exe` with the game (Release; `--preset debug` for Debug); runs `build` first when the build-tree runtime is incomplete. The launcher stays open printing the dated core log live until the game exits; `-- <args>` goes to the game, `--timestamps` / `-ts` shows log timestamps and level labels, `--dry-run` prints the plan. |
| `test` | `build`, then every Tier A (game-free) suite; `--game` adds Tier B. |
| `all` | `build` then `test`. |
| `clean` | Delete `build\` and `dist\`; `--all` also deletes .NET `bin\` and `obj\` folders. |
| `deploy` | Copy the staged `dist\` tree into `--install-dir`. Explicit only; never part of `build`, `test` or `all`. |
| `package` | `build`, then write `dist\ck2se-<version>.zip` and `.zip.sha256`. |
| `release` | `build`, Tier A tests, `package` and artifact checks; the first failure stops the run. |
| `verify-artifacts` | Re-run the artifact checks on `dist\` and the zip without rebuilding. |
| `new-mod <folder>` | Scaffold and build a CK2NET mod project in the folder; `--deploy` copies it into `--mods-root`. |
| `new-plugin <folder>` | Scaffold and build a standalone native C++ plugin project in the folder; `--deploy` copies the mod layout into `--mods-root`. |
| `host` | Build the ck2net managed host, fixtures and sample; `--run` also runs them. |
| `smoke`, `check-loaded`, `tamper-al`, `wasd-read-table` | Tier C live-game diagnostics ([testing.md](testing.md)). |
| `help` | Print the usage (a bare `ck2se`, `--help`, `-h`). |

`plugin-fixtures` and `launcher-process-test` are internal CTest helpers.

### Options

`ck2se --help` prints every option. The common ones:

| Option | Meaning |
| --- | --- |
| `--preset debug\|release` / `--target <name>` | Native CMake configuration (default `release`); target(s) to build, repeatable. |
| `--cmake <exe>` / `--vs-root <dir>` / `--dotnet <dotnet.exe>` | Explicit toolchain; `--dotnet` also locates the host pack beside it. |
| `--config <path>` | User config file to use instead of the default or `CK2SE_CONFIG`. |
| `--show` / `--set <key>=<value>` / `--reset` / `--yes` / `--interactive` | `configure`: print values; save a key (repeatable); clear the file; accept discovered defaults; force prompts. |
| `--include-known-failures` | `ctest`: include known-failing tests (none currently; alias `--known-failures`). |
| `--game [CK2game.exe]` | `test`: also run Tier B (no value uses `CK2_GAME_EXE` or saved `game.exe`). `deploy`: refuse that game folder. `smoke`: game to launch. `check-loaded` / `wasd-read-table`: process to inspect. |
| `--install-dir <dir>` / `--mods-root <dir>` | `deploy` install folder (default: saved `install.dir`, else `<Documents>\Paradox Interactive\Crusader Kings II\ck2se`); `new-mod` mod folder (default: saved `mods.root`, else `...\Crusader Kings II\mod`). |
| `--version <version>` / `--zip <path>` | `release`/`package`/`verify-artifacts`: override `VERSION` for names and stamps (no value prints the CLI version). `verify-artifacts`: check another archive with the same basename. |
| `--dry-run` / `--all` | Print the planned steps or entries and write nothing. `clean`: also remove .NET `bin\` and `obj\`. |
| `--id`, `--name`, `--path`, `--deploy`, `--force` | `new-mod`/`new-plugin`: mod or plugin id (default: folder name, lowercased with underscores; names the deployed mod folder), display name (default: folder name; any text, spaces allowed; descriptor/plugin name), project folder (same as the positional `<folder>`), deploy the built project, clear the output folder (keeping `.git`) and scaffold fresh. |
| `--api-dir` (`--ck2net-api-dir`) | `new-mod`: folder holding `ck2net.api.dll`. |
| `--ck2se <dir>`, `--include-dir <dir>` | `new-plugin`: CK2SE checkout or install folder holding the plugin headers (`ck2se\include` or `include`), or the header folder directly (default: this checkout). `--vs-root` names the Visual Studio install. |
| `--run` | `host`: also run the `test-host` fixtures, the Hearthlight sample run and witness. |
| `--menu-wait-seconds`, `--shot`, `--shot-mode window\|screen\|auto`, `--log-tail`, `--no-close` | `smoke`: menu wait (default 45 s), capture path and mode, log-tail copy path, skip `WM_CLOSE`. |
| `--mode`, `--source`, `--dest`, `--log`, `--table-rva`, `--flag-rva`, `--test-dir` | `tamper-al`: mode `badsha\|badmagic\|badsize\|remove` (default `badsha`), source and destination library. `check-loaded`: log file. `wasd-read-table`: table and flag RVAs (decimal or `0x` hex). Internal test helpers: `--test-dir`, `launcher-process-test` mode `passthrough\|refusal`. |

An option resolves as **explicit flag > environment variable > saved user config > discovery/built-in default**. Environment: `CK2SE_PRESET`, `CK2_GAME_EXE`, `CK2SE_INSTALL_DIR`, `CK2SE_MODS_ROOT`, `CK2SE_DOTNET`, `CK2SE_CMAKE`, `CK2SE_VS_ROOT`. `CK2SE_MODS` (launcher enabled mods) and `CK2SE_DIR` (managed API folder for mod projects) are not path defaults. PowerShell spellings (`-Preset`, `-DryRun`, `-GameExe`, ...) are aliases. A bare `ck2se` with no arguments prints the usage and exits 0. With no verb, any of `--preset`, `--target`, `--test`, `--clean`, `--configure`, `--cmake` or `--vs-root` runs only the original native CMake driver.

`build`, `test`, `package`, `release` and `verify-artifacts` are game-free: no game executable is read or started and no user CK2 folder is touched. A bare `test` stays Tier A even when `game.exe` is saved or `CK2_GAME_EXE` is exported; `test --game` reads the executable read-only. `deploy` and `new-mod --deploy` are the only verbs that write to user CK2 folders (`new-mod --deploy` copies the built mod into `--mods-root`; `deploy` refuses a game installation). `configure` writes only the user config file outside the repository. Everything else writes under the repository (`build/`, `dist/`, project `bin/` and `obj/`), plus the sample logs `%TEMP%\hearthlight-host-run.log` and `%TEMP%\ck2net-verify-host-run.log`.

## Requirements

- Windows x64.
- Visual Studio 2022 with the MSVC v143 x64 C++ toolset (C++20) and the "C++ CMake tools for Windows" component (`vswhere.exe` finds it when `cmake` is not on `PATH`).
- CMake 3.21 or newer (ships with the Visual Studio component, with `ctest`).
- The .NET 10 SDK: `global.json` pins `10.0.100` with `rollForward: latestFeature`, so any 10.0 SDK from 10.0.100 up works. Its host pack (`Microsoft.NETCore.App.Host.win-x64`) supplies `hostfxr.h`, `nethost.h`, `nethost.lib` and `nethost.dll` for `ck2net.dll`, `test-host.exe` and `ck2net_plugin_test.exe`; `ck2se` passes its `runtimes\win-x64\native` folder to CMake as `-DCK2NET_NETHOST_DIR`.
- The Windows SDK installed with Visual Studio, including the C++/WinRT headers (`cppwinrt\winrt\windows.graphics.capture.h`), for `ck2ui.dll`.
- `git` on `PATH` for the publication gate. No Node.js.

`ck2ui.dll` pins the native WebView2 SDK to NuGet `Microsoft.Web.WebView2` `1.0.4402.50`. The first configure downloads the package from nuget.org (network access needed, or place the SHA-256-verified `.nupkg` in the cache), verifies its SHA-256 and extracts it under `build\third_party\webview2\`; later configures reuse that cache offline. The WebView2 Runtime itself is not needed to build, load or test the plugin. The SDK licence notice is reproduced in `NOTICE`.

A missing prerequisite fails naming what to install and the override option (`--cmake`, `--vs-root`, `--dotnet`). Save overrides once with `ck2se configure --set dotnet=... --set cmake=...`.

## User configuration

`ck2se configure` saves the per-machine paths once so every command uses them:

```
ck2se configure                         # prompts with discovered defaults
ck2se configure --yes                   # accept discovered/kept defaults
ck2se configure --show                  # config path, saved values and defaults
ck2se configure --set game.exe="<path to CK2game.exe>" --set mods.root="<CK2 mod folder>"
ck2se configure --set install.dir="<install folder>"
ck2se configure --set dotnet="<dotnet.exe>" --set cmake="<cmake.exe>" --set vs.root="<VS install>"
ck2se configure --set mods.root=        # empty value clears a key
ck2se configure --reset --yes           # clear the saved config
```

| | |
| --- | --- |
| Default path | `%LOCALAPPDATA%\CK2SE\config.json` |
| Path override | `--config <path>` (any verb) or `CK2SE_CONFIG`; `--config` wins |
| JSON keys | `version` (1), `gameExe`, `installDir`, `modsRoot`, `dotnet`, `cmake`, `vsRoot` |
| `--set` keys | `game.exe`, `mods.root`, `install.dir`, `dotnet`, `cmake`, `vs.root` (JSON spellings accepted; empty clears) |

The file is plain JSON, per user, never in the repository. A missing file is an empty config, unknown keys are ignored, and a malformed file or bad value fails naming the file and key (`ck2se configure --reset` fixes it). Values are absolute paths (`~` and `%VARIABLES%` expanded on save; relative refused). The launcher shares the file: it reads `gameExe` and saves the path chosen in its picker, leaving other keys unchanged.

Validation on save:

- `game.exe` must exist, be a file and be named `CK2game.exe`; another size or hash is saved with a loud warning (the launcher and Tier B refuse it later). The game is optional: an empty answer or `-` skips it.
- `mods.root` and `install.dir` run through the deploy guards and must not equal, contain or lie inside the other saved folder.
- `dotnet` and `cmake` must exist; `vs.root` must hold `VC\Tools\MSVC`. Unset keeps auto-discovery.

Interactive mode prompts with the saved (if valid) or discovered default in `[brackets]`, re-prompts on invalid answers and saves nothing on cancel. `--yes` keeps a valid saved value and falls back to the discovered default with a warning. Redirected input without `--yes` refuses (`--interactive` forces prompts); `--reset` needs `--yes` without a terminal; `--set` validates the whole batch before writing; `--dry-run` validates without writing.

Discovery proposes the standard Steam location and the Documents CK2 mod and `ck2se` folders; other verbs never guess a game path. `configure --show` prints the path and its source (`default`, `CK2SE_CONFIG` or `--config`), each key as `saved` or `<unset>` with its default, environment overrides and the precedence order. Tests use temporary paths via `--config` and never touch the real file.

### Per-mod build config

A C# mod project has its own per-mod, per-machine build config at `%LOCALAPPDATA%\CK2SE\<modid>.build.json`, separate from `config.json`. `ck2se new-mod` writes it at scaffold time; the project's `mod.cmd configure` discovers or prompts and overwrites it (a malformed existing file is tolerated and replaced). Override the path with `CK2SE_BUILD_CONFIG`, `--config <file>` for `mod.cmd`, or `-p:Ck2NetBuildConfig=<file>` for MSBuild. Keys: `version` (1), `modId`, `ck2seDir`, `apiDir`, `modsRoot`, `dotnet`.

The mod project's `Foo.csproj` and `mod.cmd` resolve the same paths; `mod.cmd` passes its resolved values as `-p:Ck2NetApiDir` / `-p:ModsRoot` and prints the folder it deploys into. Precedence:

| Setting | Order (highest first) |
| --- | --- |
| `Ck2NetApiDir` | `-p:Ck2NetApiDir` > valid `CK2SE_DIR` > build config `apiDir` > CK2SE checkout above the project (`build\bin\Release\ck2net\managed`, then `Debug`) |
| `ModsRoot` | `-p:ModsRoot` > `CK2SE_MODS_ROOT` > build config `modsRoot` > `%USERPROFILE%\Documents\Paradox Interactive\Crusader Kings II\mod` |
| Build config file | `-p:Ck2NetBuildConfig` > `CK2SE_BUILD_CONFIG` > `%LOCALAPPDATA%\CK2SE\<modid>.build.json` |

The config reader in MSBuild decodes JSON string escapes (`\uXXXX`, `\\`, `\"`), so literal Unicode paths and paths containing `&` or `'` work the same from `mod.cmd`, `dotnet build`, and `ck2se new-mod`. Details and the `mod.cmd` verbs are in [ck2net-templates.md](ck2net-templates.md).

### Per-plugin build config

A native plugin project scaffolded by `ck2se new-plugin` follows the same convention in its own file, `%LOCALAPPDATA%\CK2SE\<pluginid>.build.json` (override with `CK2SE_BUILD_CONFIG` or `--config <file>` for `plugin.cmd`); do not reuse a C# mod's id for a plugin, or one config overwrites the other. `new-plugin` writes it at scaffold time; the project's `plugin.cmd configure` discovers or prompts for the machine paths and rewrites it (a malformed existing file is tolerated and replaced). Keys: `version` (1), `pluginId`, `ck2seDir`, `includeDir` (folder holding `ck2se_plugin_api.h` and `ck2se_hook.h`), `modsRoot`, `vsRoot` (Visual Studio 2022 install folder). `plugin.cmd build` compiles `build\<id>.dll` with `cl.exe` through `vcvars64.bat` (MSVC x64, C++20, `/MT`); `plugin.cmd deploy` copies `<ModsRoot>\<id>.mod`, `<id>\descriptor.mod` and `<id>\ck2se\plugins\<id>.dll` (plus `<id>.json` when present). The source file and artifacts use the id (the project folder name); the declared plugin name is the display name (`--name`). The project folder records no machine paths; verbs and discovery are in [plugins/wasd-pan.md](plugins/wasd-pan.md).

## Toolchain discovery

Overrides resolve as flag > environment (`CK2SE_DOTNET`, `CK2SE_CMAKE`, `CK2SE_VS_ROOT`) > saved config (`dotnet`, `cmake`, `vs.root`) > discovery:

- **.NET**: the resolved value, else `dotnet` on `PATH`, then `%DOTNET_ROOT%\dotnet.exe`, then `%ProgramFiles%\dotnet\dotnet.exe`. The CLI runs `dotnet --version` from the repository root so `global.json` selects the SDK, and fails with the pin and download page when none matches. The host pack is the highest complete version folder under that `dotnet.exe`'s `packs` directory whose `runtimes\win-x64\native` holds all four files; it is printed and passed to CMake as `-DCK2NET_NETHOST_DIR`. `ck2se host` resolves it the same way and accepts `--dotnet`.
- **Visual Studio and CMake**: the resolved `--cmake` / `--vs-root` (or env/saved) value, else `cmake` on `PATH`, then `vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64` and the CMake component under that install. `cmake --version` must be 3.21 or newer; `ctest` resolves beside `cmake` first, then on `PATH`.
- No hardcoded machine, user, Visual Studio or game path exists in the tool; `ck2se configure` only proposes the standard Steam and Documents locations.

## What each verb drives

`cmake-configure` resolves and prints the toolchain, then runs `cmake --preset default -DCK2NET_NETHOST_DIR=<host-pack native dir>` (writes `build\CMakeCache.txt`). `build`, `test` and `all` configure automatically when `build\CMakeCache.txt` is missing or the cached `CK2SE_VERSION` differs from the release version.

`build` is incremental: each stage records a fingerprint under `build/` and skips rebuilding when its inputs are unchanged and its outputs exist. A warm `build` costs about a second; the generator gates still run on every invocation. The steps run in order:

1. `dotnet build` (Release) of `tools/Ck2se/Tools`, `ToolsTests`, `tools/publication-gate` and `tools/Ck2se/BuildTests`.
2. The generator `--check` gates before generated code compiles: `gen-abi`, `gen-scope-links`, `gen-override-table`, `gen-key-precedence`, `gen-keybind-actions`, `gen-content`, `import-base-members`, `gen-base-types --check --coverage`, `gen-native-keys --check --coverage`, `check-base-coverage`; a failing gate names the regenerating command. The ck2net tooltip placement gate checks that `EffectTooltip` is not exposed on body-side types. Pipeline and data layout: [generators.md](generators.md).
3. The native CMake build of every target in parallel (`cmake --build --preset release --parallel`, or `debug`), skipped when no native input changed.
4. The ck2net host build (`ck2se host` without `--run`): `ck2net.host`, `ck2net.api`, `ck2net_standin.dll`, `ck2ui_standin.dll`, `ck2keybind_standin.dll` and `ck2keybind_standin_nogetapi.dll` into `build\bin\<Config>\ck2net\managed\`; `test-host.exe` and `nethost.dll` into `build\bin\<Config>\ck2net\`; test fixture mods and the Hearthlight sample build into `build\ck2net-fixtures\mods\` (tests only, never into the runtime tree or `dist\`). The shared `Ck2Net.Api` and `StandinWrapper` projects build once, then the fixture projects build in parallel with `--no-dependencies` when their sources changed. `CK2SE_DIR` points at that managed folder so mod and sample projects compile on a clean checkout.
5. Stage the build-tree runtime: copy `ck2al\dist\ck2al-3-3-3-0.bin` beside `ck2se.dll` and the managed host payload into `build\bin\<Config>\plugins\managed\` so `ck2se start` resolves ids and loads CK2NET like an installed tree.
6. `Ck2Net.Surface`, `samples\HearthlightTests` and `CompatHarness` (Release). The shared `Ck2Net.Api`, `CK2NET.Host`, `LegacyV1` and `Hearthlight` projects build once and the three roots restore once, then the three build in parallel with `--no-dependencies`; the sample localisation csv and output checks (`Hearthlight.dll`, `.deps.json`) follow.
7. The bundled CK2 Options mod build (`ck2options\ck2options.csproj` and its tests, Release, into `ck2options\bin\<Config>\net10.0\`), then stage its mod folder at `build\bin\<Config>\mods\ck2options\`: the assembly, `.deps.json`, `.runtimeconfig.json` and `mod.json` under `ck2se\net\`, the presets under `presets\`, and the committed `ui\` tree under `ui\`. The mod folder is the `mods\ck2options\` shape the install and the release ship.
8. The template build check (skipped when the template, build tool, API assembly and SDK are unchanged since its last pass): copies `ck2net\templates\ck2net` (including its `.gitignore`) to `build\template-check\Foo`; runs `mod.cmd configure` over a deliberately malformed config file with Unicode/`&`/`'` `apiDir` and `modsRoot` paths; checks a plain `dotnet build` with explicit `-p` flags leaves `ModsRoot` absent; uses `msbuild -getProperty` to verify `Ck2NetApiDir` and `ModsRoot` resolve from the written config and from an escaped (`\uXXXX`) config; checks `mod.cmd build` leaves `ModsRoot` absent; checks `mod.cmd deploy` places the six mod files; with a stale config whose `apiDir`/`modsRoot` point elsewhere and valid `CK2SE_DIR`/`CK2SE_MODS_ROOT` set, checks `mod.cmd deploy` uses the environment paths and prints that same target.
9. The plugin template build check (skipped on the same unchanged-input rule): scaffolds `ck2se\templates\ck2plugin` to `build\template-check\FooPlugin`; runs `plugin.cmd configure` over a deliberately malformed config; builds `Foo.dll` with `cl.exe` and checks no deploy happened; verifies the DLL exports `Ck2sePlugin_Version` and `Ck2sePlugin_Load` with `dumpbin /exports`; deploys into a redirected `ModsRoot` (path with spaces and `&`) and checks the launcher descriptor, `descriptor.mod`, DLL and optional `Foo.json`.
10. Stage `dist\` from the layout list in `tools/Ck2se/Build/DistLayout.cs`: install files at the root (`CK2SE.exe`, `ck2se.dll`, `ck2al-3-3-3-0.bin`, `plugins/`), the bundled mod folder under `mods/ck2options/` (every file in the build-tree mod folder), the public plugin headers under `include/` (`ck2se_plugin_api.h`, `ck2se_hook.h`) plus `README.md`, `LICENSE`, `NOTICE`. Only missing or changed files are copied, so unchanged `dist\` files keep their timestamp and a running game holding them does not fail the stage; a changed file that is locked fails immediately naming the file and the process reading from `dist\`. Stale files and empty directories no longer in the layout are removed, and a locked one fails the same way. Nothing is staged outside `dist\`; the Hearthlight sample and `wasd_pan` example are not staged.

`start` runs `build\bin\<Config>\CK2SE.exe` in place: the built launcher with its own `ck2se.dll`, address library (`ck2al-3-3-3-0.bin`) and plugins (with `plugins\managed\`) under `build\bin\<Config>\`, not `dist\` or an installed copy. It runs the `build` stage first when that build-tree runtime is incomplete; an existing runtime is launched as-is (run `ck2se build` to refresh it). A resolved `--game` / `CK2_GAME_EXE` / saved `game.exe` is passed as `--game <path>`; when empty the launcher finds the game itself (drop-in, remembered, Steam, picker). Arguments after `--` are forwarded to the launcher/game (`ck2se start -- -mod mymod`). `--timestamps` (alias `-ts`) forwards `--timestamps` to the launcher so followed log lines show their timestamp and level label; by default lines show just the message, with warn/error carried by color and blank lines separating sections and plugin blocks. The launcher stays open, prints new lines from the run's dated log under `<CK2 user dir>\ck2se\logs` as they arrive (styled by level and a compact plugin loading report; color off when redirected or `NO_COLOR` is set), and exits with the game's exit code when the game exits; `start` returns then. `--dry-run` prints the build steps and the exact launcher command and launches nothing.

`test` runs `build` first (incrementally), then the Tier A suites concurrently (their output is printed in the fixed suite order): `ctest --preset <preset> --output-on-failure` (`KnownFailingNativeTests` in `TestStage.cs` is empty; `--include-known-failures` runs all), `ToolsTests` and `BuildTests`, `samples/HearthlightTests`, `ck2options mod tests`, `Ck2Net.Surface --self-test` and `--validate`, the v1 `CompatHarness`, `ck2se host --run` (fixtures, sample run, witness; the fixture groups use their own loopback ports and per-group fixture copies), `ck2net_plugin_test --skip-image`, `registry_gate_test` and the publication gate.

`--game` adds Tier B (CK2AL resolver, ledger and generator checks, image-gated plugin harness, Surface localisation proof), otherwise a skip notice prints. `test` prints per-suite counts and a timing table and clears `CK2_GAME_EXE` for its children, so a bare `test` stays game-free. `--dry-run` prints the steps.

`clean` deletes `build\` and `dist\`; `clean --all` also deletes every `bin\` and `obj\` folder (except `.git` and `ck2al\dist`). `ck2se.cmd` rebuilds the CLI on the next run after its `bin\` is removed.

`deploy` is an explicit developer install from a source checkout (a user install extracts the release archive into the CK2 game folder). It needs `dist\` from a prior `build` and copies the staged files into `--install-dir` (flag > `CK2SE_INSTALL_DIR` > saved `install.dir` > `<Documents>\Paradox Interactive\Crusader Kings II\ck2se`; a redirected Documents folder works). Logs and plugin config overrides in the target stay in place. `deploy --dry-run` lists every source-to-destination pair and writes nothing. Before writing, `deploy` refuses:

- a target that is or lies inside a CK2 game installation (any ancestor holding `CK2game.exe`, or the resolved game executable's folder);
- a folder holding `settings.txt` (the CK2 user directory), a path whose leaf is `settings.txt`, or any destination named `settings.txt`;
- an existing file as the target folder;
- a missing `dist\` tree or staged file: run `build` first.

`package` runs `build` and writes `dist\ck2se-<version>.zip` (one top-level `ck2se-<version>/` folder with the layout files plus `SHA256SUMS`), `dist\ck2se-<version>.zip.sha256` and the staged `dist\` tree. Layout, stamp, allowlist, publication and archive-reopen checks run before and after the archive is written; entry order and timestamp (2000-01-01 UTC) are fixed. `verify-artifacts` runs the same checks without rebuilding. `release` runs `build`, the whole game-free `test` stage and `package`; the first failure exits 1. Artifact content rules and the release procedure are owned by [releasing.md](releasing.md).

**Versions.** The single release version is `VERSION` at the repository root (one line). The plugin ABI version, host ABI table version, `wasd_pan` example plugin version and Hearthlight `supported_version` are independent contracts and do not move on a release bump. `--version` overrides `VERSION` for a preview or local tag simulation. All version sources and the bump, tag and publish procedure are in [releasing.md](releasing.md).

`host` builds the managed host, stand-in, `test-host` and fixtures standalone (`--dotnet` overrides the SDK); `host --run` also runs the fixtures, the Hearthlight sample run and witness. `new-mod` scaffolds a C# mod project ([ck2net-templates.md](ck2net-templates.md)); `new-plugin` scaffolds a native C++ plugin project ([plugins/wasd-pan.md](plugins/wasd-pan.md)). The Tier C diagnostics (`smoke`, `check-loaded`, `tamper-al`, `wasd-read-table`) default to `dist\` for launcher files, read the newest dated core log under `<CK2 user dir>\ck2se\logs`, and never run in `test` or CI ([testing.md](testing.md)).

## Compiler and link settings

- C++20 (`/std:c++20`), x64, `/W4`, `/EHsc`.
- Static CRT: `/MT` (`MultiThreadedDebug` in Debug).
- `UNICODE`, `_UNICODE`, `WIN32_LEAN_AND_MEAN`, `NOMINMAX` on Windows targets.
- Release uses the MSVC default `/O2`.
- Debug keeps the release MSVC `std::string` layout (`_ITERATOR_DEBUG_LEVEL=0`) and disables incremental linking, so ABI static asserts and fault-site tests behave as in Release.
- Plugins export `Ck2sePlugin_Version` (data) and `Ck2sePlugin_Load`; `CK2SE.exe` is a Windows GUI executable (`wWinMainCRTStartup`).

## Solution file

`ck2se.sln` at the repository root is the classic Visual Studio solution (Format Version 12.00) for the managed side: Visual Studio 2022 and the .NET 10 SDK open it, and `dotnet build ck2se.sln -c Release` builds it. It holds 25 projects in solution folders, all repository-relative:

| Solution folder | Projects |
| --- | --- |
| `ck2net/src` | `Ck2Net.Api`, `CK2NET.Host` |
| `ck2net/tools` | `Ck2Net.Surface` |
| `ck2net/tests/compat` | `CompatHarness`, `LegacyV1`, `Ck2Net.Api.V1` (v1 compile-time stub) |
| `ck2net/tests/test-mods` | the ten fixture mods `Bad`, `Good`, `Helper`, `Http`, `HttpDup`, `Native`, `NativeDup`, `Preserved`, `RoundTrip`, `StandinWrapper` |
| `samples` | `Hearthlight`, `HearthlightTests` |
| `ck2options` | `ck2options`, `ck2options.Tests` |
| `tools` | `Ck2se.Build`, `Ck2se.BuildTests`, `Ck2se.Tools`, `Ck2se.ToolsTests`, `PublicationGate` |

Configurations are `Debug|Any CPU` and `Release|Any CPU`. The template project `ck2net\templates\ck2net\Foo.csproj` is excluded (built by the template check). Native C++ targets stay CMake/CTest; open the repository folder in Visual Studio for those (`build\CK2SE.sln` is generated and not tracked).

The solution is a convenience, not a gate: no generator gates, template check or tests, no `dist\` stage and no deploy. `ck2se build`, `ck2se test`, `ck2se release` and CI remain the required path. The sample projects compile against the host build's `ck2net.api.dll` under `build\bin\<Config>\ck2net\managed`; run `ck2se build` or `ck2se host` once first, or pass `-p:CK2SE_DIR=<folder>` (or `-p:Ck2NetApiDir=<folder>`). The fallback checks Release first, then Debug. A solution build writes only each project's `bin\` and `obj\`.

## Direct CMake use

With `cmake` on `PATH` (or the Visual Studio CMake folder added to it):

```
cmake --preset default
cmake --preset default -DCK2NET_NETHOST_DIR="<host pack>\runtimes\win-x64\native"
cmake --build --preset release        # or --preset debug
ctest --preset release                # use --preset debug for Debug
```

`CMakePresets.json` defines the configure preset `default` (Visual Studio 17 2022, x64) and Debug/Release build and test presets. The native build never runs `dotnet`; it only reads headers and the import library from the host pack. Without `-DCK2NET_NETHOST_DIR`, CMake finds `dotnet` from `%DOTNET_ROOT%`, `PATH` or `%ProgramFiles%\dotnet` and picks the highest complete host-pack folder. The fixture set-up test and two launcher tests invoke the `ck2se` CLI, so build it through `ck2se.cmd` first.

## Output layout

Intermediate and test outputs go under `build/`; `ck2se build` stages the release layout under `dist/`:

```
build/bin/<Config>/
  CK2SE.exe, ck2se.dll            launcher and core
  ck2al-3-3-3-0.bin               address library (staged beside the core for start)
  plugins/                        ck2net.dll, ck2ui.dll, enginefixes.dll, ck2keybind.dll
    managed/                      CK2NET managed host payload (staged for start)
  mods/ck2options/                bundled mod folder: ck2se/net/, presets/, ui/
  tests/                          native tests, fixture DLLs, plugin/packaging fixtures
  ck2net/test-host.exe            native ck2net harness
  ck2net/nethost.dll
  ck2net/managed/                 ck2net.host.dll, ck2net.api.dll, ck2net_standin.dll, ck2ui_standin.dll, ck2keybind_standin.dll
build/lib/<Config>/               static and import libraries
build/ck2net-fixtures/mods/       test-host fixture mods and the Hearthlight sample build (tests only)
build/ck2net-fixtures/harness-*/  per-group test-host copies (simple, http, ui, keybind) for concurrent fixture runs
build/template-check/             template build checks (C# mod and native plugin) and redirected ModsRoot
build/ck2al-test/                 scratch output of the game-required CK2AL test
build/*.stamp                     input fingerprints of the incremental build stages

dist/                             staged install/release tree (updated incrementally; only changed files are written)
  CK2SE.exe
  ck2se.dll
  ck2al-3-3-3-0.bin               address library
  plugins/
    ck2net.dll
    ck2ui.dll
    enginefixes.dll
    ck2keybind.dll
    managed/                      ck2net.api.dll, ck2net.host.dll,
                                  ck2net.host.deps.json, ck2net.host.runtimeconfig.json
  mods/ck2options/
    ck2se/net/                    ck2options.dll, ck2options.deps.json,
                                  ck2options.runtimeconfig.json, mod.json
    presets/                      traditional.json, ck3-wasd.json, labels.json
    ui/                           index.html, assets/ (committed web UI build)
  include/                        plugin ABI headers: ck2se_plugin_api.h, ck2se_hook.h
  README.md
  LICENSE
  NOTICE
  ck2se-<version>.zip             package output: one ck2se-<version>/ folder + SHA256SUMS
  ck2se-<version>.zip.sha256
```

The archive root is the install folder: extracting `ck2se-<version>/` puts `CK2SE.exe`, `ck2se.dll`, `ck2al-3-3-3-0.bin`, `plugins/`, `mods/ck2options/`, `include/` and the documents side by side, with no `runtime/` folder. `mods/` holds only the bundled CK2 Options mod; its folder is a CK2NET mod folder, and CK2NET loads its `ck2se\net` assemblies from there (before enabled CK2 mods) without any CK2 launcher descriptor. The primary install is the archive itself: extract it into the CK2 game folder and run `CK2SE.exe` with no arguments (it finds `CK2game.exe` beside it or in its parent). `deploy` is the optional developer install. The Hearthlight sample and the `wasd_pan` example stay under `samples/Hearthlight` and `examples/wasd_pan`; the `wasd_pan` example is source-only and not built. Harnesses, `test-host.exe`, `nethost.dll`, `ck2net_standin.dll`, `ck2ui_standin.dll`, `ck2keybind_standin.dll`, `ck2keybind_standin_nogetapi.dll`, `.pdb` files, `ck2net.api.deps.json` and fixture outputs stay under `build\`. The Tier C diagnostics default to `dist\` for launcher files; the core log is read under `<CK2 user dir>\ck2se\logs`.

## Target map

| CMake target | Type | Output | Sources |
| --- | --- | --- | --- |
| `CK2SE_Loader` | executable | `CK2SE.exe` | `ck2se/loader/main.cpp`, `ck2se/core/init_signal.cpp` |
| `CK2SE` | shared library | `ck2se.dll` | `ck2se/core/*` (core set) |
| `CK2NET` | shared library | `plugins/ck2net.dll` | `ck2net/Plugin/*.cpp` (no test seam), `ck2net/Host/native/*.cpp` (no fixtures), `ck2se/core/registry_gate.cpp` |
| `CK2UI` | shared library | `plugins/ck2ui.dll` | `ck2ui/src/*.cpp` (plugin exports, view engine and pure geometry, WebView2 composition/capture and JS bridge, D3D9 Present/EndScene draw, SDL input/tooltip hooks) |
| `ENGINEFIXES` | shared library | `plugins/enginefixes.dll` | `enginefixes/src/*.cpp` (plugin exports, config core, high-DPI gui_scale/awareness and resizable-window hooks) |
| `CK2KEYBIND` | shared library | `plugins/ck2keybind.dll` | `ck2keybind/src/*.cpp` (plugin exports, flat ABI, pure core and store) |
| `CK2NET_TestSeams` | shared library | `tests/ck2net/ck2net.dll` | as `CK2NET` plus the test seam and `CK2NET_TEST_SEAMS` |
| `ck2ui_plugin_test` | executable | `tests/ck2ui_plugin_test.exe` | `ck2ui/test/ck2ui_plugin_test.cpp` |
| `enginefixes_core_test` | executable | `tests/enginefixes_core_test.exe` | `enginefixes/test/enginefixes_core_test.cpp`, `enginefixes/src/enginefixes_config.cpp` |
| `enginefixes_plugin_test` | executable | `tests/enginefixes_plugin_test.exe` | `enginefixes/test/enginefixes_plugin_test.cpp` |
| `ck2keybind_core_test` | executable | `tests/ck2keybind_core_test.exe` | `ck2keybind/test/ck2keybind_core_test.cpp`, pure core and store |
| `ck2keybind_plugin_test` | executable | `tests/ck2keybind_plugin_test.exe` | `ck2keybind/test/ck2keybind_plugin_test.cpp` |
| `test-host` | executable | `ck2net/test-host.exe` | `ck2net/Host/test-host/main.cpp`, native clause/base/modifier sources and fixtures, `gen/ck2net_base_table.g.cpp` |
| `ck2net_standin` | shared library | `ck2net/managed/ck2net_standin.dll` | `ck2net/Host/test-mods/Standin/standin.cpp` |
| `ck2ui_standin` | shared library | `ck2net/managed/ck2ui_standin.dll` | `ck2net/Host/test-mods/Ui/ck2ui_standin.cpp` |
| `ck2ui_standin_nogetapi` | shared library | `ck2net/managed/ck2ui_standin_nogetapi.dll` | same source with `CK2UI_STANDIN_NO_GETAPI` |
| `ck2keybind_standin` | shared library | `ck2net/managed/ck2keybind_standin.dll` | `ck2net/Host/test-mods/Keybind/ck2keybind_standin.cpp` |
| `ck2keybind_standin_nogetapi` | shared library | `ck2net/managed/ck2keybind_standin_nogetapi.dll` | same source with `CK2KEYBIND_STANDIN_NO_GETAPI` |
| `ck2al_resolve_test` | executable | `tests/ck2al_resolve_test.exe` | `ck2al/gen/test/resolve_test.cpp` |
| test targets | executables | `tests/<name>.exe` | see `ck2se/test/CMakeLists.txt` |
| fixture targets | shared libraries | `tests/plugins`, `tests/abi`, `tests/hookfail` | `ck2se/test/plugins/*.cpp` |

`ck2se_core_base` is a static helper library holding the core translation units shared by the DLL and the game-free harnesses. `ck2se_headers_standalone`, `ck2net_content_table_check` and `ck2net_base_table_check` are compile-only object libraries that keep the public headers and generated tables checked on every build.

