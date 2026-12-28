#include "../loader/main.cpp"

#include <cstdio>
#include <initializer_list>
#include <string>
#include <vector>

namespace {

int g_checks = 0;
int g_failures = 0;

using ck2se::launcher::FindOtherLauncher;
using ck2se::launcher::FindRunningGame;
using ck2se::launcher::OtherLauncherRefusal;
using ck2se::launcher::ProcessImage;
using ck2se::launcher::RunningGameRefusal;
using ck2se::launcher::RunningGameState;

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

    std::printf("\n%d/%d checks passed\n", g_checks - g_failures, g_checks);
    return g_failures == 0 ? 0 : 1;
}
