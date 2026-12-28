#include <windows.h>
#include <commdlg.h>
#include <tlhelp32.h>
#include <urlmon.h>

#include <cstddef>
#include <cstdio>
#include <cwchar>
#include <new>
#include <string>
#include <vector>

#include <shellapi.h>

#include "../core/init_signal.h"
#include "game_discovery.h"
#include "log_presentation.h"
#include "running_game.h"
#include "runtime_prerequisites.h"

namespace {

#ifndef CK2SE_VERSION_WSTR
#error "CK2SE_VERSION_WSTR must be defined by the build (CMakeLists.txt reads VERSION)."
#endif
constexpr const wchar_t* kLauncherVersion = CK2SE_VERSION_WSTR;
constexpr const wchar_t* kGameExeName = L"CK2game.exe";
constexpr const wchar_t* kCoreDllName = L"ck2se.dll";
constexpr DWORD kLoadTimeoutMs = 60'000;
constexpr DWORD kModuleSnapshotRetryMs = 500;
constexpr DWORD kModuleVisibleWaitMs = 2'000;

enum ExitCode {
    kOk = 0,
    kBadArgs = 2,
    kGameMissing = 3,
    kDllMissing = 4,
    kBadImage = 5,
    kCreateProcessFailed = 7,
    kRemoteAllocFailed = 8,
    kRemoteWriteFailed = 9,
    kRemoteThreadFailed = 10,
    kLoadTimedOut = 11,
    kLoadFailed = 12,
    kResumeFailed = 13,
    kAlreadyRunning = 14,
    kPrerequisiteMissing = 15,
};

bool g_ownConsole = false;
bool g_dryRun = false;
ck2se::launcher::Theme g_theme;

struct PeInfo {
    bool valid = false;
    bool is64 = false;
    bool isDll = false;
    WORD subsystem = 0;
    WORD machine = 0;
    uint64_t imageBase = 0;
    DWORD timestamp = 0;
    uint64_t fileSize = 0;
};

struct Options {
    std::wstring gamePath;
    std::wstring dllPath;
    bool dryRun = false;
    bool wait = false;
    bool noMessageBox = false;
    bool timestamps = false;
    bool help = false;
    ck2se::launcher::SimulatedMissing simulateMissing =
        ck2se::launcher::SimulatedMissing::None;
    std::vector<std::wstring> gameArguments;
};

std::wstring FormatError(DWORD code) {
    wchar_t* buffer = nullptr;
    const DWORD n = FormatMessageW(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
            FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr, code, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
        reinterpret_cast<LPWSTR>(&buffer), 0, nullptr);
    std::wstring text;
    if (n && buffer) {
        text.assign(buffer, n);
        while (!text.empty() && (text.back() == L'\r' || text.back() == L'\n' || text.back() == L' '))
            text.pop_back();
    } else {
        text = L"unknown error";
    }
    if (buffer) LocalFree(buffer);
    wchar_t suffix[32];
    swprintf_s(suffix, L" (win32 %lu)", static_cast<unsigned long>(code));
    return text + suffix;
}

void PrintOutputLine(const std::wstring& line) {
    std::fwprintf(stdout, L"%ls\n", line.c_str());
}

void PrintOutputLines(const std::vector<std::wstring>& lines) {
    for (const std::wstring& line : lines) PrintOutputLine(line);
}

template <typename... Args>
std::wstring FormatW(const wchar_t* format, Args... args) {
    const int needed = _scwprintf(format, args...);
    if (needed < 0) return std::wstring(format);
    std::wstring out(static_cast<size_t>(needed) + 1, L'\0');
    _snwprintf_s(out.data(), out.size(), _TRUNCATE, format, args...);
    out.resize(static_cast<size_t>(needed));
    return out;
}

void PrintField(const std::wstring& label, const std::wstring& value) {
    std::fwprintf(stdout, L"%ls%ls\n", g_theme.Paint(label, L"1;36").c_str(), value.c_str());
}

void PrintDetail(const std::wstring& text) {
    std::fwprintf(stdout, L"%ls\n", g_theme.Paint(text, L"2").c_str());
}

void PrintWarn(const std::wstring& text) {
    std::fwprintf(stdout, L"%ls %ls\n", g_theme.Paint(L"WARN:", L"1;33").c_str(), text.c_str());
}

int Fail(int code, const std::wstring& what, const std::wstring& detail, bool messageBox) {
    std::fwprintf(stderr, L"%ls %ls\n", g_theme.Paint(L"ERROR:", L"1;31").c_str(), what.c_str());
    if (!detail.empty()) std::fwprintf(stderr, L"       %ls\n", detail.c_str());
    std::fflush(stderr);
    if (messageBox && g_ownConsole && !g_dryRun) {
        const std::wstring message = what + L"\n\n" + detail;
        MessageBoxW(nullptr, message.c_str(), ck2se::launcher::kLauncherDialogTitle,
                    MB_ICONERROR | MB_OK);
    }
    return code;
}

void InitConsole() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    setvbuf(stderr, nullptr, _IONBF, 0);
    const HANDLE existing = GetStdHandle(STD_OUTPUT_HANDLE);
    const bool hasOutput = existing && existing != INVALID_HANDLE_VALUE &&
                           GetFileType(existing) != FILE_TYPE_UNKNOWN;
    if (!hasOutput) {
        bool attached = true;
        if (!AttachConsole(ATTACH_PARENT_PROCESS)) {
            if (!AllocConsole()) {
                attached = false;
            } else {
                g_ownConsole = true;
            }
        }
        if (attached) {
            FILE* stream = nullptr;
            freopen_s(&stream, "CONOUT$", "w", stdout);
            freopen_s(&stream, "CONOUT$", "w", stderr);
            freopen_s(&stream, "CONIN$", "r", stdin);
            SetConsoleTitleW(L"CK2SE launcher");
            if (g_ownConsole) {
                const HWND window = GetConsoleWindow();
                if (window) {
                    ShowWindow(window, SW_SHOWNORMAL);
                    SetForegroundWindow(window);
                }
            }
        }
    }
    g_theme = ck2se::launcher::Theme(
        ck2se::launcher::EnableConsoleColor(ck2se::launcher::LauncherStdoutHandle()));
}

std::wstring DecodeLogLine(const unsigned char* data, size_t size) {
    if (size == 0) return std::wstring();
    const int needed = MultiByteToWideChar(
        CP_UTF8, 0, reinterpret_cast<const char*>(data), static_cast<int>(size), nullptr, 0);
    if (needed > 0) {
        std::wstring wide(static_cast<size_t>(needed), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, reinterpret_cast<const char*>(data),
                            static_cast<int>(size), wide.data(), needed);
        return wide;
    }
    const int ansi = MultiByteToWideChar(
        CP_ACP, 0, reinterpret_cast<const char*>(data), static_cast<int>(size), nullptr, 0);
    if (ansi > 0) {
        std::wstring wide(static_cast<size_t>(ansi), L'\0');
        MultiByteToWideChar(CP_ACP, 0, reinterpret_cast<const char*>(data),
                            static_cast<int>(size), wide.data(), ansi);
        return wide;
    }
    std::wstring wide;
    wide.reserve(size);
    for (size_t i = 0; i < size; ++i) wide.push_back(static_cast<wchar_t>(data[i]));
    return wide;
}

void PrintLogLine(const unsigned char* data, size_t size, ck2se::launcher::LogPresenter& presenter) {
    if (size == 0) {
        PrintOutputLine(L"");
        return;
    }
    PrintOutputLines(presenter.Feed(DecodeLogLine(data, size)));
}

void DrainLogFile(const std::wstring& path, unsigned long long& offset,
                  std::vector<unsigned char>& pending, bool printPartial,
                  ck2se::launcher::LogPresenter& presenter) {
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ,
                              FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;

    LARGE_INTEGER size = {};
    if (GetFileSizeEx(file, &size) &&
        static_cast<unsigned long long>(size.QuadPart) < offset) {
        offset = 0;
        pending.clear();
    }

    LARGE_INTEGER position = {};
    position.QuadPart = static_cast<LONGLONG>(offset);
    if (SetFilePointerEx(file, position, nullptr, FILE_BEGIN)) {
        char chunk[4096];
        DWORD read = 0;
        while (ReadFile(file, chunk, sizeof(chunk), &read, nullptr) && read > 0) {
            offset += read;
            pending.insert(pending.end(), chunk, chunk + read);
        }
    }

    CloseHandle(file);

    size_t start = 0;
    for (size_t i = 0; i < pending.size(); ++i) {
        if (pending[i] != '\n') continue;
        size_t end = i;
        if (end > start && pending[end - 1] == '\r') --end;
        PrintLogLine(pending.data() + start, end - start, presenter);
        start = i + 1;
    }

    if (start > 0) {
        pending.erase(pending.begin(), pending.begin() + static_cast<std::ptrdiff_t>(start));
    }

    if (printPartial && !pending.empty()) {
        PrintLogLine(pending.data(), pending.size(), presenter);
        pending.clear();
    }
}

