// The clause hooks, engine-free half: the plugin supplies the two calls and the key table; nothing here knows an engine address.
// The creator's context: +0x30 the cached token record { u32 id; char text[512] } (0x204 stride), +0x234 the '=', +0x438 the value (0x140C33500#L52-L96).
// A word the token table does not hold arrives as kind 0xF, interned on the value path (0x1406DB290#L157).
// The effect factory (0x140544C50) is the statement consumer: the effect hook must run the child's tail -
// slot 3 with the context for a block body, slot 7 with ctx+0x438 for a scalar - or the parent cursor parses
// the body itself and its '}' closes the parent early. The trigger creator runs those slots itself.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ck2net {

constexpr std::size_t kTokenOffset = 0x30;       // ctx+0x30: the 0x204-byte record
constexpr std::size_t kTokenTextOffset = 0x34;   // ctx+0x34: the id's 4 bytes, then text
constexpr std::size_t kTokenRecordSize = 0x204;  // 4 + 512, the record's stride
constexpr std::size_t kTokenTextMax = 512;       // the text field, including the NUL

constexpr std::size_t kValueTokenOffset = 0x438;

// Kind 0xF: a word absent from the token table (0x1406DB290#L157).
constexpr std::int32_t kUnknownWordKind = 0xF;

struct Token {
    std::int32_t kind = 0;
    char text[kTokenTextMax] = {};  // NUL-terminated, truncated to 511 bytes
};

bool ReadToken(const void* context, Token& out) noexcept;

// The text field holds 512 bytes including the NUL, so a key is at most 511 characters.
constexpr std::size_t kKeyTextMax = kTokenTextMax - 1;
constexpr std::size_t kModIdMax = 63;

// A script key is lower-case [a-z0-9_.], no leading digit or hyphen, at most kKeyTextMax bytes.
const char* KeyTextProblem(const char* text) noexcept;

// A namespace name is [A-Za-z0-9_], no leading digit or hyphen, no dot, at most kKeyTextMax bytes:
// the engine stores the `namespace =` token text verbatim (0x1406CC5B0#L409-L470) and splits an
// event id on '.', and vanilla ships upper-case and mixed-case names (ADV, LoR, RoI).
const char* NamespaceNameProblem(const char* text) noexcept;

// An event name is `[A-Za-z0-9_.]`, no leading digit or hyphen, at most kKeyTextMax bytes: the
// namespace part may hold upper-case letters, and a plain name used by RegisterEvent may carry a dot.
const char* EventNameProblem(const char* text) noexcept;

// The two shapes are different engine classes, so each hook matches only its own kind.
enum class KeyKind {
    Trigger = 1,
    Effect = 2,
};

struct Key {
    char text[kKeyTextMax + 1] = {};
    char source[kModIdMax + 1] = {};        // the mod id the key was registered for
    void* body = nullptr;                  // the host table's body: (character, value, state)
    void* state = nullptr;                 // the managed GCHandle
    void (*releaseState)(void*) = nullptr;  // called if the table is torn down
    KeyKind kind = KeyKind::Trigger;        // which hook may build it

    // The value the body is handed (docs/ABI.md): 0 none, 1 int, 2 bool, 3 string, 4 scope.
    std::int32_t valueKind = 0;
};

class KeyTable {
public:
    enum class AddResult {
        Added = 0,
        Full = 1,
        InvalidText = 2,
        Duplicate = 3,
    };

// A name exists once with one kind: the second Add is Duplicate, never a silent pick.
    AddResult Add(const char* scriptKey, const char* source, void* body, void* state,
                  void (*releaseState)(void*), KeyKind kind = KeyKind::Trigger,
                  std::int32_t valueKind = 0) noexcept;

    const Key* Find(const char* scriptKey) const noexcept;
// The word is a view into captured text and is not NUL-terminated: no copy, length compare.
    const Key* FindN(const char* text, std::size_t length) const noexcept;
    const Key* At(std::size_t index) const noexcept;
    std::size_t Size() const noexcept { return m_keys.size(); }

// Entries after mark are dropped; their state handles are NOT released - the managed side owns them.
    std::size_t Mark() const noexcept { return m_keys.size(); }
    void Rollback(std::size_t mark) noexcept;

// Only for the load failure path: the process keeps its keys for life otherwise.
    void Release() noexcept;

private:
    std::vector<Key> m_keys;
};

enum class MatchOutcome {
    NoToken = 0,   // the context could not be read
    NotAWord = 1,  // a token that already has an id: the engine's own key, or punctuation
    UnknownWord = 2,  // kind 0xF and no registered key matches its text
    Matched = 3,   // kind 0xF and a registered key: build the plugin's clause
};

struct Match {
    MatchOutcome outcome = MatchOutcome::NoToken;
    Token token;
    const Key* key = nullptr;
};

// Only keys of `kind` match: a trigger can never build an effect, or the reverse.
Match MatchCreatorContext(const KeyTable& table, const void* context,
                          KeyKind kind = KeyKind::Trigger) noexcept;

// Text only: the parser may have interned the word, so the kind is not a reliable gate.
Match MatchEffectContext(const KeyTable& table, const void* context) noexcept;

