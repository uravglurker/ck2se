// ck2net.dll under a stub interface, the manifest ids and the modifiers.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

void RunPluginLoadTests(const wchar_t* pluginPath, HMODULE& module) {
    std::printf("\n[plugin: ck2net.dll with a stub interface]\n");

    module = LoadLibraryW(pluginPath);
    char what[MAX_PATH * 4];
    std::snprintf(what, sizeof(what), "ck2net.dll loads from %ls", pluginPath);
    Check(module != nullptr, what);
    if (module == nullptr) {
        std::printf("  (LoadLibraryW failed: %lu)\n", GetLastError());
        return;
    }

    const auto* data = reinterpret_cast<const Ck2sePluginVersionData*>(
        GetProcAddress(module, "Ck2sePlugin_Version"));
    auto load = reinterpret_cast<bool (*)(const Ck2seInterface*)>(
        GetProcAddress(module, "Ck2sePlugin_Load"));
    Check(data != nullptr, "Ck2sePlugin_Version is exported");
    Check(load != nullptr, "Ck2sePlugin_Load is exported");
    if (data == nullptr || load == nullptr) return;

    Check(data->dataVersion == kCk2sePluginVersionDataVersion, "the version data is readable");
    Check(data->compatibleBuilds[0] == kCk2RuntimeVersion,
          "the plugin declares CK2 3.3.3");
    Check(std::strcmp(data->name, "CK2NET") == 0, "the plugin names itself CK2NET");

    RunManifestTests(module);

    BuildStandInEngine();
    BuildStandInDecisionEngine();
    BuildStandInEventEngine();
    BuildStandInTier2();

    auto decisionWired = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_DecisionWired"));
    auto decisionCount = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_DecisionCount"));
    auto eventWired = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_EventWired"));
    auto eventCount = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_EventCount"));
    auto tier2Wired = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_Tier2Wired"));
    auto setEventCounter = reinterpret_cast<void (*)(int*)>(
        GetProcAddress(module, "Ck2NetTest_SetEventCounter"));
    Check(setEventCounter != nullptr, "the event counter seam is exported");
    if (setEventCounter == nullptr) return;
    setEventCounter(&g_testEventCounter);

    g_loggingInterface.interfaceVersion = kInterfaceVersion_Logging;
    g_loggingInterface.Log = &PluginLogFn;
    g_trampolineInterface.interfaceVersion = kInterfaceVersion_Trampoline;
    g_trampolineInterface.InstallByID = &StubInstallById;
    g_trampolineInterface.Uninstall = &StubUninstall;
    g_trampolineInterface.InstallByAddress = &StubInstallByAddress;
    g_addressLibraryInterface.interfaceVersion = kInterfaceVersion_AddressLibrary;
    g_addressLibraryInterface.LookupByID = &StubLookup;

    g_interface.ck2seVersion = kCk2seVersion;
    g_interface.runtimeVersion = kCk2RuntimeVersion;
    g_interface.QueryInterface = &StubQueryInterface;
    g_interface.GetPluginHandle = &StubGetPluginHandle;

    g_userDirectoryInterface.interfaceVersion = kInterfaceVersion_UserDirectory;
    g_userDirectoryInterface.GetUserDirectory = &StubGetUserDirectory;
    g_userDirectoryInterface.GetModDirectory = nullptr;
    g_userDirectoryInterface.GetActiveUserDirectory = &StubGetActiveUserDirectory;

    g_loggingProvided = true;
    g_trampolineProvided = true;
    g_userDirectoryProvided = true;
    g_addressLibraryProvided = false;
    g_pluginLog.clear();
    Check(!load(&g_interface), "without an address library Load declines");
    Check(PluginLogged("no address library"), "the refusal names the missing address library");
    Check(g_installedId == -1, "no detour was installed on a declined load");

    g_addressLibraryProvided = true;
    g_missingDecisionCtor = true;
    g_pluginLog.clear();
    g_installedId = -1;
    g_creatorInstalledId = -1;
    g_effectInstalledId = -1;
    const bool decisionless = load(&g_interface);
    Check(decisionless, "with the decision ctor missing the plugin still loads");
    Check(decisionWired != nullptr && decisionWired() == 0,
          "no decision engine is wired when an address it rests on is missing");
    Check(decisionCount != nullptr && decisionCount() == 0, "and nothing was built");
    Check(PluginLogged("the decision ctor"), "the refusal names the missing decision ctor");
    Check(PluginLogged("decision registration is disabled"),
          "the log says decision registration is off");
    g_missingDecisionCtor = false;

    g_missingEventCtor = true;
    g_pluginLog.clear();
    g_installedId = -1;
    g_creatorInstalledId = -1;
    g_effectInstalledId = -1;
    const bool eventless = load(&g_interface);
    Check(eventless, "with the event ctor missing the plugin still loads");
    Check(eventWired != nullptr && eventWired() == 0,
          "no event engine is wired when an address it rests on is missing");
    Check(eventCount != nullptr && eventCount() == 0, "and no event was built");
    Check(PluginLogged("the event ctor"), "the refusal names the missing event ctor");
    Check(PluginLogged("event registration is disabled"),
          "the log says event registration is off");
    g_missingEventCtor = false;

    g_missingTier2Parse = true;
    g_pluginLog.clear();
    g_installedId = -1;
    g_creatorInstalledId = -1;
    g_effectInstalledId = -1;
    const bool tierless = load(&g_interface);
    Check(tierless, "with the trigger parse entry missing the plugin still loads");
    Check(tier2Wired != nullptr && tier2Wired() == 0,
          "no tier 2 engine is wired when an address it rests on is missing");
    Check(PluginLogged("Tier 2 Check/Do are disabled"),
          "the refusal says Check/Do parse nothing");
    Check(PluginLogged("the trigger parse entry"),
          "the refusal names the missing parse entry");
    g_missingTier2Parse = false;

    g_missingScriptedRows = true;
    g_pluginLog.clear();
    g_installedId = -1;
    g_creatorInstalledId = -1;
    g_effectInstalledId = -1;
    const bool nameless = load(&g_interface);
    Check(nameless, "with the scripted rows missing the plugin still loads");
    Check(tier2Wired != nullptr && tier2Wired() == 1,
          "the tier 2 text parse is still wired without the named rows");
    Check(PluginLogged("named checks off"),
          "the ready line says the named path is off");
    {
        auto setContext = reinterpret_cast<void (*)(void*)>(
            GetProcAddress(module, "Ck2NetTest_SetScopeLinkContext"));
        auto checkSeam = reinterpret_cast<int (*)(void*, const char*)>(
            GetProcAddress(module, "Ck2NetTest_Check"));
        Check(setContext != nullptr && checkSeam != nullptr, "the tier 2 seams are exported");
        if (setContext != nullptr && checkSeam != nullptr) {
            setContext(g_tier2Context);
            const int parsesBefore = g_tier2TriggerParses;
            Check(checkSeam(&g_tier2CharacterA, "named_probe >=") == 0,
                  "Check still reaches the text parse when the named rows are missing");
            Check(g_tier2TriggerParses == parsesBefore + 1,
                  "the text parse entry answered the call");
            setContext(nullptr);
        }
    }
    g_missingScriptedRows = false;

    g_missingConsoleExecute = true;
    g_pluginLog.clear();
    g_installedId = -1;
    const bool consoleLess = load(&g_interface);
    Check(consoleLess, "with the console executor missing the plugin still loads");
    Check(PluginLogged("the console command executor did not resolve: POST /game/console "
                       "answers 503"),
          "the refusal names the console executor and the 503 route");
    g_missingConsoleExecute = false;

    load(&g_interface);  // restore the full engine for the tests below

    g_addressLibraryProvided = true;
    g_pluginLog.clear();
    g_installedId = -1;
    g_creatorInstalledId = -1;
    g_effectInstalledId = -1;
    g_pumpInstalledId = -1;
    g_creatorDetour = nullptr;
    g_effectDetour = nullptr;
    g_pumpDetour = nullptr;
    const bool loaded = load(&g_interface);
    Check(loaded, "with the stand-in engine the plugin loads");
    Check(decisionWired != nullptr && decisionWired() == 1,
          "with every id present the decision engine is wired");
    Check(PluginLogged("decision engine ready"),
          "the decision engine line names the ctor, vtable and manager getter");
    Check(PluginLogged("decision tooltips ready"),
          "the decision tooltip builders resolved and are wired");
    Check(eventWired != nullptr && eventWired() == 1,
          "with every id present the event engine is wired");
    Check(PluginLogged("event engine ready"),
          "the event engine line names the ctor, vtable, lookup and fire");
    {
        auto evaluateTargets =
            reinterpret_cast<int (*)(void*, void*, void*, void**, int, int*, int, int*, int*)>(
                GetProcAddress(module, "Ck2NetTest_EvaluateDecisionTargets"));
        Check(evaluateTargets != nullptr, "the decision target evaluator seam is exported");
        if (evaluateTargets != nullptr) {
            alignas(16) unsigned char decision[0x940] = {};
            alignas(16) unsigned char actor[0x1F0] = {};
            alignas(16) unsigned char actorContext[0x108] = {};
            alignas(16) unsigned char targets[4][0x1F0] = {};
            Place<unsigned char>(actor, 0x1e9, 2);
            auto makeTarget = [](unsigned char* target, int id, unsigned char potentialMode,
                                 unsigned char allowMode) {
                Place<unsigned char>(target, 0x10, potentialMode);
                Place<unsigned char>(target, 0x11, allowMode);
                Place<int>(target, 0x14, id);
                Place<unsigned char>(target, 0x1e9, 2);
            };
            makeTarget(targets[0], 501, 0, 2);  // potential false; allow would fault if called
            makeTarget(targets[1], 502, 1, 1);  // potential true, allow true
            makeTarget(targets[2], 503, 1, 0);  // potential true, allow false
            makeTarget(targets[3], 504, 2, 1);  // potential evaluation fault
            int ids[64] = {};
            int total = -1;
            int error = -1;
            void* onlyFalse[1] = {targets[0]};
            Check(evaluateTargets(decision, actor, actorContext, onlyFalse, 1, ids, 64, &total,
                                  &error) == 1 &&
                      total == 0 && error == 0,
                  "a target whose potential is false with a faulting allow reports allow false, "
                  "not error");
            void* valid[1] = {targets[1]};
            total = -1;
            error = -1;
            ids[0] = 0;
            Check(evaluateTargets(decision, actor, actorContext, valid, 1, ids, 64, &total,
                                  &error) == 1 &&
                      total == 1 && error == 0 && ids[0] == 502,
                  "a target whose potential and allow are true is listed with its character id");
            void* mixed[2] = {targets[0], targets[1]};
            total = -1;
            error = -1;
            ids[0] = 0;
            ids[1] = 0;
            Check(evaluateTargets(decision, actor, actorContext, mixed, 2, ids, 64, &total,
                                  &error) == 1 &&
                      total == 1 && error == 0 && ids[0] == 502,
                  "a false-potential candidate beside a valid target does not mark the list as "
                  "faulted");
            void* allowFalse[1] = {targets[2]};
            total = -1;
            error = -1;
            Check(evaluateTargets(decision, actor, actorContext, allowFalse, 1, ids, 64, &total,
                                  &error) == 1 &&
                      total == 0 && error == 0,
                  "a target whose potential is true and allow is false is not valid and not an "
                  "error");
            void* potentialFault[1] = {targets[3]};
            total = -1;
            error = -1;
            Check(evaluateTargets(decision, actor, actorContext, potentialFault, 1, ids, 64,
                                  &total, &error) == 1 &&
                      total == 0 && error == 1,
                  "a target whose potential evaluation faults reports an error");
            // The engine enumerator (0x140467060) concatenates court vectors without de-dupe,
            // so one character can arrive twice; the route evaluates and lists each entry.
            void* repeated[2] = {targets[1], targets[1]};
            total = -1;
            error = -1;
            ids[0] = 0;
            ids[1] = 0;
            Check(evaluateTargets(decision, actor, actorContext, repeated, 2, ids, 64, &total,
                                  &error) == 1 &&
                      total == 2 && error == 0 && ids[0] == 502 && ids[1] == 502,
                  "a candidate repeated by the engine enumerator is counted and listed twice");
        }
    }
    {
        auto getSaveDirectory = reinterpret_cast<int (*)(char*, int)>(
            GetProcAddress(module, "Ck2NetTest_GetSaveDirectory"));
        auto setSaveDirectory = reinterpret_cast<void (*)(const char*)>(
            GetProcAddress(module, "Ck2NetTest_SetSaveDirectory"));
        auto readActiveSaveDirectory = reinterpret_cast<int (*)(char*, int)>(
            GetProcAddress(module, "Ck2NetTest_ReadActiveSaveDirectory"));
        Check(getSaveDirectory != nullptr && setSaveDirectory != nullptr &&
                  readActiveSaveDirectory != nullptr,
              "the save folder seams are exported");
        if (getSaveDirectory != nullptr && setSaveDirectory != nullptr &&
            readActiveSaveDirectory != nullptr) {
            char folder[256] = {};
            Check(getSaveDirectory(folder, sizeof(folder)) == 26 &&
                      std::strcmp(folder, "C:\\fixture-user\\save games") == 0,
                  "Load captures the save folder from the CK2SE UserDirectory interface");
            Check(getSaveDirectory(folder, 8) == 0 && folder[0] == '\0',
                  "a buffer too small for the save folder answers 0");
            const char* activeFolder = "C:\\fixture-user\\ModdedUser\\save games";
            const int activeLength = static_cast<int>(std::strlen(activeFolder));
            Check(readActiveSaveDirectory(folder, sizeof(folder)) == activeLength &&
                      std::strcmp(folder, activeFolder) == 0,
                  "ReadActiveSaveDirectory builds the active save folder from the v2 interface");
            Check(getSaveDirectory(folder, sizeof(folder)) == activeLength &&
                      std::strcmp(folder, activeFolder) == 0,
                  "the active read becomes the folder LoadSave re-checks under");
            Check(readActiveSaveDirectory(folder, 8) == 0 && folder[0] == '\0',
                  "a buffer too small for the active save folder answers 0");
            const std::string savedActive = g_stubActiveUserDirectory;
            g_stubActiveUserDirectory.clear();
            Check(readActiveSaveDirectory(folder, sizeof(folder)) == 0 &&
                      getSaveDirectory(folder, sizeof(folder)) == 0,
                  "an unresolved active user directory clears the save folder");
            g_stubActiveUserDirectory = savedActive;
            setSaveDirectory(nullptr);
            Check(getSaveDirectory(folder, sizeof(folder)) == 0,
                  "clearing the save folder makes GetSaveDirectory answer 0");
        }
    }
    {
        auto addActionEvent = reinterpret_cast<int (*)(const char*, const char*)>(
            GetProcAddress(module, "Ck2NetTest_AddActionEvent"));
        auto pushActionEvent = reinterpret_cast<int (*)(void*, void*)>(
            GetProcAddress(module, "Ck2NetTest_PushActionEvent"));
        auto pushActionEventWithoutEngine = reinterpret_cast<int (*)(void*, void*)>(
            GetProcAddress(module, "Ck2NetTest_PushActionEventWithoutEngine"));
        Check(addActionEvent != nullptr && pushActionEvent != nullptr &&
                  pushActionEventWithoutEngine != nullptr,
              "the on_action list seams are exported");
        if (addActionEvent != nullptr && pushActionEvent != nullptr &&
            pushActionEventWithoutEngine != nullptr) {
            std::vector<std::string> savedLog = g_pluginLog;
            g_pluginLog.clear();
            Check(addActionEvent("on_birth", "definitely_not_an_event") == 0,
                  "AddActionEvent refuses an unknown event name");
            Check(PluginLogged("no event answers that name"),
                  "the refusal names the missing event");

            std::vector<void*> list;
            void* event = reinterpret_cast<void*>(&list);
            Check(pushActionEventWithoutEngine(&list, event) == 0,
                  "the push adapter refuses when the engine push_back did not resolve");
            Check(list.empty(), "the refused push changes no list");
            Check(pushActionEvent(&list, event) == 1,
                  "the push adapter appends through the engine push_back");
            Check(list.size() == 1 && list[0] == event,
                  "the appended pointer is in the vector");
            g_pluginLog = savedLog;
        }
    }
    Check(g_creatorInstalledId == 19144,
          "the creator detour was installed at CK2AL id 19144 (0x140ACB4A0)");
    Check(g_creatorDetour != nullptr, "the creator detour is the clause-creator hook");
    Check(g_effectInstalledId == 9909,
          "the effect detour was installed at CK2AL id 9909 (0x140544C50)");
    Check(g_effectDetour != nullptr, "the effect detour is the effect-factory hook");
    Check(g_pumpInstalledId == 24172,
          "the per-frame pump was hooked at CK2AL id 24172 (0x140CF99A0) for the deferred tick");
    Check(g_pumpDetour != nullptr, "the pump detour is the readiness handshake");
    Check(PluginLogged("clause module ready"), "the clause module was initialized");
    Check(PluginLogged("unknown-word clauses resolve by name at evaluation"),
          "the by-name path names the unknown-word classes and the slots they use");
    Check(PluginLogged("detour installed: clause creator"),
          "the creator install is logged with its address");
    Check(PluginLogged("detour installed: effect factory"),
          "the effect install is logged with its address");
    Check(PluginLogged("detour installed: character recalculation"),
          "the character recalculation detour was installed with its trampoline");
    Check(PluginLogged("content registration deferred"),
          "the registry is not up in this image, so registration is deferred, not skipped");
    Check(!PluginLogged("[2] content registration"),
          "a deferral is not an error: no level-2 line at Load");

    {
        auto setRegistryProbe = reinterpret_cast<void (*)(int)>(
            GetProcAddress(module, "Ck2NetTest_SetRegistryProbe"));
        auto registrationState = reinterpret_cast<int (*)()>(
            GetProcAddress(module, "Ck2NetTest_RegistrationState"));
        Check(setRegistryProbe != nullptr && registrationState != nullptr,
              "the registry handshake seams are exported");
        if (setRegistryProbe != nullptr && registrationState != nullptr) {
            setRegistryProbe(0);  // ready on the first probe, so Load sees a built table
            g_pluginLog.clear();
            g_installedId = -1;
            const bool readyAtLoad = load(&g_interface);
            Check(readyAtLoad, "the plugin loads with the script id table already up");
            Check(registrationState() == 0,
                  "a table that is already up at Load leaves the handshake waiting, not done");
            Check(PluginLogged("content registration deferred to the first game tick"),
                  "the Load line says the deferral is the design, not a race");
            Check(PluginLogged("already up at load"),
                  "and names what it found: the table was already up");
            Check(!PluginLogged("content registration ran"),
                  "no Configure ran at Load, so the pump is the only caller");
        }
    }
    {
        auto setRegistryProbe = reinterpret_cast<void (*)(int)>(
            GetProcAddress(module, "Ck2NetTest_SetRegistryProbe"));
        auto resetRegistration = reinterpret_cast<void (*)()>(
            GetProcAddress(module, "Ck2NetTest_ResetRegistration"));
        auto tickOnce = reinterpret_cast<int (*)()>(GetProcAddress(module, "Ck2NetTest_Tick"));
        auto registrationState = reinterpret_cast<int (*)()>(
            GetProcAddress(module, "Ck2NetTest_RegistrationState"));
        auto managedHostState = reinterpret_cast<int (*)()>(
            GetProcAddress(module, "Ck2NetTest_ManagedHostState"));
        Check(setRegistryProbe != nullptr && resetRegistration != nullptr &&
                  tickOnce != nullptr && registrationState != nullptr &&
                  managedHostState != nullptr,
              "the host-start seams are exported");
        if (setRegistryProbe != nullptr && resetRegistration != nullptr && tickOnce != nullptr &&
            registrationState != nullptr && managedHostState != nullptr) {
            setRegistryProbe(1000000);  // never ready: the script registry stays waiting
            resetRegistration();
            g_pluginLog.clear();
            Check(managedHostState() == 0, "the managed host is not started at Load");
            Check(tickOnce() == 0,
                  "the first pump tick finds the script registry not ready and stays waiting");
            Check(managedHostState() == 1,
                  "the managed host starts on the first pump tick even while the script registry "
                  "is not ready (launcher-phase HTTP routes are live before Play)");
            Check(registrationState() == 0, "mod Configure stays gated on the registry handshake");
            Check(PluginLogged("managed host ready"), "the managed host bind is logged");
            Check(PluginLogged("ABI 115"), "the ABI version agreed");
            Check(PluginLogged("table 1832 bytes"), "the table size agreed");
            Check(PluginLogged("managed host started on pump tick 1"),
                  "the start line names the pump tick it ran on");
            Check(!PluginLogged("content registration ran"),
                  "no mod Configure ran before the registry handshake");
            Check(!PluginLogged("[2]"), "a launcher-phase host start is not an error");
        }
    }

    RunCharacterWiringTests(module, load);
    RunModifierWiringTests(module, load);
    RunBaseWiringTests(module, load);
}


