using System;
using System.Collections.Generic;
using System.Globalization;
using System.Text;

namespace Ck2se.Build;

public enum Verb
{
    Configure,
    CMakeConfigure,
    Build,
    Start,
    Test,
    All,
    Clean,
    Deploy,
    Package,
    Release,
    VerifyArtifacts,
    Legacy,
    NewMod,
    NewPlugin,
    Host,
    Smoke,
    TamperAl,
    CheckLoaded,
    WasdReadTable,
    PluginFixtures,
    LauncherProcessTest,
}

public sealed class BuildException : Exception
{
    public BuildException(string message) : base(message)
    {
    }
}

public sealed class UsageException : Exception
{
    public UsageException(string message, bool printUsage = false) : base(message)
    {
        PrintUsage = printUsage;
    }

    public bool PrintUsage { get; }
}

public sealed class CliOptions
{
    public Verb Verb { get; init; } = Verb.All;
    public string VerbText { get; init; } = "";
    public string? Preset { get; init; }
    public IReadOnlyList<string> Targets { get; init; } = Array.Empty<string>();
    public string CMake { get; init; } = "";
    public string VsRoot { get; init; } = "";
    public string Dotnet { get; init; } = "";
    public string Game { get; init; } = "";
    public bool GameSpecified { get; init; }
    public string InstallDir { get; init; } = "";
    public string ModsRoot { get; init; } = "";
    public string Version { get; init; } = "";
    public string Zip { get; init; } = "";
    public string ConfigPath { get; init; } = "";
    public IReadOnlyList<string> Set { get; init; } = Array.Empty<string>();
    public bool ShowConfig { get; init; }
    public bool Reset { get; init; }
    public bool Yes { get; init; }
    public bool Interactive { get; init; }
    public bool IncludeKnownFailures { get; init; }
    public bool All { get; init; }
    public bool DryRun { get; init; }
    public bool Timestamps { get; init; }
    public bool Test { get; init; }
    public bool Clean { get; init; }
    public bool Configure { get; init; }
    public string Name { get; init; } = "";
    public string Id { get; init; } = "";
    public string Path { get; init; } = "";
    public string ApiDir { get; init; } = "";
    public string Ck2seDir { get; init; } = "";
    public string IncludeDir { get; init; } = "";
    public bool Deploy { get; init; }
    public bool Force { get; init; }
    public bool Run { get; init; }
    public string Mode { get; init; } = "";
    public int MenuWaitSeconds { get; init; } = 45;
    public string Shot { get; init; } = "";
    public string ShotMode { get; init; } = "auto";
    public string LogTail { get; init; } = "";
    public bool NoClose { get; init; }
    public string Source { get; init; } = "";
    public string Dest { get; init; } = "";
    public string TestDir { get; init; } = "";
    public string Log { get; init; } = "";
    public string TableRva { get; init; } = "";
    public string FlagRva { get; init; } = "";
    public IReadOnlyList<string> Positionals { get; init; } = Array.Empty<string>();
    public IReadOnlyList<string> GameArguments { get; init; } = Array.Empty<string>();
}

public sealed class ParsedCommandLine
{
    public bool ShowHelp { get; set; }
    public bool ShowVersion { get; set; }
    public CliOptions Options { get; set; } = new CliOptions();
}

