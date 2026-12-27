# Contributing

## Rules

- By contributing, you agree that your contributions are licensed under the
  project licence, MITNC-1.0 (see `LICENSE`).
- Keep changes focused and match the surrounding style.
- Run `ck2se build` and `ck2se test` before opening a pull request.
- Do not commit build outputs (`build/`, `dist/`, `bin/`, `obj/`) or logs.
  `ck2al/dist/` is the tracked exception: it holds the shipped
  `ck2al-3-3-3-0.bin`.
- Never commit game files, saves, credentials, machine paths or local
  configuration (`%LOCALAPPDATA%\CK2SE\`).
- Never modify game files. CK2SE writes only its own files.
- No STL across the DLL boundary. Public headers use C-compatible structs;
  interface structs are append-only, standard-layout and trivially copyable
  (the headers assert it).
- A hook calls the trampoline, never the hooked target. When the trampoline or
  the expected class is missing, log once and refuse.
- Never hand-edit generated files; change the tracked CSV and regenerate
  ([Generated tables](#generated-tables)).
- Comments explain why, not what. Documentation records facts, not changelogs.
- Keep tracked text files (sources, scripts, documentation) ASCII-only.

## Prerequisites and build

Windows x64, Visual Studio 2022 with the MSVC v143 x64 C++ toolset (C++20), the
CMake tools component and the Windows SDK with C++/WinRT headers, the .NET 10 SDK
pinned by `global.json`, and `git` on `PATH`. The first configure also needs
nuget.org access for the pinned WebView2 SDK (cached under
`build\third_party\webview2\` afterwards). Requirements, toolchain discovery and
every option are in [docs/build.md](docs/build.md).

Build and test through the root `ck2se` entrypoint (`ck2se.cmd`; from PowerShell
`.\ck2se`, from Git Bash `./ck2se.cmd`). `ck2se build` runs the generator gates,
builds the native and managed targets, runs the C# mod and native plugin
template checks and stages `dist/`. `ck2se test` adds every Tier A game-free
suite, including the tool tests and the publication gate; it is the CI gate.
`ck2se release` is the one-command releasable build
([docs/releasing.md](docs/releasing.md)). `ck2se --help` lists every verb,
including the scaffolds `new-mod` and `new-plugin` and the Tier C live
diagnostics; verbs are in [docs/build.md](docs/build.md) and test tiers in
[docs/testing.md](docs/testing.md).

`ck2se.sln` at the repository root is a Visual Studio convenience for the
managed projects; it does not replace `ck2se` and is not a gate. Details are in
[docs/build.md](docs/build.md) (Solution file).

## Generated tables

Change the tracked CSV under `ck2net/gen/` (or `ck2al/gen/`, `ck2keybind/gen/`), run the owning
generator, and commit the input with its regenerated outputs. The commands,
inputs, outputs and regeneration order are in [docs/generators.md](docs/generators.md);
every generator accepts `--check` and `ck2se build` runs the game-free gates
before compiling. Tool tests: `dotnet run --project tools/Ck2se/ToolsTests -c Release`
(also run by `ck2se test`).

To change the native/managed host ABI, append one row to `ck2net/gen/abi.csv`
(never insert or reorder), wire the entry, and run `gen-abi`. Regenerating the
CK2AL address library needs a read-only CK2 3.3.3 `CK2game.exe`; see
[docs/ck2al.md](docs/ck2al.md).

## Publication gate

`ck2se test` runs the publication gate as a required step. Run it directly with:

    dotnet run --project tools/publication-gate -c Release -- --root .

It scans every tracked file for banned content and exits non-zero on a hit. Fix
the content; a genuine third-party, generated or fixture match needs one
justified line in `tools/publication-gate/allowlist.txt`
(`pattern-id | path-glob | reason`). Patterns, guards, output and options are in
[docs/publication-gate.md](docs/publication-gate.md).
