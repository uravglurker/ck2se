#include "host_image.h"
#include "log.h"
#include "user_directory.h"

#include <windows.h>
#include <shlobj.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>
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
        const DWORD length =
            GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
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

std::wstring Join(const std::wstring& directory, const std::wstring& leaf) {
    if (directory.empty()) return leaf;
    if (leaf.empty()) return directory;
    const wchar_t last = directory.back();
    if (last == L'\\' || last == L'/') return directory + leaf;
    return directory + L"\\" + leaf;
}

std::wstring Full(const std::wstring& path) {
    const DWORD needed = GetFullPathNameW(path.c_str(), 0, nullptr, nullptr);
    if (needed == 0) return path;
    std::vector<wchar_t> buffer(needed + 1);
    const DWORD written =
        GetFullPathNameW(path.c_str(), static_cast<DWORD>(buffer.size()), buffer.data(), nullptr);
    if (written == 0 || written >= buffer.size()) return path;
    return std::wstring(buffer.data(), written);
}

std::string ReadFileUtf8(const std::wstring& path) {
    std::ifstream file(path.c_str(), std::ios::binary);
    if (!file) return std::string();
    std::ostringstream contents;
    contents << file.rdbuf();
    return contents.str();
}

std::wstring NewestCoreLog(const std::wstring& userDirectory) {
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path logs = fs::path(userDirectory) / L"ck2se" / L"logs";
    fs::path best;
    fs::file_time_type bestTime{};
    bool found = false;
    for (const auto& entry : fs::directory_iterator(logs, ec)) {
        if (!entry.is_regular_file(ec)) continue;
        const std::wstring name = entry.path().filename().wstring();
        if (name.rfind(L"CK2SE-", 0) != 0 || name.rfind(L"CK2SE-refused-", 0) == 0) continue;
        const fs::file_time_type time = entry.last_write_time(ec);
        if (!found || time >= bestTime) {
            best = entry.path();
            bestTime = time;
            found = true;
        }
    }
    return found ? best.wstring() : std::wstring();
}

bool Contains(const std::string& text, const std::string& needle) {
    return text.find(needle) != std::string::npos;
}

std::size_t Count(const std::string& text, const std::string& needle) {
    std::size_t count = 0;
    for (std::size_t at = text.find(needle); at != std::string::npos;
         at = text.find(needle, at + needle.size())) {
        ++count;
    }
    return count;
}

bool WriteText(const std::wstring& path, const std::string& bytes) {
    std::ofstream file(path.c_str(), std::ios::binary | std::ios::trunc);
    if (!file) return false;
    file.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    return file.good();
}

std::wstring DocumentsUserDirectory() {
    wchar_t documents[MAX_PATH] = {};
    const HRESULT result =
        SHGetFolderPathW(nullptr, CSIDL_PERSONAL, nullptr, SHGFP_TYPE_CURRENT, documents);
    if (FAILED(result) || documents[0] == L'\0') return std::wstring();
    return Full(Join(Join(documents, L"Paradox Interactive"), L"Crusader Kings II"));
}

std::wstring g_gameValue;
std::atomic<bool> g_gamePresent{false};

std::string g_ssoString;
std::string g_heapString;
std::string g_nonPathString;
std::string g_fileString;

struct FakeStringLayout {
    unsigned char inlineBuffer[16];
    std::size_t size;
    std::size_t capacity;
};
FakeStringLayout g_tornSize{};
FakeStringLayout g_oversizedCapacity{};

std::uintptr_t RvaOf(const void* address) {
    const std::uintptr_t base = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    return reinterpret_cast<std::uintptr_t>(address) - base;
}

bool ReadSynthetic(const void* object, bool requireDirectory, std::wstring& out) {
    return ck2se::ReadHostUserDirectoryAtRvaForTests(RvaOf(object), requireDirectory, out);
}

bool FakeGameValue(std::wstring& out) {
    if (!g_gamePresent.load()) return false;
    out = g_gameValue;
    return true;
}