public static class CliParser
{
    public const string Usage =
        "usage: ck2se [verb] [options]\n" +
        "       ck2se.cmd [verb] [options]        (cmd)\n" +
        "       .\\ck2se [verb] [options]          (PowerShell)\n" +
        "       ./ck2se.cmd [verb] [options]      (Git Bash)\n" +
        "\n" +
        "Verbs:\n" +
        "  configure   set up this machine once: prompt for the CK2 game path, the CK2\n" +
        "              mod folder, the runtime install folder and optional toolchain\n" +
        "              overrides (dotnet, CMake, Visual Studio), validate them and save\n" +
        "              them to the user config file. Every command then uses the saved\n" +
        "              values as defaults. --show prints the config file path, the saved\n" +
        "              values and the default for every unset key; --set key=value\n" +
        "              (repeatable) validates and saves one value; --reset clears the\n" +
        "              file (--yes confirms); --yes accepts the discovered/kept defaults\n" +
        "              without prompting; --interactive forces the prompts even when\n" +
        "              standard input is redirected; --dry-run validates and prints\n" +
        "              the values it would save or clear without writing\n" +
        "  cmake-configure\n" +
        "              resolve the toolchain, verify prerequisites and configure CMake\n" +
        "              (cmake --preset default); build, test and all configure\n" +
        "              automatically when build\\CMakeCache.txt is missing or the\n" +
        "              version changed\n" +
        "  build       build the generator tools, run the generator --check gates, build\n" +
        "              the native CMake targets, the managed ck2net projects and the\n" +
        "              mod template build check, then stage the release layout under\n" +
        "              dist/ (CK2SE.exe, ck2se.dll, ck2al-3-3-3-0.bin, plugins/,\n" +
        "              include/, README.md, LICENSE, NOTICE)\n" +
        "  start       launch the launcher build\\bin\\<Config>\\CK2SE.exe (Release, or\n" +
        "              Debug with --preset debug) with the build tree's own ck2se.dll\n" +
        "              and plugins, not dist/ or an installed copy. Runs the build stage\n" +
        "              first when the build-tree runtime is incomplete. A resolved --game / CK2_GAME_EXE /\n" +
        "              saved game.exe is passed to the launcher as --game <path>;\n" +
        "              when empty the launcher finds the game itself. Arguments after\n" +
        "              -- go to the launcher and game (ck2se start -- -mod mymod). The\n" +
        "              launcher stays open, prints new dated log lines as they arrive\n" +
        "              and exits when the game exits; the command returns then with\n" +
        "              the game's exit code. --timestamps (alias -ts) shows the\n" +
        "              [timestamp] and level label on each followed line by\n" +
        "              forwarding --timestamps\n" +
        "              to the launcher. --dry-run prints the build steps and the\n" +
        "              exact launcher command and launches nothing\n" +
        "  test        build, then run every Tier A (game-free) test suite: ctest,\n" +
        "              tool tests, sample tests, Surface self-test and validate, the\n" +
        "              v1 compatibility harness, ck2net test-host fixtures and sample\n" +
        "              runs, the ck2net plugin harness and registry gate, and the\n" +
        "              publication gate; prints a per-suite count summary. --game adds\n" +
        "              the Tier B game-required suites (bare --game uses CK2_GAME_EXE or\n" +
        "              the saved game.exe); a bare 'ck2se test' stays game-free even when\n" +
        "              a game.exe is configured\n" +
        "  all         build then test\n" +
        "  clean       delete build/ and dist/ (--all also deletes .NET bin/ and obj/\n" +
        "              directories)\n" +
        "  deploy      explicit verb only: install the staged release layout into\n" +
        "              --install-dir (default: saved install.dir, else ck2se under the\n" +
        "              CK2 user directory in Documents). Never runs as part of build,\n" +
        "              test or all; refuses the game installation and settings.txt\n" +
        "  package     build, then write dist\\ck2se-<version>.zip and\n" +
        "              dist\\ck2se-<version>.zip.sha256 with the documented release\n" +
        "              layout (CK2SE.exe, ck2se.dll, ck2al-3-3-3-0.bin, plugins/,\n" +
        "              include/, README.md, LICENSE, NOTICE, plus SHA256SUMS inside the archive)\n" +
        "  release     the one-command releasable build from a clean checkout: runs\n" +
        "              build, then the full game-free test stage, then package (zip +\n" +
        "              checksums); any failing step stops the run\n" +
        "  verify-artifacts\n" +
        "              check the staged dist\\ tree and, when present, the release zip\n" +
        "              (default dist\\ck2se-<version>.zip or --zip): layout match,\n" +
        "              extension allowlist, prohibited names and game files, artifact\n" +
        "              version stamps, decompiled-content markers, archive entries,\n" +
        "              SHA256SUMS, sidecar and the publication gate\n" +
        "  new-mod <folder>\n" +
        "              scaffold and build a standalone CK2NET mod project from\n" +
        "              ck2net\\templates\\ck2net in <folder> (absolute or relative, any\n" +
        "              folder; --path names it instead): installs the template for the\n" +
        "              run, creates the project and removes the template again, writes the\n" +
        "              machine paths to %LOCALAPPDATA%\\CK2SE\\<id>.build.json (override with\n" +
        "              CK2SE_BUILD_CONFIG) and builds the mod. The project carries no machine\n" +
        "              paths and includes mod.cmd (build, deploy, configure); --deploy also\n" +
        "              copies it into the mod folder. The display name defaults to the folder\n" +
        "              name and may be any text (--name); the id defaults to the folder name\n" +
        "              lowercased with underscores, names the deployed mod folder and prefixes\n" +
        "              script keys; project, assembly and localisation files use the id, while\n" +
        "              the C# namespace and mod class derive from the display name.\n" +
        "              --mods-root, --api-dir, --dotnet and --force override\n" +
        "  new-plugin <folder>\n" +
        "              scaffold and build a standalone native C++ plugin project from\n" +
        "              ck2se\\templates\\ck2plugin in <folder> (absolute or relative, any\n" +
        "              folder; --path names it instead): creates the project, writes the\n" +
        "              machine paths to %LOCALAPPDATA%\\CK2SE\\<id>.build.json (override with\n" +
        "              CK2SE_BUILD_CONFIG) and compiles the DLL with the configured Visual\n" +
        "              Studio C++ toolset. The project carries no machine paths and includes\n" +
        "              plugin.cmd (build, deploy, configure); --deploy copies the DLL into a CK2\n" +
        "              mod folder layout. The display name defaults to the folder name and may\n" +
        "              be any text (--name); the id defaults to the folder name lowercased with\n" +
        "              underscores and names the deployed mod folder, source file and DLL; the\n" +
        "              declared plugin name is the display name. --ck2se <dir> names a CK2SE checkout\n" +
        "              or install folder holding the plugin headers (default: this checkout);\n" +
        "              --include-dir <dir> names the header folder directly; --mods-root,\n" +
        "              --vs-root, --force override\n" +
        "  host        build the ck2net managed host, native stand-in, test-host harness and\n" +
        "              fixture mods under build\\bin\\<Config>\\ck2net\\; --run also runs the\n" +
        "              test-host fixture runs and the Hearthlight sample witness; --clean\n" +
        "              cleans and rebuilds first\n" +
        "  smoke       Tier C live diagnostic: launch dist\\CK2SE.exe --wait, wait\n" +
        "              --menu-wait-seconds (default 45), capture the game window with\n" +
        "              PrintWindow and post WM_CLOSE\n" +
        "              (--game, --shot, --shot-mode, --log-tail, --no-close)\n" +
        "  tamper-al   Tier C live diagnostic: copy the address library into dist\\\n" +
        "              with one broken field (--mode badsha|badmagic|badsize|remove, --source,\n" +
        "              --dest)\n" +
        "  check-loaded\n" +
        "              Tier C live diagnostic: running CK2game.exe, loaded CK2SE modules and\n" +
        "              the newest dated log tail under <CK2 user dir>\\ck2se\\logs\n" +
        "              (--game, --log)\n" +
        "  wasd-read-table\n" +
        "              Tier C live diagnostic: read the WASD input table from a running game\n" +
        "              (--game, --table-rva, --flag-rva)\n" +
        "  plugin-fixtures\n" +
        "              internal CTest helper: recreate the fake mod tree under <test-dir>\\modtest\n" +
        "              (--test-dir <dir>)\n" +
        "  launcher-process-test\n" +
        "              internal CTest helper: launcher argument pass-through and live-game\n" +
        "              refusal checks (--test-dir <dir> --mode passthrough|refusal)\n" +
        "  help        print this text (a bare ck2se, --help and -h also print it)\n" +
        "\n" +
        "Options:\n" +
        "  --config <path>          user config file to use instead of the default\n" +
        "                           (%LOCALAPPDATA%\\CK2SE\\config.json) or CK2SE_CONFIG\n" +
        "  --show                   configure: print the config path, saved values and\n" +
        "                           defaults, and which keys are saved vs default\n" +
        "  --set <key>=<value>      configure: validate and save one value, repeatable;\n" +
        "                           keys: game.exe, mods.root, install.dir, dotnet,\n" +
        "                           cmake, vs.root (aliases: gameExe, modsRoot,\n" +
        "                           installDir, vsRoot); an empty value clears the key\n" +
        "  --reset                  configure: clear the saved config (with --yes, or\n" +
        "                           confirm at a prompt)\n" +
        "  --yes                    configure: accept the discovered/kept defaults\n" +
        "                           without prompting; confirms --reset\n" +
        "  --interactive            configure: force the interactive prompts even when\n" +
        "                           standard input is redirected\n" +
        "  --preset debug|release   configuration for the native build (default release)\n" +
        "  --target <name>          native target(s) to build, repeatable\n" +
        "  --cmake <cmake.exe>      explicit CMake executable\n" +
        "  --vs-root <dir>          explicit Visual Studio installation directory\n" +
        "  --dotnet <dotnet.exe>    explicit .NET SDK dotnet executable (all .NET stages\n" +
        "                           and the host-pack lookup beside it)\n" +
        "  --include-known-failures ctest: run every registered native test, including\n" +
        "                           any known-failing ones (none currently; alias:\n" +
        "                           --known-failures)\n" +
        "  --game [CK2game.exe]     test: also run the Tier B game-required suites (the\n" +
        "                           CK2AL resolver, ledger and generator checks, the\n" +
        "                           image-gated plugin harness mode and the Surface\n" +
        "                           localisation proof); without a value uses\n" +
        "                           CK2_GAME_EXE or the saved game.exe. deploy: the game\n" +
        "                           folder is refused as a target. smoke: the game\n" +
        "                           executable to launch. check-loaded/wasd-read-table:\n" +
        "                           the process to inspect (default CK2game). start:\n" +
        "                           game path passed to the launcher as --game; an\n" +
        "                           empty value uses CK2_GAME_EXE or the saved game.exe\n" +
        "  --id <id>                new-mod/new-plugin: mod or plugin id (default: the project\n" +
        "                           folder name lowercased, other characters as underscores);\n" +
        "                           lowercase letters, digits and underscore, starting with a\n" +
        "                           letter; the deployed mod folder uses this id\n" +
        "  --name <name>            new-mod/new-plugin: display name (default: the project\n" +
        "                           folder name); any text, spaces included; it names the mod\n" +
        "                           in descriptor.mod and (for a plugin) the declared plugin\n" +
        "                           name, and yields the C# namespace and mod class\n" +
        "  --path <dir>             new-mod/new-plugin: project folder, same as the positional\n" +
        "                           <folder> (absolute or relative; any folder, including\n" +
        "                           outside the repository)\n" +
        "  --api-dir <dir>          new-mod: folder holding ck2net.api.dll (alias\n" +
        "                           --ck2net-api-dir)\n" +
        "  --ck2se <dir>            new-plugin: CK2SE checkout or install folder holding the\n" +
        "                           plugin headers (ck2se\\include in a checkout, include in\n" +
        "                           an install; default: this checkout)\n" +
        "  --include-dir <dir>      new-plugin: folder holding ck2se_plugin_api.h and\n" +
        "                           ck2se_hook.h (default: from --ck2se)\n" +
        "  --deploy                 new-mod/new-plugin: also deploy the built project into\n" +
        "                           --mods-root\n" +
        "  --force                  new-mod/new-plugin: clear the existing output folder\n" +
        "                           (keeping .git) and scaffold fresh\n" +
        "  --run                    host: also run the test-host fixture runs and the\n" +
        "                           Hearthlight sample witness\n" +
        "  --menu-wait-seconds <n>  smoke: seconds to wait at the menu before the capture\n" +
        "                           (default 45)\n" +
        "  --shot <path>            smoke: capture path (default dist\\smoke.png)\n" +
        "  --shot-mode window|screen|auto\n" +
        "                           smoke: what --shot captures (default auto). window:\n" +
        "                           PrintWindow of the game's main window; screen: the\n" +
        "                           full desktop, plus <shot>-window.png for the game\n" +
        "                           window when it exists; auto: window, falling back to\n" +
        "                           screen when no window can be captured. In a\n" +
        "                           non-interactive session a screen capture only shows\n" +
        "                           the desktop\n" +
        "  --log-tail <path>        smoke: copy of the log tail (default\n" +
        "                           dist\\smoke.logtail.txt)\n" +
        "  --no-close               smoke: do not post WM_CLOSE to the game\n" +
        "  --mode <mode>            tamper-al: badsha|badmagic|badsize|remove (default\n" +
        "                           badsha); launcher-process-test: passthrough|refusal\n" +
        "  --source <path>          tamper-al: source address library (default\n" +
        "                           ck2al\\dist\\ck2al-3-3-3-0.bin)\n" +
        "  --dest <path>            tamper-al: staged copy to write (default\n" +
        "                           dist\\ck2al-3-3-3-0.bin)\n" +
        "  --log <path>             check-loaded: log file (default: newest\n" +
        "                           CK2SE-*.log under <CK2 user dir>\\ck2se\\logs)\n" +
        "  --table-rva <addr>       wasd-read-table: input table RVA (decimal or 0x hex;\n" +
        "                           default 0x1768810)\n" +
        "  --flag-rva <addr>        wasd-read-table: initialised flag RVA (decimal or 0x\n" +
        "                           hex; default 0x17676a9)\n" +
        "  --test-dir <dir>         plugin-fixtures/launcher-process-test: test output\n" +
        "                           directory\n" +
        "  --install-dir <dir>      deploy: install folder (default: saved install.dir,\n" +
        "                           else <Documents>\\Paradox Interactive\\Crusader Kings II\\ck2se)\n" +
        "  --mods-root <dir>        new-mod/new-plugin: CK2 mod folder (default: CK2SE_MODS_ROOT,\n" +
        "                           saved mods.root, else <Documents>\\Paradox Interactive\\\n" +
        "                           Crusader Kings II\\mod; flag > env > saved > discovery)\n" +
        "  --version <version>      release/package/verify-artifacts: override the\n" +
        "                           VERSION file version for the archive name and artifact\n" +
        "                           stamping (default: the repository VERSION file).\n" +
        "                           Without a value: print the ck2se tool version\n" +
        "  --zip <path>             verify-artifacts: archive to verify instead of the\n" +
        "                           staged dist\\ck2se-<version>.zip; keep the\n" +
        "                           ck2se-<version>.zip basename and the staged dist\\ tree\n" +
        "  --timestamps, -ts        start: show the [timestamp] and level label from\n" +
        "                           each followed dated log line in the launcher console\n" +
        "                           (default: hidden); forwarded to the launcher as\n" +
        "                           --timestamps\n" +
        "  --dry-run                print planned commands only: build/test print the\n" +
        "                           steps, configure validates and prints the values it\n" +
        "                           would save or clear, deploy lists every file it would\n" +
        "                           place, package/release list the archive entries,\n" +
        "                           new-mod/new-plugin/host, start and the Tier C diagnostics\n" +
        "                           print their plan; writes nothing\n" +
        "  --all                    clean: also remove .NET bin/ and obj/ directories\n" +
        "\n" +
        "User config and precedence:\n" +
        "  One plain JSON file per user, default %LOCALAPPDATA%\\CK2SE\\config.json;\n" +
        "  --config <path> or CK2SE_CONFIG selects another file. Keys: gameExe\n" +
        "  (game.exe), installDir (install.dir), modsRoot (mods.root), dotnet, cmake,\n" +
        "  vsRoot (vs.root). The launcher shares this file: it reads gameExe as its\n" +
        "  remembered game path and saves the path chosen in its file picker there.\n" +
        "  Values are absolute paths; unknown keys are ignored and a\n" +
        "  bad value fails with the key and file named. Every command resolves an\n" +
        "  option in the order: explicit CLI flag > environment > saved config >\n" +
        "  discovery/default. Environment: CK2SE_PRESET, CK2_GAME_EXE,\n" +
        "  CK2SE_INSTALL_DIR, CK2SE_MODS_ROOT, CK2SE_DOTNET, CK2SE_CMAKE,\n" +
        "  CK2SE_VS_ROOT. CK2SE_MODS (launcher enabled mod set) and CK2SE_DIR (managed\n" +
        "  API folder for mod projects) are not path defaults. A C# mod project has\n" +
        "  its own per-mod, per-machine build config,\n" +
        "  %LOCALAPPDATA%\\CK2SE\\<modid>.build.json (override with CK2SE_BUILD_CONFIG\n" +
        "  or -p:Ck2NetBuildConfig=<file>), written by new-mod and by the project's\n" +
        "  mod.cmd configure. Never put the config\n" +
        "  file in the repository.\n" +
        "\n" +
        "Bootstrap shim (ck2se.cmd at the repository root): finds dotnet on PATH,\n" +
        "%DOTNET_ROOT% or %ProgramFiles%\\dotnet, builds tools/Ck2se/Build once when\n" +
        "tools\\Ck2se\\Build\\bin\\Release\\net10.0\\ck2se.exe is missing or older than the\n" +
        "CLI sources, then runs it. Pass --rebuild-tool (or set CK2SE_REBUILD_TOOL=1) to\n" +
        "force the rebuild.\n" +
        "\n" +
        "Prerequisites:\n" +
        "  Windows x64, Visual Studio 2022 with the MSVC v143 x64 C++ toolset and the\n" +
        "  CMake component, and the .NET 10 SDK. The SDK is pinned by global.json at the\n" +
        "  repository root: 10.0.100 or newer in the 10.0 feature band (rollForward\n" +
        "  latestFeature). CMake and MSVC are discovered through PATH and vswhere; no\n" +
        "  Visual Studio path, user path, machine path or game path is assumed.\n" +
        "  'ck2se configure' can save these paths so they need not be passed on every\n" +
        "  command. The publication gate needs git on PATH (it reads tracked files).\n" +
        "  The game is optional: builds and Tier A tests need no game executable.\n" +
        "\n" +
        "Legacy flags: when no verb is given and any of --preset, --target, --test,\n" +
        "--clean, --configure, --cmake or --vs-root is passed, only the original native\n" +
        "CMake configure/build/test driver runs. The PowerShell\n" +
        "spellings (-Preset, -Target, -Test, -Clean, -Configure, -CMake, -VsRoot,\n" +
        "-DryRun, -Version, -GameExe, -InstallDir, -ModsRoot, -Zip, -Dotnet,\n" +
        "-IncludeKnownFailures, -All, -Config) are accepted as aliases.\n";

