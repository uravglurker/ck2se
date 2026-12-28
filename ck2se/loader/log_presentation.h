#pragma once

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cwchar>
#include <io.h>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// Console presentation for the launcher and the followed core log lines.
// Everything here is pure formatting over log lines so the rules can be tested
// without a console; the launcher only supplies the terminal color decision.
namespace ck2se {
namespace launcher {

enum class LogLevel { Info, Warn, Error, Unknown };

struct LogLine {
    bool hasTimestamp = false;
    std::wstring timestamp;
    LogLevel level = LogLevel::Unknown;
    std::wstring message;
    std::wstring raw;
};

inline bool StartsWith(std::wstring_view text, std::wstring_view prefix) {
    return text.size() >= prefix.size() && text.substr(0, prefix.size()) == prefix;
}

inline bool EndsWith(std::wstring_view text, std::wstring_view suffix) {
    return text.size() >= suffix.size() &&
           text.substr(text.size() - suffix.size()) == suffix;
}

inline bool LooksLikeTimestamp(std::wstring_view text) {
    if (text.size() < 20) return false;
    if (text.find(L'T') == std::wstring_view::npos) return false;
    if (text.back() != L'Z') return false;
    for (const wchar_t ch : text) {
        const bool allowed = (ch >= L'0' && ch <= L'9') || ch == L'-' || ch == L':' || ch == L'.' ||
                             ch == L'T' || ch == L'Z';
        if (!allowed) return false;
    }
    return true;
}

inline LogLine ParseLogLine(const std::wstring& line) {
    LogLine parsed;
    parsed.raw = line;
    parsed.message = line;
    if (line.size() < 8 || line[0] != L'[') return parsed;

    const std::size_t close = line.find(L"] ");
    if (close == std::wstring::npos) return parsed;
    const std::wstring_view stamp(line.data() + 1, close - 1);
    if (!LooksLikeTimestamp(stamp)) return parsed;

    const std::size_t levelStart = close + 2;
    const std::size_t space = line.find(L' ', levelStart);
    const std::wstring token =
        line.substr(levelStart, space == std::wstring::npos ? std::wstring::npos : space - levelStart);
    LogLevel level = LogLevel::Unknown;
    if (token == L"INFO") {
        level = LogLevel::Info;
    } else if (token == L"WARN") {
        level = LogLevel::Warn;
    } else if (token == L"ERROR") {
        level = LogLevel::Error;
    } else {
        return parsed;
    }

    parsed.hasTimestamp = true;
    parsed.timestamp = std::wstring(stamp);
    parsed.level = level;
    std::size_t messageStart = space == std::wstring::npos ? line.size() : space;
    while (messageStart < line.size() && line[messageStart] == L' ') ++messageStart;
    parsed.message = line.substr(messageStart);
    return parsed;
}

// --- terminal theme ---------------------------------------------------------

class Theme {
public:
    explicit Theme(bool color = false) : color_(color) {}

    bool color() const { return color_; }

    std::wstring Code(std::wstring_view sgr) const {
        if (!color_ || sgr.empty()) return std::wstring();
        std::wstring code;
        code.reserve(sgr.size() + 3);
        code += L"\x1b[";
        code += sgr;
        code += L'm';
        return code;
    }

    std::wstring Reset() const { return Code(L"0"); }

