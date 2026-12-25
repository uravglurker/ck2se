// Check/Do through the engine's own parser.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

void RunTier2Tests(HMODULE module) {
    std::printf("\n[tier 2: Check/Do through the engine's parser]\n");

    auto wired = reinterpret_cast<int (*)()>(GetProcAddress(module, "Ck2NetTest_Tier2Wired"));
    auto checkSeam = reinterpret_cast<int (*)(void*, const char*)>(
        GetProcAddress(module, "Ck2NetTest_Check"));
    auto runSeam = reinterpret_cast<void (*)(void*, const char*)>(
        GetProcAddress(module, "Ck2NetTest_Do"));
    auto setContext = reinterpret_cast<void (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_SetScopeLinkContext"));
    Check(wired != nullptr && checkSeam != nullptr && runSeam != nullptr && setContext != nullptr,
          "the tier 2 seams are exported");
    if (wired == nullptr || checkSeam == nullptr || runSeam == nullptr || setContext == nullptr)
        return;

    const auto check = [checkSeam](void* character, const char* text) {
        const int before = g_scopeClones;
        const int answer = checkSeam(character, text);
        g_tier2Clones += g_scopeClones - before;
        return answer;
    };
    const auto run = [runSeam](void* character, const char* text) {
        const int before = g_scopeClones;
        runSeam(character, text);
        g_tier2Clones += g_scopeClones - before;
    };

    Check(wired() == 1, "the tier 2 engine is wired in this load (every id resolved)");
    Check(PluginLogged("tier 2 engine ready"),
          "the ready line names both parse entries and the one-parse cost");

    BuildStandInTier2();
    g_tier2CharacterA.piety = 50;
    g_tier2CharacterA.prestige = 0;
    g_tier2CharacterB.piety = 10;
    g_tier2CharacterB.prestige = 0;
    setContext(g_tier2Context);

    {
        const std::size_t mark = g_pluginLog.size();
        const int clones = g_scopeClones;
        const int destroys = g_scopeDestroys;
        const int ownerDestroys = g_tier2TriggerDestroys;
        const int parses = g_tier2TriggerParses;
        const int evals = g_tier2TriggerOwnerEvals;

        Check(check(&g_tier2CharacterA, "piety >= 50") == 1,
              "Check(piety >= 50) answers true at piety 50");
        Check(std::strcmp(g_tier2LastTriggerText, "piety >= 50") == 0,
              "the whole text reached the owner's +0x60 string");
        Check(g_tier2VtableOk,
              "the owner carried the trigger text vtable and id 0x34c8 at parse time");
        Check(g_tier2TriggerParses == parses + 1, "one parse per call");
        Check(g_scopeClones == clones + 1 && g_scopeDestroys == destroys + 1,
              "the evaluation used one clone of the caller's context and destroyed it");
        Check(g_tier2TriggerDestroys == ownerDestroys + 1,
              "the text owner was destroyed through its own slot 0");
        Check(g_tier2TriggerOwnerEvals == evals + 1 && g_tier2TriggerChildEvals > 0,
              "the owner evaluated its parsed child");
        Check(g_pluginLog.size() == mark + 1 &&
                  g_pluginLog[mark].find("names key piety") != std::string::npos,
              "the first successful Check names the key it reached, one line");
        Check(g_tier2LinkByteSeen == 1,
              "the clone starts with its link result resolved (+0xd4 seeded to 1)");
        Check(g_tier2Context[0xd4] == 0,
              "the caller's own link byte was not written: the seed is on the clone");

        g_tier2CharacterA.piety = 49;
        Check(check(&g_tier2CharacterA, "piety >= 50") == 0,
              "Check(piety >= 50) answers false at piety 49");

        g_tier2CharacterB.piety = 80;
        g_tier2SetCharCalls = 0;
        Check(check(&g_tier2CharacterB, "piety >= 50") == 1,
              "Check on another character reads that character, not the body's scope");
        Check(g_tier2SetCharCalls == 1, "the clone was moved to the handed character");
    }

    {
        const std::size_t mark = g_pluginLog.size();
        const int walks = g_tier2EffectWalkerCalls;
        const int runs = g_tier2EffectRuns;
        const int ownerDestroys = g_tier2EffectDestroys;
        g_tier2CharacterA.prestige = 0;

        run(&g_tier2CharacterA, "prestige = 100");
        Check(g_tier2EffectWalkerCalls == walks + 1,
              "Do(prestige = 100) reached the engine's effect walker");
        Check(g_tier2EffectRuns == runs + 1, "the parsed effect child ran");
        Check(g_tier2CharacterA.prestige == 100, "prestige = 100 reached the character");
        Check(g_tier2VtableOk, "the block carried the effect text vtable at parse time");
        Check(g_tier2EffectDestroys == ownerDestroys + 1,
              "the text block was destroyed through its own slot 0");
        Check(g_pluginLog.size() == mark + 1 &&
                  g_pluginLog[mark].find("names key prestige") != std::string::npos,
              "the first successful Do names the key it reached, one line");
        Check(g_tier2AbortByteSeen == 0,
              "the clone starts not aborted (+0xd5 seeded to 0), so the walker ran");
    }

    {
        g_tier2CharacterA.piety = 50;
        g_tier2CharacterA.prestige = 0;
        *reinterpret_cast<int*>(g_tier2TriggerChild + 0x2c) = 0;  // the true child

        std::size_t mark = g_pluginLog.size();
        int parses = g_tier2TriggerParses;
        int clones = g_scopeClones;
        int destroys = g_scopeDestroys;
        int storedEvals = g_mtthEntryTriggerCalls;
        int childEvals = g_tier2TriggerChildEvals;

        Check(check(&g_tier2CharacterA, "standin_true_trigger") == 1,
              "Check(standin_true_trigger) answers true from the stored block");
        Check(g_tier2TriggerParses == parses,
              "the named trigger was not parsed: no text owner was built");
        Check(std::strcmp(g_tier2LastScriptedName, "standin_true_trigger") == 0,
              "the name reached the engine's table lookup");
        Check(g_mtthEntryTriggerCalls == storedEvals + 1 &&
                  g_tier2TriggerChildEvals == childEvals + 1,
              "the stored block's slot 6 evaluated its parsed child");
        Check(g_scopeClones == clones + 1 && g_scopeDestroys == destroys + 1,
              "the named evaluation used one clone of the caller's context");
        Check(g_pluginLog.size() == mark,
              "a named check writes no key line: its keys were reached at load");

        Check(check(&g_tier2CharacterA, "standin_false_trigger") == 0,
              "Check(standin_false_trigger) answers false from the stored block");
        Check(g_tier2TriggerParses == parses,
              "the false named trigger was not parsed either");

        int lookups = g_tier2ScriptedLookups;
        parses = g_tier2TriggerParses;
        Check(check(&g_tier2CharacterA, "piety") == 0,
              "a native arm key is not taken from the scripted table");
        Check(g_tier2ScriptedLookups == lookups && g_tier2TriggerParses == parses + 1,
              "the native arm key went to the parser without a table lookup");

        lookups = g_tier2ScriptedLookups;
        parses = g_tier2TriggerParses;
        Check(check(&g_tier2CharacterA, "standin_trait_name") == 0,
              "a trait name is not taken from the scripted table");
        Check(g_tier2ScriptedLookups == lookups && g_tier2TriggerParses == parses + 1,
              "the trait name went to the parser without a table lookup");

        lookups = g_tier2ScriptedLookups;
        parses = g_tier2TriggerParses;
        g_tier2TechCount = 1;
        Check(check(&g_tier2CharacterA, "standin_tech") == 0,
              "a technology name is not taken from the scripted table");
        Check(g_tier2ScriptedLookups == lookups && g_tier2TriggerParses == parses + 1,
              "the technology name went to the parser without a table lookup");
        g_tier2TechCount = 0;

        mark = g_pluginLog.size();
        parses = g_tier2TriggerParses;
        Check(check(&g_tier2CharacterA, "standin_missing") == 0,
              "an unresolved bare name falls through to the parser");
        Check(g_tier2TriggerParses == parses + 1,
              "the parser ran for the unresolved name");
        Check(g_pluginLog.size() == mark + 1 &&
                  g_pluginLog[mark].find("parsed no trigger") != std::string::npos,
              "the parser's own rejection is the one line for an unresolved name");

        mark = g_pluginLog.size();
        storedEvals = g_mtthEntryTriggerCalls;
        Check(check(&g_tier2CharacterA, "standin_wrong_class") == 0,
              "a stored object of another class is not evaluated");
        Check(g_mtthEntryTriggerCalls == storedEvals,
              "no vtable call was made through the foreign class");
        Check(g_pluginLog.size() == mark + 1 &&
                  g_pluginLog[mark].find("parsed no trigger") != std::string::npos,
              "the wrong class falls through to the parser's one line");

        mark = g_pluginLog.size();
        parses = g_tier2EffectParses;
        int walks = g_tier2EffectWalkerCalls;
        int runs = g_tier2EffectRuns;
        *reinterpret_cast<int*>(g_tier2EffectLeaf + 0x2c) = 123;
        run(&g_tier2CharacterA, "standin_effect");
        Check(g_tier2EffectParses == parses, "the named effect was not parsed");
        Check(g_tier2EffectWalkerCalls == walks + 1 && g_tier2EffectRuns == runs + 1,
              "the stored effect's slot 12 walked and ran its parsed child");
        Check(g_tier2CharacterA.prestige == 123, "the named effect changed the character");
        Check(g_pluginLog.size() == mark, "a named effect writes no key line");

        mark = g_pluginLog.size();
        walks = g_tier2EffectWalkerCalls;
        g_tier2FaultScriptedLookup = true;
        run(&g_tier2CharacterA, "standin_effect");
        Check(g_tier2EffectWalkerCalls == walks,
              "a faulting scripted-effect lookup runs nothing");
        Check(g_pluginLog.size() == mark + 1 &&
                  g_pluginLog[mark].find("scripted-effect lookup faulted") != std::string::npos,
              "the effect lookup fault is one line");

        mark = g_pluginLog.size();
        parses = g_tier2TriggerParses;
        g_tier2FaultScriptedLookup = true;
        Check(check(&g_tier2CharacterA, "standin_true_trigger") == 0,
              "a faulting table lookup answers false");
        Check(g_tier2TriggerParses == parses, "a lookup fault does not fall through to a parse");
        Check(g_pluginLog.size() == mark + 1 &&
                  g_pluginLog[mark].find("scripted-trigger lookup faulted") != std::string::npos,
              "the lookup fault is one line");

        mark = g_pluginLog.size();
        g_tier2FaultScriptedEvaluate = true;
        Check(check(&g_tier2CharacterA, "standin_true_trigger") == 0,
              "a faulting stored evaluation answers false");
        Check(g_pluginLog.size() == mark + 1 &&
                  g_pluginLog[mark].find("evaluating the stored scripted trigger faulted") !=
                      std::string::npos,
              "the evaluation fault is one line");
        Check(g_tier2FaultScriptedEvaluate == false, "the injected evaluation fault was consumed");
    }

    {
        std::size_t mark = g_pluginLog.size();
        Check(check(&g_tier2CharacterA, "piety >=") == 0, "a malformed trigger answers false");
        Check(g_pluginLog.size() == mark + 1 &&
                  g_pluginLog[mark].find("parsed no trigger") != std::string::npos,
              "a malformed trigger is one line naming the rejection");

        mark = g_pluginLog.size();
        const int walks = g_tier2EffectWalkerCalls;
        run(&g_tier2CharacterA, "prestige =");
        Check(g_tier2EffectWalkerCalls == walks, "a malformed effect runs no walker");
        Check(g_pluginLog.size() == mark + 1 &&
                  g_pluginLog[mark].find("parsed no effect") != std::string::npos,
              "a malformed effect is one line and nothing ran");

        mark = g_pluginLog.size();
        Check(check(&g_tier2CharacterA, "piety >=") == 0,
              "the same malformed text still answers false");
        Check(g_pluginLog.size() == mark, "a repeated refusal does not log again");
        mark = g_pluginLog.size();
        Check(check(&g_tier2CharacterA, "piety >") == 0,
              "a different malformed text answers false");
        Check(g_pluginLog.size() == mark + 1, "a different text logs its own line");
    }

    {
        const std::size_t mark = g_pluginLog.size();
        const int walks = g_tier2EffectWalkerCalls;
        const int runs = g_tier2EffectRuns;
        g_tier2CharacterA.prestige = 5;

        run(&g_tier2CharacterA, "prestige = 100 unknown_effect = 5");
        Check(g_tier2EffectWalkerCalls == walks,
              "the walker does not run when a child carries 0x363f");
        Check(g_tier2EffectRuns == runs && g_tier2CharacterA.prestige == 5,
              "the resolved half of a text with one typo did not run");
        Check(g_pluginLog.size() == mark + 1 &&
                  g_pluginLog[mark].find("does not know") != std::string::npos,
              "the typo is one line naming the unknown effect");
    }

    {
        const std::size_t mark = g_pluginLog.size();
        const int walks = g_tier2EffectWalkerCalls;
        const int runs = g_tier2EffectRuns;
        g_tier2CharacterA.prestige = 3;

        run(&g_tier2CharacterA, "null_child = 1");
        Check(g_tier2EffectWalkerCalls == walks && g_tier2EffectRuns == runs,
              "a null child refuses the block before the walker");
        Check(g_pluginLog.size() == mark + 1 &&
                  g_pluginLog[mark].find("does not know") != std::string::npos,
              "the broken tree is one line naming the refusal");
    }

    {
        const std::size_t mark = g_pluginLog.size();
        const int walks = g_tier2EffectWalkerCalls;
        const int nestedWalks = g_tier2NestedWalkerCalls;
        const char* nestedText = "if = { limit = { piety >= 50 } prestige = 7 }";
        g_tier2CharacterA.prestige = 0;

        run(&g_tier2CharacterA, nestedText);
        Check(std::strcmp(g_tier2LastEffectText, nestedText) == 0,
              "the braces, spaces and newlines reached the parser unchanged");
        Check(g_tier2EffectWalkerCalls == walks + 1 &&
                  g_tier2NestedWalkerCalls == nestedWalks + 1,
              "the top block and the nested block both walked");
        Check(g_tier2CharacterA.prestige == 7, "the nested child ran");
        Check(g_pluginLog.size() == mark + 1 &&
                  g_pluginLog[mark].find("names key if") != std::string::npos,
              "the nested block names the if key once, one line");
    }

    {
        const std::size_t mark = g_pluginLog.size();
        const char* text = "telemetry_keys wealth = yes age = yes bogus = 999";

        Check(check(&g_tier2CharacterA, text) == 1,
              "a text naming known, interned, unnamed and out-of-space keys parses and answers "
              "true");
        Check(g_pluginLog.size() == mark + 5,
              "the text named five keys and wrote exactly five lines");

        Check(g_pluginLog[mark].find("names key wealth") != std::string::npos &&
                  g_pluginLog[mark + 1].find("names key age") != std::string::npos,
              "the two known keys are named through the engine's array");
        Check(g_pluginLog[mark + 2].find("(id 40000)") != std::string::npos &&
                  g_pluginLog[mark + 2].find("unnamed in the engine's name array") !=
                      std::string::npos,
              "an id past the static max with no name cell keeps its number and says unnamed");
        Check(20000 > g_tier2NameMaxCell && 20000 <= kTokenSpaceMaxId,
              "the interned key id sits above the stand-in static max and inside the token space");
        Check(g_pluginLog[mark + 3].find("names key interned_key") != std::string::npos &&
                  g_pluginLog[mark + 3].find("(id 20000)") != std::string::npos,
              "a tier-2 key token above the static max resolves its interned name");
        Check(g_pluginLog[mark + 4].find("(id 131070)") != std::string::npos &&
                  g_pluginLog[mark + 4].find("unnamed in the engine's name array") !=
                      std::string::npos,
              "a tier-2 key token past the token space 0x1fffd is refused as unnamed");

        const auto keyCount = [](const std::string& line) {
            const char* at = std::strstr(line.c_str(), "- key #");
            return at != nullptr ? std::atoi(at + 7) : -1;
        };
        const int first = keyCount(g_pluginLog[mark]);
        const int last = keyCount(g_pluginLog[mark + 4]);
        Check(first > 0 && last == first + 4,
              "each key line carries the running count of distinct keys");

        const std::size_t after = g_pluginLog.size();
        Check(check(&g_tier2CharacterA, text) == 1, "the same text still answers true");
        Check(g_pluginLog.size() == after,
              "the second identical call names no key again (once per process)");

        std::size_t refusedAt = g_pluginLog.size();
        Check(check(&g_tier2CharacterA, "telemetry_refusal >") == 0,
              "a text the parser rejects answers false");
        Check(g_pluginLog.size() == refusedAt + 1 &&
                  g_pluginLog[refusedAt].find("telemetry_refusal >") != std::string::npos &&
                  g_pluginLog[refusedAt].find("[refusal #") != std::string::npos,
              "a refusal logs the text itself and a running refusal count");
        refusedAt = g_pluginLog.size();
        Check(check(&g_tier2CharacterA, "telemetry_refusal >") == 0,
              "the same rejection still answers false");
        Check(g_pluginLog.size() == refusedAt,
              "the same refusal is not written a second time");
    }

    {
        std::size_t mark = g_pluginLog.size();
        g_tier2FaultParse = true;
        Check(check(&g_tier2CharacterA, "piety >= 50") == 0,
              "a faulting trigger parse answers false");
        Check(g_pluginLog.size() == mark + 1 &&
                  g_pluginLog[mark].find("parse faulted") != std::string::npos,
              "the trigger fault is one line");
        Check(g_tier2TriggerDestroys > 0, "the owner was still destroyed after the fault");

        mark = g_pluginLog.size();
        const int walks = g_tier2EffectWalkerCalls;
        g_tier2FaultParse = true;
        run(&g_tier2CharacterA, "prestige = 100");
        Check(g_tier2EffectWalkerCalls == walks && g_pluginLog.size() == mark + 1 &&
                  g_pluginLog[mark].find("parse faulted") != std::string::npos,
              "a faulting effect parse runs nothing and logs one line");
        Check(g_tier2FaultParse == false, "the injected fault was consumed");
    }

    {
        setContext(nullptr);
        std::size_t mark = g_pluginLog.size();
        Check(check(&g_tier2CharacterA, "piety >= 50") == 0,
              "Check without a caller context answers false");
        Check(g_pluginLog.size() == mark + 1 &&
                  g_pluginLog[mark].find("no evaluation context") != std::string::npos,
              "the missing context is one line");

        mark = g_pluginLog.size();
        const int walks = g_tier2EffectWalkerCalls;
        run(&g_tier2CharacterA, "prestige = 100");
        Check(g_tier2EffectWalkerCalls == walks && g_pluginLog.size() == mark + 1 &&
                  g_pluginLog[mark].find("no evaluation context") != std::string::npos,
              "Do without a caller context runs nothing and logs one line");
    }

    {
        auto pushScope = reinterpret_cast<void* (*)(void*, const char*)>(
            GetProcAddress(module, "Ck2NetTest_PushCharacterScope"));
        auto popScope = reinterpret_cast<void (*)(void*)>(
            GetProcAddress(module, "Ck2NetTest_PopCharacterScope"));
        auto attributionMod = reinterpret_cast<const char* (*)()>(
            GetProcAddress(module, "Ck2NetTest_CurrentAttributionMod"));
        Check(pushScope != nullptr && popScope != nullptr && attributionMod != nullptr,
              "the tier 2 explicit scope seams are exported");
        if (pushScope != nullptr && popScope != nullptr && attributionMod != nullptr) {
            BuildScopeStandIn();
            alignas(16) unsigned char storage[0x1F0] = {};
            auto* character = reinterpret_cast<Tier2Character*>(storage);
            character->piety = 50;
            character->prestige = 0;
            storage[0x1e9] = 2;
            setContext(nullptr);
            const char* const initialAttribution = attributionMod();
            void* token = pushScope(storage, "scopemod");
            Check(token != nullptr, "an explicit scope opens a context for tier 2");
            Check(attributionMod() != nullptr &&
                      std::strcmp(attributionMod(), "scopemod") == 0,
                  "the tier 2 scope carries the mod attribution");
            Check(check(character, "piety >= 50") == 1,
                  "Check works inside the explicit scope");
            Check(check(character, "piety >= 51") == 0,
                  "and answers false for a false expression in the explicit scope");
            run(character, "prestige = 100");
            Check(character->prestige == 100,
                  "Do runs an effect inside the explicit scope");
            popScope(token);
            Check(attributionMod() == initialAttribution,
                  "closing the scope restores the previous attribution");
            setContext(g_tier2Context);
        }
    }

    {
        Ck2NetTier2Engine wrong{};
        wrong.version = 3;
        Check(Ck2NetTier2_Initialize(&wrong) == CK2NET_TIER2_REFUSED,
              "a version 3 engine table is refused");

        Ck2NetTier2Engine v1{};
        v1.version = 1;
        v1.triggerVtable = reinterpret_cast<void**>(g_tier2TriggerVtable);
        v1.effectVtable = reinterpret_cast<void**>(g_tier2EffectVtable);
        v1.contextVtable = reinterpret_cast<void**>(g_scopeVtable);
        v1.ctorTrigger = reinterpret_cast<void (*)(void*, int)>(&StandInTier2TriggerCtor);
        v1.ctorEffect = &StandInTier2EffectCtor;
        v1.parseTrigger = &StandInTier2ParseTrigger;
        v1.parseEffect = &StandInTier2ParseEffect;
        v1.alloc = &TestDecisionAlloc;
        v1.free = &TestDecisionFree;
        v1.assignString = &TestAssignString;
        v1.cloneContext = reinterpret_cast<void (*)(void*, const void*, int)>(&StandInScopeClone);
        v1.destroyContext = &StandInScopeDestroy;
        v1.setCharacter = &StandInScopeSetCharacter;
        v1.keyName = nullptr;
        v1.log = &StandInTier2Log;
        v1.scriptedTriggerTable = reinterpret_cast<void* (*)(void)>(0x1);
        v1.scriptedTriggerByName = reinterpret_cast<void* (*)(void*, void*)>(0x1);
        v1.scriptedEffectTable = reinterpret_cast<void* (*)(void)>(0x1);
        v1.scriptedEffectByName = reinterpret_cast<void* (*)(void*, void*)>(0x1);
        v1.scriptedTriggerVtable = reinterpret_cast<void**>(0x1);
        v1.scriptedEffectVtable = reinterpret_cast<void**>(0x1);
        v1.evaluateStoredTrigger = reinterpret_cast<void (*)(void*, void*)>(0x1);
        v1.executeStoredEffect = reinterpret_cast<void (*)(void*, void*)>(0x1);
        v1.technologyCount = reinterpret_cast<unsigned int (*)(void)>(0x1);
        v1.technologyAt = reinterpret_cast<void* (*)(unsigned int)>(0x1);
        v1.nameEquals = reinterpret_cast<unsigned char (*)(void*, const char*)>(0x1);
        v1.traitRegistryCell = reinterpret_cast<void**>(0x1);
        v1.traitFind = reinterpret_cast<void* (*)(void*, void*)>(0x1);

        Check(Ck2NetTier2_Initialize(&v1) == CK2NET_TIER2_BOUND,
              "a version 1 table binds: the text parse stays available");
        g_tier2CharacterA.piety = 50;
        *reinterpret_cast<int*>(g_tier2TriggerChild + 0x2c) = 50;
        const int parsesBefore = g_tier2TriggerParses;
        const int lookupsBefore = g_tier2ScriptedLookups;
        const int v1Clones = g_scopeClones;
        Check(Ck2NetTier2_Check(g_tier2Context, &g_tier2CharacterA, "piety >= 50", "test") == 1,
              "a version 1 table parses and evaluates text");
        Check(Ck2NetTier2_Check(g_tier2Context, &g_tier2CharacterA, "standin_true_trigger",
                                "test") == 0,
              "the named path is off on a version 1 table");
        g_tier2Clones += g_scopeClones - v1Clones;
        Check(g_tier2ScriptedLookups == lookupsBefore,
              "a version 1 table never reads the poisoned named-path fields");
        Check(g_tier2TriggerParses == parsesBefore + 2,
              "both version 1 calls went through the parser");
    }
}

}  // namespace ck2net_test
