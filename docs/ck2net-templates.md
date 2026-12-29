# CK2NET mod template and scaffold

Two ways to start a standalone .NET mod. Both produce the same project from
`ck2net/templates/ck2net/` (`.template.config/template.json` names the short name
`ck2net`, source name `Foo` and the required parameters `id`, `displayName` and `codeName`).
The template folder's
`README.md` becomes the generated project's README. Native C++ plugin projects
use `ck2se new-plugin` and `ck2se/templates/ck2plugin`; see
[plugins/wasd-pan.md](plugins/wasd-pan.md).

The project lives in its own folder anywhere, outside the CK2SE repository, and
records no machine paths. Machine build settings live in
`%LOCALAPPDATA%\CK2SE\<modid>.build.json` (override `CK2SE_BUILD_CONFIG`), read
by `mod.cmd` and plain `dotnet build`; a `.gitignore` keeps `bin/` and `obj/` out.

## Quick start: one command from the repository root

```
ck2se new-mod D:\Mods\example
ck2se new-mod D:\Mods\example --name "Example Mod" --deploy
ck2se new-mod D:\Mods\my-long-folder-name --id example
```

The positional argument is the project folder (`--path` names it instead).
`ck2se new-mod` builds the CK2NET host when
`build\bin\<Config>\ck2net\managed\ck2net.api.dll` is missing, creates the
project in that folder from the local template, writes the build config (CK2SE
folder, resolved `Ck2NetApiDir`, `ModsRoot`, `dotnet.exe`) and compiles it; the
project folder holds source and `mod.cmd` only. With `--deploy` it adds
`-p:DeployMod=true` and copies the mod into the CK2 mod directory, under the
folder name the project path uses (the id).

Options:

- `--name <name>`: display name shown by the CK2 launcher (default: the project
  folder name); any text, spaces included. The C# namespace and mod class derive
  from it as an identifier (`My Test Mod` -> `MyTestMod`). Project files, the
  assembly, localisation csv and `mod.json` entry use the id (`<id>.csproj`,
  `<id>.dll`, `<id>.csv`), so they match the project folder and the deployed
  mod folder.
- `--id <id>`: mod id (default: the project folder name lowercased, other
  characters as underscores); names the `[Ck2NetMod]` id, the config file and
  the deployed mod folder. Pass `--id` when the folder name is long: the id
  prefixes every script key and, for web-UI mods, the `/ui/<id>/...` routes.
- `--path <dir>`: project folder, same as the positional argument; `--force`
  clears an existing output folder (keeping `.git`) and scaffolds fresh.
- `--mods-root <dir>`: deploy target (default `CK2SE_MODS_ROOT`, a saved
  `mods.root`, then `<Documents>\...\Crusader Kings II\mod`).
- `--api-dir <dir>`: another `ck2net.api.dll` folder (default: this checkout's
  host build; installed release: `<InstallDir>\plugins\managed`).
- `--dotnet <dotnet.exe>`: the .NET 10 SDK executable when not on `PATH`.
- `CK2SE_BUILD_CONFIG=<file>`: use another build config file.

Without `--deploy` the command scaffolds and compiles only; later run `mod.cmd
build` or `mod.cmd deploy`.

## The in-project tool: `mod.cmd`

Every generated project contains `mod.cmd` (a cmd wrapper for `mod.ps1`,
ASCII-only Windows PowerShell 5.1, no other dependencies):

| Command | What it does |
| --- | --- |
| `mod.cmd build` | builds Release against the configured `Ck2Net.Api` (`dotnet build -c Release`), copies nothing |
| `mod.cmd deploy` | builds Release, replaces the deployed mod folder and copies the mod into the configured CK2 mod folder (`-p:DeployMod=true`), including the project's `ui\` folder when present |
| `mod.cmd configure` | discovers or prompts for the machine paths and writes `%LOCALAPPDATA%\CK2SE\<modid>.build.json` (alias `reconfigure`) |
| `mod.cmd show` | prints the config file path and its values |
| `mod.cmd help` | prints every verb and option |

A fresh clone or another machine has no config file: run `mod.cmd configure`
once, then build or deploy. It prompts with discovered defaults or takes flags:

```
mod.cmd configure
mod.cmd configure --yes --ck2se "<CK2SE folder>" --mods-root "<CK2 mod folder>"
mod.cmd configure --api-dir "<folder holding ck2net.api.dll>" --config "<file>"
```

Discovery order per key (`flag > environment > saved config > discovery`):

