// The detour on a stand-in creator through the real hook engine.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

volatile int g_creatorCalls = 0;
int g_creatorMarker = 0x11;
void* g_creatorReturn = &g_creatorMarker;

__declspec(noinline) void* StandInCreator(void* context, char topLevel, void* arg2, void* arg3) {
    (void)context;
    (void)topLevel;
    (void)arg2;
    (void)arg3;
    ++g_creatorCalls;
    return g_creatorReturn;
}

volatile int g_makeCalls = 0;
char g_makeTopLevel = -1;
const ck2net::Key* g_madeKey = nullptr;
int g_clauseMarker = 0x22;

void* TestMakeClause(void* /*user*/, const ck2net::Key& key, void* /*context*/, char topLevel) {
    ++g_makeCalls;
    g_makeTopLevel = topLevel;
    g_madeKey = &key;
    return &g_clauseMarker;
}

int g_adoptCalls = 0;
void* g_adoptedClause = nullptr;
void* TestAdoptClause(void* /*user*/, void* clause, void* /*context*/) {
    ++g_adoptCalls;
    g_adoptedClause = clause;
    return clause;
}

std::vector<std::string> g_logLines;

void TestLog(int level, const char* text) {
    char line[1024];
    std::snprintf(line, sizeof(line), "[%d] %s", level, text);
    g_logLines.push_back(line);
}

bool Logged(const char* needle) {
    for (const std::string& line : g_logLines) {
        if (line.find(needle) != std::string::npos) return true;
    }
    return false;
}

ck2se::HookHandle g_hook{};

void RunDetourTests() {
    std::printf("\n[detour: stand-in creator, real hook engine]\n");

    ck2net::KeyTable table;
    ck2net::CreatorCallbacks callbacks;
    callbacks.keys = &table;
    callbacks.makeClause = &TestMakeClause;
    callbacks.original = [] (void* context, char topLevel, void* arg2, void* arg3) -> void* {
        return ck2se::hook_original<CreatorFn>(g_hook)(context, topLevel, arg2, arg3);
    };
    callbacks.adoptUnknown = &TestAdoptClause;
    callbacks.log = &TestLog;
    ck2net::SetCreatorCallbacks(callbacks);
    ck2net::ResetCounters();

    std::uint8_t saved[32];
    std::memcpy(saved, reinterpret_cast<const void*>(&StandInCreator), sizeof(saved));
    const std::uint64_t savedHash =
        Fnv1a(reinterpret_cast<const void*>(&StandInCreator), sizeof(saved));

    ck2se::HookHandle handle{};
    const ck2se::HookResult installed = ck2se::hook_install(
        reinterpret_cast<void*>(&StandInCreator),
        reinterpret_cast<void*>(&ck2net::ClauseCreatorHook), &handle);
    Check(installed == ck2se::HookResult::Ok, "the detour installs on the stand-in creator");
    if (installed != ck2se::HookResult::Ok) return;
    g_hook = handle;

    Check(handle.id == 0, "installed by address: no id");

    FakeContext context{};
    SetToken(context, ck2net::kUnknownWordKind, "boredom_is_bored");
    g_creatorCalls = 0;
    g_makeCalls = 0;
    g_adoptCalls = 0;
    void* result = StandInCreator(context.bytes, 1, nullptr, nullptr);
    Check(result == g_creatorReturn, "an unmatched word returns what the creator returned");
    Check(g_creatorCalls == 1, "the trampoline ran the creator exactly once");
    Check(g_adoptCalls == 1 && g_adoptedClause == g_creatorReturn,
          "the engine's clause is offered to the adoption step unchanged");
    Check(g_makeCalls == 0, "no clause was built for an unregistered word");
    Check(ck2net::Counters().unknownWords == 1, "the unknown word was counted");
    Check(Logged("unknown word \"boredom_is_bored\""), "the unknown word was logged once");

    table.Add("boredom_is_bored", "boredom", reinterpret_cast<void*>(0x1),
              reinterpret_cast<void*>(0x2), nullptr);
    g_creatorCalls = 0;
    g_makeCalls = 0;
    g_adoptCalls = 0;
    result = StandInCreator(context.bytes, 1, nullptr, nullptr);
    Check(result == &g_clauseMarker, "a matched key returns our clause");
    Check(g_makeCalls == 1, "the clause was built once");
    Check(g_adoptCalls == 0, "a matched key is ours, so the engine's clause is not adopted");
    Check(g_creatorCalls == 0, "the creator's body did not run for a matched key");
    Check(g_madeKey != nullptr && std::strcmp(g_madeKey->text, "boredom_is_bored") == 0,
          "the clause was built for the matched key");
    Check(g_makeTopLevel == 1, "the top-level flag reached the clause builder");
    Check(ck2net::Counters().matched == 1, "the match was counted");

    g_makeCalls = 0;
    g_makeTopLevel = -1;
    StandInCreator(context.bytes, 0, nullptr, nullptr);
    Check(g_makeCalls == 1 && g_makeTopLevel == 0,
          "a nested call site (topLevel 0) also builds our clause");

    SetToken(context, ck2net::kUnknownWordKind, "boredom_is_busy");
    g_creatorCalls = 0;
    g_makeCalls = 0;
    result = StandInCreator(context.bytes, 0, nullptr, nullptr);
    Check(result == g_creatorReturn && g_creatorCalls == 1 && g_makeCalls == 0,
          "a non-matching key falls through to the trampoline");

    SetToken(context, 0x2d9f, "boredom_is_bored");
    g_creatorCalls = 0;
    g_makeCalls = 0;
    StandInCreator(context.bytes, 0, nullptr, nullptr);
    Check(g_creatorCalls == 1 && g_makeCalls == 0,
          "a token that already has an id falls through to the trampoline");

    Check(ck2se::hook_uninstall(&handle) == ck2se::HookResult::Ok, "the detour uninstalls");
    Check(std::memcmp(saved, reinterpret_cast<const void*>(&StandInCreator), sizeof(saved)) == 0,
          "the creator's first 32 bytes are restored byte for byte");
    Check(savedHash == Fnv1a(reinterpret_cast<const void*>(&StandInCreator), sizeof(saved)),
          "the creator's region hash is identical after uninstall");

    g_creatorCalls = 0;
    g_makeCalls = 0;
    StandInCreator(context.bytes, 1, nullptr, nullptr);
    Check(g_creatorCalls == 1 && g_makeCalls == 0,
          "after uninstall the entry is the creator again, not our hook");
}

}  // namespace ck2net_test