// Follows the dated core log created by this run and prints each new line as it
// arrives, until the game process exits.
void FollowCoreLog(const std::wstring& logPath, HANDLE process,
                   ck2se::launcher::LogPresenter& presenter) {
    unsigned long long offset = 0;
    std::vector<unsigned char> pending;
    for (;;) {
        if (!logPath.empty()) DrainLogFile(logPath, offset, pending, false, presenter);
        if (WaitForSingleObject(process, 0) == WAIT_OBJECT_0) {
            break;
        }

        Sleep(150);
    }

    // One last read after the game exits for lines written during shutdown.
    if (!logPath.empty()) DrainLogFile(logPath, offset, pending, true, presenter);
    PrintOutputLines(presenter.Finish());
}

std::wstring FullPath(const std::wstring& path) {
    DWORD needed = GetFullPathNameW(path.c_str(), 0, nullptr, nullptr);
    if (needed == 0) return path;
    std::vector<wchar_t> buffer(needed + 1);
    const DWORD written = GetFullPathNameW(path.c_str(), needed + 1, buffer.data(), nullptr);
    if (written == 0 || written >= buffer.size()) return path;
    return std::wstring(buffer.data(), written);
}

std::wstring DirName(const std::wstring& path) {
    const size_t slash = path.find_last_of(L"\\/");
    if (slash == std::wstring::npos) return std::wstring();
    return path.substr(0, slash);
}

std::wstring BaseName(const std::wstring& path) {
    const size_t slash = path.find_last_of(L"\\/");
    return slash == std::wstring::npos ? path : path.substr(slash + 1);
}

std::wstring JoinPath(const std::wstring& dir, const wchar_t* name) {
    if (dir.empty()) return name;
    if (dir.back() == L'\\' || dir.back() == L'/') return dir + name;
    return dir + L"\\" + name;
}

bool FileExists(const std::wstring& path) {
    const DWORD attrs = GetFileAttributesW(path.c_str());
    return attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

std::vector<std::wstring> ListCoreLogFiles(const std::wstring& logDir) {
    std::vector<std::wstring> files;
    if (logDir.empty()) return files;
    WIN32_FIND_DATAW item{};
    const std::wstring pattern = JoinPath(logDir, L"CK2SE-*.log");
    HANDLE find = FindFirstFileW(pattern.c_str(), &item);
    if (find == INVALID_HANDLE_VALUE) return files;
    do {
        if (item.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        const std::wstring name(item.cFileName);
        if (_wcsnicmp(name.c_str(), L"CK2SE-refused-", 14) == 0) continue;
        files.push_back(JoinPath(logDir, item.cFileName));
    } while (FindNextFileW(find, &item));
    FindClose(find);
    return files;
}

bool SamePathNoCase(const std::wstring& left, const std::wstring& right) {
    return _wcsicmp(left.c_str(), right.c_str()) == 0;
}

std::wstring FindNewCoreLog(const std::vector<std::wstring>& logDirs,
                            const std::vector<std::wstring>& existingFiles) {
    std::wstring best;
    ULARGE_INTEGER bestTime{};
    for (const std::wstring& dir : logDirs) {
        WIN32_FIND_DATAW item{};
        const std::wstring pattern = JoinPath(dir, L"CK2SE-*.log");
        HANDLE find = FindFirstFileW(pattern.c_str(), &item);
        if (find == INVALID_HANDLE_VALUE) continue;
        do {
            if (item.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            const std::wstring name(item.cFileName);
            if (_wcsnicmp(name.c_str(), L"CK2SE-refused-", 14) == 0) continue;
            const std::wstring full = JoinPath(dir, item.cFileName);
            bool seen = false;
            for (const std::wstring& old : existingFiles) {
                if (SamePathNoCase(old, full)) {
                    seen = true;
                    break;
                }
            }
            if (seen) continue;
            ULARGE_INTEGER stamp;
            stamp.LowPart = item.ftLastWriteTime.dwLowDateTime;
            stamp.HighPart = item.ftLastWriteTime.dwHighDateTime;
            if (best.empty() || stamp.QuadPart >= bestTime.QuadPart) {
                best = full;
                bestTime = stamp;
            }
        } while (FindNextFileW(find, &item));
        FindClose(find);
    }
    return best;
}

std::wstring WaitForNewCoreLog(const std::vector<std::wstring>& logDirs,
                               const std::vector<std::wstring>& existingFiles, HANDLE process,
                               DWORD timeoutMs) {
    const ULONGLONG deadline = GetTickCount64() + timeoutMs;
    for (;;) {
        const std::wstring found = FindNewCoreLog(logDirs, existingFiles);
        if (!found.empty()) return found;
        if (GetTickCount64() >= deadline) return std::wstring();
        if (WaitForSingleObject(process, 0) == WAIT_OBJECT_0) {
            return FindNewCoreLog(logDirs, existingFiles);
        }
        Sleep(50);
    }
}

std::wstring ResolveLauncherUserDirectory(const std::wstring& gameDir,
                                          const std::vector<std::wstring>& gameArguments) {
    std::wstring value = ck2se::launcher::UserDirFromTokens(gameArguments);
    if (!value.empty()) return ck2se::launcher::ResolveWinPathAgainst(gameDir, value);

    std::string userDirFile;
    if (ck2se::launcher::ReadTextFileUtf8(JoinPath(gameDir, L"userdir.txt"), userDirFile)) {
        value = ck2se::launcher::ParseUserDirFileText(userDirFile);
        if (!value.empty()) return ck2se::launcher::ResolveWinPathAgainst(gameDir, value);
    }

    wchar_t documents[MAX_PATH] = {};
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_PERSONAL, nullptr, SHGFP_TYPE_CURRENT,
                                   documents)) &&
        documents[0] != L'\0') {
        return FullPath(JoinPath(JoinPath(std::wstring(documents), L"Paradox Interactive"),
                                 L"Crusader Kings II"));
    }
    return std::wstring();
}

std::vector<std::wstring> LauncherLogDirectories(const std::wstring& userDir) {
    std::vector<std::wstring> dirs;
    if (!userDir.empty()) dirs.push_back(ck2se::launcher::LogDirectoryForUserDir(userDir));
    wchar_t localAppData[MAX_PATH] = {};
    const DWORD localLength = GetEnvironmentVariableW(L"LOCALAPPDATA", localAppData, MAX_PATH);
    if (localLength > 0 && localLength < MAX_PATH) {
        const std::wstring fallback =
            JoinPath(JoinPath(std::wstring(localAppData, localLength), L"ck2se"), L"logs");
        bool duplicate = false;
        for (const std::wstring& dir : dirs) {
            if (SamePathNoCase(dir, fallback)) duplicate = true;
        }
        if (!duplicate) dirs.push_back(fallback);
    }
    return dirs;
}

std::wstring NormalizeDirectoryPath(std::wstring path) {
    while (!path.empty() && (path.back() == L'"' || path.back() == L' ' || path.back() == L'\r' ||
                             path.back() == L'\n')) {
        path.pop_back();
    }
    if (!path.empty() && path.front() == L'"') path.erase(0, 1);
    for (auto& c : path) {
        if (c == L'/') c = L'\\';
    }
    while (path.size() > 3 && path.back() == L'\\') path.pop_back();
    return path;
}

