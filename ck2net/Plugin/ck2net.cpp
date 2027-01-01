// ck2net.dll: the native host of the ck2net scripting layer (<mod>\ck2se\plugins).
#include "ck2net_internal.h"

namespace ck2net_internal {
static_assert(sizeof(Table) == kAbiTableBytes, "the table layout is the ABI (kAbiTableBytes bytes on x64)");

void FillTable(Table* table, int version) {
    table->Version = version;
    table->CharacterName = &ck2net::CharacterName;
    table->RegisterTrigger = &TableRegisterTrigger;
    table->RegisterEffect = &TableRegisterEffect;
    table->RegisterTriggerOverride = &TableRegisterTriggerOverride;
    table->RegisterEffectOverride = &TableRegisterEffectOverride;
    table->RegisterScoreValue = &TableRegisterScoreValue;
    table->HasScoreValue = &TableHasScoreValue;
    // The Configure-time modifier provider (ABI 214).
    table->RegisterModifierProvider = &TableRegisterModifierProvider;
    table->ReadContentFields = &TableReadContentFields;
    table->CallOriginalTrigger = &TableCallOriginalTrigger;
    table->CallOriginalEffect = &TableCallOriginalEffect;
    table->GetId = g_characterWired[kSlotGetId] ? &ck2net::CharacterGetId : &StubGetId;
    table->IsValid = g_characterWired[kSlotIsValid] ? &ck2net::CharacterIsValid : &StubIsValid;
    table->GetAge = g_characterWired[kSlotAge] ? &ck2net::CharacterGetAge : &StubGetAge;
    table->GetPiety = g_characterWired[kSlotPiety] ? &ck2net::CharacterGetPiety : &StubGetPiety;
    table->GetWealth = g_characterWired[kSlotWealth] ? &ck2net::CharacterGetWealth : &StubGetWealth;
    table->GetPrestige =
        g_characterWired[kSlotPrestige] ? &ck2net::CharacterGetPrestige : &StubGetPrestige;
    table->IsLanded = g_characterWired[kSlotLanded] ? &ck2net::CharacterIsLanded : &StubIsLanded;
    table->InCommand =
        g_characterWired[kSlotInCommand] ? &ck2net::CharacterInCommand : &StubInCommand;
    table->HasTrait = g_characterWired[kSlotHasTrait] ? &ck2net::CharacterHasTrait : &StubHasTrait;
    table->HasFlag =
        g_characterWired[kSlotHasFlag] ? &ck2net::CharacterHasFlag : &StubHasFlag;
    table->HasVariable =
        g_characterWired[kSlotHasVariable] ? &ck2net::CharacterHasVariable : &StubHasVariable;
    table->GetVariable =
        g_characterWired[kSlotGetVariable] ? &ck2net::CharacterGetVariable : &StubGetVariable;
    table->AddVariable =
        g_characterWired[kSlotAddVariable] ? &ck2net::CharacterAddVariable : &StubAddVariable;
    table->SetVariable =
        g_characterWired[kSlotSetVariable] ? &ck2net::CharacterSetVariable : &StubSetVariable;
    table->AddTrait = g_characterWired[kSlotAddTrait] ? &ck2net::CharacterAddTrait : &StubAddTrait;
    table->SetFlag =
        g_characterWired[kSlotSetFlag] ? &ck2net::CharacterSetFlag : &StubSetFlag;
    table->ClearFlag =
        g_characterWired[kSlotClearFlag] ? &ck2net::CharacterClearFlag : &StubClearFlag;
    table->SetWealth = g_characterWired[kSlotSetWealth] ? &ck2net::CharacterSetWealth : &StubSetWealth;
    table->OpinionOf =
        g_characterWired[kSlotOpinion] ? &ck2net::CharacterOpinionOf : &StubOpinionOf;
    table->Random = &TableRandom;
    table->Check = g_tier2Wired ? &TableCheck : &StubCheck;
    table->Do = g_tier2Wired ? &TableDo : &StubDo;
    table->Root = &TableRoot;
    table->From = &TableFrom;
    table->Prev = &TablePrev;
    table->Log = &TableLog;
    table->RegisterDecision = &TableRegisterDecision;
    table->RegisterEvent = &TableRegisterEvent;
    table->RegisterEventNamespace = &TableRegisterEventNamespace;
    table->RegisterEventAt = &TableRegisterEventAt;
    table->SetEffectTooltip = &TableSetEffectTooltip;
    table->SetDecisionConditionTooltip = &TableSetDecisionConditionTooltip;
    table->SetEffectStatements = &TableSetEffectStatements;
    table->TitleHasBuilding =
        g_titleWired ? &ck2net::CharacterTitleHasBuilding : &StubTitleHasBuilding;
    table->SetEventImmediate = &TableSetEventImmediate;
    table->SetEventKind = &TableSetEventKind;
    table->SetEventVisuals = &TableSetEventVisuals;
    table->SetDecisionIcon = &TableSetDecisionIcon;
    table->RegisterBuilding = &TableRegisterBuilding;
    table->RegisterMinorTitle = &TableRegisterMinorTitle;
    table->RegisterJobTitle = &TableRegisterJobTitle;
    table->SetDefinitionClause = &TableSetDefinitionClause;
    table->SetLawClause = &TableSetLawClause;
    table->SetSuccessionVotingBlock = &TableSetSuccessionVotingBlock;
    table->SetSuccessionVotingStances = &TableSetSuccessionVotingStances;
    table->SetContentWeightedBlock = &TableSetContentWeightedBlock;
    table->SetContentWeightedBlockFloat = &TableSetContentWeightedBlockFloat;
    table->FireEvent = &TableFireEvent;
    table->FireEventDelayed = &TableFireEventDelayed;
    table->SaveEventTarget = &TableSaveEventTarget;
    table->ResolveEventTarget = &TableResolveEventTarget;
    table->ScopeLink = &TableScopeLink;
    table->ContainerCount =
        g_containerWired ? &ck2net::CharacterContainerCount : &StubContainerCount;
    table->ContainerStep =
        g_containerWired ? &ck2net::CharacterContainerStep : &StubContainerStep;
    table->TitleRank = g_containerWired ? &ck2net::CharacterTitleRank : &StubTitleRank;
    table->IsValidScope =
        g_characterWired[kSlotIsValid] ? &ck2net::CharacterIsValidScope : &StubIsValidScope;
    table->BaseRead = &ck2net::BaseRead;
    table->BaseWrite = &ck2net::BaseWrite;
    table->GetLearning =
        g_characterWired[kSlotLearning] ? &ck2net::CharacterGetLearning : &StubGetLearning;
    table->GetMartial =
        g_characterWired[kSlotMartial] ? &ck2net::CharacterGetMartial : &StubGetMartial;
    table->GetDiplomacy =
        g_characterWired[kSlotDiplomacy] ? &ck2net::CharacterGetDiplomacy : &StubGetDiplomacy;
    table->GetStewardship = g_characterWired[kSlotStewardship] ? &ck2net::CharacterGetStewardship
                                                               : &StubGetStewardship;
    table->GetIntrigue =
        g_characterWired[kSlotIntrigue] ? &ck2net::CharacterGetIntrigue : &StubGetIntrigue;
    table->GetTier = g_characterWired[kSlotTier] ? &ck2net::CharacterGetTier : &StubGetTier;
    table->HasLaw = g_characterWired[kSlotHasLaw] ? &ck2net::CharacterHasLaw : &StubHasLaw;
    table->TraitSet =
        g_characterWired[kSlotTraitSet] ? &ck2net::CharacterTraitSet : &StubTraitSet;
    table->RemoveTrait = g_characterWired[kSlotRemoveTrait] ? &ck2net::CharacterRemoveTrait
                                                           : &StubRemoveTrait;
    table->ReligionOf = g_religionWired ? &ck2net::CharacterReligionOf : &StubReligionOf;
    table->ReligionName = g_religionWired ? &ck2net::CharacterReligionName : &StubReligionName;
    table->ReligionNamed = g_religionWired ? &ck2net::CharacterReligionNamed : &StubReligionNamed;
    table->CultureOf = g_cultureWired ? &ck2net::CharacterCultureOf : &StubCultureOf;
    table->CultureName = g_cultureWired ? &ck2net::CharacterCultureName : &StubCultureName;
    table->CultureNamed = g_cultureWired ? &ck2net::CharacterCultureNamed : &StubCultureNamed;
    table->TitleGet = g_titleWired ? &ck2net::CharacterTitleGet : &StubTitleGet;
    table->TitleName = g_titleWired ? &ck2net::CharacterTitleName : &StubTitleName;
    table->TitleId = g_titleWired ? &ck2net::CharacterTitleId : &StubTitleId;
    table->TitleHolder =
        g_titleWired ? &ck2net::CharacterTitleHolder : &StubTitleHolder;
    table->TitleProvince =
        g_titleWired ? &ck2net::CharacterTitleProvince : &StubTitleProvince;
    table->Married = g_characterWired[kSlotMarried] ? &ck2net::CharacterIsMarried : &StubMarried;
    table->SameSex = g_characterWired[kSlotSameSex] ? &ck2net::CharacterSameSex : &StubSameSex;
    table->OppositeSex =
        g_characterWired[kSlotOppositeSex] ? &ck2net::CharacterIsOppositeSex : &StubOppositeSex;
    table->Ai = g_characterWired[kSlotAi] ? &ck2net::CharacterIsAi : &StubAi;
    table->HasModifier = g_modifierWired ? &TableHasModifier : &StubHasModifier;
    table->AddModifier = g_modifierWired ? &TableAddModifier : &StubAddModifier;
    table->RemoveModifier = g_modifierWired ? &TableRemoveModifier : &StubRemoveModifier;
    table->RemoveModifiers = g_modifierWired ? &TableRemoveModifiers : &StubRemoveModifiers;
    table->ModifierDaysLeft =
        g_modifierWired ? &TableModifierDaysLeft : &StubModifierDaysLeft;
    table->ModifierReduceDays =
        g_modifierWired ? &TableModifierReduceDays : &StubModifierReduceDays;
    table->ModifierExtendDays =
        g_modifierWired ? &TableModifierExtendDays : &StubModifierExtendDays;
    table->InvalidateModifiers =
        g_modifierInvalidateWired ? &TableInvalidateModifiers : &StubInvalidateModifiers;
    table->DeclareContent = &TableDeclareContent;
    table->DeclareSprite = &TableDeclareSprite;
    table->HasSprite = &TableHasSprite;
    table->ReadSpriteOptions = &TableReadSpriteOptions;
    table->TraitNamed =
        g_characterWired[kSlotTraitNamed] ? &ck2net::CharacterTraitNamed : &StubTraitNamed;
    table->HasTraitId =
        g_characterWired[kSlotHasTraitId] ? &ck2net::CharacterHasTraitId : &StubHasTraitId;
    table->ReligionId =
        g_characterWired[kSlotReligionId] ? &ck2net::CharacterReligionId : &StubReligionId;
    table->WorldSourceCount =
        g_worldWired ? &ck2net::WorldSourceCount : &StubWorldSourceCount;
    table->WorldSourceStep = g_worldWired ? &ck2net::WorldSourceStep : &StubWorldSourceStep;
    table->CharacterById = g_worldWired ? &ck2net::WorldCharacterById : &StubCharacterById;
    table->SetEventTime = &TableSetEventTime;
    table->SetEventTimeModifiers = &TableSetEventTimeModifiers;
    table->SetDecisionExtra = &TableSetDecisionExtra;
    table->SetEventOptionScore = &TableSetEventOptionScore;
    table->RegisterAction = &TableRegisterAction;
    table->AddOpinion = &TableAddOpinion;
    table->AddFriend = &TableAddFriend;
    table->AddRival = &TableAddRival;
    table->AddLover = &TableAddLover;
    table->HasHeresies =
        g_characterWired[kSlotHasHeresies] ? &ck2net::CharacterHasHeresies : &StubHasHeresies;
    table->HasDlc = g_characterWired[kSlotHasDlc] ? &ck2net::CharacterHasDlc : &StubHasDlc;
    table->HasGameRule =
        g_characterWired[kSlotHasGameRule] ? &ck2net::CharacterHasGameRule : &StubHasGameRule;
    table->AddBetrothal = &TableAddBetrothal;
    table->RevealPlot = &TableRevealPlot;
    table->FireEventFrom = &TableFireEventFrom;
    table->IsFriend =
        g_characterWired[kSlotIsFriend] ? &ck2net::CharacterIsFriend : &StubIsFriend;
    table->IsRival = g_characterWired[kSlotIsRival] ? &ck2net::CharacterIsRival : &StubIsRival;
    table->IsSibling =
        g_characterWired[kSlotIsSibling] ? &ck2net::CharacterIsSibling : &StubIsSibling;
    table->IsLiegeOrAbove = g_characterWired[kSlotIsLiegeOrAbove]
                                ? &ck2net::CharacterIsLiegeOrAbove
                                : &StubIsLiegeOrAbove;
    table->IsAtLocation =
        g_characterWired[kSlotIsAtLocation] ? &ck2net::CharacterIsAtLocation : &StubIsAtLocation;
    table->IsAlive = g_characterWired[kSlotIsAlive] ? &ck2net::CharacterIsAlive : &StubIsAlive;
    table->IsPowerfulVassal = g_characterWired[kSlotIsPowerfulVassal]
                                  ? &ck2net::CharacterIsPowerfulVassal
                                  : &StubIsPowerfulVassal;
    table->LocationProvince = g_characterWired[kSlotLocationProvince]
                                  ? &ck2net::CharacterLocationProvince
                                  : &StubLocationProvince;
    table->IsLover = g_characterWired[kSlotIsLover] ? &ck2net::CharacterIsLover : &StubIsLover;
    table->IsFemale =
        g_characterWired[kSlotIsFemale] ? &ck2net::CharacterIsFemale : &StubIsFemale;
    table->IsPatrician =
        g_characterWired[kSlotIsPatrician] ? &ck2net::CharacterIsPatrician : &StubIsPatrician;
    table->IsHeretic =
        g_characterWired[kSlotIsHeretic] ? &ck2net::CharacterIsHeretic : &StubIsHeretic;
    table->IsCloseRelative = g_characterWired[kSlotIsCloseRelative]
                                 ? &ck2net::CharacterIsCloseRelative
                                 : &StubIsCloseRelative;
    table->IsMotherOf =
        g_characterWired[kSlotIsMotherOf] ? &ck2net::CharacterIsMotherOf : &StubIsMotherOf;
    table->HasMinorTitle = g_characterWired[kSlotHasMinorTitle]
                               ? &ck2net::CharacterHasMinorTitle
                               : &StubHasMinorTitle;
    table->HasJobTitle =
        g_characterWired[kSlotHasJobTitle] ? &ck2net::CharacterHasJobTitle : &StubHasJobTitle;
    table->HasPlot = g_characterWired[kSlotHasPlot] ? &ck2net::CharacterHasPlot : &StubHasPlot;
    table->NumOfCountTitles = g_characterWired[kSlotNumOfCountTitles]
                                  ? &ck2net::CharacterNumOfCountTitles
                                  : &StubNumOfCountTitles;
    table->Prisoner =
        g_characterWired[kSlotPrisoner] ? &TablePrisoner : &StubPrisoner;
    table->AddFertility =
        g_characterWired[kSlotAddFertility] ? &TableAddFertility : &StubAddFertility;
    table->AddMilitaryTechPoints = g_characterWired[kSlotAddMilitaryTechPoints]
                                       ? &TableAddMilitaryTechPoints
                                       : &StubAddMilitaryTechPoints;
    table->AddEconomyTechPoints = g_characterWired[kSlotAddEconomyTechPoints]
                                      ? &TableAddEconomyTechPoints
                                      : &StubAddEconomyTechPoints;
    table->AddCultureTechPoints = g_characterWired[kSlotAddCultureTechPoints]
                                      ? &TableAddCultureTechPoints
                                      : &StubAddCultureTechPoints;
    table->Death = g_characterWired[kSlotDeath] ? &TableDeath : &StubDeath;
    table->GiveNickname =
        g_characterWired[kSlotGiveNickname] ? &TableGiveNickname : &StubGiveNickname;
    table->AddProvinceModifier = g_characterWired[kSlotAddProvinceModifier]
                                     ? &TableAddProvinceModifier
                                     : &StubAddProvinceModifier;
    table->RemoveProvinceModifier = g_characterWired[kSlotRemoveProvinceModifier]
                                        ? &TableRemoveProvinceModifier
                                        : &StubRemoveProvinceModifier;
    table->CreateCharacter = g_characterWired[kSlotCreateCharacter]
                                 ? &ck2net::CharacterCreate
                                 : &StubCreateCharacter;
    table->SetEventTriggeredOnly = &TableSetEventTriggeredOnly;
    table->ProvinceTechLevel = &TableProvinceTechLevel;
    table->TitleAddBuilding = &TableTitleAddBuilding;
    table->TitleRemoveBuilding = &TableTitleRemoveBuilding;
    table->CharacterImprison = &TableCharacterImprison;
    table->AddModifierInherit = &TableAddModifierInherit;
    table->ScaledWealth = &TableScaledWealth;
    table->ScaledWealthIs = &TableScaledWealthIs;
    // A decision that carries a target scope (ABI 59).
    table->RegisterDecisionScoped = &TableRegisterDecisionScoped;
    // An event id added to an on_action's own list (ABI 60).
    table->AddActionEvent = &TableAddActionEvent;
    // The society clauses (ABI 61).
    table->SocietyMemberOf = g_characterWired[kSlotSocietyMemberOf]
                                 ? &TableSocietyMemberOf
                                 : &StubSocietyMemberOf;
    table->SocietyRank =
        g_characterWired[kSlotSocietyRank] ? &TableSocietyRank : &StubSocietyRank;
    table->SocietyRankIs = g_characterWired[kSlotSocietyRankIs]
                               ? &TableSocietyRankIs
                               : &StubSocietyRankIs;
    // The defined_text provider builder (ABI 62).
    table->RegisterDefinedText = &TableRegisterDefinedText;
    // The defined_text provider builder with literal, callback and localisation-key text (ABI 107).
    table->RegisterDefinedTextV2 = &TableRegisterDefinedTextV2;
    // The province culture/religion reads and the two writers (ABI 63).
    table->ProvinceCulture = g_characterWired[kSlotProvinceCulture]
                                 ? &TableProvinceCulture
                                 : &StubProvinceCulture;
    table->ProvinceReligion = g_characterWired[kSlotProvinceReligion]
                                  ? &TableProvinceReligion
                                  : &StubProvinceReligion;
    table->SetCulture =
        g_characterWired[kSlotSetCulture] ? &TableSetCulture : &StubSetCulture;
    table->SetReligion =
        g_characterWired[kSlotSetReligion] ? &TableSetReligion : &StubSetReligion;
    // The abdicate and banish effect bodies (ABI 64).
    table->Abdicate = g_characterWired[kSlotAbdicate] ? &TableAbdicate : &StubAbdicate;
    table->Banish = g_characterWired[kSlotBanish] ? &TableBanish : &StubBanish;
    // The evaluation context's own province id (ABI 65).
    table->ScopeProvince = &TableScopeProvince;
    // The title the FROMFROM scope carries at +0x60 (ABI 66).
    table->ScopeFromfromTitle = &TableScopeFromfromTitle;
    // Filter, ai_target_filter and button_name as strings (ABI 67).
    table->SetDecisionFields = &TableSetDecisionFields;
    // Game-thread dispatch (ABI 70).
    table->SetGameThreadExecutor = &TableSetGameThreadExecutor;
    table->QueueGameThreadWork = &TableQueueGameThreadWork;
    // GET /game/status reads (ABI 71).
    table->ReadGameStatus = &ck2net::GameStatusRead;
    // The on-demand event fire (ABI 72).
    table->FireEventForPlayer = &FireEventForPlayer;
    // POST /game/time control (ABI 73).
    table->GameTimeWrite = &ck2net::GameTimeWrite;
    // POST /game/load path and engine load (ABI 74).
    table->GetSaveDirectory = &ck2net::GetSaveDirectory;
    table->LoadSave = &ck2net::LoadSave;
    // POST /game/launch presses Play in the in-process launcher (ABI 75).
    table->LauncherPlay = &ck2net::LauncherPlay;
    // The game's live active save folder for POST /game/load (ABI 76).
    table->ReadActiveSaveDirectory = &ck2net::ReadActiveSaveDirectory;
    // POST /game/screenshot submit/poll/cancel (ABI 77).
    table->CaptureScreenshot = &ck2net::CaptureScreenshot;
    // GET /game/events/active and POST /game/events/choice (ABI 78).
    table->ReadActiveEvents = &ck2net::ReadActiveEvents;
    table->SelectActiveEventOption = &ck2net::SelectActiveEventOption;
    // The main-menu load's frontend launch arm (ABI 79).
    table->ArmFrontendLaunch = &ck2net::ArmFrontendLaunch;
    // The save load's saved-player restore (ABI 80).
    table->LoadSaveWithPlayer = &ck2net::LoadSaveWithPlayer;
    // GET /game/decisions and POST /game/decisions/{name} (ABI 81).
    table->ReadDecisions = &ReadDecisions;
    table->TakeDecision = &TakeDecision;
    // GET /game/character/{id} (ABI 82).
    table->ReadCharacter = &ReadCharacter;
    // GET /game/title/{id} and POST /game/title/{id}/building (ABI 83).
    table->ReadTitle = &ReadTitle;
    table->SetTitleBuilding = &SetTitleBuilding;
    // GET /game/rulers (ABI 84).
    table->ReadRulers = &ReadRulers;
    // POST /game/character/{id}/play (ABI 85).
    table->PlayCharacter = &PlayCharacter;
    // POST /game/event/{namespace}/{id} targeted fire (ABI 86).
    table->FireEventForCharacter = &FireEventForCharacter;
    // GET /game/content and GET /game/content/{kind} (ABI 87).
    table->ReadContent = &ReadContent;
    // GET /game/gamerules and GET /game/gamerules/{name} (ABI 88).
    table->ReadGameRules = &ReadGameRules;
    // GET /game/dlc and GET /game/dlc/{name} (ABI 89).
    table->ReadDlc = &ReadDlc;
    // POST /game/console runs one console line (ABI 90).
    table->ConsoleCommand = &ConsoleCommand;
    // GET /game/minor-titles and character minor-title writes (ABI 91).
    table->MinorTitleRoute = &MinorTitleRoute;
    // GET /game/events/active?tooltips=1 option tooltips (ABI 92).
    table->ReadActiveEventsWithTooltips = &ck2net::ReadActiveEventsWithTooltips;
    // GET /game/character/{id}/opinion/{otherId} (ABI 93).
    table->ReadCharacterOpinion = &ReadCharacterOpinion;
    // The decision's is_high_prio bool at +0x91d (ABI 94).
    table->SetDecisionHighPriority = &TableSetDecisionHighPriority;
    // GET /game/decisions?tooltips=1 row tooltips (ABI 95).
    table->ReadDecisionsWithTooltips = &ReadDecisionsWithTooltips;
    // POST /game/quit pushes the engine's SDL_QUIT
    // clean-exit event after the reply (ABI 96).
    table->QuitGame = &ck2net::QuitGame;
    // POST /game/return-to-menu requests the engine's quit-to-menu
    // transition (ABI 96).
    table->ReturnToMenu = &ck2net::ReturnToMenu;
    // The POST /game/event controller mode (ABI 97).
    table->FireEventWithController = &FireEventWithController;
    // The explicit character scope for work outside a body (ABI 99).
    table->PushCharacterScope = &TablePushCharacterScope;
    table->PopCharacterScope = &TablePopCharacterScope;
    // Character.PrimaryTitle: the primary landed title through the resolved engine body (ABI 107).
    table->CharacterPrimaryTitle = &ck2net::CharacterPrimaryTitle;
    // ContentLookup: resolves a content declaration reference by kind and name (ABI 107, word 209).
    table->ContentLookup = &ContentLookup;
    // The co-save save/load event observer (ABI 108).
    table->SetSaveEventObserver = &TableSetSaveEventObserver;
    // The world flag store at world+0x68 (ABI 111).
    table->HasGlobalFlag = g_characterWired[kSlotHasGlobalFlag]
                               ? &ck2net::CharacterHasGlobalFlag
                               : &StubHasGlobalFlag;
    table->SetGlobalFlag = g_characterWired[kSlotSetGlobalFlag]
                               ? &ck2net::CharacterSetGlobalFlag
                               : &StubSetGlobalFlag;
    table->ClearGlobalFlag = g_characterWired[kSlotClearGlobalFlag]
                                 ? &ck2net::CharacterClearGlobalFlag
                                 : &StubClearGlobalFlag;
    // Timed character flags (ABI 113).
    table->FlagDaysLeft = g_characterWired[kSlotFlagDaysLeft]
                              ? &TableFlagDaysLeft
                              : &StubFlagDaysLeft;
    table->SetTimedFlag = g_characterWired[kSlotSetTimedFlag]
                              ? &TableSetTimedFlag
                              : &StubSetTimedFlag;
    table->ReduceFlagDays = g_characterWired[kSlotReduceFlagDays]
                                ? &TableReduceFlagDays
                                : &StubReduceFlagDays;
    table->ExtendFlagDays = g_characterWired[kSlotExtendFlagDays]
                                ? &TableExtendFlagDays
                                : &StubExtendFlagDays;
    // Character artifacts (ABI 114).
    table->HasArtifact = g_characterWired[kSlotHasArtifact]
                             ? &TableHasArtifact
                             : &StubHasArtifact;
    table->AddArtifact = g_characterWired[kSlotAddArtifact]
                             ? &TableAddArtifact
                             : &StubAddArtifact;
    table->DestroyArtifact = g_characterWired[kSlotDestroyArtifact]
                                 ? &TableDestroyArtifact
                                 : &StubDestroyArtifact;
    table->ArtifactSet = g_characterWired[kSlotArtifactSet]
                             ? &TableArtifactSet
                             : &StubArtifactSet;
}
}  // namespace ck2net_internal

