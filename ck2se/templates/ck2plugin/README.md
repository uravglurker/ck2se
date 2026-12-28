# ModName

A CK2SE native plugin: a Windows x64 C++ DLL loaded from a CK2 mod's
`ck2se\plugins\` folder. It exports `Ck2sePlugin_Version` (data) and
`Ck2sePlugin_Load`; `Foo.cpp` is the minimal skeleton (it logs one line in
`Load` and returns true).

- plugin: `Foo.dll`
- mod id: `modid`

This folder holds source and the `plugin.cmd` tool only: no machine paths are
recorded here. The per-machine build settings live in
`%LOCALAPPDATA%\CK2SE\modid.build.json`, written by `ck2se new-plugin` and
rewritten by `plugin.cmd configure` on another machine (override the file with
`CK2SE_BUILD_CONFIG` or `--config <path>`). `build\` holds compiler output.

## Build and deploy

```
plugin.cmd build      compile build\Foo.dll against the configured plugin headers
plugin.cmd deploy     build and replace the plugin in the configured CK2 mod folder
plugin.cmd configure  discover or prompt for the header folder, VS toolchain and mod folder
plugin.cmd show       print the config file path and its values
plugin.cmd help       print every verb and option
```

Requires Visual Studio 2022 with the MSVC v143 x64 C++ toolset. The plugin
headers are `ck2se_plugin_api.h` and `ck2se_hook.h`: a CK2SE checkout keeps them
under `ck2se\include`, a release install under `include`.

A fresh clone or another machine has no config file: run `plugin.cmd configure`
once, then build or deploy. It prompts with discovered paths, or takes flags:

```
plugin.cmd configure
plugin.cmd configure --yes --ck2se "<CK2SE checkout or install folder>" --mods-root "<CK2 mod folder>"
plugin.cmd configure --include-dir "<folder holding ck2se_plugin_api.h>" --mods-root "<CK2 mod folder>"
plugin.cmd configure --vs-root "<Visual Studio 2022 install folder>"
plugin.cmd configure --config "<another config file path>"
```

`plugin.cmd configure` writes `%LOCALAPPDATA%\CK2SE\modid.build.json`:

| Key | Meaning |
| --- | --- |
| `pluginId` | the mod id the plugin ships under |
| `ck2seDir` | the CK2SE checkout or install folder |
| `includeDir` | the folder holding `ck2se_plugin_api.h` and `ck2se_hook.h` |
| `modsRoot` | the CK2 mod folder (`<Documents>\Paradox Interactive\Crusader Kings II\mod`) |
| `vsRoot` | the Visual Studio 2022 install folder |

`deploy` replaces the deployed `<ModsRoot>\modid` folder first (so stale files
from an earlier deploy do not linger) and writes the CK2 mod layout:

```
<ModsRoot>\modid.mod                     name = "ModName"
                                         path = "mod/modid"
<ModsRoot>\modid\descriptor.mod          name = "ModName"
                                         supported_version = "3.3.*"
<ModsRoot>\modid\ck2se\plugins\Foo.dll
<ModsRoot>\modid\ck2se\plugins\Foo.json  optional plugin config, copied when Foo.json exists here
```

Tick `modid` in the CK2 launcher's Mods tab, then start the game through
`CK2SE.exe -mod modid` (the bare mod name, last on the command line). The dated
log under `<CK2 user dir>\ck2se\logs` shows `plugin 'ModName' (mod 'modid'): load: ModName ready`
when it loaded, or why it was refused.

A plugin must not let exceptions cross the DLL boundary, and every hook detour
calls its trampoline, never the hooked target directly. The tutorial and the
full plugin API are in `docs/plugins/wasd-pan.md` and `docs/ck2se.md` in the
CK2SE repository.
