#include "user_directory.h"

#include "host_image.h"
#include "log.h"

#include <windows.h>
#include <shlobj.h>

#include <algorithm>
#include <atomic>
#include <cstring>
#include <cwchar>
#include <cwctype>
#include <mutex>
#include <vector>

namespace ck2se {
namespace {

constexpr std::uintptr_t kUserDirectoryRva = 0x1855808;

constexpr DWORD kEnvironmentValueMax = 32768;
constexpr std::size_t kMaxUserDirFileBytes = 4096;
constexpr std::size_t kMaxPathChars = 32767;

std::mutex g_mutex;

bool g_useTestCommandLine = false;
std::wstring g_testCommandLine;
bool g_useTestGameDirectory = false;
std::wstring g_testGameDirectory;

GameUserDirectoryFn g_provider = nullptr;

std::wstring g_capturedGameValue;
std::atomic<bool> g_captureStarted{false};

std::atomic<bool> g_captureClosed{false};

DWORD WINAPI GameValueCaptureThread(LPVOID /*parameter*/) {
    const ULONGLONG deadline = GetTickCount64() + 15000;
    for (;;) {
        if (g_captureClosed.load()) return 0;
        std::wstring value;
        if (ReadHostUserDirectory(value)) {
            std::lock_guard<std::mutex> lock(g_mutex);
            if (!g_captureClosed.load() && g_capturedGameValue.empty()) {
                g_capturedGameValue = value;
            }
            return 0;
        }
        if (GetTickCount64() >= deadline) return 0;
        Sleep(1);
    }
}

bool g_userResolved = false;
bool g_userLogged = false;
UserDirResolution g_user;

bool g_modResolved = false;
bool g_modLogged = false;
UserDirResolution g_mod;

std::wstring JoinPath(const std::wstring& directory, const std::wstring& leaf) {
    if (directory.empty()) return leaf;
    if (leaf.empty()) return directory;
    const wchar_t last = directory.back();
    if (last == L'\\' || last == L'/') return directory + leaf;
    return directory + L"\\" + leaf;
}

std::wstring FullPath(const std::wstring& path) {
    if (path.empty()) return path;
    const DWORD needed = GetFullPathNameW(path.c_str(), 0, nullptr, nullptr);
    if (needed == 0) return path;
    std::vector<wchar_t> buffer(needed + 1);
    const DWORD written =
        GetFullPathNameW(path.c_str(), static_cast<DWORD>(buffer.size()), buffer.data(), nullptr);
    if (written == 0 || written >= buffer.size()) return path;
    return std::wstring(buffer.data(), written);
}

bool IsAbsolutePath(const std::wstring& path) {
    if (path.size() >= 3 && iswalpha(path[0]) && path[1] == L':' &&
        (path[2] == L'\\' || path[2] == L'/')) {
        return true;
    }
    return path.size() >= 2 && path[0] == L'\\' && path[1] == L'\\';
}

std::wstring ResolveAgainst(const std::wstring& baseDirectory, const std::wstring& path) {
    if (IsAbsolutePath(path)) return FullPath(path);
    return FullPath(JoinPath(baseDirectory, path));
}

std::wstring DirName(const std::wstring& path) {
    const std::size_t slash = path.find_last_of(L"\\/");
    if (slash == std::wstring::npos) return std::wstring();
    return path.substr(0, slash);
}

std::wstring Trim(std::wstring text) {
    const wchar_t* whitespace = L" \t\r\n";
    const std::size_t first = text.find_first_not_of(whitespace);
    if (first == std::wstring::npos) return std::wstring();
    const std::size_t last = text.find_last_not_of(whitespace);
    return text.substr(first, last - first + 1);
}

bool LooksLikePath(const std::wstring& path) {
    if (path.empty() || path.size() > kMaxPathChars) return false;
    for (const wchar_t ch : path) {
        if (ch == L'\0' || ch < 0x20) return false;
    }
    return IsAbsolutePath(path);
}

bool IsDirectory(const std::wstring& path) {
    if (path.empty()) return false;
    const DWORD attributes = GetFileAttributesW(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES &&
           (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

std::wstring HostExecutableDirectory() {
    std::vector<wchar_t> buffer(MAX_PATH);
    for (int attempt = 0; attempt < 8; ++attempt) {
        const DWORD length =
            GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        if (length > 0 && length < buffer.size()) {
            return DirName(std::wstring(buffer.data(), length));
        }
        buffer.resize(buffer.size() * 2);
    }
    return std::wstring();
}

const std::wstring& GameDirectory() {
    if (g_useTestGameDirectory) return g_testGameDirectory;
    static const std::wstring directory = HostExecutableDirectory();
    return directory;
}

std::wstring CommandLineForParsing() {
    if (g_useTestCommandLine) return g_testCommandLine;
    const wchar_t* commandLine = GetCommandLineW();
    return commandLine != nullptr ? std::wstring(commandLine) : std::wstring();
}

std::vector<std::wstring> SplitCommandLine(const std::wstring& commandLine) {
    std::vector<std::wstring> tokens;
    std::wstring current;
    bool inQuotes = false;
    bool hasText = false;
    for (const wchar_t ch : commandLine) {
        if (ch == L'"') {
            inQuotes = !inQuotes;
            hasText = true;
        } else if (!inQuotes && (ch == L' ' || ch == L'\t')) {
            if (hasText) {
                tokens.push_back(current);
                current.clear();
                hasText = false;
            }
        } else {
            current.push_back(ch);
            hasText = true;
        }
    }
    if (hasText) tokens.push_back(current);
    return tokens;
}

bool StartsWithNoCase(const std::wstring& text, const wchar_t* prefix) {
    return _wcsnicmp(text.c_str(), prefix, wcslen(prefix)) == 0;
}

std::wstring UserDirFromCommandLine() {
    const std::vector<std::wstring> tokens = SplitCommandLine(CommandLineForParsing());
    for (std::size_t index = 0; index < tokens.size(); ++index) {
        const std::wstring& token = tokens[index];
        std::size_t valueAt = std::wstring::npos;
        if (StartsWithNoCase(token, L"-userdir=")) {
            valueAt = 9;
        } else if (StartsWithNoCase(token, L"userdir=")) {
            valueAt = 8;
        } else if (_wcsicmp(token.c_str(), L"-userdir") == 0 ||
                   _wcsicmp(token.c_str(), L"userdir") == 0) {
            if (index + 1 < tokens.size()) return tokens[index + 1];
            continue;
        }
        if (valueAt != std::wstring::npos) {
            const std::wstring value = token.substr(valueAt);
            if (!value.empty()) return value;
        }
    }
    return std::wstring();
}

std::wstring DecodeText(const std::string& bytes) {
    std::size_t offset = 0;
    if (bytes.size() >= 3 && static_cast<unsigned char>(bytes[0]) == 0xEF &&
        static_cast<unsigned char>(bytes[1]) == 0xBB &&
        static_cast<unsigned char>(bytes[2]) == 0xBF) {
        offset = 3;
    }
    if (bytes.size() <= offset) return std::wstring();
    const char* data = bytes.data() + offset;
    const int length = static_cast<int>(bytes.size() - offset);
    UINT codePage = CP_UTF8;
    DWORD flags = MB_ERR_INVALID_CHARS;
    int wideLength = MultiByteToWideChar(codePage, flags, data, length, nullptr, 0);
    if (wideLength <= 0) {
        codePage = CP_ACP;
        flags = 0;
        wideLength = MultiByteToWideChar(codePage, flags, data, length, nullptr, 0);
    }
    if (wideLength <= 0) return std::wstring();
    std::wstring wide(static_cast<std::size_t>(wideLength), L'\0');
    MultiByteToWideChar(codePage, flags, data, length, wide.data(), wideLength);
    return wide;
}

bool ReadFirstLine(const std::wstring& path, std::wstring& out) {
    out.clear();
    const HANDLE file =
        CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                    OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;

    std::string bytes;
    char buffer[kMaxUserDirFileBytes];
    DWORD read = 0;
    while (bytes.size() < kMaxUserDirFileBytes) {
        const DWORD ask = static_cast<DWORD>(kMaxUserDirFileBytes - bytes.size());
        if (!ReadFile(file, buffer, ask, &read, nullptr) || read == 0) break;
        bytes.append(buffer, read);
    }
    CloseHandle(file);
    if (bytes.empty()) return false;

    const std::wstring text = DecodeText(bytes);
    if (text.empty()) return false;
    const std::size_t newline = text.find(L'\n');
    std::wstring line = newline == std::wstring::npos ? text : text.substr(0, newline);
    line = Trim(line);
    if (line.size() >= 2 && line.front() == L'"' && line.back() == L'"') {
        line = Trim(line.substr(1, line.size() - 2));
    }
    if (line.empty()) return false;
    out = line;
    return true;
}

bool DocumentsUserDirectory(std::wstring& out) {
    wchar_t documents[MAX_PATH] = {};
    const HRESULT result =
        SHGetFolderPathW(nullptr, CSIDL_PERSONAL, nullptr, SHGFP_TYPE_CURRENT, documents);
    if (FAILED(result) || documents[0] == L'\0') return false;
    std::wstring directory = JoinPath(documents, L"Paradox Interactive");
    directory = JoinPath(directory, L"Crusader Kings II");
    out = FullPath(directory);
    return !out.empty();
}

UserDirResolution ComputeUserDirectory() {
    UserDirResolution answer;

    if (!g_capturedGameValue.empty() && LooksLikePath(g_capturedGameValue)) {
        if (IsDirectory(g_capturedGameValue)) {
            answer.path = FullPath(g_capturedGameValue);
            answer.source = UserDirSource::Game;
            return answer;
        }
        LogWrite(LogLevel::Warn,
                 "user directory: the game's published value is not a directory - falling "
                 "back: %s",
                 ToUtf8(g_capturedGameValue).c_str());
    }
    if (!g_captureClosed.load() && g_provider != nullptr) {
        std::wstring gameValue;
        if (g_provider(gameValue) && LooksLikePath(gameValue)) {
            if (IsDirectory(gameValue)) {
                answer.path = FullPath(gameValue);
                answer.source = UserDirSource::Game;
                return answer;
            }
            LogWrite(LogLevel::Warn,
                     "user directory: the game's published value is not a directory - falling "
                     "back: %s",
                     ToUtf8(gameValue).c_str());
        }
    }

    const std::wstring gameDirectory = GameDirectory();

    const std::wstring commandLineValue = UserDirFromCommandLine();
    if (!commandLineValue.empty()) {
        answer.path = ResolveAgainst(gameDirectory, commandLineValue);
        answer.source = UserDirSource::CommandLine;
        return answer;
    }

    std::wstring fileValue;
    if (ReadFirstLine(JoinPath(gameDirectory, L"userdir.txt"), fileValue)) {
        answer.path = ResolveAgainst(gameDirectory, fileValue);
        answer.source = UserDirSource::UserDirFile;
        return answer;
    }

    if (DocumentsUserDirectory(answer.path)) {
        answer.source = UserDirSource::Documents;
        return answer;
    }

    answer.source = UserDirSource::None;
    return answer;
}

const char* SourceLogName(UserDirSource source) {
    switch (source) {
        case UserDirSource::Game:
            return "the game";
        case UserDirSource::Override:
            return "CK2SE_MOD_DIR";
        case UserDirSource::CommandLine:
            return "fallback: -userdir on the game command line";
        case UserDirSource::UserDirFile:
            return "fallback: userdir.txt next to the game executable";
        case UserDirSource::Documents:
            return "fallback: the Documents known folder";
        default:
            return "unresolved";
    }
}

UserDirResolution UserDirectoryLocked() {
    if (!g_userResolved) {
        g_user = ComputeUserDirectory();
        g_userResolved = true;
    }
    if (!g_userLogged && LogIsOpen()) {
        g_userLogged = true;
        if (g_user.source == UserDirSource::None) {
            LogWrite(LogLevel::Warn,
                     "user directory: could not be resolved - mod plugins and user config files "
                     "are unavailable");
        } else {
            LogWrite(LogLevel::Info, "user directory: %s (from %s)",
                     ToUtf8(g_user.path).c_str(), SourceLogName(g_user.source));
        }
    }
    return g_user;
}

UserDirResolution ModDirectoryLocked() {
    if (!g_modResolved) {
        wchar_t buffer[kEnvironmentValueMax] = {};
        const DWORD written = GetEnvironmentVariableW(L"CK2SE_MOD_DIR", buffer, kEnvironmentValueMax);
        if (written > 0 && written < kEnvironmentValueMax) {
            const std::wstring overridePath(buffer, written);
            if (!Trim(overridePath).empty()) {
                g_mod.path = FullPath(overridePath);
                g_mod.source = UserDirSource::Override;
            }
        }
        if (g_mod.source == UserDirSource::None) {
            const UserDirResolution user = UserDirectoryLocked();
            if (!user.path.empty()) {
                g_mod.path = FullPath(JoinPath(user.path, L"mod"));
                g_mod.source = user.source;
            }
        }
        g_modResolved = true;
    }

    if (!g_modLogged) {
        g_modLogged = true;
        if (g_mod.source == UserDirSource::None) {
            LogWrite(LogLevel::Info, "mod directory: unresolved - no mod plugins");
        } else if (g_mod.source == UserDirSource::Override) {
            LogWrite(LogLevel::Info,
                     "mod directory: %s (from CK2SE_MOD_DIR, overrode the game)",
                     ToUtf8(g_mod.path).c_str());
        } else {
            LogWrite(LogLevel::Info, "mod directory: %s (from %s)", ToUtf8(g_mod.path).c_str(),
                     SourceLogName(g_mod.source));
        }
    }
    return g_mod;
}

bool CopyHostStringBytes(std::uintptr_t rva, char* out, std::size_t capacity,
                         std::size_t& length) {
    length = 0;
    bool ok = false;
    __try {
        const auto base = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
        if (base == 0) return false;
        const auto address = reinterpret_cast<const unsigned char*>(base + rva);

        MEMORY_BASIC_INFORMATION info{};
        if (VirtualQuery(address, &info, sizeof(info)) == 0) return false;
        if (info.State != MEM_COMMIT || (info.Protect & (PAGE_NOACCESS | PAGE_GUARD)) != 0) {
            return false;
        }
        if (reinterpret_cast<std::uintptr_t>(info.AllocationBase) != base) return false;

        std::size_t stringCapacity = 0;
        std::size_t size = 0;
        const unsigned char* data = address;
        memcpy(&stringCapacity, address + 0x18, sizeof(stringCapacity));
        memcpy(&size, address + 0x10, sizeof(size));
        if (stringCapacity >= 0x10) {
            memcpy(&data, address, sizeof(data));
        } else {
            data = address;
        }
        std::size_t sizeAgain = 0;
        memcpy(&sizeAgain, address + 0x10, sizeof(sizeAgain));
        if (size == sizeAgain && size > 0 && size < capacity && stringCapacity >= size &&
            stringCapacity < 0x10000 && data != nullptr && memchr(data, 0, size) == nullptr) {
            memcpy(out, data, size);
            out[size] = '\0';
            if (out[size - 1] != '\0') length = size;
        }
        ok = length > 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    return ok;
}

bool ReadHostStringAtRva(std::uintptr_t rva, bool requireDirectory, std::wstring& out) {
    out.clear();
    char text[kMaxUserDirFileBytes];
    std::size_t length = 0;
    if (!CopyHostStringBytes(rva, text, sizeof(text), length)) return false;

    const int wideLength = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text,
                                               static_cast<int>(length), nullptr, 0);
    if (wideLength <= 0) return false;
    std::wstring wide(static_cast<std::size_t>(wideLength), L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, static_cast<int>(length),
                        wide.data(), wideLength);
    if (!LooksLikePath(wide)) return false;
    if (requireDirectory && !IsDirectory(wide)) return false;
    out = wide;
    return true;
}

}  // namespace

const char* UserDirSourceName(UserDirSource source) noexcept {
    switch (source) {
        case UserDirSource::Game:
            return "game";
        case UserDirSource::Override:
            return "ck2se_mod_dir";
        case UserDirSource::CommandLine:
            return "command_line";
        case UserDirSource::UserDirFile:
            return "userdir.txt";
        case UserDirSource::Documents:
            return "documents";
        default:
            return "none";
    }
}

void SetGameUserDirectoryProvider(GameUserDirectoryFn provider) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_provider = provider;
}

void StartGameUserDirectoryCapture() {
    if (g_captureStarted.exchange(true)) return;
    HANDLE thread = CreateThread(nullptr, 0, &GameValueCaptureThread, nullptr, 0, nullptr);
    if (thread != nullptr) CloseHandle(thread);
}

UserDirResolution ResolveUserDirectory() {
    std::lock_guard<std::mutex> lock(g_mutex);
    return UserDirectoryLocked();
}

UserDirResolution PeekUserDirectory() {
    std::lock_guard<std::mutex> lock(g_mutex);
    return ComputeUserDirectory();
}

UserDirResolution ResolveModDirectory() {
    std::lock_guard<std::mutex> lock(g_mutex);
    return ModDirectoryLocked();
}

bool ResolvedUserDirectoryIfKnown(std::wstring& out) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_userResolved) return false;
    out = g_user.path;
    return !out.empty();
}

bool WaitForGameUserDirectory(std::uint32_t timeoutMs) {
    const ULONGLONG deadline = GetTickCount64() + timeoutMs;
    for (;;) {
        GameUserDirectoryFn provider = nullptr;
        bool captured = false;
        bool closed = false;
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            captured = !g_capturedGameValue.empty() && LooksLikePath(g_capturedGameValue) &&
                       IsDirectory(g_capturedGameValue);
            provider = g_provider;
            closed = g_captureClosed.load();
        }
        if (captured) return true;
        if (closed) return false;
        if (provider != nullptr) {
            std::wstring value;
            if (provider(value) && LooksLikePath(value) && IsDirectory(value)) return true;
        }
        if (GetTickCount64() >= deadline) {
            std::lock_guard<std::mutex> lock(g_mutex);
            if (!g_capturedGameValue.empty() && LooksLikePath(g_capturedGameValue) &&
                IsDirectory(g_capturedGameValue)) {
                return true;
            }
            g_captureClosed.store(true);
            return false;
        }
        Sleep(2);
    }
}