std::wstring ReadRegistryString(HKEY root, const wchar_t* subKey, const wchar_t* valueName) {
    HKEY key = nullptr;
    if (RegOpenKeyExW(root, subKey, 0, KEY_READ, &key) != ERROR_SUCCESS) return std::wstring();
    DWORD type = 0;
    DWORD bytes = 0;
    if (RegQueryValueExW(key, valueName, nullptr, &type, nullptr, &bytes) != ERROR_SUCCESS ||
        (type != REG_SZ && type != REG_EXPAND_SZ) || bytes == 0) {
        RegCloseKey(key);
        return std::wstring();
    }
    std::vector<wchar_t> buffer(bytes / sizeof(wchar_t) + 2, L'\0');
    DWORD readBytes = static_cast<DWORD>(buffer.size() * sizeof(wchar_t));
    const bool ok = RegQueryValueExW(key, valueName, nullptr, &type,
                                     reinterpret_cast<LPBYTE>(buffer.data()),
                                     &readBytes) == ERROR_SUCCESS;
    RegCloseKey(key);
    if (!ok) return std::wstring();
    std::wstring value(buffer.data());
    if (type == REG_EXPAND_SZ) {
        std::vector<wchar_t> expanded(32768, L'\0');
        const DWORD n = ExpandEnvironmentStringsW(value.c_str(), expanded.data(),
                                                  static_cast<DWORD>(expanded.size()));
        if (n > 0 && n <= static_cast<DWORD>(expanded.size())) value.assign(expanded.data());
    }
    return NormalizeDirectoryPath(value);
}

void AddUniquePath(std::vector<std::wstring>& paths, std::wstring path) {
    path = NormalizeDirectoryPath(std::move(path));
    if (path.empty()) return;
    for (const std::wstring& existing : paths) {
        if (_wcsicmp(existing.c_str(), path.c_str()) == 0) return;
    }
    paths.push_back(std::move(path));
}

std::vector<std::wstring> DiscoverSteamLibraries() {
    std::vector<std::wstring> installs;
    AddUniquePath(installs,
                  ReadRegistryString(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath"));
    AddUniquePath(installs, ReadRegistryString(HKEY_LOCAL_MACHINE,
                                               L"SOFTWARE\\WOW6432Node\\Valve\\Steam",
                                               L"InstallPath"));
    AddUniquePath(installs,
                  ReadRegistryString(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Valve\\Steam", L"InstallPath"));

    std::vector<std::wstring> libraries;
    for (const std::wstring& install : installs) {
        AddUniquePath(libraries, install);
        const std::wstring vdfPath =
            JoinPath(JoinPath(install, L"steamapps"), L"libraryfolders.vdf");
        std::string vdfBytes;
        if (ck2se::launcher::ReadTextFileUtf8(vdfPath, vdfBytes)) {
            const std::wstring vdfText =
                ck2se::launcher::WideFromUtf8(ck2se::launcher::StripUtf8Bom(vdfBytes));
            for (const std::wstring& library :
                 ck2se::launcher::ParseSteamLibraryFoldersVdf(vdfText)) {
                AddUniquePath(libraries, library);
            }
        }
    }

    static const wchar_t* const kDriveRoots[] = {
        L"SteamLibrary", L"Steam", L"Program Files (x86)\\Steam", L"Program Files\\Steam",
    };
    std::vector<wchar_t> drives(512, L'\0');
    const DWORD driveLen = GetLogicalDriveStringsW(static_cast<DWORD>(drives.size()), drives.data());
    if (driveLen > 0 && driveLen < static_cast<DWORD>(drives.size())) {
        for (const wchar_t* drive = drives.data(); *drive; drive += wcslen(drive) + 1) {
            if (GetDriveTypeW(drive) != DRIVE_FIXED) continue;
            for (const wchar_t* name : kDriveRoots) {
                AddUniquePath(libraries, std::wstring(drive) + name);
            }
        }
    }
    return libraries;
}

std::wstring PickGameExe(const std::wstring& launcherPath) {
    static const wchar_t kFilter[] =
        L"CK2game.exe\0CK2game.exe\0Executables (*.exe)\0*.exe\0All files (*.*)\0*.*\0";
    std::vector<wchar_t> file(32768, L'\0');
    const std::wstring initialDir = DirName(launcherPath);
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = nullptr;
    ofn.lpstrFilter = kFilter;
    ofn.nFilterIndex = 1;
    ofn.lpstrFile = file.data();
    ofn.nMaxFile = static_cast<DWORD>(file.size());
    ofn.lpstrInitialDir = initialDir.empty() ? nullptr : initialDir.c_str();
    ofn.lpstrTitle = L"Locate CK2game.exe";
    ofn.Flags =
        OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_EXPLORER;
    if (!GetOpenFileNameW(&ofn)) return std::wstring();
    return std::wstring(file.data());
}

std::wstring LoadRememberedGame(const std::wstring& configPath) {
    std::string bytes;
    if (!ck2se::launcher::ReadTextFileUtf8(configPath, bytes)) return std::wstring();
    const std::string text = ck2se::launcher::StripUtf8Bom(bytes);
    return ck2se::launcher::WideFromUtf8(ck2se::launcher::ReadConfigGameExe(text));
}

bool SaveRememberedGame(const std::wstring& configPath, const std::wstring& gamePath,
                        std::wstring& error) {
    std::string bytes;
    std::string text;
    if (FileExists(configPath)) {
        if (!ck2se::launcher::ReadTextFileUtf8(configPath, bytes)) {
            error = L"cannot read " + configPath + L"; left unchanged";
            return false;
        }
        text = ck2se::launcher::StripUtf8Bom(bytes);
    }
    const std::optional<std::string> updated =
        ck2se::launcher::SetConfigGameExe(text, ck2se::launcher::Utf8FromWide(gamePath));
    if (!updated) {
        error = configPath + L" is not a JSON object; left unchanged";
        return false;
    }
    if (!ck2se::launcher::WriteTextFileUtf8Atomic(configPath, *updated)) {
        error = L"cannot write " + configPath;
        return false;
    }
    return true;
}

std::wstring ReadRegistryTextValue(HKEY root, const wchar_t* subKey, const wchar_t* valueName) {
    HKEY key = nullptr;
    if (RegOpenKeyExW(root, subKey, 0, KEY_READ, &key) != ERROR_SUCCESS) return std::wstring();
    wchar_t buffer[128] = {};
    DWORD type = 0;
    DWORD bytes = sizeof(buffer) - sizeof(wchar_t);
    const LONG result = RegQueryValueExW(key, valueName, nullptr, &type,
                                         reinterpret_cast<LPBYTE>(buffer), &bytes);
    RegCloseKey(key);
    if (result != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ)) {
        return std::wstring();
    }
    buffer[bytes / sizeof(wchar_t)] = L'\0';
    return std::wstring(buffer);
}

std::wstring TempInstallerPath(const wchar_t* fileName) {
    wchar_t dir[MAX_PATH] = {};
    const DWORD length = GetTempPathW(MAX_PATH, dir);
    if (length == 0 || length >= MAX_PATH) return std::wstring();
    return JoinPath(std::wstring(dir, length), fileName);
}

bool DownloadPrerequisiteInstaller(const wchar_t* url, const std::wstring& path,
                                   std::wstring& error) {
    if (path.empty()) {
        error = L"no writable temporary folder (GetTempPathW failed)";
        return false;
    }
    DeleteFileW(path.c_str());
    const HRESULT hr = URLDownloadToFileW(nullptr, url, path.c_str(), 0, nullptr);
    WIN32_FILE_ATTRIBUTE_DATA data = {};
    const bool downloaded =
        SUCCEEDED(hr) &&
        GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data) != FALSE &&
        data.nFileSizeHigh == 0 && data.nFileSizeLow >= 1024;
    if (!downloaded) {
        error = FormatW(L"the download of %ls failed (HRESULT 0x%08lx)", url,
                        static_cast<unsigned long>(hr));
        DeleteFileW(path.c_str());
        return false;
    }
    return true;
}

ck2se::launcher::InstallerLaunch RunPrerequisiteInstaller(const std::wstring& path,
                                                          std::wstring& error) {
    ck2se::launcher::InstallerLaunch launch;
    if (path.empty()) {
        error = L"no writable temporary folder (GetTempPathW failed)";
        return launch;
    }
    SHELLEXECUTEINFOW info = {};
    info.cbSize = sizeof(info);
    info.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_FLAG_NO_UI;
    info.lpVerb = L"open";
    info.lpFile = path.c_str();
    info.nShow = SW_SHOWNORMAL;
    if (!ShellExecuteExW(&info)) {
        error = FormatW(L"could not start %ls: %ls", path.c_str(),
                        FormatError(GetLastError()).c_str());
        return launch;
    }
    launch.launched = true;
    if (!info.hProcess) {
        launch.completed = true;
        return launch;
    }
    const DWORD wait = WaitForSingleObject(info.hProcess, 15 * 60 * 1000);
    if (wait == WAIT_OBJECT_0) {
        DWORD exitCode = 0;
        if (GetExitCodeProcess(info.hProcess, &exitCode)) {
            launch.exitCode = exitCode;
            launch.completed = true;
        }
    }
    CloseHandle(info.hProcess);
    return launch;
}

bool InspectPe(const std::wstring& path, PeInfo& info, std::wstring& error) {
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ,
                              FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                              OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        error = L"cannot open for reading: " + FormatError(GetLastError());
        return false;
    }
    LARGE_INTEGER size = {};
    GetFileSizeEx(file, &size);
    info.fileSize = static_cast<uint64_t>(size.QuadPart);

    std::vector<uint8_t> head(0x1000);
    DWORD read = 0;
    const bool readOk =
        ReadFile(file, head.data(), static_cast<DWORD>(head.size()), &read, nullptr) != FALSE;
    CloseHandle(file);
    if (!readOk || read < 0x40) {
        error = L"file too small to be a PE image";
        return false;
    }
    const uint8_t* p = head.data();
    if (p[0] != 'M' || p[1] != 'Z') {
        error = L"no MZ signature - not an executable";
        return false;
    }
    const uint32_t lfanew = *reinterpret_cast<const uint32_t*>(p + 0x3C);
    const size_t optional = static_cast<size_t>(lfanew) + 0x18;
    if (lfanew == 0 || optional + 0x70 > read) {
        error = L"PE header outside the first 4 KiB - refused";
        return false;
    }
    if (memcmp(p + lfanew, "PE\0\0", 4) != 0) {
        error = L"no PE signature";
        return false;
    }
    info.machine = *reinterpret_cast<const uint16_t*>(p + lfanew + 4);
    info.timestamp = *reinterpret_cast<const DWORD*>(p + lfanew + 8);
    const uint16_t characteristics = *reinterpret_cast<const uint16_t*>(p + lfanew + 0x16);
    const uint16_t optMagic = *reinterpret_cast<const uint16_t*>(p + optional);
    info.isDll = (characteristics & IMAGE_FILE_DLL) != 0;

    if (optMagic == 0x20B) {
        info.is64 = true;
        info.imageBase = *reinterpret_cast<const uint64_t*>(p + optional + 0x18);
        info.subsystem = *reinterpret_cast<const uint16_t*>(p + optional + 0x44);
    } else if (optMagic == 0x10B) {
        info.is64 = false;
        info.imageBase = *reinterpret_cast<const uint32_t*>(p + optional + 0x1C);
        info.subsystem = *reinterpret_cast<const uint16_t*>(p + optional + 0x44);
    } else {
        error = L"unknown optional header magic";
        return false;
    }
    info.valid = true;
    return true;
}

std::wstring SelfPath() {
    std::vector<wchar_t> self(MAX_PATH);
    for (;;) {
        const DWORD n = GetModuleFileNameW(nullptr, self.data(), static_cast<DWORD>(self.size()));
        if (n == 0) return std::wstring();
        if (n < self.size() - 1) return std::wstring(self.data(), n);
        self.resize(self.size() * 2);
    }
}

bool ProcessImagePath(DWORD pid, std::wstring& path) {
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process) return false;
    std::vector<wchar_t> buffer(MAX_PATH * 2);
    DWORD size = static_cast<DWORD>(buffer.size());
    const bool ok = QueryFullProcessImageNameW(process, 0, buffer.data(), &size) != FALSE;
    CloseHandle(process);
    if (!ok) return false;
    path.assign(buffer.data(), size);
    return true;
}

