// The key rules, the token read and the match at the three creator call sites.
#include "ck2net_plugin_test_fixture.h"

#include <thread>

namespace ck2net_test {

namespace {

constexpr int kRaceThreads = 4;
constexpr int kRacePerThread = 4000;

SRWLOCK g_raceLogLock = SRWLOCK_INIT;
std::vector<std::string> g_raceLogLines;

void RaceLog(int /*level*/, const char* text) {
    AcquireSRWLockExclusive(&g_raceLogLock);
    g_raceLogLines.emplace_back(text != nullptr ? text : "");
    ReleaseSRWLockExclusive(&g_raceLogLock);
}

void* RaceMakeClause(void* /*user*/, const ck2net::Key& /*key*/, void* /*context*/,
                     char /*topLevel*/) {
    static char marker = 1;
    return &marker;
}

void* RaceOriginal(void* /*context*/, char /*topLevel*/, void* /*arg2*/, void* /*arg3*/) {
    return nullptr;
}

}  // namespace

void RunKeyRuleTests() {
    std::printf("\n[key rules]\n");

    Check(ck2net::KeyTextProblem("boredom_is_bored") == nullptr, "a lower-case underscore key is valid");
    Check(ck2net::KeyTextProblem("boredom2_is_bored") == nullptr, "digits after the first character are valid");
    Check(ck2net::KeyTextProblem("boredom.is_bored") == nullptr,
          "a dot is accepted (legal, never promised)");
    Check(ck2net::KeyTextProblem("Boredom_is_bored") != nullptr, "an upper-case letter is refused");
    Check(ck2net::KeyTextProblem("1boredom_is_bored") != nullptr, "a leading digit is refused");
    Check(ck2net::KeyTextProblem("-boredom") != nullptr, "a leading hyphen is refused");
    Check(ck2net::KeyTextProblem("") != nullptr, "an empty key is refused");
    Check(ck2net::KeyTextProblem(nullptr) != nullptr, "a null key is refused");
    Check(ck2net::KeyTextProblem("boredom is bored") != nullptr, "a space is refused");

    std::string longKey(512, 'a');
    Check(ck2net::KeyTextProblem(longKey.c_str()) != nullptr,
          "a 512-byte key is refused: the token's text holds 511");
    std::string longest(511, 'a');
    Check(ck2net::KeyTextProblem(longest.c_str()) == nullptr,
          "a 511-byte key is the longest valid one");

    ck2net::KeyTable table;
    Check(table.Add("boredom_is_bored", "boredom", reinterpret_cast<void*>(0x1),
                    reinterpret_cast<void*>(0x2), nullptr) == ck2net::KeyTable::AddResult::Added,
          "the first registration is added");
    Check(table.Add("boredom_is_bored", "boredom", reinterpret_cast<void*>(0x3),
                    reinterpret_cast<void*>(0x4), nullptr) == ck2net::KeyTable::AddResult::Duplicate,
          "a duplicate key is refused");
    Check(table.Add("Boredom_is_bored", "boredom", reinterpret_cast<void*>(0x3),
                    reinterpret_cast<void*>(0x4), nullptr) ==
              ck2net::KeyTable::AddResult::InvalidText,
          "an invalid key is refused before it reaches the table");
    Check(table.Find("boredom_is_bored") != nullptr, "the registered key is found");
    Check(table.Find("boredom_is_bored")->body == reinterpret_cast<void*>(0x1),
          "the key carries its body");
    Check(std::strcmp(table.Find("boredom_is_bored")->source, "boredom") == 0,
          "the key carries its mod id");

    const std::size_t mark = table.Mark();
    table.Add("boredom_is_busy", "boredom", reinterpret_cast<void*>(0x5),
              reinterpret_cast<void*>(0x6), nullptr);
    Check(table.Size() == 2, "the table holds both keys");
    table.Rollback(mark);
    Check(table.Size() == 1 && table.Find("boredom_is_busy") == nullptr,
          "a rejected mod's key is dropped by Rollback");

    int added = 0;
    for (int index = 0; index < 70; ++index) {
        char key[64];
        std::snprintf(key, sizeof(key), "bulk_key_%02d", index);
        if (table.Add(key, "bulk", reinterpret_cast<void*>(0x10),
                      reinterpret_cast<void*>(0x20), nullptr) == ck2net::KeyTable::AddResult::Added)
            ++added;
    }
    Check(added == 70 && table.Size() == 71,
          "the key table grows past 64 entries instead of refusing");
    Check(table.Find("bulk_key_69") != nullptr, "a key added past 64 is found");

    {
        ck2net::KeyTable raceTable;
        raceTable.Add("race_key", "race", reinterpret_cast<void*>(0x1),
                      reinterpret_cast<void*>(0x2), nullptr);
        ck2net::CreatorCallbacks callbacks;
        callbacks.keys = &raceTable;
        callbacks.makeClause = &RaceMakeClause;
        callbacks.original = &RaceOriginal;
        callbacks.log = &RaceLog;
        ck2net::SetCreatorCallbacks(callbacks);
        ck2net::ResetCounters();
        AcquireSRWLockExclusive(&g_raceLogLock);
        g_raceLogLines.clear();
        ReleaseSRWLockExclusive(&g_raceLogLock);

        std::vector<std::thread> workers;
        workers.reserve(kRaceThreads);
        for (int threadIndex = 0; threadIndex < kRaceThreads; ++threadIndex) {
            workers.emplace_back([]() {
                FakeContext matched{};
                SetToken(matched, ck2net::kUnknownWordKind, "race_key");
                FakeContext unknown{};
                SetToken(unknown, ck2net::kUnknownWordKind, "race_unknown");
                for (int index = 0; index < kRacePerThread; ++index) {
                    void* context = (index & 1) == 0 ? static_cast<void*>(matched.bytes)
                                                     : static_cast<void*>(unknown.bytes);
                    ck2net::ClauseCreatorHook(context, 1, nullptr, nullptr);
                }
            });
        }
        for (std::thread& worker : workers) worker.join();

        const ck2net::HookCounters counters = ck2net::Counters();
        const std::uint64_t expectedCalls =
            static_cast<std::uint64_t>(kRaceThreads) * kRacePerThread;
        Check(counters.entries == expectedCalls,
              "concurrent clause creation counts every entry");
        Check(counters.matched == expectedCalls / 2 &&
                  counters.unknownWords == expectedCalls / 2 && counters.refused == 0,
              "concurrent matched and unknown-word counters lose no updates");
        int unknownLines = 0;
        int matchedLines = 0;
        AcquireSRWLockExclusive(&g_raceLogLock);
        for (const std::string& line : g_raceLogLines) {
            if (line.find("unknown word \"race_unknown\"") != std::string::npos) ++unknownLines;
            if (line.find("key \"race_key\" matched") != std::string::npos) ++matchedLines;
        }
        ReleaseSRWLockExclusive(&g_raceLogLock);
        Check(unknownLines == 1, "a concurrently seen unknown word is logged exactly once");
        Check(matchedLines == 1, "a concurrently matched key is logged exactly once");
    }
}

void RunNamespaceRuleTests() {
    std::printf("\n[namespace name rules]\n");

    Check(ck2net::NamespaceNameProblem("LF_Core_Genetics") == nullptr,
          "a mixed-case underscore namespace is valid");
    Check(ck2net::NamespaceNameProblem("ADV") == nullptr, "an upper-case vanilla namespace is valid");
    Check(ck2net::NamespaceNameProblem("LoR") == nullptr, "a mixed-case vanilla namespace is valid");
    Check(ck2net::NamespaceNameProblem("RoI") == nullptr, "a mixed-case vanilla namespace is valid");
    Check(ck2net::NamespaceNameProblem("puer") == nullptr, "a lower-case namespace is valid");
    Check(ck2net::NamespaceNameProblem("bulk_ns_01") == nullptr,
          "digits after the first character and underscores are valid");
    Check(ck2net::NamespaceNameProblem("has.dot") != nullptr, "a dot is refused");
    Check(ck2net::NamespaceNameProblem("") != nullptr, "an empty namespace is refused");
    Check(ck2net::NamespaceNameProblem(nullptr) != nullptr, "a null namespace is refused");
    Check(ck2net::NamespaceNameProblem("1namespace") != nullptr, "a leading digit is refused");
    Check(ck2net::NamespaceNameProblem("-namespace") != nullptr, "a leading hyphen is refused");
    Check(ck2net::NamespaceNameProblem("name-dash") != nullptr, "a hyphen is refused");
    Check(ck2net::NamespaceNameProblem("name space") != nullptr, "a space is refused");

    std::string longNamespace(512, 'a');
    Check(ck2net::NamespaceNameProblem(longNamespace.c_str()) != nullptr,
          "a 512-byte namespace name is refused: the token's text holds 511");
    std::string longest(511, 'a');
    Check(ck2net::NamespaceNameProblem(longest.c_str()) == nullptr,
          "a 511-byte namespace name is the longest valid one");

    Check(ck2net::EventNameProblem("LF_Core_Genetics.7") == nullptr,
          "an event under a mixed-case namespace is a valid event name");
    Check(ck2net::EventNameProblem("LoR.830") == nullptr,
          "a vanilla mixed-case event id is a valid event name");
    Check(ck2net::EventNameProblem("walkmod_first") == nullptr,
          "a plain script-key event name is still valid");
    Check(ck2net::EventNameProblem("overmod.old") == nullptr,
          "a dotted plain event name is still valid");
    Check(ck2net::EventNameProblem("") != nullptr, "an empty event name is refused");
    Check(ck2net::EventNameProblem("1event") != nullptr,
          "an event name with a leading digit is refused");
    Check(ck2net::EventNameProblem("event name") != nullptr,
          "an event name with a space is refused");
    Check(ck2net::EventNameProblem("event/name") != nullptr,
          "an event name with a slash is refused");
    std::string longEventName(512, 'a');
    Check(ck2net::EventNameProblem(longEventName.c_str()) != nullptr,
          "a 512-byte event name is refused");
}

void RunTokenReadTests() {
    std::printf("\n[token read]\n");

    FakeContext context{};
    SetToken(context, ck2net::kUnknownWordKind, "boredom_is_bored");

    ck2net::Token token;
    Check(ck2net::ReadToken(context.bytes, token), "the token is read from ctx+0x30");
    Check(token.kind == ck2net::kUnknownWordKind, "the kind is the int at ctx+0x30");
    Check(std::strcmp(token.text, "boredom_is_bored") == 0, "the text is the string at ctx+0x34");

    Check(!ck2net::ReadToken(nullptr, token), "a null context is refused");

    FakeContext wide{};
    std::memset(wide.bytes + 0x34, 'z', 0x200);
    const std::int32_t kind = ck2net::kUnknownWordKind;
    std::memcpy(wide.bytes + 0x30, &kind, sizeof(kind));
    Check(ck2net::ReadToken(wide.bytes, token), "an unterminated text field is still read");
    Check(std::strlen(token.text) == 511, "an unterminated text field is cut at 511 bytes");
}


void RunMatchTests() {
    std::printf("\n[match: the three creator call sites]\n");

    ck2net::KeyTable table;
    table.Add("boredom_is_bored", "boredom", reinterpret_cast<void*>(0x1),
              reinterpret_cast<void*>(0x2), nullptr);

    struct Site {
        const char* name;
        char topLevel;
    };
    const Site sites[] = {
        {"0x140ACECB0#L127 (trigger.cpp top level)", 1},
        {"0x140ACB8A0#L32 (block builder)", 0},
        {"0x14082CAE0#L57 (second block builder)", 0},
    };

    for (const Site& site : sites) {
        FakeContext context{};
        SetToken(context, ck2net::kUnknownWordKind, "boredom_is_bored");
        const ck2net::Match match = ck2net::MatchCreatorContext(table, context.bytes);
        char what[256];
        std::snprintf(what, sizeof(what), "%s: kind 0xF + the registered key matches", site.name);
        Check(match.outcome == ck2net::MatchOutcome::Matched, what);
        Check(match.key != nullptr && std::strcmp(match.key->text, "boredom_is_bored") == 0,
              "the matched key is the registered one");

        SetToken(context, ck2net::kUnknownWordKind, "boredom_is_busy");
        const ck2net::Match other = ck2net::MatchCreatorContext(table, context.bytes);
        std::snprintf(what, sizeof(what), "%s: an unregistered word does not match", site.name);
        Check(other.outcome == ck2net::MatchOutcome::UnknownWord, what);
        Check(other.key == nullptr, "an unregistered word carries no key");
        (void)site.topLevel;  // the flag is the caller's; the token shape is identical
    }

    FakeContext punctuated{};
    SetToken(punctuated, 4, "boredom_is_bored");
    Check(ck2net::MatchCreatorContext(table, punctuated.bytes).outcome ==
              ck2net::MatchOutcome::NotAWord,
          "a token that already has an id is never ours, even with the key's text");

    FakeContext interned{};
    SetToken(interned, 0x2d9f, "boredom_is_bored");
    Check(ck2net::MatchCreatorContext(table, interned.bytes).outcome ==
              ck2net::MatchOutcome::NotAWord,
          "an interned key id falls through");

    Check(ck2net::MatchCreatorContext(table, nullptr).outcome == ck2net::MatchOutcome::NoToken,
          "a null context falls through");
}

}  // namespace ck2net_test
