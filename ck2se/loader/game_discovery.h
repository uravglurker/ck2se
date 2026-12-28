#pragma once

#include <windows.h>
#include <shlobj.h>

#include <cstddef>
#include <cstdint>
#include <cwctype>
#include <functional>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// Pure game discovery and per-user config rules shared by the launcher and its tests.
namespace ck2se {
namespace launcher {

constexpr const wchar_t* kGameExeName = L"CK2game.exe";
constexpr const wchar_t* kGameFolderName = L"Crusader Kings II";

enum class GamePathOrigin {
    None,
    Explicit,       // --game or positional path
    Remembered,     // gameExe in %LOCALAPPDATA%\CK2SE\config.json
    LauncherFolder, // CK2game.exe next to CK2SE.exe
    ParentFolder,   // CK2game.exe in the folder above CK2SE.exe (drop-in subfolder)
    SteamLibrary,   // steamapps\common\Crusader Kings II in a Steam library
    FilePicker,     // chosen in the file picker and saved as gameExe
};

inline const wchar_t* GamePathOriginLabel(GamePathOrigin origin) {
    switch (origin) {
        case GamePathOrigin::Explicit:
            return L"--game";
        case GamePathOrigin::Remembered:
            return L"remembered config";
        case GamePathOrigin::LauncherFolder:
            return L"next to CK2SE.exe";
        case GamePathOrigin::ParentFolder:
            return L"parent of CK2SE.exe";
        case GamePathOrigin::SteamLibrary:
            return L"Steam library";
        case GamePathOrigin::FilePicker:
            return L"file picker";
        case GamePathOrigin::None:
            break;
    }
    return L"not found";
}

inline std::wstring PathDirName(const std::wstring& path) {
    const size_t slash = path.find_last_of(L"\\/");
    if (slash == std::wstring::npos) return std::wstring();
    if (slash == 2 && path.size() > 2 && path[1] == L':') return path.substr(0, 3);
    return path.substr(0, slash);
}

inline std::wstring PathBaseName(const std::wstring& path) {
    const size_t slash = path.find_last_of(L"\\/");
    return slash == std::wstring::npos ? path : path.substr(slash + 1);
}

inline std::wstring JoinWinPath(const std::wstring& dir, const wchar_t* name) {
    if (dir.empty()) return name;
    if (dir.back() == L'\\' || dir.back() == L'/') return dir + name;
    return dir + L"\\" + name;
}

inline std::wstring StripTrailingSeparators(std::wstring path) {
    while (path.size() > 3 && (path.back() == L'\\' || path.back() == L'/')) path.pop_back();
    return path;
}

inline std::wstring ParentWinDir(const std::wstring& dir) {
    std::wstring trimmed = StripTrailingSeparators(dir);
    if (trimmed.empty()) return std::wstring();
    const size_t slash = trimmed.find_last_of(L"\\/");
    if (slash == std::wstring::npos) return std::wstring();
    if (slash == 2 && trimmed.size() > 2 && trimmed[1] == L':') return trimmed.substr(0, 3);
    if (slash == 0) return trimmed.substr(0, 1);
    return trimmed.substr(0, slash);
}

inline std::wstring GameCandidateInSteamLibrary(const std::wstring& libraryRoot) {
    const std::wstring steamapps = JoinWinPath(libraryRoot, L"steamapps");
    const std::wstring common = JoinWinPath(steamapps, L"common");
    const std::wstring gameDir = JoinWinPath(common, kGameFolderName);
    return JoinWinPath(gameDir, kGameExeName);
}

// Parses the Steam library root paths from a libraryfolders.vdf body. Both the
// current format ("<n>" { "path" "<dir>" ... }) and the legacy format
// ("<n>" "<dir>" directly in libraryfolders) are accepted; the "apps" section
// inside a library entry is ignored.
inline std::vector<std::wstring> ParseSteamLibraryFoldersVdf(const std::wstring& text) {
    struct Token {
        bool brace = false;
        std::wstring text;
    };
    std::vector<Token> tokens;
    size_t pos = 0;
    while (pos < text.size()) {
        const wchar_t c = text[pos];
        if (c == L' ' || c == L'\t' || c == L'\r' || c == L'\n') {
            ++pos;
            continue;
        }
        if (c == L'/' && pos + 1 < text.size() && text[pos + 1] == L'/') {
            pos += 2;
            while (pos < text.size() && text[pos] != L'\n') ++pos;
            continue;
        }
        if (c == L'{' || c == L'}') {
            Token token;
            token.brace = true;
            token.text.push_back(c);
            tokens.push_back(token);
            ++pos;
            continue;
        }
        if (c == L'"') {
            ++pos;
            std::wstring value;
            bool closed = false;
            while (pos < text.size()) {
                const wchar_t ch = text[pos++];
                if (ch == L'"') {
                    closed = true;
                    break;
                }
                if (ch == L'\\' && pos < text.size()) {
                    const wchar_t next = text[pos++];
                    if (next == L'\\' || next == L'"') {
                        value.push_back(next);
                    } else {
                        value.push_back(ch);
                        value.push_back(next);
                    }
                    continue;
                }
                value.push_back(ch);
            }
            if (!closed) break;
            Token token;
            token.text = std::move(value);
            tokens.push_back(std::move(token));
            continue;
        }
        // Unquoted word: read up to whitespace or a brace.
        size_t start = pos;
        while (pos < text.size() && text[pos] != L' ' && text[pos] != L'\t' &&
               text[pos] != L'\r' && text[pos] != L'\n' && text[pos] != L'{' && text[pos] != L'}') {
            ++pos;
        }
        Token token;
        token.text = text.substr(start, pos - start);
        tokens.push_back(std::move(token));
    }

    auto isDigitKey = [](const std::wstring& key) {
        if (key.empty()) return false;
        for (const wchar_t ch : key) {
            if (ch < L'0' || ch > L'9') return false;
        }
        return true;
    };
    auto looksLikeLibraryPath = [](const std::wstring& value) {
        if (value.size() < 3) return false;
        if (value[0] == L'/' || value[0] == L'\\') return true;
        return ((value[0] >= L'A' && value[0] <= L'Z') || (value[0] >= L'a' && value[0] <= L'z')) &&
               value[1] == L':';
    };

    std::vector<std::wstring> libraries;
    int depth = 0;
    bool hasKey = false;
    std::wstring key;
    int keyDepth = 0;
    for (const Token& token : tokens) {
        if (token.brace) {
            if (token.text == L"{") {
                ++depth;
            } else if (depth > 0) {
                --depth;
            }
            hasKey = false;
            continue;
        }
        if (!hasKey) {
            key = token.text;
            keyDepth = depth;
            hasKey = true;
            continue;
        }
        const bool isPathKey = (key.size() == 4 && (key[0] == L'p' || key[0] == L'P') &&
                                (key[1] == L'a' || key[1] == L'A') &&
                                (key[2] == L't' || key[2] == L'T') &&
                                (key[3] == L'h' || key[3] == L'H'));
        const bool legacyEntry = keyDepth == 1 && isDigitKey(key);
        if ((isPathKey || legacyEntry) && looksLikeLibraryPath(token.text)) {
            const std::wstring normalized = StripTrailingSeparators(token.text);
            bool duplicate = false;
            for (const std::wstring& existing : libraries) {
                if (_wcsicmp(existing.c_str(), normalized.c_str()) == 0) {
                    duplicate = true;
                    break;
                }
            }
            if (!duplicate) libraries.push_back(normalized);
        }
        hasKey = false;
    }
    return libraries;
}

struct DiscoveryContext {
    std::wstring launcherPath;
    std::wstring explicitPath;
    std::wstring rememberedPath;
    std::vector<std::wstring> steamLibraries;
    bool allowPrompt = false;
    std::function<bool(const std::wstring&)> fileExists;
    std::function<bool(const std::wstring&)> isDirectory;
    std::function<std::wstring()> prompt;
};

struct GamePathResolution {
    std::wstring path;
    GamePathOrigin origin = GamePathOrigin::None;
    bool promptAttempted = false;
};

// Resolution precedence: --game > remembered config > CK2game.exe next to the
// launcher > CK2game.exe in the launcher's parent folder > Steam libraries >
// file picker (when allowed).
inline GamePathResolution ResolveGamePath(const DiscoveryContext& context) {
    auto normalize = [&context](std::wstring candidate) {
        if (!candidate.empty() && context.isDirectory && context.isDirectory(candidate)) {
            candidate = JoinWinPath(candidate, kGameExeName);
        }
        return candidate;
    };
    auto present = [&context](const std::wstring& candidate) {
        return !candidate.empty() && context.fileExists && context.fileExists(candidate);
    };

    GamePathResolution result;
    if (!context.explicitPath.empty()) {
        result.path = normalize(context.explicitPath);
        result.origin = GamePathOrigin::Explicit;
        return result;
    }
    if (!context.rememberedPath.empty()) {
        const std::wstring candidate = normalize(context.rememberedPath);
        if (present(candidate)) {
            result.path = candidate;
            result.origin = GamePathOrigin::Remembered;
            return result;
        }
    }
    const std::wstring launcherDir = PathDirName(context.launcherPath);
    if (!launcherDir.empty()) {
        const std::wstring candidate = JoinWinPath(launcherDir, kGameExeName);
        if (present(candidate)) {
            result.path = candidate;
            result.origin = GamePathOrigin::LauncherFolder;
            return result;
        }
        const std::wstring parentDir = ParentWinDir(launcherDir);
        if (!parentDir.empty()) {
            const std::wstring parentCandidate = JoinWinPath(parentDir, kGameExeName);
            if (present(parentCandidate)) {
                result.path = parentCandidate;
                result.origin = GamePathOrigin::ParentFolder;
                return result;
            }
        }
    }
    for (const std::wstring& library : context.steamLibraries) {
        if (library.empty()) continue;
        const std::wstring candidate = GameCandidateInSteamLibrary(library);
        if (present(candidate)) {
            result.path = candidate;
            result.origin = GamePathOrigin::SteamLibrary;
            return result;
        }
    }
    if (context.allowPrompt && context.prompt) {
        result.promptAttempted = true;
        std::wstring chosen = context.prompt();
        if (!chosen.empty()) {
            chosen = normalize(chosen);
            if (present(chosen)) {
                result.path = chosen;
                result.origin = GamePathOrigin::FilePicker;
                return result;
            }
        }
    }
    return result;
}

// --- UTF-8 / UTF-16 helpers -------------------------------------------------

inline std::string Utf8FromWide(const std::wstring& text) {
    if (text.empty()) return std::string();
    const int bytes = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
                                          nullptr, 0, nullptr, nullptr);
    if (bytes <= 0) return std::string();
    std::string out(static_cast<size_t>(bytes), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), bytes,
                        nullptr, nullptr);
    return out;
}