std::vector<ck2se::launcher::ProcessImage> SnapshotProcesses() {
    std::vector<ck2se::launcher::ProcessImage> images;
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) return images;
    PROCESSENTRY32W entry = {};
    entry.dwSize = sizeof(entry);
    if (Process32FirstW(snapshot, &entry)) {
        do {
            ck2se::launcher::ProcessImage image;
            image.pid = entry.th32ProcessID;
            if (!ProcessImagePath(entry.th32ProcessID, image.imagePath)) continue;
            images.push_back(image);
        } while (Process32NextW(snapshot, &entry));
    }
    CloseHandle(snapshot);
    return images;
}

struct SnapshotModuleLookup {
    bool found = false;
    uint64_t base = 0;
    DWORD error = 0;  // 0 when the snapshot enumerated cleanly and the module is absent
};

SnapshotModuleLookup LookupRemoteModule(DWORD pid, const wchar_t* moduleName) {
    SnapshotModuleLookup lookup;
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
    if (snapshot == INVALID_HANDLE_VALUE) {
        lookup.error = GetLastError();
        return lookup;
    }
    MODULEENTRY32W entry = {};
    entry.dwSize = sizeof(entry);
    if (Module32FirstW(snapshot, &entry)) {
        do {
            if (_wcsicmp(entry.szModule, moduleName) == 0) {
                lookup.found = true;
                lookup.base = reinterpret_cast<uint64_t>(entry.modBaseAddr);
                break;
            }
        } while (Module32NextW(snapshot, &entry));
        if (!lookup.found) {
            const DWORD error = GetLastError();
            if (error != ERROR_NO_MORE_FILES) lookup.error = error;
        }
    } else {
        lookup.error = GetLastError();
    }
    CloseHandle(snapshot);
    return lookup;
}

// A module snapshot fails with ERROR_BAD_LENGTH or ERROR_PARTIAL_COPY when another thread in
// the target loads or unloads modules while it runs; that is transient, not an absent module.
bool SnapshotErrorIsTransient(DWORD error) {
    return error == ERROR_BAD_LENGTH || error == ERROR_PARTIAL_COPY;
}

bool FindRemoteModule(DWORD pid, const wchar_t* moduleName, uint64_t& baseOut) {
    baseOut = 0;
    const ULONGLONG deadline = GetTickCount64() + kModuleSnapshotRetryMs;
    for (;;) {
        const SnapshotModuleLookup lookup = LookupRemoteModule(pid, moduleName);
        if (lookup.found) {
            baseOut = lookup.base;
            return true;
        }
        if (!SnapshotErrorIsTransient(lookup.error) || GetTickCount64() >= deadline) return false;
        Sleep(15);
    }
}

bool WaitForRemoteModule(DWORD pid, const wchar_t* moduleName, uint64_t& baseOut,
                         DWORD timeoutMs) {
    baseOut = 0;
    const ULONGLONG deadline = GetTickCount64() + timeoutMs;
    for (;;) {
        if (FindRemoteModule(pid, moduleName, baseOut)) return true;
        if (GetTickCount64() >= deadline) return false;
        Sleep(25);
    }
}

bool CoreLoadedIn(unsigned long pid) {
    uint64_t base = 0;
    return FindRemoteModule(static_cast<DWORD>(pid), kCoreDllName, base);
}

std::wstring QuoteArgument(const std::wstring& argument) {
    const bool needsQuotes =
        argument.empty() || argument.find_first_of(L" \t\n\v\"") != std::wstring::npos;
    if (!needsQuotes) return argument;

    std::wstring quoted;
    quoted.push_back(L'"');
    for (auto cursor = argument.begin();;) {
        std::size_t backslashes = 0;
        while (cursor != argument.end() && *cursor == L'\\') {
            ++cursor;
            ++backslashes;
        }
        if (cursor == argument.end()) {
            quoted.append(backslashes * 2, L'\\');
            break;
        }
        if (*cursor == L'"') {
            quoted.append(backslashes * 2 + 1, L'\\');
            quoted.push_back(L'"');
        } else {
            quoted.append(backslashes, L'\\');
            quoted.push_back(*cursor);
        }
        ++cursor;
    }
    quoted.push_back(L'"');
    return quoted;
}

