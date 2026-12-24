#include "plugin_loader_internal.h"

namespace ck2se {
namespace plugin_loader_detail {

std::wstring TrimSpaces(const std::wstring& text) {
    std::size_t first = 0;
    std::size_t last = text.size();
    while (first < last) {
        const wchar_t ch = text[first];
        if (ch != L' ' && ch != L'\t' && ch != L'\r' && ch != L'\n') break;
        ++first;
    }
    while (last > first) {
        const wchar_t ch = text[last - 1];
        if (ch != L' ' && ch != L'\t' && ch != L'\r' && ch != L'\n') break;
        --last;
    }
    return text.substr(first, last - first);
}

bool IsAbsolutePath(const std::wstring& path) {
    if (path.size() >= 2 && path[1] == L':' && iswalpha(static_cast<wint_t>(path[0])) != 0) {
        return true;
    }
    if (path.size() >= 2 && (path[0] == L'\\' || path[0] == L'/') &&
        (path[1] == L'\\' || path[1] == L'/')) {
        return true;  // UNC
    }
    return !path.empty() && (path[0] == L'\\' || path[0] == L'/');
}

std::wstring FullPath(const std::wstring& path) {
    const DWORD needed = GetFullPathNameW(path.c_str(), 0, nullptr, nullptr);
    if (needed == 0) return path;
    std::vector<wchar_t> buffer(static_cast<std::size_t>(needed) + 1, L'\0');
    const DWORD written = GetFullPathNameW(path.c_str(), needed + 1, buffer.data(), nullptr);
    if (written == 0) return path;
    std::wstring full(buffer.data(), written);
    while (full.size() > 3 && (full.back() == L'\\' || full.back() == L'/')) full.pop_back();
    return full;
}

std::wstring LeafName(const std::wstring& path) {
    const std::size_t slash = path.find_last_of(L"\\/");
    return slash == std::wstring::npos ? path : path.substr(slash + 1);
}

std::wstring ParentDirectory(const std::wstring& path) {
    const std::size_t slash = path.find_last_of(L"\\/");
    if (slash == std::wstring::npos) return std::wstring();
    std::wstring parent = path.substr(0, slash);
    if (parent.size() == 2 && parent[1] == L':') return parent + L"\\";
    return parent;
}

bool DirectoryExists(const std::wstring& path) {
    const DWORD attributes = GetFileAttributesW(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES &&
           (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

bool SamePath(const std::wstring& left, const std::wstring& right) {
    return _wcsicmp(left.c_str(), right.c_str()) == 0;
}

FileRead ReadSmallFile(const std::wstring& path, std::size_t maxBytes, std::string& bytes,
                       DWORD* errorOut = nullptr) {
    bytes.clear();
    if (errorOut != nullptr) *errorOut = 0;

    WIN32_FILE_ATTRIBUTE_DATA data{};
    if (GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data)) {
        const unsigned long long size =
            (static_cast<unsigned long long>(data.nFileSizeHigh) << 32) | data.nFileSizeLow;
        if (size > maxBytes) return FileRead::TooLarge;
    }

    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                              nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        const DWORD error = GetLastError();
        if (errorOut != nullptr) *errorOut = error;
        return (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND)
                   ? FileRead::Missing
                   : FileRead::Failed;
    }

    char chunk[4096];
    for (;;) {
        DWORD read = 0;
        if (!ReadFile(file, chunk, sizeof(chunk), &read, nullptr)) {
            if (errorOut != nullptr) *errorOut = GetLastError();
            CloseHandle(file);
            return FileRead::Failed;
        }
        if (read == 0) break;
        if (bytes.size() + read > maxBytes) {
            CloseHandle(file);
            bytes.clear();
            return FileRead::TooLarge;
        }
        bytes.append(chunk, read);
    }
    CloseHandle(file);
    return FileRead::Ok;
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
    const std::size_t remaining = bytes.size() - offset;
    if (remaining > static_cast<std::size_t>(INT_MAX)) return std::wstring();
    const int length = static_cast<int>(remaining);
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

bool ResolveModDescriptor(const std::wstring& descriptorPath, const std::wstring& baseDirectory,
                          ModDescriptor& out, bool quiet = false) {
    std::string bytes;
    switch (ReadSmallFile(descriptorPath, kMaxDescriptorBytes, bytes)) {
        case FileRead::Ok:
            break;
        case FileRead::TooLarge:
            if (!quiet) {
                LogWrite(LogLevel::Warn,
                         "plugins: mod descriptor %s is larger than %zu byte(s) - skipped",
                         ToUtf8(descriptorPath).c_str(), kMaxDescriptorBytes);
            }
            return false;
        case FileRead::Missing:
        case FileRead::Failed:
            if (!quiet) {
                LogWrite(LogLevel::Warn, "plugins: mod descriptor %s could not be read - skipped",
                         ToUtf8(descriptorPath).c_str());
            }
            return false;
    }

    const std::wstring text = DecodeText(bytes);
    std::wstring pathValue;
    std::wstring nameValue;
    std::size_t start = 0;
    while (start <= text.size()) {
        const std::size_t newline = text.find(L'\n', start);
        const std::size_t end = newline == std::wstring::npos ? text.size() : newline;
        const std::wstring line = TrimSpaces(text.substr(start, end - start));
        start = end + 1;

        if (line.empty() || line[0] == L'#') continue;
        const std::size_t equals = line.find(L'=');
        if (equals == std::wstring::npos) continue;

        const std::wstring key = TrimSpaces(line.substr(0, equals));
        std::wstring value = TrimSpaces(line.substr(equals + 1));
        if (value.size() >= 2 && value.front() == L'"' && value.back() == L'"') {
            value = value.substr(1, value.size() - 2);
        }

        if (_wcsicmp(key.c_str(), L"path") == 0) {
            pathValue = value;
        } else if (_wcsicmp(key.c_str(), L"name") == 0) {
            nameValue = value;
        }
    }

    if (pathValue.empty()) {
        if (quiet) return false;
        if (nameValue.empty()) {
            LogWrite(LogLevel::Warn, "plugins: mod descriptor %s has no path - skipped",
                     ToUtf8(descriptorPath).c_str());
        } else {
            LogWrite(LogLevel::Warn, "plugins: mod '%s': descriptor has no path - skipped",
                     ToUtf8(nameValue).c_str());
        }
        return false;
    }

    std::wstring directory =
        IsAbsolutePath(pathValue) ? pathValue : JoinPath(baseDirectory, pathValue);
    directory = FullPath(directory);

    const std::wstring folderName = LeafName(directory);
    const std::string label = ToUtf8(nameValue.empty() ? folderName : nameValue);

    if (!DirectoryExists(directory)) {
        if (!quiet) {
            LogWrite(LogLevel::Warn, "plugins: mod '%s': directory %s does not exist - skipped",
                     label.c_str(), ToUtf8(directory).c_str());
        }
        return false;
    }

    out.descriptorPath = descriptorPath;
    out.directory = directory;
    out.folderName = folderName;
    out.name = label;
    return true;
}

void SortFileNames(std::vector<std::wstring>& names) {
    std::sort(names.begin(), names.end(), [](const std::wstring& left, const std::wstring& right) {
        const int folded = _wcsicmp(left.c_str(), right.c_str());
        if (folded != 0) return folded < 0;
        return left < right;
    });
}

std::vector<ModDescriptor> ReadModDescriptors(const std::wstring& modDirectory,
                                              const std::wstring& baseDirectory,
                                              bool quiet = false) {
    std::vector<ModDescriptor> descriptors;

    std::vector<std::wstring> fileNames;
    WIN32_FIND_DATAW found{};
    const std::wstring pattern = JoinPath(modDirectory, L"*.mod");
    HANDLE search = FindFirstFileW(pattern.c_str(), &found);
    if (search == INVALID_HANDLE_VALUE) {
        const DWORD error = GetLastError();
        if (quiet) {
            return descriptors;
        }
        if (error == ERROR_FILE_NOT_FOUND) {
            LogWrite(LogLevel::Info, "plugins: no .mod descriptors in %s - no mod plugins",
                     ToUtf8(modDirectory).c_str());
        } else {
            LogWrite(LogLevel::Warn, "plugins: cannot list %s (win32 %lu) - no mod plugins",
                     ToUtf8(modDirectory).c_str(), static_cast<unsigned long>(error));
        }
        return descriptors;
    }
    do {
        if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) continue;
        fileNames.emplace_back(found.cFileName);
    } while (FindNextFileW(search, &found) != FALSE);
    FindClose(search);
    SortFileNames(fileNames);

    for (const std::wstring& fileName : fileNames) {
        ModDescriptor descriptor;
        if (ResolveModDescriptor(JoinPath(modDirectory, fileName), baseDirectory, descriptor,
                                 quiet)) {
            descriptors.push_back(descriptor);
        }
    }

    std::sort(descriptors.begin(), descriptors.end(),
              [](const ModDescriptor& left, const ModDescriptor& right) {
                  const int folded = _wcsicmp(left.folderName.c_str(), right.folderName.c_str());
                  if (folded != 0) return folded < 0;
                  const int pathFolded =
                      _wcsicmp(left.descriptorPath.c_str(), right.descriptorPath.c_str());
                  if (pathFolded != 0) return pathFolded < 0;
                  return left.descriptorPath < right.descriptorPath;
              });
    return descriptors;
}

std::vector<std::wstring> SplitList(const std::wstring& text) {
    std::vector<std::wstring> tokens;
    std::wstring current;
    for (const wchar_t ch : text) {
        if (ch == L';' || ch == L',') {
            const std::wstring token = TrimSpaces(current);
            if (!token.empty()) tokens.push_back(token);
            current.clear();
        } else {
            current.push_back(ch);
        }
    }
    const std::wstring token = TrimSpaces(current);
    if (!token.empty()) tokens.push_back(token);
    return tokens;
}

std::vector<std::wstring> CommandLineTokens(const wchar_t* commandLine) {
    std::vector<std::wstring> tokens;
    if (commandLine == nullptr) return tokens;

    std::wstring current;
    bool inQuotes = false;
    bool hasText = false;
    for (const wchar_t* cursor = commandLine; *cursor != L'\0'; ++cursor) {
        const wchar_t ch = *cursor;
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
bool FindLastModsValue(const std::wstring& text, std::wstring& value) {
    const std::wstring key = L"last_mods";
    bool found = false;
    value.clear();

    std::size_t at = 0;
    while (at + key.size() <= text.size()) {
        if (_wcsnicmp(text.c_str() + at, key.c_str(), key.size()) != 0) {
            ++at;
            continue;
        }
        if (at > 0 && (iswalnum(static_cast<wint_t>(text[at - 1])) != 0 ||
                       text[at - 1] == L'_')) {
            ++at;
            continue;
        }
        std::size_t cursor = at + key.size();
        while (cursor < text.size() && (text[cursor] == L' ' || text[cursor] == L'\t')) {
            ++cursor;
        }
        if (cursor >= text.size() || text[cursor] != L'=') {
            ++at;
            continue;
        }
        ++cursor;

        std::size_t valueStart = cursor;
        while (valueStart < text.size() &&
               iswspace(static_cast<wint_t>(text[valueStart])) != 0) {
            ++valueStart;
        }
        std::size_t endOfLine = text.find(L'\n', cursor);
        if (endOfLine == std::wstring::npos) endOfLine = text.size();

        value.clear();
        if (valueStart < text.size() && text[valueStart] == L'{') {
            std::size_t depth = 0;
            bool inQuotes = false;
            std::size_t scan = valueStart;
            for (; scan < text.size(); ++scan) {
                const wchar_t ch = text[scan];
                if (ch == L'"') {
                    inQuotes = !inQuotes;
                    value.push_back(ch);
                    continue;
                }
                if (!inQuotes) {
                    if (ch == L'{') {
                        if (++depth == 1) continue;  // the opening brace is not content
                    } else if (ch == L'}') {
                        if (depth == 0) continue;
                        if (--depth == 0) break;
                    }
                }
                value.push_back(ch);
            }
            at = scan < text.size() ? scan + 1 : text.size();
        } else {
            value = text.substr(cursor, endOfLine - cursor);
            at = endOfLine;
        }
        found = true;  // last key wins, the way the game's own parser behaves
    }
    return found;
}

std::vector<std::wstring> QuotedListTokens(const std::wstring& value) {
    std::vector<std::wstring> tokens;
    std::wstring current;
    bool inQuotes = false;
    for (const wchar_t ch : value) {
        if (ch == L'"') {
            inQuotes = !inQuotes;
            continue;
        }
        if (!inQuotes && (iswspace(static_cast<wint_t>(ch)) != 0 || ch == L';' || ch == L',')) {
            if (!current.empty()) tokens.push_back(current);
            current.clear();
            continue;
        }
        current.push_back(ch);
    }
    if (!current.empty()) tokens.push_back(current);
    return tokens;
}
SettingsSet ReadSettingsEnabledMods(const std::wstring& userDirectory,
                                    std::vector<std::wstring>& tokens) {
    if (userDirectory.empty()) return SettingsSet::Missing;

    const std::wstring path = JoinPath(userDirectory, L"settings.txt");
    std::string bytes;
    DWORD readError = 0;
    switch (ReadSmallFile(path, kMaxSettingsBytes, bytes, &readError)) {
        case FileRead::Ok:
            break;
        case FileRead::TooLarge:
            LogWrite(LogLevel::Warn,
                     "plugins: %s is larger than %zu byte(s) - the enabled mod set is unknown",
                     ToUtf8(path).c_str(), kMaxSettingsBytes);
            return SettingsSet::Unreadable;
        case FileRead::Missing:
            return SettingsSet::Missing;
        case FileRead::Failed:
            LogWrite(LogLevel::Warn,
                     "plugins: cannot read %s (win32 %lu) - the enabled mod set is unknown",
                     ToUtf8(path).c_str(), static_cast<unsigned long>(readError));
            return SettingsSet::Unreadable;
    }

    std::wstring value;
    if (!FindLastModsValue(DecodeText(bytes), value)) return SettingsSet::NotStated;
    tokens = QuotedListTokens(value);
    return SettingsSet::Stated;
}

EnabledModList ReadEnabledModList() {
    EnabledModList list;

    wchar_t buffer[kEnvironmentValueMax] = {};
    const DWORD written = GetEnvironmentVariableW(L"CK2SE_MODS", buffer, kEnvironmentValueMax);
    if (written > 0 && written < kEnvironmentValueMax) {
        list.tokens = SplitList(std::wstring(buffer, written));
        if (!list.tokens.empty()) {
            list.known = true;
            list.source = "CK2SE_MODS";
            return list;
        }
    }

    const std::vector<std::wstring> arguments = CommandLineTokens(GetCommandLineW());
    for (std::size_t index = 1; index < arguments.size(); ++index) {
        const std::wstring& argument = arguments[index];
        if (_wcsnicmp(argument.c_str(), L"-mod=", 5) == 0) {
            for (const std::wstring& token : SplitList(argument.substr(5))) {
                list.tokens.push_back(token);
            }
        } else if (_wcsicmp(argument.c_str(), L"-mod") == 0 && index + 1 < arguments.size()) {
            for (const std::wstring& token : SplitList(arguments[++index])) {
                list.tokens.push_back(token);
            }
        }
    }

    if (!list.tokens.empty()) {
        list.known = true;
        list.source = "the command line (-mod)";
        return list;
    }

    switch (ReadSettingsEnabledMods(ResolveUserDirectory().path, list.tokens)) {
        case SettingsSet::Stated:
            list.known = true;
            list.source = "settings.txt last_mods=";
            break;
        case SettingsSet::Unreadable:
            list.unreadable = true;
            break;
        case SettingsSet::Missing:
        case SettingsSet::NotStated:
            break;
    }
    return list;
}

bool DescriptorMatchesToken(const ModDescriptor& descriptor, const std::wstring& baseDirectory,
                            const std::wstring& token) {
    const std::wstring fileName = LeafName(descriptor.descriptorPath);
    const std::wstring tokenLeaf = LeafName(token);
    const std::wstring resolved =
        FullPath(IsAbsolutePath(token) ? token : JoinPath(baseDirectory, token));
    if (SamePath(resolved, descriptor.descriptorPath)) return true;
    if (_wcsicmp(tokenLeaf.c_str(), fileName.c_str()) == 0) return true;
    // CK2game.exe's own `-mod <name>` form names the descriptor without its path or `.mod`
    // suffix (it builds `mod/<name>.mod`), so accept the bare mod name too.
    if (fileName.size() > 4 && _wcsicmp(fileName.c_str() + fileName.size() - 4, L".mod") == 0) {
        const std::wstring stem = fileName.substr(0, fileName.size() - 4);
        if (_wcsicmp(tokenLeaf.c_str(), stem.c_str()) == 0) return true;
    }
    return false;
}

bool DescriptorIsEnabled(const ModDescriptor& descriptor, const std::wstring& baseDirectory,
                         const std::vector<std::wstring>& tokens) {
    for (const std::wstring& token : tokens) {
        if (DescriptorMatchesToken(descriptor, baseDirectory, token)) return true;
    }
    return false;
}

DirScan ListDllFiles(const std::wstring& directory, std::vector<std::wstring>& fileNames,
                     DWORD& errorOut) {
    fileNames.clear();
    errorOut = 0;

    WIN32_FIND_DATAW found{};
    const std::wstring pattern = JoinPath(directory, L"*.dll");
    HANDLE search = FindFirstFileW(pattern.c_str(), &found);
    if (search == INVALID_HANDLE_VALUE) {
        errorOut = GetLastError();
        if (errorOut == ERROR_FILE_NOT_FOUND || errorOut == ERROR_PATH_NOT_FOUND) {
            return DirScan::Missing;
        }
        return DirScan::Failed;
    }
    do {
        if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) continue;
        fileNames.emplace_back(found.cFileName);
    } while (FindNextFileW(search, &found) != FALSE);
    FindClose(search);

    SortFileNames(fileNames);
    return DirScan::Ok;
}

void CollectModPluginSources(std::vector<PluginSource>& sources) {
    const UserDirResolution mod = ResolveModDirectory();
    if (mod.path.empty()) {
        LogWrite(LogLevel::Info,
                 "plugins: cannot determine the user mod directory - no mod plugins");
        return;
    }
    if (!DirectoryExists(mod.path)) {
        if (mod.source == UserDirSource::Override) {
            LogWrite(LogLevel::Warn,
                     "plugins: CK2SE_MOD_DIR points at %s, which does not exist - no mod "
                     "plugins",
                     ToUtf8(mod.path).c_str());
        } else {
            LogWrite(LogLevel::Info,
                     "plugins: mod directory %s does not exist - no mod plugins",
                     ToUtf8(mod.path).c_str());
        }
        return;
    }

    const std::wstring modDirectory = mod.path;
    const std::wstring baseDirectory = ParentDirectory(modDirectory);
    const std::vector<ModDescriptor> descriptors = ReadModDescriptors(modDirectory, baseDirectory);
    if (descriptors.empty()) return;

    const EnabledModList enabled = ReadEnabledModList();

    std::vector<char> descriptorEnabled(descriptors.size(), 1);
    std::size_t matched = descriptors.size();
    if (enabled.known) {
        matched = 0;
        for (std::size_t index = 0; index < descriptors.size(); ++index) {
            descriptorEnabled[index] =
                DescriptorIsEnabled(descriptors[index], baseDirectory, enabled.tokens) ? 1 : 0;
            matched += static_cast<std::size_t>(descriptorEnabled[index]);
        }
        LogWrite(LogLevel::Info,
                 "plugins: enabled set from %s: %zu named, %zu matched a .mod descriptor",
                 enabled.source.c_str(), enabled.tokens.size(), matched);
    } else if (enabled.unreadable) {
        LogWrite(LogLevel::Info,
                 "plugins: enabled set unknown - loading mod plugins from every .mod descriptor "
                 "(a disabled mod's plugin may load)");
    } else {
        LogWrite(LogLevel::Info,
                 "plugins: no enabled mod set (CK2SE_MODS, -mod, settings.txt last_mods=) - "
                 "loading mod plugins from every .mod descriptor");
    }

    std::vector<SeenSource> seen;
    for (const PluginSource& source : sources) {
        seen.push_back(SeenSource{source.path, "the core plugins directory"});
    }

    std::vector<std::wstring> enabledDirectories;
    if (enabled.known) {
        for (std::size_t index = 0; index < descriptors.size(); ++index) {
            if (descriptorEnabled[index] != 0) {
                enabledDirectories.push_back(descriptors[index].directory);
            }
        }
    }

    std::vector<std::wstring> skippedDirectories;
    std::size_t scanned = 0;
    for (std::size_t index = 0; index < descriptors.size(); ++index) {
        const ModDescriptor& descriptor = descriptors[index];
        const std::wstring pluginDirectory =
            JoinPath(JoinPath(descriptor.directory, L"ck2se"), L"plugins");

        if (descriptorEnabled[index] == 0) {
            bool sharesEnabledFolder = false;
            for (const std::wstring& directory : enabledDirectories) {
                if (SamePath(directory, descriptor.directory)) {
                    sharesEnabledFolder = true;
                    break;
                }
            }
            if (sharesEnabledFolder) continue;

            std::vector<std::wstring> dlls;
            DWORD listingError = 0;
            if (ListDllFiles(pluginDirectory, dlls, listingError) != DirScan::Ok || dlls.empty()) {
                continue;
            }
            bool reported = false;
            for (const std::wstring& directory : skippedDirectories) {
                if (SamePath(directory, descriptor.directory)) {
                    reported = true;  // two descriptors naming one folder: one line
                    break;
                }
            }
            if (reported) continue;
            skippedDirectories.push_back(descriptor.directory);
            LogWrite(LogLevel::Info,
                     "plugins: mod '%s': not enabled (%s does not list it) - its plugins were "
                     "skipped",
                     descriptor.name.c_str(), enabled.source.c_str());
            continue;
        }

        std::vector<std::wstring> fileNames;
        DWORD scanError = 0;
        const DirScan scan = ListDllFiles(pluginDirectory, fileNames, scanError);
        if (scan == DirScan::Missing) continue;  // a mod with no ck2se\plugins is normal
        if (scan == DirScan::Failed) {
            LogWrite(LogLevel::Warn, "plugins: mod '%s': cannot list %s (win32 %lu) - skipped",
                     descriptor.name.c_str(), ToUtf8(pluginDirectory).c_str(),
                     static_cast<unsigned long>(scanError));
            continue;
        }
        ++scanned;

        for (const std::wstring& fileName : fileNames) {
            const std::wstring path = JoinPath(pluginDirectory, fileName);
            const SeenSource* duplicate = nullptr;
            for (const SeenSource& entry : seen) {
                if (SamePath(entry.path, path)) {
                    duplicate = &entry;
                    break;
                }
            }
            if (duplicate != nullptr) {
                LogWrite(LogLevel::Info,
                         "plugins: mod '%s': %s already discovered via %s - skipped",
                         descriptor.name.c_str(), ToUtf8(path).c_str(),
                         duplicate->origin.c_str());
                continue;
            }
            const std::string origin = "mod '" + descriptor.name + "'";
            seen.push_back(SeenSource{path, origin});
            sources.push_back(PluginSource{path, fileName, descriptor.name});
        }
    }

    if (scanned == 0) {
        if (enabled.known && enabled.tokens.empty()) {
            LogWrite(LogLevel::Info,
                     "plugins: the enabled set (%s) names no mods - no mod plugins",
                     enabled.source.c_str());
        } else if (enabled.known && matched == 0) {
            LogWrite(LogLevel::Info,
                     "plugins: 0 of %zu enabled mod(s) matched a .mod descriptor in %s - no mod "
                     "plugins",
                     enabled.tokens.size(), ToUtf8(modDirectory).c_str());
        } else if (enabled.known) {
            LogWrite(LogLevel::Info,
                     "plugins: %zu of %zu enabled mod(s) matched a .mod descriptor, none ships a "
                     "ck2se\\plugins directory",
                     matched, enabled.tokens.size());
        } else {
            LogWrite(LogLevel::Info, "plugins: no mod ships a ck2se\\plugins directory");
        }
    }
}

}  // namespace plugin_loader_detail
}  // namespace ck2se