inline std::wstring WideFromUtf8(const std::string& text) {
    if (text.empty()) return std::wstring();
    const int chars = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
                                          nullptr, 0);
    if (chars <= 0) return std::wstring();
    std::wstring out(static_cast<size_t>(chars), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), chars);
    return out;
}

inline std::string StripUtf8Bom(std::string text) {
    if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF &&
        static_cast<unsigned char>(text[1]) == 0xBB && static_cast<unsigned char>(text[2]) == 0xBF) {
        return text.substr(3);
    }
    return text;
}

// --- User data layout: <CK2 user dir>\ck2se\{config,logs,cache} -----------------

inline std::wstring UserDirFromTokens(const std::vector<std::wstring>& tokens) {
    for (size_t index = 0; index < tokens.size(); ++index) {
        const std::wstring& token = tokens[index];
        if (token.size() > 9 && _wcsnicmp(token.c_str(), L"-userdir=", 9) == 0) {
            const std::wstring value = token.substr(9);
            if (!value.empty()) return value;
        } else if (token.size() > 8 && _wcsnicmp(token.c_str(), L"userdir=", 8) == 0) {
            const std::wstring value = token.substr(8);
            if (!value.empty()) return value;
        } else if (_wcsicmp(token.c_str(), L"-userdir") == 0 ||
                   _wcsicmp(token.c_str(), L"userdir") == 0) {
            if (index + 1 < tokens.size()) return tokens[index + 1];
        }
    }
    return std::wstring();
}