    public static ParsedCommandLine Parse(string[] args)
    {
        string? verbText = null;
        string? preset = null;
        bool presetSpecified = false;
        var targets = new List<string>();
        bool targetSpecified = false;
        string cmake = "";
        string vsRoot = "";
        string dotnet = "";
        string game = "";
        bool gameSpecified = false;
        string installDir = "";
        string modsRoot = "";
        string version = "";
        string zip = "";
        string configPath = "";
        var sets = new List<string>();
        bool showConfig = false;
        bool reset = false;
        bool yes = false;
        bool interactive = false;
        bool includeKnownFailures = false;
        bool all = false;
        bool dryRun = false;
        bool timestamps = false;
        bool testSwitch = false;
        bool cleanSwitch = false;
        bool configureSwitch = false;
        bool cmakeSpecified = false;
        bool vsRootSpecified = false;
        bool testSpecified = false;
        bool cleanSpecified = false;
        bool configureSpecified = false;
        bool showHelp = false;
        bool showVersion = false;
        bool anyOption = false;
        var positionals = new List<string>();
        string newModName = "";
        string id = "";
        string path = "";
        string apiDir = "";
        string ck2seDir = "";
        string includeDir = "";
        bool deploySwitch = false;
        bool force = false;
        bool runSwitch = false;
        string mode = "";
        int menuWaitSeconds = 45;
        string shot = "";
        string shotMode = "";
        string logTail = "";
        bool noClose = false;
        string source = "";
        string dest = "";
        string testDir = "";
        string logPath = "";
        string tableRva = "";
        string flagRva = "";
        var gameArguments = new List<string>();

        for (int i = 0; i < args.Length; i++)
        {
            string arg = args[i];
            if (arg == "--")
            {
                anyOption = true;
                for (int j = i + 1; j < args.Length; j++)
                {
                    gameArguments.Add(args[j]);
                }

                break;
            }

            if (arg.Length > 1 && arg[0] == '-')
            {
                anyOption = true;
                string token = arg;
                string? inlineValue = null;
                int equals = token.IndexOf('=');
                if (equals > 0)
                {
                    inlineValue = token.Substring(equals + 1);
                    token = token.Substring(0, equals);
                }

                string name = NormalizeOption(token);
                switch (name)
                {
                    case "help":
                    case "h":
                    case "?":
                        showHelp = true;
                        break;
                    case "dryrun":
                        dryRun = true;
                        break;
                    case "timestamps":
                    case "ts":
                        timestamps = true;
                        break;
                    case "all":
                        all = true;
                        break;
                    case "includeknownfailures":
                    case "knownfailures":
                        includeKnownFailures = true;
                        break;
                    case "test":
                        testSwitch = true;
                        testSpecified = true;
                        break;
                    case "clean":
                        cleanSwitch = true;
                        cleanSpecified = true;
                        break;
                    case "configure":
                        configureSwitch = true;
                        configureSpecified = true;
                        break;
                    case "preset":
                        preset = RequireValue(args, ref i, token, inlineValue);
                        if (preset.Length == 0)
                        {
                            throw new UsageException("--preset needs a value: debug or release.");
                        }

                        preset = preset.ToLowerInvariant();
                        if (preset != "debug" && preset != "release")
                        {
                            throw new UsageException($"invalid value '{preset}' for --preset; expected debug or release.");
                        }

                        presetSpecified = true;
                        break;
                    case "target":
                        targets.Add(RequireValue(args, ref i, token, inlineValue));
                        targetSpecified = true;
                        break;
                    case "cmake":
                        cmake = RequireValue(args, ref i, token, inlineValue);
                        cmakeSpecified = true;
                        break;
                    case "vsroot":
                        vsRoot = RequireValue(args, ref i, token, inlineValue);
                        vsRootSpecified = true;
                        break;
                    case "dotnet":
                        dotnet = RequireValue(args, ref i, token, inlineValue);
                        break;
                    case "game":
                    case "gameexe":
                        gameSpecified = true;
                        if (inlineValue is not null)
                        {
                            game = inlineValue;
                        }
                        else if (i + 1 < args.Length && !IsOptionToken(args[i + 1]))
                        {
                            game = args[++i];
                        }

                        break;
                    case "installdir":
                        installDir = RequireValue(args, ref i, token, inlineValue);
                        break;
                    case "modsroot":
                        modsRoot = RequireValue(args, ref i, token, inlineValue);
                        break;
                    case "config":
                        configPath = RequireValue(args, ref i, token, inlineValue);
                        break;
                    case "set":
                        sets.Add(RequireValue(args, ref i, token, inlineValue));
                        break;
                    case "show":
                        showConfig = true;
                        break;
                    case "reset":
                        reset = true;
                        break;
                    case "yes":
                    case "y":
                        yes = true;
                        break;
                    case "interactive":
                        interactive = true;
                        break;
                    case "zip":
                        zip = RequireValue(args, ref i, token, inlineValue);
                        break;
                    case "name":
                        newModName = RequireValue(args, ref i, token, inlineValue);
                        break;
                    case "id":
                        id = RequireValue(args, ref i, token, inlineValue);
                        break;
                    case "path":
                        path = RequireValue(args, ref i, token, inlineValue);
                        break;
                    case "apidir":
                    case "ck2netapidir":
                        apiDir = RequireValue(args, ref i, token, inlineValue);
                        break;
                    case "ck2se":
                    case "ck2sedir":
                        ck2seDir = RequireValue(args, ref i, token, inlineValue);
                        break;
                    case "includedir":
                        includeDir = RequireValue(args, ref i, token, inlineValue);
                        break;
                    case "deploy":
                        deploySwitch = true;
                        break;
                    case "force":
                        force = true;
                        break;
                    case "run":
                        runSwitch = true;
                        break;
                    case "mode":
                        mode = RequireValue(args, ref i, token, inlineValue).Trim().ToLowerInvariant();
                        break;
                    case "menuwaitseconds":
                        {
                            string rawWait = RequireValue(args, ref i, token, inlineValue);
                            if (!int.TryParse(rawWait, NumberStyles.Integer, CultureInfo.InvariantCulture, out menuWaitSeconds) ||
                                menuWaitSeconds < 0)
                            {
                                throw new UsageException($"--menu-wait-seconds needs a non-negative integer (seconds); got '{rawWait}'.");
                            }
                        }

                        break;
                    case "shot":
                        shot = RequireValue(args, ref i, token, inlineValue);
                        break;
                    case "shotmode":
                        shotMode = RequireValue(args, ref i, token, inlineValue).Trim().ToLowerInvariant();
                        break;
                    case "logtail":
                        logTail = RequireValue(args, ref i, token, inlineValue);
                        break;
                    case "noclose":
                        noClose = true;
                        break;
                    case "source":
                        source = RequireValue(args, ref i, token, inlineValue);
                        break;
                    case "dest":
                        dest = RequireValue(args, ref i, token, inlineValue);
                        break;
                    case "testdir":
                        testDir = RequireValue(args, ref i, token, inlineValue);
                        break;
                    case "log":
                        logPath = RequireValue(args, ref i, token, inlineValue);
                        break;
                    case "tablerva":
                        tableRva = RequireValue(args, ref i, token, inlineValue);
                        break;
                    case "flagrva":
                        flagRva = RequireValue(args, ref i, token, inlineValue);
                        break;
                    case "version":
                        if (inlineValue is not null)
                        {
                            version = inlineValue;
                        }
                        else if (i + 1 < args.Length && !IsOptionToken(args[i + 1]))
                        {
                            version = args[++i];
                        }
                        else if (verbText is null)
                        {
                            showVersion = true;
                        }
                        else
                        {
                            throw new UsageException("--version needs a value.");
                        }

                        break;
                    default:
                        throw new UsageException($"unknown option '{arg}'.");
                }

                continue;
            }

            if (verbText is null)
            {
                verbText = arg;
            }
            else
            {
                positionals.Add(arg);
            }
        }

        if (showHelp)
        {
            return new ParsedCommandLine { ShowHelp = true };
        }

        string trimmedVerb = (verbText ?? "").Trim().ToLowerInvariant();
        if (trimmedVerb == "help" || trimmedVerb == "--help" || trimmedVerb == "-h")
        {
            return new ParsedCommandLine { ShowHelp = true };
        }

        if (trimmedVerb.Length == 0 && !anyOption)
        {
            return new ParsedCommandLine { ShowHelp = true };
        }

        if (showVersion && trimmedVerb.Length == 0)
        {
            return new ParsedCommandLine { ShowVersion = true };
        }

        bool legacyRequested = presetSpecified || targetSpecified || testSpecified || cleanSpecified ||
                               configureSpecified || cmakeSpecified || vsRootSpecified;
        Verb verb;
        if (trimmedVerb.Length == 0)
        {
            verb = legacyRequested ? Verb.Legacy : Verb.All;
        }
        else
        {
            verb = trimmedVerb switch
            {
                "configure" => Verb.Configure,
                "cmake-configure" or "cmakeconfigure" => Verb.CMakeConfigure,
                "build" => Verb.Build,
                "start" => Verb.Start,
                "test" => Verb.Test,
                "all" => Verb.All,
                "clean" => Verb.Clean,
                "deploy" => Verb.Deploy,
                "package" => Verb.Package,
                "release" => Verb.Release,
                "verify-artifacts" => Verb.VerifyArtifacts,
                "legacy" => Verb.Legacy,
                "new-mod" or "newmod" => Verb.NewMod,
                "new-plugin" or "newplugin" => Verb.NewPlugin,
                "host" => Verb.Host,
                "smoke" => Verb.Smoke,
                "tamper-al" or "tamperal" => Verb.TamperAl,
                "check-loaded" or "checkloaded" => Verb.CheckLoaded,
                "wasd-read-table" or "wasdreadtable" => Verb.WasdReadTable,
                "plugin-fixtures" or "pluginfixtures" => Verb.PluginFixtures,
                "launcher-process-test" or "launcherprocesstest" => Verb.LauncherProcessTest,
                _ => (Verb)(-1),
            };
            if ((int)verb == -1)
            {
                throw new UsageException($"unknown verb '{verbText}'.", printUsage: true);
            }
        }

        if (verb == Verb.NewMod || verb == Verb.NewPlugin)
        {
            string projectPath = path;
            if (positionals.Count > 0)
            {
                if (projectPath.Length > 0)
                {
                    throw new UsageException(
                        $"unexpected argument '{positionals[0]}' (the project folder was already given with --path).");
                }

                projectPath = positionals[0];
                positionals.RemoveAt(0);
            }

            if (positionals.Count > 0)
            {
                throw new UsageException($"unexpected argument '{positionals[0]}'.");
            }

            if (projectPath.Length == 0)
            {
                throw new UsageException(
                    verb == Verb.NewPlugin
                        ? "new-plugin needs a project folder: ck2se new-plugin <folder> [--id <id>] [--name <name>] [--mods-root <dir>] [--deploy]."
                        : "new-mod needs a project folder: ck2se new-mod <folder> [--id <id>] [--name <name>] [--mods-root <dir>] [--deploy].");
            }

            path = projectPath;
        }
        else if (positionals.Count > 0)
        {
            throw new UsageException($"unexpected argument '{positionals[0]}'.");
        }

        if (gameArguments.Count > 0 && verb != Verb.Start)
        {
            throw new UsageException($"unexpected argument '{gameArguments[0]}' (arguments after -- are only accepted by start).");
        }

        if (verb == Verb.PluginFixtures && testDir.Length == 0)
        {
            throw new UsageException("plugin-fixtures needs --test-dir <dir>.");
        }

        if (verb == Verb.LauncherProcessTest)
        {
            if (testDir.Length == 0)
            {
                throw new UsageException("launcher-process-test needs --test-dir <dir>.");
            }

            if (mode != "passthrough" && mode != "refusal")
            {
                throw new UsageException(
                    mode.Length == 0
                        ? "launcher-process-test needs --mode passthrough or refusal."
                        : $"invalid value '{mode}' for --mode; expected passthrough or refusal.");
            }
        }

        if (verb == Verb.TamperAl)
        {
            if (mode.Length == 0)
            {
                mode = "badsha";
            }

            if (mode != "badsha" && mode != "badmagic" && mode != "badsize" && mode != "remove")
            {
                throw new UsageException($"invalid value '{mode}' for --mode; expected badsha, badmagic, badsize or remove.");
            }
        }

        if (shotMode.Length == 0)
        {
            shotMode = "auto";
        }

        if (shotMode != "window" && shotMode != "screen" && shotMode != "auto")
        {
            throw new UsageException($"invalid value '{shotMode}' for --shot-mode; expected window, screen or auto.");
        }

        var options = new CliOptions
        {
            Verb = verb,
            VerbText = trimmedVerb.Length == 0 ? "" : verbText!,
            Preset = preset,
            Targets = targets,
            CMake = cmake,
            VsRoot = vsRoot,
            Dotnet = dotnet,
            Game = game,
            GameSpecified = gameSpecified,
            InstallDir = installDir,
            ModsRoot = modsRoot,
            Version = version,
            Zip = zip,
            ConfigPath = configPath,
            Set = sets,
            ShowConfig = showConfig,
            Reset = reset,
            Yes = yes,
            Interactive = interactive,
            IncludeKnownFailures = includeKnownFailures,
            All = all,
            DryRun = dryRun,
            Timestamps = timestamps,
            Test = testSwitch,
            Clean = cleanSwitch,
            Configure = configureSwitch,
            Name = newModName,
            Id = id,
            Path = path,
            ApiDir = apiDir,
            Ck2seDir = ck2seDir,
            IncludeDir = includeDir,
            Deploy = deploySwitch,
            Force = force,
            Run = runSwitch,
            Mode = mode,
            MenuWaitSeconds = menuWaitSeconds,
            Shot = shot,
            ShotMode = shotMode,
            LogTail = logTail,
            NoClose = noClose,
            Source = source,
            Dest = dest,
            TestDir = testDir,
            Log = logPath,
            TableRva = tableRva,
            FlagRva = flagRva,
            Positionals = positionals,
            GameArguments = gameArguments,
        };
        return new ParsedCommandLine { Options = options };
    }

    private static bool IsOptionToken(string token)
    {
        return token.Length > 1 && token[0] == '-';
    }

    private static string NormalizeOption(string token)
    {
        var builder = new StringBuilder(token.Length);
        foreach (char ch in token)
        {
            if (ch == '-' || ch == '_')
            {
                continue;
            }

            builder.Append(char.ToLowerInvariant(ch));
        }

        return builder.ToString();
    }

    private static string RequireValue(string[] args, ref int index, string token, string? inlineValue)
    {
        if (inlineValue is not null)
        {
            return inlineValue;
        }

        if (index + 1 >= args.Length)
        {
            throw new UsageException($"{token} needs a value.");
        }

        return args[++index];
    }
}
