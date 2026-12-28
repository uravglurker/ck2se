#include "../loader/main.cpp"

#include <cstdio>
#include <initializer_list>
#include <string>
#include <vector>

namespace {

int g_checks = 0;
int g_failures = 0;

using ck2se::launcher::CheckDotnetRuntime;
using ck2se::launcher::CheckWebView2Runtime;
using ck2se::launcher::DotnetFlow;
using ck2se::launcher::DotnetMissingPrompt;
using ck2se::launcher::DotnetRuntimeCheck;
using ck2se::launcher::EnvironmentReader;
using ck2se::launcher::FindOtherLauncher;
using ck2se::launcher::FindRunningGame;
using ck2se::launcher::InstallerLaunch;
using ck2se::launcher::OtherLauncherRefusal;
using ck2se::launcher::PrerequisiteCallbacks;
using ck2se::launcher::ParseSimulatedMissing;
using ck2se::launcher::PrerequisiteFileSystem;
using ck2se::launcher::PrerequisiteFlow;
using ck2se::launcher::PrerequisiteOutcome;
using ck2se::launcher::ProcessImage;
using ck2se::launcher::RegistryValueReader;
using ck2se::launcher::RunningGameRefusal;
using ck2se::launcher::RunningGameState;
using ck2se::launcher::RunPrerequisiteFlow;
using ck2se::launcher::SimulatedMissing;
using ck2se::launcher::SimulatedMissingDryRunLines;
using ck2se::launcher::SimulatesDotnetMissing;
using ck2se::launcher::SimulatesWebView2Missing;
using ck2se::launcher::WebView2Flow;
using ck2se::launcher::WebView2MissingPrompt;
using ck2se::launcher::WebView2RuntimeCheck;

const wchar_t* kGame = L"C:\\Games\\Steam\\steamapps\\common\\Crusader Kings II\\CK2game.exe";
const wchar_t* kOtherGame = L"C:\\Games\\Other\\Crusader Kings II\\CK2game.exe";
const wchar_t* kLauncher = L"C:\\Games\\ck2se\\build\\CK2SE.exe";

void Check(bool condition, const char* description) {
    ++g_checks;
    if (condition) {
        std::printf("PASS %s\n", description);
    } else {
        ++g_failures;
        std::printf("FAIL %s\n", description);
    }
}

ProcessImage Make(unsigned long pid, const wchar_t* path) {
    ProcessImage image;
    image.pid = pid;
    image.imagePath = path;
    return image;
}

bool NoCore(unsigned long) { return false; }
bool EveryProcessHasCore(unsigned long) { return true; }

bool Contains(const std::wstring& text, const wchar_t* needle) {
    return text.find(needle) != std::wstring::npos;
}

struct Parsed {
    bool ok = false;
    Options options;
    std::wstring error;
};

Parsed Parse(std::initializer_list<const wchar_t*> args) {
    std::vector<std::wstring> storage;
    storage.reserve(args.size());
    for (const wchar_t* arg : args) storage.emplace_back(arg);
    std::vector<wchar_t*> argv;
    argv.reserve(storage.size());
    for (std::wstring& arg : storage) argv.push_back(arg.data());

    Parsed parsed;
    parsed.ok = ParseArgs(static_cast<int>(argv.size()), argv.data(), parsed.options,
                          parsed.error);
    return parsed;
}

bool ArgsAre(const std::vector<std::wstring>& actual,
             std::initializer_list<const wchar_t*> expected) {
    if (actual.size() != expected.size()) return false;
    std::size_t index = 0;
    for (const wchar_t* item : expected) {
        if (actual[index++] != item) return false;
    }
    return true;
}

PrerequisiteFileSystem MakeFs(const std::vector<std::wstring>& dirs,
                              const std::vector<std::wstring>& files) {
    PrerequisiteFileSystem fs;
    fs.directoryExists = [dirs](const std::wstring& path) {
        for (const std::wstring& dir : dirs) {
            if (SamePathNoCase(dir, path)) return true;
        }
        return false;
    };
    fs.fileExists = [files](const std::wstring& path) {
        for (const std::wstring& file : files) {
            if (SamePathNoCase(file, path)) return true;
        }
        return false;
    };
    fs.listSubdirectories = [dirs](const std::wstring& parent) {
        std::vector<std::wstring> names;
        for (const std::wstring& dir : dirs) {
            const std::size_t slash = dir.find_last_of(L"\\/");
            if (slash == std::wstring::npos) continue;
            if (!SamePathNoCase(dir.substr(0, slash), parent)) continue;
            names.push_back(dir.substr(slash + 1));
        }
        return names;
    };
    return fs;
}

struct FakeDotnet {
    std::vector<std::wstring> dirs;
    std::vector<std::wstring> files;
};

void AddFramework(FakeDotnet& fake, const std::wstring& root, const wchar_t* framework,
                  const wchar_t* version, const wchar_t* marker) {
    const std::wstring shared = root + L"\\shared";
    const std::wstring frameworkRoot = shared + L"\\" + framework;
    const std::wstring versionDir = frameworkRoot + L"\\" + version;
    fake.dirs.push_back(shared);
    fake.dirs.push_back(frameworkRoot);
    fake.dirs.push_back(versionDir);
    fake.files.push_back(versionDir + L"\\" + marker);
}

void AddHostfxr(FakeDotnet& fake, const std::wstring& root, const wchar_t* version) {
    const std::wstring host = root + L"\\host";
    const std::wstring fxr = host + L"\\fxr";
    const std::wstring versionDir = fxr + L"\\" + version;
    fake.dirs.push_back(host);
    fake.dirs.push_back(fxr);
    fake.dirs.push_back(versionDir);
    fake.files.push_back(versionDir + L"\\hostfxr.dll");
}

FakeDotnet FullDotnet(const std::wstring& root, const wchar_t* netVersion,
                      const wchar_t* aspVersion) {
    FakeDotnet fake;
    fake.dirs.push_back(root);
    AddHostfxr(fake, root, L"10.0.0");
    AddFramework(fake, root, L"Microsoft.NETCore.App", netVersion, L"System.Private.CoreLib.dll");
    AddFramework(fake, root, L"Microsoft.AspNetCore.App", aspVersion, L"Microsoft.AspNetCore.dll");
    return fake;
}

EnvironmentReader EnvFor(const std::wstring& dotnetRoot, const std::wstring& programFiles) {
    return [dotnetRoot, programFiles](const wchar_t* name) -> std::wstring {
        if (_wcsicmp(name, L"DOTNET_ROOT") == 0) return dotnetRoot;
        if (_wcsicmp(name, L"ProgramFiles") == 0) return programFiles;
        return std::wstring();
    };
}

RegistryValueReader FakeWebView2Registry(const std::wstring& userVersion,
                                         const std::wstring& machineVersion,
                                         const std::wstring& nativeVersion) {
    return [userVersion, machineVersion, nativeVersion](HKEY hive, const wchar_t* subKey,
                                                        const wchar_t* valueName) -> std::wstring {
        if (_wcsicmp(valueName, L"pv") != 0) return std::wstring();
        if (hive == HKEY_CURRENT_USER && SamePathNoCase(subKey, ck2se::launcher::kWebView2ClientKey)) {
            return userVersion;
        }
        if (hive == HKEY_LOCAL_MACHINE &&
            SamePathNoCase(subKey, ck2se::launcher::kWebView2MachineClientKey)) {
            return machineVersion;
        }
        if (hive == HKEY_LOCAL_MACHINE &&
            SamePathNoCase(subKey, ck2se::launcher::kWebView2MachineClientKeyNative)) {
            return nativeVersion;
        }
        return std::wstring();
    };
}

}  // namespace