- `ck2seDir`: `--ck2se`, `CK2SE_INSTALL_DIR`, saved value, a CK2SE checkout above
  the project, the user config `installDir`, then `<Documents>\...\ck2se`.
- `apiDir`: `--api-dir`, a valid `CK2SE_DIR`, saved value, then the CK2SE
  folder itself when it holds `ck2net.api.dll`, its `plugins\managed`, or
  `build\bin\<Release|Debug>\ck2net\managed`.
- `modsRoot`: `--mods-root`, `CK2SE_MODS_ROOT`, saved value, the user config,
  then `<Documents>\...\Crusader Kings II\mod`.
- `dotnet`: `--dotnet`, `CK2SE_DOTNET`, saved value, the user config, `PATH`,
  `%DOTNET_ROOT%`, then `%ProgramFiles%\dotnet`.

`--yes` accepts the defaults; `--config <file>` (or `CK2SE_BUILD_CONFIG`)
selects another config file for every verb; a malformed existing config is
tolerated and overwritten. The config is plain JSON: `version` (1), `modId`,
`ck2seDir`, `apiDir`, `modsRoot`, `dotnet`.

Tick `example` in the launcher's mod list so the game mounts its localisation,
and start through `CK2SE.exe -mod example` (bare mod name, last on the command
line) so CK2NET loads the assembly. `CK2NET` is a core plugin beside
`ck2se.dll`; there is no separate `ck2net` mod.

## Plain `dotnet build` and precedence

The generated `<Project>.csproj` reads the same `%LOCALAPPDATA%\CK2SE\<modid>.build.json` (MSBuild
property `Ck2NetBuildConfig`, defaulted from `CK2SE_BUILD_CONFIG` and
`%LOCALAPPDATA%`); there is no `local.props`. Plain `dotnet build` works on the
scaffolding machine with no flags. Precedence, highest first:

| Setting | Order |
| --- | --- |
| `Ck2NetApiDir` | `-p:Ck2NetApiDir=<dir>` > `CK2SE_DIR` (when it holds `ck2net.api.dll`) > build config `apiDir` > CK2SE checkout above the project (`build\bin\Release\ck2net\managed`, then `Debug`) |
| `ModsRoot` | `-p:ModsRoot=<dir>` > `CK2SE_MODS_ROOT` > build config `modsRoot` > `%USERPROFILE%\Documents\Paradox Interactive\Crusader Kings II\mod` |
| Build config | `-p:Ck2NetBuildConfig=<file>` > `CK2SE_BUILD_CONFIG` > `%LOCALAPPDATA%\CK2SE\<modid>.build.json` |

A web-UI mod keeps its static app under the project's `ui\` folder (for example
`ui\index.html`, `ui\hud\topbar.html`); deploy copies it to
`<ModsRoot>\<id>\ui\` preserving subdirectories, and creates no `ui` folder when
the project has none. See [ck2net-webui.md](ck2net-webui.md).

`dotnet build` compiles Debug by default and writes only `bin\` and `obj\`;
`mod.cmd build`/`deploy` pass `-c Release`. Deploying is always opt-in:

```
dotnet build
dotnet build -p:DeployMod=true -p:ModsRoot="<your CK2 mod folder>"
dotnet build -p:Ck2NetApiDir="<folder holding ck2net.api.dll>"
```

In an installed release or extracted `ck2se-<version>` folder the host Api is
`<InstallDir>\plugins\managed`; point `mod.cmd configure --ck2se` or
`--api-dir` at it. `CheckApi` stops the build with that instruction when no
candidate resolves.

## Or use `dotnet new` directly

From the repository root (run `ck2se build` or `ck2se host` once first):

```
dotnet new install ck2net/templates/ck2net
dotnet new ck2net -n Example --id example -o D:\Mods\Example
dotnet new uninstall ck2net/templates/ck2net
```

This route writes no build config: run `mod.cmd configure` in the project (or
pass `-p:Ck2NetApiDir` / `CK2SE_DIR`) before building. `-n` names the project,
assembly, namespace and descriptor (a C# identifier); `--id` is the mod id, also
the folder under `ModsRoot` and the `[Ck2NetMod]` id (lowercase letters, digits,
underscores; it prefixes every script key). The generated `README.md` repeats
the build, deploy and config steps. Worked samples:
[samples/hearthlight.md](samples/hearthlight.md) and
[samples/ck2net_verify.md](samples/ck2net_verify.md); API manual:
[ck2net.md](ck2net.md).