using namespace ck2net_internal;

// The loader reads this symbol's address as the struct: it must be the data object, never a function.
CK2SE_PLUGIN_EXPORT Ck2sePluginVersionData Ck2sePlugin_Version = BuildVersionData();

CK2SE_PLUGIN_EXPORT bool Ck2sePlugin_Load(const Ck2seInterface* ck2se) {
    if (ck2se == nullptr) return false;
    g_handle = ck2se->GetPluginHandle != nullptr ? ck2se->GetPluginHandle()
                                                 : kPluginHandle_Invalid;

    if (ck2se->QueryInterface == nullptr) return false;
    g_logging = static_cast<const Ck2seLoggingInterface*>(ck2se->QueryInterface(kInterface_Logging));
    g_trampoline =
        static_cast<const Ck2seTrampolineInterface*>(ck2se->QueryInterface(kInterface_Trampoline));
    g_addressLibrary =
        static_cast<const Ck2seAddressLibraryInterface*>(ck2se->QueryInterface(kInterface_AddressLibrary));

    Log(0, "loading: ck2se %u.%u.%u, CK2 %u.%u.%u", VersionMajor(ck2se->ck2seVersion),
        VersionMinor(ck2se->ck2seVersion), VersionPatch(ck2se->ck2seVersion),
        VersionMajor(ck2se->runtimeVersion), VersionMinor(ck2se->runtimeVersion),
        VersionPatch(ck2se->runtimeVersion));

    if (g_logging == nullptr) return false;  // nothing to report a failure with

    // The base save folder POST /game/load captured once here for GetSaveDirectory, and the live
    // active-directory source ReadActiveSaveDirectory asks on the game thread (the engine mounts
    // the enabled mods' user_dir folder after the launcher Play; the base user dir ignores it).
    const auto* userDirectory = static_cast<const Ck2seUserDirectoryInterface*>(
        ck2se->QueryInterface(kInterface_UserDirectory));
    if (userDirectory != nullptr && userDirectory->GetUserDirectory != nullptr) {
        char user[1024] = {};
        const std::uint32_t bytes =
            userDirectory->GetUserDirectory(user, static_cast<std::uint32_t>(sizeof(user) - 16));
        if (bytes > 0 && bytes < sizeof(user) - 16 && user[0] != '\0') {
            std::string saveGames(user, bytes);
            while (!saveGames.empty() && (saveGames.back() == '\\' || saveGames.back() == '/'))
                saveGames.pop_back();
            saveGames += "\\save games";
            ck2net::SetSaveDirectory(saveGames.c_str());
        } else {
            Log(1, "save folder: the user directory did not resolve - POST /game/load answers 503");
        }
    } else {
        Log(1, "save folder: the UserDirectory interface is unavailable - POST /game/load answers "
               "503");
    }
    if (userDirectory != nullptr && userDirectory->interfaceVersion >= 2 &&
        userDirectory->GetActiveUserDirectory != nullptr) {
        ck2net::SetActiveUserDirectorySource(userDirectory->GetActiveUserDirectory);
        ck2net::SetScreenshotActiveUserDirectorySource(userDirectory->GetActiveUserDirectory);
    } else {
        ck2net::SetActiveUserDirectorySource(nullptr);
        ck2net::SetScreenshotActiveUserDirectorySource(nullptr);
        Log(1, "save folder: the UserDirectory interface has no active user directory (v2) - "
               "POST /game/load resolves no save folder and answers 503; relative "
               "/game/screenshot paths answer 503 too");
    }

    InstallSaveGuard(ck2se);

    wchar_t pluginDirectory[MAX_PATH * 4];
    if (OwnModuleDirectory(pluginDirectory, MAX_PATH * 4)) {
        AddNativeSearchPath(pluginDirectory);
    } else {
        Log(1, "native dependencies: the plugin directory is unknown - the host's native "
               "libraries are not on the process search path");
    }

    if (g_trampoline == nullptr || g_trampoline->interfaceVersion < 2 ||
        g_trampoline->InstallByID == nullptr) {
        Log(2, "the trampoline interface (v2, InstallByID) is missing - no detour is installed");
        return false;
    }

    if (!BuildClauseEngine()) return false;

    BuildDefinedTextEngine();

    BuildTextClauseEngine();

    BuildOverrideClassIndex();

    BuildCharacterEngine();

    BuildModifierEngine();

    InstallModifierRecalcHook();

    InstallModifierInvalidation();

    BuildScopeLinkEngine();

    BuildBaseEngine();

    BuildTier2Engine();

    BuildDecisionEngine();
    BuildDecisionTooltipsEngine();

    BuildEventEngine();

    BuildActiveEventEngine();

    BuildActionEngine();

    InstallDailyUpdateHook();

    std::uintptr_t creator = 0;
    if (!ResolveId(kIdClauseCreator, "the clause creator", creator)) return false;

    ck2net::CreatorCallbacks callbacks;
    callbacks.keys = &g_keys;
    callbacks.user = nullptr;
    callbacks.makeClause = &MakeClause;
    callbacks.original = &OriginalCreator;
    callbacks.adoptUnknown = &AdoptUnknownTrigger;
    callbacks.log = &ClauseLog;
    ck2net::SetCreatorCallbacks(callbacks);

    if (!g_trampoline->InstallByID(g_handle, kIdClauseCreator,
                                   reinterpret_cast<void*>(&ck2net::ClauseCreatorHook),
                                   &g_creatorHook)) {
        Log(2, "the detour at id %llu (0x140acb4a0) was refused - the reason is the line above",
            static_cast<unsigned long long>(kIdClauseCreator));
        return false;
    }
    Log(0, "detour installed: clause creator 0x%llx (id %llu), trampoline %p",
        static_cast<unsigned long long>(creator),
        static_cast<unsigned long long>(kIdClauseCreator), g_creatorHook.trampoline);

    // FUN_14054FC60 is the factory's continuation and holds no vtable slot, so this one detour covers both.
    std::uintptr_t effectFactory = 0;
    ck2net::EffectCallbacks effectCallbacks;
    effectCallbacks.keys = &g_keys;
    effectCallbacks.user = nullptr;
    effectCallbacks.makeEffect = &MakeEffect;
    effectCallbacks.original = &OriginalEffectFactory;
    effectCallbacks.adoptUnknownEffect = &AdoptUnknownEffect;
    effectCallbacks.log = &ClauseLog;
    ck2net::SetEffectCallbacks(effectCallbacks);

    if (!ResolveId(kIdEffectFactory, "the effect factory", effectFactory)) {
        Log(1, "the effect factory is not resolvable - no effect key can be built in this load");
    } else if (!g_trampoline->InstallByID(g_handle, kIdEffectFactory,
                                          reinterpret_cast<void*>(&ck2net::EffectFactoryHook),
                                          &g_effectHook)) {
        Log(1, "the detour at id %llu (0x140544c50) was refused - the reason is the line above; "
               "no effect key can be built in this load",
            static_cast<unsigned long long>(kIdEffectFactory));
    } else {
        Log(0, "detour installed: effect factory 0x%llx (id %llu), trampoline %p",
            static_cast<unsigned long long>(effectFactory),
            static_cast<unsigned long long>(kIdEffectFactory), g_effectHook.trampoline);
    }

    ck2net::InstallScreenshotD3d();

    InstallSpriteGfxHelper();

    InstallSpriteAnimTick();

    InstallContentWindow();

    // Configure never runs at Load: it would run before the script parse and number the host's namespaces ahead of it.
    g_registrationStart = GetTickCount64();
    const RegistryProbe probe = g_registryProbe.load(std::memory_order_acquire);
    DeferRegistration(probe != nullptr ? probe(nullptr) : ck2se::RegistrySignal{});
    return true;
}
