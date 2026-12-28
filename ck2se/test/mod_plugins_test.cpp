#include "ck2se_plugin_api.h"
#include "log.h"
#include "plugin_loader.h"
#include "user_directory.h"

#include <windows.h>

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {

int g_checks = 0;
int g_failures = 0;

void Check(bool condition, const char* description) {
    ++g_checks;
    if (condition) {
        std::printf("PASS %s\n", description);
    } else {
        ++g_failures;
        std::printf("FAIL %s\n", description);
    }
}

std::wstring ModulePath() {
    std::vector<wchar_t> buffer(MAX_PATH);
    for (int attempt = 0; attempt < 8; ++attempt) {
        const DWORD length = GetModuleFileNameW(nullptr, buffer.data(),
                                                static_cast<DWORD>(buffer.size()));
        if (length > 0 && length < buffer.size()) return std::wstring(buffer.data(), length);
        buffer.resize(buffer.size() * 2);
    }
    return std::wstring();
}

std::wstring DirName(const std::wstring& path) {
    const std::size_t slash = path.find_last_of(L"\\/");
    if (slash == std::wstring::npos) return std::wstring();
    return path.substr(0, slash);
}

std::string ReadFile(const std::wstring& path) {
    std::ifstream file(path.c_str(), std::ios::binary);
    if (!file) return std::string();
    std::ostringstream contents;
    contents << file.rdbuf();
    return contents.str();
}

std::filesystem::path CoreLogsDirectory(const std::wstring& userDirectory) {
    return std::filesystem::path(userDirectory) / L"ck2se" / L"logs";
}

std::vector<std::wstring> ListCoreLogNames(const std::wstring& userDirectory) {
    namespace fs = std::filesystem;
    std::vector<std::wstring> names;
    std::error_code ec;
    for (const auto& entry : fs::directory_iterator(CoreLogsDirectory(userDirectory), ec)) {
        if (!entry.is_regular_file(ec)) continue;
        const std::wstring name = entry.path().filename().wstring();
        if (name.rfind(L"CK2SE-", 0) != 0 || name.rfind(L"CK2SE-refused-", 0) == 0) continue;
        names.push_back(name);
    }
    return names;
}

std::wstring FindNewCoreLog(const std::wstring& userDirectory,
                            const std::vector<std::wstring>& before) {
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::path best;
    fs::file_time_type bestTime{};
    bool found = false;
    for (const auto& entry : fs::directory_iterator(CoreLogsDirectory(userDirectory), ec)) {
        if (!entry.is_regular_file(ec)) continue;
        const std::wstring name = entry.path().filename().wstring();
        if (name.rfind(L"CK2SE-", 0) != 0 || name.rfind(L"CK2SE-refused-", 0) == 0) continue;
        bool seen = false;
        for (const std::wstring& old : before) {
            if (old == name) seen = true;
        }
        if (seen) continue;
        const fs::file_time_type time = entry.last_write_time(ec);
        if (!found || time >= bestTime) {
            best = entry.path();
            bestTime = time;
            found = true;
        }
    }
    return found ? best.wstring() : std::wstring();
}

std::wstring NewestCoreLog(const std::wstring& userDirectory) {
    return FindNewCoreLog(userDirectory, {});
}

bool Contains(const std::string& text, const char* needle) {
    return text.find(needle) != std::string::npos;
}

int CountOf(const std::string& text, const char* needle) {
    int count = 0;
    const std::size_t length = std::strlen(needle);
    for (std::size_t at = text.find(needle); at != std::string::npos;
         at = text.find(needle, at + length)) {
        ++count;
    }
    return count;
}

std::wstring g_publishedUserDirectory;

bool PublishedUserDirectory(std::wstring& out) {
    if (g_publishedUserDirectory.empty()) return false;
    out = g_publishedUserDirectory;
    return true;
}

bool SettingsTextFor(const std::string& which, std::string& text) {
    text.clear();
    if (which == "list" || which == "precedence" || which == "locked") {
        text =
            "version=\"CK2 v3.3.3\"\n"
            "last_mods=\n"
            "{\n"
            "\t\"mod/Settings Good.mod\" \"mod/Settings Spaced.mod\" "
            "\"mod/Settings Double.mod.mod\" \"mod/Settings Good.mod\" \"mod/Gone.mod\" \n"
            "}\n"
            "low_res_textures=no\n";
        return true;
    }
    if (which == "shapes") {
        text =
            "last_mods=\n"
            "{\n"
            "\t\"MOD\\SETTINGS GOOD.MOD\" \"mod\\settings spaced.MOD\"\n"
            "}\n";
        return true;
    }
    if (which == "missing") {
        return true;
    }
    if (which == "empty") {
        text = "last_mods=\n{\n}\nlow_res_textures=no\n";
        return true;
    }
    if (which == "nokey") {
        text = "version=\"CK2 v3.3.3\"\nlow_res_textures=no\n";
        return true;
    }
    if (which == "malformed") {
        text =
            "garbage before the key\n"
            "last_mods=\n"
            "{\n"
            "\t\"mod/Settings Good.mod\" \"mod/Settings Off.mod\" }}} stray {{{\n"
            "}\n"
            "\"unterminated\n";
        return true;
    }
    if (which == "huge") {
        text.assign(1024u * 1024u + 1u, 'x');  // one byte over the loader's cap
        return true;
    }
    return false;
}

bool WriteBytes(const std::wstring& path, const std::string& bytes) {
    std::ofstream file(path.c_str(), std::ios::binary | std::ios::trunc);
    if (!file) return false;
    file.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    return file.good();
}

bool Before(const std::string& text, const char* first, const char* second) {
    const std::size_t firstAt = text.find(first);
    const std::size_t secondAt = text.find(second);
    return firstAt != std::string::npos && secondAt != std::string::npos && firstAt < secondAt;
}

volatile int g_targetBias = 1;
int Ck2seTestTargetFunction(int value) { return value + g_targetBias; }
constexpr std::uint64_t kHookFailId = 0xB2B2ull;

DWORD RunChild(const std::wstring& exe, const std::wstring& argument,
               const std::wstring& logUser) {
    std::wstring commandLine = L"\"" + exe + L"\" " + argument;
    STARTUPINFOW startup = {};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process = {};
    SetEnvironmentVariableW(L"CK2SE_TEST_LOG_USER", logUser.c_str());
    const BOOL created = CreateProcessW(exe.c_str(), commandLine.data(), nullptr, nullptr, TRUE,
                                        0, nullptr, nullptr, &startup, &process);
    SetEnvironmentVariableW(L"CK2SE_TEST_LOG_USER", nullptr);
    if (!created) {
        std::printf("FAIL could not re-execute this harness (win32 %lu)\n",
                    static_cast<unsigned long>(GetLastError()));
        return static_cast<DWORD>(-1);
    }
    WaitForSingleObject(process.hProcess, INFINITE);
    DWORD code = static_cast<DWORD>(-1);
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return code;
}

std::wstring LogUserDirectoryForArgs(int argc, char** argv, const std::wstring& directory) {
    wchar_t env[1024] = {};
    const DWORD envLength = GetEnvironmentVariableW(L"CK2SE_TEST_LOG_USER", env, 1024);
    if (envLength > 0 && envLength < 1024) return std::wstring(env, envLength);
    std::wstring tag = L"default";
    if (argc > 1) {
        tag.clear();
        for (int index = 1; index < argc; ++index) {
            if (index > 1) tag.push_back(L'_');
            for (const char* p = argv[index]; *p != '\0'; ++p) {
                const unsigned char ch = static_cast<unsigned char>(*p);
                tag.push_back((ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'z') ||
                                      (ch >= 'A' && ch <= 'Z')
                                  ? static_cast<wchar_t>(ch)
                                  : L'_');
            }
        }
    }
    return directory + L"\\modtest\\loguser_" + tag;
}

}  // namespace

