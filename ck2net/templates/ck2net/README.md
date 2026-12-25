# ModName

A Crusader Kings II mod whose script triggers, effects, decisions and events are
C# compiled against `Ck2Net.Api` and loaded by the `CK2NET` plugin. `CK2NET` is a
core plugin beside `CK2SE.dll`; there is no separate `ck2net` mod to enable.

- id: `modid` - the mod folder under the CK2 mod directory and the `[Ck2NetMod]` id
- assembly: `Foo.dll`

This folder holds source and the `mod.cmd` tool only: no machine paths. The
per-machine build settings live in `%LOCALAPPDATA%\CK2SE\modid.build.json`,
written by `ck2se new-mod` and rewritten by `mod.cmd configure` on another
machine. The `.gitignore` keeps `bin\` and `obj\` out of the repository.

## Build and deploy

```
mod.cmd build      build Release against the configured Ck2Net.Api (compiles only)
mod.cmd deploy     build and replace the mod in the configured CK2 mod folder
mod.cmd configure  discover or prompt for the machine paths and rewrite the config
mod.cmd show       print the config file path and its values
mod.cmd help       print every verb and option
```

A fresh clone or pull on another machine needs no config file. Run `mod.cmd
configure` once; it prompts with discovered paths (or takes flags), then build or
deploy:

```
mod.cmd configure
mod.cmd configure --yes --ck2se "<CK2SE checkout or install folder>" --mods-root "<CK2 mod folder>"
mod.cmd configure --api-dir "<folder holding Ck2Net.Api.dll>" --mods-root "<CK2 mod folder>"
mod.cmd configure --config "<another config file path>"
mod.cmd build
mod.cmd deploy
```

`mod.cmd configure` writes `%LOCALAPPDATA%\CK2SE\modid.build.json` (plain JSON,
`version` 1, `modId` plus the keys below). Discovery order per key:
`flag > environment > saved config > discovery`.

| Key | Meaning | Sources in order |
| --- | --- | --- |
| `ck2seDir` | CK2SE checkout or install folder | `--ck2se`, `CK2SE_INSTALL_DIR`, saved, a CK2SE checkout above this folder, the CK2SE user config `installDir`, then `<Documents>\...\Crusader Kings II\ck2se` |
| `apiDir` | folder holding `Ck2Net.Api.dll` | `--api-dir`, a valid `CK2SE_DIR`, saved when valid, then the CK2SE folder itself when it holds `Ck2Net.Api.dll`, `plugins\managed`, `build\bin\Release\ck2net\managed`, `build\bin\Debug\ck2net\managed` |
| `modsRoot` | the CK2 mod folder | `--mods-root`, `CK2SE_MODS_ROOT`, saved, the CK2SE user config `modsRoot`, then `<Documents>\...\Crusader Kings II\mod` |
| `dotnet` | the .NET 10 SDK executable | `--dotnet`, `CK2SE_DOTNET`, saved, the CK2SE user config, `PATH`, `%DOTNET_ROOT%`, then `%ProgramFiles%\dotnet` |

`mod.cmd build` and `mod.cmd deploy` resolve the same precedence as the project
file and pass `Ck2NetApiDir` and `ModsRoot` to MSBuild; `deploy` prints the folder
it actually copied into.

## Plain dotnet build

`dotnet build` reads the same config file, so it needs no path flags on the
machine that scaffolded the project:

```
dotnet build
dotnet build -p:DeployMod=true
```

`dotnet build` defaults to Debug; `mod.cmd build`/`deploy` pass `-c Release`.
Deploying is always opt-in (`DeployMod` is off by default), and a plain build
writes nothing outside this folder (only `bin\` and `obj\`). Deploying replaces
the deployed `<ModsRoot>\modid` folder first (so stale files from an earlier
deploy do not linger) and copies:

```
<ModsRoot>\modid.mod                  the launcher descriptor
<ModsRoot>\modid\descriptor.mod
<ModsRoot>\modid\localisation\Foo.csv
<ModsRoot>\modid\ck2se\net\Foo.dll
<ModsRoot>\modid\ck2se\net\Foo.deps.json
<ModsRoot>\modid\ck2se\net\mod.json
<ModsRoot>\modid\ui\...               only when this project has a ui\ folder
```

Web-UI mods put their static app under this project's `ui\` folder (entry page at
`ui\index.html`, or a subfolder such as `ui\hud\topbar.html`); deploy copies it to
`<ModsRoot>\modid\ui\` preserving subdirectories. A project with no `ui\` files
deploys no `ui` folder. The web UI contract is in the CK2SE repository's
`docs/ck2net-webui.md`.

Tick `modid` in the CK2 launcher's mod list so the game mounts its localisation,
and start the game through `CK2SE.exe` with `-mod modid` (the bare mod name, last
on the command line) so CK2NET loads its assembly. Nothing else needs enabling:
`CK2NET` is a core plugin.

Precedence, highest first:

- `Ck2NetApiDir`: `-p:Ck2NetApiDir=<folder>`, a `CK2SE_DIR` folder that holds
  `Ck2Net.Api.dll`, the build config `apiDir`, then the host build of a CK2SE
  checkout above this folder (`build\bin\Release\ck2net\managed`, then `Debug`).
  A checkout with no host build yet needs `ck2se build` (or `ck2se host`) once.
  `CheckApi` stops the build with that instruction when no candidate resolves.
- `ModsRoot`: `-p:ModsRoot=<folder>`, `CK2SE_MODS_ROOT`, the build config
  `modsRoot`, then `%USERPROFILE%\Documents\Paradox Interactive\Crusader Kings
  II\mod`. Where Documents is redirected, set `modsRoot` with `mod.cmd configure`
  or pass `-p:ModsRoot`.
- Build config file: `-p:Ck2NetBuildConfig=<file>`, `CK2SE_BUILD_CONFIG`, then
  `%LOCALAPPDATA%\CK2SE\modid.build.json`.

The project compiles against the host's exact `Ck2Net.Api.dll` by HintPath. In an
installed CK2SE release the host copy is `<InstallDir>\plugins\managed\`; point
`mod.cmd configure --ck2se` or `--api-dir` at it. Without a config file:

```
dotnet build -p:Ck2NetApiDir="<folder holding Ck2Net.Api.dll>"
dotnet build -p:DeployMod=true -p:ModsRoot="<your CK2 mod folder>"
```

## What it registers

`CodeNameMod.Configure` registers the trigger `ready` (script key `modid_ready`, true
for a live character with a valid liege) and the event `modid.1`, whose trigger
is the same body and whose option sets the flag `modid_hello_seen`. An event id
is a namespace and an ordinal, so it takes namespace `modid` at ordinal 1.
Localisation keys are in `localisation/Foo.csv`.

The CK2SE repository has a larger worked sample (`samples/Hearthlight`) and the
API manual (`docs/ck2net.md`).

## Debugging

`Properties/launchSettings.json` has an attach profile for `CK2game`. Start the
game through `CK2SE.exe` with `modid` enabled, then attach the debugger.