void SetOverride(const wchar_t* value) {
    SetEnvironmentVariableW(L"CK2SE_MOD_DIR", value);
}

void Reset(const std::wstring& gameDirectory, const std::wstring& commandLine = std::wstring()) {
    ck2se::ResetUserDirectoryForTests();
    ck2se::SetUserDirectoryTestGameDirectory(gameDirectory);
    ck2se::SetUserDirectoryTestCommandLine(commandLine);
}

}  // namespace

int main() {
    const std::wstring modulePath = ModulePath();
    if (modulePath.empty()) {
        std::printf("FAIL cannot determine the harness path\n");
        return 2;
    }
    const std::wstring directory = DirName(modulePath);
    if (!ck2se::LogOpen(directory.c_str(), nullptr)) {
        std::printf("FAIL cannot open the core log in %ls\n", directory.c_str());
        return 2;
    }
    const std::wstring logPath = NewestCoreLog(directory);
    Check(logPath.find(L"ck2se\\logs\\CK2SE-") != std::wstring::npos,
          "the core log is a dated file under the user directory's ck2se\\logs");

    ck2se::SetGameUserDirectoryProvider(&FakeGameValue);

    const std::wstring scratch = Join(directory, L"usertest");
    CreateDirectoryW(scratch.c_str(), nullptr);
    const std::wstring fakeGame = Join(scratch, L"game");
    CreateDirectoryW(fakeGame.c_str(), nullptr);
    DeleteFileW(Join(fakeGame, L"userdir.txt").c_str());

    const std::wstring gameValue = Join(scratch, L"Redirected\\CK2User");
    const std::wstring lateValue = Join(scratch, L"LateValue");
    const std::wstring switchValue = Join(scratch, L"FromSwitch\\CK2User");
    const std::wstring overrideValue = Join(scratch, L"FromOverride\\mod");
    const std::wstring missingValue = Join(scratch, L"does-not-exist\\mod");

    CreateDirectoryW(Join(scratch, L"Redirected").c_str(), nullptr);
    CreateDirectoryW(gameValue.c_str(), nullptr);
    CreateDirectoryW(lateValue.c_str(), nullptr);

    const std::string gameSourceLine =
        "user directory: " + ck2se::ToUtf8(gameValue) + " (from the game)";
    const std::string modSourceLine =
        "mod directory: " + ck2se::ToUtf8(Join(gameValue, L"mod")) + " (from the game)";

    SetOverride(nullptr);
    g_gameValue = gameValue;
    g_gamePresent = true;
    Reset(fakeGame, L"");
    {
        const ck2se::UserDirResolution user = ck2se::ResolveUserDirectory();
        Check(user.path == Full(gameValue), "game value: the user directory is the one published");
        Check(user.source == ck2se::UserDirSource::Game, "game value: source is the game");
        const std::string log = ReadFileUtf8(logPath);
        Check(Contains(log, gameSourceLine), "game value: the log names the game as the source");
        Check(Count(log, gameSourceLine) == 1, "game value: the source is logged exactly once");
        (void)ck2se::ResolveUserDirectory();
        Check(Count(ReadFileUtf8(logPath), gameSourceLine) == 1,
              "game value: repeated calls do not repeat the source line");
    }

    g_gamePresent = false;
    SetEnvironmentVariableW(L"USERPROFILE", L"C:\\FakeProfileForUserDirectoryTest");
    Reset(fakeGame, L"");
    {
        const std::wstring expected = DocumentsUserDirectory();
        const ck2se::UserDirResolution user = ck2se::ResolveUserDirectory();
        if (expected.empty()) {
            // A CI runner can have no Documents known folder; the environment assertion is
            // then the unresolved result, not a Documents resolution.
            Check(user.path.empty(), "fallback: no Documents known folder leaves the path empty");
            Check(user.source == ck2se::UserDirSource::None,
                  "fallback: source is none when the Documents known folder is missing");
            const std::string log = ReadFileUtf8(logPath);
            Check(Contains(log, "user directory: could not be resolved"),
                  "fallback: the log says the user directory is unresolved");
        } else {
            Check(!expected.empty(), "fallback: the Documents known folder resolves");
            Check(user.path == expected,
                  "fallback: the user directory is the Documents known folder");
            Check(user.source == ck2se::UserDirSource::Documents,
                  "fallback: source is the Documents known folder");
            Check(user.path.find(L"C:\\FakeProfileForUserDirectoryTest") == std::wstring::npos,
                  "fallback: %USERPROFILE%\\Documents is not used");
            const std::string log = ReadFileUtf8(logPath);
            Check(Contains(log, "(from fallback: the Documents known folder)"),
                  "fallback: the log says the Documents known folder won");
        }
    }

    const std::wstring relativeUser = L"relative\\user";
    Check(WriteText(Join(fakeGame, L"userdir.txt"), "relative\\user\r\n"),
          "userdir.txt: the fixture file is written");
    g_gamePresent = false;
    Reset(fakeGame, L"");
    {
        const ck2se::UserDirResolution user = ck2se::ResolveUserDirectory();
        Check(user.path == Full(Join(fakeGame, relativeUser)),
              "userdir.txt: a relative path resolves against the game directory");
        Check(user.source == ck2se::UserDirSource::UserDirFile,
              "userdir.txt: source is userdir.txt");
        const std::string log = ReadFileUtf8(logPath);
        Check(Contains(log, "(from fallback: userdir.txt next to the game executable)"),
              "userdir.txt: the log names userdir.txt");
    }

    g_gamePresent = false;
    Reset(fakeGame, L"CK2game.exe -userdir=" + switchValue);
    {
        const ck2se::UserDirResolution user = ck2se::ResolveUserDirectory();
        Check(user.path == Full(switchValue), "-userdir: the switch wins over userdir.txt");
        Check(user.source == ck2se::UserDirSource::CommandLine,
              "-userdir: source is the command line");
        const std::string log = ReadFileUtf8(logPath);
        Check(Contains(log, "(from fallback: -userdir on the game command line)"),
              "-userdir: the log names the command line");
    }

    SetOverride(overrideValue.c_str());
    g_gameValue = gameValue;
    g_gamePresent = true;
    Reset(fakeGame, L"");
    {
        const ck2se::UserDirResolution mod = ck2se::ResolveModDirectory();
        Check(mod.path == Full(overrideValue), "override: the mod directory is CK2SE_MOD_DIR");
        Check(mod.source == ck2se::UserDirSource::Override, "override: source is the override");
        const std::string log = ReadFileUtf8(logPath);
        Check(Contains(log, "from CK2SE_MOD_DIR, overrode the game"),
              "override: the log says it overrode the game");
        Check(Count(ReadFileUtf8(logPath), "from CK2SE_MOD_DIR, overrode the game") == 1,
              "override: the override is logged exactly once");
    }

    SetOverride(nullptr);
    g_gameValue = gameValue;
    g_gamePresent = true;
    Reset(fakeGame, L"");
    {
        const ck2se::UserDirResolution mod = ck2se::ResolveModDirectory();
        Check(mod.path == Full(Join(gameValue, L"mod")),
              "no override: the mod directory is <game user dir>\\mod");
        Check(mod.source == ck2se::UserDirSource::Game, "no override: source stays the game");
        const std::string log = ReadFileUtf8(logPath);
        Check(Contains(log, modSourceLine),
              "no override: the mod directory and source are logged");
    }

    g_gameValue = modulePath;
    g_gamePresent = true;
    Reset(fakeGame, L"");
    {
        const ck2se::UserDirResolution user = ck2se::ResolveUserDirectory();
        Check(user.path != Full(modulePath), "not a directory: the published value is not used");
        Check(user.source == ck2se::UserDirSource::UserDirFile,
              "not a directory: the resolver falls back");
        Check(Contains(ReadFileUtf8(logPath), "is not a directory"),
              "not a directory: the fallback is logged");
    }

    SetOverride(missingValue.c_str());
    Reset(fakeGame, L"");
    {
        const ck2se::UserDirResolution mod = ck2se::ResolveModDirectory();
        Check(mod.path == Full(missingValue) && mod.source == ck2se::UserDirSource::Override,
              "missing path: the resolver still returns the configured path");
        const DWORD attributes = GetFileAttributesW(mod.path.c_str());
        Check(attributes == INVALID_FILE_ATTRIBUTES, "missing path: the path really does not exist");
    }
    SetOverride(nullptr);

    g_gamePresent = false;
    {
        g_gameValue = lateValue;
        std::thread late([&]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            g_gamePresent = true;
        });
        const bool seen = ck2se::WaitForGameUserDirectory(2000);
        late.join();
        Check(seen, "wait: a value published after the wait starts is seen");
    }

    g_gamePresent = false;
    Reset(fakeGame, L"");
    Check(!ck2se::WaitForGameUserDirectory(20), "wait: a missing value times out instead of hanging");
    g_gameValue = gameValue;
    g_gamePresent = true;
    {
        const ck2se::UserDirResolution user = ck2se::ResolveUserDirectory();
        Check(user.source != ck2se::UserDirSource::Game,
              "timeout: a value appearing after the timeout is not used");
        Check(user.path == Full(Join(fakeGame, relativeUser)),
              "timeout: the fallback actually in effect is the one returned");
        const std::string fallbackSourceLine =
            "user directory: " + ck2se::ToUtf8(Full(Join(fakeGame, relativeUser))) +
            " (from fallback: userdir.txt next to the game executable)";
        Check(Contains(ReadFileUtf8(logPath), fallbackSourceLine),
              "timeout: the log names the source actually used");
    }

    {
        std::wstring value;

        g_ssoString = "C:\\Windows";  // 10 chars: fits the 15-byte inline buffer
        Check(g_ssoString.capacity() < 16, "reader: the SSO fixture is really inline");
        Check(ReadSynthetic(&g_ssoString, false, value) && value == L"C:\\Windows",
              "reader: an inline (SSO) string is read");

        g_heapString = "C:\\Windows\\System32";  // 18 chars: heap allocated
        Check(g_heapString.capacity() >= 16, "reader: the heap fixture is really heap");
        Check(ReadSynthetic(&g_heapString, false, value) && value == L"C:\\Windows\\System32",
              "reader: a heap string is read");

        std::memset(&g_tornSize, 0, sizeof(g_tornSize));
        g_tornSize.size = 0x200000;  // far beyond the capacity below
        g_tornSize.capacity = 0x10;
        Check(!ReadSynthetic(&g_tornSize, false, value),
              "reader: a torn/oversized size is rejected");

        std::memset(&g_oversizedCapacity, 0, sizeof(g_oversizedCapacity));
        g_oversizedCapacity.size = 5;
        g_oversizedCapacity.capacity = 0x20000;  // above the 0x10000 sanity bound
        Check(!ReadSynthetic(&g_oversizedCapacity, false, value),
              "reader: an oversized capacity is rejected");

        g_nonPathString = "not a path";
        Check(!ReadSynthetic(&g_nonPathString, false, value),
              "reader: a non-path payload is rejected");

        g_fileString = ck2se::ToUtf8(modulePath);
        Check(ReadSynthetic(&g_fileString, false, value) && value == modulePath,
              "reader: an absolute file path passes the path check");
        Check(!ReadSynthetic(&g_fileString, true, value),
              "reader: a value that is not a directory is rejected");
    }

    std::printf("\n%d/%d checks passed\n", g_checks - g_failures, g_checks);
    if (g_failures == 0) return 0;
    std::printf("\n--- core log ---\n%s\n", ReadFileUtf8(logPath).c_str());
    return 1;
}