bool ReadHostUserDirectory(std::wstring& out) {
    return ReadHostStringAtRva(kUserDirectoryRva, false, out);
}

bool ResolveActiveUserDirectory(std::wstring& out) {
    out.clear();
    std::wstring value;
    if (!ReadHostStringAtRva(kUserDirectoryRva, true, value)) return false;
    // The mod mount joins the folder with '/' (0x140D63C00#L45-L46); Windows accepts either form,
    // and FullPath gives one stable backslash form.
    for (wchar_t& ch : value) {
        if (ch == L'/') ch = L'\\';
    }
    std::wstring full = FullPath(value);
    if (full.empty()) return false;
    out = full;
    return true;
}

bool ReadHostUserDirectoryAtRvaForTests(std::uintptr_t rva, bool requireDirectory,
                                        std::wstring& out) {
    return ReadHostStringAtRva(rva, requireDirectory, out);
}

void SetUserDirectoryTestGameDirectory(const std::wstring& directory) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_useTestGameDirectory = true;
    g_testGameDirectory = directory;
}

void SetUserDirectoryTestCommandLine(const std::wstring& commandLine) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_useTestCommandLine = true;
    g_testCommandLine = commandLine;
}

void ResetUserDirectoryForTests() {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_capturedGameValue.clear();
    g_captureStarted.store(false);
    g_captureClosed.store(false);
    g_useTestCommandLine = false;
    g_testCommandLine.clear();
    g_useTestGameDirectory = false;
    g_testGameDirectory.clear();
    g_userResolved = false;
    g_userLogged = false;
    g_user = UserDirResolution{};
    g_modResolved = false;
    g_modLogged = false;
    g_mod = UserDirResolution{};
}

}  // namespace ck2se
