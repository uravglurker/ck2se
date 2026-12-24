// Overriding an engine trigger/effect and a scripted key: shape A, patch the class.
#include "ck2net_plugin_test_fixture.h"
#include "ck2net_override_table.h"

#include <thread>

namespace ck2net_test {

std::uintptr_t g_overrideTriggerClassVtable[17];
std::uintptr_t g_overrideScriptedTriggerClassVtable[17];
std::uintptr_t g_overrideEffectClassVtable[15];

namespace {

constexpr int kBulkOverrides = 70;
std::uintptr_t g_bulkTriggerVtables[kBulkOverrides][17];

int g_engineOriginalCalls = 0;
int g_engineOriginalAnswer = 1;
int g_scriptedOriginalCalls = 0;
int g_scriptedOriginalAnswer = 1;
int g_engineEffectOriginalCalls = 0;
unsigned char g_fakeCharacterByte = 0;

unsigned char __cdecl OverrideEngineTriggerOriginal(void*, void*) {
    ++g_engineOriginalCalls;
    return g_engineOriginalAnswer != 0 ? 1 : 0;
}

unsigned char __cdecl OverrideScriptedOriginal(void*, void*) {
    ++g_scriptedOriginalCalls;
    return g_scriptedOriginalAnswer != 0 ? 1 : 0;
}

void __cdecl OverrideEngineEffectOriginal(void*, void*) { ++g_engineEffectOriginalCalls; }

void* __cdecl OverrideUnusedSlot() { return nullptr; }

alignas(16) unsigned char g_landedClause[0xB8];
alignas(16) unsigned char g_femaleClause[0xB8];
alignas(16) unsigned char g_otherClause[0xB8];
alignas(16) unsigned char g_scriptedClause[0xB8];
alignas(16) unsigned char g_nestedOuterClause[0xB8];
alignas(16) unsigned char g_nestedInnerClause[0xB8];
alignas(16) unsigned char g_overrideEffectClause[0x60];
alignas(16) unsigned char g_overrideEffectBlock[0x60];
void* g_overrideEffectChildren[1];
alignas(16) unsigned char g_postCapEffectClause[0x60];
alignas(16) unsigned char g_postCapEffectBlock[0x60];
void* g_postCapEffectChild[1];
std::vector<unsigned char> g_seenCapFillers;
constexpr int kConcurrentSeenThreads = 4;
constexpr int kConcurrentSeenPerThread = 40000;
std::vector<unsigned char> g_concurrentSeenFillers;

void InitFakeClause(unsigned char* clause, std::size_t size, std::uintptr_t* vtable) {
    std::memset(clause, 0, size);
    *reinterpret_cast<void**>(clause) = static_cast<void*>(vtable);
    clause[0x30] = 0;
    const std::size_t zero = 0;
    const std::size_t capacity = 0xF;
    std::memcpy(clause + 0x40, &zero, sizeof(zero));
    std::memcpy(clause + 0x48, &capacity, sizeof(capacity));
}

void InitClassStandIns() {
    for (std::uintptr_t& slot : g_overrideTriggerClassVtable)
        slot = reinterpret_cast<std::uintptr_t>(&OverrideUnusedSlot);
    g_overrideTriggerClassVtable[6] =
        reinterpret_cast<std::uintptr_t>(&OverrideEngineTriggerOriginal);
    for (std::uintptr_t& slot : g_overrideScriptedTriggerClassVtable)
        slot = reinterpret_cast<std::uintptr_t>(&OverrideUnusedSlot);
    g_overrideScriptedTriggerClassVtable[6] =
        reinterpret_cast<std::uintptr_t>(&OverrideScriptedOriginal);
    for (std::uintptr_t& slot : g_overrideEffectClassVtable)
        slot = reinterpret_cast<std::uintptr_t>(&OverrideUnusedSlot);
    g_overrideEffectClassVtable[12] =
        reinterpret_cast<std::uintptr_t>(&OverrideEngineEffectOriginal);
}

unsigned char EvaluateClause(void* clause, void* context) {
    auto slot = reinterpret_cast<unsigned char(__cdecl*)(void*, void*)>(
        (*static_cast<void***>(clause))[6]);
    return slot != nullptr ? slot(clause, context) : static_cast<unsigned char>(0);
}

void ExecuteClause(void* clause, void* context) {
    auto slot = reinterpret_cast<void(__cdecl*)(void*, void*)>(
        (*static_cast<void***>(clause))[12]);
    if (slot != nullptr) slot(clause, context);
}

int CountLinesWith(const char* needle) {
    int count = 0;
    for (const std::string& line : g_pluginLog) {
        if (line.find(needle) != std::string::npos) ++count;
    }
    return count;
}

const ck2net::OverrideClassRow* FindRow(const char* key) {
    for (int index = 0; index < ck2net::kOverrideClassCount; ++index) {
        if (std::strcmp(ck2net::kOverrideClasses[index].key, key) == 0)
            return &ck2net::kOverrideClasses[index];
    }
    return nullptr;
}

}  // namespace

void RunOverrideTests(HMODULE module) {
    std::printf("\n[override: patch the class, replace, wrap, scripted key]\n");

    auto registerTriggerOverride = reinterpret_cast<int (*)(const char*, const char*, int)>(
        GetProcAddress(module, "Ck2NetTest_RegisterTriggerOverride"));
    auto registerEffectOverride = reinterpret_cast<int (*)(const char*, const char*, int)>(
        GetProcAddress(module, "Ck2NetTest_RegisterEffectOverride"));
    auto setOverrideAnswer = reinterpret_cast<void (*)(int)>(
        GetProcAddress(module, "Ck2NetTest_SetOverrideAnswer"));
    auto overrideBodyCalls = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_OverrideBodyCalls"));
    auto overrideWrapCalls = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_OverrideWrapCalls"));
    auto overrideWrapSawOriginal = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_OverrideWrapSawOriginal"));
    auto overrideScope = reinterpret_cast<void* (*)()>(
        GetProcAddress(module, "Ck2NetTest_OverrideScope"));
    auto effectOverrideCalls = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_EffectOverrideCalls"));
    auto effectOverrideWrapCalls = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_EffectOverrideWrapCalls"));
    auto adoptEngineClause = reinterpret_cast<void (*)(int, void*, const char*)>(
        GetProcAddress(module, "Ck2NetTest_AdoptEngineClause"));
    auto clauseAllocations = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ClauseAllocations"));
    auto callOriginalTrigger = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_CallOriginalTrigger"));
    auto callOriginalEffect = reinterpret_cast<void (*)()>(
        GetProcAddress(module, "Ck2NetTest_CallOriginalEffect"));
    auto setNestedClause = reinterpret_cast<void (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_SetNestedClause"));
    auto nestedSawInner = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_NestedSawInner"));
    auto nestedSawOuter = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_NestedSawOuter"));
    auto nestedCalls = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_NestedCalls"));

    Check(registerTriggerOverride != nullptr && registerEffectOverride != nullptr &&
              setOverrideAnswer != nullptr && overrideBodyCalls != nullptr &&
              overrideWrapCalls != nullptr && overrideWrapSawOriginal != nullptr &&
              overrideScope != nullptr && effectOverrideCalls != nullptr &&
              effectOverrideWrapCalls != nullptr && adoptEngineClause != nullptr &&
              callOriginalTrigger != nullptr && callOriginalEffect != nullptr &&
              setNestedClause != nullptr && nestedSawInner != nullptr &&
              nestedSawOuter != nullptr && nestedCalls != nullptr,
          "the override seams are exported");
    if (registerTriggerOverride == nullptr || registerEffectOverride == nullptr ||
        setOverrideAnswer == nullptr || overrideBodyCalls == nullptr ||
        overrideWrapCalls == nullptr || overrideWrapSawOriginal == nullptr ||
        overrideScope == nullptr || effectOverrideCalls == nullptr ||
        effectOverrideWrapCalls == nullptr || adoptEngineClause == nullptr ||
        callOriginalTrigger == nullptr || callOriginalEffect == nullptr ||
        setNestedClause == nullptr || nestedSawInner == nullptr ||
        nestedSawOuter == nullptr || nestedCalls == nullptr) {
        return;
    }

    const std::vector<std::string> savedLog = g_pluginLog;
    InitClassStandIns();
    InitFakeClause(g_landedClause, sizeof(g_landedClause), g_overrideTriggerClassVtable);
    InitFakeClause(g_femaleClause, sizeof(g_femaleClause), g_overrideTriggerClassVtable);
    InitFakeClause(g_otherClause, sizeof(g_otherClause), g_overrideTriggerClassVtable);
    InitFakeClause(g_scriptedClause, sizeof(g_scriptedClause),
                   g_overrideScriptedTriggerClassVtable);
    InitFakeClause(g_nestedOuterClause, sizeof(g_nestedOuterClause), g_overrideTriggerClassVtable);
    InitFakeClause(g_nestedInnerClause, sizeof(g_nestedInnerClause),
                   g_overrideScriptedTriggerClassVtable);
    InitFakeClause(g_overrideEffectClause, sizeof(g_overrideEffectClause), g_overrideEffectClassVtable);
    std::memset(g_overrideEffectBlock, 0, sizeof(g_overrideEffectBlock));
    g_overrideEffectChildren[0] = g_overrideEffectClause;
    *reinterpret_cast<void***>(g_overrideEffectBlock + 0x10) = g_overrideEffectChildren;
    *reinterpret_cast<void***>(g_overrideEffectBlock + 0x18) = g_overrideEffectChildren + 1;

    // Parse-time adoption records each engine clause and fills +0x30 when the release build
    // left the name empty; this is the hook the real creator runs after the trampoline.
    adoptEngineClause(1, g_landedClause, "is_landed");
    adoptEngineClause(1, g_femaleClause, "is_female");
    adoptEngineClause(1, g_otherClause, "some_other_trigger");
    adoptEngineClause(1, g_scriptedClause, "standin_true_trigger");
    adoptEngineClause(1, g_nestedOuterClause, "is_adult");
    adoptEngineClause(1, g_nestedInnerClause, "standin_false_trigger");
    adoptEngineClause(2, g_overrideEffectBlock, "add_trait");

    alignas(16) unsigned char context[0x108] = {};
    *reinterpret_cast<void**>(context + 0x48) = &g_fakeCharacterByte;

    Check(*reinterpret_cast<void**>(g_landedClause) ==
              static_cast<void*>(g_overrideTriggerClassVtable),
          "adoption leaves the engine vtable in place until an override is registered");
    g_engineOriginalCalls = 0;
    g_engineOriginalAnswer = 1;
    Check(EvaluateClause(g_landedClause, context) == 1 &&
              g_engineOriginalCalls == 1,
          "before any override the engine's own Evaluate runs");

    // 1. Replacement of an engine trigger: the body runs, the engine's slot does not.
    g_pluginLog.clear();
    Check(registerTriggerOverride("boredom", "is_landed", 0) == 1,
          "an override replacing the engine key is_landed registers");
    Check(PluginLogged("override registered: trigger 'is_landed' (mod 'boredom', replace)") &&
              PluginLogged("4 existing clause(s) switched"),
          "the registration names the key, mod, mode and the four clauses of that class");
    Check(*reinterpret_cast<void**>(g_landedClause) !=
              static_cast<void*>(g_overrideTriggerClassVtable),
          "the already-parsed clause is switched to the patched class copy");
    g_engineOriginalAnswer = 1;
    setOverrideAnswer(0);
    g_engineOriginalCalls = 0;
    const int bodyBefore = overrideBodyCalls();
    Check(EvaluateClause(g_landedClause, context) == 0,
          "the replacement body's answer is the clause's answer");
    Check(overrideBodyCalls() == bodyBefore + 1, "the mod body ran once");
    Check(g_engineOriginalCalls == 0, "the engine's own body did NOT run for a replacement");
    Check(overrideScope() == &g_fakeCharacterByte,
          "the body received the evaluation context's character as the scope");

    // 2. Wrapper on a second key of the SAME class: both answers are observed, the original
    //    is called from the body through the ABI call and every non-matching key falls through.
    g_pluginLog.clear();
    g_engineOriginalCalls = 0;
    Check(EvaluateClause(g_femaleClause, context) == 1 &&
              g_engineOriginalCalls == 1,
          "the second key of the shared class still runs the engine's slot before its override");
    Check(registerTriggerOverride("boredom", "is_female", 1) == 1,
          "a wrapper around is_female registers on the already-patched shared class");
    Check(PluginLogged("override registered: trigger 'is_female' (mod 'boredom', wrap)") &&
              PluginLogged("0 existing clause(s) switched"),
          "the wrapper joins the already-patched class and names the key");
    g_engineOriginalAnswer = 1;
    setOverrideAnswer(0);
    g_engineOriginalCalls = 0;
    const int wrapBefore = overrideWrapCalls();
    const int bodyBeforeWrap = overrideBodyCalls();
    Check(EvaluateClause(g_femaleClause, context) == 0,
          "the wrapper's answer is the clause's answer when it differs from the original");
    Check(overrideBodyCalls() == bodyBeforeWrap + 1 && overrideWrapCalls() == wrapBefore + 1,
          "the wrapper body ran once");
    Check(g_engineOriginalCalls == 1, "the original engine body ran once through the wrapper");
    Check(overrideWrapSawOriginal() == 1,
          "the body observed the original's true answer before answering false");
    Check(EvaluateClause(g_femaleClause, context) == 0 &&
              g_engineOriginalCalls == 2 && overrideWrapSawOriginal() == 1,
          "a repeated evaluation calls the original again and sees true again");

    g_engineOriginalAnswer = 0;
    setOverrideAnswer(1);
    g_engineOriginalCalls = 0;
    Check(EvaluateClause(g_femaleClause, context) == 1 && g_engineOriginalCalls == 1 &&
              overrideWrapSawOriginal() == 0,
          "with the original answering false the wrapper sees false and answers true");

    {
        const int otherBodyBefore = overrideBodyCalls();
        const int otherOriginalBefore = g_engineOriginalCalls;
        g_pluginLog.clear();
        Check(EvaluateClause(g_otherClause, context) == 0 &&
                  overrideBodyCalls() == otherBodyBefore &&
                  g_engineOriginalCalls == otherOriginalBefore + 1,
              "a third clause of the shared class whose word matches no override calls the original");
        g_pluginLog.clear();
    }

    // The replacement key in the shared class still runs only its own body.
    setOverrideAnswer(1);
    g_engineOriginalCalls = 0;
    {
        const int before = overrideBodyCalls();
        Check(EvaluateClause(g_landedClause, context) == 1 &&
                  overrideBodyCalls() == before + 1 && g_engineOriginalCalls == 0,
              "the replaced key still runs its body with no original call");
    }

    // 3. A scripted trigger key a .txt mod defined: resolved through the engine table.
    g_pluginLog.clear();
    g_scriptedOriginalCalls = 0;
    Check(EvaluateClause(g_scriptedClause, context) == 1 &&
              g_scriptedOriginalCalls == 1,
          "the scripted-trigger clause runs its engine slot before the override");
    Check(registerTriggerOverride("boredom", "standin_true_trigger", 0) == 1,
          "an override targeting a scripted trigger key a mod defined registers");
    Check(PluginLogged("override registered: trigger 'standin_true_trigger'"),
          "the registration names the scripted key");
    setOverrideAnswer(0);
    g_scriptedOriginalCalls = 0;
    {
        const int before = overrideBodyCalls();
        Check(EvaluateClause(g_scriptedClause, context) == 0 &&
                  overrideBodyCalls() == before + 1,
              "the scripted key's replacement body answers");
        Check(g_scriptedOriginalCalls == 0,
              "and the scripted definition's own body did not run");
    }

    // 3b. The adopted-clause tracker grows past the old 131072-entry cap: 131072 effect
    //     clauses of the not-yet-patched engine effect class are adopted, then the 131073rd.
    //     The add_trait registration in section 4 must still switch that last clause.
    g_pluginLog.clear();
    InitFakeClause(g_postCapEffectClause, sizeof(g_postCapEffectClause),
                   g_overrideEffectClassVtable);
    std::memset(g_postCapEffectBlock, 0, sizeof(g_postCapEffectBlock));
    g_postCapEffectChild[0] = g_postCapEffectClause;
    *reinterpret_cast<void***>(g_postCapEffectBlock + 0x10) = g_postCapEffectChild;
    *reinterpret_cast<void***>(g_postCapEffectBlock + 0x18) = g_postCapEffectChild + 1;
    {
        constexpr int kOldSeenClauseCap = 131072;
        g_seenCapFillers.assign(static_cast<std::size_t>(kOldSeenClauseCap) * 0x60, 0);
        void* fillerChild = nullptr;
        alignas(16) unsigned char fillerBlock[0x60] = {};
        *reinterpret_cast<void***>(fillerBlock + 0x10) = &fillerChild;
        *reinterpret_cast<void***>(fillerBlock + 0x18) = &fillerChild + 1;
        for (int index = 0; index < kOldSeenClauseCap; ++index) {
            unsigned char* filler = g_seenCapFillers.data() + static_cast<std::size_t>(index) * 0x60;
            InitFakeClause(filler, 0x60, g_overrideEffectClassVtable);
            fillerChild = filler;
            adoptEngineClause(2, fillerBlock, "x");
        }
        adoptEngineClause(2, g_postCapEffectBlock, "add_trait");
        Check(CountLinesWith("clause tracker") == 0,
              "adopting 131073 clauses logs no clause-tracker full line");
        Check(*reinterpret_cast<void**>(g_postCapEffectClause) ==
                  static_cast<void*>(g_overrideEffectClassVtable),
              "the clause adopted past 131072 entries is recorded while its class is unpatched");
    }

    // 3c. The engine parses script files on several threads, so clause adoption can reach
    //     RecordSeenClause concurrently. 160000 clauses across 4 threads cross the next
    //     capacity growth (262144) while other threads are pushing. Every adopted clause must
    //     still be recorded and switched by the add_trait registration in section 4.
    {
        constexpr int kConcurrentTotal = kConcurrentSeenThreads * kConcurrentSeenPerThread;
        g_concurrentSeenFillers.assign(static_cast<std::size_t>(kConcurrentTotal) * 0x60, 0);
        std::vector<std::thread> workers;
        workers.reserve(kConcurrentSeenThreads);
        for (int threadIndex = 0; threadIndex < kConcurrentSeenThreads; ++threadIndex) {
            workers.emplace_back([&, threadIndex]() {
                alignas(16) unsigned char block[0x60] = {};
                void* child = nullptr;
                *reinterpret_cast<void***>(block + 0x10) = &child;
                *reinterpret_cast<void***>(block + 0x18) = &child + 1;
                for (int index = 0; index < kConcurrentSeenPerThread; ++index) {
                    const std::size_t slot =
                        static_cast<std::size_t>(threadIndex) * kConcurrentSeenPerThread + index;
                    unsigned char* filler =
                        g_concurrentSeenFillers.data() + slot * 0x60;
                    InitFakeClause(filler, 0x60, g_overrideEffectClassVtable);
                    child = filler;
                    adoptEngineClause(2, block, "x");
                }
            });
        }
        for (std::thread& worker : workers) worker.join();
        Check(CountLinesWith("clause tracker") == 0,
              "concurrent adoption of 160000 clauses logs no clause-tracker line");
    }

    // 4. An effect key: replacement runs the body and not the engine's Execute slot.
    g_engineEffectOriginalCalls = 0;
    ExecuteClause(g_overrideEffectClause, context);
    Check(g_engineEffectOriginalCalls == 1,
          "the engine effect slot runs before an effect override");
    Check(registerEffectOverride("boredom", "add_trait", 0) == 1,
          "an override replacing the engine effect key add_trait registers");
    g_engineEffectOriginalCalls = 0;
    {
        const int before = effectOverrideCalls();
        ExecuteClause(g_overrideEffectClause, context);
        Check(effectOverrideCalls() == before + 1,
              "the effect override body ran");
        Check(g_engineEffectOriginalCalls == 0,
              "the engine's own effect body did NOT run for the replacement");
    }
    Check(*reinterpret_cast<void**>(g_postCapEffectClause) !=
              static_cast<void*>(g_overrideEffectClassVtable),
          "the add_trait registration switches the clause adopted past 131072 entries");
    {
        int switched = 0;
        constexpr int kConcurrentTotal = kConcurrentSeenThreads * kConcurrentSeenPerThread;
        for (int index = 0; index < kConcurrentTotal; ++index) {
            const unsigned char* filler =
                g_concurrentSeenFillers.data() + static_cast<std::size_t>(index) * 0x60;
            if (*reinterpret_cast<void* const*>(filler) !=
                static_cast<void*>(g_overrideEffectClassVtable))
                ++switched;
        }
        Check(switched == kConcurrentTotal,
              "the add_trait registration switches all 160000 concurrently adopted clauses");
    }
    g_engineEffectOriginalCalls = 0;
    {
        const int beforePostCap = effectOverrideCalls();
        ExecuteClause(g_postCapEffectClause, context);
        Check(effectOverrideCalls() == beforePostCap + 1 && g_engineEffectOriginalCalls == 0,
              "the clause adopted past 131072 entries runs the replacement body");
    }
    Check(CountLinesWith("clause tracker") == 0,
          "no clause-tracker line is logged after the registration");

    // 4b. CallOriginal outside a wrapper fails closed, and nested wrapper frames restore.
    g_engineOriginalCalls = 0;
    g_engineEffectOriginalCalls = 0;
    Check(callOriginalTrigger() == 0 && g_engineOriginalCalls == 0,
          "CallOriginalTrigger outside a wrapper answers 0 and calls no original");
    callOriginalEffect();
    Check(g_engineEffectOriginalCalls == 0,
          "CallOriginalEffect outside a wrapper is a no-op and calls no original");

    Check(registerTriggerOverride("boredom", "is_adult", 2) == 1,
          "an outer nested wrapper registers on the engine trigger class");
    Check(registerTriggerOverride("boredom", "standin_false_trigger", 1) == 1,
          "an inner wrapper registers on the scripted trigger class");
    setNestedClause(g_nestedInnerClause);
    g_engineOriginalAnswer = 1;
    g_scriptedOriginalAnswer = 0;
    g_engineOriginalCalls = 0;
    g_scriptedOriginalCalls = 0;
    setOverrideAnswer(1);
    Check(EvaluateClause(g_nestedOuterClause, nullptr) == 1,
          "the outer wrapper runs and answers its body's answer");
    Check(nestedCalls() == 1 && nestedSawInner() == 1,
          "the outer body evaluated the inner clause and observed its answer");
    Check(g_scriptedOriginalCalls == 1 && g_engineOriginalCalls == 1,
          "the inner wrapper called only the scripted original and the outer only the engine original");
    Check(nestedSawOuter() == 1,
          "after the inner wrapper restored the frame, the outer original still answered 1");
    setNestedClause(nullptr);

    // 5. Fail-closed: an unresolved but legal key is one line and patches nothing; a side
    //    the census cannot resolve fails the same way; duplicates are refused first-wins.
    Check(FindRow("is_landed") != nullptr && FindRow("is_landed")->triggerClassId == 201719 &&
              FindRow("add_trait") != nullptr && FindRow("add_trait")->effectClassId == 200976 &&
              FindRow("is_adult") != nullptr && FindRow("is_adult")->triggerClassId == 201467,
          "the generated override table keeps the resolved class ids for the control keys");
    Check(FindRow("has_plot") != nullptr && FindRow("has_plot")->triggerClassId == 0 &&
              FindRow("is_pregnant") != nullptr && FindRow("is_pregnant")->triggerClassId == 0 &&
              FindRow("any_courtier") != nullptr && FindRow("any_courtier")->triggerClassId == 0 &&
              FindRow("is_alive") != nullptr && FindRow("is_alive")->triggerClassId == 0,
          "no overwritten trigger-class key carries a non-zero id in the override table");
    Check(FindRow("join_defender_wars") != nullptr &&
              FindRow("join_defender_wars")->effectClassId == 0 &&
              FindRow("remove_spouse") != nullptr && FindRow("remove_spouse")->effectClassId == 0 &&
              FindRow("death") != nullptr && FindRow("death")->effectClassId == 0 &&
              FindRow("change_martial") != nullptr &&
              FindRow("change_martial")->effectClassId == 0,
          "no overwritten effect-class key carries a non-zero id in the override table");

    g_pluginLog.clear();
    Check(registerTriggerOverride("boredom", "has_plot", 0) == 0,
          "an override of has_plot (ctor vtable overwritten by the arm) is refused");
    Check(CountLinesWith("override trigger 'has_plot'") == 1 &&
              PluginLogged("nothing patched"),
          "the overwritten-arm refusal is one line at registration and patches nothing");

    g_pluginLog.clear();
    Check(registerTriggerOverride("boredom", "any_courtier", 0) == 0,
          "an override of any_courtier (ctor vtable overwritten by the arm) is refused");
    Check(CountLinesWith("override trigger 'any_courtier'") == 1 &&
              PluginLogged("nothing patched"),
          "the any_courtier refusal is one line at registration and patches nothing");

    g_pluginLog.clear();
    Check(registerTriggerOverride("boredom", "definitely_no_such_key_xyz", 0) == 0,
          "an override for a key whose class cannot be resolved is refused");
    Check(CountLinesWith("override trigger 'definitely_no_such_key_xyz'") == 1 &&
              PluginLogged("nothing patched"),
          "the refusal is one line at registration and says nothing was patched");

    g_pluginLog.clear();
    Check(registerTriggerOverride("boredom", "not", 0) == 0,
          "a census arm whose class vtable is unresolved (not) is refused");
    Check(CountLinesWith("override trigger 'not'") == 1 && PluginLogged("nothing patched"),
          "the unresolved-class refusal is one line and patches nothing");

    g_pluginLog.clear();
    Check(registerTriggerOverride("othermod", "is_landed", 0) == 0,
          "a second mod overriding the same key is refused");
    Check(PluginLogged("already overridden by mod 'boredom'") &&
              PluginLogged("the first registration wins"),
          "the duplicate refusal names the first mod and the deterministic precedence");

    g_pluginLog.clear();
    Check(registerTriggerOverride("", "is_landed", 0) == 0 &&
              PluginLogged("registered outside a mod's Configure - refused"),
          "an override outside a mod's Configure is refused");

    // 6. No allocation on the evaluation path: 64 evaluations add no clause allocation.
    if (clauseAllocations != nullptr) {
        const int allocationsBefore = clauseAllocations();
        for (int index = 0; index < 64; ++index) {
            EvaluateClause(g_landedClause, context);
            EvaluateClause(g_femaleClause, context);
            EvaluateClause(g_otherClause, context);
        }
        Check(clauseAllocations() == allocationsBefore,
              "64 evaluations of overridden classes allocate no clause");
    }

    // 7. Tables grow past the old 64-entry caps: 70 overrides on distinct classes add 70
    //    class patches, and the already-switched clause keeps its patch storage.
    struct BulkClass {
        const char* key;
        unsigned int classId;
    };
    BulkClass bulk[kBulkOverrides];
    unsigned int usedClassIds[kBulkOverrides] = {};
    int bulkCount = 0;
    auto classIdTaken = [&](unsigned int id) {
        if (id == 201719u || id == 201467u) return true;
        for (int used = 0; used < bulkCount; ++used) {
            if (usedClassIds[used] == id) return true;
        }
        return false;
    };
    for (int index = 0; index < ck2net::kOverrideClassCount && bulkCount < kBulkOverrides;
         ++index) {
        const ck2net::OverrideClassRow& row = ck2net::kOverrideClasses[index];
        if (row.triggerClassId == 0) continue;
        if (std::strcmp(row.key, "is_landed") == 0 || std::strcmp(row.key, "is_female") == 0 ||
            std::strcmp(row.key, "is_adult") == 0)
            continue;
        if (classIdTaken(row.triggerClassId)) continue;
        usedClassIds[bulkCount] = row.triggerClassId;
        bulk[bulkCount] = BulkClass{row.key, row.triggerClassId};
        ++bulkCount;
    }
    Check(bulkCount == kBulkOverrides,
          "the override table has 70 trigger keys on distinct classes for the bulk check");

    g_pluginLog.clear();
    int bulkRegistered = 0;
    for (int index = 0; index < bulkCount; ++index) {
        for (std::uintptr_t& slot : g_bulkTriggerVtables[index])
            slot = reinterpret_cast<std::uintptr_t>(&OverrideUnusedSlot);
        g_bulkTriggerVtables[index][6] =
            reinterpret_cast<std::uintptr_t>(&OverrideEngineTriggerOriginal);
        StubAddOverrideClass(bulk[index].classId, g_bulkTriggerVtables[index]);
        if (registerTriggerOverride("boredom", bulk[index].key, 0) == 1) ++bulkRegistered;
    }
    Check(bulkRegistered == kBulkOverrides,
          "70 trigger overrides on distinct classes register past the old 64-entry cap");
    Check(CountLinesWith("override registered: trigger") == kBulkOverrides,
          "each of the 70 bulk overrides logged as registered");
    Check(CountLinesWith("the override table is full") == 0 &&
              CountLinesWith("the class-patch table is full") == 0 &&
              CountLinesWith("could not grow") == 0,
          "no table-full or grow refusal was logged for the 70 overrides and class patches");

    g_pluginLog.clear();
    Check(registerTriggerOverride("boredom", bulk[kBulkOverrides - 1].key, 0) == 0 &&
              PluginLogged("already overridden by mod 'boredom'") &&
              !PluginLogged("could not grow") && !PluginLogged("is full"),
          "a duplicate of the 70th bulk override is refused as a duplicate, not by capacity");

    setOverrideAnswer(1);
    g_engineOriginalCalls = 0;
    const int bodyBeforeGrowth = overrideBodyCalls();
    Check(EvaluateClause(g_landedClause, context) == 1 &&
              overrideBodyCalls() == bodyBeforeGrowth + 1 && g_engineOriginalCalls == 0,
          "a clause switched before the bulk registrations still reaches its patch after "
          "the class-patch table grows");

    // 8. 70 scripted overrides share one class patch: its override index list must grow too.
    g_pluginLog.clear();
    int bulkScripted = 0;
    for (int index = 0; index < kBulkOverrides; ++index) {
        char key[48];
        std::snprintf(key, sizeof(key), "standin_bulk_trigger_%d", index);
        if (registerTriggerOverride("boredom", key, 0) == 1) ++bulkScripted;
    }
    Check(bulkScripted == kBulkOverrides,
          "70 scripted-trigger overrides past 64 register on the one shared scripted class");
    Check(CountLinesWith("override registered: trigger") == kBulkOverrides,
          "each of the 70 bulk scripted overrides logged as registered");
    Check(CountLinesWith("the class-patch override list could not grow") == 0,
          "the shared class's override list grew past 64 without refusal");

    alignas(16) unsigned char bulkScriptedClause[0xB8];
    InitFakeClause(bulkScriptedClause, sizeof(bulkScriptedClause),
                   g_overrideScriptedTriggerClassVtable);
    adoptEngineClause(1, bulkScriptedClause, "standin_bulk_trigger_69");
    setOverrideAnswer(0);
    g_scriptedOriginalCalls = 0;
    const int bodyBeforeScriptedLast = overrideBodyCalls();
    Check(EvaluateClause(bulkScriptedClause, context) == 0 &&
              overrideBodyCalls() == bodyBeforeScriptedLast + 1 && g_scriptedOriginalCalls == 0,
          "the 70th override on the shared scripted class is matched and its replacement body "
          "runs");

    StubClearOverrideClasses();
    g_pluginLog = savedLog;
}

}  // namespace ck2net_test
