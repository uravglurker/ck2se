// GENERATED FILE - do not edit. Regenerate with: dotnet tools/Ck2se/Tools/bin/Release/net10.0/Ck2se.Tools.dll gen-abi
//
// Source: ck2net/gen/abi.csv
//   sha256 c358edbad9dea1339d8a51371e5325994447b5b733a0f177b2e4874a7e0146f6; 229 table words, ABI version 115, 1832 bytes on x64.
//
// Include inside the owning namespace. The table is append-only: a new entry goes at the
// end of abi.csv and never between two existing rows.

constexpr int kAbiTableVersion = 115;
constexpr int kAbiTableWords = 229;
constexpr int kAbiTableBytes = 1832;
constexpr int kAbiEntryCount = 228;

// One typedef per distinct native signature. A new ABI row names its typedef in abi.csv.
using RegisterFn = unsigned char(__cdecl*)(const char* name, int valueKind, void* body, void* state);
using IntFn = int(__cdecl*)(void* character);
using ByteFn = unsigned char(__cdecl*)(void* character);
using LongFn = std::int64_t(__cdecl*)(void* character);
using ByteNameFn = unsigned char(__cdecl*)(void* character, const char* name);
using IntNameFn = int(__cdecl*)(void* character, const char* name);
using VoidNameIntFn = void(__cdecl*)(void* character, const char* name, int value);
using VoidNameFn = void(__cdecl*)(void* character, const char* name);
using VoidDoubleFn = void(__cdecl*)(void* character, double value);
using OpinionFn = int(__cdecl*)(void* character, void* other);
using RandomFn = int(__cdecl*)(void* character, int minimum, int maximum);
using CheckFn = unsigned char(__cdecl*)(void* character, const char* text);
using ScriptFn = void(__cdecl*)(void* character, const char* text);
using ScopeFn = void*(__cdecl*)(void* character);
using LogFn = void(__cdecl*)(int level, const unsigned char* text, int length);
using RegisterDecisionFn = unsigned char(__cdecl*)(const char* name, void* potentialBody, void* potentialState, void* allowBody, void* allowState, void* effectBody, void* effectState);
using RegisterEventFn = unsigned char(__cdecl*)(const char* name, const char* title, const char* desc, void* triggerBody, void* triggerState, int hideWindow, const EventOptionSpec* options, int optionCount);
using FireEventFn = unsigned char(__cdecl*)(const char* name, void* character);
using ScopeLinkFn = int(__cdecl*)(void* scope, const char* key, void** outObject, int* outKind);
using ContainerCountFn = int(__cdecl*)(void* character, int container);
using ContainerStepFn = int(__cdecl*)(void* character, int container, int index, void** outElement);
using TitleRankFn = int(__cdecl*)(void* title);
using IsValidScopeFn = unsigned char(__cdecl*)(void* object, int kind);
using BaseReadFn = int(__cdecl*)(void* object, int entity, int member, int witness, std::int64_t* outValue);
using BaseWriteFn = int(__cdecl*)(void* object, int entity, int member, int witness, std::int64_t value);
using TraitSetFn = int(__cdecl*)(void* character, int index, int* outId);
using ReligionOfFn = int(__cdecl*)(void* character, int kind, int* outId, void** outObject, void** outGroup);
using ReligionNameFn = int(__cdecl*)(void* object, int nameKind, char* buffer, int capacity);
using ReligionNamedFn = int(__cdecl*)(const char* name, int nameKind, void** outObject);
using CultureOfFn = int(__cdecl*)(void* character, void** outObject);
using CultureNameFn = int(__cdecl*)(void* object, char* buffer, int capacity);
using CultureNamedFn = int(__cdecl*)(const char* name, void** outObject);
using TitleGetFn = int(__cdecl*)(int id, void** outTitle);
using TitleNameFn = int(__cdecl*)(void* title, char* buffer, int capacity);
using TitleIdFn = int(__cdecl*)(void* title);
using AddModifierFn = unsigned char(__cdecl*)(void* character, const char* name, int days, unsigned char hidden);
using RemoveModifiersFn = unsigned char(__cdecl*)(void* character);
using DeclareContentFn = int(__cdecl*)(const char* kind, const char* modId, const char* name, int order, int hasOrder, const ck2net::content::DeclaredField* fields, int fieldCount);
using TitleHolderFn = void*(__cdecl*)(void* title);
using TraitNamedFn = int(__cdecl*)(const char* name, int* outId, void** outTrait);
using HasTraitIdFn = unsigned char(__cdecl*)(void* character, int id);
using ReligionIdFn = int(__cdecl*)(void* object);
using WorldSourceCountFn = int(__cdecl*)(int source, const char* caller);
using WorldSourceStepFn = int(__cdecl*)(int source, int index, int* outId);
using CharacterByIdFn = int(__cdecl*)(int id, void** outCharacter);
using SetEventTimeFn = unsigned char(__cdecl*)(const char* name, int timeKind, int timeDays);
using SetEventTimeModifiersFn = unsigned char(__cdecl*)(const char* name, const EventTimeModifierSpec* specs, int count);
using SetDecisionExtraFn = unsigned char(__cdecl*)(const char* name, int slotKind, float factor, void* body, void* state, const EventTimeModifierSpec* specs, int count);
using SetEventOptionScoreFn = unsigned char(__cdecl*)(const char* name, int optionIndex, float factor, void* body, void* state, const EventTimeModifierSpec* specs, int count);
using TitleProvinceFn = int(__cdecl*)(void* title);
using RegisterActionFn = unsigned char(__cdecl*)(const char* name, void* body, void* state);
using RegisterEventNamespaceFn = int(__cdecl*)(const char* name);
using RegisterEventAtFn = unsigned char(__cdecl*)(const char* name, const char* namespaceName, int ordinal, const char* title, const char* desc, void* triggerBody, void* triggerState, int hideWindow, const EventOptionSpec* options, int optionCount);
using SetEffectTooltipFn = unsigned char(__cdecl*)(const char* name, int optionIndex, int shape, const char* textKey);
using TitleHasBuildingFn = unsigned char(__cdecl*)(void* title, const char* name);
using SetEventImmediateFn = unsigned char(__cdecl*)(const char* name, void* body, void* state);
using RegisterBuildingFn = unsigned char(__cdecl*)(const char* kind, const char* modId, const char* name, int order, int hasOrder, const ck2net::content::DeclaredField* fields, int fieldCount, void* potentialBody, void* potentialState, void* triggerBody, void* triggerState);
using FireEventDelayedFn = unsigned char(__cdecl*)(const char* name, void* character, int days, int random);
using SaveEventTargetFn = unsigned char(__cdecl*)(void* object, const char* name, int kind);
using ResolveEventTargetFn = void*(__cdecl*)(void* character, const char* name, int* outKind);
using ByteOtherFn = unsigned char(__cdecl*)(void* character, void* other);
using SetEventKindFn = unsigned char(__cdecl*)(const char* name, int kind);
using SetEventVisualsFn = unsigned char(__cdecl*)(const char* name, const char* picture, const char* border);
using SetDecisionIconFn = unsigned char(__cdecl*)(const char* name, const char* icon);
using AddOpinionFn = unsigned char(__cdecl*)(void* character, void* other, const char* modifier, int value, int years, int months);
using RelationWriteFn = void(__cdecl*)(void* character, void* other);
using ByteNameValueFn = unsigned char(__cdecl*)(void* character, const char* name, const char* value);
using PlotRevealFn = void(__cdecl*)(void* character, void* discoverer);
using FireEventFromFn = unsigned char(__cdecl*)(const char* name, void* character, void* from);
using ByteProvinceFn = unsigned char(__cdecl*)(void* character, int province);
using RegisterMinorTitleFn = unsigned char(__cdecl*)(const char* kind, const char* modId, const char* name, int order, int hasOrder, const ck2net::content::DeclaredField* fields, int fieldCount, void* holdBody, void* holdState, void* grantBody, void* grantState, void* gainBody, void* gainState, void* loseBody, void* loseState);
using IntByteFn = unsigned char(__cdecl*)(void* character, int value);
using SetEventTriggeredOnlyFn = unsigned char(__cdecl*)(const char* name, int triggeredOnly);
using DeathFn = unsigned char(__cdecl*)(void* character, const char* reason, void* killer);
using AddProvinceModifierFn = unsigned char(__cdecl*)(int provinceId, const char* name, int days);
using RemoveProvinceModifierFn = unsigned char(__cdecl*)(int provinceId, const char* name);
using CreateCharacterFn = void*(__cdecl*)(void* character, const ck2net::CreateCharacterSpec* spec);
using ProvinceTechLevelFn = int(__cdecl*)(int provinceId, const char* name);
using TitleAddBuildingFn = unsigned char(__cdecl*)(void* title, const char* name);
using TitleRemoveBuildingFn = unsigned char(__cdecl*)(void* title, const char* name);
using CharacterImprisonFn = unsigned char(__cdecl*)(void* character);
using AddModifierInheritFn = unsigned char(__cdecl*)(void* character, const char* name, int days, unsigned char hidden, unsigned char inherit);
using ScaledWealthFn = unsigned char(__cdecl*)(void* character, int thousandths);
using ScaledWealthIsFn = unsigned char(__cdecl*)(void* character, int thousandths);
using RegisterDecisionScopedFn = unsigned char(__cdecl*)(const char* name, void* potentialBody, void* potentialState, void* allowBody, void* allowState, void* effectBody, void* effectState, const DecisionScopeSpec* spec);
using AddActionEventFn = unsigned char(__cdecl*)(const char* actionName, const char* eventName);
using ByteNameIntFn = unsigned char(__cdecl*)(void* character, const char* name, int value);
using RegisterDefinedTextFn = unsigned char(__cdecl*)(const char* kind, const char* modId, const char* name, const DefinedTextEntrySpec* entries, int entryCount, const char* fallbackKey, unsigned char random);
using ProvinceCultureFn = int(__cdecl*)(int provinceId, void** outObject);
using ProvinceReligionFn = int(__cdecl*)(int provinceId, int* outId, void** outObject, void** outGroup);
using ByteFlagFn = unsigned char(__cdecl*)(void* character, unsigned char value);
using SetDecisionFieldsFn = unsigned char(__cdecl*)(const char* name, const char* filter, const char* aiTargetFilter, const char* buttonName);
using SetEffectStatementsFn = unsigned char(__cdecl*)(const char* name, int optionIndex, const EffectStatementSpec* statements, int count);
using RegisterOverrideFn = unsigned char(__cdecl*)(const char* name, int wrap, void* body, void* state);
using CallOriginalTriggerFn = unsigned char(__cdecl*)(void);
using CallOriginalEffectFn = void(__cdecl*)(void);
using SetGameThreadExecutorFn = void(__cdecl*)(void* executor);
using QueueGameThreadWorkFn = int(__cdecl*)(void* item);
using ReadGameStatusFn = unsigned char(__cdecl*)(int* values, char* nameUtf8, int nameCapacity);
using FireEventForPlayerFn = unsigned char(__cdecl*)(const char* name, int* outEventId, int* outCharacterId);
using GameTimeWriteFn = unsigned char(__cdecl*)(const int* request, int* reply);
using GetSaveDirectoryFn = int(__cdecl*)(char* buffer, int capacity);
using LoadSaveFn = unsigned char(__cdecl*)(const char* relativePathUtf8, int* outPhase);
using LauncherPlayFn = unsigned char(__cdecl*)(void);
using ReadActiveSaveDirectoryFn = int(__cdecl*)(char* buffer, int capacity);
using CaptureScreenshotFn = unsigned char(__cdecl*)(int op, int jobId, int mode, const char* pathUtf8, int* out);
using ReadActiveEventsFn = unsigned char(__cdecl*)(void* outBuffer, int outCapacity, int* outWrittenBytes, int* outEventCount);
using SelectActiveEventOptionFn = unsigned char(__cdecl*)(const char* tokenUtf8, int displayOptionIndex);
using ArmFrontendLaunchFn = unsigned char(__cdecl*)(void);
using LoadSaveWithPlayerFn = unsigned char(__cdecl*)(const char* relativePathUtf8, int playerType, int playerId, int* outPhase);
using ReadDecisionsFn = unsigned char(__cdecl*)(void* outBuffer, int outCapacity, int* outWrittenBytes, int* outDecisionCount, int characterId);
using TakeDecisionFn = unsigned char(__cdecl*)(const char* nameUtf8, int targetCharacterId, int* outCharacterId, int* outTargetId);
using ReadCharacterFn = unsigned char(__cdecl*)(int characterId, void* outBuffer, int outCapacity, int* outWrittenBytes);
using ReadTitleFn = unsigned char(__cdecl*)(int titleId, int capital, void* outBuffer, int outCapacity, int* outWrittenBytes);
using SetTitleBuildingFn = unsigned char(__cdecl*)(int titleId, int capital, const char* buildingUtf8, int add, int* outTitleId, int* outPresent);
using ReadRulersFn = unsigned char(__cdecl*)(const char* governmentUtf8, int independent, int limit, void* outBuffer, int outCapacity, int* outWrittenBytes);
using PlayCharacterFn = unsigned char(__cdecl*)(int characterId, int* outCharacterId);
using FireEventForCharacterFn = unsigned char(__cdecl*)(const char* name, int characterId, int* outEventId, int* outCharacterId);
using ReadContentFn = unsigned char(__cdecl*)(const char* kindUtf8, void* outBuffer, int outCapacity, int* outWrittenBytes);
using ReadGameRulesFn = unsigned char(__cdecl*)(const char* nameUtf8, void* outBuffer, int outCapacity, int* outWrittenBytes);
using ReadDlcFn = unsigned char(__cdecl*)(const char* nameUtf8, void* outBuffer, int outCapacity, int* outWrittenBytes);
using ConsoleCommandFn = unsigned char(__cdecl*)(const char* commandUtf8, char* outputUtf8, int outputCapacity, int* outOutputBytes);
using MinorTitleRouteFn = unsigned char(__cdecl*)(int operation, int characterId, const char* titleUtf8, int grant, void* outBuffer, int outCapacity, int* outWrittenBytes, int* outOrdinal, int* outHeld);
using ReadCharacterOpinionFn = unsigned char(__cdecl*)(int characterId, int otherId, void* outBuffer, int outCapacity, int* outWrittenBytes);
using SetDecisionHighPriorityFn = unsigned char(__cdecl*)(const char* name, int highPriority);
using QuitGameFn = unsigned char(__cdecl*)(int op);
using ReturnToMenuFn = unsigned char(__cdecl*)(void);
using FireEventWithControllerFn = unsigned char(__cdecl*)(const char* name, int characterId, int controller, int* outEventId, int* outCharacterId);
using SetDecisionConditionTooltipFn = unsigned char(__cdecl*)(const char* name, const char* textKey);
using PushCharacterScopeFn = void*(__cdecl*)(void* character, const char* modId);
using PopCharacterScopeFn = void(__cdecl*)(void* token);
using RegisterJobTitleFn = unsigned char(__cdecl*)(const char* kind, const char* modId, const char* name, int order, int hasOrder, const ck2net::content::DeclaredField* fields, int fieldCount, void* allowBody, void* allowState, void* dismissBody, void* dismissState, void* gainBody, void* gainState, void* loseBody, void* loseState, void* retireBody, void* retireState, void* deathBody, void* deathState);
using SetDefinitionClauseFn = unsigned char(__cdecl*)(const char* kind, const char* modId, const char* name, const char* field, int mode, void* body, void* state);
using SetLawClauseFn = unsigned char(__cdecl*)(const char* modId, const char* name, int slot, float factor, void* body, void* state, const EventTimeModifierSpec* specs, int count, int yesThreshold, int showMaybe);
using SetSuccessionVotingBlockFn = unsigned char(__cdecl*)(const char* modId, const char* name, int slot, int factor, int hasMaxAmount, int maxAmount, void* body, void* state, const EventTimeModifierSpec* specs, int count);
using SetSuccessionVotingStancesFn = unsigned char(__cdecl*)(const char* modId, const char* name, const SuccessionVotingStanceSpec* stances, int count);
using RegisterScoreValueFn = unsigned char(__cdecl*)(const char* name, int mode, void* body, void* state);
using HasScoreValueFn = unsigned char(__cdecl*)(const char* name);
using ReadContentFieldsFn = unsigned char(__cdecl*)(const char* kindUtf8, const char* nameUtf8, void* outBuffer, int outCapacity, int* outWrittenBytes);
using SetContentWeightedBlockFn = unsigned char(__cdecl*)(const char* kind, const char* modId, const char* name, const char* field, int factor, void* body, void* state, const EventTimeModifierSpec* specs, int count);
using SetContentWeightedBlockFloatFn = unsigned char(__cdecl*)(const char* kind, const char* modId, const char* name, const char* field, float factor, void* body, void* state, const EventTimeModifierSpec* specs, int count);
using RegisterDefinedTextV2Fn = unsigned char(__cdecl*)(const char* kind, const char* modId, const char* name, const DefinedTextEntrySpecV2* entries, int entryCount, const char* fallbackText, void* fallbackBody, void* fallbackState, unsigned char random);
using CharacterNameFn = int(__cdecl*)(void* character, char* buffer, int capacity);
using ContentLookupFn = unsigned char(__cdecl*)(const char* kind, const char* name, int* outId);
using SetSaveEventObserverFn = void(__cdecl*)(void* observer);
using DeclareSpriteFn = unsigned char(__cdecl*)(const char* modId, const char* name, const char* sourceUtf8, const ck2net::SpriteOptions* options);
using HasSpriteFn = unsigned char(__cdecl*)(const char* name);
using ReadSpriteOptionsFn = unsigned char(__cdecl*)(const char* nameUtf8, int* outPlayOnShow, int* outLoopCount);
using HasGlobalFlagFn = unsigned char(__cdecl*)(const char* name);
using SetGlobalFlagFn = void(__cdecl*)(const char* name);
using ClearGlobalFlagFn = void(__cdecl*)(const char* name);
using DaysLeftFn = unsigned char(__cdecl*)(void* character, const char* name, int* outDays);
using DurationChangeFn = int(__cdecl*)(void* character, const char* name, int days, int* outDays);
using ArtifactSetFn = int(__cdecl*)(void* character, int index, int* outId, char* outName, int nameCapacity, unsigned char* outActive, unsigned char* outEquipped);
using RegisterModifierProviderFn = unsigned char(__cdecl*)(const char* id, void* body, void* state);

