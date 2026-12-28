# wasd_pan - the example CK2SE plugin

`examples/wasd_pan/` is a working CK2SE plugin; this document is the
plugin-author tutorial. It compiles only against `ck2se/include/ck2se_plugin_api.h`;
read it next to `wasd_pan.cpp` and `arrow_events.h`. It is repository material,
not part of the release archive.

The plugin does two jobs:

1. **Camera pan.** It hooks `SDL_GetKeyboardState` to present W/A/S/D as held
   arrow keys and calls `SDL_PushEvent` to emit arrow-key events, so one
   physical press is one arrow press.
2. **Unbind the borrowed keys.** At GUI definition-parse time it clears any
   single-letter `a`/`d`/`w`/`s` shortcut through the GUI property applier
   (CK2AL id 24217).

## What a plugin is

A native DLL the CK2SE core loads after it has verified the game executable and
the address library. It exports two symbols:

```cpp
CK2SE_PLUGIN_EXPORT Ck2sePluginVersionData Ck2sePlugin_Version = /* ... */;
CK2SE_PLUGIN_EXPORT bool Ck2sePlugin_Load(const Ck2seInterface* ck2se);
```

The rules that matter:

- Compile only against `ck2se/include/ck2se_plugin_api.h` (it includes
  `ck2se_hook.h`) with MSVC x64, C++20 and the static CRT (`/MT`).
- **No STL across the DLL boundary.** Every ABI struct is standard-layout and
  trivially copyable (the header asserts it). Keep your state in your DLL and
  pass only PODs and C strings through the interface.
- `Ck2sePlugin_Version` is **data**, read before `Load`. Do not export it as a
  function: the loader reads the first 4 bytes as `dataVersion` and accepts only
  `1` through `kCk2sePluginVersionDataVersion`.
- Return `false` from `Load` to decline. A refused plugin is logged and skipped;
  its neighbours still load. Do not touch the game before `Load` returns `true`.
- Never throw from `Load`, a detour or a message callback; a thrown exception or
  access violation in `Load` is caught and rejects that plugin.
- Call the trampoline to run the original function (and any later listeners),
  never the hooked target directly.

## Minimal plugin skeleton

The shortest plugin that loads: it exports the version data and `Load`, logs one
line and returns `true`. `ck2se new-plugin` generates this file as
`MyPlugin.cpp`; the worked example with hooks is `wasd_pan.cpp`.

```cpp
#include "ck2se_plugin_api.h"

#include <cstdio>

namespace {

constexpr const char* kPluginName = "MyPlugin";
constexpr const char* kPluginAuthor = "Your Name";

}  // namespace

CK2SE_PLUGIN_EXPORT Ck2sePluginVersionData Ck2sePlugin_Version = [] {
    Ck2sePluginVersionData data{};
    data.dataVersion = kCk2sePluginVersionDataVersion;
    data.pluginVersion = MakeVersion(1, 0, 0, 0);
    data.minimumCk2seVersion = kCk2seVersion;
    data.compatibleBuilds[0] = kCk2RuntimeVersion;
    std::snprintf(data.name, sizeof(data.name), "%s", kPluginName);
    std::snprintf(data.author, sizeof(data.author), "%s", kPluginAuthor);
    return data;
}();

CK2SE_PLUGIN_EXPORT bool Ck2sePlugin_Load(const Ck2seInterface* ck2se) {
    if (ck2se == nullptr) return false;
    const PluginHandle handle = ck2se->GetPluginHandle();

    const auto* logging =
        static_cast<const Ck2seLoggingInterface*>(ck2se->QueryInterface(kInterface_Logging));
    if (logging == nullptr || logging->interfaceVersion < 1) return false;

    logging->Log(handle, kLogLevel_Info, "load: MyPlugin ready");
    return true;
}
```

`BuildVersionData()` in `wasd_pan.cpp` fills the same struct:
`dataVersion` must be `kCk2sePluginVersionDataVersion`; `pluginVersion` is your
own `MakeVersion(major, minor, patch, build)`; `minimumCk2seVersion` is the
oldest core allowed; `compatibleBuilds` is a zero-terminated list of up to
`kCompatibleBuildsMax` packed CK2 versions (the core refuses a plugin that does
not list the running build, before `Load`); `name` labels every log line;
`CopyText` bounds the fixed-size char buffers.

## Interface table

`Ck2sePlugin_Load(const Ck2seInterface* ck2se)` runs on the core's loading thread
before the game resumes. Check `ck2se != nullptr`; cache `GetPluginHandle()` (valid
in `Load` and messaging callbacks); query each interface with `QueryInterface(id)`
and check its `interfaceVersion` before calling through it. If a required
interface is missing or an install fails, log why and return `false`.