void PrintUsage() {
    const std::wstring title = std::wstring(L"CK2SE launcher ") + kLauncherVersion;
    std::fwprintf(stdout, L"%ls\n", g_theme.Paint(title, L"1;36").c_str());
    std::fwprintf(stdout,
        L"\n"
        L"Launches CK2game.exe suspended, loads ck2se.dll into it, then resumes the game.\n"
        L"CK2SE never modifies game files and may live inside the game folder.\n"
        L"\n"
        L"usage: CK2SE.exe [options] [game-exe-or-dir] [game arguments...]\n"
        L"\n"
        L"  --game <path>    game executable or its directory (default: discover)\n"
        L"  --dll <path>     core DLL (default: ck2se.dll next to this launcher)\n"
        L"  --dry-run        run every check and print the plan, launch nothing;\n"
        L"                   never opens the game picker\n"
        L"  --wait           accepted for compatibility; waiting is the default\n"
        L"  --timestamps     show [timestamp] and level labels on each followed\n"
        L"                   core log line (alias: -ts; hidden by default)\n"
        L"  --no-messagebox  never show a modal error box or the game picker\n"
        L"  --simulate-missing <dotnet|webview2|both>\n"
        L"                   preview the missing-runtime prompt as if that runtime\n"
        L"                   were absent; with --dry-run prints the dialog text and\n"
        L"                   launches nothing, otherwise asks the real prompt and\n"
        L"                   refuses after a simulated Yes without installing\n"
        L"  -h, --help       this text\n"
        L"\n"
        L"Game discovery without --game, in order:\n"
        L"  1. CK2game.exe next to CK2SE.exe, then in its parent folder (drop-in).\n"
        L"  2. Steam libraries from the Steam registry entries and\n"
        L"     steamapps\\libraryfolders.vdf, then common Steam folders per drive.\n"
        L"  3. A file picker; the chosen path is saved as gameExe in\n"
        L"     %%LOCALAPPDATA%%\\CK2SE\\config.json (CK2SE_CONFIG overrides the file)\n"
        L"     and used on later runs.\n"
        L"Precedence: --game > remembered choice > folder holding CK2SE.exe > its\n"
        L"parent folder > Steam libraries > file picker.\n"
        L"\n"
        L"The game stays suspended until ck2se.dll has loaded its core plugins (at\n"
        L"most 30 s); then it is resumed, also when the core reports failure.\n"
        L"After resuming, the launcher stays open, prints new core log lines\n"
        L"(<CK2 user dir>\\ck2se\\logs\\CK2SE-<date>-<time>.log) as they arrive,\n"
        L"and closes with the game's exit code when CK2game.exe exits.\n"
        L"\n"
        L"Every other argument is passed to CK2game.exe unchanged and in order, so the\n"
        L"game's own switches work through this launcher. -mod takes the next argument\n"
        L"as its mod name and forwards both tokens; CK2game.exe reads the bare mod name\n"
        L"last on the command line:\n"
        L"  CK2SE.exe --wait -mod MyMod\n"
        L"  CK2SE.exe -mod MyMod\n"
        L"\n"
        L"A second launch is refused (exit 14) while a game for this install is\n"
        L"running or another launcher is still injecting.\n"
        L"\n"
        L"At boot the launcher checks the .NET 10 ASP.NET Core runtime and the\n"
        L"WebView2 Runtime. When either is missing it offers to download and run the\n"
        L"official installer, then re-checks; declining or a failed install refuses\n"
        L"to start the game (exit 15). --dry-run only reports the checks and\n"
        L"--no-messagebox refuses without a prompt. --simulate-missing <dotnet|webview2|both>\n"
        L"forces the selected check to report missing for previewing the prompts; a\n"
        L"simulated Yes never downloads or runs the installer and still refuses.\n");
}