struct Table {
    int Version;
    RegisterFn RegisterTrigger;
    RegisterFn RegisterEffect;
    IntFn GetId;
    ByteFn IsValid;
    IntFn GetAge;
    IntFn GetPiety;
    LongFn GetWealth;
    IntFn GetPrestige;
    ByteFn IsLanded;
    ByteFn InCommand;
    ByteNameFn HasTrait;
    ByteNameFn HasFlag;
    ByteNameFn HasVariable;
    IntNameFn GetVariable;
    VoidNameIntFn AddVariable;
    VoidNameIntFn SetVariable;
    VoidNameFn AddTrait;
    VoidNameFn SetFlag;
    VoidDoubleFn SetWealth;
    OpinionFn OpinionOf;
    RandomFn Random;
    CheckFn Check;
    ScriptFn Do;
    ScopeFn Root;
    ScopeFn From;
    ScopeFn Prev;
    LogFn Log;
    RegisterDecisionFn RegisterDecision;
    RegisterEventFn RegisterEvent;
    FireEventFn FireEvent;
    ScopeLinkFn ScopeLink;
    VoidNameFn ClearFlag;
    ContainerCountFn ContainerCount;
    ContainerStepFn ContainerStep;
    TitleRankFn TitleRank;
    IsValidScopeFn IsValidScope;
    BaseReadFn BaseRead;
    BaseWriteFn BaseWrite;
    IntFn GetLearning;
    IntFn GetMartial;
    IntFn GetTier;
    ByteNameFn HasLaw;
    TraitSetFn TraitSet;
    VoidNameFn RemoveTrait;
    ReligionOfFn ReligionOf;
    ReligionNameFn ReligionName;
    ReligionNamedFn ReligionNamed;
    CultureOfFn CultureOf;
    CultureNameFn CultureName;
    CultureNamedFn CultureNamed;
    TitleGetFn TitleGet;
    TitleNameFn TitleName;
    TitleIdFn TitleId;
    ByteNameFn HasModifier;
    AddModifierFn AddModifier;
    ByteNameFn RemoveModifier;
    RemoveModifiersFn RemoveModifiers;
    DeclareContentFn DeclareContent;
    TitleHolderFn TitleHolder;
    TraitNamedFn TraitNamed;
    HasTraitIdFn HasTraitId;
    ReligionIdFn ReligionId;
    WorldSourceCountFn WorldSourceCount;
    WorldSourceStepFn WorldSourceStep;
    CharacterByIdFn CharacterById;
    SetEventTimeFn SetEventTime;
    SetEventTimeModifiersFn SetEventTimeModifiers;
    SetDecisionExtraFn SetDecisionExtra;
    SetEventOptionScoreFn SetEventOptionScore;
    TitleProvinceFn TitleProvince;
    RegisterActionFn RegisterAction;
    IntFn GetDiplomacy;
    IntFn GetStewardship;
    IntFn GetIntrigue;
    RegisterEventNamespaceFn RegisterEventNamespace;
    RegisterEventAtFn RegisterEventAt;
    SetEffectTooltipFn SetEffectTooltip;
    TitleHasBuildingFn TitleHasBuilding;
    SetEventImmediateFn SetEventImmediate;
    RegisterBuildingFn RegisterBuilding;
    FireEventDelayedFn FireEventDelayed;
    SaveEventTargetFn SaveEventTarget;
    ResolveEventTargetFn ResolveEventTarget;
    ByteFn Married;
    ByteOtherFn SameSex;
    ByteOtherFn OppositeSex;
    ByteFn Ai;
    SetEventKindFn SetEventKind;
    SetEventVisualsFn SetEventVisuals;
    SetDecisionIconFn SetDecisionIcon;
    AddOpinionFn AddOpinion;
    RelationWriteFn AddFriend;
    RelationWriteFn AddRival;
    RelationWriteFn AddLover;
    ByteFn HasHeresies;
    ByteNameFn HasDlc;
    ByteNameValueFn HasGameRule;
    RelationWriteFn AddBetrothal;
    PlotRevealFn RevealPlot;
    FireEventFromFn FireEventFrom;
    ByteOtherFn IsFriend;
    ByteOtherFn IsRival;
    ByteOtherFn IsSibling;
    ByteOtherFn IsLiegeOrAbove;
    ByteProvinceFn IsAtLocation;
    ByteFn IsAlive;
    ByteFn IsPowerfulVassal;
    IntFn LocationProvince;
    ByteOtherFn IsLover;
    ByteFn IsFemale;
    ByteFn IsPatrician;
    ByteFn IsHeretic;
    ByteOtherFn IsCloseRelative;
    ByteOtherFn IsMotherOf;
    RegisterMinorTitleFn RegisterMinorTitle;
    ByteNameFn HasMinorTitle;
    ByteNameFn HasJobTitle;
    ByteNameFn HasPlot;
    IntFn NumOfCountTitles;
    ByteFn Prisoner;
    IntByteFn AddFertility;
    IntByteFn AddMilitaryTechPoints;
    IntByteFn AddEconomyTechPoints;
    IntByteFn AddCultureTechPoints;
    SetEventTriggeredOnlyFn SetEventTriggeredOnly;
    DeathFn Death;
    ByteNameFn GiveNickname;
    AddProvinceModifierFn AddProvinceModifier;
    RemoveProvinceModifierFn RemoveProvinceModifier;
    CreateCharacterFn CreateCharacter;
    ProvinceTechLevelFn ProvinceTechLevel;
    TitleAddBuildingFn TitleAddBuilding;
    TitleRemoveBuildingFn TitleRemoveBuilding;
    CharacterImprisonFn CharacterImprison;
    AddModifierInheritFn AddModifierInherit;
    ScaledWealthFn ScaledWealth;
    ScaledWealthIsFn ScaledWealthIs;
    RegisterDecisionScopedFn RegisterDecisionScoped;
    AddActionEventFn AddActionEvent;
    ByteNameFn SocietyMemberOf;
    IntFn SocietyRank;
    ByteNameIntFn SocietyRankIs;
    RegisterDefinedTextFn RegisterDefinedText;
    ProvinceCultureFn ProvinceCulture;
    ProvinceReligionFn ProvinceReligion;
    ByteOtherFn SetCulture;
    ByteOtherFn SetReligion;
    ByteFlagFn Abdicate;
    ByteFn Banish;
    IntFn ScopeProvince;
    ScopeFn ScopeFromfromTitle;
    SetDecisionFieldsFn SetDecisionFields;
    SetEffectStatementsFn SetEffectStatements;
    RegisterOverrideFn RegisterTriggerOverride;
    RegisterOverrideFn RegisterEffectOverride;
    CallOriginalTriggerFn CallOriginalTrigger;
    CallOriginalEffectFn CallOriginalEffect;
    SetGameThreadExecutorFn SetGameThreadExecutor;
    QueueGameThreadWorkFn QueueGameThreadWork;
    ReadGameStatusFn ReadGameStatus;
    FireEventForPlayerFn FireEventForPlayer;
    GameTimeWriteFn GameTimeWrite;
    GetSaveDirectoryFn GetSaveDirectory;
    LoadSaveFn LoadSave;
    LauncherPlayFn LauncherPlay;
    ReadActiveSaveDirectoryFn ReadActiveSaveDirectory;
    CaptureScreenshotFn CaptureScreenshot;
    ReadActiveEventsFn ReadActiveEvents;
    SelectActiveEventOptionFn SelectActiveEventOption;
    ArmFrontendLaunchFn ArmFrontendLaunch;
    LoadSaveWithPlayerFn LoadSaveWithPlayer;
    ReadDecisionsFn ReadDecisions;
    TakeDecisionFn TakeDecision;
    ReadCharacterFn ReadCharacter;
    ReadTitleFn ReadTitle;
    SetTitleBuildingFn SetTitleBuilding;
    ReadRulersFn ReadRulers;
    PlayCharacterFn PlayCharacter;
    FireEventForCharacterFn FireEventForCharacter;
    ReadContentFn ReadContent;
    ReadGameRulesFn ReadGameRules;
    ReadDlcFn ReadDlc;
    ConsoleCommandFn ConsoleCommand;
    MinorTitleRouteFn MinorTitleRoute;
    ReadActiveEventsFn ReadActiveEventsWithTooltips;
    ReadCharacterOpinionFn ReadCharacterOpinion;
    SetDecisionHighPriorityFn SetDecisionHighPriority;
    ReadDecisionsFn ReadDecisionsWithTooltips;
    QuitGameFn QuitGame;
    ReturnToMenuFn ReturnToMenu;
    FireEventWithControllerFn FireEventWithController;
    SetDecisionConditionTooltipFn SetDecisionConditionTooltip;
    PushCharacterScopeFn PushCharacterScope;
    PopCharacterScopeFn PopCharacterScope;
    RegisterJobTitleFn RegisterJobTitle;
    SetDefinitionClauseFn SetDefinitionClause;
    SetLawClauseFn SetLawClause;
    SetSuccessionVotingBlockFn SetSuccessionVotingBlock;
    SetSuccessionVotingStancesFn SetSuccessionVotingStances;
    RegisterScoreValueFn RegisterScoreValue;
    HasScoreValueFn HasScoreValue;
    ReadContentFieldsFn ReadContentFields;
    SetContentWeightedBlockFn SetContentWeightedBlock;
    SetContentWeightedBlockFloatFn SetContentWeightedBlockFloat;
    RegisterDefinedTextV2Fn RegisterDefinedTextV2;
    CharacterNameFn CharacterName;
    ScopeFn CharacterPrimaryTitle;
    ContentLookupFn ContentLookup;
    SetSaveEventObserverFn SetSaveEventObserver;
    DeclareSpriteFn DeclareSprite;
    HasSpriteFn HasSprite;
    ReadSpriteOptionsFn ReadSpriteOptions;
    HasGlobalFlagFn HasGlobalFlag;
    SetGlobalFlagFn SetGlobalFlag;
    ClearGlobalFlagFn ClearGlobalFlag;
    DaysLeftFn ModifierDaysLeft;
    DurationChangeFn ModifierReduceDays;
    DurationChangeFn ModifierExtendDays;
    DaysLeftFn FlagDaysLeft;
    VoidNameIntFn SetTimedFlag;
    DurationChangeFn ReduceFlagDays;
    DurationChangeFn ExtendFlagDays;
    ByteNameFn HasArtifact;
    ByteNameFn AddArtifact;
    ByteNameFn DestroyArtifact;
    ArtifactSetFn ArtifactSet;
    RegisterModifierProviderFn RegisterModifierProvider;
    ByteFn InvalidateModifiers;
};

