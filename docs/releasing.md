# Releasing CK2SE

`ck2se release` builds CK2SE, runs every Tier A (game-free) gate and test,
packages the layout under `dist/` and verifies the archive before reporting
success. A `v<version>` tag runs the same command through
`.github/workflows/release.yml` and publishes the zip, checksum and release
notes. Build verbs and output layout are in [build.md](build.md).

## Version sources

There is one release version and several independent contract versions. Only the
first moves when releasing.

| Value | Source | Notes |
| --- | --- | --- |
| Release version | `VERSION` at the repository root, one non-empty line (`major.minor.patch` with optional `.tweak`, `-prerelease` or `+build`) | Stamped into `CK2SE.exe` (launcher string, `FileVersion`/`ProductVersion`), `ck2se.dll`, `ck2net.dll`, `ck2ui.dll`, `enginefixes.dll` and `ck2keybind.dll` resources, the core startup log line, managed and tool assembly versions, `CK2NET`, `CK2UI`, `EngineFixes` and `CK2Keybind` plugin versions, and archive/checksum names. Read by `ck2se`, `CMakeLists.txt` and `Directory.Build.props`; `--version` overrides it for a preview (reaches CMake and .NET as `-DCK2SE_VERSION` / `CK2SE_VERSION_OVERRIDE`) |
| CK2SE plugin ABI version | `kCk2seVersion` in `ck2se/include/ck2se_plugin_api.h` | Separate interface contract; move only on a plugin ABI change |
| CK2NET host ABI table version | generated `kAbiTableVersion` from `ck2net/gen/abi.csv` (`gen-abi`) | Moves only when a row is appended to `abi.csv` ([ABI.md](ABI.md)) |
| Example and sample versions | `examples/wasd_pan/wasd_pan.cpp`, `samples/Hearthlight/descriptor.mod` and `launcher.mod` | Not in the release; `wasd_pan` owns its plugin version; `supported_version` is CK2 compatibility, not the release version |

`--version` must match `major.minor.patch` with optional `.tweak`, `-prerelease`
or `+build` suffix (ASCII letters, digits, dot, plus, hyphen only; separators and
`..` rejected). Each numeric component is 0..255.

## Bumping a release

1. Edit `VERSION` (one line, for example `0.2.0`). No other source carries the
   release version.
2. Run `ck2se release`. It runs the generator `--check` gates, native and managed
   builds, Tier A game-free tests, packaging and artifact checks; any failure
   exits non-zero.
3. Check `dist\ck2se-<version>.zip` and `dist\ck2se-<version>.zip.sha256`, or
   re-run `ck2se verify-artifacts`.
4. Commit `VERSION` with the release changes, tag the commit `v<version>` and
   push the tag. The workflow validates that the tag version equals `VERSION`
   and runs `.\ck2se.cmd release`.

Tag pushes never pass `--version`; the tagged `VERSION` file is the single
source. `workflow_dispatch` accepts an optional `version` input for rebuilding or
previewing, passing `--version <version>` to the same command.

## Local tag simulation

From a clean checkout:

```
ck2se clean --all
ck2se release --dry-run              # prints the plan, writes nothing
ck2se release --version 0.1.0        # same run a v0.1.0 tag performs
ck2se verify-artifacts               # re-check dist\ and the archive
```