bool ParseArgs(int argc, wchar_t** argv, Options& options, std::wstring& error) {
    for (int i = 1; i < argc; ++i) {
        const std::wstring arg = argv[i];
        if (arg == L"--dry-run") {
            options.dryRun = true;
        } else if (arg == L"--wait") {
            options.wait = true;
        } else if (arg == L"--timestamps" || arg == L"-ts") {
            options.timestamps = true;
        } else if (arg == L"--no-messagebox") {
            options.noMessageBox = true;
        } else if (arg == L"--simulate-missing") {
            if (i + 1 >= argc) {
                error = L"--simulate-missing needs dotnet, webview2 or both";
                return false;
            }
            const std::wstring value = argv[++i];
            if (!ck2se::launcher::ParseSimulatedMissing(value, options.simulateMissing)) {
                error = L"--simulate-missing needs dotnet, webview2 or both, not " + value;
                return false;
            }
        } else if (arg.rfind(L"--simulate-missing=", 0) == 0) {
            const std::wstring value = arg.substr(19);
            if (!ck2se::launcher::ParseSimulatedMissing(value, options.simulateMissing)) {
                error = L"--simulate-missing needs dotnet, webview2 or both, not " + value;
                return false;
            }
        } else if (arg == L"-h" || arg == L"--help" || arg == L"/?") {
            options.help = true;
        } else if (arg == L"--game") {
            if (i + 1 >= argc) {
                error = L"--game needs a path";
                return false;
            }
            options.gamePath = argv[++i];
        } else if (arg == L"--dll") {
            if (i + 1 >= argc) {
                error = L"--dll needs a path";
                return false;
            }
            options.dllPath = argv[++i];
        } else if (arg.rfind(L"--game=", 0) == 0) {
            options.gamePath = arg.substr(7);
        } else if (arg.rfind(L"--dll=", 0) == 0) {
            options.dllPath = arg.substr(6);
        } else if (arg == L"-mod") {
            if (i + 1 >= argc) {
                error = L"-mod needs a mod name";
                return false;
            }
            options.gameArguments.push_back(arg);
            options.gameArguments.push_back(argv[++i]);
        } else if (!arg.empty() && arg[0] == L'-') {
            options.gameArguments.push_back(arg);
        } else if (options.gamePath.empty()) {
            options.gamePath = arg;
        } else {
            options.gameArguments.push_back(arg);
        }
    }

    return true;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE /*instance*/, HINSTANCE /*previous*/, LPWSTR /*commandLine*/,
                   int /*show*/) {
    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) {
        InitConsole();
        return Fail(kBadArgs, L"cannot parse the command line", FormatError(GetLastError()), true);
    }

    Options options;
    std::wstring parseError;
    const bool parsed = ParseArgs(argc, argv, options, parseError);
    LocalFree(argv);
    if (!parsed) {
        InitConsole();
        PrintUsage();
        return Fail(kBadArgs, parseError, L"", true);
    }
    if (options.help) {
        InitConsole();
        PrintUsage();
        return kOk;
    }

    g_dryRun = options.dryRun;
    InitConsole();
    const std::wstring banner = std::wstring(L"CK2SE launcher ") + kLauncherVersion +
                                (g_dryRun ? L" (dry run)" : L"");
    PrintOutputLine(g_theme.Paint(banner, g_dryRun ? L"1;33" : L"1;36"));
    PrintOutputLine(L"");

    const std::wstring selfPath = SelfPath();
    const std::wstring configPath = ck2se::launcher::LauncherConfigPath();
    ck2se::launcher::DiscoveryContext discovery;
    discovery.launcherPath = selfPath;
    discovery.explicitPath = options.gamePath;
    discovery.rememberedPath = LoadRememberedGame(configPath);
    discovery.steamLibraries = DiscoverSteamLibraries();
    discovery.allowPrompt = !options.dryRun && !options.noMessageBox;
    discovery.fileExists = [](const std::wstring& path) { return FileExists(path); };
    discovery.isDirectory = [](const std::wstring& path) {
        const DWORD attrs = GetFileAttributesW(path.c_str());
        return attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0;
    };
    discovery.prompt = [&selfPath]() { return PickGameExe(selfPath); };

    const ck2se::launcher::GamePathResolution resolution =
        ck2se::launcher::ResolveGamePath(discovery);
    if (resolution.origin == ck2se::launcher::GamePathOrigin::None) {
        const std::wstring searched =
            L"checked next to CK2SE.exe, its parent folder, the remembered gameExe in " +
            configPath + L", and the Steam libraries; pass --game <path> or extract CK2SE "
            L"into the game folder";
        if (resolution.promptAttempted) {
            return Fail(kGameMissing, L"no game executable chosen in the file picker", searched,
                        !options.noMessageBox);
        }
        std::wstring detail = searched;
        if (options.dryRun || options.noMessageBox) {
            detail += L" (the game picker is disabled by --dry-run and --no-messagebox)";
        }
        return Fail(kGameMissing, L"game executable not found", detail, !options.noMessageBox);
    }
    if (resolution.origin == ck2se::launcher::GamePathOrigin::FilePicker &&
        _wcsicmp(BaseName(resolution.path).c_str(), kGameExeName) != 0) {
        return Fail(kGameMissing,
                    L"selected file is not " + std::wstring(kGameExeName) + L": " + resolution.path,
                    L"choose the CK2 game executable CK2game.exe", !options.noMessageBox);
    }
    std::wstring gamePath = resolution.path;
    gamePath = FullPath(gamePath);
    const DWORD gameAttrs = GetFileAttributesW(gamePath.c_str());
    if (gameAttrs != INVALID_FILE_ATTRIBUTES && (gameAttrs & FILE_ATTRIBUTE_DIRECTORY)) {
        gamePath = JoinPath(gamePath, kGameExeName);
    }
    if (!FileExists(gamePath)) {
        return Fail(kGameMissing, L"game executable not found: " + gamePath,
                    L"pass --game <path>, extract CK2SE into the game folder, or check the Steam "
                    L"library",
                    !options.noMessageBox);
    }
    const std::wstring gameDir = DirName(gamePath);

    std::wstring dllPath = options.dllPath;
    if (dllPath.empty()) {
        if (selfPath.empty()) {
            return Fail(kDllMissing, L"cannot determine this launcher's own path", L"",
                        !options.noMessageBox);
        }
        dllPath = JoinPath(DirName(selfPath), kCoreDllName);
    }
    dllPath = FullPath(dllPath);
    if (!FileExists(dllPath)) {
        return Fail(kDllMissing, L"core DLL not found: " + dllPath,
                    L"run ck2se build, or pass --dll <path>",
                    !options.noMessageBox);
    }

    PeInfo gameInfo;
    PeInfo dllInfo;
    std::wstring peError;
    if (!InspectPe(gamePath, gameInfo, peError)) {
        return Fail(kBadImage, L"game executable is not a usable PE image: " + gamePath, peError,
                    !options.noMessageBox);
    }
    if (!InspectPe(dllPath, dllInfo, peError)) {
        return Fail(kBadImage, L"core DLL is not a usable PE image: " + dllPath, peError,
                    !options.noMessageBox);
    }
    if (!gameInfo.is64 || !dllInfo.is64) {
        return Fail(kBadImage, L"architecture mismatch",
                    std::wstring(L"game is ") + (gameInfo.is64 ? L"x64" : L"x86") +
                        L", core is " + (dllInfo.is64 ? L"x64" : L"x86") +
                        L"; both must be x64",
                    !options.noMessageBox);
    }
    if (!dllInfo.isDll) {
        return Fail(kBadImage, L"core file is not a DLL (IMAGE_FILE_DLL is clear): " + dllPath,
                    L"", !options.noMessageBox);
    }
    if (gameInfo.subsystem != IMAGE_SUBSYSTEM_WINDOWS_GUI) {
        PrintWarn(L"game image is not a Windows GUI subsystem binary");
    }
    if (_wcsicmp(BaseName(gamePath).c_str(), kGameExeName) != 0) {
        PrintWarn(std::wstring(L"game image is not named ") + kGameExeName);
    }
    if (resolution.origin == ck2se::launcher::GamePathOrigin::FilePicker) {
        std::wstring saveError;
        if (SaveRememberedGame(configPath, gamePath, saveError)) {
            PrintField(L"remembered: ", configPath);
        } else {
            PrintWarn(L"game path not remembered: " + saveError);
        }
    }

    PrintField(L"source:  ", ck2se::launcher::GamePathOriginLabel(resolution.origin));
    PrintField(L"game:    ", gamePath);
    {
        wchar_t detail[160] = {};
        swprintf_s(detail, L"         %llu bytes, x64, subsystem %u, image base 0x%llx",
                   static_cast<unsigned long long>(gameInfo.fileSize),
                   static_cast<unsigned>(gameInfo.subsystem),
                   static_cast<unsigned long long>(gameInfo.imageBase));
        PrintDetail(detail);
    }
    PrintField(L"module:  ", dllPath);
    {
        wchar_t detail[96] = {};
        swprintf_s(detail, L"         %llu bytes, x64 DLL",
                   static_cast<unsigned long long>(dllInfo.fileSize));
        PrintDetail(detail);
    }
    PrintField(L"layout:  ",
               L"CK2SE may live inside the game folder; game files are never modified");
    const std::wstring userDir = ResolveLauncherUserDirectory(gameDir, options.gameArguments);
    const std::vector<std::wstring> logDirs = LauncherLogDirectories(userDir);
    const std::wstring logDisplay =
        logDirs.empty() ? std::wstring(L"ck2se\\logs\\CK2SE-<date>-<time>.log")
                        : JoinPath(logDirs[0], L"CK2SE-<date>-<time>.log");
    PrintField(L"log:     ", logDisplay);
    PrintDetail(L"         (one dated file per run under <CK2 user dir>\\ck2se\\logs; "
                L"%LOCALAPPDATA%\\ck2se\\logs fallback)");

    const std::vector<ck2se::launcher::ProcessImage> processes = SnapshotProcesses();
    const unsigned long selfPid = static_cast<unsigned long>(GetCurrentProcessId());
    const unsigned long otherLauncher =
        ck2se::launcher::FindOtherLauncher(selfPath, processes, selfPid);
    if (otherLauncher != 0) {
        const ck2se::launcher::Refusal refusal =
            ck2se::launcher::OtherLauncherRefusal(otherLauncher, selfPath);
        if (g_dryRun) {
            PrintWarn(refusal.title + L"; a real launch would refuse");
        } else {
            return Fail(kAlreadyRunning, refusal.title, refusal.detail, !options.noMessageBox);
        }
    }
    const ck2se::launcher::RunningGame running =
        ck2se::launcher::FindRunningGame(gamePath, processes, &CoreLoadedIn);
    if (running.state != ck2se::launcher::RunningGameState::None) {
        const ck2se::launcher::Refusal refusal =
            ck2se::launcher::RunningGameRefusal(running, gamePath);
        if (g_dryRun) {
            PrintWarn(refusal.title + L"; a real launch would refuse");
        } else {
            return Fail(kAlreadyRunning, refusal.title, refusal.detail, !options.noMessageBox);
        }
    }

    const ck2se::launcher::PrerequisiteFileSystem prerequisiteFs =
        ck2se::launcher::Win32PrerequisiteFileSystem();
    const ck2se::launcher::EnvironmentReader readEnvironment =
        ck2se::launcher::Win32EnvironmentReader();
    const ck2se::launcher::RegistryValueReader readRegistry = &ReadRegistryTextValue;
    const bool simulateDotnet = ck2se::launcher::SimulatesDotnetMissing(options.simulateMissing);
    const bool simulateWebView2 =
        ck2se::launcher::SimulatesWebView2Missing(options.simulateMissing);
    auto printDryRun = [](const std::wstring& text) {
        std::fwprintf(stdout, L"%ls %ls\n", g_theme.Paint(L"[dry-run]", L"35").c_str(),
                      text.c_str());
    };
    auto printSimulatedDryRun = [&](const wchar_t* label,
                                    const ck2se::launcher::PrerequisiteFlow& flow) {
        for (const std::wstring& line : ck2se::launcher::SimulatedMissingDryRunLines(flow)) {
            printDryRun(std::wstring(L"simulate [") + label + L"] " + line);
        }
    };

    if (g_dryRun) {
        const ck2se::launcher::PrerequisiteFlow dotnetFlow = ck2se::launcher::DotnetFlow();
        if (simulateDotnet) {
            PrintWarn(L"the .NET 10 runtime is missing: " +
                      std::wstring(ck2se::launcher::kSimulatedMissingReason) +
                      L"; a real launch would offer to install it from " +
                      ck2se::launcher::kDotnetInstallerUrl +
                      L" and refuse to start without it");
            printSimulatedDryRun(L"dotnet", dotnetFlow);
        } else {
            const ck2se::launcher::DotnetRuntimeCheck dotnet =
                ck2se::launcher::CheckDotnetRuntime(prerequisiteFs, readEnvironment);
            if (dotnet.present) {
                PrintField(L"runtime: ", dotnet.Summary());
            } else {
                PrintWarn(L"the .NET 10 runtime is missing: " + dotnet.reason +
                          L"; a real launch would offer to install it from " +
                          ck2se::launcher::kDotnetInstallerUrl +
                          L" and refuse to start without it");
            }
        }
        const ck2se::launcher::PrerequisiteFlow webview2Flow =
            ck2se::launcher::WebView2Flow();
        if (simulateWebView2) {
            PrintWarn(L"the WebView2 Runtime is missing: " +
                      std::wstring(ck2se::launcher::kSimulatedMissingReason) +
                      L"; a real launch would offer to install it from " +
                      ck2se::launcher::kWebView2BootstrapperUrl +
                      L" and refuse to start without it");
            printSimulatedDryRun(L"webview2", webview2Flow);
        } else {
            const ck2se::launcher::WebView2RuntimeCheck webview2 =
                ck2se::launcher::CheckWebView2Runtime(readRegistry);
            if (webview2.present) {
                PrintField(L"webview: ", webview2.Summary());
            } else {
                PrintWarn(L"the WebView2 Runtime is missing: " + webview2.reason +
                          L"; a real launch would offer to install it from " +
                          ck2se::launcher::kWebView2BootstrapperUrl +
                          L" and refuse to start without it");
            }
        }
    } else {
        const bool canPrompt = g_ownConsole && !options.noMessageBox;
        auto askYesNo = [](const std::wstring& prompt) {
            return MessageBoxW(nullptr, prompt.c_str(), ck2se::launcher::kLauncherDialogTitle,
                               MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON1) == IDYES;
        };
        auto printSimulatedPromptToStderr = [](const wchar_t* label,
                                               const ck2se::launcher::PrerequisiteFlow& flow) {
            std::fwprintf(stderr, L"simulate [%ls] dialog title: %ls\n", label,
                          ck2se::launcher::kLauncherDialogTitle);
            std::fwprintf(stderr, L"simulate [%ls] dialog text: %ls\n", label,
                          flow.prompt(ck2se::launcher::kSimulatedMissingReason).c_str());
            std::fflush(stderr);
        };
        auto downloadInstaller = [](const wchar_t* url, const wchar_t* fileName,
                                    std::wstring& error) {
            const std::wstring path = TempInstallerPath(fileName);
            PrintField(L"install: ", std::wstring(L"downloading ") + url);
            return DownloadPrerequisiteInstaller(url, path, error);
        };
        auto runInstaller = [](const wchar_t* fileName, std::wstring& error) {
            const std::wstring path = TempInstallerPath(fileName);
            PrintField(L"install: ", L"running " + path);
            return RunPrerequisiteInstaller(path, error);
        };
        auto cleanupInstaller = [](const wchar_t* fileName) {
            const std::wstring path = TempInstallerPath(fileName);
            if (!path.empty()) DeleteFileW(path.c_str());
        };

        const ck2se::launcher::PrerequisiteFlow dotnetFlow = ck2se::launcher::DotnetFlow();
        ck2se::launcher::PrerequisiteCallbacks dotnetCallbacks;
        dotnetCallbacks.simulated = simulateDotnet;
        dotnetCallbacks.check = [&](std::wstring& reason) {
            if (simulateDotnet) {
                reason = ck2se::launcher::kSimulatedMissingReason;
                return false;
            }
            const ck2se::launcher::DotnetRuntimeCheck check =
                ck2se::launcher::CheckDotnetRuntime(prerequisiteFs, readEnvironment);
            if (!check.present) {
                reason = check.reason;
                return false;
            }
            PrintField(L"runtime: ", check.Summary());
            return true;
        };
        if (canPrompt) dotnetCallbacks.ask = askYesNo;
        dotnetCallbacks.download = downloadInstaller;
        dotnetCallbacks.runInstaller = runInstaller;
        dotnetCallbacks.cleanup = cleanupInstaller;
        const ck2se::launcher::PrerequisiteOutcome dotnet =
            ck2se::launcher::RunPrerequisiteFlow(dotnetFlow, dotnetCallbacks);
        if (!dotnet.present) {
            if (simulateDotnet && !canPrompt) {
                printSimulatedPromptToStderr(L"dotnet", dotnetFlow);
            }
            return Fail(kPrerequisiteMissing, dotnet.what, dotnet.detail, !options.noMessageBox);
        }

        const ck2se::launcher::PrerequisiteFlow webview2Flow = ck2se::launcher::WebView2Flow();
        ck2se::launcher::PrerequisiteCallbacks webview2Callbacks;
        webview2Callbacks.simulated = simulateWebView2;
        webview2Callbacks.check = [&](std::wstring& reason) {
            if (simulateWebView2) {
                reason = ck2se::launcher::kSimulatedMissingReason;
                return false;
            }
            const ck2se::launcher::WebView2RuntimeCheck check =
                ck2se::launcher::CheckWebView2Runtime(readRegistry);
            if (!check.present) {
                reason = check.reason;
                return false;
            }
            PrintField(L"webview: ", check.Summary());
            return true;
        };
        if (canPrompt) webview2Callbacks.ask = askYesNo;
        webview2Callbacks.download = downloadInstaller;
        webview2Callbacks.runInstaller = runInstaller;
        webview2Callbacks.cleanup = cleanupInstaller;
        const ck2se::launcher::PrerequisiteOutcome webview2 =
            ck2se::launcher::RunPrerequisiteFlow(webview2Flow, webview2Callbacks);
        if (!webview2.present) {
            if (simulateWebView2 && !canPrompt) {
                printSimulatedPromptToStderr(L"webview2", webview2Flow);
            }
            return Fail(kPrerequisiteMissing, webview2.what, webview2.detail,
                        !options.noMessageBox);
        }
    }

    HMODULE kernel32 = GetModuleHandleW(L"kernel32.dll");
    if (!kernel32) {
        return Fail(kCreateProcessFailed, L"cannot get kernel32.dll in this process",
                    FormatError(GetLastError()), !options.noMessageBox);
    }
    auto loadLibraryW = reinterpret_cast<LPTHREAD_START_ROUTINE>(
        GetProcAddress(kernel32, "LoadLibraryW"));
    if (!loadLibraryW) {
        return Fail(kCreateProcessFailed, L"kernel32!LoadLibraryW not found",
                    FormatError(GetLastError()), !options.noMessageBox);
    }
    {
        wchar_t line[160] = {};
        swprintf_s(line, L"kernel32!LoadLibraryW = 0x%llx",
                   static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(loadLibraryW)));
        PrintField(L"inject:  ", line);
    }
    PrintDetail(L"         (system DLL bases are shared across processes within one boot)");

    const size_t remoteBytes = (dllPath.size() + 1) * sizeof(wchar_t);

    std::wstring commandLine = QuoteArgument(gamePath);
    for (const std::wstring& argument : options.gameArguments) {
        commandLine.push_back(L' ');
        commandLine += QuoteArgument(argument);
    }
    if (!options.gameArguments.empty()) {
        wchar_t line[128] = {};
        swprintf_s(line, L"%zu argument(s) passed through to the game",
                   options.gameArguments.size());
        PrintField(L"args:    ", line);
    }
    PrintField(L"launch:  ", commandLine);

    if (g_dryRun) {
        PrintOutputLine(L"");
        printDryRun(FormatW(L"would: CreateProcessW(%ls, CREATE_SUSPENDED)", commandLine.c_str()));
        printDryRun(
            FormatW(L"would: VirtualAllocEx(%zu bytes) + WriteProcessMemory", remoteBytes));
        printDryRun(
            FormatW(L"would: CreateRemoteThread(LoadLibraryW, \"%ls\")", dllPath.c_str()));
        printDryRun(FormatW(L"would: wait %lu ms, require a non-zero module base,",
                            static_cast<unsigned long>(kLoadTimeoutMs)));
        printDryRun(FormatW(
            L"would: wait up to %lu ms for Local\\CK2SE.Core.Ready.<pid> or Failed.<pid>,",
            static_cast<unsigned long>(ck2se::kInitSignalTimeoutMs)));
        printDryRun(L"would: ResumeThread (also on failure or timeout), follow the dated core log "
                    L"under ck2se\\logs and exit with the game");
        PrintOutputLine(g_theme.Paint(L"checks passed; nothing was launched", L"1;32"));
        return kOk;
    }

    std::vector<std::wstring> existingLogs;
    for (const std::wstring& dir : logDirs) {
        const std::vector<std::wstring> files = ListCoreLogFiles(dir);
        existingLogs.insert(existingLogs.end(), files.begin(), files.end());
    }

    STARTUPINFOW si = {};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi = {};
    if (!CreateProcessW(gamePath.c_str(), commandLine.data(), nullptr, nullptr, FALSE,
                        CREATE_SUSPENDED | CREATE_UNICODE_ENVIRONMENT, nullptr, gameDir.c_str(),
                        &si, &pi)) {
        return Fail(kCreateProcessFailed, L"CreateProcessW failed for " + gamePath,
                    FormatError(GetLastError()), !options.noMessageBox);
    }
    {
        wchar_t line[128] = {};
        swprintf_s(line, L"suspended pid %lu, main thread %lu",
                   static_cast<unsigned long>(pi.dwProcessId),
                   static_cast<unsigned long>(pi.dwThreadId));
        PrintField(L"launch:  ", line);
    }

    ck2se::InitSignalHandles signals;
    int result = kOk;
    std::wstring coreLogPath;
    try {
        const bool signalsCreated = ck2se::CreateInitSignalEvents(pi.dwProcessId, signals);
        if (!signalsCreated) {
            wchar_t line[192] = {};
            swprintf_s(line,
                       L"could not create the init signal events (win32 %lu); "
                       L"resuming without waiting for the core",
                       static_cast<unsigned long>(GetLastError()));
            PrintField(L"init:    ", line);
        }

        auto abortProcess = [&](int code, const std::wstring& what, const std::wstring& detail) {
            TerminateProcess(pi.hProcess, 1);
            ck2se::CloseInitSignalEvents(signals);
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
            return Fail(code, what, detail, !options.noMessageBox);
        };

        void* remote = VirtualAllocEx(pi.hProcess, nullptr, remoteBytes,
                                      MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (!remote) {
            return abortProcess(kRemoteAllocFailed, L"VirtualAllocEx failed in the target",
                                FormatError(GetLastError()));
        }
        SIZE_T written = 0;
        if (!WriteProcessMemory(pi.hProcess, remote, dllPath.c_str(), remoteBytes, &written) ||
            written != remoteBytes) {
            const DWORD error = GetLastError();
            VirtualFreeEx(pi.hProcess, remote, 0, MEM_RELEASE);
            return abortProcess(kRemoteWriteFailed, L"WriteProcessMemory failed",
                                FormatError(error));
        }
        {
            wchar_t line[192] = {};
            swprintf_s(line, L"%zu-byte module path at 0x%llx in the target", remoteBytes,
                       static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(remote)));
            PrintField(L"inject:  ", line);
        }

        HANDLE thread =
            CreateRemoteThread(pi.hProcess, nullptr, 0, loadLibraryW, remote, 0, nullptr);
        if (!thread) {
            const DWORD error = GetLastError();
            VirtualFreeEx(pi.hProcess, remote, 0, MEM_RELEASE);
            return abortProcess(kRemoteThreadFailed, L"CreateRemoteThread failed",
                                FormatError(error));
        }

        const DWORD wait = WaitForSingleObject(thread, kLoadTimeoutMs);
        if (wait != WAIT_OBJECT_0) {
            CloseHandle(thread);
            VirtualFreeEx(pi.hProcess, remote, 0, MEM_RELEASE);
            return abortProcess(
                kLoadTimedOut, L"the injection thread did not finish",
                wait == WAIT_TIMEOUT ? L"timed out after 60 s"
                                     : L"wait failed: " + FormatError(GetLastError()));
        }

        DWORD exitCode = 0;
        GetExitCodeThread(thread, &exitCode);
        CloseHandle(thread);
        VirtualFreeEx(pi.hProcess, remote, 0, MEM_RELEASE);

        uint64_t remoteBase = 0;
        bool loaded = FindRemoteModule(pi.dwProcessId, kCoreDllName, remoteBase);
        if (!loaded) {
            loaded = WaitForRemoteModule(pi.dwProcessId, kCoreDllName, remoteBase,
                                         kModuleVisibleWaitMs);
        }
        if (!loaded) {
            return abortProcess(
                kLoadFailed,
                L"LoadLibraryW did not load " + std::wstring(kCoreDllName) + L" into the target",
                FormatW(L"thread exit code %lu (0x%lx), module not visible after %lu ms. "
                        L"A nonzero exit code is the HMODULE LoadLibraryW returned, so the "
                        L"load succeeded but the module list could not be read; otherwise "
                        L"check that the DLL has no unresolved import and that your "
                        L"antivirus did not block it.",
                        static_cast<unsigned long>(exitCode),
                        static_cast<unsigned long>(exitCode),
                        static_cast<unsigned long>(kModuleVisibleWaitMs)));
        }
        {
            wchar_t line[192] = {};
            swprintf_s(line, L"%ls at 0x%llx (thread exit code 0x%lx)", kCoreDllName,
                       static_cast<unsigned long long>(remoteBase),
                       static_cast<unsigned long>(exitCode));
            PrintField(L"inject:  ", line);
        }
        PrintField(L"core:    ", FormatW(L"pid %lu, log dir %ls",
                                          static_cast<unsigned long>(pi.dwProcessId),
                                          logDirs.empty() ? L"(unresolved)" : logDirs[0].c_str()));

        if (signalsCreated) {
            const ULONGLONG signalStart = GetTickCount64();
            const ck2se::InitSignalResult signal =
                ck2se::WaitForInitSignal(signals, ck2se::kInitSignalTimeoutMs);
            const ULONGLONG signalMs = GetTickCount64() - signalStart;
            switch (signal) {
                case ck2se::InitSignalResult::Ready: {
                    wchar_t line[256] = {};
                    swprintf_s(line,
                               L"core signaled ready after %llu ms (core plugins are "
                               L"loaded); resuming the game",
                               static_cast<unsigned long long>(signalMs));
                    PrintField(L"init:    ", line);
                    break;
                }
                case ck2se::InitSignalResult::Failed: {
                    wchar_t line[256] = {};
                    swprintf_s(line,
                               L"core signaled failure after %llu ms (see the core log); "
                               L"resuming the game anyway",
                               static_cast<unsigned long long>(signalMs));
                    PrintField(L"init:    ", line);
                    break;
                }
                case ck2se::InitSignalResult::TimedOut: {
                    wchar_t line[192] = {};
                    swprintf_s(line,
                               L"no core signal within %lu ms; resuming the game "
                               L"anyway",
                               static_cast<unsigned long>(ck2se::kInitSignalTimeoutMs));
                    PrintField(L"init:    ", line);
                    break;
                }
            }
            ck2se::CloseInitSignalEvents(signals);
        }
        coreLogPath = WaitForNewCoreLog(logDirs, existingLogs, pi.hProcess, 5000);
        if (!coreLogPath.empty()) {
            PrintField(L"core log:", coreLogPath);
        } else {
            PrintWarn(L"the dated core log under ck2se\\logs did not appear");
        }

        const DWORD previous = ResumeThread(pi.hThread);
        if (previous == static_cast<DWORD>(-1)) {
            return abortProcess(kResumeFailed, L"ResumeThread failed", FormatError(GetLastError()));
        }
        {
            wchar_t line[160] = {};
            swprintf_s(line, L"game main thread running (previous suspend count %lu)",
                       static_cast<unsigned long>(previous));
            PrintField(L"resume:  ", line);
        }
    } catch (const std::bad_alloc&) {
        TerminateProcess(pi.hProcess, 1);
        ck2se::CloseInitSignalEvents(signals);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        return Fail(kCreateProcessFailed,
                    L"the launcher ran out of memory while starting the game",
                    L"the suspended game was terminated", !options.noMessageBox);
    }

    PrintOutputLine(L"");
    PrintField(L"wait:    ", L"the game is running; following the core log until it exits");
    PrintOutputLine(L"");
    ck2se::launcher::LogPresenter presenter(g_theme, options.timestamps);
    FollowCoreLog(coreLogPath, pi.hProcess, presenter);
    DWORD gameExit = 0;
    GetExitCodeProcess(pi.hProcess, &gameExit);
    const std::wstring exitLine =
        L"game exited with code " + std::to_wstring(static_cast<unsigned long>(gameExit));
    PrintOutputLine(L"");
    PrintOutputLine(g_theme.Paint(exitLine, gameExit == 0 ? L"32" : L"1;33"));
    result = static_cast<int>(gameExit);

    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return result;
}