// 1 when every function word is set: a missing mirror assignment is refused rather than called.
inline bool AbiTableComplete(const Table& table) {
    return table.RegisterTrigger != nullptr &&
           table.RegisterEffect != nullptr &&
           table.GetId != nullptr &&
           table.IsValid != nullptr &&
           table.GetAge != nullptr &&
           table.GetPiety != nullptr &&
           table.GetWealth != nullptr &&
           table.GetPrestige != nullptr &&
           table.IsLanded != nullptr &&
           table.InCommand != nullptr &&
           table.HasTrait != nullptr &&
           table.HasFlag != nullptr &&
           table.HasVariable != nullptr &&
           table.GetVariable != nullptr &&
           table.AddVariable != nullptr &&
           table.SetVariable != nullptr &&
           table.AddTrait != nullptr &&
           table.SetFlag != nullptr &&
           table.SetWealth != nullptr &&
           table.OpinionOf != nullptr &&
           table.Random != nullptr &&
           table.Check != nullptr &&
           table.Do != nullptr &&
           table.Root != nullptr &&
           table.From != nullptr &&
           table.Prev != nullptr &&
           table.Log != nullptr &&
           table.RegisterDecision != nullptr &&
           table.RegisterEvent != nullptr &&
           table.FireEvent != nullptr &&
           table.ScopeLink != nullptr &&
           table.ClearFlag != nullptr &&
           table.ContainerCount != nullptr &&
           table.ContainerStep != nullptr &&
           table.TitleRank != nullptr &&
           table.IsValidScope != nullptr &&
           table.BaseRead != nullptr &&
           table.BaseWrite != nullptr &&
           table.GetLearning != nullptr &&
           table.GetMartial != nullptr &&
           table.GetTier != nullptr &&
           table.HasLaw != nullptr &&
           table.TraitSet != nullptr &&
           table.RemoveTrait != nullptr &&
           table.ReligionOf != nullptr &&
           table.ReligionName != nullptr &&
           table.ReligionNamed != nullptr &&
           table.CultureOf != nullptr &&
           table.CultureName != nullptr &&
           table.CultureNamed != nullptr &&
           table.TitleGet != nullptr &&
           table.TitleName != nullptr &&
           table.TitleId != nullptr &&
           table.HasModifier != nullptr &&
           table.AddModifier != nullptr &&
           table.RemoveModifier != nullptr &&
           table.RemoveModifiers != nullptr &&
           table.DeclareContent != nullptr &&
           table.TitleHolder != nullptr &&
           table.TraitNamed != nullptr &&
           table.HasTraitId != nullptr &&
           table.ReligionId != nullptr &&
           table.WorldSourceCount != nullptr &&
           table.WorldSourceStep != nullptr &&
           table.CharacterById != nullptr &&
           table.SetEventTime != nullptr &&
           table.SetEventTimeModifiers != nullptr &&
           table.SetDecisionExtra != nullptr &&
           table.SetEventOptionScore != nullptr &&
           table.TitleProvince != nullptr &&
           table.RegisterAction != nullptr &&
           table.GetDiplomacy != nullptr &&
           table.GetStewardship != nullptr &&
           table.GetIntrigue != nullptr &&
           table.RegisterEventNamespace != nullptr &&
           table.RegisterEventAt != nullptr &&
           table.SetEffectTooltip != nullptr &&
           table.TitleHasBuilding != nullptr &&
           table.SetEventImmediate != nullptr &&
           table.RegisterBuilding != nullptr &&
           table.FireEventDelayed != nullptr &&
           table.SaveEventTarget != nullptr &&
           table.ResolveEventTarget != nullptr &&
           table.Married != nullptr &&
           table.SameSex != nullptr &&
           table.OppositeSex != nullptr &&
           table.Ai != nullptr &&
           table.SetEventKind != nullptr &&
           table.SetEventVisuals != nullptr &&
           table.SetDecisionIcon != nullptr &&
           table.AddOpinion != nullptr &&
           table.AddFriend != nullptr &&
           table.AddRival != nullptr &&
           table.AddLover != nullptr &&
           table.HasHeresies != nullptr &&
           table.HasDlc != nullptr &&
           table.HasGameRule != nullptr &&
           table.AddBetrothal != nullptr &&
           table.RevealPlot != nullptr &&
           table.FireEventFrom != nullptr &&
           table.IsFriend != nullptr &&
           table.IsRival != nullptr &&
           table.IsSibling != nullptr &&
           table.IsLiegeOrAbove != nullptr &&
           table.IsAtLocation != nullptr &&
           table.IsAlive != nullptr &&
           table.IsPowerfulVassal != nullptr &&
           table.LocationProvince != nullptr &&
           table.IsLover != nullptr &&
           table.IsFemale != nullptr &&
           table.IsPatrician != nullptr &&
           table.IsHeretic != nullptr &&
           table.IsCloseRelative != nullptr &&
           table.IsMotherOf != nullptr &&
           table.RegisterMinorTitle != nullptr &&
           table.HasMinorTitle != nullptr &&
           table.HasJobTitle != nullptr &&
           table.HasPlot != nullptr &&
           table.NumOfCountTitles != nullptr &&
           table.Prisoner != nullptr &&
           table.AddFertility != nullptr &&
           table.AddMilitaryTechPoints != nullptr &&
           table.AddEconomyTechPoints != nullptr &&
           table.AddCultureTechPoints != nullptr &&
           table.SetEventTriggeredOnly != nullptr &&
           table.Death != nullptr &&
           table.GiveNickname != nullptr &&
           table.AddProvinceModifier != nullptr &&
           table.RemoveProvinceModifier != nullptr &&
           table.CreateCharacter != nullptr &&
           table.ProvinceTechLevel != nullptr &&
           table.TitleAddBuilding != nullptr &&
           table.TitleRemoveBuilding != nullptr &&
           table.CharacterImprison != nullptr &&
           table.AddModifierInherit != nullptr &&
           table.ScaledWealth != nullptr &&
           table.ScaledWealthIs != nullptr &&
           table.RegisterDecisionScoped != nullptr &&
           table.AddActionEvent != nullptr &&
           table.SocietyMemberOf != nullptr &&
           table.SocietyRank != nullptr &&
           table.SocietyRankIs != nullptr &&
           table.RegisterDefinedText != nullptr &&
           table.ProvinceCulture != nullptr &&
           table.ProvinceReligion != nullptr &&
           table.SetCulture != nullptr &&
           table.SetReligion != nullptr &&
           table.Abdicate != nullptr &&
           table.Banish != nullptr &&
           table.ScopeProvince != nullptr &&
           table.ScopeFromfromTitle != nullptr &&
           table.SetDecisionFields != nullptr &&
           table.SetEffectStatements != nullptr &&
           table.RegisterTriggerOverride != nullptr &&
           table.RegisterEffectOverride != nullptr &&
           table.CallOriginalTrigger != nullptr &&
           table.CallOriginalEffect != nullptr &&
           table.SetGameThreadExecutor != nullptr &&
           table.QueueGameThreadWork != nullptr &&
           table.ReadGameStatus != nullptr &&
           table.FireEventForPlayer != nullptr &&
           table.GameTimeWrite != nullptr &&
           table.GetSaveDirectory != nullptr &&
           table.LoadSave != nullptr &&
           table.LauncherPlay != nullptr &&
           table.ReadActiveSaveDirectory != nullptr &&
           table.CaptureScreenshot != nullptr &&
           table.ReadActiveEvents != nullptr &&
           table.SelectActiveEventOption != nullptr &&
           table.ArmFrontendLaunch != nullptr &&
           table.LoadSaveWithPlayer != nullptr &&
           table.ReadDecisions != nullptr &&
           table.TakeDecision != nullptr &&
           table.ReadCharacter != nullptr &&
           table.ReadTitle != nullptr &&
           table.SetTitleBuilding != nullptr &&
           table.ReadRulers != nullptr &&
           table.PlayCharacter != nullptr &&
           table.FireEventForCharacter != nullptr &&
           table.ReadContent != nullptr &&
           table.ReadGameRules != nullptr &&
           table.ReadDlc != nullptr &&
           table.ConsoleCommand != nullptr &&
           table.MinorTitleRoute != nullptr &&
           table.ReadActiveEventsWithTooltips != nullptr &&
           table.ReadCharacterOpinion != nullptr &&
           table.SetDecisionHighPriority != nullptr &&
           table.ReadDecisionsWithTooltips != nullptr &&
           table.QuitGame != nullptr &&
           table.ReturnToMenu != nullptr &&
           table.FireEventWithController != nullptr &&
           table.SetDecisionConditionTooltip != nullptr &&
           table.PushCharacterScope != nullptr &&
           table.PopCharacterScope != nullptr &&
           table.RegisterJobTitle != nullptr &&
           table.SetDefinitionClause != nullptr &&
           table.SetLawClause != nullptr &&
           table.SetSuccessionVotingBlock != nullptr &&
           table.SetSuccessionVotingStances != nullptr &&
           table.RegisterScoreValue != nullptr &&
           table.HasScoreValue != nullptr &&
           table.ReadContentFields != nullptr &&
           table.SetContentWeightedBlock != nullptr &&
           table.SetContentWeightedBlockFloat != nullptr &&
           table.RegisterDefinedTextV2 != nullptr &&
           table.CharacterName != nullptr &&
           table.CharacterPrimaryTitle != nullptr &&
           table.ContentLookup != nullptr &&
           table.SetSaveEventObserver != nullptr &&
           table.DeclareSprite != nullptr &&
           table.HasSprite != nullptr &&
           table.ReadSpriteOptions != nullptr &&
           table.HasGlobalFlag != nullptr &&
           table.SetGlobalFlag != nullptr &&
           table.ClearGlobalFlag != nullptr &&
           table.ModifierDaysLeft != nullptr &&
           table.ModifierReduceDays != nullptr &&
           table.ModifierExtendDays != nullptr &&
           table.FlagDaysLeft != nullptr &&
           table.SetTimedFlag != nullptr &&
           table.ReduceFlagDays != nullptr &&
           table.ExtendFlagDays != nullptr &&
           table.HasArtifact != nullptr &&
           table.AddArtifact != nullptr &&
           table.DestroyArtifact != nullptr &&
           table.ArtifactSet != nullptr &&
           table.RegisterModifierProvider != nullptr &&
           table.InvalidateModifiers != nullptr;
}