inline std::wstring ParseUserDirFileText(const std::string& rawText) {
    const std::string text = StripUtf8Bom(rawText);
    if (text.empty()) return std::wstring();
    const size_t newline = text.find('\n');
    std::string line = newline == std::string::npos ? text : text.substr(0, newline);
    std::wstring wide = WideFromUtf8(line);
    if (wide.empty()) return std::wstring();
    const wchar_t* whitespace = L" \t\r\n";
    const size_t first = wide.find_first_not_of(whitespace);
    if (first == std::wstring::npos) return std::wstring();
    const size_t last = wide.find_last_not_of(whitespace);
    wide = wide.substr(first, last - first + 1);
    if (wide.size() >= 2 && wide.front() == L'"' && wide.back() == L'"') {
        wide = wide.substr(1, wide.size() - 2);
        const size_t quoteFirst = wide.find_first_not_of(whitespace);
        if (quoteFirst == std::wstring::npos) return std::wstring();
        const size_t quoteLast = wide.find_last_not_of(whitespace);
        wide = wide.substr(quoteFirst, quoteLast - quoteFirst + 1);
    }
    return wide;
}

inline bool IsAbsoluteWinPath(const std::wstring& path) {
    if (path.size() >= 3 && iswalpha(path[0]) && path[1] == L':' &&
        (path[2] == L'\\' || path[2] == L'/')) {
        return true;
    }
    return path.size() >= 2 && path[0] == L'\\' && path[1] == L'\\';
}

