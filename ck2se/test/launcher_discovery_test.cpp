#include "../loader/game_discovery.h"

#include <cstdio>
#include <initializer_list>
#include <string>
#include <vector>

namespace {

int g_checks = 0;
int g_failures = 0;

using ck2se::launcher::DiscoveryContext;
using ck2se::launcher::GameCandidateInSteamLibrary;
using ck2se::launcher::GamePathOrigin;
using ck2se::launcher::GamePathResolution;
using ck2se::launcher::JoinWinPath;
using ck2se::launcher::LogDirectoryForUserDir;
using ck2se::launcher::ParentWinDir;
using ck2se::launcher::ParseSteamLibraryFoldersVdf;
using ck2se::launcher::ParseUserDirFileText;
using ck2se::launcher::PathDirName;
using ck2se::launcher::ReadConfigGameExe;
using ck2se::launcher::ResolveGamePath;
using ck2se::launcher::ResolveWinPathAgainst;
using ck2se::launcher::UserDirFromTokens;
using ck2se::launcher::SetConfigGameExe;
using ck2se::launcher::StripUtf8Bom;
using ck2se::launcher::Utf8FromWide;
using ck2se::launcher::WideFromUtf8;

void Check(bool condition, const char* description) {
    ++g_checks;
    if (condition) {
        std::printf("PASS %s\n", description);
    } else {
        ++g_failures;
        std::printf("FAIL %s\n", description);
    }
}

std::wstring Join(const std::wstring& dir, const wchar_t* name) {
    return JoinWinPath(dir, name);
}

struct ExistsSet {
    std::vector<std::wstring> paths;

