#include "ck2net_rules.h"

#include <windows.h>

#include <atomic>
#include <cstdio>
#include <cstring>
#include <string>

namespace ck2net {
namespace {

// The engine parses script files on parallel threads, so the telemetry counters and the
// once-only log guards must be safe under concurrent calls.
struct AtomicHookCounters {
    std::atomic<std::uint64_t> entries{0};
    std::atomic<std::uint64_t> matched{0};
    std::atomic<std::uint64_t> refused{0};
    std::atomic<std::uint64_t> unknownWords{0};
};

HookCounters Snapshot(const AtomicHookCounters& counters) noexcept {
    HookCounters result;
    result.entries = counters.entries.load(std::memory_order_relaxed);
    result.matched = counters.matched.load(std::memory_order_relaxed);
    result.refused = counters.refused.load(std::memory_order_relaxed);
    result.unknownWords = counters.unknownWords.load(std::memory_order_relaxed);
    return result;
}

void Reset(AtomicHookCounters& counters) noexcept {
    counters.entries.store(0, std::memory_order_relaxed);
    counters.matched.store(0, std::memory_order_relaxed);
    counters.refused.store(0, std::memory_order_relaxed);
    counters.unknownWords.store(0, std::memory_order_relaxed);
}

CreatorCallbacks g_callbacks;
EffectCallbacks g_effectCallbacks;
AtomicHookCounters g_counters;
AtomicHookCounters g_effectCounters;
TextClauseCallbacks g_textCallbacks;
AtomicHookCounters g_textCounters;        // the trigger class
AtomicHookCounters g_textEffectCounters;  // the effect class

// The first four distinct unknown words, once each: the parser sees thousands.
constexpr std::size_t kLoggedWords = 4;
char g_loggedWords[kLoggedWords][kTokenTextMax];
std::size_t g_loggedCount = 0;
SRWLOCK g_logLock = SRWLOCK_INIT;
std::atomic<bool> g_saidMatched{false};
std::atomic<bool> g_saidRefused{false};
std::atomic<bool> g_saidEffectMatched{false};
std::atomic<bool> g_saidEffectRefused{false};

struct LogLock {
    LogLock() noexcept { AcquireSRWLockExclusive(&g_logLock); }
    ~LogLock() noexcept { ReleaseSRWLockExclusive(&g_logLock); }
    LogLock(const LogLock&) = delete;
    LogLock& operator=(const LogLock&) = delete;
};

void Say(int level, const char* text) noexcept {
    if (g_callbacks.log != nullptr && text != nullptr) g_callbacks.log(level, text);
}

void SayEffect(int level, const char* text) noexcept {
    if (g_effectCallbacks.log != nullptr && text != nullptr) g_effectCallbacks.log(level, text);
}

void LogUnknownWord(const Token& token) noexcept {
    char word[kTokenTextMax];
    bool shouldLog = false;
    {
        LogLock lock;
        if (g_loggedCount >= kLoggedWords) return;
        for (std::size_t index = 0; index < g_loggedCount; ++index) {
            if (std::strcmp(g_loggedWords[index], token.text) == 0) return;
        }

        std::memcpy(g_loggedWords[g_loggedCount], token.text, kTokenTextMax);
        g_loggedWords[g_loggedCount][kTokenTextMax - 1] = '\0';
        std::memcpy(word, g_loggedWords[g_loggedCount], kTokenTextMax);
        ++g_loggedCount;
        shouldLog = true;
    }

    if (!shouldLog) return;
    char line[kTokenTextMax + 96];
    std::snprintf(line, sizeof(line),
                  "clause creator: unknown word \"%s\" (kind 0xF, no registered key) - falling "
                  "through to the engine",
                  word);
    Say(0, line);
}

}  // namespace

bool ReadToken(const void* context, Token& out) noexcept {
    out = Token{};
    if (context == nullptr) return false;

    const auto* bytes = static_cast<const unsigned char*>(context);
    std::memcpy(&out.kind, bytes + kTokenOffset, sizeof(out.kind));

    const char* text = reinterpret_cast<const char*>(bytes + kTokenTextOffset);
    std::size_t length = 0;
    while (length + 1 < kTokenTextMax && text[length] != '\0') ++length;
    std::memcpy(out.text, text, length);
    out.text[length] = '\0';
    return true;
}

const char* KeyTextProblem(const char* text) noexcept {
    if (text == nullptr) return "null";
    if (text[0] == '\0') return "empty";
    if (text[0] >= '0' && text[0] <= '9') return "starts with a digit - the lexer reads a number";
    if (text[0] == '-') return "starts with a hyphen - the lexer reads a number";

    std::size_t length = 0;
    while (length <= kKeyTextMax && text[length] != '\0') {
        const char ch = text[length];
        const bool lower = ch >= 'a' && ch <= 'z';
        const bool digit = ch >= '0' && ch <= '9';
        if (!lower && !digit && ch != '_' && ch != '.') {
            if (ch >= 'A' && ch <= 'Z') return "has an upper-case letter - the match is case-sensitive";
            return "has a character outside [a-z0-9_.]";
        }
        ++length;
    }
    if (length > kKeyTextMax) {
        static const std::string kMessage =
            "is longer than a token's text (" + std::to_string(kKeyTextMax) + " bytes)";
        return kMessage.c_str();
    }
    return nullptr;
}

const char* NamespaceNameProblem(const char* text) noexcept {
    if (text == nullptr) return "null";
    if (text[0] == '\0') return "empty";
    if (text[0] >= '0' && text[0] <= '9') return "starts with a digit - the lexer reads a number";
    if (text[0] == '-') return "starts with a hyphen - the lexer reads a number";

    std::size_t length = 0;
    while (length <= kKeyTextMax && text[length] != '\0') {
        const char ch = text[length];
        const bool letter = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z');
        const bool digit = ch >= '0' && ch <= '9';
        if (!letter && !digit && ch != '_') {
            if (ch == '.') return "contains a dot - a namespace name is the part before the dot";
            return "has a character outside [A-Za-z0-9_]";
        }
        ++length;
    }
    if (length > kKeyTextMax) {
        static const std::string kMessage =
            "is longer than a token's text (" + std::to_string(kKeyTextMax) + " bytes)";
        return kMessage.c_str();
    }
    return nullptr;
}

const char* EventNameProblem(const char* text) noexcept {
    if (text == nullptr) return "null";
    if (text[0] == '\0') return "empty";
    if (text[0] >= '0' && text[0] <= '9') return "starts with a digit - the lexer reads a number";
    if (text[0] == '-') return "starts with a hyphen - the lexer reads a number";

    std::size_t length = 0;
    while (length <= kKeyTextMax && text[length] != '\0') {
        const char ch = text[length];
        const bool letter = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z');
        const bool digit = ch >= '0' && ch <= '9';
        if (!letter && !digit && ch != '_' && ch != '.')
            return "has a character outside [A-Za-z0-9_.]";
        ++length;
    }
    if (length > kKeyTextMax) {
        static const std::string kMessage =
            "is longer than a token's text (" + std::to_string(kKeyTextMax) + " bytes)";
        return kMessage.c_str();
    }
    return nullptr;
}

KeyTable::AddResult KeyTable::Add(const char* scriptKey, const char* source, void* body,
                                  void* state, void (*releaseState)(void*),
                                  KeyKind kind, std::int32_t valueKind) noexcept {
    if (KeyTextProblem(scriptKey) != nullptr) return AddResult::InvalidText;
    if (body == nullptr) return AddResult::InvalidText;
    if (Find(scriptKey) != nullptr) return AddResult::Duplicate;
    try {
        m_keys.push_back(Key{});
    } catch (...) {
        return AddResult::Full;
    }

    Key& key = m_keys.back();
    std::memcpy(key.text, scriptKey, std::strlen(scriptKey) + 1);
    if (source != nullptr) {
        const std::size_t length = std::strlen(source);
        std::memcpy(key.source, source, length < kModIdMax ? length : kModIdMax);
    }
    key.body = body;
    key.state = state;
    key.releaseState = releaseState;
    key.kind = kind;
    key.valueKind = valueKind;
    return AddResult::Added;
}

const Key* KeyTable::Find(const char* scriptKey) const noexcept {
    if (scriptKey == nullptr) return nullptr;
    for (const Key& key : m_keys) {
        if (std::strcmp(key.text, scriptKey) == 0) return &key;
    }
    return nullptr;
}

const Key* KeyTable::FindN(const char* text, std::size_t length) const noexcept {
    if (text == nullptr || length == 0 || length > kKeyTextMax) return nullptr;
    for (const Key& key : m_keys) {
        if (std::strlen(key.text) != length) continue;
        if (std::memcmp(key.text, text, length) == 0) return &key;
    }
    return nullptr;
}

const Key* KeyTable::At(std::size_t index) const noexcept {
    return index < m_keys.size() ? &m_keys[index] : nullptr;
}

void KeyTable::Rollback(std::size_t mark) noexcept {
    if (mark < m_keys.size()) m_keys.resize(mark);
}

void KeyTable::Release() noexcept {
    for (Key& key : m_keys) {
        if (key.releaseState != nullptr && key.state != nullptr) key.releaseState(key.state);
        key.state = nullptr;
        key.body = nullptr;
    }
    m_keys.clear();
}

Match MatchCreatorContext(const KeyTable& table, const void* context,
                          KeyKind kind) noexcept {
    Match match;
    if (!ReadToken(context, match.token)) {
        match.outcome = MatchOutcome::NoToken;
        return match;
    }
    if (match.token.kind != kUnknownWordKind) {
        match.outcome = MatchOutcome::NotAWord;
        return match;
    }
    match.key = table.Find(match.token.text);
// A key of the other kind is reported as an unknown word, never built with the wrong shape.
    if (match.key != nullptr && match.key->kind != kind) match.key = nullptr;
    match.outcome = match.key != nullptr ? MatchOutcome::Matched : MatchOutcome::UnknownWord;
    return match;
}

Match MatchEffectContext(const KeyTable& table, const void* context) noexcept {
    Match match;
    if (!ReadToken(context, match.token)) {
        match.outcome = MatchOutcome::NoToken;
        return match;
    }
// Text only: the kind may already be an interned id here.
    match.key = table.Find(match.token.text);
    if (match.key != nullptr && match.key->kind != KeyKind::Effect) match.key = nullptr;
    match.outcome = match.key != nullptr ? MatchOutcome::Matched : MatchOutcome::UnknownWord;
    return match;
}

void SetCreatorCallbacks(const CreatorCallbacks& callbacks) noexcept {
    g_callbacks = callbacks;
}

extern "C" void* __fastcall ClauseCreatorHook(void* context, char topLevel, void* arg2,
                                              void* arg3) noexcept {
    g_counters.entries.fetch_add(1, std::memory_order_relaxed);

    const Match match =
        g_callbacks.keys != nullptr ? MatchCreatorContext(*g_callbacks.keys, context) : Match{};

    if (match.outcome == MatchOutcome::Matched) {
        void* clause = g_callbacks.makeClause != nullptr
                           ? g_callbacks.makeClause(g_callbacks.user, *match.key, context, topLevel)
                           : nullptr;
        if (clause != nullptr) {
            g_counters.matched.fetch_add(1, std::memory_order_relaxed);
            if (!g_saidMatched.exchange(true, std::memory_order_relaxed)) {
                char line[kTokenTextMax + 96];
                std::snprintf(line, sizeof(line),
                              "clause creator: key \"%s\" matched - returning our composite (slot 6 "
                              "is the host's Evaluate)",
                              match.key->text);
                Say(0, line);
            }
            return clause;
        }

// Fail closed: a matched key that cannot be built is the engine's own clause.
        g_counters.refused.fetch_add(1, std::memory_order_relaxed);
        if (!g_saidRefused.exchange(true, std::memory_order_relaxed)) {
            char line[kTokenTextMax + 128];
            std::snprintf(line, sizeof(line),
                          "clause creator: key \"%s\" matched but no clause could be built - falling "
                          "through to the engine",
                          match.key->text);
            Say(1, line);
        }
    } else if (match.outcome == MatchOutcome::UnknownWord) {
        g_counters.unknownWords.fetch_add(1, std::memory_order_relaxed);
        LogUnknownWord(match.token);
    }

    // The target is never called directly: the trampoline is the only way back in.
    void* clause = g_callbacks.original != nullptr
                       ? g_callbacks.original(context, topLevel, arg2, arg3)
                       : nullptr;
// The engine may have built its raw-text owner: swapping its vtable is what resolves the word later.
    if (clause != nullptr && g_callbacks.adoptUnknown != nullptr) {
        clause = g_callbacks.adoptUnknown(g_callbacks.user, clause, context);
    }
    return clause;
}

HookCounters Counters() noexcept { return Snapshot(g_counters); }

void ResetCounters() noexcept {
    Reset(g_counters);
    {
        LogLock lock;
        g_loggedCount = 0;
    }
    g_saidMatched.store(false, std::memory_order_relaxed);
    g_saidRefused.store(false, std::memory_order_relaxed);
}

void SetEffectCallbacks(const EffectCallbacks& callbacks) noexcept {
    g_effectCallbacks = callbacks;
}

// A match appends the plugin's effect and the engine's factory is not entered at all.
extern "C" void __fastcall EffectFactoryHook(void* block, void* context, int id) noexcept {
    g_effectCounters.entries.fetch_add(1, std::memory_order_relaxed);

    const Match match = g_effectCallbacks.keys != nullptr
                            ? MatchEffectContext(*g_effectCallbacks.keys, context)
                            : Match{};

    if (match.outcome == MatchOutcome::Matched) {
        const bool built =
            g_effectCallbacks.makeEffect != nullptr &&
            g_effectCallbacks.makeEffect(g_effectCallbacks.user, *match.key, block, context, id);
        if (built) {
            g_effectCounters.matched.fetch_add(1, std::memory_order_relaxed);
            if (!g_saidEffectMatched.exchange(true, std::memory_order_relaxed)) {
                char line[kTokenTextMax + 96];
                std::snprintf(line, sizeof(line),
                              "effect factory: key \"%s\" matched - appending our clause (slot 12 is "
                              "the host's Execute)",
                              match.key->text);
                SayEffect(0, line);
            }
            return;
        }

// Fail closed: a matched key that could not be appended is the engine's own clause.
        g_effectCounters.refused.fetch_add(1, std::memory_order_relaxed);
        if (!g_saidEffectRefused.exchange(true, std::memory_order_relaxed)) {
            char line[kTokenTextMax + 128];
            std::snprintf(line, sizeof(line),
                          "effect factory: key \"%s\" matched but could not be appended - falling "
                          "through to the engine",
                          match.key->text);
            SayEffect(1, line);
        }
    } else if (match.outcome == MatchOutcome::UnknownWord) {
// Count it, do not log it: a first run would drown in the engine's own vocabulary.
        g_effectCounters.unknownWords.fetch_add(1, std::memory_order_relaxed);
    }

    // The target is never called directly: the trampoline is the only way back in.
    if (g_effectCallbacks.original != nullptr) g_effectCallbacks.original(block, context, id);

    // The engine's default arm appends its raw-text owner as the block's last child for a
    // word it did not recognise. Adopt that one object so its Execute resolves by name.
    if (block != nullptr && g_effectCallbacks.adoptUnknownEffect != nullptr) {
        g_effectCallbacks.adoptUnknownEffect(g_effectCallbacks.user, block, context);
    }
}

HookCounters EffectCounters() noexcept { return Snapshot(g_effectCounters); }

void ResetEffectCounters() noexcept {
    Reset(g_effectCounters);
    g_saidEffectMatched.store(false, std::memory_order_relaxed);
    g_saidEffectRefused.store(false, std::memory_order_relaxed);
}


namespace {

// The string at +0x60, read without trusting it: false keeps the caller on the engine's own slot.
bool ReadClauseText(const void* clause, const char*& text, std::size_t& length) noexcept {
    text = nullptr;
    length = 0;
    if (clause == nullptr) return false;

    const auto* bytes = static_cast<const unsigned char*>(clause);
    std::size_t lengthField = 0;
    std::size_t capacity = 0;
    __try {
        std::memcpy(&lengthField, bytes + kTextClauseLengthOffset, sizeof(lengthField));
        std::memcpy(&capacity, bytes + kTextClauseCapacityOffset, sizeof(capacity));
        if (lengthField == 0 || lengthField > kTextClauseMaxText || capacity < lengthField) {
            return false;
        }
        const char* data = nullptr;
        if (capacity < 0x10) {
            data = reinterpret_cast<const char*>(bytes + kTextClauseTextOffset);
        } else {
            std::memcpy(&data, bytes + kTextClauseTextOffset, sizeof(data));
        }
        if (data == nullptr) return false;
// Touch the last byte first, so a bad header faults here rather than later.
        volatile const char end = data[lengthField - 1];
        (void)end;
        text = data;
        length = lengthField;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        text = nullptr;
        length = 0;
        return false;
    }
    return true;
}

bool IsSpace(char ch) noexcept {
    return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n';
}

// The lexer's number shape: a digit or '-' first, then digits, '-' or '.'.
bool IsNumberText(const char* text, std::size_t length) noexcept {
    if (length == 0) return false;
    if (!((text[0] >= '0' && text[0] <= '9') || text[0] == '-')) return false;
    for (std::size_t index = 0; index < length; ++index) {
        const char ch = text[index];
        if (!((ch >= '0' && ch <= '9') || ch == '-' || ch == '.')) return false;
    }
    return true;
}

bool EqualsText(const char* text, std::size_t length, const char* literal) noexcept {
    const std::size_t literalLength = std::strlen(literal);
    return length == literalLength && std::memcmp(text, literal, length) == 0;
}

bool IsOperatorChar(char ch) noexcept {
    return ch == '=' || ch == '<' || ch == '>' || ch == '!';
}

bool IsWordEnd(char ch) noexcept {
    return IsSpace(ch) || IsOperatorChar(ch) || ch == '{' || ch == '}' || ch == '\0';
}

}  // namespace

bool ReadCapturedStatement(const void* clause, CapturedStatement& out) noexcept {
    out = CapturedStatement{};

    const char* text = nullptr;
    std::size_t length = 0;
    if (!ReadClauseText(clause, text, length)) return false;

    std::size_t index = 0;
    while (index < length && IsSpace(text[index])) ++index;
    const std::size_t wordStart = index;
    while (index < length && !IsWordEnd(text[index])) ++index;
    if (index == wordStart) return false;  // no word: the engine's behaviour

    out.word = text + wordStart;
    out.wordLength = index - wordStart;

    while (index < length && IsSpace(text[index])) ++index;
    if (index < length && IsOperatorChar(text[index])) {
        const std::size_t operatorStart = index;
        while (index < length && IsOperatorChar(text[index])) ++index;
        out.operatorText = text + operatorStart;
        out.operatorLength = index - operatorStart;
// Only "=" is a ck2net key: any other operator is refused, never read as the value.
        if (out.operatorLength != 1 || out.operatorText[0] != '=') {
            out.form = CapturedStatement::Form::UnsupportedOperator;
            return true;
        }
        while (index < length && IsSpace(text[index])) ++index;
    }
    if (index >= length) {
        out.form = CapturedStatement::Form::Missing;
        return true;
    }
    if (text[index] == '{') {
        out.form = CapturedStatement::Form::Block;
        return true;
    }

    const std::size_t valueStart = index;
    while (index < length && text[index] != '\0') ++index;
    std::size_t valueEnd = index;
    while (valueEnd > valueStart && IsSpace(text[valueEnd - 1])) --valueEnd;
    if (valueEnd == valueStart) {
        out.form = CapturedStatement::Form::Missing;
        return true;
    }

    out.value = text + valueStart;
    out.valueLength = valueEnd - valueStart;
    if (IsNumberText(out.value, out.valueLength)) {
        out.form = CapturedStatement::Form::Number;
    } else if (EqualsText(out.value, out.valueLength, "yes")) {
        out.form = CapturedStatement::Form::Bool;
    } else if (EqualsText(out.value, out.valueLength, "no")) {
        out.form = CapturedStatement::Form::Bool;
        out.saysNo = true;
    } else {
        out.form = CapturedStatement::Form::Text;
    }
    return true;
}

void SetTextClauseCallbacks(const TextClauseCallbacks& callbacks) noexcept {
    g_textCallbacks = callbacks;
}

// A word with no registered key is the engine's slot, untouched.
extern "C" unsigned char __fastcall TextClauseEvaluateHook(void* clause,
                                                           void* context) noexcept {
    g_textCounters.entries.fetch_add(1, std::memory_order_relaxed);

    CapturedStatement statement;
    const Key* key = nullptr;
    if (g_textCallbacks.keys != nullptr && ReadCapturedStatement(clause, statement)) {
        key = g_textCallbacks.keys->FindN(statement.word, statement.wordLength);
        if (key != nullptr && key->kind != KeyKind::Trigger) key = nullptr;
    }

    if (key != nullptr && g_textCallbacks.invokeTrigger != nullptr) {
        g_textCounters.matched.fetch_add(1, std::memory_order_relaxed);
        return g_textCallbacks.invokeTrigger(g_textCallbacks.user, clause, *key, statement,
                                             context);
    }

    g_textCounters.unknownWords.fetch_add(1, std::memory_order_relaxed);
    return g_textCallbacks.originalTrigger != nullptr
               ? g_textCallbacks.originalTrigger(clause, context)
               : 0;
}

// Same decision; a miss is the engine's walker.
extern "C" void __fastcall TextClauseExecuteHook(void* clause, void* context) noexcept {
    g_textEffectCounters.entries.fetch_add(1, std::memory_order_relaxed);

    CapturedStatement statement;
    const Key* key = nullptr;
    if (g_textCallbacks.keys != nullptr && ReadCapturedStatement(clause, statement)) {
        key = g_textCallbacks.keys->FindN(statement.word, statement.wordLength);
        if (key != nullptr && key->kind != KeyKind::Effect) key = nullptr;
    }

    if (key != nullptr && g_textCallbacks.invokeEffect != nullptr) {
        g_textEffectCounters.matched.fetch_add(1, std::memory_order_relaxed);
        g_textCallbacks.invokeEffect(g_textCallbacks.user, clause, *key, statement, context);
        return;
    }

    g_textEffectCounters.unknownWords.fetch_add(1, std::memory_order_relaxed);
    if (g_textCallbacks.originalEffect != nullptr) {
        g_textCallbacks.originalEffect(clause, context);
    }
}

HookCounters TextCounters() noexcept { return Snapshot(g_textCounters); }

void ResetTextCounters() noexcept {
    Reset(g_textCounters);
    Reset(g_textEffectCounters);
}

HookCounters TextEffectCounters() noexcept { return Snapshot(g_textEffectCounters); }

}  // namespace ck2net