`release` is game-free and needs no saved user config. `--dry-run` lists every
stage and archive entry and writes nothing. `--version <version>` produces
`dist\ck2se-<version>.zip`, its `.sha256` sidecar and the archived `SHA256SUMS`.
`verify-artifacts --zip <path>` checks an archive copied elsewhere against the
staged `dist\` payload (keep the staged tree beside it; keep the
`ck2se-<version>.zip` basename, which sets the top-level folder).

## Release workflow

`.github/workflows/release.yml` triggers on a `v*.*.*` tag push (the version is
the tag without `v`, and must match `VERSION`) and on `workflow_dispatch` with an
optional `version` input. On `windows-latest` it checks out the repository,
installs the .NET SDK from `global.json`, runs `.\ck2se.cmd release`, renders
`.github/release-notes-template.md` (`@VERSION@`, `@ZIP@`, `@SHA256@`) into
`build/release-notes-<version>.md`, uploads the zip, sidecar and notes, and
creates the GitHub release with `gh release create`; versions containing `-` are
marked prerelease. `.github/workflows/ci.yml` runs `.\ck2se.cmd test` on every
push, pull request and manual dispatch.

## Artifact content rules

The release archive holds exactly the layout in
`tools/Ck2se/Build/DistLayout.cs`: `CK2SE.exe`, `ck2se.dll`,
`ck2al-3-3-3-0.bin`, `plugins/ck2net.dll`, `plugins/ck2ui.dll`, `plugins/enginefixes.dll`,
`plugins/ck2keybind.dll`,
`plugins/managed/` (`ck2net.api.dll`,
`ck2net.host.dll`, `.deps.json`, `.runtimeconfig.json`), the bundled CK2 Options mod
under `mods/ck2options/` (`ck2se/net/ck2options.dll`, `.deps.json`,
`.runtimeconfig.json`, `mod.json`, `presets/*.json`, `ui/index.html` and
`ui/assets/*`), `include/` (`ck2se_plugin_api.h`, `ck2se_hook.h`), `README.md`,
`LICENSE`, `NOTICE` - 35 files - under one `ck2se-<version>/` prefix, plus
`SHA256SUMS`. `NOTICE` carries the third-party notices, including the Microsoft
WebView2 SDK licence for the `WebView2LoaderStatic.lib` statically linked into
`ck2ui.dll` and the React, React DOM, Scheduler and classnames MIT notices for the
bundled web UI. `mods/` holds only the bundled CK2 Options mod, which CK2NET loads
from its `ck2se\net` folder without a CK2 launcher descriptor. There is no `runtime/`
folder: Hearthlight (`samples/Hearthlight`) and `wasd_pan` (`examples/wasd_pan`) are
developer material and are never staged. The archive never holds game files,
decompiled content, private data or build intermediates.

`ck2se package`, `release` and `verify-artifacts` enforce:

- exact match with the layout list in `dist\` and in the archive (no missing or
  extra file);
- an extension allowlist (`.exe`, `.dll`, `.bin`, `.json`, `.md`, `.h`, `.html`,
  `.js`, `.css`, `.svg`, plus bare `LICENSE`, `NOTICE`, `SHA256SUMS`) and path
  rules rejecting `CK2game.exe`,
  game data types, build/debug files, archives, and working-tree or decompiled
  paths;
- PE validity and release version stamps on shipped executables and libraries,
  and the release numeric `FileVersion` and version-prefixed `ProductVersion` on
  managed assemblies;
- rejection of any payload matching the CK2 game executable fingerprint;
- no decompiler markers or NUL bytes in text payloads;
- `tools/publication-gate --artifact` over the payload with the same patterns and
  allowlist as tracked files; any unallowlisted hit fails the release;
- an archive reopen after writing: entry names equal the layout plus
  `SHA256SUMS`, every entry hash matches the staged file, `SHA256SUMS` matches
  the payload hashes and the sidecar equals the zip hash.

Derived-from-binary data is permitted: the shipped `ck2al-3-3-3-0.bin` and the
generated tables compiled into shipped DLLs. Generator inputs and views
(`ck2al/gen/`, census CSVs, ledger, index files) are not in the layout and are
rejected. The staged and archived CK2AL binary must match the tracked
`ck2al/dist/ck2al-3-3-3-0.bin` SHA-256. `tools/publication-gate --artifact
<dir|zip>` can be run directly on any candidate tree or archive; it also applies
the `decompiled-marker` pattern (`FUN_`, `sub_`, `DAT_`, `LAB_`, `PTR_` names and
`0x14` image addresses), which tracked files may cite as evidence.