| Interface | Id | What it gives you |
| --- | --- | --- |
| Logging | `kInterface_Logging` | `Log(plugin, level, format, ...)` into the dated core log |
| Messaging | `kInterface_Messaging` | listen for and send messages between plugins |
| Trampoline | `kInterface_Trampoline` | install/uninstall hooks by CK2AL id or raw address |
| Script | `kInterface_Script` | reserved: answers `nullptr` until the script surface ships |
| AddressLibrary | `kInterface_AddressLibrary` | `LookupByID(id)` for game code and data |
| UserDirectory | `kInterface_UserDirectory` | the game's resolved CK2 user and mod directories |
| Config | `kInterface_Config` | the plugin's own `<dll base name>.json` |
| SaveEvents | `kInterface_SaveEvents` | observe the game's save and load calls |

Unknown or reserved interfaces answer `nullptr`, never a guessed struct.

## Logging

Ask for Logging first and keep it in a static (the skeleton above does). The
core prefixes each line with your plugin name and writes it to the run's dated log
under `<CK2 user dir>\ck2se\logs` ([user-data.md](../user-data.md)). Levels are
`kLogLevel_Info`, `kLogLevel_Warn`, `kLogLevel_Error`; a line is capped at 2047
bytes. Log what you installed and what you refused (`load:`, `hooked:`,
`armed:`), so a run is diagnosable from the core log alone.

## Hooks by CK2AL id

CK2AL maps a stable numeric **id** to an address in this CK2 build; your plugin
refers to the id and the core resolves it. `wasd_pan.cpp` uses:

```cpp
constexpr std::uint64_t kIdEventPump = 24172ull;      // per-frame event pump
constexpr std::uint64_t kIdPropertyApply = 24217ull;  // GUI property applier
```

`Ck2sePlugin_Load` installs the hooks through the Trampoline interface:

```cpp
using PumpFn = unsigned long long (*)(void*, void*, void*);
static ck2se::HookHandle pumpHook{};
if (!trampoline->InstallByID(g_handle, kIdEventPump,
                             reinterpret_cast<void*>(&PumpDetour), &pumpHook)) {
    Log(kLogLevel_Error, "load: could not hook the event pump (id %llu)", kIdEventPump);
    return false;
}
g_pumpOriginal = ck2se::hook_original<PumpFn>(pumpHook);
```

- `InstallByID` returns `false` when the id is unknown or the target cannot be
  patched, and the core logs the reason; refuse the load if the hook is required.
- `HookHandle` holds `target`, `detour`, `trampoline`, `id` and `token`; keep it
  alive for the hook's lifetime (`static` storage is simplest).
- `ck2se::hook_original<Fn>(handle)` returns the **trampoline** typed as your
  function pointer. Calling it runs the rest of the chain and the original;
  calling the hooked target directly re-enters the patch.
- `InstallByAddress` hooks a target outside the address library, as `wasd_pan`
  does for `SDL_GetKeyboardState`; the core does not verify that address.
- A target is patched once; more installs add listeners in registration order.
  Each calls the trampoline so the others and the original still run.

In `wasd_pan`: `PropertyApplyDetour` calls its original, validates the `shortcut`
string fields and clears only single-letter `a`/`d`/`w`/`s` values;
`PumpDetour` runs `Tick()` (pure key-to-event logic in `arrow_events.h`) and
returns its original; `KeyboardStateDetour` returns a remapped key-state view.
`arrow_events.h` has no Windows dependency, so `ck2se/test/wasd_pan_test.cpp`
tests it offline.

## Messaging, config and user paths

`wasd_pan` uses none. **Messaging** delivers `kMessage_PostLoad` and
`kMessage_PostPostLoad` (sender `kSender_Ck2se`) and plugin messages
(`kMessage_UserFirst` and up): `RegisterListener(handle, sender, callback)` in
`Load`; synchronous `Dispatch(handle, id, payload, bytes, target)` from `Load` or a
callback only. A callback's `Ck2seMessage` is valid only during the call
(`ck2se/test/plugins/abi_fixture.cpp` exercises it). **Config**
(`kInterface_Config`) reads JSON named after your DLL: `<user CK2
dir>\ck2se\config\plugins\<name>.json` first, else `<name>.json` beside the DLL; dotted
keys (`my_plugin.model`) via `GetString`, `GetInt`, `GetBool`, `GetSourcePath`;
a missing file is one log line and lookups miss. **UserDirectory** gives the CK2
user or mod directory.

## Build and load

### Build in a checkout