int main(int argc, char** argv) {
    bool reExec = false;
    bool enabledMode = false;
    bool enabledFromEnvironment = false;
    bool missingMod = false;
    bool missingDir = false;
    bool twoPhase = false;
    bool duplicateCore = false;
    bool settingsMode = false;
    std::string settingsCase;
    for (int index = 1; index < argc; ++index) {
        const std::string argument(argv[index]);
        if (argument == "--re-exec") {
            reExec = true;
        } else if (argument == "--duplicate-core") {
            duplicateCore = true;
        } else if (argument == "--two-phase") {
            twoPhase = true;
        } else if (argument == "--settings" && index + 1 < argc) {
            settingsMode = true;
            settingsCase = argv[++index];
        } else if (argument == "--enabled") {
            enabledMode = true;
            enabledFromEnvironment = true;
        } else if (argument == "--missing") {
            enabledMode = true;
            enabledFromEnvironment = true;
            missingMod = true;
        } else if (argument == "--missing-dir") {
            missingDir = true;
        } else if (_strnicmp(argument.c_str(), "-mod=", 5) == 0 || argument == "-mod") {
            enabledMode = true;  // the child of --re-exec
        }
    }

    const std::wstring modulePath = ModulePath();
    if (modulePath.empty()) {
        std::printf("FAIL cannot determine harness path\n");
        return 2;
    }

    const std::wstring directory = DirName(modulePath);
    const std::wstring coreDirectory = directory + L"\\modtest\\core\\plugins";
    const std::wstring fakeUser = directory + L"\\modtest\\fakeuser";
    const std::wstring modDirectory = fakeUser + L"\\mod";

    const std::wstring settingsUser = directory + L"\\modtest\\settingsuser";
    const std::wstring settingsModDirectory = directory + L"\\modtest\\settingsmods\\mod";

    const std::wstring missingModDirectory = directory + L"\\modtest\\missing-mod-dir";
    const std::wstring dupModDirectory = directory + L"\\modtest\\dupmods\\mod";
    const std::wstring activeModDirectory =
        settingsMode ? settingsModDirectory
                     : (missingDir ? missingModDirectory
                                   : (duplicateCore ? dupModDirectory : modDirectory));
    SetEnvironmentVariableW(L"CK2SE_MOD_DIR", activeModDirectory.c_str());

    g_publishedUserDirectory = settingsMode ? settingsUser : fakeUser;
    CreateDirectoryW(g_publishedUserDirectory.c_str(), nullptr);
    CreateDirectoryW(settingsUser.c_str(), nullptr);
    ck2se::SetGameUserDirectoryProvider(&PublishedUserDirectory);

    if (settingsMode) {
        std::string settingsText;
        if (!SettingsTextFor(settingsCase, settingsText)) {
            std::printf("FAIL unknown --settings case '%s'\n", settingsCase.c_str());
            return 2;
        }
        const std::wstring settingsPath = settingsUser + L"\\settings.txt";
        if (settingsCase == "missing") {
            DeleteFileW(settingsPath.c_str());
        } else if (!WriteBytes(settingsPath, settingsText)) {
            std::printf("FAIL could not write settings.txt in %ls\n", settingsUser.c_str());
            return 2;
        }
    }

    if (reExec) {
        SetEnvironmentVariableW(L"CK2SE_MODS", nullptr);
        const std::wstring childLogUser = directory + L"\\modtest\\loguser_reexec";
        for (const auto& [label, childArgument] :
             {std::pair{"-mod=mod/GoodMod.mod", L"-mod=mod/GoodMod.mod"},
              std::pair{"-mod GoodMod (CK2's own form)", L"-mod GoodMod"}}) {
            std::printf("scenario:    re-exec with %s on the child's command line\n", label);
            std::fflush(stdout);

            const std::vector<std::wstring> logsBefore = ListCoreLogNames(childLogUser);
            const DWORD code = RunChild(modulePath, childArgument, childLogUser);
            Check(code == 0, "the re-executed child passed every check");

            const std::wstring childLogPath = FindNewCoreLog(childLogUser, logsBefore);
            Check(childLogPath.find(L"ck2se\\logs\\CK2SE-") != std::wstring::npos,
                  "the child wrote its own dated log under ck2se\\logs");
            const std::string childLog = ReadFile(childLogPath);
            Check(Contains(childLog,
                           "plugins: enabled set from the command line (-mod): 1 named, 1 matched a "
                           ".mod descriptor"),
                  "the child took the enabled set from its command line, not from the environment");
            Check(Contains(childLog, "plugins: 1 core, 1 from 1 mod(s)"),
                  "the child loaded only the enabled mod");
            Check(Contains(childLog, "plugin 'ModFixture' (mod 'Good Mod'): Load returned true"),
                  "the enabled mod's plugin loaded in the child");
            Check(!Contains(childLog, "(mod 'Dup A'): loading"),
                  "a mod the command line does not name was not loaded");
        }

        std::printf("\n%d/%d checks passed\n", g_checks - g_failures, g_checks);
        if (g_failures == 0) return 0;
        std::printf("\n--- core log ---\n%s\n",
                    ReadFile(NewestCoreLog(childLogUser)).c_str());
        return 1;
    }

    const bool fromEnvironment = enabledFromEnvironment;
    if (settingsMode && settingsCase == "precedence") {
        SetEnvironmentVariableW(L"CK2SE_MODS", L"mod/Settings Off.mod");
    } else if (fromEnvironment) {
        SetEnvironmentVariableW(L"CK2SE_MODS",
                                missingMod ? L"mod/NotInstalled.mod" : L"mod/GoodMod.mod");
    } else {
        SetEnvironmentVariableW(L"CK2SE_MODS", nullptr);
    }

    std::printf("scenario:    %s\n",
                settingsMode && settingsCase == "precedence"
                    ? "CK2SE_MODS wins over a settings.txt list"
                : settingsMode ? "enabled set from settings.txt last_mods="
                : twoPhase     ? "two-phase core-before-wait ordering"
                : !enabledMode ? "every descriptor"
                : missingMod   ? "enabled mod that is not installed"
                : fromEnvironment ? "enabled mods from CK2SE_MODS"
                                  : "enabled mods from the command line (-mod)");
    std::printf("core:        %ls\n", coreDirectory.c_str());
    std::printf("mod folder:  %ls\n", activeModDirectory.c_str());
    if (settingsMode) {
        std::printf("settings:    %ls (case %s)\n", settingsUser.c_str(), settingsCase.c_str());
    }
    std::fflush(stdout);

    const std::wstring logUserDirectory = LogUserDirectoryForArgs(argc, argv, directory);
    const std::vector<std::wstring> logsBeforeOpen = ListCoreLogNames(logUserDirectory);
    if (!ck2se::LogOpen(logUserDirectory.c_str(), nullptr)) {
        std::printf("FAIL could not open the core log under %ls\n", logUserDirectory.c_str());
        return 2;
    }
    const std::wstring coreLogPath = FindNewCoreLog(logUserDirectory, logsBeforeOpen);
    if (coreLogPath.find(L"ck2se\\logs\\CK2SE-") == std::wstring::npos) {
        std::printf("FAIL the core log is not a dated file under ck2se\\logs: %ls\n",
                    coreLogPath.c_str());
        return 2;
    }

    ck2se::hook_set_address_resolver(
        +[](std::uint64_t id, void*) noexcept -> std::uintptr_t {
            if (id != kHookFailId) return 0;
            return reinterpret_cast<std::uintptr_t>(&Ck2seTestTargetFunction);
        },
        nullptr);

    HANDLE settingsLock = INVALID_HANDLE_VALUE;
    if (settingsMode && settingsCase == "locked") {
        const std::wstring settingsPath = settingsUser + L"\\settings.txt";
        settingsLock = CreateFileW(settingsPath.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING,
                                   FILE_ATTRIBUTE_NORMAL, nullptr);
        if (settingsLock == INVALID_HANDLE_VALUE) {
            std::printf("FAIL could not lock settings.txt (win32 %lu)\n",
                        static_cast<unsigned long>(GetLastError()));
            return 2;
        }
    }

    ck2se::PluginLoadSummary summary;
    std::string afterCore;
    if (twoPhase) {
        const ck2se::PluginLoadSummary core =
            ck2se::LoadCorePlugins(coreDirectory.c_str());
        afterCore = ReadFile(coreLogPath);
        ck2se::LogWrite(ck2se::LogLevel::Info,
                        "harness: two-phase wait point (a real run waits for the user "
                        "directory here)");
        const ck2se::PluginLoadSummary mod =
            ck2se::LoadModPlugins(coreDirectory.c_str(), core);
        summary.candidates = core.candidates + mod.candidates;
        summary.loaded = core.loaded + mod.loaded;
        summary.rejected = core.rejected + mod.rejected;
    } else {
        summary = ck2se::LoadAllPlugins(coreDirectory.c_str());
    }

    if (settingsLock != INVALID_HANDLE_VALUE) CloseHandle(settingsLock);

    const std::string coreLog = ReadFile(coreLogPath);
    const std::string goodLog = ReadFile(modDirectory + L"\\GoodMod\\ck2se\\plugins\\abi_fixture.log");
    if (coreLog.empty()) {
        std::printf("FAIL the core log is empty\n");
        return 2;
    }

    if (duplicateCore) {
        std::printf("\n--- a mod ships a copy of a core plugin's name ---\n");
        Check(summary.candidates == 2, "2 candidates: the core fixture and the mod's copy");
        Check(summary.loaded == 1, "only the core copy loads");
        Check(summary.rejected == 1, "the mod copy is refused");
        Check(Contains(coreLog, "plugin 'AbiFixture': Load returned true"),
              "the core plugin loaded");
        Check(Contains(coreLog,
                       "plugin 'AbiFixture' (mod 'Dup Core Mod'): rejected - a core plugin with "
                       "this name is already loaded - mod copy refused"),
              "the mod copy is refused naming the already-loaded core plugin");
        Check(Contains(coreLog, "plugin 'zabi_fixture' (mod 'Dup Core Mod'): loading") &&
                  !Contains(coreLog, "plugin 'AbiFixture' (mod 'Dup Core Mod'): Load returned true"),
              "the mod copy is rejected before Load runs");
    } else if (settingsMode) {
    } else if (missingDir) {
        std::printf("\n--- CK2SE_MOD_DIR points at a missing directory ---\n");
        Check(summary.candidates == 1, "1 candidate: only the core fixture");
        Check(summary.loaded == 1, "the core plugin still loads");
        Check(summary.rejected == 0, "nothing was rejected");
        Check(Contains(coreLog, "CK2SE_MOD_DIR points at") &&
                  Contains(coreLog, "does not exist - no mod plugins"),
              "one warning names the override and the missing directory");
        Check(Contains(coreLog, "plugins: 1 core, no mod plugins found"),
              "the summary still reports the core plugin");
    } else if (!enabledMode) {
        std::printf("\n--- counts ---\n");
        Check(summary.candidates == 9, "9 candidates: 1 core + 8 mod DLLs");
        Check(summary.loaded == 7, "7 plugins loaded: the core fixture and 6 mod fixtures");
        Check(summary.rejected == 2, "2 mod plugins rejected (the non-PE file, the hook failure)");

        std::printf("\n--- a mod ships a plugin ---\n");
        Check(Contains(coreLog, "plugin 'ModFixture' (mod 'Good Mod'): Load returned true"),
              "a mod plugin loads and the line names the mod");
        Check(!goodLog.empty(), "the mod's own abi_fixture.log exists next to its DLL");
        Check(goodLog.size() > 0 && Contains(goodLog, "PostLoad received"),
              "the mod plugin ran: it received PostLoad");
        Check(Contains(coreLog, "plugin 'ModFixture' (mod 'Good Mod'): abi fixture is alive"),
              "a line a mod plugin writes through the Logging interface names its mod");
        Check(Contains(coreLog, "plugins: 1 core, 6 from 6 mod(s)"),
              "summary line counts core and mod plugins, and the mods");

        std::printf("\n--- descriptor parsing ---\n");
        Check(Contains(coreLog, "(mod 'Edge Last'): Load returned true"),
              "a BOM/CRLF/comment descriptor loads, with the last name winning");
        Check(!Contains(coreLog, "Edge Wrong"), "the overwritten name is not used");
        Check(Contains(coreLog, "(mod 'Abs Mod'): Load returned true"),
              "an absolute `path` resolves");
        Check(Contains(coreLog, "(mod 'Path Mod'): Load returned true"),
              "a `path` containing .. normalises");
        Check(Contains(coreLog, "Empty.mod has no path - skipped"),
              "a 0-byte descriptor is a warning, not a crash");

        std::printf("\n--- negative cases ---\n");
        Check(Contains(coreLog,
                       "plugin 'broken-notadll' (mod 'Bad DLL Mod'): rejected - LoadLibraryExW "
                       "failed (win32 193)"),
              "a non-PE .dll in a mod keeps the rejection line and names the mod");
        Check(Contains(coreLog, "mod 'Missing Path Mod': directory") &&
                  Contains(coreLog, "does not exist - skipped"),
              "a descriptor whose path does not exist is a warning");
        Check(Contains(coreLog, "(mod 'Dup B'): Load returned true"),
              "the other mods still load after that warning");
        Check(Contains(coreLog, "mod 'No Path Mod': descriptor has no path - skipped"),
              "a descriptor with no path is a warning, not a crash");
        Check(Contains(coreLog, "plugin 'BrokenHookThenFail' (mod 'Hook Fail Mod'): hook id") &&
                  Contains(coreLog, "removed because the plugin did not load"),
              "a hook removed from a rejected mod plugin still names the plugin and its mod");
        Check(Contains(coreLog, "Oversized.mod is larger than 1048576 byte(s) - skipped"),
              "a descriptor over 1 MiB is refused by size");
        Check(!Contains(coreLog, "Oversized')"),
              "the oversized descriptor is never parsed");
        Check(!Contains(coreLog, "No CK2SE Folder"),
              "a mod with no ck2se folder is silently skipped");
        Check(!Contains(coreLog, "UnpackedMod"),
              "an unpacked mod folder with no descriptor is not scanned");

        std::printf("\n--- same file name, different mods ---\n");
        Check(Contains(coreLog, "(mod 'Dup A'): Load returned true") &&
                  Contains(coreLog, "(mod 'Dup B'): Load returned true"),
              "two mods shipping zmod_fixture.dll both load: dedupe is by full path");
        Check(Contains(coreLog, "plugins: mod 'Zalias':") &&
                  Contains(coreLog, "already discovered via mod 'Good Mod' - skipped"),
              "the duplicate line names the owner and the mod that was skipped");
        Check(!Contains(coreLog, "(mod 'Zalias'): Load returned true"),
              "the duplicate descriptor does not load the plugin a second time");

        std::printf("\n--- order ---\n");
        Check(Contains(coreLog,
                       "plugins: no enabled mod set (CK2SE_MODS, -mod, settings.txt last_mods=) - "
                       "loading mod plugins from every .mod descriptor"),
              "with no launch-time enabled set, the decision to scan every descriptor is logged "
              "once");
        Check(Before(coreLog, "plugin 'zabi_fixture': loading", "(mod 'Abs Mod'): loading"),
              "core plugins load before any mod plugin");
        Check(Before(coreLog, "(mod 'Abs Mod'): loading", "(mod 'Bad DLL Mod'): loading") &&
                  Before(coreLog, "(mod 'Bad DLL Mod'): loading", "(mod 'Dup A'): loading") &&
                  Before(coreLog, "(mod 'Dup A'): loading", "(mod 'Dup B'): loading") &&
                  Before(coreLog, "(mod 'Dup B'): loading", "(mod 'Edge Last'): loading") &&
                  Before(coreLog, "(mod 'Edge Last'): loading", "(mod 'Good Mod'): loading") &&
                  Before(coreLog, "(mod 'Good Mod'): loading", "(mod 'Hook Fail Mod'): loading") &&
                  Before(coreLog, "(mod 'Hook Fail Mod'): loading", "(mod 'Path Mod'): loading"),
              "mods load in case-insensitive folder-name order");

        if (twoPhase) {
            std::printf("\n--- two-phase order ---\n");
            Check(!Contains(afterCore, "user directory:") &&
                      !Contains(afterCore, "mod directory:"),
                  "core phase resolves no user or mod directory, so it cannot wait for the game");
            Check(Contains(afterCore, "plugins: core phase complete:"),
                  "the log marks the core phase complete before the wait point");
            Check(Before(coreLog, "plugin 'zabi_fixture': loading", "harness: two-phase wait point"),
                  "the core plugin loaded, and installed its hooks, before the wait point");
            Check(Before(coreLog, "harness: two-phase wait point", "(mod 'Abs Mod'): loading"),
                  "mod plugins loaded only after the wait point");
        }
    } else if (missingMod) {
        std::printf("\n--- enabled mod that is not installed ---\n");
        Check(summary.candidates == 1, "1 candidate: only the core fixture");
        Check(summary.loaded == 1, "only the core plugin loaded");
        Check(Contains(coreLog, "plugins: 0 of 1 enabled mod(s) matched a .mod descriptor in") &&
                  Contains(coreLog, "- no mod plugins"),
              "the log says no requested mod matched, with the matched-vs-requested counts");
        Check(Contains(coreLog, "plugins: 1 core, no mod plugins found"),
              "summary line uses the no-mod-plugins form");
        Check(!Contains(coreLog, "(mod '"), "no mod plugin was scanned");
    } else {
        std::printf("\n--- enabled mods only ---\n");
        Check(summary.candidates == 2, "2 candidates: the core fixture and the one enabled mod");
        Check(summary.loaded == 2, "2 plugins loaded: the core fixture and the enabled mod's");
        Check(summary.rejected == 0, "nothing else was even considered");
        Check(Contains(coreLog,
                       fromEnvironment
                           ? "plugins: enabled set from CK2SE_MODS: 1 named, 1 matched a .mod "
                             "descriptor"
                           : "plugins: enabled set from the command line (-mod): 1 named, 1 "
                             "matched a .mod descriptor"),
              "the enabled set is stated in the log with its real source");
        Check(Contains(coreLog, "plugin 'ModFixture' (mod 'Good Mod'): Load returned true"),
              "the enabled mod's plugin loads");
        Check(!Contains(coreLog, "(mod 'Dup A'): loading") &&
                  !Contains(coreLog, "(mod 'Edge Last'): loading"),
              "mods that are not enabled never load");
        Check(Contains(coreLog,
                       fromEnvironment
                           ? "plugins: mod 'Dup A': not enabled (CK2SE_MODS does not list it) - "
                             "its plugins were skipped"
                           : "plugins: mod 'Dup A': not enabled (the command line (-mod) does not "
                             "list it) - its plugins were skipped"),
              "a mod left out of the enabled set is named, with the source, when it is skipped");
        Check(Contains(coreLog, "plugins: 1 core, 1 from 1 mod(s)"),
              "summary line counts only the enabled mod");
    }

    if (settingsMode) {
        const char* kEnabledLine = "plugins: enabled set from settings.txt last_mods=";
        const char* kNotEnabled =
            "not enabled (settings.txt last_mods= does not list it) - its plugins were skipped";

        if (settingsCase == "list") {
            std::printf("\n--- settings.txt: the launcher's list ---\n");
            Check(summary.candidates == 4, "4 candidates: the core fixture and 3 enabled mods");
            Check(summary.loaded == 4, "all 3 enabled mods' plugins load");
            Check(summary.rejected == 0, "nothing was rejected");
            Check(Contains(coreLog,
                           "plugins: enabled set from settings.txt last_mods=: 5 named, 3 matched "
                           "a .mod descriptor"),
                  "the log names settings.txt as the source and both counts");
            Check(Contains(coreLog, "(mod 'Settings Good'): Load returned true"),
                  "a plain quoted entry enables its mod");
            Check(Contains(coreLog, "(mod 'Spaced Settings'): Load returned true"),
                  "a quoted path containing spaces enables its mod");
            Check(Contains(coreLog, "(mod 'Double Settings'): Load returned true"),
                  "an entry ending .mod.mod matches its .mod.mod descriptor");
            Check(Contains(coreLog, "plugins: mod '") && Contains(coreLog, kNotEnabled),
                  "a mod the list omits is reported as not enabled, naming the mod");
            Check(CountOf(coreLog, "not enabled (") == 1,
                  "two disabled descriptors naming one folder produce one skip line");
            Check(!Contains(coreLog, "(mod 'Disabled Settings'): loading"),
                  "the omitted mod's plugin is never loaded");
            Check(!Contains(coreLog, "Gone"),
                  "an entry whose descriptor is not installed is silent (the counts show it)");
            Check(Contains(coreLog, "plugins: 1 core, 3 from 3 mod(s)"),
                  "the summary counts only the enabled mods");
        } else if (settingsCase == "empty") {
            std::printf("\n--- settings.txt: the key names no mods ---\n");
            Check(summary.candidates == 1, "1 candidate: only the core fixture");
            Check(summary.loaded == 1, "no mod plugin loaded");
            Check(Contains(coreLog,
                           "plugins: enabled set from settings.txt last_mods=: 0 named, 0 matched "
                           "a .mod descriptor"),
                  "an empty list is a known empty set, not a reason to scan everything");
            Check(Contains(coreLog, "plugins: mod '") && CountOf(coreLog, kNotEnabled) == 4,
                  "every plugin-shipping mod is named once, even when nothing is enabled");
            Check(Contains(coreLog,
                           "plugins: the enabled set (settings.txt last_mods=) names no mods - no "
                           "mod plugins"),
                  "the empty set is described as empty, not as 0 of 0 matched");
            Check(!Contains(coreLog, "0 of 0 enabled mod(s)"),
                  "the misleading 0-of-0 wording is gone");
        } else if (settingsCase == "missing") {
            std::printf("\n--- settings.txt: no file at all ---\n");
            Check(summary.candidates == 5, "5 candidates: the core fixture and 4 mods");
            Check(summary.loaded == 5, "no file states a set: every mod is scanned");
            Check(!Contains(coreLog, "cannot read"), "a missing file is not reported as unreadable");
            Check(Contains(coreLog,
                           "plugins: no enabled mod set (CK2SE_MODS, -mod, settings.txt "
                           "last_mods=) - loading mod plugins from every .mod descriptor"),
                  "the absence is stated once, as absence");
        } else if (settingsCase == "locked") {
            std::printf("\n--- settings.txt: present but locked ---\n");
            Check(summary.candidates == 5, "5 candidates: the core fixture and 4 mods");
            Check(summary.loaded == 5, "an unreadable file falls back to every mod");
            Check(Contains(coreLog, "plugins: cannot read ") &&
                      Contains(coreLog, "settingsuser\\settings.txt (win32 32) - the enabled mod "
                                        "set is unknown"),
                  "a warning names the file and the win32 sharing violation");
            Check(!Contains(coreLog, "no enabled mod set (CK2SE_MODS"),
                  "an unreadable file is not reported as 'no set stated'");
            Check(Contains(coreLog,
                           "plugins: enabled set unknown - loading mod plugins from every .mod "
                           "descriptor (a disabled mod's plugin may load)"),
                  "the consequence of the unknown set is stated, so the fallback is not silent");
        } else if (settingsCase == "precedence") {
            std::printf("\n--- CK2SE_MODS wins over a settings.txt list ---\n");
            Check(summary.candidates == 2, "2 candidates: the core fixture and the env's mod only");
            Check(summary.loaded == 2, "the mod named by CK2SE_MODS loaded, the listed ones did not");
            Check(Contains(coreLog,
                           "plugins: enabled set from CK2SE_MODS: 1 named, 1 matched a .mod "
                           "descriptor"),
                  "the log names CK2SE_MODS, not settings.txt, as the source that won");
            Check(!Contains(coreLog, kEnabledLine),
                  "settings.txt is never consulted once a higher-priority source states a set");
            Check(Contains(coreLog, "(mod 'Disabled Settings'): Load returned true"),
                  "the mod CK2SE_MODS names is the one that loaded");
            Check(!Contains(coreLog, "(mod 'Settings Good'): loading"),
                  "a mod that only settings.txt lists never loads");
            Check(CountOf(coreLog, "not enabled (CK2SE_MODS does not list it)") == 3,
                  "the three settings.txt mods are reported against the winning source");
        } else if (settingsCase == "shapes") {
            std::printf("\n--- settings.txt: case and separator differences ---\n");
            Check(summary.candidates == 3, "3 candidates: the core fixture and 2 mods");
            Check(summary.loaded == 3, "both entries matched despite case and backslashes");
            Check(Contains(coreLog,
                           "plugins: enabled set from settings.txt last_mods=: 2 named, 2 matched "
                           "a .mod descriptor"),
                  "the counts say both entries reached a descriptor");
            Check(Contains(coreLog, "(mod 'Settings Good'): Load returned true"),
                  "an uppercase entry with backslashes matches its descriptor");
            Check(Contains(coreLog, "(mod 'Spaced Settings'): Load returned true"),
                  "a lowercase, backslash, space-containing entry matches its descriptor");
            Check(CountOf(coreLog, kNotEnabled) == 2,
                  "the two mod folders left out are reported; the shared-folder pair once");
        } else if (settingsCase == "nokey") {
            std::printf("\n--- settings.txt: no last_mods key ---\n");
            Check(summary.candidates == 5, "5 candidates: the core fixture and 4 mods");
            Check(summary.loaded == 5, "a settings file without the key falls back to every mod");
            Check(Contains(coreLog,
                           "plugins: no enabled mod set (CK2SE_MODS, -mod, settings.txt "
                           "last_mods=) - loading mod plugins from every .mod descriptor"),
                  "the fallback is logged once");
            Check(!Contains(coreLog, kEnabledLine),
                  "no enabled set is claimed when the file does not state one");
        } else if (settingsCase == "malformed") {
            std::printf("\n--- settings.txt: malformed ---\n");
            Check(summary.candidates == 3, "3 candidates: the core fixture and 2 listed mods");
            Check(summary.loaded == 3, "the entries inside the block still apply");
            Check(Contains(coreLog,
                           "plugins: enabled set from settings.txt last_mods=: 2 named, 2 matched "
                           "a .mod descriptor"),
                  "stray braces and an unterminated quote around the block change nothing");
            Check(Contains(coreLog, "(mod 'Disabled Settings'): Load returned true"),
                  "the second listed mod loads");
            Check(!Contains(coreLog, "mod 'Duplicate Folder Settings': not enabled") &&
                  CountOf(coreLog, "not enabled (") == 2,
                  "the shared-folder descriptor is silent; the 2 other disabled mods are named");
            Check(!Contains(coreLog, "stray"),
                  "text outside the block is not mistaken for mod names");
        } else if (settingsCase == "huge") {
            std::printf("\n--- settings.txt: over the size cap ---\n");
            Check(summary.candidates == 5, "5 candidates: the core fixture and 4 mods");
            Check(summary.loaded == 5, "an oversized settings.txt falls back to every mod");
            Check(Contains(coreLog,
                           "is larger than 1048576 byte(s) - the enabled mod set is unknown"),
                  "the refusal names the size cap instead of parsing a huge file");
            Check(Contains(coreLog, "plugins: enabled set unknown - loading mod plugins from every"),
                  "a refused file is unknown, and the consequence is stated");
        }
    }

    std::printf("\n%d/%d checks passed\n", g_checks - g_failures, g_checks);
    std::printf("core log: %ls\n", coreLogPath.c_str());

    if (g_failures == 0) return 0;

    std::printf("\n--- core log ---\n%s\n", coreLog.c_str());
    return 1;
}