inline std::wstring ResolveWinPathAgainst(const std::wstring& baseDirectory,
                                          const std::wstring& path) {
    std::wstring full = IsAbsoluteWinPath(path) ? path : JoinWinPath(baseDirectory, path.c_str());
    const DWORD needed = GetFullPathNameW(full.c_str(), 0, nullptr, nullptr);
    if (needed == 0) return full;
    std::vector<wchar_t> buffer(needed + 1);
    const DWORD written =
        GetFullPathNameW(full.c_str(), static_cast<DWORD>(buffer.size()), buffer.data(), nullptr);
    if (written == 0 || written >= buffer.size()) return full;
    return std::wstring(buffer.data(), written);
}

inline std::wstring LogDirectoryForUserDir(const std::wstring& userDir) {
    return JoinWinPath(JoinWinPath(userDir, L"ck2se"), L"logs");
}

// --- Small JSON object reader/writer for %LOCALAPPDATA%\CK2SE\config.json ---
// The file is shared with the ck2se CLI (UserConfig.cs); the launcher reads
// world-readable "gameExe" (alias "game.exe") and rewrites only that value,
// leaving every other property text untouched.

inline bool IsConfigGameKey(std::string_view key) {
    std::string compact;
    compact.reserve(key.size());
    for (const char ch : key) {
        if (ch == '.' || ch == '-' || ch == '_') continue;
        const unsigned char c = static_cast<unsigned char>(ch);
        compact.push_back(static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c));
    }
    return compact == "gameexe" || compact == "game";
}

inline void JsonSkipSpace(std::string_view text, size_t& pos) {
    while (pos < text.size()) {
        const char c = text[pos];
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            ++pos;
            continue;
        }
        if (c == '/' && pos + 1 < text.size() && text[pos + 1] == '/') {
            pos += 2;
            while (pos < text.size() && text[pos] != '\n') ++pos;
            continue;
        }
        if (c == '/' && pos + 1 < text.size() && text[pos + 1] == '*') {
            pos += 2;
            while (pos + 1 < text.size() && !(text[pos] == '*' && text[pos + 1] == '/')) ++pos;
            pos = pos + 1 < text.size() ? pos + 2 : text.size();
            continue;
        }
        break;
    }
}

