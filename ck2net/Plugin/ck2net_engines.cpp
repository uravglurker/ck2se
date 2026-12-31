#include "ck2net_internal.h"

#include <cstdio>
#include <cstring>

namespace ck2net_internal {

void* __cdecl CurrentBodyContextThunk() {
#if defined(CK2NET_TEST_SEAMS)
    if (g_characterContextOverride != nullptr) return g_characterContextOverride;
#endif
    const Ck2NetClauseAttribution* attribution = Ck2NetClause_Current();
    return attribution != nullptr ? attribution->context : nullptr;
}

void* __cdecl ContextCharacterThunk(int slot) {
    void* context = CurrentBodyContextThunk();
    if (context == nullptr) return nullptr;
    if (slot < ck2net::kContextSlotRoot || slot > ck2net::kContextSlotPrev) return nullptr;
    return Ck2NetClause_ContextCharacter(context, slot);
}

bool BuildCharacterEngine() {
    std::uintptr_t ageEvaluate = 0;
    std::uintptr_t wealthTrigger = 0;
    std::uintptr_t wealthEffect = 0;
    std::uintptr_t pietyTrigger = 0;
    std::uintptr_t prestigeTrigger = 0;
    std::uintptr_t landedTrigger = 0;
    std::uintptr_t inCommand = 0;
    std::uintptr_t societyById = 0;
    std::uintptr_t societyMember = 0;
    std::uintptr_t societyMemberAt = 0;
    std::uintptr_t tokenNameArray = 0;
    std::uintptr_t tokenNameMax = 0;
    std::uintptr_t provinceCulture = 0;
    std::uintptr_t provinceReligion = 0;
    std::uintptr_t characterSetCulture = 0;
    std::uintptr_t characterSetReligion = 0;
    std::uintptr_t realmCulture = 0;
    std::uintptr_t abdicateEffect = 0;
    std::uintptr_t banishEffect = 0;
    std::uintptr_t hasTraitTrigger = 0;
    std::uintptr_t addTraitEffect = 0;
    std::uintptr_t idLookup = 0;
    std::uintptr_t primaryTitle = 0;
    std::uintptr_t resolveNamed = 0;
    std::uintptr_t traitInsert = 0;
    std::uintptr_t traitErase = 0;
    std::uintptr_t addWealth = 0;
    std::uintptr_t opinion = 0;
    std::uintptr_t variableStore = 0;
    std::uintptr_t variableFind = 0;
    std::uintptr_t variableSet = 0;
    std::uintptr_t flagProbe = 0;
    std::uintptr_t flagProbeBody = 0;
    std::uintptr_t flagIntern = 0;
    std::uintptr_t flagSet = 0;
    std::uintptr_t flagClear = 0;
    std::uintptr_t numOfTitles = 0;
    std::uintptr_t anyVassal = 0;
    std::uintptr_t anyChild = 0;
    std::uintptr_t anyCourtier = 0;
    std::uintptr_t learningTrigger = 0;
    std::uintptr_t martialTrigger = 0;
    std::uintptr_t diplomacyTrigger = 0;
    std::uintptr_t stewardshipTrigger = 0;
    std::uintptr_t intrigueTrigger = 0;
    std::uintptr_t tierTrigger = 0;
    std::uintptr_t hasLawTrigger = 0;
    std::uintptr_t lawMapFind = 0;
    std::uintptr_t lawManager = 0;
    std::uintptr_t religionRegistry = 0;
    std::uintptr_t religionFind = 0;
    std::uintptr_t religionGroupFind = 0;
    std::uintptr_t religionOfCharacter = 0;
    std::uintptr_t religionTrigger = 0;
    std::uintptr_t religionGroupTrigger = 0;
    std::uintptr_t religionOrdinalReader = 0;
    std::uintptr_t religionLoader = 0;
    std::uintptr_t cultureRegistry = 0;
    std::uintptr_t cultureFind = 0;
    std::uintptr_t cultureGroupFind = 0;
    std::uintptr_t cultureTrigger = 0;
    std::uintptr_t cultureCtor = 0;
    std::uintptr_t emptyTitleCell = 0;
    std::uintptr_t titlePoolCell = 0;
    std::uintptr_t worldPointerCell = 0;
    std::uintptr_t opinionAdd = 0;
    std::uintptr_t addMonths = 0;
    std::uintptr_t relationAddFriend = 0;
    std::uintptr_t relationAddRival = 0;
    std::uintptr_t relationAddLover = 0;
    std::uintptr_t saveLoad = 0;
    std::uintptr_t savePostLoad = 0;
    std::uintptr_t saveApplyPlayers = 0;
    std::uintptr_t saveReassignControllers = 0;
    std::uintptr_t saveClearControllers = 0;
    std::uintptr_t saveAiStart = 0;
    std::uintptr_t objectResolve = 0;
    std::uintptr_t controllerCommandAlloc = 0;
    std::uintptr_t controllerCommandBuild = 0;
    std::uintptr_t controllerCommandExecute = 0;
    std::uintptr_t humanRecordFind = 0;
    std::uintptr_t humanRecordCtor = 0;
    std::uintptr_t humanRecordBind = 0;
    std::uintptr_t humanRecordAdd = 0;
    std::uintptr_t humanRecordLocal = 0;
    std::uintptr_t saveSetController = 0;
    std::uintptr_t launcherPlay = 0;
    std::uintptr_t sessionAllocate = 0;
    std::uintptr_t sessionCreate = 0;
    std::uintptr_t sessionInstall = 0;
    std::uintptr_t sessionFree = 0;
    std::uintptr_t randomStateSeed = 0;
    std::uintptr_t consolePlay = 0;
    std::uintptr_t consoleExecute = 0;

    const bool haveAgeEvaluate =
        ResolveId(kIdWitnessAgeEvaluate, "the age trigger body (IsValid, GetAge)", ageEvaluate);
    const bool haveWealthTrigger =
        ResolveId(kIdWitnessWealthTrigger, "the wealth trigger body (GetWealth)", wealthTrigger);
    const bool haveWealthEffect =
        ResolveId(kIdWitnessWealthEffect, "the wealth effect body (SetWealth)", wealthEffect);
    const bool havePietyTrigger =
        ResolveId(kIdWitnessPietyTrigger, "the piety trigger body (GetPiety)", pietyTrigger);
    const bool havePrestigeTrigger = ResolveId(kIdWitnessPrestigeTrigger,
                                               "the prestige trigger body (GetPrestige)",
                                               prestigeTrigger);
    const bool haveLandedTrigger =
        ResolveId(kIdWitnessLandedTrigger, "the is_landed trigger body (IsLanded)", landedTrigger);
    const bool haveInCommand =
        ResolveId(kIdCharacterInCommand, "the engine's in_command test (InCommand)", inCommand);
    const bool haveSocietyById =
        ResolveId(kIdSocietyById, "the society pool's id lookup (SocietyMemberOf)", societyById);
    const bool haveSocietyMember = ResolveId(
        kIdSocietyMember, "the society member-list test (SocietyRank)", societyMember);
    const bool haveSocietyMemberAt = ResolveId(
        kIdSocietyMemberAt, "the society member-list record (SocietyRank)", societyMemberAt);
    const bool haveTokenNameArray = ResolveId(
        kIdTokenNameArray, "the token id -> name array (SocietyMemberOf)", tokenNameArray);
    const bool haveTokenNameMax = ResolveId(
        kIdTokenNameMax, "the highest token id (SocietyMemberOf)", tokenNameMax);
    if (!haveSocietyById || !haveSocietyMember || !haveSocietyMemberAt) {
        Log(1, "a society body did not resolve: SocietyMemberOf, SocietyRank and "
               "SocietyRankIs are not wired");
    }
    if (!haveTokenNameArray || !haveTokenNameMax) {
        Log(1, "the token name array did not resolve: SocietyMemberOf cannot compare a name and "
               "SocietyRankIs is not wired");
    }
    const bool haveProvinceCulture = ResolveId(
        kIdProvinceCulture, "the province culture getter (Province.Culture)", provinceCulture);
    const bool haveProvinceReligion = ResolveId(
        kIdProvinceReligion, "the province religion getter (Province.Religion)", provinceReligion);
    const bool haveCharacterSetCulture = ResolveId(
        kIdCharacterSetCulture, "the character culture setter (Character.SetCulture)",
        characterSetCulture);
    const bool haveCharacterSetReligion = ResolveId(
        kIdCharacterSetReligion, "the character religion setter (Character.SetReligion)",
        characterSetReligion);
    const bool haveRealmCulture = ResolveId(
        kIdRealmCulture, "the culture effect's realm title-name refresh (Character.SetCulture)",
        realmCulture);
    if (!haveProvinceCulture || !haveProvinceReligion) {
        Log(1, "a province culture/religion getter did not resolve: Province.Culture, "
               "Province.Religion and the two Same*As reads are not wired");
    }
    if (!haveCharacterSetCulture || !haveRealmCulture) {
        Log(1, "the culture setter or its realm title-name refresh did not resolve: "
               "Character.SetCulture writes nothing");
    }
    if (!haveCharacterSetReligion) {
        Log(1, "the religion setter did not resolve: Character.SetReligion writes nothing");
    }
    const bool haveAbdicateEffect = ResolveId(
        kIdWitnessAbdicateEffect, "the abdicate effect body (Character.Abdicate)", abdicateEffect);
    const bool haveBanishEffect = ResolveId(
        kIdWitnessBanishEffect, "the banish effect body (Character.Banish)", banishEffect);
    if (!haveAbdicateEffect) {
        Log(1, "the abdicate effect body did not resolve: Character.Abdicate writes nothing");
    }
    if (!haveBanishEffect) {
        Log(1, "the banish effect body did not resolve: Character.Banish writes nothing");
    }
    const bool haveHasTraitTrigger = ResolveId(kIdWitnessHasTraitTrigger,
                                               "the has_trait trigger body (HasTrait)",
                                               hasTraitTrigger);
    const bool haveAddTraitEffect = ResolveId(kIdWitnessAddTraitEffect,
                                              "the add_trait effect body (AddTrait)", addTraitEffect);
    const bool haveIdLookup =
        ResolveId(kIdWitnessIdLookup, "the by-id character lookup (GetId)", idLookup);
    const bool havePrimaryTitle = ResolveId(kIdCharacterPrimaryTitle,
                                            "a character's primary landed title (IsLanded)",
                                            primaryTitle);
    const bool haveResolveNamed =
        ResolveId(kIdCharacterResolveNamed, "the named-object resolver (HasTrait, AddTrait)",
                  resolveNamed);
    const bool haveTraitInsert =
        ResolveId(kIdTraitInsert, "the engine's trait insert (AddTrait)", traitInsert);
    const bool haveTraitErase =
        ResolveId(kIdTraitErase, "the engine's trait erase (RemoveTrait)", traitErase);
    const bool haveAddWealth =
        ResolveId(kIdCharacterAddWealth, "the engine's income mutation (SetWealth)", addWealth);
    const bool haveOpinion =
        ResolveId(kIdCharacterOpinion, "the engine's opinion body (OpinionOf)", opinion);
    const bool haveVariableStore =
        ResolveId(kIdVariableStoreResolver, "the variable store resolver (Has/Get/Add/Set)",
                  variableStore);
    const bool haveVariableFind =
        ResolveId(kIdVariableFind, "the variable store lookup (Has/Get)", variableFind);
    const bool haveVariableSet =
        ResolveId(kIdVariableSet, "the variable store setter (Add/Set)", variableSet);
    const bool haveFlagProbe =
        ResolveId(kIdFlagProbe, "the flag probe wrapper (HasFlag, ClearFlag)", flagProbe);
    const bool haveFlagProbeBody =
        ResolveId(kIdFlagProbeBody, "the flag probe body (HasFlag, ClearFlag)", flagProbeBody);
    const bool haveFlagIntern =
        ResolveId(kIdFlagIntern, "the flag intern (SetFlag)", flagIntern);
    const bool haveFlagSet =
        ResolveId(kIdFlagSet, "the flag store setter (SetFlag)", flagSet);
    const bool haveFlagClear =
        ResolveId(kIdFlagClear, "the flag store clearer (ClearFlag)", flagClear);
    const bool haveNumOfTitles =
        ResolveId(kIdWitnessNumOfTitles, "the num_of_titles body (containers: Titles)",
                  numOfTitles);
    const bool haveAnyVassal =
        ResolveId(kIdWitnessAnyVassal, "the any_vassal body (containers: Vassals)", anyVassal);
    const bool haveAnyChild =
        ResolveId(kIdWitnessAnyChild, "the any_child body (containers: Children)", anyChild);
    const bool haveAnyCourtier = ResolveId(kIdWitnessAnyCourtier,
                                           "the any_courtier body (containers: Courtiers)",
                                           anyCourtier);
    std::uintptr_t anySibling = 0;
    std::uintptr_t anyDynastyMember = 0;
    std::uintptr_t anyRealmCharacter = 0;
    std::uintptr_t anyCourtierOrVassal = 0;
    const bool haveAnySibling =
        ResolveId(kIdWitnessAnySibling, "the any_sibling body (containers: Siblings)", anySibling);
    const bool haveAnyDynastyMember = ResolveId(kIdWitnessAnyDynastyMember,
                                                "the any_dynasty_member body (containers: "
                                                "DynastyMembers)",
                                                anyDynastyMember);
    const bool haveAnyRealmCharacter = ResolveId(kIdWitnessAnyRealmCharacter,
                                                 "the any_realm_character body (containers: "
                                                 "RealmCharacters)",
                                                 anyRealmCharacter);
    const bool haveAnyCourtierOrVassal = ResolveId(kIdWitnessAnyCourtierOrVassal,
                                                   "the any_courtier_or_vassal body (containers: "
                                                   "CourtiersOrVassals)",
                                                   anyCourtierOrVassal);
    std::uintptr_t marriedTrigger = 0;
    std::uintptr_t sameSexTrigger = 0;
    std::uintptr_t oppositeSexTrigger = 0;
    const bool haveMarriedTrigger =
        ResolveId(kIdWitnessMarriedTrigger, "the is_married trigger body (IsMarried)",
                  marriedTrigger);
    const bool haveSameSexTrigger =
        ResolveId(kIdWitnessSameSexTrigger, "the same_sex trigger body (SameSex)",
                  sameSexTrigger);
    const bool haveOppositeSexTrigger = ResolveId(kIdWitnessOppositeSexTrigger,
                                                  "the is_opposite_sex trigger body "
                                                  "(IsOppositeSex)",
                                                  oppositeSexTrigger);
    std::uintptr_t aiEvaluate = 0;
    const bool haveAiEvaluate =
        ResolveId(kIdAiEvaluate, "the ai clause's Evaluate (IsAi)", aiEvaluate);
    const bool haveLearningTrigger = ResolveId(kIdWitnessLearningTrigger,
                                              "the learning trigger body (GetLearning)",
                                              learningTrigger);
    const bool haveMartialTrigger = ResolveId(kIdWitnessMartialTrigger,
                                             "the martial trigger body (GetMartial)",
                                             martialTrigger);
    const bool haveDiplomacyTrigger = ResolveId(kIdWitnessDiplomacyTrigger,
                                                "the diplomacy trigger body (GetDiplomacy)",
                                                diplomacyTrigger);
    const bool haveStewardshipTrigger = ResolveId(kIdWitnessStewardshipTrigger,
                                                  "the stewardship trigger body (GetStewardship)",
                                                  stewardshipTrigger);
    const bool haveIntrigueTrigger = ResolveId(kIdWitnessIntrigueTrigger,
                                               "the intrigue trigger body (GetIntrigue)",
                                               intrigueTrigger);
    const bool haveTierTrigger =
        ResolveId(kIdWitnessTierTrigger, "the tier trigger body (GetTier)", tierTrigger);
    const bool haveHasLawTrigger =
        ResolveId(kIdWitnessHasLawTrigger, "the has_law trigger body (HasLaw)", hasLawTrigger);
    const bool haveLawMapFind =
        ResolveId(kIdLawMapFind, "the law registry map finder (HasLaw)", lawMapFind);
    std::uintptr_t traitRegistry = 0;
    if (g_traitRegistryOverride != nullptr) {
        traitRegistry = reinterpret_cast<std::uintptr_t>(g_traitRegistryOverride);
    } else if (haveLearningTrigger) {
        HMODULE main = GetModuleHandleW(nullptr);
        const std::uintptr_t base = reinterpret_cast<std::uintptr_t>(main);
        if (main != nullptr && learningTrigger == base + ck2net::kLearningBodyRva) {
            traitRegistry = base + ck2net::kTraitRegistryRva;
        } else {
            Log(2, "the learning body is not at main+0x%llx, so the main module is not the "
                   "pinned image - the attribute entries keep their fail-closed stub",
                static_cast<unsigned long long>(ck2net::kLearningBodyRva));
        }
    }
    const bool haveLawManager =
        ResolveId(kIdDecisionManager, "the manager whose law map is at +0x218 (HasLaw)",
                  lawManager);
    std::uintptr_t buildingRegistry = 0;
    std::uintptr_t holdingAddBuilding = 0;
    std::uintptr_t holdingRemoveBuilding = 0;
    std::uintptr_t characterImprison = 0;
    std::uintptr_t wealthRemove = 0;
    const bool haveWealthRemove = ResolveId(4970, "the wealth removal (scaled_wealth)",
                                            wealthRemove);
    const bool haveHoldingAdd =
        ResolveId(kIdHoldingAddBuilding, "the holding's add_building writer", holdingAddBuilding);
    const bool haveHoldingRemove = ResolveId(kIdHoldingRemoveBuilding,
                                             "the holding's remove_building writer",
                                             holdingRemoveBuilding);
    const bool haveImprison =
        ResolveId(kIdCharacterImprison, "the prison action (imprison)", characterImprison);
    const bool haveBuildingRegistry =
        ResolveId(kIdBuildingRegistry, "the building registry (Title.HasBuilding)",
                  buildingRegistry);
    if (!haveBuildingRegistry) {
        Log(1, "the building registry did not resolve: Title.HasBuilding answers false for "
               "every name - has_building in a decision's potential lists nothing");
    }
    const bool haveReligionRegistry =
        ResolveId(kIdReligionRegistry, "the religion registry (ReligionOf, ReligionNamed)",
                  religionRegistry);
    const bool haveReligionFind =
        ResolveId(kIdReligionFind, "the religion registry's religion finder (ReligionNamed)",
                  religionFind);
    const bool haveReligionGroupFind =
        ResolveId(kIdReligionGroupFind, "the religion registry's group finder (ReligionNamed)",
                  religionGroupFind);
    const bool haveReligionOfCharacter =
        ResolveId(kIdReligionOfCharacter, "the religion-of-kind accessor (ReligionOf, "
                                          "SecretReligion, TrueReligion)",
                  religionOfCharacter);
    const bool haveReligionTrigger = ResolveId(kIdWitnessReligionTrigger,
                                               "the religion trigger body (ReligionOf)",
                                               religionTrigger);
    const bool haveReligionGroupTrigger = ResolveId(kIdWitnessReligionGroupTrigger,
                                                    "the religion_group trigger body "
                                                    "(ReligionGroup, HasReligionGroup)",
                                                    religionGroupTrigger);
    const bool haveReligionOrdinalReader =
        ResolveId(kIdReligionOrdinalReader, "the ordinal reader (ReligionOf's id)",
                  religionOrdinalReader);
    const bool haveReligionLoader =
        ResolveId(kIdReligionLoader, "the religion loader (the name ReligionName reads)",
                  religionLoader);
    std::uintptr_t dlcPresent = 0;
    std::uintptr_t tokenId = 0;
    std::uintptr_t gameRuleSelected = 0;
    const bool haveDlcPresent =
        ResolveId(kIdDlcPresent, "the DLC list test (HasDlc)", dlcPresent);
    const bool haveTokenId =
        ResolveId(kIdTokenId, "the script token table lookup (HasGameRule)", tokenId);
    const bool haveGameRuleSelected =
        ResolveId(kIdGameRuleSelected, "the selected game-rule option (HasGameRule)",
                  gameRuleSelected);
    const bool haveCultureRegistry =
        ResolveId(kIdCultureRegistry, "the culture registry (CultureOf, CultureNamed)",
                  cultureRegistry);
    const bool haveCultureFind =
        ResolveId(kIdCultureFind, "the culture registry's name finder (CultureNamed)",
                  cultureFind);
    const bool haveCultureGroupFind =
        ResolveId(kIdCultureGroupFind, "the culture registry's group finder (ReligionNamed "
                                       "kind 2, the culture group name path)",
                  cultureGroupFind);
    const bool haveCultureTrigger =
        ResolveId(kIdWitnessCultureTrigger, "the culture trigger body (CultureOf)",
                  cultureTrigger);
    const bool haveCultureCtor =
        ResolveId(kIdWitnessCultureCtor, "the culture ctor (CultureName's +0xc0)",
                  cultureCtor);
    const bool haveEmptyTitleCell = ResolveId(
        kIdEmptyTitleCell, "the empty-title cell (Title.Name's no-title test)",
        emptyTitleCell);
    const bool haveTitlePoolCell =
        ResolveId(kIdTitlePoolCell, "the title pool (Title.Get, Title.Name, Title.Id)",
                  titlePoolCell);
    const bool haveWorldPointer =
        ResolveId(kIdWorldPointerCell, "the world pointer (Province.IsValid, World)", worldPointerCell);
    std::uintptr_t idlerPointerCell = 0;
    const bool haveGameSessionIdler = ResolveId(
        kIdGameSessionIdler, "the session idler cell (GameStatus)", idlerPointerCell);
    if (!haveGameSessionIdler) {
        Log(1, "the session idler cell did not resolve: GET /game/status reports phase unknown");
    }
    const bool haveSaveLoad =
        ResolveId(kIdSaveLoad, "the local save loader (POST /game/load)", saveLoad);
    const bool haveSavePostLoad =
        ResolveId(kIdSavePostLoad, "the save post-load pass (POST /game/load)", savePostLoad);
    const bool haveSaveApplyPlayers =
        ResolveId(kIdSaveApplyPlayers, "the save player restore (POST /game/load)",
                  saveApplyPlayers);
    const bool haveSaveReassignControllers =
        ResolveId(kIdSaveReassignControllers, "the save controller pass (POST /game/load)",
                  saveReassignControllers);
    if (!haveSaveLoad || !haveSavePostLoad || !haveSaveApplyPlayers ||
        !haveSaveReassignControllers) {
        Log(1, "a save load entry did not resolve: POST /game/load answers 503");
    }
    const bool haveSaveClearControllers =
        ResolveId(kIdSaveClearControllers, "the save controller reset (POST /game/load)",
                  saveClearControllers);
    const bool haveSaveAiStart =
        ResolveId(kIdSaveAiStart, "the save AI control rebuild (POST /game/load)", saveAiStart);
    const bool haveObjectResolve =
        ResolveId(kIdObjectResolve, "the save player object lookup (POST /game/load)",
                  objectResolve);
    const bool haveControllerCommandAlloc =
        ResolveId(kIdSessionAllocate, "the set_controller command allocation (POST /game/load)",
                  controllerCommandAlloc);
    const bool haveControllerCommandBuild =
        ResolveId(kIdControllerCommandBuild, "the set_controller command builder (POST /game/load)",
                  controllerCommandBuild);
    const bool haveControllerCommandExecute =
        ResolveId(kIdControllerCommandExecute,
                  "the set_controller command execute body (POST /game/load)",
                  controllerCommandExecute);
    const bool haveHumanRecordFind =
        ResolveId(kIdHumanRecordFind, "the local human record lookup (POST /game/load)",
                  humanRecordFind);
    const bool haveHumanRecordCtor =
        ResolveId(kIdHumanRecordCtor, "the human record constructor (POST /game/load)",
                  humanRecordCtor);
    const bool haveHumanRecordBind =
        ResolveId(kIdHumanRecordBind, "the human record character bind (POST /game/load)",
                  humanRecordBind);
    const bool haveHumanRecordAdd =
        ResolveId(kIdHumanRecordAdd, "the human record list add (POST /game/load)",
                  humanRecordAdd);
    const bool haveHumanRecordLocal =
        ResolveId(kIdHumanRecordLocal, "the local human record read (POST /game/load)",
                  humanRecordLocal);
    const bool haveSaveSetController =
        ResolveId(kIdSaveSetController, "the set-controller write (POST /game/load)",
                  saveSetController);
    if (!haveSaveClearControllers || !haveSaveAiStart || !haveObjectResolve ||
        !haveControllerCommandAlloc || !haveControllerCommandBuild ||
        !haveControllerCommandExecute) {
        Log(1, "a save player restore entry did not resolve: POST /game/load answers 503");
    }
    if (!haveHumanRecordFind || !haveHumanRecordCtor || !haveHumanRecordBind ||
        !haveHumanRecordAdd || !haveHumanRecordLocal || !haveSaveSetController) {
        Log(1, "a saved-player mainMenu restore entry did not resolve: POST /game/load keeps the "
               "set_controller command only");
    }
    // The main-menu frontend vtable is a pinned-image constant: resolve it only when the loader
    // entry sits at its known RVA, the guard the other pinned cells use.
    std::uintptr_t frontendVtable = 0;
    if (haveSaveLoad) {
        HMODULE main = GetModuleHandleW(nullptr);
        const std::uintptr_t base = reinterpret_cast<std::uintptr_t>(main);
        if (main != nullptr && saveLoad == base + ck2net::kSaveLoadBodyRva) {
            frontendVtable = base + ck2net::kFrontendVtableRva;
        } else {
            Log(2, "the save loader is not at main+0x%llx, so the main module is not the pinned "
                   "image - POST /game/load from mainMenu cannot arm the frontend launch",
                static_cast<unsigned long long>(ck2net::kSaveLoadBodyRva));
        }
    }
    const bool haveSessionAllocate =
        ResolveId(kIdSessionAllocate, "the launch session allocation (POST /game/load)",
                  sessionAllocate);
    const bool haveSessionCreate =
        ResolveId(kIdSessionCreate, "the launch session ctor (POST /game/load)", sessionCreate);
    const bool haveSessionInstall =
        ResolveId(kIdSessionInstall, "the launch session installer (POST /game/load)",
                  sessionInstall);
    const bool haveSessionFree =
        ResolveId(kIdSessionFree, "the launch session free (POST /game/load)", sessionFree);
    if (!haveSessionAllocate || !haveSessionCreate || !haveSessionInstall || !haveSessionFree) {
        Log(1, "a launch session entry did not resolve: POST /game/load from mainMenu answers "
               "202 launch unavailable");
    }
    const bool haveLauncherPlay =
        ResolveId(kIdLauncherPlay, "the launcher Play handler (POST /game/launch)", launcherPlay);
    if (!haveLauncherPlay) {
        Log(1, "the launcher Play handler did not resolve: POST /game/launch answers 503");
    }
    // POST /game/quit pushes the engine's own SDL_QUIT event through SDL2.dll's SDL_PushEvent;
    // the export is resolved lazily on the game thread at the first arm (ResolveSdlPushEvent in
    // ck2net_character.cpp) so the plugin does not load SDL2.dll before the game does.
    std::uintptr_t returnToMenu = 0;
    const bool haveReturnToMenu = ResolveId(
        kIdReturnToMenu, "the engine quit-to-menu action (POST /game/return-to-menu)",
        returnToMenu);
    if (!haveReturnToMenu) {
        Log(1, "the engine quit-to-menu action did not resolve: POST /game/return-to-menu answers "
               "503");
    }
    const bool haveRandomStateSeed =
        ResolveId(kIdRandomStateSeedApply, "the RNG-state command body (POST /game/load)",
                  randomStateSeed);
    if (!haveRandomStateSeed) {
        Log(1, "the RNG-state seed entry did not resolve: POST /game/load from mainMenu cannot "
               "seed the engine random state");
    }
    const bool haveConsolePlay =
        ResolveId(kIdConsolePlayCommand,
                  "the console play command (POST /game/character/{id}/play)", consolePlay);
    if (!haveConsolePlay) {
        Log(1, "the console play command did not resolve: POST /game/character/{id}/play answers "
               "503");
    }
    const bool haveConsoleExecute =
        ResolveId(kIdConsoleExecute, "the console command executor (POST /game/console)",
                  consoleExecute);
    if (!haveConsoleExecute) {
        Log(1, "the console command executor did not resolve: POST /game/console answers 503");
    }
    const bool haveOpinionAdd =
        ResolveId(kIdOpinionAdd, "the opinion-modifier add (AddOpinion)", opinionAdd);
    std::uintptr_t relationTypeFind = 0;
    ResolveId(kIdActionLookup, "the name -> modifier type map finder (AddOpinion)", relationTypeFind);
    const bool haveAddMonths =
        ResolveId(kIdAddMonths, "the calendar-month add (AddOpinion years/months)", addMonths);
    const bool haveRelationAddFriend =
        ResolveId(kIdRelationAddFriend, "the friendship writer (AddFriend)", relationAddFriend);
    const bool haveRelationAddRival =
        ResolveId(kIdRelationAddRival, "the rivalry writer (AddRival)", relationAddRival);
    const bool haveRelationAddLover =
        ResolveId(kIdRelationAddLover, "the lover relation writer (AddLover)", relationAddLover);
    std::uintptr_t betroth = 0;
    std::uintptr_t divorce = 0;
    std::uintptr_t characterPlot = 0;
    std::uintptr_t revealPlot = 0;
    std::uintptr_t fertilitySet = 0;
    std::uintptr_t nicknameSet = 0;
    std::uintptr_t provinceModifierAdd = 0;
    std::uintptr_t provinceModifierRemove = 0;
    const bool haveBetroth =
        ResolveId(kIdBetroth, "the mutual betrothal writer (AddBetrothal)", betroth);
    const bool haveDivorce =
        ResolveId(kIdDivorce, "the divorce pre-step (AddBetrothal)", divorce);
    const bool haveCharacterPlot =
        ResolveId(kIdCharacterPlot, "the plot getter (RevealPlot)", characterPlot);
    const bool haveRevealPlot =
        ResolveId(kIdRevealPlot, "the plot reveal body (RevealPlot)", revealPlot);
    const bool haveFertilitySet = ResolveId(kIdFertilitySet,
                                            "the fertility setter (AddFertility)", fertilitySet);
    if (!haveFertilitySet) {
        Log(1, "the fertility setter did not resolve: AddFertility writes nothing");
    }
    const bool haveNicknameSet =
        ResolveId(kIdNicknameSet, "the nickname writer (GiveNickname)", nicknameSet);
    if (!haveNicknameSet) {
        Log(1, "the nickname writer did not resolve: GiveNickname writes nothing");
    }
    const bool haveProvinceModifierAdd = ResolveId(
        kIdProvinceModifierAdd, "the province modifier add (AddProvinceModifier)",
        provinceModifierAdd);
    const bool haveProvinceModifierRemove = ResolveId(
        kIdProvinceModifierRemove, "the province modifier remove (RemoveProvinceModifier)",
        provinceModifierRemove);
    if (!haveProvinceModifierAdd || !haveProvinceModifierRemove) {
        Log(1, "a province modifier body did not resolve: Add/RemoveProvinceModifier write "
               "nothing");
    }
    // create_character: the one creator call and the writers the execute body applies after it.
    std::uintptr_t createCharacter = 0;
    std::uintptr_t stringAssign = 0;
    std::uintptr_t dynastySet = 0;
    std::uintptr_t characterFinalise = 0;
    std::uintptr_t dnaInsert = 0;
    std::uintptr_t dnaMove = 0;
    std::uintptr_t vectorFree = 0;
    const bool haveCreateCharacter =
        ResolveId(kIdCreateCharacter, "the engine character creator (CreateCharacter)",
                  createCharacter);
    const bool haveStringAssign =
        ResolveId(kIdStringAssign, "std::string::assign (CreateCharacter's name)", stringAssign);
    const bool haveDynastySet =
        ResolveId(kIdDynastySet, "the dynasty writer (CreateCharacter)", dynastySet);
    const bool haveCharacterFinalise = ResolveId(
        kIdCharacterFinalise, "the post-create finalise (CreateCharacter)", characterFinalise);
    const bool haveDnaInsert =
        ResolveId(kIdDnaInsert, "the dna byte-vector insert (CreateCharacter)", dnaInsert);
    const bool haveDnaMove =
        ResolveId(kIdDnaMove, "the dna vector move (CreateCharacter)", dnaMove);
    const bool haveVectorFree =
        ResolveId(kIdVectorFree, "the vector buffer free (CreateCharacter's dna)", vectorFree);
    if (!haveCreateCharacter || !haveStringAssign || !haveDynastySet || !haveCharacterFinalise) {
        Log(1, "the character creator, its name or dynasty writer, or the finalise did not "
               "resolve: CreateCharacter refuses");
    }
    if (!haveDnaInsert || !haveDnaMove || !haveVectorFree) {
        Log(1, "a dna vector body did not resolve: CreateCharacter's dna field is dropped");
    }
    // The dynasty hash and NO_DYNASTY cells are reached from the pinned image only, the same guard
    // the opinion and is_alive cells use: the creator id proves the image is the pinned one.
    std::uintptr_t dynastyRegistryCell = 0;
    std::uintptr_t noDynastyCell = 0;
    if (haveCreateCharacter) {
        HMODULE main = GetModuleHandleW(nullptr);
        const std::uintptr_t base = reinterpret_cast<std::uintptr_t>(main);
        if (main != nullptr && createCharacter == base + ck2net::kCreateCharacterRva) {
            dynastyRegistryCell = base + ck2net::kDynastyRegistryCellRva;
            noDynastyCell = base + ck2net::kNoDynastyCellRva;
        } else {
            Log(2, "the creator is not at main+0x%llx, so the main module is not the pinned "
                   "image - CreateCharacter refuses, its dynasty cells are unproven",
                static_cast<unsigned long long>(ck2net::kCreateCharacterRva));
        }
    }
    if (!haveBetroth) {
        Log(1, "the mutual betrothal writer did not resolve: AddBetrothal writes nothing");
    }
    if (!haveDivorce) {
        Log(1, "the divorce pre-step did not resolve: AddBetrothal refuses a side with a spouse");
    }
    if (!haveCharacterPlot || !haveRevealPlot) {
        Log(1, "the plot getter or reveal body did not resolve: RevealPlot writes nothing");
    }
    if (!haveAddMonths) {
        Log(1, "the calendar-month add did not resolve: AddOpinion's months argument refuses");
    }
    if (!haveRelationAddFriend || !haveRelationAddRival || !haveRelationAddLover) {
        Log(1, "a relation writer did not resolve: the matching AddFriend/AddRival/AddLover call "
               "refuses");
    }
    std::uintptr_t pairFriend = 0;
    std::uintptr_t pairRival = 0;
    std::uintptr_t characterLocation = 0;
    std::uintptr_t currentDate = 0;
    std::uintptr_t powerfulVassal = 0;
    std::uintptr_t familyPalace = 0;
    std::uintptr_t relationKind = 0;
    const bool havePairFriend =
        ResolveId(kIdRelationIsFriend, "the pair friendship test (IsFriend)", pairFriend);
    const bool havePairRival =
        ResolveId(kIdRelationIsRival, "the pair rivalry test (IsRival)", pairRival);
    const bool haveCharacterLocation =
        ResolveId(kIdCharacterLocation, "the at_location resolver (IsAtLocation)",
                  characterLocation);
    const bool haveCurrentDate =
        ResolveId(kIdCurrentDate, "the current-date accessor (IsAlive)", currentDate);
    const bool havePowerfulVassal =
        ResolveId(kIdPowerfulVassal, "the is_powerful_vassal body", powerfulVassal);
    const bool haveFamilyPalace =
        ResolveId(kIdFamilyPalace, "the family-palace nav body (IsPatrician)", familyPalace);
    const bool haveRelationKind =
        ResolveId(kIdRelationKind, "the relation-kind body (IsCloseRelative)", relationKind);
    if (!havePairFriend || !havePairRival) {
        Log(1, "a pair relation test did not resolve: the matching IsFriend/IsRival call answers "
               "false");
    }
    if (!haveCharacterLocation) {
        Log(1, "the at_location resolver did not resolve: IsAtLocation answers false");
    }
    if (!haveCurrentDate) {
        Log(1, "the current-date accessor did not resolve: IsAlive answers false");
    }
    if (!havePowerfulVassal) {
        Log(1, "the is_powerful_vassal body did not resolve: it answers false");
    }
    if (!haveFamilyPalace) {
        Log(1, "the family-palace nav body did not resolve: IsPatrician answers false");
    }
    if (!haveRelationKind) {
        Log(1, "the relation-kind body did not resolve: IsCloseRelative answers false");
    }
    // The title database: the finder id proves the image is the pinned one, then the data cell
    // behind DAT_141667508 is main + its RVA. A harness has no image and sets the cell directly.
    std::uintptr_t minorTitleFind = 0;
    std::uintptr_t titleDatabaseCell = 0;
    const bool haveMinorTitleFind = ResolveId(
        kIdMinorTitleFindName, "the title DB name finder (HasMinorTitle)", minorTitleFind);
    std::uintptr_t minorTitleGrant = 0;
    std::uintptr_t minorTitleRevoke = 0;
    const bool haveMinorTitleGrant = ResolveId(
        kIdMinorTitleGrant, "the minor-title grant writer (minor-title route)", minorTitleGrant);
    const bool haveMinorTitleRevoke = ResolveId(
        kIdMinorTitleRevoke, "the minor-title revoke writer (minor-title route)", minorTitleRevoke);
    if (!haveMinorTitleGrant || !haveMinorTitleRevoke) {
        Log(1, "the minor-title grant or revoke writer did not resolve: POST "
               "/game/character/{id}/minor-title answers 503");
    }
    if (g_titleDatabaseOverride != nullptr) {
        titleDatabaseCell = reinterpret_cast<std::uintptr_t>(g_titleDatabaseOverride);
    } else if (haveMinorTitleFind) {
        HMODULE main = GetModuleHandleW(nullptr);
        const std::uintptr_t base = reinterpret_cast<std::uintptr_t>(main);
        if (main != nullptr &&
            minorTitleFind == base + ck2net::kMinorTitleFinderRva) {
            titleDatabaseCell = base + ck2net::kTitleDatabaseRva;
        } else {
            Log(2, "the title DB finder is not at main+0x%llx, so the main module is not the "
                   "pinned image - HasMinorTitle and HasJobTitle answer false for every name",
                static_cast<unsigned long long>(ck2net::kMinorTitleFinderRva));
        }
    }
    if (!haveMinorTitleFind) {
        Log(1, "the title DB name finder did not resolve: HasMinorTitle and HasJobTitle answer "
               "false for every name");
    }
    std::uintptr_t plotManager = 0;
    const bool havePlotManager =
        ResolveId(kIdPlotManager, "the plot manager (HasPlot)", plotManager);
    if (!havePlotManager) {
        Log(1, "the plot manager did not resolve: HasPlot answers false for every name");
    }
    // Two cells, both reached from the pinned image only: the default opinion type and the relation
    // manager whose +0x240 is the name -> modifier map.
    std::uintptr_t opinionTypeCell = 0;
    std::uintptr_t relationManagerCell = 0;
    if (haveOpinionAdd) {
        HMODULE main = GetModuleHandleW(nullptr);
        const std::uintptr_t base = reinterpret_cast<std::uintptr_t>(main);
        if (main != nullptr &&
            opinion == base + ck2net::kOpinionBodyRva) {
            opinionTypeCell = base + ck2net::kOpinionDefaultTypeRva;
            relationManagerCell = base + ck2net::kRelationManagerRva;
        } else {
            Log(2, "the opinion body is not at main+0x%llx, so the main module is not the pinned "
                   "image - AddOpinion keeps its fail-closed refusal",
                static_cast<unsigned long long>(ck2net::kOpinionBodyRva));
        }
    }
    std::uintptr_t characterById = 0;
    const bool haveCharacterById =
        ResolveId(kIdCharacterById, "the by-id character lookup (World.ById)", characterById);
    // The is_alive body's reference date is a cell, reached from the pinned image only, the same
    // guard the opinion cells use; the date accessor's own RVA is the witness.
    std::uintptr_t isAliveDateCell = 0;
    if (currentDate != 0) {
        HMODULE main = GetModuleHandleW(nullptr);
        const std::uintptr_t base = reinterpret_cast<std::uintptr_t>(main);
        if (main != nullptr && currentDate == base + ck2net::kCurrentDateRva) {
            isAliveDateCell = base + ck2net::kIsAliveReferenceDateRva;
        } else {
            Log(2, "the current-date accessor is not at main+0x%llx, so the main module is not the "
                   "pinned image - IsAlive runs the window test for every character",
                static_cast<unsigned long long>(ck2net::kCurrentDateRva));
        }
    }
    const bool haveWorldEpoch = InstallWorldEpoch();
    std::uintptr_t titleRecordVtable = 0;
    std::uintptr_t titleCtitleVtable = 0;
    const bool haveTitleRecordClass = ResolveId(
        kIdTitleRecordVtable, "the title pool record's class (Title.Rank/Name/Id)", titleRecordVtable);
    const bool haveTitleCtitleClass = ResolveId(
        kIdTitleCtitleVtable, "the CTitle's class (Title.Rank/Name/Id)", titleCtitleVtable);
    if (!haveTitleRecordClass && !haveTitleCtitleClass) {
        Log(2, "the two title classes did not resolve: the title entries decide a shape by the "
               "pool's own links instead - a CTitle whose +0x3e0 id word is 0xffffffff is not "
               "identifiable that way and is refused");
    }

    // The flag intern table's id -> name vector is a pinned-image cell: the probe body's own
    // address proves the main module is the pinned image first (GET /game/character flags).
    std::uintptr_t flagNameVectorCell = 0;
    if (haveFlagProbeBody) {
        HMODULE main = GetModuleHandleW(nullptr);
        const std::uintptr_t base = reinterpret_cast<std::uintptr_t>(main);
        if (main != nullptr && flagProbeBody == base + ck2net::kFlagProbeBodyRva) {
            flagNameVectorCell = base + ck2net::kFlagNameVectorRva;
        } else {
            Log(2, "the flag probe body is not at main+0x%llx, so the main module is not the "
                   "pinned image - GET /game/character flag names are unavailable (503)",
                static_cast<unsigned long long>(ck2net::kFlagProbeBodyRva));
        }
    }

    // Character artifacts: the registry finder, pool lookup, create/add/remove/free bodies and the
    // four pinned-image pointer cells. The finder at its manifest RVA proves the image; a harness
    // with no image supplies the four cells directly.
    std::uintptr_t artifactLookup = 0;
    std::uintptr_t artifactFind = 0;
    std::uintptr_t artifactCreate = 0;
    std::uintptr_t artifactAdd = 0;
    std::uintptr_t artifactRemove = 0;
    std::uintptr_t artifactFree = 0;
    std::uintptr_t artifactHasScan = 0;
    const bool haveArtifactLookup = ResolveId(
        kIdArtifactLookup, "the artifact pool lookup (HasArtifact, Artifacts)", artifactLookup);
    const bool haveArtifactFind = ResolveId(
        kIdArtifactFinder, "the artifact registry finder (HasArtifact, AddArtifact, DestroyArtifact)",
        artifactFind);
    const bool haveArtifactCreate = ResolveId(
        kIdArtifactCreate, "the artifact create body (AddArtifact)", artifactCreate);
    const bool haveArtifactAdd =
        ResolveId(kIdArtifactAdd, "the artifact add body (AddArtifact)", artifactAdd);
    const bool haveArtifactRemove = ResolveId(
        kIdArtifactRemove, "the artifact remove body (DestroyArtifact)", artifactRemove);
    const bool haveArtifactFree = ResolveId(
        kIdArtifactFree, "the artifact free body (DestroyArtifact)", artifactFree);
    const bool haveArtifactHasScan = ResolveId(
        kIdArtifactHasScan, "the artifact has scan body (HasArtifact)", artifactHasScan);
    std::uintptr_t artifactRegistryCell = 0;
    std::uintptr_t artifactNoDefinitionCell = 0;
    std::uintptr_t artifactPoolCell = 0;
    std::uintptr_t artifactNoObjectCell = 0;
    bool haveArtifactCells = false;
    if (g_artifactRegistryCellOverride != nullptr &&
        g_artifactNoDefinitionCellOverride != nullptr && g_artifactPoolCellOverride != nullptr &&
        g_artifactNoObjectCellOverride != nullptr) {
        artifactRegistryCell =
            reinterpret_cast<std::uintptr_t>(g_artifactRegistryCellOverride);
        artifactNoDefinitionCell =
            reinterpret_cast<std::uintptr_t>(g_artifactNoDefinitionCellOverride);
        artifactPoolCell = reinterpret_cast<std::uintptr_t>(g_artifactPoolCellOverride);
        artifactNoObjectCell = reinterpret_cast<std::uintptr_t>(g_artifactNoObjectCellOverride);
        haveArtifactCells = true;
    } else if (haveArtifactFind) {
        HMODULE main = GetModuleHandleW(nullptr);
        const std::uintptr_t base = reinterpret_cast<std::uintptr_t>(main);
        if (main != nullptr && artifactFind == base + ck2net::kArtifactFinderRva) {
            artifactRegistryCell = base + ck2net::kArtifactRegistryCellRva;
            artifactNoDefinitionCell = base + ck2net::kArtifactNoDefinitionCellRva;
            artifactPoolCell = base + ck2net::kArtifactPoolCellRva;
            artifactNoObjectCell = base + ck2net::kArtifactNoObjectCellRva;
            haveArtifactCells = true;
        } else {
            Log(2, "the artifact finder is not at main+0x%llx, so the main module is not the "
                   "pinned image - the artifact entries stay fail-closed",
                static_cast<unsigned long long>(ck2net::kArtifactFinderRva));
        }
    }
    const bool haveArtifactSurface =
        haveArtifactLookup && haveArtifactFind && haveArtifactCreate && haveArtifactAdd &&
        haveArtifactRemove && haveArtifactFree && haveArtifactHasScan && haveCurrentDate &&
        haveArtifactCells;
    if (!haveArtifactSurface) {
        Log(2, "the artifact entries are not wired: an id, the date accessor or the pinned-image "
               "cells did not resolve - HasArtifact, AddArtifact and DestroyArtifact answer "
               "false, nothing is added or destroyed and Artifacts is empty");
    }

    ck2net::CharacterEngine engine{};
    engine.version = ck2net::kCharacterEngineVersion;
    engine.primaryTitle = reinterpret_cast<void*>(primaryTitle);
    engine.inCommand = reinterpret_cast<void*>(inCommand);
    engine.resolveNamed = reinterpret_cast<void*>(resolveNamed);
    engine.traitInsert = reinterpret_cast<void*>(traitInsert);
    engine.traitErase = reinterpret_cast<void*>(traitErase);
    engine.addWealth = reinterpret_cast<void*>(addWealth);
    engine.opinion = reinterpret_cast<void*>(opinion);
    engine.variableFind = reinterpret_cast<void*>(variableFind);
    engine.variableSet = reinterpret_cast<void*>(variableSet);
    engine.flagProbe = reinterpret_cast<void*>(flagProbe);
    engine.flagIntern = reinterpret_cast<void*>(flagIntern);
    engine.flagSet = reinterpret_cast<void*>(flagSet);
    engine.flagClear = reinterpret_cast<void*>(flagClear);
    engine.lawManager = reinterpret_cast<void*>(lawManager);
    engine.lawMapFind = reinterpret_cast<void*>(lawMapFind);
    engine.traitRegistry = reinterpret_cast<void*>(traitRegistry);
    engine.religionRegistry = reinterpret_cast<void*>(religionRegistry);
    engine.religionFind = reinterpret_cast<void*>(religionFind);
    engine.religionGroupFind = reinterpret_cast<void*>(religionGroupFind);
    engine.cultureRegistry = reinterpret_cast<void*>(cultureRegistry);
    engine.cultureFind = reinterpret_cast<void*>(cultureFind);
    engine.cultureGroupFind = reinterpret_cast<void*>(cultureGroupFind);
    if (!haveCultureGroupFind) {
        Log(1, "the culture group name path is off: the registry's group finder did not resolve "
               "- HasCultureGroup answers false for every name");
    }
    engine.titlePoolCell = reinterpret_cast<void*>(titlePoolCell);
    engine.emptyTitleCell = reinterpret_cast<void*>(emptyTitleCell);
    engine.worldPointerCell = reinterpret_cast<void*>(worldPointerCell);
    engine.idlerPointerCell = reinterpret_cast<void*>(idlerPointerCell);
    engine.saveLoad = reinterpret_cast<void*>(saveLoad);
    engine.savePostLoad = reinterpret_cast<void*>(savePostLoad);
    engine.saveApplyPlayers = reinterpret_cast<void*>(saveApplyPlayers);
    engine.saveReassignControllers = reinterpret_cast<void*>(saveReassignControllers);
    engine.saveClearControllers = reinterpret_cast<void*>(saveClearControllers);
    engine.saveAiStart = reinterpret_cast<void*>(saveAiStart);
    engine.objectResolve = reinterpret_cast<void*>(objectResolve);
    engine.controllerCommandAlloc = reinterpret_cast<void*>(controllerCommandAlloc);
    engine.controllerCommandBuild = reinterpret_cast<void*>(controllerCommandBuild);
    engine.controllerCommandExecute = reinterpret_cast<void*>(controllerCommandExecute);
    engine.humanRecordFind = reinterpret_cast<void*>(humanRecordFind);
    engine.humanRecordCtor = reinterpret_cast<void*>(humanRecordCtor);
    engine.humanRecordBind = reinterpret_cast<void*>(humanRecordBind);
    engine.humanRecordAdd = reinterpret_cast<void*>(humanRecordAdd);
    engine.humanRecordLocal = reinterpret_cast<void*>(humanRecordLocal);
    engine.saveSetController = reinterpret_cast<void*>(saveSetController);
    engine.frontendVtable = reinterpret_cast<void*>(frontendVtable);
    engine.sessionAllocate = reinterpret_cast<void*>(sessionAllocate);
    engine.sessionCreate = reinterpret_cast<void*>(sessionCreate);
    engine.sessionInstall = reinterpret_cast<void*>(sessionInstall);
    engine.sessionFree = reinterpret_cast<void*>(sessionFree);
    engine.randomStateSeed = reinterpret_cast<void*>(randomStateSeed);
    engine.flagNameVectorCell = reinterpret_cast<void*>(flagNameVectorCell);
    engine.consolePlay = reinterpret_cast<void*>(consolePlay);
    engine.consoleExecute = reinterpret_cast<void*>(consoleExecute);
    engine.launcherPlay = reinterpret_cast<void*>(launcherPlay);
    engine.characterById = reinterpret_cast<void*>(characterById);
    engine.currentContext = reinterpret_cast<void*>(&CurrentBodyContextThunk);
    engine.titleRecordVtable = reinterpret_cast<void*>(titleRecordVtable);
    engine.titleCtitleVtable = reinterpret_cast<void*>(titleCtitleVtable);
    engine.buildingRegistry = reinterpret_cast<void*>(buildingRegistry);
    engine.holdingAddBuilding =
        haveHoldingAdd ? reinterpret_cast<void*>(holdingAddBuilding) : nullptr;
    engine.holdingRemoveBuilding =
        haveHoldingRemove ? reinterpret_cast<void*>(holdingRemoveBuilding) : nullptr;
    engine.characterImprison =
        haveImprison ? reinterpret_cast<void*>(characterImprison) : nullptr;
    engine.wealthRemove = haveWealthRemove ? reinterpret_cast<void*>(wealthRemove) : nullptr;
    engine.contextCharacter = reinterpret_cast<void*>(&ContextCharacterThunk);
    engine.opinionAdd = reinterpret_cast<void*>(opinionAdd);
    engine.opinionTypeCell = reinterpret_cast<void*>(opinionTypeCell);
    engine.relationManagerCell = reinterpret_cast<void*>(relationManagerCell);
    engine.relationTypeFind = reinterpret_cast<void*>(relationTypeFind);
    engine.addMonths = reinterpret_cast<void*>(addMonths);
    engine.addFriend = reinterpret_cast<void*>(relationAddFriend);
    engine.addRival = reinterpret_cast<void*>(relationAddRival);
    engine.addLover = reinterpret_cast<void*>(relationAddLover);
    engine.dlcPresent = reinterpret_cast<void*>(dlcPresent);
    engine.tokenId = reinterpret_cast<void*>(tokenId);
    engine.gameRuleSelected = reinterpret_cast<void*>(gameRuleSelected);
    engine.betroth = reinterpret_cast<void*>(betroth);
    engine.divorce = reinterpret_cast<void*>(divorce);
    engine.pairFriend = reinterpret_cast<void*>(pairFriend);
    engine.pairRival = reinterpret_cast<void*>(pairRival);
    engine.currentDate = reinterpret_cast<void*>(currentDate);
    engine.powerfulVassal = reinterpret_cast<void*>(powerfulVassal);
    engine.isAliveDateCell = reinterpret_cast<void*>(isAliveDateCell);
    engine.familyPalace = reinterpret_cast<void*>(familyPalace);
    engine.relationKind = reinterpret_cast<void*>(relationKind);
    engine.characterPlot = reinterpret_cast<void*>(characterPlot);
    engine.revealPlot = reinterpret_cast<void*>(revealPlot);
    engine.minorTitleFind = reinterpret_cast<void*>(minorTitleFind);
    engine.titleDatabaseCell = reinterpret_cast<void*>(titleDatabaseCell);
    engine.minorTitleGrant = reinterpret_cast<void*>(minorTitleGrant);
    engine.minorTitleRevoke = reinterpret_cast<void*>(minorTitleRevoke);
    engine.characterLocation = reinterpret_cast<void*>(characterLocation);
    engine.returnToMenu = reinterpret_cast<void*>(returnToMenu);
    engine.plotManager = reinterpret_cast<void*>(plotManager);
    engine.fertilitySet = reinterpret_cast<void*>(fertilitySet);
    engine.nicknameSet = reinterpret_cast<void*>(nicknameSet);
    engine.provinceModifierAdd = reinterpret_cast<void*>(provinceModifierAdd);
    engine.provinceModifierRemove = reinterpret_cast<void*>(provinceModifierRemove);
    engine.createCharacter = reinterpret_cast<void*>(createCharacter);
    engine.stringAssign = reinterpret_cast<void*>(stringAssign);
    engine.dynastySet = reinterpret_cast<void*>(dynastySet);
    engine.characterFinalise = reinterpret_cast<void*>(characterFinalise);
    engine.dnaInsert = reinterpret_cast<void*>(dnaInsert);
    engine.dnaMove = reinterpret_cast<void*>(dnaMove);
    engine.vectorFree = reinterpret_cast<void*>(vectorFree);
    engine.dynastyRegistryCell = reinterpret_cast<void*>(dynastyRegistryCell);
    engine.noDynastyCell = reinterpret_cast<void*>(noDynastyCell);
    engine.societyById = reinterpret_cast<void*>(societyById);
    engine.societyMember = reinterpret_cast<void*>(societyMember);
    engine.societyMemberAt = reinterpret_cast<void*>(societyMemberAt);
    engine.tokenNameArray = reinterpret_cast<void*>(tokenNameArray);
    engine.tokenNameMax = reinterpret_cast<void*>(tokenNameMax);
    engine.provinceCulture = reinterpret_cast<void*>(provinceCulture);
    engine.provinceReligion = reinterpret_cast<void*>(provinceReligion);
    engine.characterSetCulture = reinterpret_cast<void*>(characterSetCulture);
    engine.characterSetReligion = reinterpret_cast<void*>(characterSetReligion);
    engine.realmCulture = reinterpret_cast<void*>(realmCulture);
    engine.abdicateEffect = reinterpret_cast<void*>(abdicateEffect);
    engine.banishEffect = reinterpret_cast<void*>(banishEffect);
    engine.artifactFind = reinterpret_cast<void*>(artifactFind);
    engine.artifactLookup = reinterpret_cast<void*>(artifactLookup);
    engine.artifactCreate = reinterpret_cast<void*>(artifactCreate);
    engine.artifactHasScan = reinterpret_cast<void*>(artifactHasScan);
    engine.artifactAdd = reinterpret_cast<void*>(artifactAdd);
    engine.artifactRemove = reinterpret_cast<void*>(artifactRemove);
    engine.artifactFree = reinterpret_cast<void*>(artifactFree);
    engine.artifactRegistryCell = reinterpret_cast<void*>(artifactRegistryCell);
    engine.artifactNoDefinitionCell = reinterpret_cast<void*>(artifactNoDefinitionCell);
    engine.artifactPoolCell = reinterpret_cast<void*>(artifactPoolCell);
    engine.artifactNoObjectCell = reinterpret_cast<void*>(artifactNoObjectCell);
    engine.log = &ClauseLog;
    ck2net::Character_Initialize(engine);

    const bool haveReligionSurface =
        haveReligionRegistry && haveReligionFind && haveReligionGroupFind &&
        haveReligionOfCharacter && haveReligionTrigger && haveReligionGroupTrigger &&
        haveReligionOrdinalReader && haveReligionLoader;

    struct Requirement {
        int slot;
        bool wired;
    };
    const Requirement requirements[] = {
        {kSlotIsValid, haveAgeEvaluate},
        {kSlotGetId, haveIdLookup},
        {kSlotAge, haveAgeEvaluate},
        {kSlotWealth, haveWealthTrigger},
        {kSlotSetWealth, haveWealthTrigger && haveWealthEffect && haveAddWealth},
        {kSlotOpinion, haveOpinion},
        {kSlotPiety, havePietyTrigger},
        {kSlotPrestige, havePrestigeTrigger},
        {kSlotLanded, haveLandedTrigger && havePrimaryTitle},
        {kSlotInCommand, haveInCommand},
        {kSlotSocietyMemberOf, haveSocietyById && haveTokenNameArray && haveTokenNameMax},
        {kSlotSocietyRank, haveSocietyById && haveSocietyMember && haveSocietyMemberAt},
        {kSlotSocietyRankIs,
         haveSocietyById && haveSocietyMember && haveSocietyMemberAt && haveTokenNameArray &&
             haveTokenNameMax},
        {kSlotProvinceCulture, haveWorldPointer && haveProvinceCulture},
        {kSlotProvinceReligion, haveWorldPointer && haveProvinceReligion},
        {kSlotSetCulture, haveCharacterSetCulture && haveRealmCulture},
        {kSlotSetReligion, haveCharacterSetReligion},
        {kSlotAbdicate, haveAbdicateEffect},
        {kSlotBanish, haveBanishEffect},
        {kSlotHasTrait, haveHasTraitTrigger && haveResolveNamed},
        {kSlotAddTrait, haveAddTraitEffect && haveResolveNamed && haveTraitInsert},
        {kSlotHasVariable, haveVariableStore && haveVariableFind},
        {kSlotGetVariable, haveVariableStore && haveVariableFind},
        {kSlotAddVariable, haveVariableStore && haveVariableFind && haveVariableSet},
        {kSlotSetVariable, haveVariableStore && haveVariableSet},
        {kSlotHasFlag, haveFlagProbe && haveFlagProbeBody},
        {kSlotSetFlag, haveFlagIntern && haveFlagSet},
        {kSlotClearFlag, haveFlagProbe && haveFlagProbeBody && haveFlagClear},
        {kSlotHasGlobalFlag, haveWorldPointer && haveFlagProbe && haveFlagProbeBody},
        {kSlotSetGlobalFlag, haveWorldPointer && haveFlagIntern && haveFlagSet},
        {kSlotClearGlobalFlag, haveWorldPointer && haveFlagProbe && haveFlagProbeBody &&
                                   haveFlagClear},
        {kSlotFlagDaysLeft, haveFlagProbe && haveFlagProbeBody && haveCurrentDate},
        {kSlotSetTimedFlag, haveFlagIntern && haveFlagSet && haveCurrentDate},
        {kSlotReduceFlagDays, haveFlagProbe && haveFlagProbeBody && haveFlagClear &&
                                  haveCurrentDate},
        {kSlotExtendFlagDays, haveFlagProbe && haveFlagProbeBody && haveCurrentDate},
        {kSlotHasArtifact, haveArtifactSurface},
        {kSlotAddArtifact, haveArtifactSurface},
        {kSlotDestroyArtifact, haveArtifactSurface},
        {kSlotArtifactSet, haveArtifactSurface},
        {kSlotLearning, haveLearningTrigger && traitRegistry != 0},
        {kSlotMartial, haveMartialTrigger && traitRegistry != 0},
        {kSlotDiplomacy, haveDiplomacyTrigger && traitRegistry != 0},
        {kSlotStewardship, haveStewardshipTrigger && traitRegistry != 0},
        {kSlotIntrigue, haveIntrigueTrigger && traitRegistry != 0},
        {kSlotTier, haveTierTrigger},
        {kSlotHasLaw, haveHasLawTrigger && haveLawMapFind && haveLawManager},
        {kSlotTraitSet, haveHasTraitTrigger},
        {kSlotRemoveTrait, haveResolveNamed && haveTraitErase},
        {kSlotTraitNamed, haveHasTraitTrigger && haveResolveNamed},
        {kSlotHasTraitId, haveHasTraitTrigger},
        {kSlotReligionId, haveReligionSurface},
        {kSlotMarried, haveMarriedTrigger},
        {kSlotSameSex, haveSameSexTrigger},
        {kSlotOppositeSex, haveOppositeSexTrigger},
        {kSlotAi, haveAiEvaluate},
        {kSlotHasHeresies, haveReligionSurface},
        {kSlotHasDlc, haveDlcPresent},
        {kSlotHasGameRule, haveTokenId && haveGameRuleSelected},
        {kSlotIsFriend, havePairFriend},
        {kSlotIsRival, havePairRival},
        {kSlotIsSibling, true},
        {kSlotIsLiegeOrAbove, true},
        {kSlotIsAtLocation, haveCharacterLocation},
        {kSlotIsAlive, haveCurrentDate},
        {kSlotIsPowerfulVassal, havePowerfulVassal},
        {kSlotLocationProvince, haveCharacterLocation},
        {kSlotIsLover, true},
        {kSlotIsFemale, true},
        {kSlotIsPatrician, haveFamilyPalace},
        {kSlotIsHeretic, true},
        {kSlotIsCloseRelative, haveRelationKind},
        {kSlotIsMotherOf, true},
        {kSlotHasMinorTitle, haveMinorTitleFind && titleDatabaseCell != 0},
        {kSlotHasJobTitle, haveMinorTitleFind && titleDatabaseCell != 0},
        {kSlotHasPlot, havePlotManager},
        {kSlotNumOfCountTitles, true},
        {kSlotPrisoner, true},
        {kSlotAddFertility, haveFertilitySet},
        {kSlotAddMilitaryTechPoints, true},
        {kSlotAddEconomyTechPoints, true},
        {kSlotAddCultureTechPoints, true},
        {kSlotDeath, haveTokenId && haveWorldPointer},
        {kSlotGiveNickname, haveNicknameSet},
        {kSlotAddProvinceModifier, haveWorldPointer && haveProvinceModifierAdd},
        {kSlotRemoveProvinceModifier, haveWorldPointer && haveProvinceModifierRemove},
        {kSlotCreateCharacter, haveCreateCharacter && haveStringAssign && haveDynastySet &&
                                   haveCharacterFinalise},
    };

    int wired = 0;
    for (const Requirement& requirement : requirements) {
        g_characterWired[requirement.slot] = requirement.wired;
        if (requirement.wired) {
            ++wired;
            continue;
        }
        Log(2, "Character accessor %s is not wired in this build: an id it rests on is missing "
               "above - it keeps answering no data rather than a guessed offset",
            SlotName(requirement.slot));
    }
    Log(0, "character accessors: %d of %d wired to a proven offset; the rest stay fail-closed",
        wired, kSlotCount);

    g_containerWired = haveNumOfTitles && haveAnyVassal && haveAnyChild && haveAnyCourtier &&
                       haveAnySibling && haveAnyDynastyMember && haveAnyRealmCharacter &&
                       haveAnyCourtierOrVassal;
    if (g_containerWired) {
        Log(0, "character containers: title, vassal, child and courtier walks wired to the "
               "realm and character vectors, and the four any_* grouping sets wired to the "
               "walks their own trigger bodies make");
    } else {
        Log(2, "the character container entries are not wired: a set-walking body did not "
               "resolve above - Count answers 0 and every walk is empty, not a guessed offset");
    }

    g_religionWired = haveReligionSurface;
    if (g_religionWired) {
        Log(0, "religion: the registry, its two name finders and the five bodies behind the "
               "public/secret/true fields are wired");
    } else {
        Log(2, "the religion entries are not wired: a body or the registry did not resolve "
               "above - the handles are empty and every name misses, not a guessed offset");
    }
    g_cultureWired = haveCultureRegistry && haveCultureFind && haveCultureTrigger &&
                     haveCultureCtor;
    if (g_cultureWired) {
        Log(0, "culture: the registry, its name finder and the two bodies behind +0x170 and "
               "+0xc0 are wired");
    } else {
        Log(2, "the culture entries are not wired: a body or the registry did not resolve "
               "above - the handle is empty and every name misses, not a guessed offset");
    }
    g_titleWired = haveTitlePoolCell && haveEmptyTitleCell;
    if (g_titleWired) {
        Log(0, "titles: the pool cell and the empty-title cell are wired - Get resolves a "
               "slot, Name reads the CTitle's name and Id reads the slot index");
    } else {
        Log(2, "the title entries are not wired: the pool cell or the empty-title cell did "
               "not resolve above - Get resolves nothing and Name reads no name, not a "
               "guessed offset");
    }
    g_worldWired = haveWorldPointer && haveCharacterById && haveWorldEpoch;
    if (g_worldWired) {
        Log(0, "world: the world pointer, the by-id resolver and the load epoch are wired - "
               "the id set materialises once per game day and ById resolves through the engine");
    } else {
        Log(2, "the world entries are not wired: the world pointer, the by-id resolver or the "
               "load epoch did not resolve above - the id set is empty and ById answers no "
               "character, not a guessed one");
    }
    return wired > 0;
}


void BuildModifierEngine() {
    std::uintptr_t addEffect = 0;
    std::uintptr_t removeEffect = 0;
    std::uintptr_t manager = 0;
    std::uintptr_t find = 0;
    std::uintptr_t add = 0;
    std::uintptr_t remove = 0;
    std::uintptr_t addVtable = 0;
    std::uintptr_t removeVtable = 0;
    const bool haveAddEffect = ResolveId(
        kIdWitnessAddCharacterModifier, "the add_character_modifier effect body (AddModifier)",
        addEffect);
    const bool haveRemoveEffect = ResolveId(
        kIdWitnessRemoveCharacterModifier,
        "the remove_character_modifier effect body (RemoveModifier)", removeEffect);
    const bool haveManager =
        ResolveId(kIdModifierManager, "the modifier-definition manager (Has/Add/Remove)",
                  manager);
    const bool haveFind =
        ResolveId(kIdModifierFind, "the modifier-definition finder (Has/Add/Remove)", find);
    const bool haveAdd =
        ResolveId(kIdCharacterAddModifier, "the engine's character add body (AddModifier)", add);
    const bool haveRemove = ResolveId(kIdCharacterRemoveModifier,
                                     "the engine's character remove body (RemoveModifier)",
                                     remove);
    const bool haveAddVtable =
        ResolveId(kIdAddModifierVtable, "the add effect class's vtable (AddModifier)", addVtable);
    const bool haveRemoveVtable = ResolveId(kIdRemoveModifierVtable,
                                            "the remove effect class's vtable (RemoveModifier)",
                                            removeVtable);
    if (!haveAddEffect || !haveRemoveEffect || !haveManager || !haveFind || !haveAdd ||
        !haveRemove || !haveAddVtable || !haveRemoveVtable) {
        g_modifierWired = false;
        Log(2, "the modifier entries are not wired: a body or the registry did not resolve "
               "above - Has answers false and Add and Remove change nothing, not a guessed "
               "path");
        return;
    }

    g_modifierEngine.version = CK2NET_MODIFIER_API_VERSION;
    g_modifierEngine.modifierManager = reinterpret_cast<void*>(manager);
    g_modifierEngine.modifierFind = reinterpret_cast<void*>(find);
    g_modifierEngine.addModifier = reinterpret_cast<void*>(add);
    g_modifierEngine.removeModifier = reinterpret_cast<void*>(remove);
    g_modifierEngine.addEffectVtable = reinterpret_cast<void**>(addVtable);
    g_modifierEngine.removeEffectVtable = reinterpret_cast<void**>(removeVtable);
    g_modifierEngine.addEffectExecute = reinterpret_cast<void*>(addEffect);
    g_modifierEngine.removeEffectExecute = reinterpret_cast<void*>(removeEffect);
    g_modifierEngine.log = &ClauseLog;
    std::uintptr_t worldPointerCell = 0;
    std::uintptr_t currentDate = 0;
    const bool haveWorldPointer =
        ResolveId(kIdWorldPointerCell, "the world pointer cell (modifier duration)",
                  worldPointerCell);
    const bool haveCurrentDate =
        ResolveId(kIdCurrentDate, "the current-date accessor (modifier duration)", currentDate);
    g_modifierEngine.worldPointerCell =
        haveWorldPointer ? reinterpret_cast<void*>(worldPointerCell) : nullptr;
    g_modifierEngine.currentDate =
        haveCurrentDate ? reinterpret_cast<void*>(currentDate) : nullptr;
    const int bound = Ck2NetModifier_Initialize(&g_modifierEngine);
    g_modifierWired = bound == CK2NET_MODIFIER_BOUND;
    if (g_modifierWired) {
        Log(0, "character modifiers: the manager, its finder, the two class vtables and the "
               "add/remove bodies are wired - Has, Add, Remove and RemoveModifiers reach the "
               "engine's own path");
        if (haveWorldPointer && haveCurrentDate) {
            Log(0, "character modifier duration: the world pointer cell and the date accessor "
                   "are wired - ModifierDaysLeft, ReduceModifier and ExtendModifier reach the "
                   "expiry field");
        } else {
            Log(1, "character modifier duration is not wired: the world pointer cell or the "
                   "date accessor did not resolve - ModifierDaysLeft, ReduceModifier and "
                   "ExtendModifier refuse, while Has, Add, Remove and RemoveModifiers keep "
                   "working");
        }
    } else {
        Log(2, "the modifier entries stay inert: Ck2NetModifier refused the engine");
    }
}


bool ResolveBaseId(std::uint32_t id, void* /*user*/, std::uintptr_t* outAddress) {
    *outAddress = 0;
    if (g_addressLibrary == nullptr || g_addressLibrary->LookupByID == nullptr) return false;
    *outAddress = g_addressLibrary->LookupByID(id);
    return *outAddress != 0;
}

void BaseLog(int level, const char* text, void* /*user*/) { Log(level, "%s", text); }

int BaseEffectWrite(void* /*user*/, void* object, const char* script, int effectKind,
                    std::int64_t amount) {
    if (script == nullptr || script[0] == '\0') return 0;
    if (!g_tier2Wired) {
        Log(2, "base member '%s' set refused: the engine effect path is not wired - nothing "
               "written", script);
        return 0;
    }
    char text[160];
    if (effectKind == ck2net::kBaseEffectBool) {
        std::snprintf(text, sizeof(text), "%s = %s", script, amount != 0 ? "yes" : "no");
    } else if (effectKind == ck2net::kBaseEffectDelta) {
        std::snprintf(text, sizeof(text), "%s = %lld", script,
                      static_cast<long long>(amount));
    } else {
        return 0; // an unknown form is never guessed
    }
    const Ck2NetClauseAttribution* attribution = Ck2NetClause_Current();
    const char* modId = attribution != nullptr ? attribution->modId : nullptr;
    return Ck2NetTier2_Effect(ScopeLinkContext(), object, text, modId) == 1 ? 1 : 0;
}


// The province-scope technology read: the province id -> the world's province table at +0x278,
// the province's level array at +0x110, and the technology index by name in the technology table.
// The engine's own CTechLevelTrigger::Evaluate reads the same three (0x140B06930#L54-L58) and
// divides by 1000 at #L78.
int __cdecl TableProvinceTechLevel(int provinceId, const char* name) {
    if (provinceId <= 0 || name == nullptr || name[0] == '\0') return -1;
    void* countFn = ContentResolveId(static_cast<std::uint32_t>(kIdScriptedTechCount));
    void* recordFn = ContentResolveId(static_cast<std::uint32_t>(kIdScriptedTechRecord));
    void* worldCell = ContentResolveId(static_cast<std::uint32_t>(kIdWorldPointerCell));
    if (countFn == nullptr || recordFn == nullptr || worldCell == nullptr) {
        Log(1, "province tech: the world, technology count or technology record did not resolve "
               "- answering -1");
        return -1;
    }
    const std::size_t length = std::strlen(name);
    int level = -1;
    bool found = false;
    __try {
        void* world = *static_cast<void**>(worldCell);
        if (world == nullptr) return -1;
        // Bounded by the +0x280 end, the same span the province-modifier effects check
        // (0x1405661E0#L110-L112), so an id from another world cannot read past the table.
        auto* base = static_cast<unsigned char*>(world);
        auto* begin = *reinterpret_cast<unsigned char**>(base + 0x278);
        auto* end = *reinterpret_cast<unsigned char**>(base + 0x280);
        if (begin == nullptr || end == nullptr) return -1;
        const std::uintptr_t span =
            reinterpret_cast<std::uintptr_t>(end) - reinterpret_cast<std::uintptr_t>(begin);
        if (static_cast<std::uintptr_t>(provinceId) >= span / sizeof(void*)) return -1;
        auto* province = static_cast<unsigned char*>(
            reinterpret_cast<void**>(begin)[provinceId]);
        if (province == nullptr) return -1;
        int* levels = *reinterpret_cast<int**>(province + 0x110);
        if (levels == nullptr) return -1;
        const int count = reinterpret_cast<int(*)()>(countFn)();
        for (int index = 0; index < count && !found; ++index) {
            auto* record = static_cast<unsigned char*>(
                reinterpret_cast<void*(*)(unsigned int)>(recordFn)(
                    static_cast<unsigned int>(index)));
            if (record == nullptr) break;
            std::uint64_t size = 0;
            std::uint64_t capacity = 0;
            std::memcpy(&size, record + 0x460, sizeof(size));
            std::memcpy(&capacity, record + 0x468, sizeof(capacity));
            const char* data = capacity < 16
                                   ? reinterpret_cast<const char*>(record + 0x450)
                                   : *reinterpret_cast<const char* const*>(record + 0x450);
            if (data != nullptr && size == length && std::memcmp(data, name, length) == 0) {
                level = levels[index] / 1000;
                found = true;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
    if (!found) {
        char line[256] = {};
        std::snprintf(line, sizeof(line),
                      "province tech: '%s' is not a technology in this build - answering -1",
                      name);
        Log(1, line);
        return -1;
    }
    return level;
}

void BuildBaseEngine() {
    if (g_addressLibrary == nullptr || g_addressLibrary->LookupByID == nullptr) {
        Log(2, "base members: no address library - every Base member answers -1, not a "
               "guessed offset");
        return;
    }
    ck2net::BaseCallbacks callbacks{&ResolveBaseId, &BaseLog, nullptr, &BaseEffectWrite};
    const int wired = ck2net::BaseBind(ck2net::kBaseRows, ck2net::kBaseMemberCount, callbacks);
    Log(0, "base members: %d of %d generated rows wired", wired, ck2net::kBaseMemberCount);
}



}  // namespace ck2net_internal