    std::wstring Paint(std::wstring_view text, std::wstring_view sgr) const {
        if (!color_ || text.empty() || sgr.empty()) return std::wstring(text);
        std::wstring out;
        out.reserve(text.size() + sgr.size() + 6);
        out += Code(sgr);
        out += text;
        out += Reset();
        return out;
    }

private:
    bool color_ = false;
};

inline bool EnvironmentVariablePresent(const wchar_t* name) {
    SetLastError(ERROR_SUCCESS);
    wchar_t value[2] = {};
    const DWORD length = GetEnvironmentVariableW(name, value, 2);
    if (length > 0) return true;
    return GetLastError() != ERROR_ENVVAR_NOT_FOUND;
}

inline bool NoColorRequested() {
    if (EnvironmentVariablePresent(L"NO_COLOR")) return true;

    wchar_t term[32] = {};
    const DWORD termLength = GetEnvironmentVariableW(L"TERM", term, 32);
    if (termLength > 0 && termLength < 32 && _wcsicmp(term, L"dumb") == 0) return true;
    return false;
}

// Enables VT sequences on a real console handle. A mintty/MSYS pty presents
// itself as a pipe with TERM set and renders ANSI directly; a redirected file
// is neither, so color stays off there.
inline bool EnableConsoleColor(HANDLE out) {
    if (out == nullptr || out == INVALID_HANDLE_VALUE) return false;
    if (NoColorRequested()) return false;

#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif
    DWORD mode = 0;
    if (GetConsoleMode(out, &mode)) {
        if ((mode & ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0) return true;
        return SetConsoleMode(out, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING) != FALSE;
    }

    if (GetFileType(out) == FILE_TYPE_PIPE) {
        wchar_t term[32] = {};
        const DWORD termLength = GetEnvironmentVariableW(L"TERM", term, 32);
        return termLength > 0 && termLength < 32 && _wcsicmp(term, L"dumb") != 0;
    }
    return false;
}

inline HANDLE LauncherStdoutHandle() {
    HANDLE handle = GetStdHandle(STD_OUTPUT_HANDLE);
    if (handle && handle != INVALID_HANDLE_VALUE && GetFileType(handle) != FILE_TYPE_UNKNOWN) {
        return handle;
    }
    const int fd = _fileno(stdout);
    if (fd >= 0) {
        const intptr_t osHandle = _get_osfhandle(fd);
        if (osHandle != -1) return reinterpret_cast<HANDLE>(osHandle);
    }
    return handle;
}

// --- log formatting ---------------------------------------------------------

inline const wchar_t* LevelTag(LogLevel level) {
    switch (level) {
        case LogLevel::Warn:
            return L"warn ";
        case LogLevel::Error:
            return L"error";
        case LogLevel::Info:
        default:
            return L"info ";
    }
}

inline const wchar_t* LevelSgr(LogLevel level) {
    switch (level) {
        case LogLevel::Warn:
            return L"1;33";
        case LogLevel::Error:
            return L"1;31";
        case LogLevel::Info:
        default:
            return L"36";
    }
}

struct PluginMessage {
    enum class Kind { Start, Metadata, Loaded, Rejected, Detail };
    Kind kind = Kind::Detail;
    std::wstring name;
    std::wstring mod;
    std::wstring rest;
};

inline bool ParsePluginMessage(const std::wstring& message, PluginMessage& out) {
    if (!StartsWith(message, L"plugin '")) return false;
    const std::size_t nameEnd = message.find(L'\'', 8);
    if (nameEnd == std::wstring::npos) return false;
    out.name = message.substr(8, nameEnd - 8);

    std::size_t restStart = nameEnd + 1;
    if (restStart + 7 <= message.size() && message.compare(restStart, 7, L" (mod '") == 0) {
        const std::size_t modStart = restStart + 7;
        const std::size_t modEnd = message.find(L"'): ", modStart);
        if (modEnd == std::wstring::npos) return false;
        out.mod = message.substr(modStart, modEnd - modStart);
        restStart = modEnd + 4;
    } else if (restStart + 2 <= message.size() && message.compare(restStart, 2, L": ") == 0) {
        restStart += 2;
    } else {
        return false;
    }

    out.rest = message.substr(restStart);
    if (StartsWith(out.rest, L"loading ")) {
        out.kind = PluginMessage::Kind::Start;
    } else if (StartsWith(out.rest, L"handle ")) {
        out.kind = PluginMessage::Kind::Metadata;
    } else if (out.rest == L"Load returned true") {
        out.kind = PluginMessage::Kind::Loaded;
    } else if (StartsWith(out.rest, L"rejected - ")) {
        out.kind = PluginMessage::Kind::Rejected;
        out.rest = out.rest.substr(11);
    } else if (out.rest == L"rejected") {
        out.kind = PluginMessage::Kind::Rejected;
        out.rest = L"rejected";
    } else {
        out.kind = PluginMessage::Kind::Detail;
    }
    return true;
}

inline bool IsModSkipWarning(const LogLine& line) {
    return line.level == LogLevel::Warn && StartsWith(line.message, L"plugins: mod") &&
           EndsWith(line.message, L"- skipped");
}

inline std::wstring ModSkipReason(std::wstring_view message) {
    if (message.find(L"has no path - skipped") != std::wstring_view::npos) {
        return L"descriptor has no path - skipped";
    }
    if (message.find(L"does not exist - skipped") != std::wstring_view::npos) {
        return L"directory does not exist - skipped";
    }
    if (message.find(L"could not be read - skipped") != std::wstring_view::npos) {
        return L"could not be read - skipped";
    }
    if (message.find(L"is larger than") != std::wstring_view::npos) {
        return L"descriptor too large - skipped";
    }
    if (message.find(L"cannot list") != std::wstring_view::npos) {
        return L"directory cannot be listed - skipped";
    }
    return L"mod descriptor skipped";
}

inline bool IsSectionHeader(const std::wstring& message) {
    return StartsWith(message, L"plugins: core phase: scanning ") ||
           StartsWith(message, L"plugins: mod phase: discovering mod plugins");
}

inline bool IsPluginSummary(const std::wstring& message) {
    if (!StartsWith(message, L"plugins: ")) return false;
    const std::wstring_view rest(message.data() + 9, message.size() - 9);
    if (rest.find(L" loaded, ") != std::wstring_view::npos && EndsWith(rest, L" rejected")) {
        return true;
    }
    if (rest.find(L" core, ") != std::wstring_view::npos) return true;
    if (StartsWith(rest, L"core phase complete:")) return true;
    if (StartsWith(rest, L"core phase is done")) return true;
    if (EndsWith(rest, L"candidate(s)")) return true;
    return false;
}

class LogPresenter {
public:
    LogPresenter(const Theme& theme, bool showTimestamps)
        : theme_(theme), showTimestamps_(showTimestamps) {}

    bool showTimestamps() const { return showTimestamps_; }

    std::vector<std::wstring> Feed(const std::wstring& rawLine) {
        std::vector<std::wstring> out;
        const LogLine line = ParseLogLine(rawLine);

        if (IsModSkipWarning(line)) {
            const std::wstring reason = ModSkipReason(line.message);
            if (hasSkipGroup_ && reason != skipReason_) FlushSkip(out);
            if (!hasSkipGroup_) {
                hasSkipGroup_ = true;
                skipReason_ = reason;
                skipFirstRaw_ = line.message;
                skipTimestamp_ = line.timestamp;
                skipHasTimestamp_ = line.hasTimestamp;
                skipCount_ = 0;
            }
            ++skipCount_;
            return out;
        }
        if (hasSkipGroup_) FlushSkip(out);

        PluginMessage plugin;
        if (ParsePluginMessage(line.message, plugin)) {
            HandlePlugin(line, plugin, out);
            return out;
        }

        // A plugin's lines can be interleaved with other log lines during Load; keep the
        // pending entry open so it prints once with its outcome, version and details.
        HandleGeneral(line, out);
        return out;
    }

    std::vector<std::wstring> Finish() {
        std::vector<std::wstring> out;
        FlushActive(out);
        FlushSkip(out);
        return out;
    }

private:
    enum class PluginStatus { Pending, Loaded, Rejected };

    struct PluginEntry {
        PluginStatus status = PluginStatus::Pending;
        std::wstring name;
        std::wstring mod;
        bool hasVersion = false;
        std::wstring version;
        std::wstring author;
        std::wstring reason;
        std::wstring timestamp;
        bool hasTimestamp = false;
        std::vector<LogLine> details;
    };

    std::wstring TimestampPrefix(bool hasTimestamp, const std::wstring& timestamp) const {
        if (!showTimestamps_ || !hasTimestamp) return std::wstring();
        return theme_.Paint(L"[" + timestamp + L"]", L"2") + L" ";
    }

    std::wstring PaintMessage(const std::wstring& message) const {
        const std::size_t split = message.find(L": ");
        if (split == std::wstring::npos || split == 0) return message;
        return theme_.Paint(message.substr(0, split + 1), L"1;36") +
               message.substr(split + 1);
    }

    std::wstring FormatMessageText(const LogLine& line) const {
        if (line.level == LogLevel::Warn) {
            return theme_.Paint(line.message, L"1;33");
        }
        if (line.level == LogLevel::Error) {
            return theme_.Paint(line.message, L"1;31");
        }
        return PaintMessage(line.message);
    }

    std::wstring FormatGeneric(const LogLine& line, const std::wstring& indent = L"  ") const {
        if (line.level == LogLevel::Unknown) return line.raw;
        std::wstring out;
        if (showTimestamps_) {
            out += TimestampPrefix(line.hasTimestamp, line.timestamp);
            out += indent;
            out += theme_.Paint(LevelTag(line.level), LevelSgr(line.level));
            out += L"  ";
        } else {
            out += indent;
        }

        out += FormatMessageText(line);
        return out;
    }

    std::wstring FormatDetail(const LogLine& line) const {
        const std::wstring indent = L"      ";
        if (line.level == LogLevel::Unknown) return line.raw;
        if (showTimestamps_) {
            std::wstring out = TimestampPrefix(line.hasTimestamp, line.timestamp);
            out += indent;
            out += theme_.Paint(LevelTag(line.level), LevelSgr(line.level));
            out += L"  ";
            out += line.message;
            return out;
        }

        const wchar_t* sgr = L"2";
        if (line.level == LogLevel::Warn) sgr = L"33";
        else if (line.level == LogLevel::Error) sgr = L"31";
        return indent + theme_.Paint(line.message, sgr);
    }

    std::wstring FormatSection(const LogLine& line) const {
        std::wstring title;
        std::wstring detail;
        if (StartsWith(line.message, L"plugins: core phase: scanning ")) {
            title = L"Core plugins";
            detail = line.message.substr(30);
        } else {
            title = L"Mod plugins";
            detail = line.message.substr(std::wstring(L"plugins: mod phase: ").size());
        }

        std::wstring main = detail;
        std::wstring note;
        const std::size_t paren = detail.rfind(L" (");
        if (paren != std::wstring::npos && detail.back() == L')') {
            main = detail.substr(0, paren);
            note = detail.substr(paren + 1);
        }

        std::wstring out = TimestampPrefix(line.hasTimestamp, line.timestamp);
        out += theme_.Paint(L"== " + title + L" ==", L"1;36");
        if (!main.empty()) out += L"  " + main;
        if (!note.empty()) out += L"  " + theme_.Paint(note, L"2");
        return out;
    }

    std::wstring FormatSummary(const LogLine& line) const {
        const std::wstring rest = line.message.substr(9);
        std::wstring out = TimestampPrefix(line.hasTimestamp, line.timestamp);
        out += L"  ";
        out += theme_.Paint(L"summary", L"1;35");
        out += L"  ";
        out += theme_.Paint(rest, L"1");
        return out;
    }

    std::wstring FormatEntry(const PluginEntry& entry) const {
        const wchar_t* statusText = L"loading";
        const wchar_t* statusSgr = L"33";
        if (entry.status == PluginStatus::Loaded) {
            statusText = L"loaded";
            statusSgr = L"1;32";
        } else if (entry.status == PluginStatus::Rejected) {
            statusText = L"rejected";
            statusSgr = L"1;31";
        }

        std::wstring out = TimestampPrefix(entry.hasTimestamp, entry.timestamp);
        out += L"  ";
        const std::wstring marker = std::wstring(L"[") + statusText + L"]";
        out += theme_.Paint(marker, statusSgr);
        const std::size_t column = 11;
        if (marker.size() < column) out += std::wstring(column - marker.size(), L' ');
        else out += L' ';
        out += theme_.Paint(entry.name, L"1;36");
        if (!entry.mod.empty()) {
            out += L" " + theme_.Paint(L"(mod '" + entry.mod + L"')", L"35");
        }
        if (entry.hasVersion && !entry.version.empty()) {
            out += L" " + entry.version;
        }
        if (!entry.author.empty() && entry.author != L"unknown author") {
            out += theme_.Paint(L" by " + entry.author, L"2");
        }
        return out;
    }

    void PushLine(std::vector<std::wstring>& out, const std::wstring& line,
                  bool blankBefore = false, bool summary = false) {
        if (blankBefore && emittedAny_ && !lastLineBlank_) {
            out.push_back(L"");
            lastLineBlank_ = true;
        }

        out.push_back(line);
        lastLineBlank_ = line.empty();
        emittedAny_ = true;
        lastLineSummary_ = summary && !line.empty();
    }

    void EmitEntry(const PluginEntry& entry, std::vector<std::wstring>& out) {
        PushLine(out, FormatEntry(entry), true);
        for (const LogLine& detail : entry.details) {
            PushLine(out, FormatDetail(detail));
        }

        if (entry.status == PluginStatus::Rejected) {
            std::wstring reason;
            if (showTimestamps_) {
                reason = TimestampPrefix(entry.hasTimestamp, entry.timestamp);
            }
            reason += L"      ";
            reason += theme_.Paint(L"reason:", L"1;31");
            reason += L" ";
            reason += theme_.Paint(entry.reason.empty() ? L"rejected" : entry.reason, L"31");
            PushLine(out, reason);
        }
    }

    void FlushActive(std::vector<std::wstring>& out) {
        if (!hasActive_) return;
        EmitEntry(active_, out);
        hasActive_ = false;
        active_ = PluginEntry{};
    }

    void ApplyMetadata(PluginEntry& entry, const std::wstring& rest) const {
        // handle %u, version %s by %s
        const std::size_t versionAt = rest.find(L", version ");
        if (versionAt == std::wstring::npos) return;
        const std::size_t versionStart = versionAt + 10;
        const std::size_t byAt = rest.find(L" by ", versionStart);
        entry.hasVersion = true;
        entry.version = rest.substr(versionStart, byAt == std::wstring::npos ? std::wstring::npos
                                                                              : byAt - versionStart);
        if (byAt != std::wstring::npos) entry.author = rest.substr(byAt + 4);
    }

    PluginEntry NewEntry(const LogLine& line, const PluginMessage& plugin) const {
        PluginEntry entry;
        entry.name = plugin.name;
        entry.mod = plugin.mod;
        entry.timestamp = line.timestamp;
        entry.hasTimestamp = line.hasTimestamp;
        return entry;
    }

    void HandlePlugin(const LogLine& line, const PluginMessage& plugin,
                      std::vector<std::wstring>& out) {
        using Kind = PluginMessage::Kind;

        if (plugin.kind == Kind::Start) {
            FlushActive(out);
            active_ = NewEntry(line, plugin);
            hasActive_ = true;
            return;
        }

        if (plugin.kind == Kind::Detail) {
            if (hasActive_) {
                // The loading line can name the plugin by file id while later lines use
                // its declared name; during Load everything belongs to the active entry.
                LogLine detail = line;
                detail.message = plugin.rest;
                active_.details.push_back(detail);
            } else {
                PushLine(out, FormatPluginLog(line, plugin), lastLineSummary_);
            }
            return;
        }

        if (!hasActive_) {
            active_ = NewEntry(line, plugin);
            hasActive_ = true;
        }
        if (!plugin.name.empty()) active_.name = plugin.name;
        if (!plugin.mod.empty()) active_.mod = plugin.mod;
        active_.timestamp = line.timestamp;
        active_.hasTimestamp = line.hasTimestamp;

        switch (plugin.kind) {
            case Kind::Metadata:
                ApplyMetadata(active_, plugin.rest);
                break;
            case Kind::Loaded:
                active_.status = PluginStatus::Loaded;
                EmitEntry(active_, out);
                hasActive_ = false;
                active_ = PluginEntry{};
                break;
            case Kind::Rejected:
                active_.status = PluginStatus::Rejected;
                active_.reason = plugin.rest;
                EmitEntry(active_, out);
                hasActive_ = false;
                active_ = PluginEntry{};
                break;
            case Kind::Start:
            case Kind::Detail:
                break;
        }
    }

    std::wstring FormatPluginLog(const LogLine& line, const PluginMessage& plugin) const {
        LogLine adjusted = line;
        std::wstring label = plugin.name;
        if (!plugin.mod.empty()) label += L" (mod '" + plugin.mod + L"')";
        adjusted.message = label + L": " + plugin.rest;
        return FormatGeneric(adjusted);
    }

    void FlushSkip(std::vector<std::wstring>& out) {
        if (!hasSkipGroup_) return;
        if (skipCount_ == 1) {
            LogLine line;
            line.hasTimestamp = skipHasTimestamp_;
            line.timestamp = skipTimestamp_;
            line.level = LogLevel::Warn;
            line.message = skipFirstRaw_;
            line.raw = skipFirstRaw_;
            PushLine(out, FormatGeneric(line), true);
        } else {
            std::wstring text;
            if (showTimestamps_) {
                text += TimestampPrefix(skipHasTimestamp_, skipTimestamp_);
                text += L"  ";
                text += theme_.Paint(L"warn ", L"1;33");
                text += L"  ";
            } else {
                text += L"  ";
            }
            text += theme_.Paint(std::to_wstring(skipCount_), L"1;33");
            text += L" mod(s) skipped: ";
            text += skipReason_;
            text += L" (details in the CK2SE log)";
            PushLine(out, text, true);
        }
        hasSkipGroup_ = false;
        skipReason_.clear();
        skipFirstRaw_.clear();
        skipTimestamp_.clear();
        skipHasTimestamp_ = false;
        skipCount_ = 0;
    }

    void HandleGeneral(const LogLine& line, std::vector<std::wstring>& out) {
        if (line.level == LogLevel::Unknown) {
            PushLine(out, line.raw, lastLineSummary_);
            return;
        }
        if (IsSectionHeader(line.message)) {
            PushLine(out, FormatSection(line), true);
            PushLine(out, L"");
            return;
        }
        if (IsPluginSummary(line.message)) {
            PushLine(out, FormatSummary(line), !lastLineSummary_, true);
            return;
        }
        PushLine(out, FormatGeneric(line), lastLineSummary_);
    }

    Theme theme_;
    bool showTimestamps_ = false;
    bool emittedAny_ = false;
    bool lastLineBlank_ = false;
    bool lastLineSummary_ = false;
    bool hasActive_ = false;
    PluginEntry active_;
    bool hasSkipGroup_ = false;
    std::wstring skipReason_;
    std::wstring skipFirstRaw_;
    std::wstring skipTimestamp_;
    bool skipHasTimestamp_ = false;
    std::size_t skipCount_ = 0;
};

}  // namespace launcher
}  // namespace ck2se
