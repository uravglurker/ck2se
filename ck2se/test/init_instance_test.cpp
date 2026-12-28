#include "init.h"

#include "log.h"
#include "user_directory.h"

#include <windows.h>

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

extern "C" int CK2SE_TestInstanceGuard(int action);

namespace {

int g_checks = 0;
int g_failures = 0;

constexpr const char* kInstanceReason =
    "another CK2SE core is already initialized in this process";
constexpr const char* kHostReason = "host executable is not CK2 3.3.3 as built into this core";
constexpr const char* kReleasedLine =
    "instance guard: released, a later Init in this process is accepted";

void Check(bool condition, const char* description) {
    ++g_checks;
    if (condition) {
        std::printf("PASS %s\n", description);
    } else {
        ++g_failures;
        std::printf("FAIL %s\n", description);
    }
}

void CheckReason(const char* expected, const char* description) {
    ++g_checks;
    const char* actual = ck2se::DisabledReason();
    if (std::strcmp(actual, expected) == 0) {
        std::printf("PASS %s\n", description);
    } else {
        ++g_failures;
        std::printf("FAIL %s (reason: %s)\n", description, actual);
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
    const size_t slash = path.find_last_of(L"\\/");
    if (slash == std::wstring::npos) return std::wstring();
    return path.substr(0, slash);
}

std::string ReadFileUtf8(const std::wstring& path) {
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                              nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return std::string();
    std::string text;
    char chunk[4096];
    DWORD read = 0;
    while (ReadFile(file, chunk, sizeof(chunk), &read, nullptr) && read > 0) {
        text.append(chunk, read);
    }
    CloseHandle(file);
    return text;
}

int CountOccurrences(const std::string& text, const std::string& needle) {
    if (needle.empty()) return 0;
    int count = 0;
    for (size_t at = text.find(needle); at != std::string::npos; at = text.find(needle, at + 1)) {
        ++count;
    }
    return count;
}

std::wstring FindLog(const std::wstring& userDirectory, const wchar_t* prefix,
                     bool newest = true) {
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path logs = fs::path(userDirectory) / L"ck2se" / L"logs";
    fs::path best;
    fs::file_time_type bestTime{};
    bool found = false;
    const std::wstring prefixText = prefix;
    for (const auto& entry : fs::directory_iterator(logs, ec)) {
        if (!entry.is_regular_file(ec)) continue;
        const std::wstring name = entry.path().filename().wstring();
        if (name.rfind(prefixText, 0) != 0) continue;
        if (prefixText == L"CK2SE-" && name.rfind(L"CK2SE-refused-", 0) == 0) continue;
        const fs::file_time_type time = entry.last_write_time(ec);
        if (!found || (newest ? time >= bestTime : time < bestTime)) {
            best = entry.path();
            bestTime = time;
            found = true;
        }
    }
    return found ? best.wstring() : std::wstring();
}

std::wstring SetupUserDirectory(const wchar_t* tag) {
    namespace fs = std::filesystem;
    const std::wstring userDirectory =
        DirName(ModulePath()) + L"\\init_instance_user_" + tag;
    std::error_code ec;
    fs::remove_all(userDirectory, ec);
    ck2se::SetUserDirectoryTestGameDirectory(DirName(ModulePath()));
    ck2se::SetUserDirectoryTestCommandLine(L"-userdir \"" + userDirectory + L"\"");
    return userDirectory;
}

int Summary() {
    std::printf("\n%d/%d checks passed\n", g_checks - g_failures, g_checks);
    return g_failures == 0 ? 0 : 1;
}

int RefusedBeforeLog() {
    const std::wstring userDirectory = SetupUserDirectory(L"refused");
    std::error_code ec;
    const std::wstring logsDir = userDirectory + L"\\ck2se\\logs";
    std::filesystem::create_directories(logsDir, ec);
    const std::wstring logPath = logsDir + L"\\CK2SE-2000-01-01-000000.log";
    {
        HANDLE file = CreateFileW(logPath.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                  nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE) {
            std::printf("FAIL cannot seed the live log under %ls\n", logsDir.c_str());
            return 2;
        }
        const char* evidence = "evidence: the live core wrote this line\r\n";
        DWORD written = 0;
        WriteFile(file, evidence, static_cast<DWORD>(std::strlen(evidence)), &written, nullptr);
        CloseHandle(file);
    }

    const std::string before = ReadFileUtf8(logPath);
    Check(!before.empty(), "setup: the shared log has content before the refused Init");
    Check(CK2SE_TestInstanceGuard(1) == 1, "setup: a live core holds the instance claim");

    ck2se::InitializeCore();

    CheckReason(kInstanceReason, "a refused Init reports the instance reason");
    Check(ck2se::IsEnabled() == false, "a refused Init leaves the core disabled");
    Check(ReadFileUtf8(logPath) == before,
          "the refused Init did not open or truncate the live log");
    Check(CK2SE_TestInstanceGuard(0) == 1, "the refusal left the live claim alone");

    const std::wstring refusalPath = FindLog(userDirectory, L"CK2SE-refused-");
    Check(refusalPath.find(L"ck2se\\logs\\CK2SE-refused-") != std::wstring::npos,
          "the refusal was written as a dated file under ck2se\\logs");
    const std::string refusal = ReadFileUtf8(refusalPath);
    Check(refusal.find(kInstanceReason) != std::string::npos,
          "the refusal names the instance reason");
    return Summary();
}

int LiveCoreRefusal() {
    const std::wstring userDirectory = SetupUserDirectory(L"livecore");
    Check(CK2SE_TestInstanceGuard(1) == 1, "setup: a live core holds the instance claim");
    Check(CK2SE_TestInstanceGuard(3) == 1, "setup: the core is enabled");
    const char* const liveReason = ck2se::DisabledReason();

    ck2se::InitializeCore();

    Check(ck2se::IsEnabled() == true, "a refused duplicate Init leaves a live core enabled");
    Check(std::strcmp(ck2se::DisabledReason(), liveReason) == 0,
          "a refused duplicate Init does not replace the live core's reason");
    Check(CK2SE_TestInstanceGuard(0) == 1, "the live claim is still held");

    const std::wstring refusalPath = FindLog(userDirectory, L"CK2SE-refused-");
    Check(refusalPath.find(L"ck2se\\logs\\CK2SE-refused-") != std::wstring::npos,
          "the duplicate refusal wrote a dated file under ck2se\\logs");
    const std::string refusal = ReadFileUtf8(refusalPath);
    Check(refusal.find("left enabled") != std::string::npos,
          "the refusal names the live core as left enabled");
    return Summary();
}

}  // namespace

int main(int argc, char** argv) {
    const std::wstring modulePath = ModulePath();
    if (modulePath.empty()) {
        std::printf("FAIL cannot determine the harness path\n");
        return 2;
    }
    if (argc > 1 && std::strcmp(argv[1], "--refused-before-log") == 0) {
        return RefusedBeforeLog();
    }
    if (argc > 1 && std::strcmp(argv[1], "--live-core") == 0) {
        return LiveCoreRefusal();
    }
    const std::wstring userDirectory = SetupUserDirectory(L"main");

    HANDLE staleObject = CreateMutexW(nullptr, FALSE, L"Local\\CK2SE.Core.Instance");
    Check(staleObject != nullptr,
          "setup: a session-scoped Local\\CK2SE.Core.Instance object exists and is held");

    ck2se::InitializeCore();
    Check(std::strcmp(ck2se::DisabledReason(), kInstanceReason) != 0,
          "Init is not refused because a session-wide instance object exists");
    CheckReason(kHostReason, "Init reached the host image check (it got past the guard)");
    Check(ck2se::IsEnabled() == false, "a failed Init leaves the core disabled");

    ck2se::InitializeCore();
    CheckReason(kHostReason, "a second Init in the same process is accepted after a failed one");

    Check(CK2SE_TestInstanceGuard(1) == 1, "a successful Init's claim can be taken");
    ck2se::InitializeCore();
    CheckReason(kInstanceReason, "a second Init while one core holds the guard is refused");
    Check(CK2SE_TestInstanceGuard(0) == 1, "a refused Init does not release the live claim");

    Check(CK2SE_TestInstanceGuard(2) == 1, "the claim can be released");
    ck2se::InitializeCore();
    CheckReason(kHostReason, "Init is accepted once the claim is free");
    Check(CK2SE_TestInstanceGuard(0) == 0, "a failed Init leaves the guard free for a later Init");

    const std::wstring logPath = FindLog(userDirectory, L"CK2SE-");
    Check(logPath.find(L"ck2se\\logs\\CK2SE-") != std::wstring::npos,
          "Init wrote one dated log under the user directory's ck2se\\logs");
    const std::string log = ReadFileUtf8(logPath);
    if (log.empty()) {
        std::printf("FAIL cannot read %ls\n", logPath.c_str());
        ++g_checks;
        ++g_failures;
    } else {
        Check(CountOccurrences(log, kReleasedLine) == 4,
              "the log records a release for the three failed Inits and the harness's own, none "
              "for the refusal");
        Check(CountOccurrences(log, kInstanceReason) == 1,
              "the log records exactly one refusal, the deliberate one");
    }

    CloseHandle(staleObject);

    return Summary();
}
