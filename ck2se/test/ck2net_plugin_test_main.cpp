// The entry point: the areas, in the order the one file ran them.
#include "ck2net_plugin_test_fixture.h"

using namespace ck2net_test;

int wmain(int argc, wchar_t** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc >= 3 && std::wcscmp(argv[1], L"--sprite-exit-probe") == 0) {
        return RunSpriteExitProbe(argv[2]);
    }
    if (argc < 6) {
        std::printf(
            "usage: ck2net_plugin_test.exe <ck2net.dll> <plugin dir> <good net dir> <bad net dir> "
            "<ck2al-manifest.csv> [--skip-image | <CK2game.exe>]\n"
            "  game-free by default: the image gate and real-evaluator proof are skipped unless a "
            "CK2 3.3.3 CK2game.exe is passed as the last argument\n");
        return 1;
    }

    if (!LoadManifest(argv[5])) {
        std::printf("cannot read the CK2AL manifest from %ls\n", argv[5]);
        return 1;
    }
    std::printf("[ck2al] manifest: %zu rows from %ls\n", g_manifest.size(), argv[5]);
    RunSpriteExitCheck(argv[1]);
    if (argc >= 7) g_gameExePath = argv[6];
    if (g_gameExePath == nullptr || std::wcscmp(g_gameExePath, L"--skip-image") == 0) {
        g_skipImage = true;
        if (g_gameExePath != nullptr) {
            std::printf("[ck2al] real-evaluator proof skipped by request (--skip-image)\n");
        } else {
            std::printf("[ck2al] real-evaluator proof skipped (game-free default; pass "
                        "<CK2game.exe> to run the image gate)\n");
        }
    } else {
        std::string reason;
        if (LoadGameImage(g_gameExePath, reason)) {
            std::printf("[ck2al] game image: %zu bytes from %ls\n", g_gameImage.size(),
                        g_gameExePath);
        } else {
            g_imageGateFailure = reason;
            std::printf("[ck2al] game image gate FAILED: %s (%ls)\n", reason.c_str(),
                        g_gameExePath);
        }
    }

    RunKeyRuleTests();
    RunNamespaceRuleTests();
    RunTokenReadTests();
    RunMatchTests();
    RunDetourTests();
    RunActionTests();
    RunCharacterAccessorTests();
    RunContainerTests();
    RunSetWalkTests();
    RunContentTests();
    RunScreenshotTests();
    RunImageDecoderTests();
    RunSpritePipelineTests();
    RunActiveEventTests();
    RunActiveEventTooltipTests();
    RunDecisionTooltipTests();
    RunSessionControlTests();

    HMODULE module = nullptr;
    int dbgClones = g_scopeClones;
    int dbgResolves = g_scopeResolves;
    RunPluginLoadTests(argv[1], module);
    if (module != nullptr) {
        RunTimedFlagTests(module);
        RunGameThreadDispatchTests(module);
        RunSaveBridgeTests(module);
        // Before the managed host test: that test closes the clause module, and this one builds
        // four real clauses.
        RunMinorTitleTests(module);
        dbgClones = g_scopeClones; dbgResolves = g_scopeResolves;
        RunJobTitleTests(module);
        dbgClones = g_scopeClones; dbgResolves = g_scopeResolves;
        RunJobActionTests(module);
        RunCouncilPositionTests(module);
        RunCbTypeTests(module);
        RunMercenaryTests(module);
        RunGovernmentTests(module);
        RunRetinueSubunitTests(module);
        RunWonderTests(module);
        RunTradeRouteOffmapTests(module);
        RunArtifactBloodlineTests(module);
        RunObjectiveExecutionTests(module);
        RunCouncilVotingTests(module);
        RunReligionFeatureTests(module);
        RunHoldingTypeTests(module);
        RunCultureTests(module);
        RunReligionTests(module);
        dbgClones = g_scopeClones; dbgResolves = g_scopeResolves;
        RunTraitTests(module);
        dbgClones = g_scopeClones; dbgResolves = g_scopeResolves;
        RunLawTests(module);
    RunSuccessionVotingTests(module);
        dbgClones = g_scopeClones; dbgResolves = g_scopeResolves;
        RunOpinionModifierTests(module);
        dbgClones = g_scopeClones; dbgResolves = g_scopeResolves;
        RunReligionModifierTests(module);
        dbgClones = g_scopeClones; dbgResolves = g_scopeResolves;
        RunEventModifierTests(module);
        dbgClones = g_scopeClones; dbgResolves = g_scopeResolves;
        RunModifierBlockTests(module);
        dbgClones = g_scopeClones; dbgResolves = g_scopeResolves;
        RunGameRuleTests(module);
        dbgClones = g_scopeClones; dbgResolves = g_scopeResolves;
        RunNicknameTests(module);
        dbgClones = g_scopeClones; dbgResolves = g_scopeResolves;
        RunSpriteTests(module);
        dbgClones = g_scopeClones; dbgResolves = g_scopeResolves;
        RunDefinedTextTests(module);
        dbgClones = g_scopeClones; dbgResolves = g_scopeResolves;
        RunContentRegistryGuardTests(module);
        dbgClones = g_scopeClones; dbgResolves = g_scopeResolves;
        RunContentOverrideTests(module);
        dbgClones = g_scopeClones; dbgResolves = g_scopeResolves;
        RunContentManifestTests(module);
        dbgClones = g_scopeClones; dbgResolves = g_scopeResolves;
        RunScopeLinkTests(module);
        dbgClones = g_scopeClones; dbgResolves = g_scopeResolves;
        RunEventTargetTests(module);
        dbgClones = g_scopeClones; dbgResolves = g_scopeResolves;
        RunTier2Tests(module);
        dbgClones = g_scopeClones; dbgResolves = g_scopeResolves;
        RunOverrideTests(module);
        dbgClones = g_scopeClones; dbgResolves = g_scopeResolves;
        RunScoreValueTests(module);
        dbgClones = g_scopeClones; dbgResolves = g_scopeResolves;
        RunManagedHostTests(module, argv[2], argv[3], argv[4]);
    }

    RunArtifactRuntimeTests();

    ck2net::Character_Shutdown();
    int carriedClones = 0;
    int sessionFireContexts = 0;
    int characterScopeDestroys = 0;
    if (module != nullptr) {
        auto count = reinterpret_cast<int (*)()>(
            GetProcAddress(module, "Ck2NetTest_ScopeCarryCount"));
        if (count != nullptr) carriedClones = count();
        auto routeContexts = reinterpret_cast<int (*)()>(
            GetProcAddress(module, "Ck2NetTest_SessionFireContexts"));
        if (routeContexts != nullptr) sessionFireContexts = routeContexts();
        auto scopeDestroys = reinterpret_cast<int (*)()>(
            GetProcAddress(module, "Ck2NetTest_CharacterScopeDestroys"));
        if (scopeDestroys != nullptr) characterScopeDestroys = scopeDestroys();
    }
    const int scopeLinkClones = g_scopeClones - g_tier2Clones;
    std::printf("\n[scope link balance over the whole run] clones %d (tier-2 %d, scope link %d), "
                "destroys %d, resolves %d, fire carries %d, fire chain nodes %d, explicit scopes "
                "%d\n",
                g_scopeClones, g_tier2Clones, scopeLinkClones, g_scopeDestroys, g_scopeResolves,
                carriedClones, g_scopeChainCopies, characterScopeDestroys);
    Check(scopeLinkClones ==
              2 * g_scopeResolves + g_eventTargetArmCalls + carriedClones + g_scopeChainCopies,
          "over the whole run a navigation call cloned two contexts, a save one, a fire its "
          "carry and its FROM node");
    Check(g_scopeDestroys == g_scopeClones + sessionFireContexts + characterScopeDestroys,
          "over the whole run every cloned context was destroyed, a faulted clone excepted, "
          "every route fire's fresh context was destroyed once and every explicit scope closed");
    if (!g_skipImage && !g_imageGateFailure.empty()) {
        Check(false, "the game-required image gate accepted the CK2game.exe argument");
    }

    std::printf("\n%d check(s), %d failure(s)\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 6;
}