int main() {
    Check(FindRunningGame(kGame, {}).state == RunningGameState::None,
          "an empty process list answers 'no game running'");

    std::vector<ProcessImage> game(1, Make(67092, kGame));
    const auto running = FindRunningGame(kGame, game, &NoCore);
    Check(running.state == RunningGameState::Running, "a running game at this path is found");
    Check(running.pid == 67092, "the refusal names the running pid");
    Check(running.count == 1, "one game process is counted once");

    Check(FindRunningGame(kGame, {Make(1, L"c:\\games\\steam\\steamapps\\common\\crusader kings ii\\ck2game.exe")}).pid == 1,
          "the match ignores case");
    Check(FindRunningGame(kGame, {Make(2, L"C:/Games/Steam/steamapps/common/Crusader Kings II/CK2game.exe")}).pid == 2,
          "the match ignores the separator direction");
    const std::wstring trailing(kGame);
    Check(FindRunningGame(kGame, {Make(3, (trailing + L"\\").c_str())}).pid == 3,
          "a trailing separator normalises away");

    Check(FindRunningGame(kGame, {Make(4, kOtherGame)}).state == RunningGameState::None,
          "a game from another install is not this install");

    Check(FindRunningGame(kGame, {Make(5, L"")}).state == RunningGameState::None,
          "a process whose image path cannot be read never matches");

    std::vector<ProcessImage> both(1, Make(10, kGame));
    both.push_back(Make(11, kGame));
    const auto two = FindRunningGame(kGame, both, &NoCore);
    Check(two.state == RunningGameState::Running && two.count == 2,
          "two running games are counted, the first pid is reported");

    Check(FindRunningGame(kGame, game, &EveryProcessHasCore).state ==
              RunningGameState::AlreadyInjected,
          "a running game that already holds ck2se.dll is reported as already injected");
    Check(FindRunningGame(kGame, game, nullptr).state == RunningGameState::Running,
          "without a core probe the game is reported as merely running");

    const auto refusal = RunningGameRefusal(running, kGame);
    Check(Contains(refusal.title, L"already running"),
          "the refusal title says the game is already running");
    Check(Contains(refusal.title, L"67092"), "the refusal title carries the pid");
    Check(Contains(refusal.title, L"refusing"), "the refusal title says it refuses");
    Check(Contains(refusal.detail, L"tasklist /FI"), "the refusal says how to find the process");
    Check(Contains(refusal.detail, L"taskkill /PID 67092"), "the refusal says how to close it");
    Check(Contains(refusal.detail, kGame), "the refusal names the game path");

    const auto injected = RunningGameRefusal(FindRunningGame(kGame, game, &EveryProcessHasCore), kGame);
    Check(Contains(injected.detail, L"already has ck2se.dll loaded"),
          "an already injected game says so instead of hiding it");
    Check(Contains(injected.detail, L"truncate"), "an already injected game names the log loss");

    const auto twoRefusal = RunningGameRefusal(two, kGame);
    Check(Contains(twoRefusal.title, L"and 1 more"), "two games are reported as a count");

    std::vector<ProcessImage> launchers;
    launchers.push_back(Make(500, L"C:\\Games\\ck2se\\build\\CK2SE.exe"));
    Check(FindOtherLauncher(kLauncher, launchers, 500) == 0,
          "the launcher does not find itself");
    launchers.push_back(Make(501, L"c:/games/ck2se/build/ck2se.exe"));
    Check(FindOtherLauncher(kLauncher, launchers, 500) == 501,
          "another copy of this launcher is found by path");
    Check(FindOtherLauncher(kLauncher, {Make(600, L"C:\\Games\\ck2se\\build\\other.exe")}, 500) == 0,
          "a different launcher binary is not this launcher");

    const auto launcherRefusal = OtherLauncherRefusal(501, kLauncher);
    Check(Contains(launcherRefusal.title, L"501"), "the launcher refusal names its pid");
    Check(Contains(launcherRefusal.detail, L"taskkill /PID 501"), "the launcher refusal says how to close it");

    {
        const Parsed p = Parse({L"CK2SE.exe", L"-mod", L"hearthlight"});
        Check(p.ok, "no --game with -mod name parses");
        Check(p.options.gamePath.empty(),
              "no --game with -mod name leaves the game path to discovery");
        Check(ArgsAre(p.options.gameArguments, {L"-mod", L"hearthlight"}),
              "no --game with -mod name forwards '-mod hearthlight'");
    }

    {
        const Parsed p = Parse({L"CK2SE.exe", kGame, L"-mod", L"hearthlight"});
        Check(p.ok, "positional game path before -mod parses");
        Check(p.options.gamePath == kGame, "positional game path before -mod is kept");
        Check(ArgsAre(p.options.gameArguments, {L"-mod", L"hearthlight"}),
              "positional game path before -mod forwards '-mod hearthlight'");
    }

    {
        const Parsed p = Parse({L"CK2SE.exe", L"-mod", L"hearthlight", kGame});
        Check(p.ok, "positional game path after -mod parses");
        Check(p.options.gamePath == kGame, "positional game path after -mod is kept");
        Check(ArgsAre(p.options.gameArguments, {L"-mod", L"hearthlight"}),
              "positional game path after -mod forwards '-mod hearthlight'");
    }

    {
        const Parsed p = Parse({L"CK2SE.exe", kGame, L"-mod", L"hearthlight", L"-debug",
                                L"extra", L"-mod=mod/Other.mod"});
        Check(p.ok, "mixed arguments parse");
        Check(ArgsAre(p.options.gameArguments,
                      {L"-mod", L"hearthlight", L"-debug", L"extra", L"-mod=mod/Other.mod"}),
              "other game arguments pass through unchanged and in order");
    }

    {
        const Parsed p = Parse({L"CK2SE.exe", kGame, L"-mod", L"mod/Dup A.mod"});
        Check(p.ok, "quoted mod path after -mod parses");
        Check(ArgsAre(p.options.gameArguments, {L"-mod", L"mod/Dup A.mod"}),
              "-mod consumes a mod path with spaces as one argument");
    }

    {
        const Parsed p = Parse({L"CK2SE.exe", L"--wait", L"--game", kGame, L"-mod", L"MyMod"});
        Check(p.ok && p.options.wait, "--wait still parses beside -mod");
        Check(p.options.gamePath == kGame, "--game still parses beside -mod");
        Check(ArgsAre(p.options.gameArguments, {L"-mod", L"MyMod"}),
              "--wait --game with -mod forwards the mod pair");
    }

    {
        const Parsed p = Parse({L"CK2SE.exe", L"-mod"});
        Check(!p.ok, "-mod without a following token is refused");
        Check(p.error == L"-mod needs a mod name", "the -mod error names the missing mod name");
    }

    {
        const Parsed p = Parse({L"CK2SE.exe", kGame});
        Check(p.ok && !p.options.timestamps, "timestamps are hidden by default");
    }

    {
        const Parsed p = Parse({L"CK2SE.exe", L"--timestamps", kGame, L"-mod", L"MyMod"});
        Check(p.ok && p.options.timestamps, "--timestamps is accepted by the launcher");
        Check(ArgsAre(p.options.gameArguments, {L"-mod", L"MyMod"}),
              "--timestamps is consumed and not forwarded to the game");
    }

    {
        const Parsed p = Parse({L"CK2SE.exe", L"-ts", kGame, L"-mod", L"MyMod"});
        Check(p.ok && p.options.timestamps, "-ts is accepted as the --timestamps alias");
        Check(ArgsAre(p.options.gameArguments, {L"-mod", L"MyMod"}),
              "-ts is consumed and not forwarded to the game");
    }

    {
        const Parsed p =
            Parse({L"CK2SE.exe", L"--simulate-missing", L"dotnet", kGame, L"-mod", L"MyMod"});
        Check(p.ok && p.options.simulateMissing == SimulatedMissing::Dotnet,
              "--simulate-missing dotnet parses");
        Check(ArgsAre(p.options.gameArguments, {L"-mod", L"MyMod"}),
              "--simulate-missing is consumed and not forwarded to the game");
    }

    {
        const Parsed p = Parse({L"CK2SE.exe", L"--simulate-missing", L"webview2"});
        Check(p.ok && p.options.simulateMissing == SimulatedMissing::WebView2,
              "--simulate-missing webview2 parses");
    }

    {
        const Parsed p = Parse({L"CK2SE.exe", L"--simulate-missing=both"});
        Check(p.ok && p.options.simulateMissing == SimulatedMissing::Both,
              "--simulate-missing=both parses");
    }

    {
        const Parsed p = Parse({L"CK2SE.exe", L"--dry-run", L"--simulate-missing", L"dotnet",
                                L"--no-messagebox", L"--game", kGame});
        Check(p.ok && p.options.dryRun && p.options.noMessageBox &&
                  p.options.gamePath == kGame &&
                  p.options.simulateMissing == SimulatedMissing::Dotnet,
              "--simulate-missing composes with --dry-run, --no-messagebox and --game");
    }

    {
        const Parsed p = Parse({L"CK2SE.exe", L"--simulate-missing", L"dotnet-only"});
        Check(!p.ok, "an unknown --simulate-missing value is refused");
        Check(Contains(p.error, L"dotnet, webview2 or both"),
              "the --simulate-missing error lists the accepted values");
    }

    {
        const Parsed p = Parse({L"CK2SE.exe", L"--simulate-missing"});
        Check(!p.ok, "--simulate-missing without a value is refused");
        Check(p.error == L"--simulate-missing needs dotnet, webview2 or both",
              "the missing --simulate-missing value error names the values");
    }

    {
        const Parsed p = Parse({L"CK2SE.exe", kGame});
        Check(p.ok && p.options.simulateMissing == SimulatedMissing::None,
              "runtime simulation is off by default");
    }

    {
        uint64_t base = 0;
        const DWORD selfPid = GetCurrentProcessId();
        std::wstring selfPath(MAX_PATH, L'\0');
        const DWORD length =
            GetModuleFileNameW(nullptr, selfPath.data(), static_cast<DWORD>(selfPath.size()));
        selfPath.resize(length);
        const size_t slash = selfPath.find_last_of(L"\\/");
        const std::wstring selfName =
            slash == std::wstring::npos ? selfPath : selfPath.substr(slash + 1);
        const uint64_t selfBase = reinterpret_cast<uint64_t>(GetModuleHandleW(nullptr));
        Check(FindRemoteModule(selfPid, selfName.c_str(), base) && base == selfBase,
              "FindRemoteModule finds this process's main module");
        Check(!FindRemoteModule(selfPid, L"ck2se-missing-module-test.dll", base),
              "FindRemoteModule reports a missing module as absent");
        Check(WaitForRemoteModule(selfPid, selfName.c_str(), base, 500) && base == selfBase,
              "WaitForRemoteModule resolves a present module");
        const ULONGLONG missingStart = GetTickCount64();
        Check(!WaitForRemoteModule(selfPid, L"ck2se-missing-module-test.dll", base, 100),
              "WaitForRemoteModule gives up on an absent module");
        Check(GetTickCount64() - missingStart < 2000,
              "WaitForRemoteModule returns near its deadline");
        Check(SnapshotErrorIsTransient(ERROR_BAD_LENGTH) &&
                  SnapshotErrorIsTransient(ERROR_PARTIAL_COPY) &&
                  !SnapshotErrorIsTransient(ERROR_ACCESS_DENIED),
              "only transient snapshot errors are retried");
    }

    const std::wstring fakeRoot = L"C:\\FakeDotnet";
    const std::wstring fakeProgramFiles = L"C:\\FakeProgram Files";
    {
        const FakeDotnet fake = FullDotnet(fakeRoot, L"10.0.15", L"10.0.15");
        const DotnetRuntimeCheck check =
            CheckDotnetRuntime(MakeFs(fake.dirs, fake.files), EnvFor(fakeRoot, fakeProgramFiles));
        Check(check.present, ".NET 10 with hostfxr and both 10.x frameworks is detected");
        Check(check.hostfxrVersion == L"10.0.0", "the hostfxr version is reported");
        Check(check.netCoreVersion == L"10.0.15" && check.aspNetVersion == L"10.0.15",
              "both framework versions are reported");
        Check(Contains(check.Summary(), L"Microsoft.AspNetCore.App 10.0.15"),
              "the present summary names the ASP.NET Core framework");
    }
    {
        const FakeDotnet fake = FullDotnet(fakeRoot, L"10.0.15", L"10.0.15");
        std::vector<std::wstring> files;
        for (const std::wstring& file : fake.files) {
            if (file.find(L"hostfxr.dll") == std::wstring::npos) files.push_back(file);
        }
        const DotnetRuntimeCheck check =
            CheckDotnetRuntime(MakeFs(fake.dirs, files), EnvFor(fakeRoot, fakeProgramFiles));
        Check(!check.present, "a missing hostfxr.dll is not a usable runtime");
        Check(Contains(check.reason, L"hostfxr.dll"), "the missing hostfxr reason names hostfxr.dll");
        const std::wstring prompt = DotnetMissingPrompt(check.reason);
        Check(Contains(prompt,
                       L"You need .NET 10 runtime installed in order to start CK2SE. Would you like "
                       L"to install it?"),
              "the .NET prompt asks to install the .NET 10 runtime");
        Check(Contains(prompt, check.reason.c_str()), "the .NET prompt names the detection reason");
    }
    {
        FakeDotnet fake;
        fake.dirs.push_back(fakeRoot);
        AddHostfxr(fake, fakeRoot, L"10.0.0");
        AddFramework(fake, fakeRoot, L"Microsoft.NETCore.App", L"10.0.15",
                     L"System.Private.CoreLib.dll");
        const DotnetRuntimeCheck check =
            CheckDotnetRuntime(MakeFs(fake.dirs, fake.files), EnvFor(fakeRoot, fakeProgramFiles));
        Check(!check.present, "a base framework without ASP.NET Core is refused");
        Check(Contains(check.reason, L"Microsoft.AspNetCore.App"),
              "the base-only reason names Microsoft.AspNetCore.App");
    }
    {
        FakeDotnet fake;
        fake.dirs.push_back(fakeRoot);
        AddHostfxr(fake, fakeRoot, L"10.0.0");
        AddFramework(fake, fakeRoot, L"Microsoft.NETCore.App", L"10.0.15",
                     L"System.Private.CoreLib.dll");
        AddFramework(fake, fakeRoot, L"Microsoft.AspNetCore.App", L"9.0.8", L"Microsoft.AspNetCore.dll");
        const DotnetRuntimeCheck check =
            CheckDotnetRuntime(MakeFs(fake.dirs, fake.files), EnvFor(fakeRoot, fakeProgramFiles));
        Check(!check.present, "ASP.NET Core 9.x does not satisfy the 10.x requirement");
        Check(Contains(check.reason, L"Microsoft.AspNetCore.App 10.x"),
              "the wrong-major ASP.NET reason says 10.x is missing");
    }
    {
        FakeDotnet fake;
        fake.dirs.push_back(fakeRoot);
        AddHostfxr(fake, fakeRoot, L"10.0.0");
        AddFramework(fake, fakeRoot, L"Microsoft.NETCore.App", L"9.0.8", L"System.Private.CoreLib.dll");
        AddFramework(fake, fakeRoot, L"Microsoft.AspNetCore.App", L"10.0.15",
                     L"Microsoft.AspNetCore.dll");
        const DotnetRuntimeCheck check =
            CheckDotnetRuntime(MakeFs(fake.dirs, fake.files), EnvFor(fakeRoot, fakeProgramFiles));
        Check(!check.present, "a 9.x base framework is not accepted");
        Check(Contains(check.reason, L"Microsoft.NETCore.App 10.x"),
              "the wrong-major base reason names the 10.x requirement");
    }
    {
        FakeDotnet fake = FullDotnet(fakeRoot, L"10.0.15", L"10.0.15");
        AddFramework(fake, fakeRoot, L"Microsoft.NETCore.App", L"10.3.0",
                     L"System.Private.CoreLib.dll");
        AddFramework(fake, fakeRoot, L"Microsoft.AspNetCore.App", L"10.3.0",
                     L"Microsoft.AspNetCore.dll");
        AddHostfxr(fake, fakeRoot, L"10.0.1");
        const DotnetRuntimeCheck check =
            CheckDotnetRuntime(MakeFs(fake.dirs, fake.files), EnvFor(fakeRoot, fakeProgramFiles));
        Check(check.present && check.netCoreVersion == L"10.3.0" &&
                  check.aspNetVersion == L"10.3.0",
              "LatestMinor accepts a 10.3 variant and picks the highest 10.x");
        Check(check.hostfxrVersion == L"10.0.1", "the highest hostfxr version is picked");
    }
    {
        FakeDotnet fake = FullDotnet(L"C:\\Program Files\\dotnet", L"10.0.15", L"10.0.15");
        const DotnetRuntimeCheck check = CheckDotnetRuntime(
            MakeFs(fake.dirs, fake.files), EnvFor(L"", L"C:\\Program Files"));
        Check(check.present, "%ProgramFiles%\\dotnet is used when DOTNET_ROOT is unset");
        const DotnetRuntimeCheck broken = CheckDotnetRuntime(
            MakeFs(fake.dirs, fake.files), EnvFor(L"C:\\BrokenDotnet", L"C:\\Program Files"));
        Check(!broken.present && Contains(broken.reason, L"C:\\BrokenDotnet"),
              "DOTNET_ROOT takes precedence over ProgramFiles like the managed host");
    }
    {
        const WebView2RuntimeCheck user =
            CheckWebView2Runtime(FakeWebView2Registry(L"159.0.4402.78", L"", L""));
        Check(user.present && user.version == L"159.0.4402.78",
              "a per-user WebView2 pv is detected");
        const WebView2RuntimeCheck machine =
            CheckWebView2Runtime(FakeWebView2Registry(L"", L" 159.0.1.0 ", L""));
        Check(machine.present && machine.version == L"159.0.1.0",
              "a machine WebView2 pv under WOW6432Node is detected");
        const WebView2RuntimeCheck native =
            CheckWebView2Runtime(FakeWebView2Registry(L"", L"", L"160.0.2.1"));
        Check(native.present, "a native-view HKLM WebView2 pv is detected");
        const WebView2RuntimeCheck empty = CheckWebView2Runtime(FakeWebView2Registry(L"", L"", L""));
        Check(!empty.present, "no WebView2 registry value means not installed");
        Check(Contains(empty.reason, L"WebView2"), "the missing WebView2 reason names WebView2");
        Check(Contains(empty.reason, L"EdgeUpdate"),
              "the missing WebView2 reason names the registry location");
        const WebView2RuntimeCheck zero =
            CheckWebView2Runtime(FakeWebView2Registry(L"0.0.0.0", L"", L""));
        Check(!zero.present, "pv 0.0.0.0 counts as not installed");
        const WebView2RuntimeCheck blank =
            CheckWebView2Runtime(FakeWebView2Registry(L"   ", L"", L""));
        Check(!blank.present, "a blank pv counts as not installed");
        const std::wstring prompt = WebView2MissingPrompt(empty.reason);
        Check(Contains(prompt,
                       L"You need the WebView2 Runtime installed in order to start CK2SE. Would you "
                       L"like to install it?"),
              "the WebView2 prompt asks to install the runtime");
        Check(Contains(prompt, empty.reason.c_str()),
              "the WebView2 prompt names the detection reason");
        Check(Contains(ck2se::launcher::DotnetManualDetail(L"x"),
                       ck2se::launcher::kDotnetInstallerUrl),
              "the .NET manual detail names the pinned installer URL");
        Check(Contains(ck2se::launcher::WebView2ManualDetail(L"x"),
                       ck2se::launcher::kWebView2BootstrapperUrl),
              "the WebView2 manual detail names the bootstrapper URL");
    }
    {
        const PrerequisiteFlow dotnetFlow = DotnetFlow();
        const PrerequisiteFlow webviewFlow = WebView2Flow();
        Check(std::wstring(dotnetFlow.url) ==
                      L"https://builds.dotnet.microsoft.com/dotnet/aspnetcore/Runtime/10.0.16/"
                      L"aspnetcore-runtime-10.0.16-win-x64.exe",
              "the .NET installer URL is the pinned official ASP.NET Core Runtime 10 build");
        Check(std::wstring(webviewFlow.url) ==
                  L"https://go.microsoft.com/fwlink/p/?LinkId=2124703",
              "the WebView2 installer URL is the official Evergreen Bootstrapper link");
        Check(kPrerequisiteMissing == 15 && kPrerequisiteMissing != kOk,
              "a missing prerequisite exits with its own non-zero code");

        int checks = 0;
        PrerequisiteCallbacks present;
        present.check = [&checks](std::wstring& reason) {
            ++checks;
            reason.clear();
            return true;
        };
        present.ask = [](const std::wstring&) { return true; };
        const PrerequisiteOutcome already = RunPrerequisiteFlow(dotnetFlow, present);
        Check(already.present && !already.prompted && !already.installAttempted && checks == 1,
              "a present prerequisite returns immediately without prompting");

        std::wstring askedPrompt;
        PrerequisiteCallbacks declined;
        declined.check = [](std::wstring& reason) {
            reason = L"missing for test";
            return false;
        };
        declined.ask = [&askedPrompt](const std::wstring& prompt) {
            askedPrompt = prompt;
            return false;
        };
        declined.download = [](const wchar_t*, const wchar_t*, std::wstring&) { return true; };
        const PrerequisiteOutcome no = RunPrerequisiteFlow(dotnetFlow, declined);
        Check(!no.present && no.prompted && !no.installAttempted,
              "answering No refuses to start without downloading");
        Check(Contains(askedPrompt, L"missing for test"),
              "the Yes/No prompt carries the detection reason");
        Check(no.what == std::wstring(L"the .NET 10 runtime is required to start CK2SE"),
              "the refusal names the .NET 10 runtime requirement");
        Check(Contains(no.detail, ck2se::launcher::kDotnetInstallerUrl),
              "the refusal names the manual download URL");

        bool downloaded = false;
        PrerequisiteCallbacks silent;
        silent.check = [](std::wstring& reason) {
            reason = L"missing for test";
            return false;
        };
        silent.download = [&downloaded](const wchar_t*, const wchar_t*, std::wstring&) {
            downloaded = true;
            return true;
        };
        const PrerequisiteOutcome refused = RunPrerequisiteFlow(dotnetFlow, silent);
        Check(!refused.present && !refused.prompted && !downloaded,
              "without a prompt the launcher refuses without downloading");
        Check(Contains(refused.detail, L"missing for test") &&
                  Contains(refused.detail, ck2se::launcher::kDotnetInstallerUrl),
              "the unattended refusal carries the reason and manual URL");

        PrerequisiteCallbacks downloadFail;
        downloadFail.check = [](std::wstring& reason) {
            reason = L"missing for test";
            return false;
        };
        downloadFail.ask = [](const std::wstring&) { return true; };
        downloadFail.download = [](const wchar_t*, const wchar_t*, std::wstring& error) {
            error = L"simulated download failure";
            return false;
        };
        const PrerequisiteOutcome df = RunPrerequisiteFlow(dotnetFlow, downloadFail);
        Check(!df.present && df.installAttempted && Contains(df.what, L"could not download"),
              "a failed download refuses with a download error");
        Check(Contains(df.detail, L"simulated download failure") &&
                  Contains(df.detail, ck2se::launcher::kDotnetInstallerUrl),
              "the failed-download detail keeps the error and manual URL");

        int cleanupCount = 0;
        int cleanupAttempt = 0;
        PrerequisiteCallbacks launchFail;
        launchFail.check = [](std::wstring& reason) {
            reason = L"missing for test";
            return false;
        };
        launchFail.ask = [](const std::wstring&) { return true; };
        launchFail.download = [](const wchar_t*, const wchar_t*, std::wstring&) { return true; };
        launchFail.runInstaller = [](const wchar_t*, std::wstring& error) {
            error = L"simulated launch failure";
            return InstallerLaunch{};
        };
        launchFail.cleanup = [&cleanupCount](const wchar_t*) { ++cleanupCount; };
        const PrerequisiteOutcome lf = RunPrerequisiteFlow(dotnetFlow, launchFail);
        Check(!lf.present && Contains(lf.what, L"could not start"),
              "an installer that cannot start is refused with a launch error");
        Check(Contains(lf.detail, L"simulated launch failure"),
              "the launch-failure detail keeps the error");
        Check(cleanupCount == 1, "the download is cleaned up when the installer cannot start");

        cleanupCount = 0;
        PrerequisiteCallbacks stillMissing;
        stillMissing.check = [&cleanupAttempt](std::wstring& reason) {
            ++cleanupAttempt;
            reason = cleanupAttempt == 1 ? L"missing for test"
                                         : L"still missing after install";
            return false;
        };
        stillMissing.ask = [](const std::wstring&) { return true; };
        stillMissing.download = [](const wchar_t*, const wchar_t*, std::wstring&) { return true; };
        stillMissing.runInstaller = [](const wchar_t*, std::wstring&) {
            InstallerLaunch launch;
            launch.launched = true;
            launch.completed = true;
            launch.exitCode = 1602;
            return launch;
        };
        stillMissing.cleanup = [&cleanupCount](const wchar_t*) { ++cleanupCount; };
        const PrerequisiteOutcome failed = RunPrerequisiteFlow(dotnetFlow, stillMissing);
        Check(!failed.present && failed.installAttempted && cleanupAttempt == 2,
              "the flow re-checks after running the installer");
        Check(failed.what == std::wstring(L"the .NET 10 runtime is still not installed"),
              "a still-missing runtime after install is refused");
        Check(Contains(failed.detail, L"still missing after install") &&
                  Contains(failed.detail, L"1602") &&
                  Contains(failed.detail, ck2se::launcher::kDotnetInstallerUrl),
              "the still-missing detail carries the new reason, exit code and manual URL");
        Check(cleanupCount == 1, "the downloaded installer is cleaned up after the run");

        cleanupCount = 0;
        cleanupAttempt = 0;
        PrerequisiteCallbacks success;
        success.check = [&cleanupAttempt](std::wstring& reason) {
            ++cleanupAttempt;
            if (cleanupAttempt == 1) {
                reason = L"missing for test";
                return false;
            }
            return true;
        };
        success.ask = [](const std::wstring&) { return true; };
        success.download = [](const wchar_t* url, const wchar_t* fileName, std::wstring&) {
            return std::wstring(url) == ck2se::launcher::kDotnetInstallerUrl &&
                   std::wstring(fileName) == ck2se::launcher::kDotnetInstallerFileName;
        };
        success.runInstaller = [](const wchar_t* fileName, std::wstring&) {
            InstallerLaunch launch;
            launch.launched = true;
            launch.completed = true;
            launch.exitCode = 0;
            return std::wstring(fileName) == ck2se::launcher::kDotnetInstallerFileName
                       ? launch
                       : InstallerLaunch{};
        };
        success.cleanup = [&cleanupCount](const wchar_t*) { ++cleanupCount; };
        const PrerequisiteOutcome ok = RunPrerequisiteFlow(dotnetFlow, success);
        Check(ok.present && ok.installAttempted && cleanupAttempt == 2,
              "a successful install re-checks and continues");
        Check(cleanupCount == 1, "the downloaded installer is cleaned up after success");

        PrerequisiteCallbacks webviewDeclined;
        webviewDeclined.check = [](std::wstring& reason) {
            reason = L"no WebView2 Runtime";
            return false;
        };
        webviewDeclined.ask = [](const std::wstring&) { return false; };
        const PrerequisiteOutcome wv = RunPrerequisiteFlow(webviewFlow, webviewDeclined);
        Check(!wv.present &&
                  wv.what == std::wstring(L"the WebView2 Runtime is required to start CK2SE"),
              "declining the WebView2 install also refuses to start CK2SE");
        Check(Contains(wv.detail, ck2se::launcher::kWebView2BootstrapperUrl),
              "the WebView2 refusal names the bootstrapper URL");
    }
    {
        SimulatedMissing parsed = SimulatedMissing::Both;
        Check(ParseSimulatedMissing(L"dotnet", parsed) && parsed == SimulatedMissing::Dotnet,
              "ParseSimulatedMissing accepts dotnet");
        Check(ParseSimulatedMissing(L"webview2", parsed) && parsed == SimulatedMissing::WebView2,
              "ParseSimulatedMissing accepts webview2");
        Check(ParseSimulatedMissing(L"both", parsed) && parsed == SimulatedMissing::Both,
              "ParseSimulatedMissing accepts both");
        Check(!ParseSimulatedMissing(L"nope", parsed),
              "ParseSimulatedMissing rejects an unknown value");
        Check(SimulatesDotnetMissing(SimulatedMissing::Dotnet) &&
                  !SimulatesWebView2Missing(SimulatedMissing::Dotnet),
              "--simulate-missing dotnet selects only the .NET check");
        Check(!SimulatesDotnetMissing(SimulatedMissing::WebView2) &&
                  SimulatesWebView2Missing(SimulatedMissing::WebView2),
              "--simulate-missing webview2 selects only the WebView2 check");
        Check(SimulatesDotnetMissing(SimulatedMissing::Both) &&
                  SimulatesWebView2Missing(SimulatedMissing::Both),
              "--simulate-missing both selects both checks");
        Check(!SimulatesDotnetMissing(SimulatedMissing::None) &&
                  !SimulatesWebView2Missing(SimulatedMissing::None),
              "no simulation selects neither check");
    }
    {
        const PrerequisiteFlow dotnetFlow = DotnetFlow();
        const std::vector<std::wstring> lines = SimulatedMissingDryRunLines(dotnetFlow);
        std::wstring joined;
        for (const std::wstring& line : lines) joined += line + L"\n";
        Check(Contains(joined, ck2se::launcher::kLauncherDialogTitle),
              "the dry-run preview prints the dialog title");
        Check(Contains(joined, DotnetMissingPrompt(ck2se::launcher::kSimulatedMissingReason).c_str()),
              "the dry-run preview prints the exact .NET prompt text");
        Check(Contains(joined, ck2se::launcher::kDotnetInstallerUrl),
              "the dry-run preview prints the .NET would-install URL");
        Check(Contains(joined, dotnetFlow.refusedWhat),
              "the dry-run preview prints the .NET would-refuse line");

        const PrerequisiteFlow webviewFlow = WebView2Flow();
        const std::vector<std::wstring> webviewLines = SimulatedMissingDryRunLines(webviewFlow);
        std::wstring webviewJoined;
        for (const std::wstring& line : webviewLines) webviewJoined += line + L"\n";
        Check(Contains(webviewJoined,
                       WebView2MissingPrompt(ck2se::launcher::kSimulatedMissingReason).c_str()),
              "the dry-run preview prints the exact WebView2 prompt text");
        Check(Contains(webviewJoined, ck2se::launcher::kWebView2BootstrapperUrl),
              "the dry-run preview prints the WebView2 would-install URL");
        Check(Contains(webviewJoined, webviewFlow.refusedWhat),
              "the dry-run preview prints the WebView2 would-refuse line");
    }
    {
        const PrerequisiteFlow dotnetFlow = DotnetFlow();
        bool downloaded = false;
        bool ranInstaller = false;
        std::wstring askedPrompt;
        PrerequisiteCallbacks simulatedYes;
        simulatedYes.simulated = true;
        simulatedYes.check = [](std::wstring& reason) {
            reason = ck2se::launcher::kSimulatedMissingReason;
            return false;
        };
        simulatedYes.ask = [&askedPrompt](const std::wstring& prompt) {
            askedPrompt = prompt;
            return true;
        };
        simulatedYes.download = [&downloaded](const wchar_t*, const wchar_t*, std::wstring&) {
            downloaded = true;
            return true;
        };
        simulatedYes.runInstaller = [&ranInstaller](const wchar_t*, std::wstring&) {
            ranInstaller = true;
            return InstallerLaunch{};
        };
        const PrerequisiteOutcome ok = RunPrerequisiteFlow(dotnetFlow, simulatedYes);
        Check(!ok.present && ok.prompted && !ok.installAttempted && !downloaded && !ranInstaller,
              "a simulated Yes never downloads or runs the installer");
        Check(Contains(askedPrompt, ck2se::launcher::kSimulatedMissingReason),
              "the simulated Yes prompt carries the simulated reason");
        Check(ok.what == std::wstring(dotnetFlow.refusedWhat) &&
                  Contains(ok.detail, L"not downloaded or run") &&
                  Contains(ok.detail, ck2se::launcher::kDotnetInstallerUrl),
              "a simulated Yes refuses with the simulated note and manual URL");
    }
    {
        const PrerequisiteFlow dotnetFlow = DotnetFlow();
        bool downloaded = false;
        PrerequisiteCallbacks simulatedNo;
        simulatedNo.simulated = true;
        simulatedNo.check = [](std::wstring& reason) {
            reason = ck2se::launcher::kSimulatedMissingReason;
            return false;
        };
        simulatedNo.ask = [](const std::wstring&) { return false; };
        simulatedNo.download = [&downloaded](const wchar_t*, const wchar_t*, std::wstring&) {
            downloaded = true;
            return true;
        };
        const PrerequisiteOutcome no = RunPrerequisiteFlow(dotnetFlow, simulatedNo);
        Check(!no.present && no.prompted && !no.installAttempted && !downloaded,
              "a simulated No refuses without downloading");
        Check(no.what == std::wstring(dotnetFlow.refusedWhat) &&
                  Contains(no.detail, ck2se::launcher::kSimulatedMissingReason) &&
                  Contains(no.detail, ck2se::launcher::kDotnetInstallerUrl),
              "a simulated No refusal carries the simulated reason and manual URL");
    }
    {
        const FakeDotnet fake = FullDotnet(fakeRoot, L"10.0.15", L"10.0.15");
        const DotnetRuntimeCheck dotnet =
            CheckDotnetRuntime(MakeFs(fake.dirs, fake.files), EnvFor(fakeRoot, fakeProgramFiles));
        const WebView2RuntimeCheck webview =
            CheckWebView2Runtime(FakeWebView2Registry(L"159.0.4402.78", L"", L""));
        Check(dotnet.present && !SimulatesDotnetMissing(SimulatedMissing::WebView2),
              "simulating WebView2 missing leaves the real .NET check present");
        Check(webview.present && !SimulatesWebView2Missing(SimulatedMissing::Dotnet),
              "simulating .NET missing leaves the real WebView2 check present");
    }

    std::printf("\n%d/%d checks passed\n", g_checks - g_failures, g_checks);
    return g_failures == 0 ? 0 : 1;
}
