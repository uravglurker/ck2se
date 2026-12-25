// The generated scope-link table and the event-target store.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

void RunScopeLinkTests(HMODULE module) {
    std::printf("\n[scope link: the generated table, the three answers, the kind slots]\n");

    using ScopeLinkFn = int (*)(void*, const char*, void**, int*);
    auto wired = reinterpret_cast<int (*)()>(GetProcAddress(module, "Ck2NetTest_ScopeLinkWired"));
    auto link = reinterpret_cast<ScopeLinkFn>(GetProcAddress(module, "Ck2NetTest_ScopeLink"));
    auto setContext = reinterpret_cast<void (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_SetScopeLinkContext"));
    auto navIds = reinterpret_cast<int (*)()>(GetProcAddress(module, "Ck2NetTest_ScopeLinkNavIds"));
    auto rowCount = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ScopeLinkRowCount"));
    auto settledCount = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ScopeLinkSettledCount"));
    auto inferredCount = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ScopeLinkInferredCount"));
    auto basisAt = reinterpret_cast<int (*)(int)>(
        GetProcAddress(module, "Ck2NetTest_ScopeLinkBasis"));
    auto keyAt = reinterpret_cast<const char* (*)(int)>(
        GetProcAddress(module, "Ck2NetTest_ScopeLinkKey"));
    auto idAt = reinterpret_cast<int (*)(int)>(GetProcAddress(module, "Ck2NetTest_ScopeLinkId"));
    auto kindAt = reinterpret_cast<int (*)(int)>(GetProcAddress(module, "Ck2NetTest_ScopeLinkKind"));
    auto slotAt = reinterpret_cast<int (*)(int)>(GetProcAddress(module, "Ck2NetTest_ScopeLinkSlot"));
    auto scopeProvince = reinterpret_cast<int (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_ScopeProvince"));
    auto scopeFromfromTitle = reinterpret_cast<void* (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_ScopeFromfromTitle"));

    Check(wired != nullptr && link != nullptr && setContext != nullptr && navIds != nullptr &&
              rowCount != nullptr && settledCount != nullptr && inferredCount != nullptr &&
              basisAt != nullptr && keyAt != nullptr && idAt != nullptr && kindAt != nullptr &&
              slotAt != nullptr && scopeProvince != nullptr && scopeFromfromTitle != nullptr,
          "the scope-link seams are exported");
    if (wired == nullptr || link == nullptr || setContext == nullptr || navIds == nullptr ||
        rowCount == nullptr || settledCount == nullptr || inferredCount == nullptr ||
        basisAt == nullptr || keyAt == nullptr || idAt == nullptr || kindAt == nullptr ||
        slotAt == nullptr || scopeProvince == nullptr || scopeFromfromTitle == nullptr) {
        return;
    }

    BuildScopeStandIn();
    setContext(g_scopeLive);
    const int clonesBase = g_scopeClones;
    const int destroysBase = g_scopeDestroys;
    const int resolvesBase = g_scopeResolves;
    Check(wired() == 1, "the scope engine is wired in this load (every id resolved)");

    // The call's own province slot: +0x10 = 1 and +0x14 = the u16 id the building parser writes
    // (0x1409FC8B0#L67-L71), read by the engine's own province readers as the id (0x140188EA0#L14).
    *reinterpret_cast<std::uint32_t*>(g_scopeLive + 0x10) = 1;
    *reinterpret_cast<std::uint32_t*>(g_scopeLive + 0x14) = 77;
    Check(scopeProvince(&g_scopeScopeCharacter) == 77,
          "ScopeProvince reads the context's +0x14 province id");
    Check(scopeProvince(nullptr) == 77,
          "ScopeProvince ignores the character argument, like Root/From/Prev");
    *reinterpret_cast<std::uint32_t*>(g_scopeLive + 0x14) = 0;
    Check(scopeProvince(&g_scopeScopeCharacter) == 0,
          "a context with +0x14 = 0 answers no province, the building arm's own gate");
    setContext(nullptr);
    *reinterpret_cast<std::uint32_t*>(g_scopeLive + 0x14) = 77;
    Check(scopeProvince(&g_scopeScopeCharacter) == 0,
          "outside a body there is no context to read: 0");
    *reinterpret_cast<std::uint32_t*>(g_scopeLive + 0x14) = 0;
    *reinterpret_cast<std::uint32_t*>(g_scopeLive + 0x10) = 0;
    setContext(g_scopeLive);

    // The FROMFROM scope's title: the live context's +0xB8 is the FROM context and that context's
    // +0xB8 is the second hop whose +0x60 holds the title (0x1406E30C0#L15-L16,
    // 0x1401A0180#L632-L634, #L696, #L730).
    {
        alignas(16) unsigned char rulerContext[kScopeContextBytes] = {};
        alignas(16) unsigned char titleContext[kScopeContextBytes] = {};
        void* const titlePointer = &g_scopeTargetTitle;
        *reinterpret_cast<void**>(g_scopeLive + 0xb8) = rulerContext;
        *reinterpret_cast<void**>(rulerContext + 0xb8) = titleContext;
        *reinterpret_cast<void**>(titleContext + 0x60) = titlePointer;
        Check(scopeFromfromTitle(&g_scopeScopeCharacter) == titlePointer,
              "ScopeFromfromTitle reads the title slot of the context's FROMFROM scope");
        Check(scopeFromfromTitle(nullptr) == titlePointer,
              "ScopeFromfromTitle ignores the character argument, like Root/From/Prev");
        *reinterpret_cast<void**>(rulerContext + 0xb8) = rulerContext;
        Check(scopeFromfromTitle(&g_scopeScopeCharacter) == nullptr,
              "a FROMFROM self hop answers null, the block arm's fail path (0x1406E30C0#L17-L19)");
        *reinterpret_cast<void**>(rulerContext + 0xb8) = titleContext;
        *reinterpret_cast<void**>(titleContext + 0x60) = nullptr;
        Check(scopeFromfromTitle(&g_scopeScopeCharacter) == nullptr,
              "a null FROMFROM title slot answers null");
        *reinterpret_cast<void**>(titleContext + 0x60) = titlePointer;
        *reinterpret_cast<void**>(g_scopeLive + 0xb8) = nullptr;
        Check(scopeFromfromTitle(&g_scopeScopeCharacter) == nullptr,
              "a null FROM hop answers null");
        setContext(nullptr);
        *reinterpret_cast<void**>(g_scopeLive + 0xb8) = rulerContext;
        *reinterpret_cast<void**>(rulerContext + 0xb8) = titleContext;
        Check(scopeFromfromTitle(&g_scopeScopeCharacter) == nullptr,
              "outside a body there is no context to read: null");
        setContext(g_scopeLive);
        *reinterpret_cast<void**>(g_scopeLive + 0xb8) = g_scopeLive;
    }

    Check(navIds() == 164, "the census admits 164 ids");
    Check(rowCount() == 163, "the table holds 163 named keys (the census' id 0xc has no name)");
    Check(settledCount() == 146, "146 rows have a kind read from the arm");
    Check(inferredCount() == 0, "no row's kind is inferred from the census slot any more");

    bool sorted = true;
    bool idsKnown = true;
    bool keysLegal = true;
    bool basisMatches = true;
    int body = 0;
    int inferred = 0;
    int unsettled = 0;
    bool noReservedKind = true;
    std::string previous;
    for (int index = 0; index < rowCount(); ++index) {
        const char* key = keyAt(index);
        const int id = idAt(index);
        const int kind = kindAt(index);
        const int slot = slotAt(index);
        const int basis = basisAt(index);
        if (key == nullptr) {
            sorted = false;
            continue;
        }
        if (index > 0 && previous >= key) sorted = false;
        previous = key;
        if (ManifestAddress(static_cast<std::uint64_t>(id)) == 0) idsKnown = false;
        if (ck2net::KeyTextProblem(key) != nullptr) keysLegal = false;
        if (kind == 5) noReservedKind = false;
        if (basis == 0) {
            if (kind != 0 || slot != 0) basisMatches = false;
            ++unsettled;
        } else if (kind == 0 || slot == 0) {
            basisMatches = false;
        } else if (basis == 1) {
            ++body;
        } else if (basis == 2) {
            ++inferred;
        } else {
            basisMatches = false;
        }
    }
    Check(sorted, "the table is sorted by key and has no duplicate");
    Check(idsKnown, "every row's token id is in the CK2AL manifest");
    Check(keysLegal, "every key is legal script token text");
    Check(basisMatches, "each row's basis agrees with its kind and slot");
    Check(noReservedKind, "no row reports the reserved kind 5: it has no producer");
    Check(body == settledCount() && inferred == inferredCount() &&
              unsettled == rowCount() - body - inferred,
          "the basis counts are the table's own counts");

    const auto call = [link](const char* key, void* scope) -> ScopeLinkAnswer {
        void* object = reinterpret_cast<void*>(static_cast<std::uintptr_t>(1));
        int kind = -1;
        const int result = link(scope, key, &object, &kind);
        return ScopeLinkAnswer{result, object, kind};
    };
    std::size_t logMark = g_pluginLog.size();
    const auto logLines = [&logMark](const char* needle) {
        int count = 0;
        for (std::size_t index = logMark; index < g_pluginLog.size(); ++index) {
            if (g_pluginLog[index].find(needle) != std::string::npos) ++count;
        }
        return count;
    };
    const auto logText = [&logMark](const char* needle) {
        for (std::size_t index = logMark; index < g_pluginLog.size(); ++index) {
            if (g_pluginLog[index].find(needle) != std::string::npos) return g_pluginLog[index];
        }
        return std::string();
    };

    ScopeLinkAnswer answer = call("father", &g_scopeScopeCharacter);
    Check(answer.result == 1, "father resolves");
    Check(answer.kind == 1, "father is a character");
    Check(answer.object == &g_scopeTargetCharacter, "father's target is what the arm wrote at +0x48");
    Check(g_scopeLastValueId == 10021, "the engine was handed father's token id");
    Check(g_scopeLastAllow == 0, "the fourth argument is 0, so no arm adds a liveness check");
    Check(g_scopeLastInputCharacter == &g_scopeScopeCharacter,
          "the clone's +0x48 is the character asked about, not the live one");
    Check(g_scopeLastInputResultByte == 1,
          "the engine saw +0xd4 = 1, which only the entry's seed can set: the live context carries 0");

    answer = call("father_even_if_dead", &g_scopeScopeCharacter);
    Check(answer.result == 0, "a link that does not resolve answers 0");
    Check(answer.object == nullptr && answer.kind == 0, "and hands back no object and no kind");

    int resolves = g_scopeResolves;
    logMark = g_pluginLog.size();
    answer = call("any_child", &g_scopeScopeCharacter);
    Check(answer.result == -1, "a key with no nav arm answers -1");
    Check(g_scopeResolves == resolves, "and the engine is never called for it");
    Check(logLines("any_child") == 1, "the refusal is one line");
    answer = call("any_child", &g_scopeScopeCharacter);
    Check(logLines("any_child") == 1, "and asking again does not log it again");

    resolves = g_scopeResolves;
    logMark = g_pluginLog.size();
    answer = call("society", &g_scopeScopeCharacter);
    Check(answer.result == -1, "a nav key whose arm writes no ABI slot answers -1");
    Check(g_scopeResolves == resolves, "without reaching the engine");
    Check(logLines("society") == 1, "with one line naming the reason");
    Check(logText("society").find("its arm was read and writes no ABI slot") != std::string::npos,
          "and the line says the arm was read and the slot it wrote is not one the entry hands back");
    answer = call("society", &g_scopeScopeCharacter);
    Check(logLines("society") == 1, "and the line is written once per key and reason");

    resolves = g_scopeResolves;
    logMark = g_pluginLog.size();
    answer = call("wonder", &g_scopeScopeCharacter);
    Check(answer.result == -1,
          "a row whose arm writes no ABI slot answers -1, not a guess");
    Check(g_scopeResolves == resolves, "without reaching the engine");
    Check(logLines("wonder") == 1, "with one line naming the reason");
    Check(logText("wonder").find("its arm was read and writes no ABI slot") != std::string::npos,
          "wonder's line carries the same reason, not a stale 'not settled'");

    answer = call("primary_title", &g_scopeScopeCharacter);
    Check(answer.result == 1 && answer.kind == 2 && answer.object == &g_scopeTargetTitle,
          "primary_title is a title read from +0x60");

    answer = call("capital", &g_scopeScopeCharacter);
    Check(answer.result == 1 && answer.kind == 3 &&
              answer.object == reinterpret_cast<void*>(static_cast<std::uintptr_t>(42)),
          "capital is a province id read from +0x14 behind the +0x10 marker");

    answer = call("sea_zone", &g_scopeScopeCharacter);
    Check(answer.result == 1 && answer.kind == 3 &&
              answer.object == reinterpret_cast<void*>(static_cast<std::uintptr_t>(77)),
          "sea_zone: the arm's +0x10 marker beats the census' slot column");

    answer = call("new_bloodline", &g_scopeScopeCharacter);
    Check(answer.result == 1 && answer.kind == 4 &&
              answer.object == reinterpret_cast<void*>(static_cast<std::uintptr_t>(7)),
          "new_bloodline is an id read from +0x34");

    answer = call("realm", &g_scopeScopeCharacter);
    Check(answer.result == 1 && answer.kind == 2 && answer.object == &g_scopeTargetObject,
          "realm is a title read from +0x60");

    answer = call("root", &g_scopeScopeCharacter);
    Check(answer.result == 1 && answer.kind == 1 && answer.object == &g_scopeTargetCharacter,
          "a context row (root) is reported as the produced scope's character");

    g_scopeFakeKindToken = 0x777;
    answer = call("father", &g_scopeScopeCharacter);
    g_scopeFakeKindToken = 0;
    Check(answer.result == -1, "an arm's kind token this build does not map answers -1");
    Check(answer.object == nullptr, "and no guessed handle comes back");

    int wrongIds = 0;
    for (int index = 0; index < rowCount(); ++index) {
        if (basisAt(index) != 1) continue;
        const int before = g_scopeResolves;
        answer = call(keyAt(index), &g_scopeScopeCharacter);
        if (g_scopeResolves != before + 1 || g_scopeLastValueId != idAt(index)) ++wrongIds;
    }
    Check(wrongIds == 0, "every settled row reaches the engine with its own token id");

    g_scopeFaultClone = true;
    int destroys = g_scopeDestroys;
    logMark = g_pluginLog.size();
    answer = call("father", &g_scopeScopeCharacter);
    Check(answer.result == 0, "a fault in the input clone answers 0, not a crash");
    Check(answer.object == nullptr && answer.kind == 0, "and no partial handle");
    Check(g_scopeDestroys == destroys, "and the half-built clone is not destroyed");
    Check(logLines("faulted") == 1, "with one line saying the call faulted");

    g_scopeFaultResolve = true;
    destroys = g_scopeDestroys;
    logMark = g_pluginLog.size();
    answer = call("father", &g_scopeScopeCharacter);
    Check(answer.result == 0, "a fault in the resolver answers 0");
    Check(g_scopeDestroys == destroys + 2, "and the two live contexts are released");

    setContext(nullptr);
    resolves = g_scopeResolves;
    logMark = g_pluginLog.size();
    answer = call("liege", &g_scopeScopeCharacter);
    Check(answer.result == 0, "outside a body there is no context to navigate from: 0");
    Check(g_scopeResolves == resolves, "and the engine is not called");
    Check(logLines("no evaluation context") == 1, "with one line saying why");
    setContext(g_scopeLive);

    const int clonesMade = g_scopeClones - clonesBase;
    const int destroysMade = g_scopeDestroys - destroysBase;
    const int resolvesMade = g_scopeResolves - resolvesBase;
    Check(clonesMade == 2 * resolvesMade && destroysMade == 2 * resolvesMade,
          "each call cloned an input and an output context, and destroyed both");

    // An explicit character scope: a clean context rooted at a live character, held until Pop.
    {
        auto pushScope = reinterpret_cast<void* (*)(void*, const char*)>(
            GetProcAddress(module, "Ck2NetTest_PushCharacterScope"));
        auto popScope = reinterpret_cast<void (*)(void*)>(
            GetProcAddress(module, "Ck2NetTest_PopCharacterScope"));
        auto attributionMod = reinterpret_cast<const char* (*)()>(
            GetProcAddress(module, "Ck2NetTest_CurrentAttributionMod"));
        auto contextLink = reinterpret_cast<void* (*)(int, void*)>(
            GetProcAddress(module, "Ck2NetTest_ContextLink"));
        Check(pushScope != nullptr && popScope != nullptr && attributionMod != nullptr &&
                  contextLink != nullptr,
              "the explicit character scope seams are exported");
        if (pushScope != nullptr && popScope != nullptr && attributionMod != nullptr &&
            contextLink != nullptr) {
            alignas(16) unsigned char liveCharacter[0x1F0] = {};
            liveCharacter[0x1e9] = 2;
            alignas(16) unsigned char deadCharacter[0x1F0] = {};
            setContext(nullptr);
            logMark = g_pluginLog.size();
            const char* const initialAttribution = attributionMod();

            Check(pushScope(nullptr, "scopemod") == nullptr &&
                      pushScope(deadCharacter, "scopemod") == nullptr,
                  "a null or dead character opens no scope");
            Check(logLines("no scope opened") == 2,
                  "each refusal is one line naming no scope opened");

            void* outer = pushScope(liveCharacter, "scopemod");
            Check(outer != nullptr, "PushCharacterScope opens a scope for a live character");
            Check(attributionMod() != nullptr &&
                      std::strcmp(attributionMod(), "scopemod") == 0,
                  "the scope carries the mod attribution");
            Check(contextLink(0, liveCharacter) == liveCharacter,
                  "Root reads the scope's root character");
            Check(contextLink(1, liveCharacter) == nullptr &&
                      contextLink(2, liveCharacter) == nullptr,
                  "From and Prev are empty at the top of the explicit scope");
            Check(scopeProvince(liveCharacter) == 0,
                  "a fresh character scope carries no province id");

            void* inner = pushScope(liveCharacter, "innermod");
            Check(inner != nullptr && inner != outer, "a nested scope opens a second context");
            Check(attributionMod() != nullptr &&
                      std::strcmp(attributionMod(), "innermod") == 0,
                  "the nested scope attribution replaces the outer one");
            popScope(inner);
            Check(attributionMod() != nullptr &&
                      std::strcmp(attributionMod(), "scopemod") == 0 &&
                      contextLink(0, liveCharacter) == liveCharacter,
                  "popping the inner scope restores the outer attribution and context");

            logMark = g_pluginLog.size();
            popScope(reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x1234)));
            Check(logLines("not the active top scope") == 1 &&
                      contextLink(0, liveCharacter) == liveCharacter,
                  "a foreign token is refused without disturbing the active scope");
            popScope(outer);
            Check(attributionMod() == initialAttribution &&
                      contextLink(0, liveCharacter) == nullptr,
                  "popping the outer scope restores the previous attribution and no context");
            popScope(nullptr);
            setContext(g_scopeLive);
        }
    }
}


void RunEventTargetTests(HMODULE module) {
    std::printf("\n[event target: save_event_target_as, event_target:<name>, the three kinds]\n");

    using SaveFn = unsigned char (*)(void*, const char*, int);
    using ResolveFn = void* (*)(void*, const char*, int*);
    auto wired = reinterpret_cast<int (*)()>(GetProcAddress(module, "Ck2NetTest_EventTargetWired"));
    auto save = reinterpret_cast<SaveFn>(GetProcAddress(module, "Ck2NetTest_SaveEventTarget"));
    auto resolve = reinterpret_cast<ResolveFn>(
        GetProcAddress(module, "Ck2NetTest_ResolveEventTarget"));
    auto setContext = reinterpret_cast<void (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_SetScopeLinkContext"));

    Check(wired != nullptr && save != nullptr && resolve != nullptr && setContext != nullptr,
          "the event-target seams are exported");
    if (wired == nullptr || save == nullptr || resolve == nullptr || setContext == nullptr) {
        return;
    }

    BuildScopeStandIn();
    ResetStandInTargets();
    *reinterpret_cast<void**>(g_scopeLive + 0x48) = g_eventTargetCharacter;
    setContext(g_scopeLive);
    Check((wired() & 3) == 3, "the scope engine and the save arm both resolved in this load");

    std::size_t logMark = g_pluginLog.size();
    const auto logLines = [&logMark](const char* needle) {
        int count = 0;
        for (std::size_t index = logMark; index < g_pluginLog.size(); ++index) {
            if (g_pluginLog[index].find(needle) != std::string::npos) ++count;
        }
        return count;
    };

    const int insertsBefore = g_flagInternCalls;
    Check(save(g_eventTargetCharacter, "chosen_child", 1) == 1,
          "SaveAsTarget answers 1 for the call's own scope");
    Check(g_flagInternCalls == insertsBefore + 1,
          "and interns the name once, the way script's parse does");
    Check(g_eventTargetSaves == 1 && g_eventTargetLastScope != nullptr &&
              g_eventTargetLastScope != g_scopeLive &&
              g_eventTargetLastCharacter == g_eventTargetCharacter &&
              g_eventTargetLastContext == g_scopeLive,
          "the arm was handed a scratch scope carrying the character, and the live context");
    const int nameId = g_eventTargetLastIndex;
    Check(nameId >= 0, "with the name's interned id, not the text");

    int kind = 0;
    void* read = resolve(g_eventTargetCharacter, "chosen_child", &kind);
    Check(read == g_eventTargetCharacter, "the later read resolves the name back to the same character");
    Check(kind == 1, "and reports the character kind the entry's +0x18 slot names");
    Check(g_eventTargetResolves == 1, "through the engine arm, once");
    Check(g_scopeLastValueId == 0,
          "the rebuilt value record carries no token id (the target arm is its default case)");

    // The kind is the populated slot: a title entry reads as a title, a province entry as a
    // province, and each answers its own kind with no line (the reader logs nothing on a mismatch).
    {
        StandInTarget& entry = g_standInTargets[0];
        entry.kind = 2;
        entry.title = &g_scopeTargetTitle;
        logMark = g_pluginLog.size();
        kind = 0;
        read = resolve(g_eventTargetCharacter, "chosen_child", &kind);
        Check(read == &g_scopeTargetTitle && kind == 2,
              "an entry whose +0x38 slot holds a title answers the title object and kind 2");
        Check(logLines("Target(") == 0, "with no line of the port's");

        entry.kind = 3;
        entry.title = nullptr;
        entry.province = 42;
        kind = 0;
        read = resolve(g_eventTargetCharacter, "chosen_child", &kind);
        Check(reinterpret_cast<std::uintptr_t>(read) == 42 && kind == 3,
              "an entry whose +0x10 slot holds a province id answers that id and kind 3");
        Check(logLines("Target(") == 0, "and still no line: a kind is not an error");

        entry.kind = 1;
        entry.title = nullptr;
        kind = 0;
        read = resolve(g_eventTargetCharacter, "chosen_child", &kind);
        Check(read == g_eventTargetCharacter && kind == 1, "and the character entry reads back again");

        // Kind 5 is the entry's other object or registry slot: a kind, not an error, and no
        // handle. The erased read reports it; a handle read is empty.
        entry.kind = 5;
        entry.title = nullptr;
        logMark = g_pluginLog.size();
        kind = -1;
        read = resolve(g_eventTargetCharacter, "chosen_child", &kind);
        Check(read == nullptr && kind == 5,
              "an entry whose only populated slot is unwrapped answers the object kind, 5");
        Check(logLines("Target(") == 0, "with no line: an unwrapped kind is not an error");
        entry.kind = 1;

        // A fault in an engine call is one line: on this decompiled-engine port it is the only
        // signal that an offset broke.
        g_scopeFaultClone = true;
        logMark = g_pluginLog.size();
        kind = -1;
        read = resolve(g_eventTargetCharacter, "chosen_child", &kind);
        Check(read == nullptr && kind == 0, "a clone fault answers no target");
        Check(logLines("an engine call faulted") == 1,
              "and names the fault once, answered like a target that is not there");
        g_scopeFaultResolve = true;
        logMark = g_pluginLog.size();
        read = resolve(g_eventTargetCharacter, "chosen_child", &kind);
        Check(read == nullptr && kind == 0, "a resolve-value fault answers no target");
        Check(logLines("an engine call faulted") == 1, "and writes the same one line");
    }

    // A title save names the CTitle the arm stores at +0x38 (0x1406D58B0#L88-L103): the scratch's
    // +0x14 is 0 and +0x48 the empty character, so the arm takes its title branch.
    BindStandInCtitle(g_title, 104);
    g_titleValid = 1;
    int titleInserts = g_flagInternCalls;
    logMark = g_pluginLog.size();
    Check(save(g_title, "chosen_title", 2) == 1, "SaveAsTarget saves a title");
    Check(g_flagInternCalls == titleInserts + 1, "and interns the name once");
    Check(g_eventTargetLastMarker == 0 && g_eventTargetLastProvince == 0,
          "the scratch scope carries no province marker or id");
    Check(g_eventTargetLastTitle == static_cast<void*>(g_title) &&
              g_eventTargetLastScope != g_scopeLive,
          "and its +0x60 is the CTitle the arm reads");
    Check(g_eventTargetLastCharacter == static_cast<void*>(g_scopeNullCharacter),
          "with the character slot the class's clear left empty");
    kind = 0;
    read = resolve(g_eventTargetCharacter, "chosen_title", &kind);
    Check(read == static_cast<void*>(g_title) && kind == 2,
          "the later read answers that CTitle and kind 2");

    // A province save is the id at +0x14 (0x1406D58B0#L68-L73): the arm reads no marker, and the
    // +0x10 = 1 beside it only mirrors the reader's out-context shape. The character slot is dead
    // so the arm never reaches it.
    FillProvinceFixtures();
    Check(save(reinterpret_cast<void*>(2), "chosen_province", 3) == 1,
          "SaveAsTarget saves a province id");
    Check(g_eventTargetLastMarker == 1 && g_eventTargetLastProvince == 2,
          "the scratch scope carries the marker at +0x10 and the id at +0x14");
    Check(g_eventTargetLastCharacter == static_cast<void*>(g_scopeNullCharacter) &&
              g_eventTargetLastTitle == static_cast<void*>(&g_scopeMarker),
          "and the character and title slots are the empty sentinels");
    kind = 0;
    read = resolve(g_eventTargetCharacter, "chosen_province", &kind);
    Check(reinterpret_cast<std::uintptr_t>(read) == 2 && kind == 3,
          "the later read answers that id and kind 3");

    // A dead title, an empty province id and a province slot the world leaves empty are refused
    // with one line each, and nothing is interned.
    logMark = g_pluginLog.size();
    const int refusalInserts = g_flagInternCalls;
    const int refusalSaves = g_eventTargetSaves;
    g_titleValid = 0;
    Check(save(g_title, "dead_title", 2) == 0,
          "a title whose own IsValid is false is refused");
    Check(g_eventTargetSaves == refusalSaves && g_flagInternCalls == refusalInserts,
          "the save arm is never called and nothing is interned");
    Check(logLines("not a live title") == 1, "with one line naming the handle");
    g_titleValid = 1;
    Check(save(reinterpret_cast<void*>(0), "no_province", 3) == 0,
          "province id 0 is refused");
    Check(save(reinterpret_cast<void*>(3), "empty_province", 3) == 0,
          "a province id the world's table leaves empty is refused");
    Check(g_eventTargetSaves == refusalSaves && g_flagInternCalls == refusalInserts,
          "neither reaches the arm nor the name table");
    Check(logLines("not a live province") == 2, "one line each");
    Check(save(g_title, "wrong_kind", 4) == 0, "a kind that is not 1-3 is refused");
    Check(logLines("not a character, a title or a province") == 1,
          "with one line naming the kinds");

    g_eventTargetCharacter[0x1e9] = 0;
    logMark = g_pluginLog.size();
    kind = -1;
    read = resolve(g_eventTargetCharacter, "chosen_child", &kind);
    Check(read == nullptr && kind == 0, "a target whose character has died answers nothing");
    Check(logLines("Undefined") == 0,
          "the port writes no line of its own for it: the engine's Undefined event target line is the answer");
    g_eventTargetCharacter[0x1e9] = 2;
    read = resolve(g_eventTargetCharacter, "chosen_child", &kind);
    Check(read == g_eventTargetCharacter, "and once alive again the same name resolves again");

    const int probesBefore = g_flagProbeCalls;
    const int probeInserts = g_flagInternCalls;
    logMark = g_pluginLog.size();
    read = resolve(g_eventTargetCharacter, "never_saved_anywhere", &kind);
    Check(read == nullptr, "an unset name answers no character");
    Check(g_flagInternCalls == probeInserts, "and the read did not intern the name");
    Check(g_flagProbeCalls == probesBefore + 1, "the read probed the table instead");
    Check(logLines("never_saved_anywhere") == 1, "the port names the name once");
    read = resolve(g_eventTargetCharacter, "never_saved_anywhere", &kind);
    Check(logLines("never_saved_anywhere") == 1,
          "and a repeat does not write the line again (the ring remembers it)");

    Check(save(g_eventTargetCharacter, "saved_then_cleared", 1) == 1,
          "a second name saves");
    g_standInTargetCount = 0;  // the entry is gone, as a different context chain's would be
    read = resolve(g_eventTargetCharacter, "saved_then_cleared", &kind);
    Check(read == nullptr, "an interned name no context holds answers nothing");

    // A character target read from a province-scoped body: the live context carries +0x10 = 1 and
    // +0x14, the read clones it, and the reader's character branch would skip its clear because the
    // receiver already is the body's +0x48 (0x1400EBA10#L8) - so the port clears the out context
    // first or the body's province would be the kind (0x1406D5510#L16).
    ResetStandInTargets();
    *reinterpret_cast<void**>(g_scopeLive + 0x48) = g_eventTargetCharacter;
    Check(save(g_eventTargetCharacter, "a_character_in_a_province_body", 1) == 1,
          "a character saves from a province-scoped body");
    *reinterpret_cast<std::uint32_t*>(g_scopeLive + 0x10) = 1;
    *reinterpret_cast<std::uint32_t*>(g_scopeLive + 0x14) = 77;
    kind = 0;
    read = resolve(g_eventTargetCharacter, "a_character_in_a_province_body", &kind);
    Check(read == g_eventTargetCharacter && kind == 1,
          "the read from a province-scoped body answers the character, not the body's province id");
    Check(*reinterpret_cast<std::uint32_t*>(g_scopeLive + 0x10) == 1 &&
              *reinterpret_cast<std::uint32_t*>(g_scopeLive + 0x14) == 77,
          "and the live body's own province marker and id were not written");
    *reinterpret_cast<std::uint32_t*>(g_scopeLive + 0x10) = 0;
    *reinterpret_cast<std::uint32_t*>(g_scopeLive + 0x14) = 0;

    logMark = g_pluginLog.size();
    int inserts = g_flagInternCalls;
    Check(save(g_eventTargetCharacter, "Not A Token", 1) == 0,
          "a name the lexer would not read as one token is refused");
    Check(g_flagInternCalls == inserts, "and nothing is interned for it");
    Check(logLines("outside [a-z0-9_.]") == 1 || logLines("upper-case letter") == 1,
          "with one line naming the reason");
    Check(save(g_eventTargetCharacter, "", 1) == 0, "an empty name is refused too");
    Check(g_flagInternCalls == inserts, "and interns nothing either");

    logMark = g_pluginLog.size();
    int saves = g_eventTargetSaves;
    const int destroysBefore = g_scopeDestroys;
    *reinterpret_cast<void**>(g_scopeLive + 0x48) = static_cast<void*>(&g_scopeTargetCharacter);
    Check(save(g_eventTargetCourtier, "a_picked_courtier", 1) == 1,
          "a handle that is not the call's own scope is saved, not refused");
    Check(g_eventTargetSaves == saves + 1, "and the engine's save arm ran once");
    Check(g_scopeDestroys == destroysBefore + 1,
          "the scratch scope it carried the character on was destroyed");
    Check(g_eventTargetLastContext == g_scopeLive,
          "the table is walked from the live context, so the entry lands in the chain's own root");
    Check(g_eventTargetLastScope != g_eventTargetCourtier &&
              g_eventTargetLastScope != g_scopeLive &&
              g_eventTargetLastCharacter == g_eventTargetCourtier,
          "the scope handed to the arm is a clone whose +0x48 is the picked character");
    Check(resolve(&g_scopeTargetCharacter, "a_picked_courtier", &kind) == g_eventTargetCourtier &&
              kind == 1,
          "a later read in the same chain resolves the picked character");
    Check(resolve(g_eventTargetCharacter, "a_picked_courtier", &kind) == g_eventTargetCourtier &&
              kind == 1,
          "and a read from a handle that is not the body's own scope answers the same target: "
          "the resolver never reads the receiver");

    logMark = g_pluginLog.size();
    saves = g_eventTargetSaves;
    Check(save(g_eventTargetDeadCharacter, "a_corpse", 1) == 0,
          "a handle without the engine's validity bit is refused: the arm would store a title");
    Check(g_eventTargetSaves == saves, "and the engine's save arm is never called");
    Check(logLines("not a live character") == 1, "with one line naming the handle");
    Check(save(nullptr, "nobody", 1) == 0, "the empty handle is refused the same way");
    Check(logLines("not a live character") == 2, "one line each, and nothing is saved");

    setContext(nullptr);
    logMark = g_pluginLog.size();
    Check(save(g_eventTargetCharacter, "chosen_child", 1) == 0,
          "outside a body there is no context to save from: refused");
    Check(resolve(g_eventTargetCharacter, "chosen_child", &kind) == nullptr,
          "and a read outside a body answers nothing");
    Check(logLines("no evaluation context") == 2, "one line each");
    setContext(g_scopeLive);

    *reinterpret_cast<void**>(g_scopeLive + 0x48) = &g_scopeTargetCharacter;
    ResetStandInTargets();
}

}  // namespace ck2net_test