struct OffThreadInvalidateCall {
    int (*call)(void*);
    void* character;
    int answer;
};

DWORD WINAPI OffThreadInvalidateProc(LPVOID parameter) {
    auto* call = static_cast<OffThreadInvalidateCall*>(parameter);
    call->answer = call->call(call->character);
    return 0;
}

void RunModifierWiringTests(HMODULE module, bool (*load)(const Ck2seInterface*)) {
    std::printf("\n[modifiers: the shipped table and a stand-in list]\n");

    auto wired = reinterpret_cast<int (*)()>(GetProcAddress(module, "Ck2NetTest_ModifierWired"));
    auto has = reinterpret_cast<int (*)(void*, const char*)>(
        GetProcAddress(module, "Ck2NetTest_HasModifier"));
    auto add = reinterpret_cast<int (*)(void*, const char*, int, int)>(
        GetProcAddress(module, "Ck2NetTest_AddModifier"));
    auto remove = reinterpret_cast<int (*)(void*, const char*)>(
        GetProcAddress(module, "Ck2NetTest_RemoveModifier"));
    auto removeAll = reinterpret_cast<int (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_RemoveModifiers"));
    auto invalidate = reinterpret_cast<int (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_InvalidateModifiers"));
    auto invalidateWired = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_InvalidateWired"));
    Check(wired != nullptr && has != nullptr && add != nullptr && remove != nullptr &&
              removeAll != nullptr && invalidate != nullptr && invalidateWired != nullptr,
          "the modifier seams are exported");
    if (wired == nullptr || has == nullptr || add == nullptr || remove == nullptr ||
        removeAll == nullptr || invalidate == nullptr || invalidateWired == nullptr) {
        return;
    }

    ck2net_test::ModifierFixtureReset();
    void* character = ck2net_test::ModifierFixtureCharacter();
    Check(wired() == 1, "the four entries are wired when the registry, both vtables and both bodies resolve");
    Check(has(character, "student_of_strategy") == 0, "Has is false before the add");
    Check(add(character, "student_of_strategy", 30, 0) == 1,
          "Add reaches the engine's add body through the shipped table");
    Check(ck2net_test::ModifierFixtureCount() == 1 && has(character, "student_of_strategy") == 1,
          "the entry was written and Has finds it");
    Check(remove(character, "student_of_strategy") == 1 &&
              has(character, "student_of_strategy") == 0,
          "Remove reaches the engine's remove body and the entry is gone");
    Check(add(character, "planning_claimant_adventure", 0, 1) == 1 &&
              has(character, "planning_claimant_adventure") == 1,
          "a second definition and the hidden flag round-trip");
    Check(add(character, "no_such_modifier", 0, 0) == 0,
          "an unknown name refuses and writes nothing");
    Check(removeAll(character) == 1 && ck2net_test::ModifierFixtureCount() == 0,
          "RemoveModifiers empties the list");

    // InvalidateModifiers (ABI 229): the stale bit, the companion byte and the dirty flush.
    Check(invalidateWired() == 1,
          "the invalidation entry is wired when the character dirty flush resolves");
    ck2net_test::ModifierFixtureResetFlush();
    ck2net_test::ModifierFixtureSetStaleByte(0x01);
    Check(invalidate(character) == 1,
          "InvalidateModifiers requests the recalculation through the shipped table");
    Check(ck2net_test::ModifierFixtureFlushCalls() == 1 &&
              ck2net_test::ModifierFixtureFlushCharacter() == character,
          "the dirty flush ran once with the character handle");
    Check(ck2net_test::ModifierFixtureStaleByte() == 0x11 &&
              ck2net_test::ModifierFixtureCompanionByte() == 1,
          "the stale bit was set beside the other bits and the companion byte is 1");
    Check(invalidate(nullptr) == 0, "an empty handle requests nothing");

    ck2net_test::ModifierFixtureReset();
    ck2net_test::ModifierFixtureResetFlush();
    g_pluginLog.clear();
    OffThreadInvalidateCall offThread{invalidate, character, -1};
    HANDLE thread = CreateThread(nullptr, 0, &OffThreadInvalidateProc, &offThread, 0, nullptr);
    Check(thread != nullptr, "a mod thread starts for an off-thread InvalidateModifiers call");
    if (thread != nullptr) {
        WaitForSingleObject(thread, 5000);
        CloseHandle(thread);
    }
    Check(offThread.answer == 0 && ck2net_test::ModifierFixtureFlushCalls() == 0 &&
              ck2net_test::ModifierFixtureStaleByte() == 0 &&
              ck2net_test::ModifierFixtureCompanionByte() == 0,
          "an off-thread InvalidateModifiers call is refused and changes nothing");
    int offThreadLines = 0;
    for (const std::string& line : g_pluginLog)
        if (line.find("InvalidateModifiers called off the game thread - refused") !=
            std::string::npos)
            ++offThreadLines;
    Check(offThreadLines == 1, "the off-thread refusal logs one line");

    ck2net_test::ModifierFixtureSetVtableMismatch(true);
    g_pluginLog.clear();
    Check(load(&g_interface), "with a mismatched vtable the plugin still loads");
    Check(wired() == 0, "no modifier engine is wired when slot 12 is not the Execute");
    Check(has(character, "student_of_strategy") == 0 &&
              add(character, "student_of_strategy", 0, 0) == 0 &&
              remove(character, "student_of_strategy") == 0 &&
              removeAll(character) == 0,
          "the mismatched vtable leaves all four entries inert");
    Check(PluginLogged("slot 12"), "the refusal names the vtable slot");
    ck2net_test::ModifierFixtureSetVtableMismatch(false);
    g_pluginLog.clear();
    Check(load(&g_interface), "the plugin loads again with the correct vtable");
    Check(wired() == 1, "and the modifier entries are wired again");

    ck2net_test::ModifierFixtureSetManagerMissing(true);
    g_pluginLog.clear();
    Check(load(&g_interface), "with the modifier registry missing the plugin still loads");
    Check(wired() == 0, "no modifier engine is wired when the registry did not resolve");
    Check(has(character, "student_of_strategy") == 0 &&
              add(character, "student_of_strategy", 0, 0) == 0 &&
              remove(character, "student_of_strategy") == 0 &&
              removeAll(character) == 0,
          "all four stubs answer 0 and change nothing");
    Check(PluginLogged("the modifier entries are not wired"),
          "the refusal says Has is false and Add and Remove change nothing");
    ck2net_test::ModifierFixtureSetManagerMissing(false);
    g_pluginLog.clear();
    Check(load(&g_interface), "the plugin loads again with the registry");
    Check(wired() == 1, "and the modifier entries are wired again");

    ck2net_test::ModifierFixtureSetFlushMissing(true);
    g_pluginLog.clear();
    Check(load(&g_interface), "with the character dirty flush missing the plugin still loads");
    Check(invalidateWired() == 0,
          "no invalidation entry is wired when the dirty flush did not resolve");
    Check(invalidate(character) == 0,
          "the missing flush leaves InvalidateModifiers answering 0");
    Check(PluginLogged("the modifier invalidation entry is refused"),
          "the refusal names the invalidation entry");
    Check(PluginLogged("InvalidateModifiers is not wired"),
          "the stub says the entry requests nothing");
    ck2net_test::ModifierFixtureSetFlushMissing(false);
    g_pluginLog.clear();
    Check(load(&g_interface), "the plugin loads again with the dirty flush");
    Check(invalidateWired() == 1, "and the invalidation entry is wired again");
}

}  // namespace ck2net_test