inline void AppendJsonCodePointUtf8(std::string& out, uint32_t code) {
    if (code <= 0x7F) {
        out.push_back(static_cast<char>(code));
    } else if (code <= 0x7FF) {
        out.push_back(static_cast<char>(0xC0 | (code >> 6)));
        out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
    } else if (code <= 0xFFFF) {
        out.push_back(static_cast<char>(0xE0 | (code >> 12)));
        out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
    } else {
        out.push_back(static_cast<char>(0xF0 | (code >> 18)));
        out.push_back(static_cast<char>(0x80 | ((code >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
    }
}

inline bool ParseJsonHex4(std::string_view text, size_t& pos, uint32_t& value) {
    if (pos + 4 > text.size()) return false;
    uint32_t code = 0;
    for (int i = 0; i < 4; ++i) {
        const char h = text[pos++];
        code <<= 4;
        if (h >= '0' && h <= '9') {
            code |= static_cast<uint32_t>(h - '0');
        } else if (h >= 'a' && h <= 'f') {
            code |= static_cast<uint32_t>(h - 'a' + 10);
        } else if (h >= 'A' && h <= 'F') {
            code |= static_cast<uint32_t>(h - 'A' + 10);
        } else {
            return false;
        }
    }
    value = code;
    return true;
}

inline bool JsonParseString(std::string_view text, size_t& pos, std::string& out) {
    if (pos >= text.size() || text[pos] != '"') return false;
    ++pos;
    out.clear();
    while (pos < text.size()) {
        const char c = text[pos++];
        if (c == '"') return true;
        if (c == '\\') {
            if (pos >= text.size()) return false;
            const char esc = text[pos++];
            switch (esc) {
                case '"':
                    out.push_back('"');
                    break;
                case '\\':
                    out.push_back('\\');
                    break;
                case '/':
                    out.push_back('/');
                    break;
                case 'b':
                    out.push_back('\b');
                    break;
                case 'f':
                    out.push_back('\f');
                    break;
                case 'n':
                    out.push_back('\n');
                    break;
                case 'r':
                    out.push_back('\r');
                    break;
                case 't':
                    out.push_back('\t');
                    break;
                case 'u': {
                    uint32_t code = 0;
                    if (!ParseJsonHex4(text, pos, code)) return false;
                    if (code >= 0xD800 && code <= 0xDBFF && pos + 6 <= text.size() &&
                        text[pos] == '\\' && text[pos + 1] == 'u') {
                        const size_t saved = pos;
                        pos += 2;
                        uint32_t low = 0;
                        if (ParseJsonHex4(text, pos, low) && low >= 0xDC00 && low <= 0xDFFF) {
                            code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
                        } else {
                            pos = saved;
                        }
                    }
                    AppendJsonCodePointUtf8(out, code);
                    break;
                }
                default:
                    return false;
            }
            continue;
        }
        if (static_cast<unsigned char>(c) < 0x20) return false;
        out.push_back(c);
    }
    return false;
}

inline bool JsonSkipValue(std::string_view text, size_t& pos) {
    JsonSkipSpace(text, pos);
    if (pos >= text.size()) return false;
    const char c = text[pos];
    if (c == '"') {
        std::string ignored;
        return JsonParseString(text, pos, ignored);
    }
    if (c == '{' || c == '[') {
        int depth = 0;
        while (pos < text.size()) {
            JsonSkipSpace(text, pos);
            if (pos >= text.size()) return false;
            const char ch = text[pos];
            if (ch == '"') {
                std::string ignored;
                if (!JsonParseString(text, pos, ignored)) return false;
                continue;
            }
            if (ch == '{' || ch == '[') {
                ++depth;
                ++pos;
                continue;
            }
            if (ch == '}' || ch == ']') {
                --depth;
                ++pos;
                if (depth == 0) return true;
                continue;
            }
            ++pos;
        }
        return false;
    }
    const size_t start = pos;
    while (pos < text.size()) {
        const char ch = text[pos];
        if (ch == ',' || ch == '}' || ch == ']' || ch == ' ' || ch == '\t' || ch == '\r' ||
            ch == '\n' || ch == '/') {
            break;
        }
        ++pos;
    }
    return pos > start;
}

struct JsonPropertySpan {
    size_t valueBegin = 0;
    size_t valueEnd = 0;
    std::string key;
};

inline bool ScanJsonObjectProperties(std::string_view text, std::vector<JsonPropertySpan>& props,
                                     size_t& closeBracePos) {
    props.clear();
    size_t pos = 0;
    JsonSkipSpace(text, pos);
    if (pos >= text.size() || text[pos] != '{') return false;
    ++pos;
    for (;;) {
        JsonSkipSpace(text, pos);
        if (pos >= text.size()) return false;
        if (text[pos] == '}') {
            closeBracePos = pos;
            ++pos;
            JsonSkipSpace(text, pos);
            return pos == text.size();
        }
        JsonPropertySpan prop;
        if (!JsonParseString(text, pos, prop.key)) return false;
        JsonSkipSpace(text, pos);
        if (pos >= text.size() || text[pos] != ':') return false;
        ++pos;
        JsonSkipSpace(text, pos);
        prop.valueBegin = pos;
        if (!JsonSkipValue(text, pos)) return false;
        prop.valueEnd = pos;
        props.push_back(std::move(prop));
        JsonSkipSpace(text, pos);
        if (pos >= text.size()) return false;
        if (text[pos] == ',') {
            ++pos;
            continue;
        }
        if (text[pos] == '}') {
            closeBracePos = pos;
            ++pos;
            JsonSkipSpace(text, pos);
            return pos == text.size();
        }
        return false;
    }
}

inline std::string JsonQuoteString(std::string_view value) {
    static const char kHex[] = "0123456789abcdef";
    std::string out;
    out.reserve(value.size() + 2);
    out.push_back('"');
    for (const char ch : value) {
        const unsigned char c = static_cast<unsigned char>(ch);
        switch (c) {
            case '"':
                out += "\\\"";
                break;
            case '\\':
                out += "\\\\";
                break;
            case '\b':
                out += "\\b";
                break;
            case '\f':
                out += "\\f";
                break;
            case '\n':
                out += "\\n";
                break;
            case '\r':
                out += "\\r";
                break;
            case '\t':
                out += "\\t";
                break;
            default:
                if (c < 0x20) {
                    out += "\\u00";
                    out.push_back(kHex[(c >> 4) & 0xF]);
                    out.push_back(kHex[c & 0xF]);
                } else {
                    out.push_back(static_cast<char>(c));
                }
                break;
        }
    }
    out.push_back('"');
    return out;
}

inline std::string ReadConfigGameExe(std::string_view text) {
    std::vector<JsonPropertySpan> props;
    size_t closeBrace = 0;
    if (!ScanJsonObjectProperties(text, props, closeBrace)) return std::string();
    std::string value;
    for (const JsonPropertySpan& prop : props) {
        if (!IsConfigGameKey(prop.key)) continue;
        if (prop.valueBegin >= prop.valueEnd || text[prop.valueBegin] != '"') {
            if (text.compare(prop.valueBegin, prop.valueEnd - prop.valueBegin, "null") == 0) {
                value.clear();
            }
            continue;
        }
        size_t pos = prop.valueBegin;
        std::string decoded;
        if (JsonParseString(text, pos, decoded)) value = decoded;
    }
    return value;
}

// Returns the config text with gameExe replaced or inserted, or nullopt when
// the existing text is not a JSON object (the launcher then leaves the file
// alone and warns). An empty text produces a fresh config object.
inline std::optional<std::string> SetConfigGameExe(std::string_view text, const std::string& path) {
    const std::string quoted = JsonQuoteString(path);
    if (text.find_first_not_of(" \t\r\n") == std::string_view::npos) {
        return std::string("{\n  \"version\": 1,\n  \"gameExe\": ") + quoted + "\n}\n";
    }
    std::vector<JsonPropertySpan> props;
    size_t closeBrace = 0;
    if (!ScanJsonObjectProperties(text, props, closeBrace)) return std::nullopt;

    bool replaced = false;
    for (const JsonPropertySpan& prop : props) {
        if (IsConfigGameKey(prop.key)) {
            replaced = true;
            break;
        }
    }
    if (replaced) {
        std::string out;
        size_t cursor = 0;
        for (const JsonPropertySpan& prop : props) {
            if (!IsConfigGameKey(prop.key)) continue;
            out.append(text.data() + cursor, prop.valueBegin - cursor);
            out += quoted;
            cursor = prop.valueEnd;
        }
        out.append(text.data() + cursor, text.size() - cursor);
        return out;
    }

    if (props.empty()) {
        const size_t open = text.find('{');
        std::string out(text.substr(0, open + 1));
        out += "\n  \"gameExe\": ";
        out += quoted;
        out += "\n";
        out.append(text.substr(open + 1));
        return out;
    }
    const JsonPropertySpan& last = props.back();
    size_t scan = last.valueEnd;
    JsonSkipSpace(text, scan);
    size_t insertAt = last.valueEnd;
    bool needComma = true;
    if (scan < text.size() && text[scan] == ',') {
        insertAt = scan + 1;
        needComma = false;
    }
    std::string out(text.substr(0, insertAt));
    if (needComma) out += ",";
    out += "\n  \"gameExe\": ";
    out += quoted;
    out.append(text.substr(insertAt));
    return out;
}

// --- Per-user config file ---------------------------------------------------

inline std::wstring LauncherConfigPath() {
    wchar_t overridePath[32768];
    const DWORD overrideLen =
        GetEnvironmentVariableW(L"CK2SE_CONFIG", overridePath, static_cast<DWORD>(std::size(overridePath)));
    if (overrideLen > 0 && overrideLen < static_cast<DWORD>(std::size(overridePath))) {
        const std::wstring raw(overridePath, overrideLen);
        const std::wstring trimmed = StripTrailingSeparators(raw);
        if (!trimmed.empty()) {
            const DWORD fullLen = GetFullPathNameW(trimmed.c_str(), 0, nullptr, nullptr);
            if (fullLen > 0) {
                std::vector<wchar_t> full(fullLen + 1);
                const DWORD written =
                    GetFullPathNameW(trimmed.c_str(), fullLen + 1, full.data(), nullptr);
                if (written > 0 && written <= fullLen) return std::wstring(full.data(), written);
            }
            return trimmed;
        }
    }
    wchar_t localAppData[MAX_PATH] = {};
    if (SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA | CSIDL_FLAG_CREATE, nullptr, 0,
                         localAppData) == S_OK) {
        return JoinWinPath(JoinWinPath(localAppData, L"CK2SE"), L"config.json");
    }
    const DWORD envLen = GetEnvironmentVariableW(L"LOCALAPPDATA", localAppData, MAX_PATH);
    if (envLen > 0 && envLen < static_cast<DWORD>(MAX_PATH)) {
        return JoinWinPath(JoinWinPath(std::wstring(localAppData, envLen), L"CK2SE"),
                           L"config.json");
    }
    return L"CK2SE\\config.json";
}

inline bool ReadTextFileUtf8(const std::wstring& path, std::string& out) {
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ,
                              FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size = {};
    const bool sized = GetFileSizeEx(file, &size) != FALSE;
    if (!sized || size.QuadPart < 0 || size.QuadPart > 4 * 1024 * 1024) {
        CloseHandle(file);
        return false;
    }
    out.resize(static_cast<size_t>(size.QuadPart));
    DWORD read = 0;
    bool ok = out.empty() ||
              (ReadFile(file, out.data(), static_cast<DWORD>(out.size()), &read, nullptr) != FALSE &&
               static_cast<size_t>(read) == out.size());
    if (!CloseHandle(file)) ok = false;
    return ok;
}

inline bool WriteTextFileUtf8Atomic(const std::wstring& path, const std::string& text) {
    const std::wstring dir = PathDirName(path);
    if (!dir.empty()) CreateDirectoryW(dir.c_str(), nullptr);
    const std::wstring temp = path + L".tmp";
    HANDLE file = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    bool ok = text.empty() ||
              (WriteFile(file, text.data(), static_cast<DWORD>(text.size()), &written, nullptr) !=
                   FALSE &&
               static_cast<size_t>(written) == text.size());
    if (!CloseHandle(file)) ok = false;
    if (!ok) {
        DeleteFileW(temp.c_str());
        return false;
    }
    if (!MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(temp.c_str());
        return false;
    }
    return true;
}

}  // namespace launcher
}  // namespace ck2se