struct CreatorCallbacks {
    const KeyTable* keys = nullptr;
    void* user = nullptr;
    void* (*makeClause)(void* user, const Key& key, void* context, char topLevel) = nullptr;
    void* (*original)(void* context, char topLevel, void* arg2, void* arg3) = nullptr;
    // adoptUnknown swaps the vtable of a clause the engine built; context is the parse context
    // (its token record names the clause); the hook returns what it returns.
    void* (*adoptUnknown)(void* user, void* clause, void* context) = nullptr;
    void (*log)(int level, const char* text) = nullptr;
};

void SetCreatorCallbacks(const CreatorCallbacks& callbacks) noexcept;

// rcx, dl, r8, r9. It must never throw and never call the target directly - only the trampoline.
extern "C" void* __fastcall ClauseCreatorHook(void* context, char topLevel, void* arg2,
                                             void* arg3) noexcept;

// makeEffect appends the clause itself; true only when the block now owns it.
struct EffectCallbacks {
    const KeyTable* keys = nullptr;
    void* user = nullptr;
    bool (*makeEffect)(void* user, const Key& key, void* block, void* context, int id) = nullptr;
    void (*original)(void* block, void* context, int id) = nullptr;
// After the factory ran: it swaps the vtable of the raw-text owner the factory appended.
    void (*adoptUnknownEffect)(void* user, void* block, void* context) = nullptr;
    void (*log)(int level, const char* text) = nullptr;
};

void SetEffectCallbacks(const EffectCallbacks& callbacks) noexcept;

// rcx = block, rdx = context, r8d = key token id; void, so a built key simply returns.
extern "C" void __fastcall EffectFactoryHook(void* block, void* context, int id) noexcept;

// The by-name path: a word the engine did not recognise at parse is resolved when its clause is evaluated.
// trigger 0x1410ABF00 (0x80 bytes, id 0x34c8, slot 6 Evaluate); effect 0x141047498 (0x363f, slot 12 Execute).
// A clause of these classes is, by the engine's own definition, a word it did not recognise.
// The captured text at +0x60 is "word = value", the value token's text, or the raw block.

constexpr std::size_t kTextClauseTextOffset = 0x60;      // MSVC std::string
constexpr std::size_t kTextClauseLengthOffset = 0x70;
constexpr std::size_t kTextClauseCapacityOffset = 0x78;
constexpr std::size_t kTextClauseMaxText = 8192;         // a captured statement, bounded
constexpr std::int32_t kUnknownTriggerClauseId = 0x34c8;
constexpr std::int32_t kUnknownEffectClauseId = 0x363f;

struct CapturedStatement {
    enum class Form {
        None = 0,              // the text could not be read at all
        Missing = 1,           // "word" with no "= value"
        Block = 2,             // "word = { ... }"
        Number = 3,            // the lexer's 0xC shape: [0-9] or '-' first
        Bool = 4,              // yes or no
        Text = 5,              // a word or a quoted string's content
        UnsupportedOperator = 6, // "word >= value": only '=' is a ck2net key
    };

    const char* word = nullptr;  // a view into the clause's text, not NUL-terminated
    std::size_t wordLength = 0;
    const char* value = nullptr; // same view; valid while the clause lives
    std::size_t valueLength = 0;
    const char* operatorText = nullptr;
    std::size_t operatorLength = 0;
    Form form = Form::None;
    bool saysNo = false;
};

// False when the string header is unusable, the text empty or past the bound, or the read faults.
bool ReadCapturedStatement(const void* clause, CapturedStatement& out) noexcept;

// A null callback or a refused value runs the engine's own slot instead.
struct TextClauseCallbacks {
    const KeyTable* keys = nullptr;
    void* user = nullptr;
    unsigned char (*invokeTrigger)(void* user, void* clause, const Key& key,
                                   const CapturedStatement& statement,
                                   void* context) = nullptr;
    void (*invokeEffect)(void* user, void* clause, const Key& key,
                         const CapturedStatement& statement, void* context) = nullptr;
    unsigned char (*originalTrigger)(void* clause, void* context) = nullptr;
    void (*originalEffect)(void* clause, void* context) = nullptr;
    void (*log)(int level, const char* text) = nullptr;
};

void SetTextClauseCallbacks(const TextClauseCallbacks& callbacks) noexcept;

// The engine call shape is (self, context): slot 6 answers a byte, slot 12 returns void.
extern "C" unsigned char __fastcall TextClauseEvaluateHook(void* clause,
                                                           void* context) noexcept;
extern "C" void __fastcall TextClauseExecuteHook(void* clause, void* context) noexcept;

struct HookCounters {
    std::uint64_t entries = 0;
    std::uint64_t matched = 0;
    std::uint64_t refused = 0;       // matched, but the clause could not be built
    std::uint64_t unknownWords = 0;  // kind 0xF with no registered key
};
HookCounters Counters() noexcept;
void ResetCounters() noexcept;

HookCounters EffectCounters() noexcept;
void ResetEffectCounters() noexcept;

// unknownWords here counts evaluations that fell through to the engine's slot, not parse-time words.
HookCounters TextCounters() noexcept;
HookCounters TextEffectCounters() noexcept;
void ResetTextCounters() noexcept;

}  // namespace ck2net