    bool operator()(const std::wstring& path) const {
        for (const std::wstring& item : paths) {
            if (_wcsicmp(item.c_str(), path.c_str()) == 0) return true;
        }
        return false;
    }
};

ExistsSet Files(std::initializer_list<const wchar_t*> items) {
    ExistsSet set;
    for (const wchar_t* item : items) set.paths.emplace_back(item);
    return set;
}

DiscoveryContext Base(const wchar_t* launcher, const ExistsSet& files) {
    DiscoveryContext context;
    context.launcherPath = launcher;
    context.fileExists = files;
    context.isDirectory = [](const std::wstring& path) {
        return path == L"C:\\Install\\CK2";
    };
    return context;
}

void TestResolutionOrder() {
    const wchar_t* launcher = L"C:\\Install\\CK2\\ck2se\\CK2SE.exe";
    const wchar_t* dropIn = L"C:\\Install\\CK2\\ck2se\\CK2game.exe";
    const wchar_t* parentGame = L"C:\\Install\\CK2\\CK2game.exe";
    const wchar_t* remembered = L"C:\\Remembered\\Crusader Kings II\\CK2game.exe";
    const wchar_t* steamGame =
        L"E:\\Games\\SteamLibrary\\steamapps\\common\\Crusader Kings II\\CK2game.exe";
    const wchar_t* explicitGame = L"C:\\Explicit\\CK2game.exe";

    {
        ExistsSet all = Files({launcher, dropIn, parentGame, remembered, steamGame, explicitGame});
        DiscoveryContext context = Base(launcher, all);
        context.rememberedPath = remembered;
        context.steamLibraries = {L"E:\\Games\\SteamLibrary"};
        context.explicitPath = explicitGame;
        context.allowPrompt = true;
        context.prompt = []() { return std::wstring(L"C:\\Picked\\CK2game.exe"); };
        const GamePathResolution result = ResolveGamePath(context);
        Check(result.origin == GamePathOrigin::Explicit && result.path == explicitGame,
              "--game overrides remembered, drop-in, Steam and the picker");
    }

    {
        ExistsSet files = Files({launcher, dropIn, parentGame, remembered, steamGame});
        DiscoveryContext context = Base(launcher, files);
        context.rememberedPath = remembered;
        context.steamLibraries = {L"E:\\Games\\SteamLibrary"};
        context.allowPrompt = true;
        context.prompt = []() { return std::wstring(L"C:\\Picked\\CK2game.exe"); };
        const GamePathResolution result = ResolveGamePath(context);
        Check(result.origin == GamePathOrigin::Remembered && result.path == remembered,
              "remembered choice wins over drop-in and Steam");
    }

    {
        ExistsSet files = Files({launcher, dropIn, parentGame, steamGame});
        DiscoveryContext context = Base(launcher, files);
        context.rememberedPath = L"C:\\Gone\\CK2game.exe";
        context.steamLibraries = {L"E:\\Games\\SteamLibrary"};
        const GamePathResolution result = ResolveGamePath(context);
        Check(result.origin == GamePathOrigin::LauncherFolder && result.path == dropIn,
              "a stale remembered path falls through to the launcher folder");
    }

    {
        ExistsSet files = Files({launcher, dropIn, parentGame});
        DiscoveryContext context = Base(launcher, files);
        const GamePathResolution result = ResolveGamePath(context);
        Check(result.origin == GamePathOrigin::LauncherFolder && result.path == dropIn,
              "CK2game.exe next to CK2SE.exe is the first drop-in location");
    }

    {
        ExistsSet files = Files({launcher, parentGame});
        DiscoveryContext context = Base(launcher, files);
        const GamePathResolution result = ResolveGamePath(context);
        Check(result.origin == GamePathOrigin::ParentFolder && result.path == parentGame,
              "CK2game.exe in the launcher's parent folder is the subfolder drop-in");
    }

    {
        ExistsSet files = Files({launcher, parentGame, steamGame});
        DiscoveryContext context = Base(launcher, files);
        context.steamLibraries = {L"C:\\Steam", L"E:\\Games\\SteamLibrary"};
        const GamePathResolution result = ResolveGamePath(context);
        Check(result.origin == GamePathOrigin::ParentFolder && result.path == parentGame,
              "a drop-in parent folder wins over a Steam library");
    }

    {
        ExistsSet files = Files({launcher, steamGame});
        DiscoveryContext context = Base(launcher, files);
        context.steamLibraries = {L"C:\\Steam", L"E:\\Games\\SteamLibrary"};
        const GamePathResolution result = ResolveGamePath(context);
        Check(result.origin == GamePathOrigin::SteamLibrary && result.path == steamGame,
              "a Steam library candidate resolves Crusader Kings II on another drive");
    }

    {
        ExistsSet files = Files({launcher});
        DiscoveryContext context = Base(launcher, files);
        context.allowPrompt = true;
        int promptCalls = 0;
        context.prompt = [&promptCalls]() {
            ++promptCalls;
            return std::wstring(L"C:\\Picked\\CK2game.exe");
        };
        context.fileExists = [](const std::wstring& path) {
            return _wcsicmp(path.c_str(), L"C:\\Picked\\CK2game.exe") == 0;
        };
        const GamePathResolution result = ResolveGamePath(context);
        Check(result.origin == GamePathOrigin::FilePicker &&
                  result.path == L"C:\\Picked\\CK2game.exe",
              "the picker is the last resort and its choice is returned");
        Check(result.promptAttempted && promptCalls == 1,
              "the picker is called once when discovery reaches it");
    }

    {
        ExistsSet files = Files({launcher});
        DiscoveryContext context = Base(launcher, files);
        context.allowPrompt = false;
        int promptCalls = 0;
        context.prompt = [&promptCalls]() {
            ++promptCalls;
            return std::wstring(L"C:\\Picked\\CK2game.exe");
        };
        const GamePathResolution result = ResolveGamePath(context);
        Check(result.origin == GamePathOrigin::None && result.path.empty(),
              "without prompt permission an undiscovered game resolves to none");
        Check(!result.promptAttempted && promptCalls == 0,
              "the picker is never called when --dry-run or --no-messagebox forbids it");
    }

    {
        ExistsSet files = Files({launcher});
        DiscoveryContext context = Base(launcher, files);
        context.allowPrompt = true;
        context.prompt = []() { return std::wstring(L"C:\\Picked\\CK2game.exe"); };
        const GamePathResolution result = ResolveGamePath(context);
        Check(result.origin == GamePathOrigin::None && result.promptAttempted,
              "a cancelled or missing picker choice resolves to none");
    }

    {
        ExistsSet files = Files({launcher});
        DiscoveryContext context = Base(launcher, files);
        context.explicitPath = L"C:\\Install\\CK2";
        const GamePathResolution result = ResolveGamePath(context);
        Check(result.origin == GamePathOrigin::Explicit &&
                  result.path == L"C:\\Install\\CK2\\CK2game.exe",
              "an explicit directory gains CK2game.exe");
    }

    {
        ExistsSet files = Files({launcher});
        DiscoveryContext context = Base(launcher, files);
        context.explicitPath = L"C:\\Missing\\CK2game.exe";
        const GamePathResolution result = ResolveGamePath(context);
        Check(result.origin == GamePathOrigin::Explicit &&
                  result.path == L"C:\\Missing\\CK2game.exe",
              "a missing explicit path stays explicit so the launcher reports it");
    }
}

void TestSteamParsing() {
    const std::wstring modern =
        L"\"libraryfolders\"\n"
        L"{\n"
        L"\t\"0\"\n"
        L"\t{\n"
        L"\t\t\"path\"\t\t\"C:\\\\Program Files (x86)\\\\Steam\"\n"
        L"\t\t\"label\"\t\t\"\"\n"
        L"\t\t\"apps\"\n"
        L"\t\t{\n"
        L"\t\t\t\"203770\"\t\t\"12345\"\n"
        L"\t\t\t\"228980\"\t\t\"67890\"\n"
        L"\t\t}\n"
        L"\t}\n"
        L"\t\"1\"\n"
        L"\t{\n"
        L"\t\t\"path\"\t\t\"E:\\\\Games\\\\SteamLibrary\"\n"
        L"\t\t\"apps\"\n"
        L"\t\t{\n"
        L"\t\t\t\"203770\"\t\t\"12345\"\n"
        L"\t\t}\n"
        L"\t}\n"
        L"}\n";
    const std::vector<std::wstring> modernLibraries = ParseSteamLibraryFoldersVdf(modern);
    Check(modernLibraries.size() == 2, "modern vdf parses two library folders");
    Check(modernLibraries.size() == 2 &&
              modernLibraries[0] == L"C:\\Program Files (x86)\\Steam" &&
              modernLibraries[1] == L"E:\\Games\\SteamLibrary",
          "modern vdf keeps library roots and ignores app ids");

    const std::wstring legacy =
        L"\"LibraryFolders\"\n"
        L"{\n"
        L"\t\"TimeNextStatsReport\"\t\"1234567890\"\n"
        L"\t\"ContentStatsID\"\t\t\"-1\"\n"
        L"\t\"1\"\t\"E:\\\\Games\\\\SteamLibrary\"\n"
        L"\t\"2\"\t\"F:\\\\Steam\"\n"
        L"}\n";
    const std::vector<std::wstring> legacyLibraries = ParseSteamLibraryFoldersVdf(legacy);
    Check(legacyLibraries.size() == 2, "legacy vdf parses two library folders");
    Check(legacyLibraries.size() == 2 && legacyLibraries[0] == L"E:\\Games\\SteamLibrary" &&
              legacyLibraries[1] == L"F:\\Steam",
          "legacy numeric library keys are read and non-path keys skipped");

    const std::wstring duplicates =
        L"\"libraryfolders\"\n{\n"
        L"  \"0\" { \"path\" \"E:\\\\Games\\\\SteamLibrary\" }\n"
        L"  \"1\" { \"path\" \"e:\\\\games\\\\steamlibrary\\\\\" }\n"
        L"}\n";
    Check(ParseSteamLibraryFoldersVdf(duplicates).size() == 1,
          "duplicate library roots collapse case-insensitively");

    Check(ParseSteamLibraryFoldersVdf(L"not a vdf {{{").empty(),
          "malformed vdf text yields no libraries");

    Check(GameCandidateInSteamLibrary(L"E:\\Games\\SteamLibrary") ==
              L"E:\\Games\\SteamLibrary\\steamapps\\common\\Crusader Kings II\\CK2game.exe",
          "a Steam library maps to steamapps\\common\\Crusader Kings II\\CK2game.exe");
}

void TestJsonHelpers() {
    const std::string existing =
        "{\n"
        "  \"version\": 1,\n"
        "  \"gameExe\": \"C:\\\\Old\\\\CK2game.exe\",\n"
        "  \"modsRoot\": \"C:\\\\Home\\\\me\\\\mod\"\n"
        "}\n";
    Check(ReadConfigGameExe(existing) == "C:\\Old\\CK2game.exe",
          "gameExe is read from the shared CLI config");
    Check(ReadConfigGameExe("{\"game.exe\": \"D:\\\\Games\\\\CK2game.exe\"}") ==
              "D:\\Games\\CK2game.exe",
          "the game.exe alias is accepted like the CLI does");
    Check(ReadConfigGameExe("{\"modsRoot\": \"C:\\\\mods\"}").empty(),
          "a config without gameExe reads as empty");
    Check(ReadConfigGameExe("").empty(), "empty config text reads as empty");
    Check(ReadConfigGameExe("not json").empty(), "invalid config text reads as empty");

    const std::string withComments =
        "{\n"
        "  // launcher picker saved this\n"
        "  \"gameExe\": \"E:\\\\CK2\\\\CK2game.exe\",\n"
        "  \"modsRoot\": \"C:\\\\mods\",\n"
        "}\n";
    Check(ReadConfigGameExe(withComments) == "E:\\CK2\\CK2game.exe",
          "comments and a trailing comma in the CLI style are accepted");

    const std::string unicodeConfig =
        "{\"gameExe\": \"C:\\\\Games\\\\\\u00e9\\\\CK2game.exe\"}";
    const std::string decoded = ReadConfigGameExe(unicodeConfig);
    Check(WideFromUtf8(decoded).find(L"\\u00e9") == std::wstring::npos &&
              WideFromUtf8(decoded) == L"C:\\Games\\\u00e9\\CK2game.exe",
          "JSON unicode escapes decode to UTF-8");

    const auto replaced = SetConfigGameExe(existing, "E:\\Games\\SteamLibrary\\CK2game.exe");
    Check(replaced.has_value(), "existing config text is updated");
    if (replaced.has_value()) {
        Check(ReadConfigGameExe(*replaced) == "E:\\Games\\SteamLibrary\\CK2game.exe",
              "updated config text reads back the new game path");
        Check(replaced->find("\"modsRoot\": \"C:\\\\Home\\\\me\\\\mod\"") != std::string::npos,
              "updating gameExe leaves other config properties untouched");
        Check(replaced->find("\"version\": 1") != std::string::npos,
              "updating gameExe keeps the version property");
    }

    const auto inserted =
        SetConfigGameExe("{\n  \"version\": 1,\n  \"modsRoot\": \"C:\\\\mods\"\n}\n",
                         "D:\\CK2\\CK2game.exe");
    Check(inserted.has_value(), "config without gameExe is updated");
    if (inserted.has_value()) {
        Check(ReadConfigGameExe(*inserted) == "D:\\CK2\\CK2game.exe",
              "inserted gameExe reads back");
        Check(inserted->find("\"version\": 1") != std::string::npos &&
                  inserted->find("\"modsRoot\": \"C:\\\\mods\"") != std::string::npos,
              "inserting gameExe keeps existing properties");
    }

    const auto insertedWithComment =
        SetConfigGameExe("{\n  \"version\": 1 // keep\n}\n", "D:\\CK2\\CK2game.exe");
    Check(insertedWithComment.has_value() &&
              ReadConfigGameExe(*insertedWithComment) == "D:\\CK2\\CK2game.exe",
          "inserting gameExe before a trailing comment keeps valid JSON");
    const auto insertedOverTrailingComma = SetConfigGameExe(
        "{\n  \"version\": 1,\n}\n", "D:\\CK2\\CK2game.exe");
    Check(insertedOverTrailingComma.has_value() &&
              ReadConfigGameExe(*insertedOverTrailingComma) == "D:\\CK2\\CK2game.exe",
          "inserting gameExe with an existing trailing comma stays valid");

    const auto fresh = SetConfigGameExe("", "C:\\CK2\\CK2game.exe");
    Check(fresh.has_value(), "empty config text produces a fresh config");
    if (fresh.has_value()) {
        Check(ReadConfigGameExe(*fresh) == "C:\\CK2\\CK2game.exe",
              "fresh config holds the chosen game path");
        Check(fresh->find("\"version\": 1") != std::string::npos,
              "fresh config carries the CLI version property");
    }

    Check(!SetConfigGameExe("[1, 2, 3]", "C:\\CK2\\CK2game.exe").has_value(),
          "a non-object config is refused instead of overwritten");
    Check(!SetConfigGameExe("{ invalid", "C:\\CK2\\CK2game.exe").has_value(),
          "malformed config JSON is refused instead of overwritten");

    const std::string quoted = "C:\\Games\\A \"quoted\" \\ CK2game.exe";
    const auto escaped = SetConfigGameExe("", quoted);
    Check(escaped.has_value() && ReadConfigGameExe(*escaped) == quoted,
          "quotes and backslashes in a saved path round-trip through JSON");
}

void TestPathAndTextHelpers() {
    Check(PathDirName(L"C:\\Games\\CK2\\CK2SE.exe") == L"C:\\Games\\CK2",
          "PathDirName returns the containing folder");
    Check(PathDirName(L"C:\\CK2SE.exe") == L"C:\\", "PathDirName keeps a drive root");
    Check(ParentWinDir(L"C:\\Games\\CK2") == L"C:\\Games", "ParentWinDir moves one level up");
    Check(ParentWinDir(L"C:\\Games") == L"C:\\", "ParentWinDir stops at the drive root");
    Check(JoinWinPath(L"C:\\Games\\", L"CK2game.exe") == L"C:\\Games\\CK2game.exe",
          "JoinWinPath does not double a trailing separator");

    const std::wstring path = L"D:\\Games\\Crusader Kings II\\CK2game.exe";
    Check(WideFromUtf8(Utf8FromWide(path)) == path,
          "UTF-8 and UTF-16 conversion round-trip a game path");
    Check(StripUtf8Bom("\xEF\xBB\xBF{}") == "{}", "a UTF-8 BOM is stripped");
    Check(StripUtf8Bom("{}") == "{}", "text without a BOM is unchanged");

    Check(UserDirFromTokens({L"-mod", L"mymod", L"-userdir=C:\\Profiles\\me\\CK2"}) ==
              L"C:\\Profiles\\me\\CK2",
          "-userdir= is read from the forwarded game arguments");
    Check(UserDirFromTokens({L"userdir", L"D:\\Profile"}) == L"D:\\Profile",
          "the bare userdir switch takes the next token");
    Check(UserDirFromTokens({L"-mod", L"mymod"}).empty(),
          "no userdir token yields an empty value");
    Check(ParseUserDirFileText("  \"D:\\Profile\\CK2\"  \r\nignored\n") ==
              L"D:\\Profile\\CK2",
          "userdir.txt first line is trimmed and unquoted");
    Check(ParseUserDirFileText("\xEF\xBB\xBFrelative\\user\r\n") == L"relative\\user",
          "userdir.txt accepts a UTF-8 BOM");
    Check(ResolveWinPathAgainst(L"C:\\Games\\CK2", L"relative\\user").find(
              L"C:\\Games\\CK2\\relative\\user") != std::wstring::npos,
          "a relative user directory resolves against the game folder");
    Check(LogDirectoryForUserDir(L"D:\\CK2 User") ==
              L"D:\\CK2 User\\ck2se\\logs",
          "the core log directory is <user dir>\\ck2se\\logs");
}

}  // namespace

int main() {
    TestResolutionOrder();
    TestSteamParsing();
    TestJsonHelpers();
    TestPathAndTextHelpers();
    std::printf("\n%d/%d checks passed\n", g_checks - g_failures, g_checks);
    return g_failures == 0 ? 0 : 1;
}