The example is source-only: `ck2se build` does not compile `wasd_pan.cpp`, and
no build output or `dist\` stage ships it. Compile it like any plugin (see
[Manual build](#manual-build)) and copy `wasd_pan.dll` into `<InstallDir>\plugins\`.
`wasd_pan_test` still runs offline under `ck2se test` (or alone:
`ctest --preset release -R wasd_pan_test`) to cover `arrow_events.h`.

### Build your own plugin

#### Quick path: `ck2se new-plugin`

From a CK2SE checkout, scaffold, build and deploy a standalone plugin project in
any folder:

```
ck2se new-plugin "D:\Mods\MyPlugin" --mods-root "<CK2 mod folder>" --deploy
```

The positional argument is the project folder; `--name "My Plugin"` sets the
display name (default: the folder name; any text, spaces allowed) used as the
declared plugin name, and the mod id defaults to the folder name lowercased
with underscores (`myplugin`; the deployed mod folder, source file and DLL
artifacts use it). The generated folder holds `myplugin.cpp` (the
skeleton above), `plugin.cmd` (`plugin.ps1`),
`descriptor.mod`, `launcher.mod`, `README.md` and a `.gitignore`; it records no
machine paths. Machine settings live in
`%LOCALAPPDATA%\CK2SE\<id>.build.json` (override with `CK2SE_BUILD_CONFIG`):
`pluginId`, `ck2seDir`, `includeDir`, `modsRoot`, `vsRoot`. `new-plugin` writes
that file, compiles `build\MyPlugin.dll` and with `--deploy` copies the mod
layout below.

From the project folder:

```
plugin.cmd build      compile build\MyPlugin.dll
plugin.cmd deploy     build and replace the mod layout in the configured CK2 mod folder
plugin.cmd configure  discover or prompt for the CK2SE folder, VS toolset and mod folder
plugin.cmd show       print the config file path and its values
plugin.cmd help       print every verb and option
```

On another machine, `plugin.cmd configure` runs `vswhere` for Visual Studio,
finds the headers from `--ck2se <checkout or install>` or `--include-dir
<folder>`, prompts for the CK2 mod folder and saves the JSON. It accepts
`--yes`, `--vs-root <folder>`, `--config <file>` and `CK2SE_BUILD_CONFIG`. The
tool needs only the Visual Studio 2022 C++ toolset (`cl.exe` from
`vcvars64.bat`), not CMake or the .NET SDK.

#### Manual build

The public headers are `ck2se\include\` in a checkout and `include\` in a release
install; compile an ordinary x64 DLL with MSVC x64, C++20, `/MT`:

```
cl /nologo /LD /std:c++20 /MT /EHsc /W4 /I ck2se\include MyPlugin.cpp /Fe:MyPlugin.dll
```

In CMake use C++20, `/MT`, `/W4 /EHsc` and that include folder;
`CK2SE_PLUGIN_EXPORT` is `extern "C" __declspec(dllexport)`. To test inside a
checkout, add a CMake target in `ck2se/CMakeLists.txt`
(`ck2se_add_plugin(MyPlugin "${CK2SE_PLUGIN_OUT_DIR}" path/to/MyPlugin.cpp)`) and
put its pure logic test under `ck2se/test/`.

### Load and verify

Put the DLL in `<InstallDir>\plugins\` beside `ck2se.dll` (no descriptor needed;
a sibling `<name>.json` config is optional). The core reads
`Ck2sePlugin_Version`, resolves the exports and checks the version fields; no
signature or archive stamp is checked at load. Start the game through
`build\bin\Release\CK2SE.exe`. A successful `wasd_pan` load logs (prefixed with
the plugin name):

```
plugin 'WasdPan': load: WASD map panning v3.0 (pan by events, unbind by property)
plugin 'WasdPan': hooked: event pump at ..., trampoline ...
plugin 'WasdPan': armed: the a/d/s/w GUI shortcuts are removed as they are parsed; W/A/S/D are presented to the game as held arrow keys ...
```

It logs `unbound a GUI shortcut: ...` once per cleared declaration and an
`alive: frame ...` line every 900 frames. `ck2se wasd-read-table` reads the
input scancode table from a running game (read-only); the vanilla arrow
scancodes are the expected result.

### Ship it in a CK2 mod

A plugin DLL ships inside a normal CK2 mod folder (`<ModsRoot>` is the CK2 mod
folder; `CK2SE_MOD_DIR` overrides it). `plugin.cmd deploy` writes the plugin
part of this layout, including `<Plugin>.json` when it sits in the project
folder:

```
<ModsRoot>\
    MyMod.mod                          name = "My Mod"
                                       path = "mod/MyMod"
    MyMod\
        descriptor.mod                 name = "My Mod"
                                       supported_version = "3.3.*"
        ck2se\plugins\MyPlugin.dll
        ck2se\plugins\MyPlugin.json    optional config beside the DLL
        localisation\...               ordinary CK2 mod data
```

The descriptor format, matching rules and enabled-set precedence (`CK2SE_MODS`,
`-mod`, `settings.txt` `last_mods=`) are specified in
[ck2se.md, Plugin discovery](../ck2se.md#plugin-discovery). Tick the mod in the
CK2 launcher's Mods tab so the game mounts its localisation and script files,
and start through `CK2SE.exe -mod MyMod` (bare mod name, last on the command
line) so CK2SE treats the mod as enabled.

## Checklist for a new plugin

1. Start from `ck2se new-plugin` or the skeleton: version data as a global,
   interface checks in `Load`, `false` on a refused requirement, `true` only when
   armed; get Logging first and log what you install and every refusal.
2. Take hooks with `InstallByID`, keep the `HookHandle` alive, call the
   trampoline from the detour.
3. Test pure logic offline under `ck2se/test/`.
4. Load it from a plugin folder and confirm `Load returned true` in the dated core log under `<CK2 user dir>\ck2se\logs`.
