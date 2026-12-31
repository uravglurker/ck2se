// The character accessors over those fixtures.
#include "ck2net_plugin_test_fixture.h"
#include "ck2net_active_events.h"

#include <limits>

namespace ck2net_test {

namespace {

// Stand-in characters and a realm for the clauses that walk a link: a pair, a three-step liege
// chain and a province object the location getter answers.
alignas(8) unsigned char s_pairOther[0x1F0];
alignas(8) unsigned char s_pairOtherRecord[0xD70];
alignas(8) unsigned char s_liegeNext[0x1F0];
alignas(8) unsigned char s_liegeNextRecord[0xD70];
alignas(8) unsigned char s_liegeWrap[0x20];
alignas(8) unsigned char s_liegeRealm[0x60];
alignas(8) unsigned char s_liegeTitle[0x400];
alignas(8) void* s_liegeTitles[1];
alignas(8) unsigned char s_courtier[0x1F0];
alignas(8) unsigned char s_courtierRecord[0xD70];
alignas(8) unsigned char s_province[0x100];
// The dynamic-token society check's interned name, kept off the stack so the test function keeps
// no C++ object with a destructor beside its __try blocks.
std::string s_dynamicSocietyName = "military_knights";

void FillStandInCharacter(void* character, void* record, unsigned int id) {
    std::memset(character, 0, 0x1F0);
    std::memset(record, 0, 0xD70);
    Place(character, ck2net::kCharacterValidityFlagsOffset,
          static_cast<unsigned char>(ck2net::kCharacterValidBit));
    Place(character, ck2net::kCharacterIdOffset, id);
    Place(character, ck2net::kCharacterRecordOffset, record);
}

// The realm's own IsValid (+0x30), the virtual the three techpoint bodies call before writing.
unsigned char __cdecl ValidRealm(void*) { return 1; }
unsigned char __cdecl InvalidRealm(void*) { return 0; }

// Active-event runtime sessionPointers that answers inGame with unreadable world/idler cells,
// so the shared event-wait read fails closed to unknown.
int FaultingSessionPointers(void** outWorld, void** outIdler) {
    if (outWorld != nullptr) *outWorld = reinterpret_cast<void*>(0x10);
    if (outIdler != nullptr) *outIdler = reinterpret_cast<void*>(0x10);
    return 3;
}

// POST /game/load's engine calls: the loader takes (world, std::string* path), the two post-load
// steps take world. The probe records the order, the world and the path, and can fault.
struct SaveLoadProbe {
    void* world = nullptr;
    std::string path;
    std::string order;
    int loadCalls = 0;
    int postLoadCalls = 0;
    int applyPlayersCalls = 0;
    int reassignCalls = 0;
    bool faultLoad = false;
    bool faultPostLoad = false;
    bool faultApplyPlayers = false;
    bool faultReassign = false;
};
SaveLoadProbe g_saveLoadProbe;

// ArmFrontendLaunch's launch-session setup (0x14075DED0#L96-L152): allocation, ctor
// ("Launch", "localhost") and the frontend installer. The probe records the order, the strings
// the ctor reads (engine std::string layout) and the frontend/session, and can fault.
struct LaunchSessionProbe {
    std::string order;
    void* frontend = nullptr;
    void* session = nullptr;
    std::string name;
    std::string host;
    int allocateCalls = 0;
    int createCalls = 0;
    int installCalls = 0;
    int freeCalls = 0;
    bool faultCreate = false;
    bool faultInstall = false;
};
LaunchSessionProbe g_launchSessionProbe;
alignas(16) unsigned char g_launchSessionBuffer[0x3f8] = {};

// ArmFrontendLaunch's RNG-state seed call (0x1407CE150): reads the seed at +0x80 and counter at
// +0x84 from the command-shaped block and can fault.
struct RandomStateSeedProbe {
    int calls = 0;
    unsigned int seed = 0;
    unsigned int counter = 0xffffffffu;
    bool fault = false;
};
RandomStateSeedProbe g_randomStateSeedProbe;

void __cdecl StandInRandomStateSeed(void* command) {
    ++g_randomStateSeedProbe.calls;
    g_launchSessionProbe.order += "seed;";
    if (g_randomStateSeedProbe.fault) *reinterpret_cast<volatile int*>(16) = 1;
    if (command != nullptr) {
        std::memcpy(&g_randomStateSeedProbe.seed, static_cast<unsigned char*>(command) + 0x80, 4);
        std::memcpy(&g_randomStateSeedProbe.counter, static_cast<unsigned char*>(command) + 0x84,
                    4);
    }
}

void* __cdecl StandInLaunchSessionAllocate(std::size_t size) {
    ++g_launchSessionProbe.allocateCalls;
    g_launchSessionProbe.order += "allocate;";
    return size == sizeof(g_launchSessionBuffer) ? g_launchSessionBuffer : nullptr;
}

void __cdecl StandInLaunchSessionFree(void* pointer) {
    ++g_launchSessionProbe.freeCalls;
    g_launchSessionProbe.order += "free;";
    if (pointer != g_launchSessionBuffer) *reinterpret_cast<volatile int*>(16) = 1;
}

void* __cdecl StandInLaunchSessionCreate(void* session, void* nameObject, void* hostObject) {
    ++g_launchSessionProbe.createCalls;
    g_launchSessionProbe.order += "create;";
    if (g_launchSessionProbe.faultCreate) *reinterpret_cast<volatile int*>(16) = 1;
    g_launchSessionProbe.session = session;
    if (nameObject != nullptr)
        g_launchSessionProbe.name = *reinterpret_cast<const std::string*>(nameObject);
    if (hostObject != nullptr)
        g_launchSessionProbe.host = *reinterpret_cast<const std::string*>(hostObject);
    return session;
}

void __cdecl StandInLaunchSessionInstall(void* frontend, void* session) {
    ++g_launchSessionProbe.installCalls;
    g_launchSessionProbe.order += "install;";
    if (g_launchSessionProbe.faultInstall) *reinterpret_cast<volatile int*>(16) = 1;
    g_launchSessionProbe.frontend = frontend;
    g_launchSessionProbe.session = session;
}

std::string g_testActiveUserDirectory;
std::uint32_t TestActiveUserDirectory(char* buffer, std::uint32_t capacity) {
    const std::uint32_t length = static_cast<std::uint32_t>(g_testActiveUserDirectory.size());
    if (buffer == nullptr || capacity <= length) return 0;
    std::memcpy(buffer, g_testActiveUserDirectory.data(), length);
    buffer[length] = '\0';
    return length;
}

std::string g_saveFlowOrder;

void __cdecl StandInSaveLoad(void* world, void* pathObject) {
    if (g_saveLoadProbe.faultLoad) *reinterpret_cast<volatile int*>(16) = 1;
    ++g_saveLoadProbe.loadCalls;
    g_saveLoadProbe.world = world;
    if (pathObject != nullptr)
        g_saveLoadProbe.path = *reinterpret_cast<const std::string*>(pathObject);
    g_saveLoadProbe.order += "load;";
    g_saveFlowOrder += "load;";
}

void __cdecl StandInSavePostLoad(void*) {
    if (g_saveLoadProbe.faultPostLoad) *reinterpret_cast<volatile int*>(16) = 1;
    ++g_saveLoadProbe.postLoadCalls;
    g_saveLoadProbe.order += "post;";
    g_saveFlowOrder += "post;";
}

void __cdecl StandInSaveApplyPlayers(void*) {
    if (g_saveLoadProbe.faultApplyPlayers) *reinterpret_cast<volatile int*>(16) = 1;
    ++g_saveLoadProbe.applyPlayersCalls;
    g_saveLoadProbe.order += "players;";
    g_saveFlowOrder += "players;";
}

void __cdecl StandInSaveReassignControllers(void*) {
    if (g_saveLoadProbe.faultReassign) *reinterpret_cast<volatile int*>(16) = 1;
    ++g_saveLoadProbe.reassignCalls;
    g_saveLoadProbe.order += "controllers;";
    g_saveFlowOrder += "controllers;";
}

// The saved-player restore path (word 172): the controller reset before the load, the
// set_controller command built/executed/destroyed against the loaded character, the inGame
// player/controller passes and the AI control rebuild the launch idler ctor runs.
struct SavePlayerProbe {
    void* world = nullptr;
    int resolveType = 0;
    int resolveId = 0;
    void* resolvedCharacter = nullptr;
    void* builtCommand = nullptr;
    void* builtNewCharacter = nullptr;
    void* builtPreviousCharacter = nullptr;
    int builtLocalPlayerId = -1;
    int buildFlag = -1;
    int buildCalls = 0;
    int executeCalls = 0;
    int destroyCalls = 0;
    int destroyFlag = -1;
    int clearCalls = 0;
    int aiStartCalls = 0;
    bool faultClear = false;
    bool faultAiStart = false;
    bool faultBuild = false;
    bool faultExecute = false;
    // The mainMenu fallback (0x140405660's guard no-op): human record find/ctor/bind/add, the
    // local record read and 0x14078C3C0.
    void* listedRecord = nullptr;
    unsigned char fallbackRecord[0x80] = {};
    unsigned char addedRecord[0x80] = {};
    int recordFindCalls = 0;
    int recordCtorCalls = 0;
    int recordBindCalls = 0;
    int recordAddCalls = 0;
    int recordLocalCalls = 0;
    int setControllerCalls = 0;
    int setControllerKind = -1;
    void* setControllerCharacter = nullptr;
    int ctorLocalId = -1;
    void* boundCharacter = nullptr;
    unsigned int boundType = 0;
    unsigned int boundId = 0;
    bool faultRecordAdd = false;
};
SavePlayerProbe g_savePlayerProbe;
alignas(16) unsigned char g_controllerCommandBuffer[0xb0] = {};
unsigned char g_controllerCommandVtable[0x10] = {};
alignas(16) unsigned char g_fakeSession[0x100] = {};
alignas(16) unsigned char g_fakeUiVtable[0xE8] = {};

void* __cdecl StandInSessionAccessor(void*) { return g_fakeSession; }

void __cdecl StandInControllerCommandDestroy(void*, int deleteFlag) {
    ++g_savePlayerProbe.destroyCalls;
    g_savePlayerProbe.destroyFlag = deleteFlag;
    g_saveFlowOrder += "commandDestroy;";
}

void __cdecl StandInSaveClearControllers(void* world) {
    ++g_savePlayerProbe.clearCalls;
    g_savePlayerProbe.world = world;
    g_saveFlowOrder += "clear;";
    if (g_savePlayerProbe.faultClear) *reinterpret_cast<volatile int*>(16) = 1;
}

void __cdecl StandInSaveAiStart(void*) {
    ++g_savePlayerProbe.aiStartCalls;
    g_saveFlowOrder += "aiStart;";
    if (g_savePlayerProbe.faultAiStart) *reinterpret_cast<volatile int*>(16) = 1;
}

void* __cdecl StandInObjectResolve(const void* key) {
    const auto* pair = static_cast<const int*>(key);
    g_savePlayerProbe.resolveType = pair != nullptr ? pair[0] : 0;
    g_savePlayerProbe.resolveId = pair != nullptr ? pair[1] : 0;
    g_saveFlowOrder += "resolve;";
    return g_savePlayerProbe.resolvedCharacter;
}

void* __cdecl StandInControllerCommandAlloc(std::size_t size) {
    return size == sizeof(g_controllerCommandBuffer) ? g_controllerCommandBuffer : nullptr;
}

void* __cdecl StandInControllerCommandBuild(void* command, void* newCharacter,
                                            void* previousCharacter, int localPlayerId,
                                            unsigned char flag) {
    ++g_savePlayerProbe.buildCalls;
    g_saveFlowOrder += "commandBuild;";
    g_savePlayerProbe.builtCommand = command;
    g_savePlayerProbe.builtNewCharacter = newCharacter;
    g_savePlayerProbe.builtPreviousCharacter = previousCharacter;
    g_savePlayerProbe.builtLocalPlayerId = localPlayerId;
    g_savePlayerProbe.buildFlag = flag;
    if (g_savePlayerProbe.faultBuild) *reinterpret_cast<volatile int*>(16) = 1;
    auto destroy = &StandInControllerCommandDestroy;
    std::memcpy(g_controllerCommandVtable, &destroy, sizeof(destroy));
    void* vtable = g_controllerCommandVtable;
    std::memcpy(command, &vtable, sizeof(vtable));
    return command;
}

void* __cdecl StandInHumanRecordFind(void* world, int localId) {
    ++g_savePlayerProbe.recordFindCalls;
    g_saveFlowOrder += "recordFind;";
    (void)world;
    if (g_savePlayerProbe.listedRecord != nullptr) {
        int id = -1;
        std::memcpy(&id, static_cast<unsigned char*>(g_savePlayerProbe.listedRecord) + 0x30, 4);
        if (id == localId) return g_savePlayerProbe.listedRecord;
    }
    return g_savePlayerProbe.fallbackRecord;
}

void* __cdecl StandInHumanRecordCtor(void* buffer, void* name, int localId) {
    ++g_savePlayerProbe.recordCtorCalls;
    g_saveFlowOrder += "recordCtor;";
    g_savePlayerProbe.ctorLocalId = localId;
    auto* bytes = static_cast<unsigned char*>(buffer);
    if (name != nullptr) std::memcpy(bytes + 0x10, name, 0x20);
    std::memcpy(bytes + 0x30, &localId, 4);
    return buffer;
}

void __cdecl StandInHumanRecordBind(void* record, const void* ref) {
    ++g_savePlayerProbe.recordBindCalls;
    g_saveFlowOrder += "recordBind;";
    void* character = nullptr;
    unsigned int type = 0;
    unsigned int id = 0;
    std::memcpy(&character, ref, 8);
    std::memcpy(&type, static_cast<const unsigned char*>(ref) + 8, 4);
    std::memcpy(&id, static_cast<const unsigned char*>(ref) + 12, 4);
    g_savePlayerProbe.boundCharacter = character;
    g_savePlayerProbe.boundType = type;
    g_savePlayerProbe.boundId = id;
    auto* bytes = static_cast<unsigned char*>(record);
    std::memcpy(bytes + 0x38, &character, 8);
    std::memcpy(bytes + 0x40, &type, 4);
    std::memcpy(bytes + 0x44, &id, 4);
}

void __cdecl StandInHumanRecordAdd(void* world, void* record) {
    ++g_savePlayerProbe.recordAddCalls;
    g_saveFlowOrder += "recordAdd;";
    if (g_savePlayerProbe.faultRecordAdd) *reinterpret_cast<volatile int*>(16) = 1;
    (void)world;
    std::memcpy(g_savePlayerProbe.addedRecord, record, 0x60);
    g_savePlayerProbe.listedRecord = g_savePlayerProbe.addedRecord;
}

void* __cdecl StandInHumanRecordLocal(void* world) {
    ++g_savePlayerProbe.recordLocalCalls;
    g_saveFlowOrder += "recordLocal;";
    (void)world;
    if (g_savePlayerProbe.listedRecord != nullptr) return g_savePlayerProbe.listedRecord;
    return g_savePlayerProbe.fallbackRecord;
}

void __cdecl StandInSaveSetController(void* world, void* character, int kind) {
    ++g_savePlayerProbe.setControllerCalls;
    g_saveFlowOrder += "setController;";
    g_savePlayerProbe.setControllerKind = kind;
    g_savePlayerProbe.setControllerCharacter = character;
    if (kind == 1 && world != nullptr && character != nullptr) {
        std::memcpy(static_cast<unsigned char*>(world) + 0x3f0, &character, sizeof(void*));
    }
}

// The real 0x140405660 returns at its guard (0x140405C3F-L0x140405C67) unless world+0x50C
// (learning scenario), world+0x62A (in-game UI active) or the local human record's +0x54
// download_status >= 1000 is set; the stand-in runs the same guard so the main-menu no-op is
// reproduced instead of mocked away.
void __cdecl StandInControllerCommandExecute(void* command) {
    ++g_savePlayerProbe.executeCalls;
    g_saveFlowOrder += "commandExecute;";
    if (g_savePlayerProbe.faultExecute) *reinterpret_cast<volatile int*>(16) = 1;
    auto* worldBytes = static_cast<unsigned char*>(g_savePlayerProbe.world);
    if (worldBytes != nullptr && g_savePlayerProbe.builtNewCharacter != nullptr) {
        const bool learning = worldBytes[0x50c] != 0;
        const bool uiReady = worldBytes[0x62a] != 0;
        void* local = g_savePlayerProbe.listedRecord != nullptr
                          ? g_savePlayerProbe.listedRecord
                          : static_cast<void*>(g_savePlayerProbe.fallbackRecord);
        int downloadStatus = 0;
        std::memcpy(&downloadStatus, static_cast<unsigned char*>(local) + 0x54, 4);
        if (learning || uiReady || downloadStatus >= 1000) {
            std::memcpy(worldBytes + 0x3f0, &g_savePlayerProbe.builtNewCharacter, sizeof(void*));
            g_saveFlowOrder += "commandApplied;";
        } else {
            g_saveFlowOrder += "commandGuarded;";
        }
    }
    (void)command;
}

// POST /game/launch's Play callback (0x140D7E1A0): records the launcher UI object and makes the
// two writes the real handler makes first (exit flag +0x88 = 1, result +0x30 = 0).
struct LauncherPlayProbe {
    void* uiObject = nullptr;
    int calls = 0;
    bool fault = false;
};
LauncherPlayProbe g_launcherPlayProbe;

void __cdecl StandInLauncherPlay(void* uiObject) {
    ++g_launcherPlayProbe.calls;
    g_launcherPlayProbe.uiObject = uiObject;
    if (g_launcherPlayProbe.fault) *reinterpret_cast<volatile int*>(16) = 1;
    if (uiObject == nullptr) return;
    auto* bytes = static_cast<unsigned char*>(uiObject);
    bytes[0x88] = 1;
    *reinterpret_cast<int*>(bytes + 0x30) = 0;
}

// record+0xb0 -> +8 -> a realm whose first title is in the +0x38..+0x40 vector.
void BindRealm(void* record, unsigned int kind) {
    std::memset(s_liegeWrap, 0, sizeof(s_liegeWrap));
    std::memset(s_liegeRealm, 0, sizeof(s_liegeRealm));
    std::memset(s_liegeTitle, 0, sizeof(s_liegeTitle));
    Place(s_liegeWrap, ck2net::kRealmWrapperObjectOffset,
          static_cast<void*>(s_liegeRealm));
    s_liegeTitles[0] = s_liegeTitle;
    Place(s_liegeRealm, ck2net::kRealmTitleBeginOffset,
          static_cast<void*>(s_liegeTitles));
    Place(s_liegeRealm, ck2net::kRealmTitleEndOffset,
          static_cast<void*>(s_liegeTitles + 1));
    Place(s_liegeTitle, ck2net::kTitleKindOffset, static_cast<int>(kind));
    Place(record, ck2net::kRecordRealmWrapperOffset, static_cast<void*>(s_liegeWrap));
}

}  // namespace

void RunCharacterAccessorTests() {
    std::printf("\n[character accessors: stand-in CCharacter at the proven offsets]\n");

    BuildStandInCharacters();
    BuildCreateCharacterFixtures();


    ck2net::CharacterEngine engine{};    engine.version = ck2net::kCharacterEngineVersion;
    engine.primaryTitle = reinterpret_cast<void*>(&StandInPrimaryTitle);
    engine.resolveNamed = reinterpret_cast<void*>(&StandInResolveNamed);
    engine.traitInsert = reinterpret_cast<void*>(&StandInTraitInsert);
    engine.traitErase = reinterpret_cast<void*>(&StandInTraitErase);
    engine.addWealth = reinterpret_cast<void*>(&StandInAddWealth);
    engine.wealthRemove = reinterpret_cast<void*>(&StandInWealthRemove);
    engine.fertilitySet = reinterpret_cast<void*>(&StandInFertilitySet);
    engine.nicknameSet = reinterpret_cast<void*>(&StandInNicknameSet);
    engine.provinceModifierAdd = reinterpret_cast<void*>(&StandInProvinceModifierAdd);
    engine.provinceModifierRemove = reinterpret_cast<void*>(&StandInProvinceModifierRemove);
    engine.opinion = reinterpret_cast<void*>(&StandInOpinion);
    engine.variableFind = reinterpret_cast<void*>(&StandInVariableFind);
    engine.variableSet = reinterpret_cast<void*>(&StandInVariableSet);
    engine.flagProbe = reinterpret_cast<void*>(&StandInFlagProbe);
    engine.flagIntern = reinterpret_cast<void*>(&StandInFlagIntern);
    engine.flagSet = reinterpret_cast<void*>(&StandInFlagSet);
    engine.flagClear = reinterpret_cast<void*>(&StandInFlagClear);
    engine.titlePoolCell = reinterpret_cast<void*>(&g_titlePoolCell);
    engine.emptyTitleCell = reinterpret_cast<void*>(&g_titleEmptyCell);
    engine.titleRecordVtable = reinterpret_cast<void*>(g_titleRecordClass);
    engine.titleCtitleVtable = reinterpret_cast<void*>(g_titleVtable);
    engine.lawMapFind = reinterpret_cast<void*>(&StandInLawFind);
    engine.buildingRegistry = reinterpret_cast<void*>(&StandInBuildingRegistry);
    FillWorldFixtures();
    engine.worldPointerCell = reinterpret_cast<void*>(&g_worldCell);
    engine.characterById = reinterpret_cast<void*>(&StandInCharacterById);
    engine.currentContext = reinterpret_cast<void*>(&StandInCurrentBodyContext);
    engine.contextCharacter = reinterpret_cast<void*>(&StandInContextCharacter);
    engine.opinionAdd = reinterpret_cast<void*>(&StandInOpinionAdd);
    engine.opinionTypeCell = reinterpret_cast<void*>(&g_opinionTypeObject);
    engine.relationManagerCell = reinterpret_cast<void*>(&g_relationManagerObject);
    engine.relationTypeFind = reinterpret_cast<void*>(&StandInRelationTypeFind);
    engine.addMonths = reinterpret_cast<void*>(&StandInAddMonths);
    engine.addFriend = reinterpret_cast<void*>(&StandInAddFriend);
    engine.addRival = reinterpret_cast<void*>(&StandInAddRival);
    engine.addLover = reinterpret_cast<void*>(&StandInAddLover);
    engine.betroth = reinterpret_cast<void*>(&StandInBetroth);
    engine.divorce = reinterpret_cast<void*>(&StandInDivorce);
    engine.characterPlot = reinterpret_cast<void*>(&StandInCharacterPlot);
    engine.revealPlot = reinterpret_cast<void*>(&StandInRevealPlot);
    engine.pairFriend = reinterpret_cast<void*>(&StandInPairFriend);
    engine.pairRival = reinterpret_cast<void*>(&StandInPairRival);
    engine.characterLocation = reinterpret_cast<void*>(&StandInLocationProvince);
    engine.currentDate = reinterpret_cast<void*>(&StandInCurrentDate);
    engine.powerfulVassal = reinterpret_cast<void*>(&StandInPowerfulVassal);
    engine.inCommand = reinterpret_cast<void*>(&StandInInCommand);
    engine.societyById = reinterpret_cast<void*>(&StandInSocietyById);
    engine.societyMember = reinterpret_cast<void*>(&StandInSocietyMember);
    engine.societyMemberAt = reinterpret_cast<void*>(&StandInSocietyMemberAt);
    engine.tokenNameArray = reinterpret_cast<void*>(g_tier2NameArray);
    engine.tokenNameMax = reinterpret_cast<void*>(&g_tier2NameMaxCell);
    engine.provinceCulture = reinterpret_cast<void*>(&StandInProvinceCulture);
    engine.provinceReligion = reinterpret_cast<void*>(&StandInProvinceReligion);
    engine.characterSetCulture = reinterpret_cast<void*>(&StandInCharacterSetCulture);
    engine.characterSetReligion = reinterpret_cast<void*>(&StandInCharacterSetReligion);
    engine.realmCulture = reinterpret_cast<void*>(&StandInRealmCulture);
    engine.abdicateEffect = reinterpret_cast<void*>(&StandInAbdicateBody);
    engine.banishEffect = reinterpret_cast<void*>(&StandInBanishBody);
    engine.familyPalace = reinterpret_cast<void*>(&StandInFamilyPalace);
    engine.relationKind = reinterpret_cast<void*>(&StandInRelationKind);
    engine.religionRegistry = reinterpret_cast<void*>(&StandInReligionRegistry);
    engine.dlcPresent = reinterpret_cast<void*>(&StandInDlcPresent);
    engine.tokenId = reinterpret_cast<void*>(&StandInTokenId);
    engine.gameRuleSelected = reinterpret_cast<void*>(&StandInGameRuleSelected);
    engine.createCharacter = reinterpret_cast<void*>(&StandInCreateCharacter);
    engine.stringAssign = reinterpret_cast<void*>(&StandInStringAssign);
    engine.dynastySet = reinterpret_cast<void*>(&StandInDynastySet);
    engine.characterFinalise = reinterpret_cast<void*>(&StandInCharacterFinalise);
    engine.dnaInsert = reinterpret_cast<void*>(&StandInDnaInsert);
    engine.dnaMove = reinterpret_cast<void*>(&StandInDnaMove);
    engine.vectorFree = reinterpret_cast<void*>(&StandInDnaVectorFree);
    engine.dynastyRegistryCell = g_dynastyRegistryCell;
    engine.noDynastyCell = g_noDynastyCell;
    engine.log = &TestLog;
    ck2net::Character_Initialize(engine);
    g_logLines.clear();

    FillLiveCharacter();
    void* character = g_character;

    Check(ck2net::CharacterIsValid(character) == 1, "IsValid reads bit 1 of +0x1e9");
    Check(ck2net::CharacterIsValid(nullptr) == 0, "IsValid of a null character is false");

    Check(ck2net::CharacterGetId(character) == 4242, "GetId reads the u32 at +0x14");
    Check(ck2net::CharacterGetAge(character) == 42, "GetAge reads the u16 at +0x1ca");

    Check(ck2net::CharacterGetPrestige(character) == 1500,
          "GetPrestige reads the i32 at record+0x1a4");
    Check(ck2net::CharacterGetPiety(character) == -250,
          "GetPiety reads the i32 at record+0x1a8");
    Check(ck2net::CharacterGetWealth(character) == 100 * ck2net::kWealthUnit,
          "GetWealth reads the raw Q15 int64 at record+0x1b4");

    // 12.5 gold is 12 * 0x8000 + 0x4000: the member reads the fraction and a write keeps it.
    Place(g_record, ck2net::kRecordWealthOffset,
          static_cast<std::int64_t>(12) * ck2net::kWealthUnit + ck2net::kWealthUnit / 2);
    Check(ck2net::CharacterGetWealth(character) == 409600,
          "12.5 gold reads as the raw Q15 value 409600, not 12");
    g_addWealthCalls = 0;
    ck2net::CharacterSetWealth(character, 75.0);
    Check(g_addWealthCalls == 1 && g_addWealthCharacter == character &&
              g_addWealthAmount == static_cast<std::int64_t>(62.5 * 32768.0),
          "SetWealth calls the engine's mutation once with the difference in whole Q15 steps");
    Check(Placed<std::int64_t>(g_record, ck2net::kRecordWealthOffset) == 2457600,
          "12.5 becomes 75.0 exactly: the write replaced the old fraction");
    Check(ck2net::CharacterGetWealth(character) == 2457600,
          "and the getter answers 75.0 gold as 2457600 Q15");
    g_addWealthCalls = 0;
    ck2net::CharacterSetWealth(character, 75.0);
    Check(g_addWealthCalls == 0, "a write of the value already there calls nothing");
    ck2net::CharacterSetWealth(character, 70.0);
    Check(g_addWealthCalls == 1 && g_addWealthAmount == -5 * ck2net::kWealthUnit,
          "a lower value is passed as a negative amount, sign intact");

    // scaled_wealth = X as an effect: the amount is X of the character's yearly income, not a
    // fixed value (0x14055FC20#L58-L66). The multiplier is record+0x1F4 in Q15, written as
    // income(+0x1C4) * 12 (0x1401DC880#L577). Worked example: a 10-gold yearly income is 327680
    // Q15; X = 0.4 is 400 thousandths; value = 327680 * 400 / 32768 = 4000 thousandths = 4 gold;
    // the treasury delta is 4000 * 32768 / 1000 = 131072 Q15. The floor is one gold: at a 1-gold
    // yearly income the same X is 400 thousandths, lifted to 1000 = 32768 Q15.
    Place(g_record, 0x1f4, static_cast<std::int64_t>(10) * ck2net::kWealthUnit);
    Place(g_record, ck2net::kRecordWealthOffset, static_cast<std::int64_t>(0));
    Place(g_record, 0x344, static_cast<std::int64_t>(0));
    g_addWealthCalls = 0;
    g_wealthRemoveCalls = 0;
    g_addWealthCharacter = nullptr;
    Check(ck2net::CharacterScaledWealth(character, 400) == 1 &&
              g_addWealthCalls == 1 && g_addWealthCharacter == character &&
              g_addWealthAmount == static_cast<std::int64_t>(4) * ck2net::kWealthUnit,
          "scaled_wealth 0.4 at a 10-gold yearly income adds 4 gold to the CHARACTER, 131072 Q15 "
          "- the body's rule and the writers' object");
    Check(Placed<std::int64_t>(g_record, 0x344) ==
              static_cast<std::int64_t>(4) * ck2net::kWealthUnit,
          "the same 4 gold accrues at record+0x344, the body's own accumulation (0x14055FC20#L103)");
    g_addWealthCalls = 0;
    g_wealthRemoveRecord = nullptr;
    Check(ck2net::CharacterScaledWealth(character, -400) == 1 &&
              g_wealthRemoveCalls == 1 && g_wealthRemoveReason == 7 &&
              g_wealthRemoveRecord == character &&
              g_wealthRemoveAmount == static_cast<std::int64_t>(4) * ck2net::kWealthUnit,
          "the negative side uses the effect's remove on the CHARACTER, reason 7, same 4 gold");
    Place(g_record, 0x1f4, static_cast<std::int64_t>(1) * ck2net::kWealthUnit);
    g_addWealthCalls = 0;
    Check(ck2net::CharacterScaledWealth(character, 400) == 1 &&
              g_addWealthAmount == ck2net::kWealthUnit,
          "at a 1-gold yearly income the same 0.4 is floored up to one gold (0x14055FC20#L88-L93)");
    Place(g_record, 0x1f4, static_cast<std::int64_t>(0));
    Place(g_record, 0x344, static_cast<std::int64_t>(0));
    g_addWealthCalls = 0;
    Check(ck2net::CharacterScaledWealth(character, 400) == 1 &&
              g_addWealthAmount == ck2net::kWealthUnit,
          "a zero product is still lifted to one gold: 0 < 1000 and max == 0 is the unset test "
          "(0x14055FC20#L89)");
    Check(Placed<std::int64_t>(g_record, 0x344) == ck2net::kWealthUnit,
          "and the accrued total follows the same lift");
    Check(ck2net::CharacterScaledWealth(nullptr, 400) == 0,
          "an empty handle is refused before the write");
    // A negative yearly income flips the product's sign against the operand's arm: the body's gate
    // fails, iVar5 keeps MIN (0), and nothing is written or accrued (0x14055FC20#L79-L96).
    Place(g_record, 0x1f4, -static_cast<std::int64_t>(ck2net::kWealthUnit));
    Place(g_record, 0x344, static_cast<std::int64_t>(0));
    g_addWealthCalls = 0;
    g_wealthRemoveCalls = 0;
    Check(ck2net::CharacterScaledWealth(character, 400) == 1 && g_addWealthCalls == 0 &&
              Placed<std::int64_t>(g_record, 0x344) == 0,
          "a negative yearly income with X = 0.4 writes nothing: the failed gate keeps MIN, so no "
          "add and no accrual");
    g_wealthRemoveCalls = 0;
    g_wealthRemoveAmount = -1;
    Check(ck2net::CharacterScaledWealth(character, -400) == 1 &&
              g_wealthRemoveCalls == 1 && g_wealthRemoveAmount == 0,
          "the mirrored case: a negative yearly income with X = -0.4 removes 0, not the 0.4 gold a "
          "value fallback would take (0x14055FC20#L79-L84)");

    // scaled_wealth = X as a TRIGGER (0x140B13510): the treasury against X of the yearly income.
    // Worked example from the body's own order (0x140ACD710#L17-L20): a 10-gold yearly income is
    // 327680 Q15; X = 0.4 is 400 thousandths; ((400 * 2^30) / 0x1F40000) = 13107 (truncated), and
    // 13107 * 327680 >> 15 = 131070 Q15. So scaled is one Q15 step BELOW 4 gold (131072): a
    // treasury of 131071 answers true where `Wealth >= 0.4 * YearlyIncome` would answer false, and
    // 131070 is the exact boundary. The clause's own +0x90/+0x94 pair is INT_MIN/INT_MAX for a
    // bare key (0x140AC4190#L15-L16), so nothing is clamped; token 1 answers scaled <= treasury
    // (0x140ACEA80#L21-L22).
    Place(g_record, ck2net::kRecordYearlyIncomeOffset,
          static_cast<std::int64_t>(10) * ck2net::kWealthUnit);
    Place(g_record, ck2net::kRecordWealthOffset,
          static_cast<std::int64_t>(4) * ck2net::kWealthUnit);
    Check(ck2net::CharacterScaledWealthIs(character, 400) == 1,
          "scaled_wealth = 0.4 at a 10-gold yearly income is true with 4 gold in the treasury");
    Place(g_record, ck2net::kRecordWealthOffset,
          static_cast<std::int64_t>(4) * ck2net::kWealthUnit - 1);
    Check(ck2net::CharacterScaledWealthIs(character, 400) == 1,
          "the body's truncation makes 131071 Q15 true: the scaled value is 131070, not 131072");
    Place(g_record, ck2net::kRecordWealthOffset, static_cast<std::int64_t>(131070));
    Check(ck2net::CharacterScaledWealthIs(character, 400) == 1,
          "the boundary is the body's own 131070: scaled <= treasury");
    Place(g_record, ck2net::kRecordWealthOffset, static_cast<std::int64_t>(131069));
    Check(ck2net::CharacterScaledWealthIs(character, 400) == 0,
          "one Q15 below the body's value is false, so the comparison is not a guessed >= 4 gold");

    // The other two cure_* operands, same 10-gold income. X = 0.25 is exact: 8192 * 327680 >> 15
    // = 81920 Q15 = 2.5 gold. X = 0.1: 3276 * 327680 >> 15 = 32760 Q15.
    Place(g_record, ck2net::kRecordWealthOffset, static_cast<std::int64_t>(81920));
    Check(ck2net::CharacterScaledWealthIs(character, 250) == 1,
          "scaled_wealth = 0.25 at a 10-gold yearly income is true at the exact 2.5-gold value");
    Place(g_record, ck2net::kRecordWealthOffset, static_cast<std::int64_t>(81919));
    Check(ck2net::CharacterScaledWealthIs(character, 250) == 0,
          "and false one Q15 below it");
    Place(g_record, ck2net::kRecordWealthOffset, static_cast<std::int64_t>(32760));
    Check(ck2net::CharacterScaledWealthIs(character, 100) == 1,
          "scaled_wealth = 0.1 at a 10-gold yearly income is true at the body's 32760 Q15");
    Place(g_record, ck2net::kRecordWealthOffset, static_cast<std::int64_t>(32759));
    Check(ck2net::CharacterScaledWealthIs(character, 100) == 0,
          "and false one Q15 below it");
    Check(ck2net::CharacterScaledWealthIs(nullptr, 400) == 0,
          "a null handle is refused before any read");

    // The trigger's +0x1e9 bit-1 gate is the validity bit (0x140B13510#L14-L17): a cleared bit is
    // false even with a treasury that would pass.
    Place(character, ck2net::kCharacterValidityFlagsOffset, static_cast<unsigned char>(0));
    Place(g_record, ck2net::kRecordWealthOffset,
          static_cast<std::int64_t>(100) * ck2net::kWealthUnit);
    Check(ck2net::CharacterScaledWealthIs(character, 400) == 0,
          "a dead handle is false behind the +0x1e9 bit-1 gate");
    Place(character, ck2net::kCharacterValidityFlagsOffset,
          static_cast<unsigned char>(ck2net::kCharacterValidBit));

    // `prisoner`: the record's +0xd6c bit 0x20, nothing else in that byte.
    Place(g_record, ck2net::kRecordPrisonerOffset, static_cast<unsigned char>(0x10));
    Check(ck2net::CharacterIsPrisoner(character) == 0,
          "IsPrisoner answers 0 for the +0xd6c byte another flag (0x10) owns");
    Place(g_record, ck2net::kRecordPrisonerOffset,
          static_cast<unsigned char>(ck2net::kRecordPrisonerBit | 0x10));
    Check(ck2net::CharacterIsPrisoner(character) == 1,
          "IsPrisoner answers 1 when +0xd6c bit 0x20 is set beside another flag");
    Place(g_record, ck2net::kRecordPrisonerOffset, static_cast<unsigned char>(0));
    Check(ck2net::CharacterIsPrisoner(character) == 0, "and 0 when the bit is clear");
    Check(ck2net::CharacterIsPrisoner(nullptr) == 0, "a null character is not a prisoner");

    // `fertility = -0.10`: the base advances and the setter recomputes the effective slot; the
    // finalise then rebuilds +0x198 from +0x194, which is the base this wrote.
    Place(g_record, ck2net::kRecordBaseFertilityOffset, static_cast<std::int32_t>(500));
    Place(g_record, ck2net::kRecordFertilityOffset, static_cast<std::int32_t>(500));
    Place(g_record, ck2net::kRecordFertilityBonusOffset, static_cast<std::int32_t>(0));
    Place(g_record, ck2net::kRecordFertilityModifierOffset, static_cast<std::int32_t>(25));
    g_fertilitySetCalls = 0;
    Check(ck2net::CharacterAddFertility(character, -100) == 1,
          "AddFertility writes when the engine's setter resolved");
    Check(g_fertilitySetCalls == 1 && g_fertilitySetValue == 400,
          "the setter is handed the base plus the delta, 500 - 100");
    Check(Placed<std::int32_t>(g_record, ck2net::kRecordBaseFertilityOffset) == 400,
          "the base at +0x194 holds the delta");
    Check(Placed<std::int32_t>(g_record, ck2net::kRecordFertilityOffset) == 425,
          "the effective slot reads 0 bonus + 25 modifier + 400 base");
    {
        // The finalise's own statement (0x1401B9300#L1109) over the same three slots: the effective
        // slot is rebuilt from the base, so the write survives it.
        const std::int32_t bonus =
            Placed<std::int32_t>(g_record, ck2net::kRecordFertilityBonusOffset);
        const std::int32_t modifier =
            Placed<std::int32_t>(g_record, ck2net::kRecordFertilityModifierOffset);
        Place(g_record, ck2net::kRecordFertilityOffset,
              (bonus > 0 ? bonus : 0) + modifier +
                  Placed<std::int32_t>(g_record, ck2net::kRecordBaseFertilityOffset));
        Check(Placed<std::int32_t>(g_record, ck2net::kRecordFertilityOffset) == 425,
              "a finalise rebuild leaves the effective slot at 425: the delta survives it");
    }
    {
        ck2net::CharacterEngine withoutSetter = engine;
        withoutSetter.fertilitySet = nullptr;
        ck2net::Character_Initialize(withoutSetter);
        g_logLines.clear();
        Check(ck2net::CharacterAddFertility(character, 100) == 0,
              "without the setter AddFertility refuses");
        Check(Logged("the engine's setter did not resolve"),
              "and says so once, naming the setter");
        Check(Placed<std::int32_t>(g_record, ck2net::kRecordBaseFertilityOffset) == 400,
              "the refused write left the base alone");
        ck2net::Character_Initialize(engine);
    }

    // The three techpoint writes: the character's realm pool, gated on the realm's own IsValid.
    {
        alignas(16) void* realmVtable[8] = {};
        realmVtable[ck2net::kRealmIsValidSlot / sizeof(void*)] =
            reinterpret_cast<void*>(&ValidRealm);
        alignas(16) unsigned char realm[0x400] = {};
        *reinterpret_cast<void**>(realm) = static_cast<void*>(realmVtable);
        alignas(16) unsigned char realmWrapper[0x10] = {};
        Place(realmWrapper, ck2net::kRealmWrapperObjectOffset, static_cast<void*>(realm));
        Place(g_record, ck2net::kRecordRealmWrapperOffset,
              static_cast<void*>(realmWrapper));

        Place(realm, ck2net::kRealmMilitaryTechpointsOffset, static_cast<std::int32_t>(7));
        Check(ck2net::CharacterAddMilitaryTechPoints(character, 15000) == 1,
              "military_techpoints = 15 writes the realm pool");
        Check(Placed<std::int32_t>(realm, ck2net::kRealmMilitaryTechpointsOffset) == 15007,
              "the military pool at realm+0x2d8 gains the value in thousandths");
        Check(ck2net::CharacterAddEconomyTechPoints(character, 15000) == 1 &&
                  Placed<std::int32_t>(realm, ck2net::kRealmEconomyTechpointsOffset) == 15000,
              "economy_techpoints = 15 lands on realm+0x2dc");
        Check(ck2net::CharacterAddCultureTechPoints(character, 15000) == 1 &&
                  Placed<std::int32_t>(realm, ck2net::kRealmCultureTechpointsOffset) == 15000,
              "culture_techpoints = 15 lands on realm+0x2e0");
        Check(ck2net::CharacterAddMilitaryTechPoints(character, -15007) == 1 &&
                  Placed<std::int32_t>(realm, ck2net::kRealmMilitaryTechpointsOffset) == 0,
              "the pool is floored at 0, as the body clamps it");
        Check(ck2net::CharacterAddMilitaryTechPoints(character, -5) == 1 &&
                  Placed<std::int32_t>(realm, ck2net::kRealmMilitaryTechpointsOffset) == 0,
              "an over-large negative leaves the pool at 0, not negative");

        realmVtable[ck2net::kRealmIsValidSlot / sizeof(void*)] =
            reinterpret_cast<void*>(&InvalidRealm);
        Place(realm, ck2net::kRealmEconomyTechpointsOffset, static_cast<std::int32_t>(3));
        Check(ck2net::CharacterAddEconomyTechPoints(character, 1000) == 0 &&
                  Placed<std::int32_t>(realm, ck2net::kRealmEconomyTechpointsOffset) == 3,
              "a realm whose IsValid answers 0 takes no write");

        Place(g_record, ck2net::kRecordRealmWrapperOffset,
              static_cast<void*>(nullptr));
        Check(ck2net::CharacterAddCultureTechPoints(character, 1000) == 0,
              "a character with no realm writes nothing");
    }

    // `death`: one call carries the reason. The body writes the interned reason token at +0x1bc, the
    // killer id at +0x1b8, the record's dead bit, and raises the world's deferred-death flag
    // (0x140591EA0#L73-L84). The token stand-in is an interner: death_battle = 11868, and any other
    // name gets a fresh id (0x140C37D50#L64-L161), as the engine's own table does.
    {
        Place(g_record, ck2net::kRecordSecondFlagsOffset, static_cast<unsigned char>(0));
        Place(character, ck2net::kCharacterDeathReasonOffset, static_cast<int>(0));
        Place(character, ck2net::kCharacterKillerOffset, static_cast<int>(0));
        Place(g_world, ck2net::kWorldDeathDeferOffset, static_cast<unsigned char>(0));
        g_tokenIdCalls = 0;
        Check(ck2net::CharacterDie(character, "death_battle", nullptr) == 1,
              "Die records a named death with no killer");
        Check(g_tokenIdCalls == 1 && g_tokenIdName == "death_battle",
              "the reason name was interned through the token table");
        Check(Placed<int>(character, ck2net::kCharacterDeathReasonOffset) == 11868,
              "the reason at +0x1bc is the interned death_battle token");
        Check(Placed<int>(character, ck2net::kCharacterKillerOffset) == 0,
              "no killer writes the id 0 at +0x1b8");
        Check((Placed<unsigned char>(g_record, ck2net::kRecordSecondFlagsOffset) &
               ck2net::kRecordSecondFlagBit) != 0,
              "the record's +0xd6c dead bit is set");
        Check(Placed<unsigned char>(g_world, ck2net::kWorldDeathDeferOffset) == 1,
              "the world's deferred-death flag is raised so the next tick runs the death");
        Check(ck2net::CharacterDie(character, "death_battle", nullptr) == 0,
              "a record already carrying the dead bit is refused, not re-killed");
    }
    {
        // No reason: the arm's natural-death default 0x2e55; a killer's id at +0x14 is copied.
        Place(g_record, ck2net::kRecordSecondFlagsOffset, static_cast<unsigned char>(0));
        Place(character, ck2net::kCharacterDeathReasonOffset, static_cast<int>(0));
        Place(character, ck2net::kCharacterKillerOffset, static_cast<int>(0));
        void* killer = g_worldCharacters[0];
        int killerId = 0;
        std::memcpy(&killerId, static_cast<unsigned char*>(killer) + ck2net::kCharacterIdOffset,
                    sizeof(killerId));
        Check(ck2net::CharacterDie(character, nullptr, killer) == 1,
              "Die with no reason uses the natural default and records the killer");
        Check(Placed<int>(character, ck2net::kCharacterDeathReasonOffset) ==
                  ck2net::kDeathReasonNaturalToken,
              "no death_reason writes the natural-death token 0x2e55");
        Check(Placed<int>(character, ck2net::kCharacterKillerOffset) == killerId,
              "the killer's own id at +0x14 is written to +0x1b8");
    }
    {
        // The token table interns: a name it does not hold gets a fresh id and is written, as the engine's
        // own arm does. It should name a death type for the reason to render and count; the member does
        // not enforce that, so no refusal is expected here.
        Place(g_record, ck2net::kRecordSecondFlagsOffset, static_cast<unsigned char>(0));
        Place(character, ck2net::kCharacterDeathReasonOffset, static_cast<int>(0));
        const int fresh = g_nextFreshTokenId;
        g_tokenIdCalls = 0;
        Check(ck2net::CharacterDie(character, "not_a_death_type", nullptr) == 1,
              "an unknown reason name is accepted, not refused");
        Check(g_tokenIdCalls == 1 && g_tokenIdName == "not_a_death_type",
              "the unknown name still went through the token table");
        Check(Placed<int>(character, ck2net::kCharacterDeathReasonOffset) == fresh &&
                  g_nextFreshTokenId == fresh + 1,
              "the fresh token the interner allocated is written to +0x1bc");
        Check((Placed<unsigned char>(g_record, ck2net::kRecordSecondFlagsOffset) &
               ck2net::kRecordSecondFlagBit) != 0,
              "the death is recorded with the fresh reason token");
    }

    // `give_nickname`: the writer is handed the scope as target and queues the request at +0xc8.
    {
        g_nicknameSetCalls = 0;
        g_nicknameName.clear();
        g_nicknameTarget = nullptr;
        Place(character, ck2net::kCharacterNicknameRequestOffset, static_cast<void*>(nullptr));
        Check(ck2net::CharacterGiveNickname(character, "nick_the_great") == 1,
              "GiveNickname queues a nickname");
        Check(g_nicknameSetCalls == 1 && g_nicknameName == "nick_the_great" &&
                  g_nicknameTarget == character,
              "the writer receives the name and the scope character as the target");
        Check(Placed<void*>(character, ck2net::kCharacterNicknameRequestOffset) != nullptr,
              "the nickname request lands at character+0xc8, where the writer stores it");
        Check(ck2net::CharacterGiveNickname(character, "") == 0 &&
                  ck2net::CharacterGiveNickname(nullptr, "nick_the_great") == 0,
              "an empty name or a null character is refused");
    }

    // `add_province_modifier` / `remove_province_modifier`: the province object is the world's table
    // element at the id; the engine add/remove then resolve the name and mutate the +0xca8 list
    // (0x1405661E0#L106-L113, 0x140567960#L51-L58). The stand-ins record the call and write the head.
    {
        void* province = g_provinces[1];
        Place(province, ck2net::kProvinceModifierHeadOffset, static_cast<void*>(nullptr));
        g_provinceAddCalls = 0;
        g_provinceAddTarget = nullptr;
        g_provinceAddName.clear();
        g_provinceAddDays = 0;
        Check(ck2net::CharacterAddProvinceModifier(1, "war_knowledge", 365) == 1,
              "AddProvinceModifier resolves province 1 and calls the engine add");
        Check(g_provinceAddCalls == 1 && g_provinceAddTarget == province &&
                  g_provinceAddName == "war_knowledge" && g_provinceAddDays == 365,
              "the add receives the world table's province object, the name and the days");
        Check(Placed<void*>(province, ck2net::kProvinceModifierHeadOffset) != nullptr,
              "the modifier lands on the province modifier list at +0xca8");
        Check(ck2net::CharacterAddProvinceModifier(static_cast<int>(kStandInProvinceSlots),
                                                   "war_knowledge", 365) == 0,
              "an id past the province table refuses");

        g_provinceRemoveCalls = 0;
        g_provinceRemoveTarget = nullptr;
        g_provinceRemoveName.clear();
        Check(ck2net::CharacterRemoveProvinceModifier(1, "war_knowledge") == 1 &&
                  g_provinceRemoveCalls == 1 && g_provinceRemoveTarget == province &&
                  g_provinceRemoveName == "war_knowledge",
              "RemoveProvinceModifier calls the engine remove with the same province object");
        Check(ck2net::CharacterRemoveProvinceModifier(1, "") == 0,
              "an empty modifier name is refused");
    }


    // 12345.5 gold is 404537344 in Q15: a double member and a rounded delta keep a quarter step exact.
    Place(g_record, ck2net::kRecordWealthOffset,
          static_cast<std::int64_t>(12345) * ck2net::kWealthUnit + ck2net::kWealthUnit / 2);
    Check(ck2net::CharacterGetWealth(character) == 404537344,
          "12345.5 gold reads as 404537344 in Q15");
    g_addWealthCalls = 0;
    ck2net::CharacterSetWealth(character, 12346.25);
    Check(g_addWealthCalls == 1 &&
              g_addWealthAmount == static_cast<std::int64_t>(0.75 * 32768.0),
          "a quarter-gold write is the exact Q15 delta 24576");

    // A NaN, an infinity or a Q15 delta past int64 is refused before the engine is called.
    FillLiveCharacter();
    g_logLines.clear();
    g_addWealthCalls = 0;
    ck2net::CharacterSetWealth(character, std::numeric_limits<double>::quiet_NaN());
    Check(g_addWealthCalls == 0 &&
              Placed<std::int64_t>(g_record, ck2net::kRecordWealthOffset) ==
                  100 * ck2net::kWealthUnit &&
              g_logLines.size() == 1,
          "a NaN write is refused: no call, the record untouched, one line");

    g_addWealthCalls = 0;
    g_logLines.clear();
    ck2net::CharacterSetWealth(character, std::numeric_limits<double>::infinity());
    Check(g_addWealthCalls == 0 &&
              Placed<std::int64_t>(g_record, ck2net::kRecordWealthOffset) ==
                  100 * ck2net::kWealthUnit &&
              g_logLines.size() == 1,
          "+infinity is refused the same way: no call, the record untouched, one line");

    g_addWealthCalls = 0;
    g_logLines.clear();
    ck2net::CharacterSetWealth(character, 1.0e15);
    Check(g_addWealthCalls == 0 &&
              Placed<std::int64_t>(g_record, ck2net::kRecordWealthOffset) ==
                  100 * ck2net::kWealthUnit &&
              g_logLines.size() == 1 && Logged("not a finite Q15 amount"),
          "a Q15 delta past int64 is refused: no call, the record untouched, one line");

    ck2net::CharacterEngine withoutWealth = engine;
    withoutWealth.addWealth = nullptr;
    ck2net::Character_Initialize(withoutWealth);
    FillLiveCharacter();
    g_addWealthCalls = 0;
    g_logLines.clear();
    ck2net::CharacterSetWealth(character, 25.0);
    Check(g_addWealthCalls == 0 &&
              Placed<std::int64_t>(g_record, ck2net::kRecordWealthOffset) ==
                  100 * ck2net::kWealthUnit,
          "a missing engine entry point leaves the record untouched and calls nothing");
    Check(Logged("the engine's own add is missing"), "and one line says the treasury is unchanged");
    ck2net::Character_Initialize(engine);
    FillLiveCharacter();

    FillCollisionCharacter();
    void* other = g_characterFlagB;
    g_opinionAnswer = 37;
    g_opinionCalls = 0;
    Check(ck2net::CharacterOpinionOf(character, other) == 37,
          "OpinionOf answers the engine body's number");
    Check(g_opinionCalls == 1 && g_opinionCharacter == character && g_opinionOther == other,
          "and calls it once with (this character, other) in that order");
    Check(g_opinionBreakdown == nullptr && g_opinionFlags == 0 && g_opinionRealm == nullptr,
          "with no breakdown, clear option bytes and the realm slot the body never reads");
    g_opinionAnswer = -12;
    Check(ck2net::CharacterOpinionOf(character, other) == -12,
          "a negative opinion is passed through as the engine answered it");
    Check(ck2net::CharacterOpinionOf(character, character) == 100,
          "the same character twice reaches the body, which answers its own 100");

    g_opinionCalls = 0;
    Check(ck2net::CharacterOpinionOf(nullptr, other) == INT_MIN && g_opinionCalls == 0,
          "a null character answers INT_MIN and calls nothing");
    Check(ck2net::CharacterOpinionOf(character, nullptr) == INT_MIN && g_opinionCalls == 0,
          "a null other answers INT_MIN and calls nothing");
    Place(g_characterFlagB, ck2net::kCharacterValidityFlagsOffset, static_cast<unsigned char>(0));
    Check(ck2net::CharacterOpinionOf(character, other) == INT_MIN && g_opinionCalls == 0,
          "a destroyed character answers INT_MIN and calls nothing");
    Place(g_characterFlagB, ck2net::kCharacterValidityFlagsOffset,
          static_cast<unsigned char>(ck2net::kCharacterValidBit));

    ck2net::CharacterEngine withoutOpinion = engine;
    withoutOpinion.opinion = nullptr;
    ck2net::Character_Initialize(withoutOpinion);
    FillLiveCharacter();
    FillCollisionCharacter();
    Check(ck2net::CharacterOpinionOf(character, other) == INT_MIN && g_opinionCalls == 0,
          "a missing engine body answers INT_MIN and calls nothing");
    ck2net::Character_Initialize(engine);
    FillLiveCharacter();

    // --- opinion and relations -------------------------------------------------
    {
        FillLiveCharacter();
        SetWorldDate(600, 0);
        std::uint32_t today = 0;
        std::memcpy(&today, g_world + ck2net::kWorldDateOffset, sizeof(today));
        g_opinionTypeObject = reinterpret_cast<void*>(&g_opinionAddOrigin);  // any non-null type
        g_opinionAddCalls = 0;
        Check(ck2net::CharacterAddOpinion(character, other, nullptr, 5, 0, 0) == 1,
              "opinion value=5 writes one call");
        Check(g_opinionAddCalls == 1 && g_opinionAddCharacter == character &&
                  g_opinionAddOther == other && g_opinionAddType == g_opinionTypeObject,
              "OpinionAdd is called once with (this, other, the default type) in that order");
        Check(g_opinionAddCount == 5, "the engine is asked for `value` rows, the count it reads back");
        Check(g_opinionAddExpiry == static_cast<std::int32_t>(today) + ck2net::kOpinionEternalTicks,
              "and the expiry is today + the engine's eternal offset");
        Check(g_opinionAddOrigin.empty(),
              "with the empty origin description the effect without one passes");

        g_opinionAddCalls = 0;
        Check(ck2net::CharacterAddOpinion(character, other, nullptr, 0, 0, 0) == 0 &&
                  g_opinionAddCalls == 0,
              "a zero value is refused and nothing is written (the engine has no zero row)");
        Check(!g_logLines.empty() && g_logLines.back().find("non-positive") != std::string::npos,
              "and it says why");
        Check(ck2net::CharacterAddOpinion(character, other, nullptr, -40, 0, 0) == 0 &&
                  g_opinionAddCalls == 0,
              "a negative value is refused: the engine has no negative row either");

        // The named form: modifier = insulted, years = 5.
        g_relationManagerObject = reinterpret_cast<void*>(&g_opinionAddOther);
        g_relationTypeAnswer = g_opinionTypeObject;
        g_relationTypeFindCalls = 0;
        g_opinionAddCalls = 0;
        Check(ck2net::CharacterAddOpinion(character, other, "insulted", 1, 5, 0) == 1,
              "opinion modifier=insulted years=5 writes one call");
        Check(g_relationTypeFindCalls == 1 && g_relationTypeQuery == "insulted",
              "the name is asked of the engine's own type map");
        Check(g_opinionAddCalls == 1 && g_opinionAddCount == 1 &&
                  g_opinionAddType == g_opinionTypeObject,
              "and one row of the resolved type is added");
        Check(g_opinionAddExpiry ==
                  static_cast<std::int32_t>(today) + 5 * ck2net::kOpinionYearTicks,
              "expiring five years out, the engine's years rule");

        g_logLines.clear();
        g_opinionAddCalls = 0;
        g_relationTypeFindCalls = 0;
        g_relationTypeAnswer = nullptr;
        Check(ck2net::CharacterAddOpinion(character, other, "nope", 1, 5, 0) == 0 &&
                  g_opinionAddCalls == 0,
              "an unknown modifier name is refused rather than silently becoming the default type");
        Check(g_relationTypeFindCalls == 1 &&
                  !g_logLines.empty() &&
                  g_logLines.back().find("not an opinion-modifier definition") != std::string::npos,
              "the name reached the type map, and the line says it is not a definition");
        g_relationTypeAnswer = g_opinionTypeObject;

        g_logLines.clear();
        g_opinionAddCalls = 0;
        g_relationTypeFindCalls = 0;
        Check(ck2net::CharacterAddOpinion(character, other, "fifteen_bytes_x", 1, 0, 0) == 1 &&
                  g_opinionAddCalls == 1 && g_relationTypeFindCalls == 1 &&
                  g_relationTypeQuery == "fifteen_bytes_x",
              "a 15-byte modifier name rides the inline key and reaches the type lookup");
        g_logLines.clear();
        g_opinionAddCalls = 0;
        g_relationTypeFindCalls = 0;
        Check(ck2net::CharacterAddOpinion(character, other, "training_yard_pos", 1, 0, 0) == 1 &&
                  g_opinionAddCalls == 1 && g_relationTypeFindCalls == 1 &&
                  g_relationTypeQuery == "training_yard_pos",
              "a 17-byte modifier name is carried past the SSO buffer and reaches the type lookup "
              "intact");
        g_logLines.clear();
        g_opinionAddCalls = 0;
        g_relationTypeFindCalls = 0;
        Check(ck2net::CharacterAddOpinion(character, other, "uneasy_dinner_convo_knight_positive", 1,
                                          0, 0) == 1 &&
                  g_opinionAddCalls == 1 && g_relationTypeFindCalls == 1 &&
                  g_relationTypeQuery == "uneasy_dinner_convo_knight_positive",
              "a 35-byte modifier name is carried past the SSO buffer and reaches the type lookup "
              "intact");

        g_opinionAddCalls = 0;
        g_addMonthsCalls = 0;
        Check(ck2net::CharacterAddOpinion(character, other, "insulted", 1, 0, 3) == 1,
              "months with no years is the calendar-month path");
        Check(g_addMonthsCalls == 1 && g_opinionAddCalls == 1,
              "it calls the engine's month add once, then the opinion add");

        g_opinionAddCalls = 0;
        Check(ck2net::CharacterAddOpinion(character, character, nullptr, 5, 0, 0) == 0 &&
                  g_opinionAddCalls == 0,
              "opinion toward itself is refused, as the engine's own body refuses it");

        ck2net::CharacterEngine withoutOpinionAdd = engine;
        withoutOpinionAdd.opinionAdd = nullptr;
        ck2net::Character_Initialize(withoutOpinionAdd);
        FillLiveCharacter();
        Check(ck2net::CharacterAddOpinion(character, other, nullptr, 5, 0, 0) == 0 &&
                  g_opinionAddCalls == 0,
              "a missing engine add refuses and calls nothing");
        ck2net::Character_Initialize(engine);
        FillLiveCharacter();

        // --- the three relation writers ---
        g_addFriendCalls = 0;
        g_addRivalCalls = 0;
        g_addLoverCalls = 0;
        ck2net::CharacterAddFriend(character, other);
        Check(g_addFriendCalls == 1 && g_relationWriteCharacter == character &&
                  g_relationWriteOther == other,
              "AddFriend calls the engine's mutual friendship writer with (this, other)");

        ck2net::CharacterAddRival(character, other);
        Check(g_addRivalCalls == 1 && g_relationWriteCharacter == character &&
                  g_relationWriteOther == other,
              "AddRival calls the engine's mutual rivalry writer with (this, other)");

        g_addLoverCalls = 0;
        ck2net::CharacterAddLover(character, other);
        Check(g_addLoverCalls == 2 && g_relationWriteCharacter == other &&
                  g_relationWriteOther == character,
              "AddLover writes the relation both ways, the second call reversed");

        g_betrothCalls = 0;
        ck2net::CharacterAddBetrothal(character, other);
        Check(g_betrothCalls == 1 && g_relationWriteCharacter == character &&
                  g_relationWriteOther == other,
              "AddBetrothal calls the engine's one mutual betrothal writer once with (this, other)");

        // `add_betrothal` is the whole effect body: each side's last spouse is divorced
        // (0x14059A370#L54-L67), then the one mutual writer betroths. The stand-in divorce empties
        // the spouse pair, so the assertions are the state the body leaves: not married, betrothed.
        alignas(16) static unsigned char marriagePartner[0x1F0] = {};
        std::memset(marriagePartner, 0, sizeof(marriagePartner));
        marriagePartner[ck2net::kCharacterValidityFlagsOffset] = ck2net::kCharacterValidBit;
        void* scopeSpouses[1] = {other};
        void* otherSpouses[1] = {marriagePartner};
        Place(character, ck2net::kCharacterSpouseBeginOffset, static_cast<void*>(scopeSpouses));
        Place(character, ck2net::kCharacterSpouseEndOffset,
              static_cast<void*>(scopeSpouses + 1));
        Place(other, ck2net::kCharacterSpouseBeginOffset, static_cast<void*>(otherSpouses));
        Place(other, ck2net::kCharacterSpouseEndOffset, static_cast<void*>(otherSpouses + 1));
        g_divorceCalls = 0;
        g_betrothCalls = 0;
        Check(ck2net::CharacterIsMarried(character) == 1 &&
                  ck2net::CharacterIsMarried(other) == 1,
              "the betrothal fixture starts with a married pair on both sides");
        ck2net::CharacterAddBetrothal(character, other);
        Check(g_divorceCalls == 2 && g_divorceCharacters[0] == character &&
                  g_divorceSpouses[0] == other && g_divorceCharacters[1] == other &&
                  g_divorceSpouses[1] == marriagePartner,
              "AddBetrothal divorces each side's last spouse before the mutual write");
        Check(ck2net::CharacterIsMarried(character) == 0 &&
                  ck2net::CharacterIsMarried(other) == 0,
              "afterwards neither character is married, as the effect body leaves them");
        Check(g_betrothCalls == 1 && g_relationWriteCharacter == character &&
                  g_relationWriteOther == other,
              "and both are still betrothed to each other");
        Place(character, ck2net::kCharacterSpouseBeginOffset, static_cast<void*>(nullptr));
        Place(character, ck2net::kCharacterSpouseEndOffset, static_cast<void*>(nullptr));
        Place(other, ck2net::kCharacterSpouseBeginOffset, static_cast<void*>(nullptr));
        Place(other, ck2net::kCharacterSpouseEndOffset, static_cast<void*>(nullptr));

        // Fail closed: with no divorce body a live spouse must stop the write, because a betrothal
        // would leave the married-and-betrothed state the engine's effect cannot produce.
        ck2net::CharacterEngine withoutDivorce = engine;
        withoutDivorce.divorce = nullptr;
        ck2net::Character_Initialize(withoutDivorce);
        FillLiveCharacter();
        void* spouseOnly[1] = {other};
        Place(character, ck2net::kCharacterSpouseBeginOffset, static_cast<void*>(spouseOnly));
        Place(character, ck2net::kCharacterSpouseEndOffset,
              static_cast<void*>(spouseOnly + 1));
        g_betrothCalls = 0;
        g_logLines.clear();
        ck2net::CharacterAddBetrothal(character, other);
        Check(g_betrothCalls == 0 && ck2net::CharacterIsMarried(character) == 1,
              "a missing divorce body leaves a married character married and betroths nothing");
        Check(Logged("divorce body did not resolve"),
              "and one line names the missing divorce body");
        Place(character, ck2net::kCharacterSpouseBeginOffset, static_cast<void*>(nullptr));
        Place(character, ck2net::kCharacterSpouseEndOffset, static_cast<void*>(nullptr));
        ck2net::Character_Initialize(engine);
        FillLiveCharacter();

        // `reveal_plot`: the body reads the scope's plot at record+0x128, gates on the definition's
        // +0x888, then calls the reveal body with (plot, 1, 0, discoverer).
        alignas(8) static unsigned char plotObject[0x18] = {};
        alignas(8) static unsigned char plotDefinition[0x890] = {};
        std::memset(plotObject, 0, sizeof(plotObject));
        std::memset(plotDefinition, 0, sizeof(plotDefinition));
        *reinterpret_cast<void**>(plotObject + ck2net::kPlotDefinitionOffset) = plotDefinition;
        plotDefinition[ck2net::kPlotActiveOffset] = 1;
        g_plotToReturn = plotObject;
        g_revealPlotCalls = 0;
        g_characterPlotCalls = 0;
        ck2net::CharacterRevealPlot(character, other);
        Check(g_characterPlotCalls == 1 && g_revealPlotCalls == 1 &&
                  g_revealPlotObject == plotObject && g_revealPlotParam2 == 1 &&
                  g_revealPlotParam3 == 0 && g_revealPlotDiscoverer == other,
              "RevealPlot gets the plot, then reveals it with (plot, 1, 0, discoverer)");

        g_revealPlotCalls = 0;
        g_plotToReturn = nullptr;
        ck2net::CharacterRevealPlot(character, other);
        Check(g_revealPlotCalls == 0, "a character with no plot reveals nothing");

        g_revealPlotCalls = 0;
        plotDefinition[ck2net::kPlotActiveOffset] = 0;
        g_plotToReturn = plotObject;
        ck2net::CharacterRevealPlot(character, other);
        Check(g_revealPlotCalls == 0, "an inactive plot (definition +0x888 clear) reveals nothing");
        plotDefinition[ck2net::kPlotActiveOffset] = 1;
        g_plotToReturn = nullptr;

        g_addFriendCalls = 0;
        g_addRivalCalls = 0;
        g_addLoverCalls = 0;
        g_betrothCalls = 0;
        ck2net::CharacterAddFriend(character, character);
        ck2net::CharacterAddRival(character, character);
        ck2net::CharacterAddLover(character, character);
        ck2net::CharacterAddBetrothal(character, character);
        Check(g_addFriendCalls == 0 && g_addRivalCalls == 0 && g_addLoverCalls == 0 &&
                  g_betrothCalls == 0,
              "a relation to itself is refused, as the engine's own body refuses it");

        ck2net::CharacterEngine withoutRelations = engine;
        withoutRelations.addFriend = nullptr;
        withoutRelations.addRival = nullptr;
        withoutRelations.addLover = nullptr;
        withoutRelations.betroth = nullptr;
        withoutRelations.characterPlot = nullptr;
        withoutRelations.revealPlot = nullptr;
        ck2net::Character_Initialize(withoutRelations);
        FillLiveCharacter();
        g_betrothCalls = 0;
        g_revealPlotCalls = 0;
        ck2net::CharacterAddFriend(character, other);
        ck2net::CharacterAddRival(character, other);
        ck2net::CharacterAddLover(character, other);
        ck2net::CharacterAddBetrothal(character, other);
        ck2net::CharacterRevealPlot(character, other);
        Check(g_addFriendCalls == 0 && g_addRivalCalls == 0 && g_addLoverCalls == 0 &&
                  g_betrothCalls == 0 && g_revealPlotCalls == 0,
              "a missing relation or plot writer calls nothing");
        ck2net::Character_Initialize(engine);
        FillLiveCharacter();
    }

    Check(ck2net::CharacterIsLanded(character) == 1, "IsLanded asks the title's IsValid at +0x40");
    Check(g_primaryTitleCalls == 1 && g_titleCalls == 1,
          "IsLanded calls the resolved primary-title function once, then the title");
    g_titleValid = 0;
    Check(ck2net::CharacterIsLanded(character) == 0, "a title whose IsValid is false is not landed");
    g_titleValid = 1;
    g_titleAnswer = nullptr;
    Check(ck2net::CharacterIsLanded(character) == 0, "no title object is not landed");
    g_titleAnswer = g_title;

    g_primaryTitleCalls = 0;
    g_titleCalls = 0;
    Check(ck2net::CharacterPrimaryTitle(character) == g_title,
          "PrimaryTitle answers the title object the primary-title body returned");
    Check(g_primaryTitleCalls == 1 && g_titleCalls == 1,
          "PrimaryTitle calls the resolved primary-title function once, then the title validity");
    g_titleValid = 0;
    Check(ck2net::CharacterPrimaryTitle(character) == nullptr,
          "a title whose IsValid is false answers no Title handle");
    g_titleValid = 1;
    g_titleAnswer = nullptr;
    Check(ck2net::CharacterPrimaryTitle(character) == nullptr,
          "no title object answers no Title handle");
    g_titleAnswer = g_title;
    Check(ck2net::CharacterPrimaryTitle(nullptr) == nullptr,
          "an empty character handle answers no Title handle");

    FillLiveCharacter();
    int countTraitId = -1;
    Check(ck2net::CharacterTraitSet(character, -1, &countTraitId) == 2 &&
              ck2net::CharacterTraitSet(character, 1, &countTraitId) == 2 &&
              countTraitId == 12,
          "num_of_traits is the trait vector's count, the number the trigger compares");
    Place(g_character, ck2net::kCharacterTraitEndOffset, static_cast<void*>(g_traitIds));
    Check(ck2net::CharacterTraitSet(character, -1, &countTraitId) == 0,
          "an empty trait pair is zero traits");
    FillLiveCharacter();

    Check(ck2net::CharacterIsMarried(character) == 0, "the empty spouse pair is not married");
    Place(g_character, ck2net::kCharacterSpouseBeginOffset, static_cast<void*>(g_traitIds));
    Check(ck2net::CharacterIsMarried(character) == 0,
          "a pair whose begin and end agree is still empty");
    Place(g_character, ck2net::kCharacterSpouseEndOffset,
          static_cast<void*>(g_traitIds + 4));
    Check(ck2net::CharacterIsMarried(character) == 1,
          "one element in the spouse pair is married");
    Place(g_character, ck2net::kCharacterValidityFlagsOffset, static_cast<unsigned char>(0));
    Check(ck2net::CharacterIsMarried(character) == 0,
          "a destroyed character is not married, the gate every body makes");
    FillLiveCharacter();

    void* sexPartner = g_characterFlagB;
    std::memset(sexPartner, 0, sizeof(g_characterFlagB));
    Place(sexPartner, ck2net::kCharacterValidityFlagsOffset,
          static_cast<unsigned char>(ck2net::kCharacterValidBit));
    Check(ck2net::CharacterSameSex(character, sexPartner) == 1,
          "two characters with the same sex bit are the same sex");
    Check(ck2net::CharacterIsOppositeSex(character, sexPartner) == 0,
          "and they are not the opposite sex");
    Place(sexPartner, ck2net::kCharacterValidityFlagsOffset,
          static_cast<unsigned char>(ck2net::kCharacterValidBit | ck2net::kCharacterSexBit));
    Check(ck2net::CharacterSameSex(character, sexPartner) == 0,
          "a different sex bit is not the same sex");
    Check(ck2net::CharacterIsOppositeSex(character, sexPartner) == 1,
          "the same pair is the opposite sex - the two triggers are complements");
    Check(ck2net::CharacterSameSex(character, nullptr) == 0 &&
              ck2net::CharacterIsOppositeSex(character, nullptr) == 0,
          "a null other is false for both, the bodies' validity gate");
    Check(ck2net::CharacterSameSex(nullptr, sexPartner) == 0,
          "a null scope is false for both");
    Place(sexPartner, ck2net::kCharacterValidityFlagsOffset, static_cast<unsigned char>(0));
    Check(ck2net::CharacterIsOppositeSex(character, sexPartner) == 0,
          "a destroyed other is false, not read as a different sex");
    FillLiveCharacter();

    // The relation, location and liveness clauses.
    {
        void* other = s_pairOther;
        FillStandInCharacter(other, s_pairOtherRecord, 5001);
        g_pairFriendCalls = 0;
        g_pairRivalCalls = 0;
        g_pairFriendAnswer = 1;
        g_pairRivalAnswer = 0;
        Check(ck2net::CharacterIsFriend(character, other) == 1 && g_pairFriendCalls == 1,
              "is_friend asks the engine's pair test once and answers its bit");
        Check(ck2net::CharacterIsFriend(character, character) == 0 && g_pairFriendCalls == 1,
              "the same character on both sides is not a pair, the body's own scope");
        Check(ck2net::CharacterIsRival(character, other) == 0 && g_pairRivalCalls == 1,
              "is_rival asks its own pair test, so the two clauses are separate rows");
        Place(other, ck2net::kCharacterValidityFlagsOffset, static_cast<unsigned char>(0));
        Check(ck2net::CharacterIsFriend(character, other) == 0 && g_pairFriendCalls == 1,
              "a destroyed other answers false and makes no call");
        Check(ck2net::CharacterIsFriend(nullptr, other) == 0, "a null scope answers false");
        FillStandInCharacter(other, s_pairOtherRecord, 5001);
        g_pairFriendAnswer = 0;

        FillStandInCharacter(character, g_record, 4242);
        Place(character, ck2net::kCharacterFatherOffset, other);
        Place(other, ck2net::kCharacterFatherOffset, other);
        Check(ck2net::CharacterIsSibling(character, other) == 1,
              "a shared live father is a sibling");
        Place(other, ck2net::kCharacterMotherOffset, other);
        Place(character, ck2net::kCharacterFatherOffset, static_cast<void*>(nullptr));
        Check(ck2net::CharacterIsSibling(character, other) == 0,
              "a father that differs leaves the shared mother alone: the body's OR is a father first");
        Place(character, ck2net::kCharacterMotherOffset, other);
        Check(ck2net::CharacterIsSibling(character, other) == 1,
              "a shared live mother alone is a half sibling, which the body accepts");
        Place(other, ck2net::kCharacterValidityFlagsOffset, static_cast<unsigned char>(0));
        Check(ck2net::CharacterIsSibling(character, other) == 0,
              "the engine's empty parent carries the validity bit clear, so it is not a parent");
        FillLiveCharacter();
        FillStandInCharacter(other, s_pairOtherRecord, 5001);
        Place(other, ck2net::kCharacterFatherOffset, static_cast<void*>(nullptr));

        void* next = s_liegeNext;
        FillStandInCharacter(next, s_liegeNextRecord, 5002);
        Place(character, ck2net::kCharacterCourtLinkOffset, next);
        Place(next, ck2net::kCharacterCourtLinkOffset, next);
        Check(ck2net::CharacterIsLiegeOrAbove(character, next) == 1,
              "the immediate liege is liege-or-above");
        Check(ck2net::CharacterIsLiegeOrAbove(next, character) == 0,
              "the vassal is not above its liege");
        Check(ck2net::CharacterIsLiegeOrAbove(character, character) == 0,
              "a character is not its own liege, the body's uVar11 != uVar9 guard");
        FillStandInCharacter(other, s_pairOtherRecord, 5003);
        Place(next, ck2net::kCharacterCourtLinkOffset, other);
        Place(other, ck2net::kCharacterCourtLinkOffset, other);
        Check(ck2net::CharacterIsLiegeOrAbove(character, other) == 0,
              "a liege with no realm is the empty title, so the body stops before it");
        BindRealm(s_pairOtherRecord, 2);
        Check(ck2net::CharacterIsLiegeOrAbove(character, other) == 1,
              "a higher rank lets the walk continue to the second liege");
        FillLiveCharacter();
        Place(character, ck2net::kCharacterCourtHeadOffset, static_cast<void*>(character));

        std::memset(s_province, 0, sizeof(s_province));
        Place(s_province, ck2net::kProvinceIdOffset, static_cast<unsigned short>(7));
        g_locationProvinceAnswer = s_province;
        g_locationProvinceCalls = 0;
        g_locationProvinceCharacter = nullptr;
        Check(ck2net::CharacterIsAtLocation(character, 7) == 1 &&
                  g_locationProvinceCalls == 1 && g_locationProvinceCharacter == character,
              "at_location compares the u16 at province+0xe8 with the argument's id");
        Check(ck2net::CharacterIsAtLocation(character, 8) == 0,
              "a different province is false");
        Check(ck2net::CharacterIsAtLocation(character, -1) == 0 &&
                  ck2net::CharacterIsAtLocation(character, 0x10000) == 0 &&
                  g_locationProvinceCalls == 2,
              "an id the engine's u16 cannot hold is refused before the call");
        g_locationProvinceAnswer = nullptr;
        Check(ck2net::CharacterIsAtLocation(character, 7) == 0,
              "no province object answers false, the fail-closed read");
        g_locationProvinceAnswer = s_province;
        Check(ck2net::CharacterLocationProvince(character) == 7,
              "the character form reads the same id the compare uses");
        Check(ck2net::CharacterLocationProvince(nullptr) == -1 &&
                  ck2net::CharacterIsAtLocation(nullptr, 7) == 0,
              "a null handle has no location, -1 rather than a guessed 0");

        void* courtier = s_courtier;
        FillStandInCharacter(courtier, s_courtierRecord, 5100);
        Place(courtier, ck2net::kCharacterCourtHeadOffset, static_cast<void*>(character));
        g_locationProvinceCharacter = nullptr;
        g_locationProvinceCalls = 0;
        Check(ck2net::CharacterIsAtLocation(courtier, 7) == 1 &&
                  g_locationProvinceCalls == 1 && g_locationProvinceCharacter == courtier,
              "an unlanded courtier asks the resolver with its own handle and reaches its "
              "court head's province");
        Check(ck2net::CharacterLocationProvince(courtier) == 7,
              "the character form answers the host's province for the unlanded courtier");

        Place(character, ck2net::kCharacterBirthDateOffset, static_cast<std::int32_t>(100));
        Place(character, ck2net::kCharacterDeathDateOffset, static_cast<std::int32_t>(200));
        g_currentDateWord = 150;
        g_currentDateCalls = 0;
        Check(ck2net::CharacterIsAlive(character) == 1 && g_currentDateCalls == 1,
              "is_alive: the record's death bit clear and the date inside the window");
        g_currentDateWord = 50;
        Check(ck2net::CharacterIsAlive(character) == 0,
              "a date before the birth date is not alive, the window's lower bound");
        g_currentDateWord = 250;
        Check(ck2net::CharacterIsAlive(character) == 0,
              "a date at or past the death date is not alive");
        g_currentDateWord = 150;
        Place(g_record, ck2net::kRecordSecondFlagsOffset,
              static_cast<unsigned char>(ck2net::kRecordSecondFlagBit));
        Check(ck2net::CharacterIsAlive(character) == 0,
              "the record's death bit alone answers false, whatever the date says");
        Place(g_record, ck2net::kRecordSecondFlagsOffset, static_cast<unsigned char>(0));
        Check(ck2net::CharacterIsAlive(nullptr) == 0, "a null handle is not alive");
        Place(character, ck2net::kCharacterValidityFlagsOffset, static_cast<unsigned char>(0));
        Check(ck2net::CharacterIsAlive(character) == 0,
              "a destroyed handle is not alive: this is not the validity byte IsValid reads");
        FillLiveCharacter();
        {
            // BuildCharacterEngine enables the reference-date cell only when the resolved
            // current-date accessor sits at main+kCurrentDateRva; pin that constant to the CK2AL
            // manifest row for id 13722 so reverting it fails this harness.
            Check(ManifestAddress(13722) == 0x140780A60ull &&
                      kExpectedImageBase + ck2net::kCurrentDateRva == ManifestAddress(13722),
                  "kCurrentDateRva is the manifest RVA for the current-date accessor (id 13722 -> "
                  "0x140780A60), the witness BuildCharacterEngine's pinned-image guard compares");
            // The body's reference-date cell (DAT_14176a6d8, 43800000 at 0x140013B00#L21) skips the
            // window for a death word at or below it (0x140AD5A70#L48-L49): a living character's
            // clear death date answers alive without calling the clock.
            std::int32_t reference = 43800000;
            ck2net::CharacterEngine withReference = engine;
            withReference.isAliveDateCell = reinterpret_cast<void*>(&reference);
            ck2net::Character_Initialize(withReference);
            FillLiveCharacter();
            Place(character, ck2net::kCharacterBirthDateOffset, static_cast<std::int32_t>(43800000));
            Place(character, ck2net::kCharacterDeathDateOffset, static_cast<std::int32_t>(0));
            g_currentDateCalls = 0;
            Check(ck2net::CharacterIsAlive(character) == 1 && g_currentDateCalls == 0,
                  "is_alive: a death word at or below the reference cell skips the window test");
            Place(character, ck2net::kCharacterDeathDateOffset,
                  static_cast<std::int32_t>(43801000));
            g_currentDateWord = 43800001;
            g_currentDateCalls = 0;
            Check(ck2net::CharacterIsAlive(character) == 1 && g_currentDateCalls == 1,
                  "a death word after the reference cell runs the dated window test");
            g_currentDateWord = 43801000;
            Check(ck2net::CharacterIsAlive(character) == 0,
                  "the dated window keeps the exclusive death bound past the reference cell");
            ck2net::Character_Initialize(engine);
            FillLiveCharacter();
        }

        g_powerfulVassalAnswer = 1;
        g_powerfulVassalCalls = 0;
        Check(ck2net::CharacterIsPowerfulVassal(character) == 1 && g_powerfulVassalCalls == 1,
              "is_powerful_vassal is the engine's own test, one call");
        g_powerfulVassalAnswer = 0;
        Check(ck2net::CharacterIsPowerfulVassal(character) == 0 && g_powerfulVassalCalls == 2,
              "the answer is the body's, not a comparison made here");
        Check(ck2net::CharacterIsPowerfulVassal(nullptr) == 0 && g_powerfulVassalCalls == 2,
              "a null handle answers false and makes no call");

        // `in_command`: the engine's own test over the record at +0x28.
        g_inCommandCalls = 0;
        Check(ck2net::CharacterInCommand(character) == 0 && g_inCommandCalls == 1,
              "in_command with a cleared record answers false through the engine's test");
        Place(g_record, ck2net::kRecordInCommandUnitOffset, static_cast<void*>(g_record));
        Check(ck2net::CharacterInCommand(character) == 1 && g_inCommandCalls == 2,
              "the record's +0xcf8 pointer is what makes in_command true");
        Place(g_record, ck2net::kRecordInCommandUnitOffset, nullptr);
        Check(ck2net::CharacterInCommand(nullptr) == 0 && g_inCommandCalls == 2,
              "a null handle answers false and makes no call");
        Place(character, ck2net::kCharacterValidityFlagsOffset, static_cast<unsigned char>(0));
        Check(ck2net::CharacterInCommand(character) == 0 && g_inCommandCalls == 2,
              "a dead handle answers false before the engine's read");
        Place(character, ck2net::kCharacterValidityFlagsOffset,
              static_cast<unsigned char>(ck2net::kCharacterValidBit));

        // `society_member_of` and `society_rank`: the pool lookup (0x1401524D0), the member list
        // (0x140A0B7C0/0x140A08CD0) and the type's interned name, both ways.
        FillLiveCharacter();
        Place(g_record, ck2net::kRecordSocietyIdOffset,
              static_cast<std::uint32_t>(kFixtureSocietyId));
        g_societyByIdCalls = 0;
        g_societyMemberWalks = 0;
        Check(ck2net::CharacterSocietyMemberOf(character, "military_knights") == 1 &&
                  g_societyByIdCalls == 1,
              "society_member_of answers true for the character's own society, through the pool");
        Check(ck2net::CharacterSocietyMemberOf(character, "military_knights1") == 0,
              "a name the type was not registered under answers false");
        Check(ck2net::CharacterSocietyMemberOf(character, "The Military Knights") == 0,
              "the type's localised text at +0x318 is not the identity a name compares");
        Check(ck2net::CharacterSocietyRank(character) == 1 && g_societyMemberWalks == 2,
              "society_rank is the member element's +0x1c, after the two member-list walks the "
              "body makes (the member test, then the element)");
        Place(g_societyMember, ck2net::kSocietyMemberRankOffset, static_cast<int>(4));
        Check(ck2net::CharacterSocietyRank(character) == 4,
              "the rank is read, not assumed to be the clause's own default");
        Check(ck2net::CharacterSocietyRankIs(character, "military_knights", 4) == 1,
              "the block form matches the society and the rank together");
        Check(ck2net::CharacterSocietyRankIs(character, "military_knights", 1) == 0,
              "the block form refuses another rank of the same society");
        Check(ck2net::CharacterSocietyRankIs(character, "military_knights1", 4) == 0,
              "the block form refuses another society at the same rank");
        // A name interned at load sits above the static token table's last id (0x140C37D50#L64-L65)
        // yet inside the token name array's 0x1fffe cells; the stand-in id 20000 stands above the
        // stand-in static max 10405 and inside the token space 0x1fffd.
        {
            constexpr std::uint32_t dynamicToken = 20000;
            Check(dynamicToken > g_tier2NameMaxCell && dynamicToken <= kTokenSpaceMaxId,
                  "the dynamic society token sits above the static-max cell and inside the token "
                  "space");
            Place(g_societyType, ck2net::kSocietyTypeTokenOffset, dynamicToken);
            g_tier2NameArray[dynamicToken] = &s_dynamicSocietyName;
            Check(ck2net::CharacterSocietyMemberOf(character, "military_knights") == 1 &&
                      ck2net::CharacterSocietyRankIs(character, "military_knights", 4) == 1,
                  "society_member_of and society_rank resolve a society token above the static max");
            g_tier2NameArray[dynamicToken] = nullptr;
            Check(ck2net::CharacterSocietyMemberOf(character, "military_knights") == 0,
                  "a dynamic-id society with no name in the array still answers false");
            Place(g_societyType, ck2net::kSocietyTypeTokenOffset,
                  static_cast<std::uint32_t>(kTokenSpaceMaxId + 1));
            Check(ck2net::CharacterSocietyMemberOf(character, "military_knights") == 0,
                  "a society token past the token space is refused without reading the array");
            Place(g_societyType, ck2net::kSocietyTypeTokenOffset,
                  static_cast<std::uint32_t>(kFixtureSocietyToken));
        }
        Place(g_societyMember, ck2net::kSocietyMemberCharacterOffset,
              static_cast<void*>(g_characterFlagB));
        Check(ck2net::CharacterSocietyRank(character) == -1 &&
                  ck2net::CharacterSocietyRankIs(character, "military_knights", 4) == 0,
              "a character the member list does not hold has no rank");
        Place(g_societyMember, ck2net::kSocietyMemberCharacterOffset,
              static_cast<void*>(g_character));
        Place(g_record, ck2net::kRecordSocietyIdOffset,
              static_cast<std::uint32_t>(ck2net::kNoSocietyId));
        Check(ck2net::CharacterSocietyMemberOf(character, "military_knights") == 0 &&
                  ck2net::CharacterSocietyRank(character) == -1,
              "a character in no society answers false and -1 without walking the list");
        Place(g_record, ck2net::kRecordSocietyIdOffset, static_cast<std::uint32_t>(0));
        Check(ck2net::CharacterSocietyMemberOf(character, "military_knights") == 0,
              "a pool id the fixture's pool does not hold answers false");
        // The sentinel is the whole word, not the masked index: the lookup masks (0x1401524D0#L10),
        // so junk in the high byte still names the pool id, and only 0xffffffff means "none".
        Place(g_record, ck2net::kRecordSocietyIdOffset,
              static_cast<std::uint32_t>(0xFF000000u + kFixtureSocietyId));
        Check(ck2net::CharacterSocietyMemberOf(character, "military_knights") == 1,
              "a word whose high byte is junk still names the pool id the lookup masks to");
        Place(g_record, ck2net::kRecordSocietyIdOffset,
              static_cast<std::uint32_t>(kFixtureSocietyId));
        Check(ck2net::CharacterSocietyMemberOf(nullptr, "military_knights") == 0 &&
                  ck2net::CharacterSocietyRank(nullptr) == -1 &&
                  ck2net::CharacterSocietyRankIs(nullptr, "military_knights", 1) == 0,
              "a null handle answers false, -1 and false");
        Check(ck2net::CharacterSocietyMemberOf(character, nullptr) == 0,
              "a null society name answers false");

        // `culture`/`religion` in a province scope and the two character-scope effect writers.
        FillProvinceFixtures();
        FillCultureFixtures();
        FillReligionFixtures();
        FillLiveCharacter();
        Place(g_character, ck2net::kCharacterCultureOffset, static_cast<void*>(g_cultureGreek));
        Place(g_character, ck2net::kCharacterReligionOffset, static_cast<void*>(g_religionCatholic));

        void* cultureOut = nullptr;
        g_provinceCultureCalls = 0;
        g_provinceCultureProvince = nullptr;
        Check(ck2net::CharacterProvinceCulture(1, &cultureOut) == 1 && cultureOut == g_cultureGreek &&
                  g_provinceCultureCalls == 1 && g_provinceCultureProvince == g_provinces[1],
              "culture in a province scope reads the engine getter on the world table's province");
        Check(ck2net::CharacterProvinceCulture(2, &cultureOut) == 1 && cultureOut == g_cultureNorse,
              "a second province answers its own culture object");
        Check(ck2net::CharacterProvinceCulture(3, &cultureOut) == 0 && cultureOut == nullptr,
              "an empty province slot answers no culture");
        int cultureCalls = g_provinceCultureCalls;
        Check(ck2net::CharacterProvinceCulture(0, &cultureOut) == 0 &&
                  ck2net::CharacterProvinceCulture(kStandInProvinceSlots + 1, &cultureOut) == 0 &&
                  g_provinceCultureCalls == cultureCalls,
              "the placeholder id and an id past the province table answer no culture, without a call");
        Check(ck2net::CharacterProvinceCulture(1, nullptr) == 0,
              "a null out-pointer answers no culture");

        int religionId = 0;
        void* religionOut = nullptr;
        void* religionGroup = nullptr;
        g_provinceReligionCalls = 0;
        g_provinceReligionProvince = nullptr;
        Check(ck2net::CharacterProvinceReligion(1, &religionId, &religionOut, &religionGroup) == 1 &&
                  religionOut == g_religionCatholic && religionId == 4 &&
                  religionGroup == g_religionGroupChristian &&
                  g_provinceReligionCalls == 1 && g_provinceReligionProvince == g_provinces[1],
              "religion in a province scope reads the engine getter, with its ordinal and group");
        Check(ck2net::CharacterProvinceReligion(2, &religionId, &religionOut, &religionGroup) == 1 &&
                  religionOut == g_religionSunni && religionId == 5,
              "a second province answers its own religion object");
        Check(ck2net::CharacterProvinceReligion(3, &religionId, &religionOut, &religionGroup) == 0 &&
                  religionOut == nullptr && religionId == -1 && religionGroup == nullptr,
              "an empty slot answers no religion and clears its outputs");

        g_setCultureCalls = 0;
        Check(ck2net::CharacterSetCulture(character, g_cultureNorse) == 1 &&
                  g_setCultureCalls == 1 && g_setCultureCharacter == character &&
                  g_setCultureCulture == g_cultureNorse && g_setCultureFlag == 1,
              "SetCulture calls the engine setter with the culture and the body's 1 argument");
        void* readBack = nullptr;
        Check(ck2net::CharacterCultureOf(character, &readBack) == 1 && readBack == g_cultureNorse,
              "the culture the write landed is what the read answers back");
        Place(g_character, ck2net::kCharacterCultureOffset, static_cast<void*>(g_cultureGreek));
        g_setCultureCalls = 0;
        Check(ck2net::CharacterSetCulture(character, g_cultureNoCulture) == 0 &&
                  g_setCultureCalls == 0,
              "a culture object failing its own IsValid refuses the write before the setter");
        Check(ck2net::CharacterSetCulture(character, nullptr) == 0 &&
                  ck2net::CharacterSetCulture(nullptr, g_cultureNorse) == 0,
              "a null culture or an empty character writes nothing");

        // The independent-ruler arm: the liege link is self, the realm wrapper's +0xcc is not a valid
        // character, the realm passes its IsValid, then 0x1404A53C0(realm, culture, 1) runs.
        {
            alignas(16) void* realmVtable[8] = {};
            realmVtable[ck2net::kRealmIsValidSlot / sizeof(void*)] =
                reinterpret_cast<void*>(&ValidRealm);
            alignas(16) unsigned char realm[0x400] = {};
            *reinterpret_cast<void**>(realm) = static_cast<void*>(realmVtable);
            alignas(16) unsigned char wrapper[0x100] = {};
            Place(wrapper, ck2net::kRealmWrapperObjectOffset, static_cast<void*>(realm));
            Place(g_record, ck2net::kRecordRealmWrapperOffset, static_cast<void*>(wrapper));
            Place(g_character, ck2net::kCharacterCourtLinkOffset, static_cast<void*>(g_character));

            g_realmCultureCalls = 0;
            Check(ck2net::CharacterSetCulture(character, g_cultureNorse) == 1 &&
                      g_realmCultureCalls == 1 && g_realmCultureRealm == realm &&
                      g_realmCultureCulture == g_cultureNorse && g_realmCultureRecurse == 1,
                  "an independent ruler also refreshes the realm's title names through 0x1404a53c0");

            Place(wrapper, ck2net::kRealmWrapperTopLiegeOffset,
                  static_cast<void*>(g_character));
            g_realmCultureCalls = 0;
            Check(ck2net::CharacterSetCulture(character, g_cultureGreek) == 1 &&
                      g_realmCultureCalls == 0,
                  "a valid character at the realm wrapper's +0xcc skips the title-name refresh");

            Place(wrapper, ck2net::kRealmWrapperTopLiegeOffset, static_cast<void*>(nullptr));
            realmVtable[ck2net::kRealmIsValidSlot / sizeof(void*)] =
                reinterpret_cast<void*>(&InvalidRealm);
            g_realmCultureCalls = 0;
            Check(ck2net::CharacterSetCulture(character, g_cultureNorse) == 1 &&
                      g_realmCultureCalls == 0,
                  "a realm whose IsValid answers 0 skips the title-name refresh");

            realmVtable[ck2net::kRealmIsValidSlot / sizeof(void*)] =
                reinterpret_cast<void*>(&ValidRealm);
            Place(g_characterFlagB, ck2net::kCharacterValidityFlagsOffset,
                  static_cast<unsigned char>(ck2net::kCharacterValidBit));
            Place(g_character, ck2net::kCharacterCourtLinkOffset,
                  static_cast<void*>(g_characterFlagB));
            g_realmCultureCalls = 0;
            Check(ck2net::CharacterSetCulture(character, g_cultureGreek) == 1 &&
                      g_realmCultureCalls == 0,
                  "a character whose liege is another skips the title-name refresh");

            // The religion effect's holy-order guard reads the same realm title vector at +0x38.
            alignas(16) void* titleVtable[16] = {};
            titleVtable[ck2net::kTitleIsValidSlot / sizeof(void*)] =
                reinterpret_cast<void*>(&ValidRealm);
            alignas(16) unsigned char title[0xA00] = {};
            *reinterpret_cast<void**>(title) = static_cast<void*>(titleVtable);
            void* titles[1] = {title};
            Place(realm, ck2net::kRealmTitleBeginOffset, static_cast<void*>(titles));
            Place(realm, ck2net::kRealmTitleEndOffset,
                  static_cast<void*>(titles + 1));
            Place(g_character, ck2net::kCharacterCourtLinkOffset, static_cast<void*>(nullptr));
            Place(g_character, ck2net::kCharacterReligionOffset,
                  static_cast<void*>(g_religionCatholic));
            Place(title, ck2net::kTitleHolyOrderOffset,
                  static_cast<unsigned char>(ck2net::kTitleHolyOrderBit));
            g_setReligionCalls = 0;
            Check(ck2net::CharacterSetReligion(character, g_religionSunni) == 0 &&
                      g_setReligionCalls == 0,
                  "a realm title carrying the holy-order bit refuses the religion write");
            Place(title, ck2net::kTitleHolyOrderOffset, static_cast<unsigned char>(0));
            g_setReligionCalls = 0;
            Check(ck2net::CharacterSetReligion(character, g_religionSunni) == 1 &&
                      g_setReligionCalls == 1,
                  "without the holy-order bit the same religion write runs");
        }

        FillLiveCharacter();
        Place(g_character, ck2net::kCharacterCultureOffset, static_cast<void*>(g_cultureGreek));
        Place(g_character, ck2net::kCharacterReligionOffset, static_cast<void*>(g_religionCatholic));
        g_setReligionCalls = 0;
        Check(ck2net::CharacterSetReligion(character, g_religionSunni) == 1 &&
                  g_setReligionCalls == 1 && g_setReligionCharacter == character &&
                  g_setReligionReligion == g_religionSunni && g_setReligionFlag1 == 1 &&
                  g_setReligionFlag2 == 0,
              "SetReligion calls the engine setter with the religion and the body's 1, 0 arguments");
        religionOut = nullptr;
        religionId = -1;
        religionGroup = nullptr;
        Check(ck2net::CharacterReligionOf(character, ck2net::kReligionPublic, &religionId,
                                          &religionOut, &religionGroup) == 1 &&
                  religionOut == g_religionSunni && religionId == 5,
              "the religion the write landed is what the read answers back");
        g_setReligionCalls = 0;
        Check(ck2net::CharacterSetReligion(character, g_religionInvalidSecret) == 0 &&
                  g_setReligionCalls == 0,
              "a religion object failing its own IsValid refuses the write before the setter");
        Check(ck2net::CharacterSetReligion(character, nullptr) == 0 &&
                  ck2net::CharacterSetReligion(nullptr, g_religionSunni) == 0,
              "a null religion or an empty character writes nothing");
        FillLiveCharacter();

        // `abdicate` and `banish`: the member delegates to the engine's own Execute body with the
        // exact effect bytes the parser builds and a context scoped to the character.
        {
            alignas(16) unsigned char heir[0x1F0] = {};
            alignas(16) unsigned char heirRecord[0xD70] = {};
            alignas(16) unsigned char heirWrapper[0x20] = {};
            Place(heir, ck2net::kCharacterValidityFlagsOffset,
                  static_cast<unsigned char>(ck2net::kCharacterValidBit));
            Place(heir, ck2net::kCharacterIdOffset, static_cast<std::uint32_t>(4343));
            Place(heir, ck2net::kCharacterRecordOffset, static_cast<void*>(heirRecord));
            Place(heirRecord, ck2net::kRecordRealmWrapperOffset, static_cast<void*>(heirWrapper));
            alignas(16) unsigned char title[0xA00] = {};
            void* heirs[1] = {heir};
            Place(title, ck2net::kTitleHeirBeginOffset, static_cast<void*>(heirs));
            Place(title, ck2net::kTitleHeirCountOffset, static_cast<int>(1));
            void* titles[1] = {title};
            FillLiveCharacter();
            Place(g_character, ck2net::kCharacterTitleBeginOffset, static_cast<void*>(titles));
            Place(g_character, ck2net::kCharacterTitleEndOffset,
                  static_cast<void*>(titles + 1));

            g_abdicateBodyCalls = 0;
            Check(ck2net::CharacterAbdicate(character, 1) == 1 && g_abdicateBodyCalls == 1 &&
                      g_abdicateBodyOperand == 1 && g_abdicateBodyCharacter == character &&
                      Placed<void*>(g_abdicateBodyContext,
                                    ck2net::kEffectContextCharacterOffset) == character,
                  "Abdicate hands the engine body the yes operand and a context scoped to the character");
            unsigned char* heirFlag = static_cast<unsigned char*>(heirWrapper) +
                                      ck2net::kRealmWrapperHeirFlagOffset;
            Check((*heirFlag & ck2net::kRealmWrapperHeirFlagBit) != 0,
                  "the body's heir flag bit lands on the heir's realm wrapper +0x1b3");

            g_abdicateBodyCalls = 0;
            Check(ck2net::CharacterAbdicate(character, 0) == 1 && g_abdicateBodyCalls == 1 &&
                      g_abdicateBodyOperand == 0,
                  "Abdicate(false) hands the body the no operand");

            *heirFlag = 0;
            Place(title, ck2net::kTitleHeirCountOffset, static_cast<int>(0));
            g_abdicateBodyCalls = 0;
            Check(ck2net::CharacterAbdicate(character, 1) == 1 && g_abdicateBodyCalls == 1 &&
                      (*heirFlag & ck2net::kRealmWrapperHeirFlagBit) == 0,
                  "an empty heir list still runs the body (the engine's empty-character fallback) and writes no flag");

            Place(g_character, ck2net::kCharacterValidityFlagsOffset,
                  static_cast<unsigned char>(0));
            g_abdicateBodyCalls = 0;
            Check(ck2net::CharacterAbdicate(character, 1) == 0 && g_abdicateBodyCalls == 0 &&
                      ck2net::CharacterAbdicate(nullptr, 1) == 0 && g_abdicateBodyCalls == 0,
                  "a dead or null handle is refused before the abdicate body");
            FillLiveCharacter();

            const int savedSeed = Placed<int>(g_scopeLive, ck2net::kEffectContextRandomOffset);
            Place(g_scopeLive, ck2net::kEffectContextRandomOffset, static_cast<int>(12345));
            g_banishBodyCalls = 0;
            Check(ck2net::CharacterBanish(character) == 1 && g_banishBodyCalls == 1 &&
                      g_banishBodyRandomFlag == 0 && g_banishBodyReverseFlag == 0 &&
                      g_banishBodyCharacter == character && g_banishBodySeedIn == 12345,
                  "Banish hands the body the yes arm (effect+0xb0 = 0, +0xb1 = 0) and the context's PRNG word");
            const std::uint32_t first =
                static_cast<std::uint32_t>(12345) * 0x343fdu + 0x269ec3u;
            const std::uint32_t second = first * 0x343fdu + 0x269ec3u;
            Check(g_banishBodySeedOut == static_cast<int>(second) &&
                      Placed<int>(g_scopeLive, ck2net::kEffectContextRandomOffset) ==
                          static_cast<int>(second),
                  "the body's advanced PRNG word is written back to the live evaluation context");
            Place(g_character, ck2net::kCharacterValidityFlagsOffset,
                  static_cast<unsigned char>(0));
            g_banishBodyCalls = 0;
            Check(ck2net::CharacterBanish(character) == 0 && g_banishBodyCalls == 0 &&
                      ck2net::CharacterBanish(nullptr) == 0 && g_banishBodyCalls == 0,
                  "a dead or null handle is refused before the banish body");
            Place(g_scopeLive, ck2net::kEffectContextRandomOffset, savedSeed);
            FillLiveCharacter();
        }
        {
            ck2net::CharacterEngine withoutEffects = engine;
            withoutEffects.abdicateEffect = nullptr;
            withoutEffects.banishEffect = nullptr;
            ck2net::Character_Initialize(withoutEffects);
            g_logLines.clear();
            Check(ck2net::CharacterAbdicate(character, 1) == 0 &&
                      ck2net::CharacterBanish(character) == 0,
                  "without the bodies the two members refuse");
            Check(Logged("abdicate: the effect body 0x1405b07a0 did not resolve") &&
                      Logged("banish: the effect body 0x140592660 did not resolve"),
                  "and each names its missing body");
            ck2net::Character_Initialize(engine);
        }

        // `is_female`: the +0x1e9 sex bit behind the validity gate.
        Check(ck2net::CharacterIsFemale(character) == 0,
              "a character without the sex bit is not is_female");
        Place(character, ck2net::kCharacterValidityFlagsOffset,
              static_cast<unsigned char>(ck2net::kCharacterValidBit | ck2net::kCharacterSexBit));
        Check(ck2net::CharacterIsFemale(character) == 1,
              "is_female reads bit 2 of +0x1e9, the same bit same_sex compares");
        Place(character, ck2net::kCharacterValidityFlagsOffset,
              static_cast<unsigned char>(ck2net::kCharacterSexBit));
        Check(ck2net::CharacterIsFemale(character) == 0,
              "with the validity bit clear the body's gate answers false, whatever the sex bit");
        FillLiveCharacter();

        // `is_lover`: the argument's record+0xbac..+0xbb4 set holds the scope character.
        {
            void* love[1] = {character};
            Place(s_pairOtherRecord, ck2net::kRecordLoverBeginOffset,
                  static_cast<void*>(love));
            Place(s_pairOtherRecord, ck2net::kRecordLoverEndOffset,
                  static_cast<void*>(love + 1));
            Check(ck2net::CharacterIsLover(character, other) == 1,
                  "is_lover walks the other handle's lover set for the scope character");
            void* stranger[1] = {s_liegeNext};
            Place(s_pairOtherRecord, ck2net::kRecordLoverBeginOffset,
                  static_cast<void*>(stranger));
            Place(s_pairOtherRecord, ck2net::kRecordLoverEndOffset,
                  static_cast<void*>(stranger + 1));
            Check(ck2net::CharacterIsLover(character, other) == 0,
                  "a lover set without the scope character is false");
            Place(s_pairOtherRecord, ck2net::kRecordLoverEndOffset,
                  static_cast<void*>(stranger));
            Check(ck2net::CharacterIsLover(character, other) == 0,
                  "an empty lover set is false, not a read past the end");
            Place(s_pairOtherRecord, ck2net::kRecordLoverEndOffset,
                  static_cast<void*>(stranger + 1));
            Place(other, ck2net::kCharacterValidityFlagsOffset, static_cast<unsigned char>(0));
            Check(ck2net::CharacterIsLover(character, other) == 0,
                  "a dead other answers 0, the member's fail-closed choice - the body "
                  "falls back to the scope's own last lover instead");
            Check(ck2net::CharacterIsLover(nullptr, other) == 0 &&
                      ck2net::CharacterIsLover(character, nullptr) == 0,
                  "a null handle answers false");
            FillStandInCharacter(other, s_pairOtherRecord, 5001);
        }

        // `is_patrician`: the family_palace nav body's title passes its own IsValid.
        g_familyPalaceAnswer = g_title;
        g_titleValid = 1;
        g_titleCalls = 0;
        g_familyPalaceCalls = 0;
        Check(ck2net::CharacterIsPatrician(character) == 1 && g_familyPalaceCalls == 1 &&
                  g_titleCalls == 1,
              "is_patrician asks the family_palace nav once and the title's IsValid once");
        g_titleValid = 0;
        Check(ck2net::CharacterIsPatrician(character) == 0,
              "a family-palace title that fails IsValid is not a patrician");
        g_familyPalaceAnswer = nullptr;
        Check(ck2net::CharacterIsPatrician(character) == 0,
              "no family-palace body answers false");
        Check(ck2net::CharacterIsPatrician(nullptr) == 0,
              "a null handle answers false");
        g_titleValid = 1;

        // `is_heretic`: the public faith's parent religion passes its own IsValid.
        FillHeresyFixtures();
        Place(g_character, ck2net::kCharacterReligionOffset,
              static_cast<void*>(g_religionSunni));
        Check(ck2net::CharacterIsHeretic(character) == 1,
              "sunni's parent is catholic, so the faith is a heresy");
        Place(g_character, ck2net::kCharacterReligionOffset,
              static_cast<void*>(g_religionCatholic));
        Check(ck2net::CharacterIsHeretic(character) == 0,
              "catholic has no parent faith, so it is not a heresy");
        Place(g_character, ck2net::kCharacterReligionOffset, static_cast<void*>(nullptr));
        Check(ck2net::CharacterIsHeretic(character) == 0,
              "a character with no live religion answers false");
        Check(ck2net::CharacterIsHeretic(nullptr) == 0, "a null handle answers false");

        // `is_close_relative`: the relation-kind code is one the clause's switch accepts.
        g_relationKindAnswer = 0x01;  // a parent/child code
        g_relationKindCalls = 0;
        Check(ck2net::CharacterIsCloseRelative(character, other) == 1 &&
                  g_relationKindCalls == 1,
              "is_close_relative accepts a close-relative code and asks once");
        g_relationKindAnswer = 0x38;  // friend, outside the set
        Check(ck2net::CharacterIsCloseRelative(character, other) == 0,
              "a friend code is not a close relative, the body's switch excludes it");
        g_relationKindAnswer = 0x3b;  // no relation, the function's own "unrelated"
        Check(ck2net::CharacterIsCloseRelative(character, other) == 0,
              "the no-relation code is false, the switch's default");
        g_relationKindAnswer = 0x29;  // inside the switch's lower accepted run
        Check(ck2net::CharacterIsCloseRelative(character, other) == 1,
              "a code inside the lower accepted run is accepted");
        g_relationKindAnswer = 0x2c;  // where that run ends
        Check(ck2net::CharacterIsCloseRelative(character, other) == 1,
              "the lower accepted run's last code is accepted");
        g_relationKindAnswer = 0x2d;  // 0x1402099B0#L268-L272 answers it, the switch has no case
        Check(ck2net::CharacterIsCloseRelative(character, other) == 0,
              "the interior hole 0x2d is false - the switch has no case for it");
        g_relationKindAnswer = 0x2e;  // where the upper run starts
        Check(ck2net::CharacterIsCloseRelative(character, other) == 1,
              "the upper accepted run's first code is accepted");
        g_relationKindAnswer = 0x21;  // the hole between 0x20 and 0x28
        Check(ck2net::CharacterIsCloseRelative(character, other) == 0,
              "the hole the body's switch leaves is false");
        Check(ck2net::CharacterIsCloseRelative(nullptr, other) == 0,
              "a null scope answers false");

        // `is_mother`: the argument's mother link is the scope character.
        Place(other, ck2net::kCharacterMotherOffset, character);
        Check(ck2net::CharacterIsMotherOf(character, other) == 1,
              "is_mother is the argument's +0xd8 link against the scope");
        Place(other, ck2net::kCharacterMotherOffset, s_liegeNext);
        Check(ck2net::CharacterIsMotherOf(character, other) == 0,
              "a different mother is false");
        Place(other, ck2net::kCharacterValidityFlagsOffset, static_cast<unsigned char>(0));
        Check(ck2net::CharacterIsMotherOf(character, other) == 0,
              "a destroyed argument answers false");
        Check(ck2net::CharacterIsMotherOf(nullptr, other) == 0,
              "a null scope answers false");
        FillLiveCharacter();
    }
    FillLiveCharacter();

    Check(ck2net::CharacterIsAi(character) == 1,
          "a character whose player bit is clear is AI - the body's negation");
    Place(g_record, ck2net::kRecordFlagsOffset,
          static_cast<unsigned char>(ck2net::kRecordPlayerBit));
    Check(ck2net::CharacterIsAi(character) == 0,
          "the player bit set makes the character the human player's, so it is not AI");
    Place(g_record, ck2net::kRecordFlagsOffset, static_cast<unsigned char>(0x01 | 0x04 | 0x08 | 0x80));
    Check(ck2net::CharacterIsAi(character) == 1,
          "the flags byte's other bits do not make a character a player");
    Place(g_record, ck2net::kRecordFlagsOffset, static_cast<unsigned char>(0));
    Check(ck2net::CharacterIsAi(nullptr) == 0, "a null handle answers false and reads nothing");
    Place(g_character, ck2net::kCharacterValidityFlagsOffset, static_cast<unsigned char>(0));
    Check(ck2net::CharacterIsAi(character) == 1,
          "a destroyed character answers from its record - the body has no validity gate");
    Place(g_character, ck2net::kCharacterValidityFlagsOffset,
          static_cast<unsigned char>(ck2net::kCharacterValidBit));
    Place(g_character, ck2net::kCharacterRecordOffset, static_cast<void*>(nullptr));
    Check(ck2net::CharacterIsAi(character) == 1,
          "a character with no record answers true, which is the body's own answer");
    FillLiveCharacter();

    Check(ck2net::CharacterIsValidScope(character, ck2net::kScopeValidityCharacter) == 1,
          "IsValidScope asks the character bit for kind Character");
    Place(g_character, ck2net::kCharacterValidityFlagsOffset, static_cast<unsigned char>(0));
    Check(ck2net::CharacterIsValidScope(character, ck2net::kScopeValidityCharacter) == 0,
          "a destroyed character is invalid through IsValidScope");
    Place(g_character, ck2net::kCharacterValidityFlagsOffset,
          static_cast<unsigned char>(ck2net::kCharacterValidBit));
    Check(ck2net::CharacterIsValidScope(nullptr, ck2net::kScopeValidityCharacter) == 0 &&
              ck2net::CharacterIsValidScope(nullptr, ck2net::kScopeValidityTitle) == 0,
          "a null object is invalid for every kind");

    g_titleCalls = 0;
    Check(ck2net::CharacterIsValidScope(g_title, ck2net::kScopeValidityTitle) == 1,
          "IsValidScope asks the title's vtable at +0x40 for kind Title");
    Check(g_titleCalls == 1, "the title arm makes the engine's own call");
    g_titleValid = 0;
    Check(ck2net::CharacterIsValidScope(g_title, ck2net::kScopeValidityTitle) == 0,
          "a title whose IsValid is false is invalid");
    g_titleValid = 1;
    Check(ck2net::CharacterIsValidScope(reinterpret_cast<void*>(0x10),
                                        ck2net::kScopeValidityTitle) == 0,
          "a faulting title read answers 0, not a crash");

    g_logLines.clear();
    g_dynastyCalls = 0;
    Check(ck2net::CharacterIsValidScope(character, ck2net::kScopeValidityDynasty) == 1,
          "kind 6 answers the real dynasty's slot 9 (1)");
    Check(g_dynastyCalls == 1, "kind 6 makes the dynasty's own call, once");
    Check(g_logLines.empty(), "a real dynasty is an answer, not a refusal");

    Place(g_character, ck2net::kCharacterDynastyOffset, static_cast<void*>(g_noDynasty));
    g_dynastyCalls = 0;
    Check(ck2net::CharacterIsValidScope(character, ck2net::kScopeValidityDynasty) == 0,
          "kind 6 answers NO_DYNASTY's slot 9 (0) - the lowborn character");
    Check(g_dynastyCalls == 1, "the NO_DYNASTY arm is still the engine's own call");
    Place(g_character, ck2net::kCharacterDynastyOffset, static_cast<void*>(g_dynasty));

    g_logLines.clear();
    g_dynastyCalls = 0;
    Place(g_character, ck2net::kCharacterValidityFlagsOffset, static_cast<unsigned char>(0));
    Check(ck2net::CharacterIsValidScope(character, ck2net::kScopeValidityDynasty) == 0,
          "an invalid character is refused, not answered from its +0xc0");
    Check(g_dynastyCalls == 0, "the gate runs before the dynasty call");
    Check(g_logLines.size() == 1, "the invalid character refusal is one line");
    Check(ck2net::CharacterIsValidScope(character, ck2net::kScopeValidityDynasty) == 0 &&
              g_logLines.size() == 1,
          "a repeated invalid character does not write a second line");
    Place(g_character, ck2net::kCharacterValidityFlagsOffset,
          static_cast<unsigned char>(ck2net::kCharacterValidBit));

    g_logLines.clear();
    g_dynastyCalls = 0;
    Place(g_character, ck2net::kCharacterDynastyOffset, nullptr);
    Check(ck2net::CharacterIsValidScope(character, ck2net::kScopeValidityDynasty) == 0,
          "a null +0xc0 is refused, not dereferenced");
    Check(g_dynastyCalls == 0, "no call is made on a null dynasty");
    Check(g_logLines.size() == 1, "the null dynasty refusal is one line");
    Check(ck2net::CharacterIsValidScope(character, ck2net::kScopeValidityDynasty) == 0 &&
              g_logLines.size() == 1,
          "a repeated null dynasty does not write a second line");

    Place(g_character, ck2net::kCharacterDynastyOffset, reinterpret_cast<void*>(0x10));
    Check(ck2net::CharacterIsValidScope(character, ck2net::kScopeValidityDynasty) == 0,
          "a dynasty pointer that cannot be read answers 0");
    FillLiveCharacter();

    g_logLines.clear();
    Check(ck2net::CharacterIsValidScope(character, ck2net::kScopeValidityBloodline) == 0 &&
              ck2net::CharacterIsValidScope(character, 5) == 0 &&
              ck2net::CharacterIsValidScope(character, 99) == 0,
          "bloodline and unassigned kinds are refused, never guessed");
    Check(g_logLines.size() == 3, "each refused kind is one line");
    Check(Logged("scope kind 4") && Logged("scope kind 5") && Logged("scope kind 99"),
          "the refusal lines name the kind");
    g_logLines.clear();
    Check(ck2net::CharacterIsValidScope(character, ck2net::kScopeValidityBloodline) == 0 &&
              g_logLines.empty(),
          "a repeated refused kind does not write a second line");

    g_logLines.clear();
    Check(ck2net::CharacterIsValidScope(reinterpret_cast<void*>(1),
                                        ck2net::kScopeValidityProvince) == 1,
          "province id 1, a real slot, is valid");
    Check(ck2net::CharacterIsValidScope(reinterpret_cast<void*>(2),
                                        ck2net::kScopeValidityProvince) == 1,
          "province id 2, a real slot, is valid");
    Check(ck2net::CharacterIsValidScope(reinterpret_cast<void*>(4),
                                        ck2net::kScopeValidityProvince) == 1,
          "province id 4, a real slot, is valid");
    Check(ck2net::CharacterIsValidScope(reinterpret_cast<void*>(3),
                                        ck2net::kScopeValidityProvince) == 0,
          "an empty province slot is invalid");
    Check(ck2net::CharacterIsValidScope(reinterpret_cast<void*>(0),
                                        ck2net::kScopeValidityProvince) == 0,
          "province id 0 is not a province");
    Check(ck2net::CharacterIsValidScope(
              reinterpret_cast<void*>(static_cast<std::uintptr_t>(kStandInProvinceSlots)),
              ck2net::kScopeValidityProvince) == 0,
          "an id past the table's range is invalid");
    Check(g_logLines.empty(), "a valid and an out-of-range id write no line");
    g_worldCell = nullptr;
    Check(ck2net::CharacterIsValidScope(reinterpret_cast<void*>(1),
                                        ck2net::kScopeValidityProvince) == 0 &&
              g_logLines.size() == 1,
          "a null world is a refusal with one line");
    Check(ck2net::CharacterIsValidScope(reinterpret_cast<void*>(1),
                                        ck2net::kScopeValidityProvince) == 0 &&
              g_logLines.size() == 1,
          "a repeated null world does not write a second line");
    FillProvinceFixtures();
    g_logLines.clear();

    FillWorldFixtures();
    SetWorldDate(100, 0);
    g_logLines.clear();
    const int charactersBefore = ck2net::WorldSourceMaterialisations(ck2net::kWorldSourceCharacters);
    Check(ck2net::WorldSourceCount(ck2net::kWorldSourceCharacters, "mod_walk") ==
              kStandInWorldCharacterCount,
          "the character source answers the stand-in vector's length");
    Check(ck2net::WorldSourceMaterialisations(ck2net::kWorldSourceCharacters) ==
              charactersBefore + 1,
          "the first request in a day materialises once");
    Check(ck2net::WorldSourceDay(ck2net::kWorldSourceCharacters) == 100,
          "the array carries the day it was taken on");
    int worldId = -1;
    Check(ck2net::WorldSourceStep(ck2net::kWorldSourceCharacters, 0, &worldId) ==
                  kStandInWorldCharacterCount &&
              worldId == 11,
          "step 0 is the first vector element's id, in order");
    Check(ck2net::WorldSourceStep(ck2net::kWorldSourceCharacters, 1, &worldId) ==
                  kStandInWorldCharacterCount &&
              worldId == 12,
          "step 1 is the second id");
    Check(ck2net::WorldSourceStep(ck2net::kWorldSourceCharacters, 3, &worldId) ==
                  kStandInWorldCharacterCount &&
              worldId == 14,
          "step 3 is the fourth id");
    worldId = 999;
    Check(ck2net::WorldSourceStep(ck2net::kWorldSourceCharacters, 4, &worldId) ==
                  kStandInWorldCharacterCount &&
              worldId == -1,
          "a step past the end answers the count and clears the id");

    Check(ck2net::WorldSourceCount(ck2net::kWorldSourceCharacters, "mod_walk") ==
                  kStandInWorldCharacterCount &&
              ck2net::WorldSourceMaterialisations(ck2net::kWorldSourceCharacters) ==
                  charactersBefore + 1,
          "a second request in the same day reuses the array (no second materialisation)");

    std::memset(g_worldCharacterGrown, 0, sizeof(g_worldCharacterGrown));
    const std::uint32_t bornId = 15;
    std::memcpy(g_worldCharacterGrown + ck2net::kCharacterIdOffset, &bornId, sizeof(bornId));
    g_worldCharacterGrown[ck2net::kCharacterValidityFlagsOffset] = ck2net::kCharacterValidBit;
    for (int index = 0; index < kStandInWorldCharacterCount; ++index) {
        g_worldCharacterVectorGrown[index] = g_worldCharacterVector[index];
    }
    g_worldCharacterVectorGrown[kStandInWorldCharacterCount] = g_worldCharacterGrown;
    void* grownBegin = g_worldCharacterVectorGrown;
    void* grownEnd = g_worldCharacterVectorGrown + kStandInWorldCharacterCount + 1;
    std::memcpy(g_world + ck2net::kWorldCharacterBeginOffset, &grownBegin, sizeof(grownBegin));
    std::memcpy(g_world + ck2net::kWorldCharacterEndOffset, &grownEnd, sizeof(grownEnd));
    const std::uint32_t grownHighest = bornId;
    std::memcpy(g_world + ck2net::kWorldHighestCharacterIdOffset, &grownHighest,
                sizeof(grownHighest));
    Check(ck2net::WorldSourceCount(ck2net::kWorldSourceCharacters, "mod_walk") ==
                  kStandInWorldCharacterCount &&
              ck2net::WorldSourceMaterialisations(ck2net::kWorldSourceCharacters) ==
                  charactersBefore + 1,
          "a birth that reallocates the vector does not rebuild the day's array");

    SetWorldDate(101, 0);
    Check(ck2net::WorldSourceCount(ck2net::kWorldSourceCharacters, "mod_walk") ==
                  kStandInWorldCharacterCount + 1 &&
              ck2net::WorldSourceMaterialisations(ck2net::kWorldSourceCharacters) ==
                  charactersBefore + 2,
          "a new game day rematerialises the array and sees the new character");

    FillWorldFixtures();
    SetWorldDate(150, 0);
    const int epochBefore = ck2net::WorldSourceMaterialisations(ck2net::kWorldSourceCharacters);
    Check(ck2net::WorldSourceCount(ck2net::kWorldSourceCharacters, "mod_epoch") ==
              kStandInWorldCharacterCount,
          "the epoch fixture materialises once");
    for (int index = 0; index < kStandInWorldCharacterCount; ++index) {
        const std::uint32_t id = static_cast<std::uint32_t>(21 + index);
        std::memcpy(g_worldCharacters[index] + ck2net::kCharacterIdOffset, &id, sizeof(id));
    }
    ck2net::WorldEpochBump();
    int epochId = -1;
    Check(ck2net::WorldSourceCount(ck2net::kWorldSourceCharacters, "mod_epoch") ==
                  kStandInWorldCharacterCount &&
              ck2net::WorldSourceMaterialisations(ck2net::kWorldSourceCharacters) ==
                  epochBefore + 2,
          "a load epoch bump rematerialises even when every pointer stamp is unchanged");
    Check(ck2net::WorldSourceStep(ck2net::kWorldSourceCharacters, 0, &epochId) ==
                  kStandInWorldCharacterCount &&
              epochId == 21,
          "and the rebuilt array holds the new ids");

    void* byIdObject = nullptr;
    const int clonesBefore = g_scopeClones;
    Check(ck2net::WorldCharacterById(11, &byIdObject) == 1 &&
              byIdObject == g_worldCharacters[0],
          "ById resolves a live id through the by-id resolver");
    byIdObject = reinterpret_cast<void*>(0x1);
    Check(ck2net::WorldCharacterById(13, &byIdObject) == 0 && byIdObject == nullptr,
          "ById answers invalid for a dead character");
    Check(ck2net::WorldCharacterById(999, &byIdObject) == 0 && byIdObject == nullptr,
          "ById answers invalid for an id no character carries");
    Check(ck2net::WorldCharacterById(0, &byIdObject) == 0 && byIdObject == nullptr,
          "ById refuses id 0 without calling the resolver");
    Check(g_scopeClones == clonesBefore, "ById resolves without cloning a context");

    FillWorldFixtures();
    SetWorldDate(200, 0);
    g_logLines.clear();
    Check(ck2net::WorldSourceCount(ck2net::kWorldSourceCharacters, "mod_twice") ==
              kStandInWorldCharacterCount &&
              g_logLines.empty(),
          "the first scan by a mod in a day is silent");
    Check(ck2net::WorldSourceCount(ck2net::kWorldSourceCharacters, "mod_twice") ==
                  kStandInWorldCharacterCount &&
              g_logLines.size() == 1 && Logged("mod_twice"),
          "the second scan by a mod in a day writes one line naming it");
    Check(ck2net::WorldSourceCount(ck2net::kWorldSourceCharacters, "mod_twice") ==
                  kStandInWorldCharacterCount &&
              g_logLines.size() == 1,
          "a third scan does not repeat the line");
    SetWorldDate(201, 0);
    Check(ck2net::WorldSourceCount(ck2net::kWorldSourceCharacters, "mod_twice") ==
                  kStandInWorldCharacterCount &&
              g_logLines.size() == 1,
          "a new day starts the counter again, so the first scan is silent");
    Check(ck2net::WorldSourceCount(ck2net::kWorldSourceCharacters, "mod_twice") ==
                  kStandInWorldCharacterCount &&
              g_logLines.size() == 2,
          "and its second scan speaks once");

    FillWorldFixtures();
    SetWorldDate(300, 0);
    g_logLines.clear();
    Check(ck2net::WorldSourceCount(ck2net::kWorldSourceProvinces, "mod_prov") == 3,
          "the province source answers the non-null slots");
    int provinceId = -1;
    Check(ck2net::WorldSourceStep(ck2net::kWorldSourceProvinces, 0, &provinceId) == 3 &&
              provinceId == 1,
          "province step 0 is id 1 (slot 0 is the placeholder)");
    Check(ck2net::WorldSourceStep(ck2net::kWorldSourceProvinces, 1, &provinceId) == 3 &&
              provinceId == 2,
          "province step 1 is id 2");
    Check(ck2net::WorldSourceStep(ck2net::kWorldSourceProvinces, 2, &provinceId) == 3 &&
              provinceId == 4,
          "province step 2 is id 4 (the null slot 3 is skipped)");
    Check(ck2net::WorldSourceMaterialisations(ck2net::kWorldSourceProvinces) >= 1,
          "the province source materialises its own array");
    g_logLines.clear();

    // Title world source (source 2): the allocated pool ids in pool order, one array per day,
    // exact-tuple reuse, the load epoch and an unreadable pool.
    Check(FillTitleFixtures(), "the stand-in title pool is allocated for the title source");
    FillWorldFixtures();
    SetWorldDate(400, 0);
    g_logLines.clear();
    const int titleBefore = ck2net::WorldSourceMaterialisations(ck2net::kWorldSourceTitles);
    const int titleCount = static_cast<int>(kStandInTitleCount);
    Check(ck2net::WorldSourceCount(ck2net::kWorldSourceTitles, "mod_title") == titleCount,
          "the title source answers every allocated pool entry");
    Check(ck2net::WorldSourceMaterialisations(ck2net::kWorldSourceTitles) == titleBefore + 1,
          "the title source materialises once per day");
    Check(ck2net::WorldSourceDay(ck2net::kWorldSourceTitles) == 400,
          "the title array carries the day it was taken on");
    int titleId = -1;
    Check(ck2net::WorldSourceStep(ck2net::kWorldSourceTitles, 0, &titleId) == titleCount &&
              titleId == 0,
          "title step 0 is pool id 0, a real slot and not the empty singleton");
    Check(ck2net::WorldSourceStep(ck2net::kWorldSourceTitles, 1, &titleId) == titleCount &&
              titleId == 1,
          "title step 1 is pool id 1");
    Check(ck2net::WorldSourceStep(ck2net::kWorldSourceTitles, titleCount - 1, &titleId) ==
                  titleCount &&
              titleId == titleCount - 1,
          "the last title step is the last pool id");
    titleId = 999;
    Check(ck2net::WorldSourceStep(ck2net::kWorldSourceTitles, titleCount, &titleId) ==
                  titleCount &&
              titleId == -1,
          "a title step past the end answers the count and clears the id");
    Check(ck2net::WorldSourceCount(ck2net::kWorldSourceTitles, "mod_title") == titleCount &&
              ck2net::WorldSourceMaterialisations(ck2net::kWorldSourceTitles) == titleBefore + 1,
          "a second title request in the same day reuses the array");
    Check(ck2net::WorldSourceCount(ck2net::kWorldSourceTitles, "mod_title") == titleCount &&
              g_logLines.size() == 1 && Logged("mod_title") && Logged("title world source"),
          "the second title scan by a caller in a day is attributed with one line naming title");
    Check(ck2net::WorldSourceStep(ck2net::kWorldSourceTitles, -1, nullptr) == titleCount &&
              ck2net::WorldSourceMaterialisations(ck2net::kWorldSourceTitles) == titleBefore + 1,
          "the count-only title form records no scan and no materialisation");

    SetWorldDate(402, 0);
    g_logLines.clear();
    Check(ck2net::WorldSourceCount(ck2net::kWorldSourceTitles, "mod_title") == titleCount,
          "the next day's title request materialises the day's array");
    const int afterDay402 = ck2net::WorldSourceMaterialisations(ck2net::kWorldSourceTitles);
    // Free slot 5 (a null entry), mark slot 7 free and point entry 9 at the wrong record, with
    // the pool's used count following the frees the way the pool header does.
    void* savedEntry5 = g_titleEntries[5].slot;
    g_titleEntries[5].slot = nullptr;
    const std::uint32_t freeMarker = ck2net::kTitleMarkerFree;
    std::uint32_t savedMarker7 = 0;
    std::memcpy(&savedMarker7, StandInTitleRecord(7) + ck2net::kTitleRecordIdOffset,
                sizeof(savedMarker7));
    std::memcpy(StandInTitleRecord(7) + ck2net::kTitleRecordIdOffset, &freeMarker,
                sizeof(freeMarker));
    void* savedEntry9 = g_titleEntries[9].slot;
    g_titleEntries[9].slot = StandInTitleRecord(8);
    const std::uint32_t usedAfterFree = static_cast<std::uint32_t>(titleCount - 3);
    std::memcpy(g_titlePool + ck2net::kTitlePoolUsed, &usedAfterFree, sizeof(usedAfterFree));
    Check(ck2net::WorldSourceCount(ck2net::kWorldSourceTitles, "mod_title") == titleCount - 3 &&
              ck2net::WorldSourceMaterialisations(ck2net::kWorldSourceTitles) == afterDay402 + 1,
          "a pool change rematerialises the day's title array and skips the freed slots");
    Check(ck2net::WorldSourceStep(ck2net::kWorldSourceTitles, 4, &titleId) == titleCount - 3 &&
              titleId == 4,
          "the freed-slot walk keeps id 4 before the first skipped id");
    Check(ck2net::WorldSourceStep(ck2net::kWorldSourceTitles, 5, &titleId) == titleCount - 3 &&
              titleId == 6,
          "the free entry 5 is skipped next to the free marker 7 and the unowned entry 9");
    Check(ck2net::WorldSourceStep(ck2net::kWorldSourceTitles, 7, &titleId) == titleCount - 3 &&
              titleId == 10,
          "and the walk resumes before id 10");
    g_titleEntries[5].slot = savedEntry5;
    std::memcpy(StandInTitleRecord(7) + ck2net::kTitleRecordIdOffset, &savedMarker7,
                sizeof(savedMarker7));
    g_titleEntries[9].slot = savedEntry9;
    const std::uint32_t usedRestored = static_cast<std::uint32_t>(titleCount);
    std::memcpy(g_titlePool + ck2net::kTitlePoolUsed, &usedRestored, sizeof(usedRestored));
    Check(ck2net::WorldSourceCount(ck2net::kWorldSourceTitles, "mod_title") == titleCount &&
              ck2net::WorldSourceMaterialisations(ck2net::kWorldSourceTitles) == afterDay402 + 2,
          "restoring the pool header rebuilds the full id array again");

    const int beforeHighest = ck2net::WorldSourceMaterialisations(ck2net::kWorldSourceTitles);
    const std::uint32_t changedHighest = static_cast<std::uint32_t>(titleCount - 2);
    std::memcpy(g_titlePool + ck2net::kTitlePoolHighestId, &changedHighest, sizeof(changedHighest));
    Check(ck2net::WorldSourceCount(ck2net::kWorldSourceTitles, "mod_title") == titleCount &&
              ck2net::WorldSourceMaterialisations(ck2net::kWorldSourceTitles) ==
                  beforeHighest + 1,
          "a changed highest id rematerialises the same day (the reuse is exact equality)");
    const std::uint32_t savedHighest = static_cast<std::uint32_t>(titleCount - 1);
    std::memcpy(g_titlePool + ck2net::kTitlePoolHighestId, &savedHighest, sizeof(savedHighest));
    Check(ck2net::WorldSourceCount(ck2net::kWorldSourceTitles, "mod_title") == titleCount &&
              ck2net::WorldSourceMaterialisations(ck2net::kWorldSourceTitles) ==
                  beforeHighest + 2,
          "restoring the highest id is a second tuple change");

    const int beforeTitleEpoch =
        ck2net::WorldSourceMaterialisations(ck2net::kWorldSourceTitles);
    ck2net::WorldEpochBump();
    Check(ck2net::WorldSourceCount(ck2net::kWorldSourceTitles, "mod_epoch") == titleCount &&
              ck2net::WorldSourceMaterialisations(ck2net::kWorldSourceTitles) ==
                  beforeTitleEpoch + 1,
          "a load epoch bump rematerialises the title array the same day");

    g_logLines.clear();
    void* savedPoolCell = g_titlePoolCell;
    g_titlePoolCell = nullptr;
    Check(ck2net::WorldSourceCount(ck2net::kWorldSourceTitles, "mod_title") == 0 &&
              g_logLines.size() == 1 && Logged("title pool"),
          "an unreadable title pool answers no ids with one line");
    Check(ck2net::WorldSourceCount(ck2net::kWorldSourceTitles, "mod_title") == 0 &&
              g_logLines.size() == 1,
          "a repeated unreadable title pool does not write a second line");
    titleId = 999;
    Check(ck2net::WorldSourceStep(ck2net::kWorldSourceTitles, 0, &titleId) == 0 &&
              titleId == -1,
          "no title id is served while the pool is unreadable");
    g_titlePoolCell = savedPoolCell;
    g_logLines.clear();

    FillWorldFixtures();
    SetWorldDate(350, 0);
    void* noCharacters = nullptr;
    std::memcpy(g_world + ck2net::kWorldCharacterBeginOffset, &noCharacters, sizeof(noCharacters));
    std::memcpy(g_world + ck2net::kWorldCharacterEndOffset, &noCharacters, sizeof(noCharacters));
    g_logLines.clear();
    Check(ck2net::WorldSourceCount(ck2net::kWorldSourceCharacters, "mod_empty") == 0 &&
              g_logLines.empty(),
          "an empty character vector is 0 ids, not an unreadable source");
    g_logLines.clear();

    Check(ck2net::CharacterHasTrait(character, "brave") == 1,
          "HasTrait finds a trait id present in the +0x150 set");
    const std::uint16_t withoutBrave[1] = {12};
    Place(g_character, ck2net::kCharacterTraitBeginOffset,
          static_cast<const void*>(withoutBrave));
    Place(g_character, ck2net::kCharacterTraitEndOffset,
          static_cast<const void*>(withoutBrave + 1));
    Check(ck2net::CharacterHasTrait(character, "brave") == 0,
          "a resolved trait whose id is not in the set is false");
    FillLiveCharacter();
    Check(ck2net::CharacterHasTrait(character, "craven") == 0,
          "an unknown trait name is false (its IsValid says no)");
    Check(ck2net::CharacterHasTrait(nullptr, "brave") == 0, "HasTrait of a null character is false");
    Check(ck2net::CharacterHasTrait(character, nullptr) == 0, "HasTrait without a name is false");

    FillLiveCharacter();
    int braveId = -1;
    void* braveTrait = nullptr;
    g_resolveNamedCalls = 0;
    Check(ck2net::CharacterTraitNamed("brave", &braveId, &braveTrait) == 1 &&
              braveId == 7 && braveTrait == g_trait && g_resolveNamedCalls == 1,
          "TraitNamed resolves the name once and answers the engine id and object");
    g_resolveNamedCalls = 0;
    Check(ck2net::CharacterHasTraitId(character, braveId) == 1 &&
              ck2net::CharacterHasTraitId(character, braveId) == 1 &&
              g_resolveNamedCalls == 0,
          "two HasTraitId calls do no engine name lookup");
    Check(ck2net::CharacterHasTraitId(character, 12) == 1 &&
              ck2net::CharacterHasTraitId(character, 99) == 0,
          "HasTraitId compares the id against the character's vector");
    Check(ck2net::CharacterHasTraitId(nullptr, 7) == 0 &&
              ck2net::CharacterHasTraitId(character, -1) == 0,
          "HasTraitId refuses an empty character and a negative id");
    int unknownId = 0;
    void* unknownTrait = nullptr;
    Check(ck2net::CharacterTraitNamed("not_a_trait", &unknownId, &unknownTrait) == 0 &&
              unknownId == -1 && unknownTrait == nullptr,
          "TraitNamed answers no id and no object for an unknown name");

    ck2net::CharacterAddTrait(character, "brave");
    Check(g_addTraitCharacter == character && g_addTraitTrait == g_trait && g_addTraitMode == 1,
          "AddTrait calls the engine's insert with the resolved trait");
    Check(g_eraseTraitCharacter == nullptr, "and never reaches the erase body");
    g_addTraitCharacter = nullptr;
    g_logLines.clear();
    ck2net::CharacterAddTrait(character, "not_a_trait");
    Check(g_addTraitCharacter == nullptr, "an unknown trait name adds nothing");
    Check(Logged("[1] add_trait: 'not_a_trait' is not a trait"), "the unknown trait is logged");

    FillLiveCharacter();
    int traitId = -1;
    Check(ck2net::CharacterTraitSet(character, -1, &traitId) == 2 && traitId == -1,
          "TraitSet answers the live count and writes nothing for the count-only form");
    Check(ck2net::CharacterTraitSet(character, 0, &traitId) == 2 && traitId == 7,
          "TraitSet step 0 is the first id the vector stores");
    Check(ck2net::CharacterTraitSet(character, 1, &traitId) == 2 && traitId == 12,
          "TraitSet step 1 is the second id");
    traitId = -1;
    Check(ck2net::CharacterTraitSet(character, 2, &traitId) == 2 && traitId == -1,
          "an index past the end answers the count and writes no id");
    Check(ck2net::CharacterTraitSet(nullptr, 0, &traitId) == 0,
          "an empty character has no traits");

    g_eraseTraitCharacter = nullptr;
    ck2net::CharacterRemoveTrait(character, "brave");
    Check(g_eraseTraitCharacter == character && g_eraseTraitTrait == g_trait &&
              g_eraseTraitMode == 1,
          "RemoveTrait calls the engine's erase body with the recompute argument");
    Check(g_addTraitCharacter == nullptr, "and never reaches the insert body");
    Check(ck2net::CharacterTraitSet(character, -1, &traitId) == 1 &&
              ck2net::CharacterHasTrait(character, "brave") == 0,
          "the removal shrank the pair and HasTrait agrees");
    g_addTraitCharacter = nullptr;
    ck2net::CharacterAddTrait(character, "brave");
    Check(g_addTraitCharacter == character && g_addTraitMode == 1,
          "AddTrait puts it back through the insert body");
    Check(ck2net::CharacterTraitSet(character, -1, &traitId) == 2 &&
              ck2net::CharacterHasTrait(character, "brave") == 1,
          "the pair grows to two and HasTrait agrees");
    g_addTraitCharacter = nullptr;
    g_eraseTraitCharacter = nullptr;
    g_logLines.clear();
    ck2net::CharacterRemoveTrait(character, "not_a_trait");
    Check(g_eraseTraitCharacter == nullptr, "an unknown trait name removes nothing");
    Check(Logged("[1] remove_trait: 'not_a_trait' is not a trait"),
          "the unknown removal is logged");

    FillLiveCharacter();
    Check(ck2net::CharacterHasVariable(character, "boredom") == 0,
          "HasVariable is false for a name the store has never seen");
    Check(ck2net::CharacterGetVariable(character, "boredom") == 0,
          "GetVariable answers 0 for an unset name, not INT_MIN");
    Check(g_variableFindCalls == 2 &&
              g_variableStore == static_cast<unsigned char*>(g_record) +
                                     ck2net::kRecordVariableStoreOffset,
          "both reads looked in the store at record+0x28 and nowhere else");

    ck2net::CharacterAddVariable(character, "boredom", 3);
    Check(g_variableSetCalls == 1 && g_variableCount == 1 &&
              g_variables[0].name == "boredom" && g_variables[0].value == 3,
          "AddVariable creates an absent name and adds 3 through the engine's setter");
    Check(ck2net::CharacterHasVariable(character, "boredom") == 1,
          "HasVariable is true once the store holds the name");
    Check(ck2net::CharacterGetVariable(character, "boredom") == 3,
          "GetVariable reads the value back from entry+0x20");

    StandInVariable* boredom = FindStandInVariable("boredom");
    ck2net::CharacterAddVariable(character, "boredom", 4);
    Check(boredom != nullptr && FindStandInVariable("boredom") == boredom &&
              ck2net::CharacterGetVariable(character, "boredom") == 7,
          "a second Add reads 3 and adds 4, on the same entry");

    ck2net::CharacterSetVariable(character, "boredom", 11);
    Check(g_variableCount == 1 && FindStandInVariable("boredom") == boredom &&
              g_variables[0].name == "boredom" &&
              ck2net::CharacterGetVariable(character, "boredom") == 11,
          "SetVariable replaces the value in place and keeps the entry and its name");
    ck2net::CharacterSetVariable(character, "fresh", -4);
    Check(g_variableCount == 2 && ck2net::CharacterGetVariable(character, "fresh") == -4,
          "SetVariable creates a name the store does not hold");

    ck2net::CharacterSetVariable(character, "edge", INT_MAX);
    ck2net::CharacterAddVariable(character, "edge", 1);
    Check(ck2net::CharacterGetVariable(character, "edge") == INT_MIN,
          "AddVariable wraps at INT_MAX like the engine, it does not clamp");

    ck2net::CharacterGetVariable(character, "Boredom");
    Check(g_variableSought == "Boredom" && ck2net::CharacterGetVariable(character, "boredom") == 11,
          "the name is passed through unchanged and the store matches it case-insensitively");

    FillLiveCharacter();
    Place(g_character, ck2net::kCharacterRecordOffset, static_cast<void*>(nullptr));
    Check(ck2net::CharacterHasVariable(character, "boredom") == 0 &&
              ck2net::CharacterGetVariable(character, "boredom") == 0,
          "with no record the variable reads answer 0");
    ck2net::CharacterAddVariable(character, "boredom", 5);
    ck2net::CharacterSetVariable(character, "boredom", 5);
    Check(g_variableSetCalls == 0 && g_variableCount == 0,
          "with no record a variable write reaches no setter and creates nothing");

    FillLiveCharacter();
    Check(ck2net::CharacterHasVariable(nullptr, "boredom") == 0 &&
              ck2net::CharacterGetVariable(nullptr, "boredom") == 0,
          "a null character has no variables");
    ck2net::CharacterAddVariable(nullptr, "boredom", 1);
    ck2net::CharacterSetVariable(nullptr, "boredom", 1);
    Check(ck2net::CharacterHasVariable(character, nullptr) == 0 &&
              ck2net::CharacterGetVariable(character, nullptr) == 0,
          "a null or empty name is no variable");
    ck2net::CharacterAddVariable(character, "", 1);
    ck2net::CharacterSetVariable(character, "", 1);
    Check(g_variableSetCalls == 0 && g_variableFindCalls == 0,
          "no empty or null name reaches the store");

    ck2net::CharacterEngine withoutVariables = engine;
    withoutVariables.variableFind = nullptr;
    withoutVariables.variableSet = nullptr;
    ck2net::Character_Initialize(withoutVariables);
    FillLiveCharacter();
    ck2net::CharacterAddVariable(character, "boredom", 3);
    ck2net::CharacterSetVariable(character, "boredom", 3);
    Check(ck2net::CharacterHasVariable(character, "boredom") == 0 &&
              ck2net::CharacterGetVariable(character, "boredom") == 0 &&
              g_variableSetCalls == 0 && g_variableCount == 0,
          "a missing find or set answers nothing and writes nothing");
    ck2net::Character_Initialize(engine);

    FillLiveCharacter();
    Check(ck2net::CharacterHasFlag(character, "ghost") == 0,
          "HasFlag is false for a name the intern table has never seen");
    Check(g_flagProbeCalls == 1 && g_flagInternCalls == 0 && g_flagNameCount == 0,
          "HasFlag probes and does not intern the unknown name");
    ck2net::CharacterClearFlag(character, "ghost");
    Check(g_flagProbeCalls == 2 && g_flagInternCalls == 0 && g_flagNameCount == 0,
          "ClearFlag on an unknown name also only probes");

    ck2net::CharacterSetFlag(character, "orchard");
    Check(g_flagInternCalls == 1 && g_flagSetCalls == 1 && g_flagNameCount == 1 &&
              g_flagNames[0].key == "orchard",
          "SetFlag interns the plain script name, the key has_character_flag looks up");
    Check(ck2net::CharacterHasFlag(character, "orchard") == 1,
          "HasFlag finds the flag SetFlag just wrote");
    Check(g_flagInternCalls == 1, "HasFlag on a present flag does not intern either");
    ck2net::CharacterSetFlag(character, "orchard");
    Check(g_flagNameCount == 1 && g_flagSetCalls == 2 &&
              Placed<std::int32_t*>(g_record,
                                    ck2net::kRecordFlagStoreOffset +
                                        ck2net::kFlagStoreIdEndOffset) == g_flagIds + 1,
          "a repeat SetFlag refreshes the entry instead of adding a second id");
    const int internCallsBeforeClear = g_flagInternCalls;
    ck2net::CharacterClearFlag(character, "orchard");
    Check(ck2net::CharacterHasFlag(character, "orchard") == 0,
          "ClearFlag removes the id and HasFlag answers false afterwards");
    Check(g_flagInternCalls == internCallsBeforeClear, "ClearFlag did not intern the name it removed");

    FillLiveCharacter();
    FillCollisionCharacter();
    void* collisionCharacter = static_cast<void*>(g_characterFlagB);
    ck2net::CharacterSetFlag(character, "orchard4");
    ck2net::CharacterSetFlag(collisionCharacter, "orchard");
    Check(g_flagNameCount == 2 && g_flagNames[0].key == "orchard4" &&
              g_flagNames[1].key == "orchard",
          "distinct script names intern distinct keys, with no character id appended");
    Check(ck2net::CharacterHasFlag(character, "orchard4") == 1 &&
              ck2net::CharacterHasFlag(character, "orchard") == 0 &&
              ck2net::CharacterHasFlag(collisionCharacter, "orchard") == 1 &&
              ck2net::CharacterHasFlag(collisionCharacter, "orchard4") == 0,
          "the shared flag ids stay separate in each character's own store");
    ck2net::CharacterClearFlag(collisionCharacter, "orchard");
    Check(ck2net::CharacterHasFlag(collisionCharacter, "orchard") == 0 &&
              ck2net::CharacterHasFlag(character, "orchard4") == 1,
          "clearing on one character leaves the other character's flag set");

    ck2net::CharacterSetFlag(character, "orchard4242");
    Check(g_flagNameCount == 3 && g_flagNames[2].key == "orchard4242" &&
              ck2net::CharacterHasFlag(character, "orchard4242") == 1 &&
              ck2net::CharacterHasFlag(character, "orchard") == 0 &&
              ck2net::CharacterHasFlag(character, "orchard4") == 1,
          "a name ending in the character id is its own flag, not a suffixed spelling");

    FillLiveCharacter();
    Place(g_character, ck2net::kCharacterRecordOffset, static_cast<void*>(nullptr));
    Check(ck2net::CharacterHasFlag(character, "orchard") == 0,
          "with no record HasFlag answers false");
    ck2net::CharacterSetFlag(character, "orchard");
    ck2net::CharacterClearFlag(character, "orchard");
    Check(g_flagProbeCalls == 0 && g_flagInternCalls == 0 && g_flagSetCalls == 0 &&
              g_flagClearCalls == 0 && g_flagNameCount == 0,
          "with no record a flag read or write reaches no engine call");

    FillLiveCharacter();
    Check(ck2net::CharacterHasFlag(nullptr, "orchard") == 0, "a null character has no flags");
    ck2net::CharacterSetFlag(nullptr, "orchard");
    ck2net::CharacterClearFlag(nullptr, "orchard");
    Check(ck2net::CharacterHasFlag(character, nullptr) == 0 &&
              ck2net::CharacterHasFlag(character, "") == 0,
          "a null or empty name is no flag");
    ck2net::CharacterSetFlag(character, nullptr);
    ck2net::CharacterClearFlag(character, "");
    Check(g_flagProbeCalls == 0 && g_flagInternCalls == 0 && g_flagSetCalls == 0 &&
              g_flagClearCalls == 0,
          "no null or empty name reaches the flag engine");

    ck2net::CharacterEngine withoutFlags = engine;
    withoutFlags.flagProbe = nullptr;
    withoutFlags.flagIntern = nullptr;
    withoutFlags.flagSet = nullptr;
    withoutFlags.flagClear = nullptr;
    ck2net::Character_Initialize(withoutFlags);
    FillLiveCharacter();
    ck2net::CharacterSetFlag(character, "orchard");
    Check(ck2net::CharacterHasFlag(character, "orchard") == 0 &&
              g_flagInternCalls == 0 && g_flagSetCalls == 0 && g_flagNameCount == 0,
          "a missing probe or intern leaves the flag slots inert");
    ck2net::Character_Initialize(engine);

    FillLiveCharacter();
    ck2net::CharacterSetFlag(character, "orchard");
    const int flagProbeCallsBeforeDestroyed = g_flagProbeCalls;
    const int flagInternCallsBeforeDestroyed = g_flagInternCalls;
    const int flagSetCallsBeforeDestroyed = g_flagSetCalls;
    const int flagClearCallsBeforeDestroyed = g_flagClearCalls;
    Place(g_character, ck2net::kCharacterValidityFlagsOffset, static_cast<unsigned char>(0));
    Check(ck2net::CharacterIsValid(character) == 0, "a destroyed character is not valid");
    Check(ck2net::CharacterGetAge(character) == 0 && ck2net::CharacterGetId(character) == 0,
          "a destroyed character answers 0 for Age and Id, not its stale field");
    Check(ck2net::CharacterGetWealth(character) == 0 && ck2net::CharacterGetPrestige(character) == 0,
          "a destroyed character answers 0 wealth and 0 prestige");
    g_addWealthCalls = 0;
    ck2net::CharacterSetWealth(character, 10.0);
    Check(g_addWealthCalls == 0 &&
              Placed<std::int64_t>(g_record, ck2net::kRecordWealthOffset) ==
                  100 * ck2net::kWealthUnit,
          "SetWealth on a destroyed character leaves the field alone");
    g_titleCalls = 0;
    Check(ck2net::CharacterIsLanded(character) == 0,
          "IsLanded does not run for a destroyed character");
    Check(ck2net::CharacterPrimaryTitle(character) == nullptr && g_primaryTitleCalls == 0 &&
              g_titleCalls == 0,
          "PrimaryTitle does not run for a destroyed character");
    Check(g_primaryTitleCalls == 0 && g_titleCalls == 0,
          "no engine call is made for a destroyed character");
    Check(ck2net::CharacterHasTrait(character, "brave") == 0,
          "a destroyed character has no traits");
    Check(ck2net::CharacterHasVariable(character, "boredom") == 0 &&
              ck2net::CharacterGetVariable(character, "boredom") == 0,
          "a destroyed character has no variables");
    Check(ck2net::CharacterHasFlag(character, "orchard") == 0,
          "a destroyed character has no flags");
    ck2net::CharacterSetFlag(character, "orchard");
    ck2net::CharacterClearFlag(character, "orchard");
    Check(g_flagProbeCalls == flagProbeCallsBeforeDestroyed &&
              g_flagInternCalls == flagInternCallsBeforeDestroyed &&
              g_flagSetCalls == flagSetCallsBeforeDestroyed &&
              g_flagClearCalls == flagClearCallsBeforeDestroyed,
          "a destroyed character's flag read or write reaches no engine call");

    // The global flag store at world+0x68: probe-only Has and Clear, interning Set, date stamped.
    FillLiveCharacter();
    FillWorldFixtures();
    ResetStandInFlags();
    g_currentDateWord = 500;
    g_logLines.clear();

    Check(ck2net::CharacterHasGlobalFlag("ghost") == 0,
          "HasGlobalFlag is false for a name the intern table has never seen");
    Check(g_flagProbeCalls == 1 && g_flagInternCalls == 0 && g_flagNameCount == 0,
          "HasGlobalFlag probes and does not intern the unknown name");
    ck2net::CharacterClearGlobalFlag("ghost");
    Check(g_flagProbeCalls == 2 && g_flagInternCalls == 0 && g_flagNameCount == 0 &&
              g_flagClearCalls == 0,
          "ClearGlobalFlag on an unknown name also only probes");

    ck2net::CharacterSetGlobalFlag("world_flag");
    Check(g_flagInternCalls == 1 && g_flagSetCalls == 1 && g_flagNameCount == 1 &&
              g_flagNames[0].key == "world_flag",
          "SetGlobalFlag interns the bare script name the world store keys on");
    Check(Placed<std::int32_t*>(g_world, ck2net::kWorldFlagStoreOffset +
                                            ck2net::kFlagStoreIdEndOffset) ==
                  g_worldFlagIds + 1 &&
              g_worldFlagIds[0] == g_flagNames[0].id && g_worldFlagDates[0] == 500 &&
              Placed<std::int32_t*>(g_record, ck2net::kRecordFlagStoreOffset +
                                                  ck2net::kFlagStoreIdEndOffset) == g_flagIds,
          "SetGlobalFlag writes the id and the current date into the world store, not a character's");
    Check(ck2net::CharacterHasGlobalFlag("world_flag") == 1 && g_flagInternCalls == 1,
          "HasGlobalFlag finds the flag SetGlobalFlag just wrote without interning");
    g_currentDateWord = 620;
    ck2net::CharacterSetGlobalFlag("world_flag");
    Check(g_flagNameCount == 1 && g_flagSetCalls == 2 && g_worldFlagDates[0] == 620 &&
              Placed<std::int32_t*>(g_world, ck2net::kWorldFlagStoreOffset +
                                                ck2net::kFlagStoreIdEndOffset) ==
                  g_worldFlagIds + 1,
          "a repeat SetGlobalFlag refreshes the entry's date instead of adding a second id");

    ck2net::CharacterSetFlag(character, "only_character");
    Check(ck2net::CharacterHasGlobalFlag("only_character") == 0 &&
              ck2net::CharacterHasFlag(character, "only_character") == 1,
          "a character flag of the same name is not the global flag");
    ck2net::CharacterSetGlobalFlag("only_global");
    Check(ck2net::CharacterHasFlag(character, "only_global") == 0 &&
              ck2net::CharacterHasGlobalFlag("only_global") == 1,
          "a global flag is not held on the character");

    const int internCallsBeforeGlobalClear = g_flagInternCalls;
    ck2net::CharacterClearGlobalFlag("world_flag");
    Check(ck2net::CharacterHasGlobalFlag("world_flag") == 0 && g_flagClearCalls == 1 &&
              g_flagInternCalls == internCallsBeforeGlobalClear,
          "ClearGlobalFlag removes the id and HasGlobalFlag answers false afterwards");

    ResetStandInFlags();
    g_logLines.clear();
    Check(ck2net::CharacterHasGlobalFlag(nullptr) == 0 &&
              ck2net::CharacterHasGlobalFlag("") == 0,
          "a null or empty name is no global flag");
    ck2net::CharacterSetGlobalFlag(nullptr);
    ck2net::CharacterSetGlobalFlag("");
    ck2net::CharacterClearGlobalFlag(nullptr);
    ck2net::CharacterClearGlobalFlag("");
    Check(g_flagProbeCalls == 0 && g_flagInternCalls == 0 && g_flagSetCalls == 0 &&
              g_flagClearCalls == 0 && g_logLines.empty(),
          "no null or empty name reaches the world flag engine and none logs a line");

    // The world is unavailable: one line naming the call, once per process.
    g_worldCell = nullptr;
    g_logLines.clear();
    Check(ck2net::CharacterHasGlobalFlag("world_flag") == 0,
          "a null world answers HasGlobalFlag false");
    ck2net::CharacterSetGlobalFlag("world_flag");
    ck2net::CharacterClearGlobalFlag("world_flag");
    Check(g_flagProbeCalls == 0 && g_flagInternCalls == 0 && g_flagSetCalls == 0 &&
              g_flagClearCalls == 0,
          "with a null world the three calls reach no flag engine call");
    Check(g_logLines.size() == 3 && Logged("HasGlobalFlag: the world flag store") &&
              Logged("SetGlobalFlag: the world flag store") &&
              Logged("ClearGlobalFlag: the world flag store"),
          "each global flag call writes one line naming the call when the world is null");
    ck2net::CharacterHasGlobalFlag("world_flag");
    ck2net::CharacterSetGlobalFlag("world_flag");
    ck2net::CharacterClearGlobalFlag("world_flag");
    Check(g_logLines.size() == 3,
          "a repeated null-world refusal does not write a second line");

    g_worldCell = reinterpret_cast<void*>(16);
    Check(ck2net::CharacterHasGlobalFlag("world_flag") == 0,
          "an unreadable world store answers HasGlobalFlag false");
    ck2net::CharacterSetGlobalFlag("world_flag");
    ck2net::CharacterClearGlobalFlag("world_flag");
    Check(g_flagInternCalls == 0 && g_flagSetCalls == 0 && g_flagClearCalls == 0 &&
              g_logLines.size() == 3,
          "an unreadable world store writes nothing and adds no line");
    g_worldCell = g_world;

    ck2net::CharacterEngine withoutWorldCell = engine;
    withoutWorldCell.worldPointerCell = nullptr;
    ck2net::Character_Initialize(withoutWorldCell);
    Check(ck2net::CharacterHasGlobalFlag("world_flag") == 0,
          "without the world pointer cell HasGlobalFlag answers false");
    ck2net::Character_Initialize(engine);
    FillWorldFixtures();
    ResetStandInFlags();
    g_worldCell = g_world;

    // Timed character flags: the deadline date word, the index and the entry answers.
    {
        FillLiveCharacter();
        FillWorldFixtures();
        ResetStandInFlags();
        ck2net::ResetTimedFlagsState();
        g_currentDateWord = 5000;
        g_logLines.clear();

        ck2net::TimedFlagsSetHookInstalled(false);
        ck2net::CharacterSetTimedFlag(character, "timed", 3);
        Check(g_flagNameCount == 0 && g_flagInternCalls == 0 && g_flagSetCalls == 0 &&
                  ck2net::TimedFlagIndexCount() == 0,
              "without the daily update hook SetTimedFlag writes nothing");
        Check(g_logLines.size() == 1 && Logged("daily update hook"),
              "the missing daily update hook is one line");

        ck2net::TimedFlagsSetHookInstalled(true);
        ck2net::CharacterSetTimedFlag(character, "timed", 3);
        Check(g_flagNameCount == 1 && g_flagNames[0].key == "timed" &&
                  g_flagInternCalls == 1 && g_flagSetCalls == 1,
              "SetTimedFlag interns the bare name and sets it through the engine flag set body");
        Check(g_flagIds[0] == g_flagNames[0].id && g_flagDates[0] == 5072,
              "SetTimedFlag overwrites the date word with now + days * 0x18");
        {
            ck2net::TimedFlagIndexEntry entry{};
            Check(ck2net::TimedFlagIndexCount() == 1 && ck2net::TimedFlagIndexAt(0, entry) &&
                      entry.characterId == 4242 && entry.flagId == g_flagNames[0].id &&
                      entry.deadline == 5072,
                  "SetTimedFlag registers the index entry with the character id, flag id and "
                  "deadline");
        }

        int days = -99;
        Check(ck2net::CharacterFlagDaysLeft(character, "timed", &days) == 1 && days == 3,
              "FlagDaysLeft answers the whole days left on day D");
        const int probeCallsBeforeUnknown = g_flagProbeCalls;
        const int internCallsBeforeUnknown = g_flagInternCalls;
        Check(ck2net::CharacterFlagDaysLeft(character, "never_held", &days) == 0 && days == -2,
              "FlagDaysLeft answers 0 and -2 for an unknown name");
        Check(g_flagProbeCalls == probeCallsBeforeUnknown + 1 &&
                  g_flagInternCalls == internCallsBeforeUnknown,
              "FlagDaysLeft probes and never interns");
        g_currentDateWord = 5024;
        Check(ck2net::CharacterFlagDaysLeft(character, "timed", &days) == 1 && days == 2,
              "one tick later FlagDaysLeft reads two days");
        g_currentDateWord = 5048;
        Check(ck2net::CharacterFlagDaysLeft(character, "timed", &days) == 1 && days == 1,
              "on the last held day FlagDaysLeft reads one day");
        g_currentDateWord = 5072;
        Check(ck2net::CharacterFlagDaysLeft(character, "timed", &days) == 1 && days == -1,
              "a held flag whose date is at or before now is -1 (no deadline)");
        g_currentDateWord = 5000;

        int left = -99;
        Check(ck2net::CharacterExtendFlagDays(character, "timed", 2, &left) == 1 && left == 5,
              "ExtendFlag adds days to the deadline and answers Changed");
        Check(g_flagDates[0] == 5120, "ExtendFlag writes the new deadline date word");
        {
            ck2net::TimedFlagIndexEntry entry{};
            Check(ck2net::TimedFlagIndexAt(0, entry) && entry.deadline == 5120,
                  "ExtendFlag updates the index deadline");
        }
        Check(ck2net::CharacterReduceFlagDays(character, "timed", 2, &left) == 1 && left == 3,
              "ReduceFlag subtracts days from the deadline and answers Changed");
        Check(g_flagDates[0] == 5072, "ReduceFlag writes the new deadline date word");
        {
            ck2net::TimedFlagIndexEntry entry{};
            Check(ck2net::TimedFlagIndexAt(0, entry) && entry.deadline == 5072,
                  "ReduceFlag updates the index deadline");
        }
        const int clearCallsBeforeReduce = g_flagClearCalls;
        Check(ck2net::CharacterReduceFlagDays(character, "timed", 3, &left) == 2 && left == 0,
              "ReduceFlag at or below now clears the flag and answers Removed");
        Check(g_flagClearCalls == clearCallsBeforeReduce + 1 &&
                  ck2net::CharacterHasFlag(character, "timed") == 0 &&
                  ck2net::TimedFlagIndexCount() == 0,
              "ReduceFlag clears through the flag clear body and drops the index entry");

        ck2net::CharacterSetFlag(character, "plain");
        Check(ck2net::CharacterFlagDaysLeft(character, "plain", &days) == 1 && days == -1,
              "FlagDaysLeft answers -1 for a plain held flag");
        const int clearCallsBeforePlain = g_flagClearCalls;
        Check(ck2net::CharacterReduceFlagDays(character, "plain", 3, &left) == 3 &&
                  ck2net::CharacterExtendFlagDays(character, "plain", 3, &left) == 3,
              "ReduceFlag and ExtendFlag answer NoDeadline for a plain flag");
        Check(g_flagClearCalls == clearCallsBeforePlain &&
                  ck2net::CharacterHasFlag(character, "plain") == 1,
              "a plain flag is untouched by ReduceFlag and ExtendFlag");

        ck2net::CharacterSetTimedFlag(character, "cancel", 5);
        Check(ck2net::TimedFlagIndexCount() == 1,
              "a timed flag registers its index entry before the plain set");
        ck2net::CharacterSetFlag(character, "cancel");
        Check(ck2net::TimedFlagIndexCount() == 0 &&
                  ck2net::CharacterFlagDaysLeft(character, "cancel", &days) == 1 && days == -1,
              "a plain SetFlag cancels the timer and drops the index entry");
        Check(ck2net::CharacterReduceFlagDays(character, "cancel", 1, &left) == 3,
              "the cancelled flag answers NoDeadline");

        const int namesBeforeRearm = g_flagNameCount;
        ck2net::CharacterSetTimedFlag(character, "rearm", 2);
        const int namesAfterRearm = g_flagNameCount;
        g_currentDateWord = 5024;
        ck2net::CharacterSetTimedFlag(character, "rearm", 4);
        {
            ck2net::TimedFlagIndexEntry entry{};
            Check(ck2net::CharacterFlagDaysLeft(character, "rearm", &days) == 1 && days == 4 &&
                      ck2net::TimedFlagIndexAt(0, entry) && entry.deadline == 5120 &&
                      namesAfterRearm == namesBeforeRearm + 1 &&
                      g_flagNameCount == namesAfterRearm,
                  "a timed set on a held flag re-arms it to the new deadline without a second id");
        }
        g_currentDateWord = 5000;

        ck2net::CharacterSetTimedFlag(character, "nearcap", 1);
        int nearCapIndex = -1;
        int nearCapId = -1;
        for (int nameIndex = 0; nameIndex < g_flagNameCount; ++nameIndex) {
            if (g_flagNames[nameIndex].key == "nearcap") nearCapId = g_flagNames[nameIndex].id;
        }
        Check(nearCapId >= 0, "the near-cap flag is interned");
        for (int flagIndex = 0; flagIndex < 16 && nearCapId >= 0; ++flagIndex) {
            if (g_flagIds[flagIndex] == nearCapId) nearCapIndex = flagIndex;
        }
        Check(nearCapIndex >= 0, "the near-cap flag is present in the store");
        if (nearCapIndex >= 0 && nearCapId >= 0) {
            g_flagDates[nearCapIndex] = 446453376;
            ck2net::TimedFlagIndexUpsert(4242, nearCapId, 446453376);
            g_logLines.clear();
            Check(ck2net::CharacterExtendFlagDays(character, "nearcap", 1, &left) == 0 &&
                      g_flagDates[nearCapIndex] == 446453376,
                  "ExtendFlag refuses a deadline past 446453376 and keeps the old date");
            Check(g_logLines.size() == 1 && Logged("446453376"),
                  "the over-cap refusal is one line naming the ceiling");
            const int bigDays = (446453376 - 5000) / 24 + 1;
            const int internCallsBeforeCap = g_flagInternCalls;
            ck2net::CharacterSetTimedFlag(character, "overcap", bigDays);
            Check(ck2net::CharacterHasFlag(character, "overcap") == 0 &&
                      g_flagInternCalls == internCallsBeforeCap && g_logLines.size() == 1,
                  "SetTimedFlag refuses a deadline past 446453376 without interning");
        }

        g_logLines.clear();
        ck2net::CharacterSetTimedFlag(character, "zero", 0);
        Check(ck2net::CharacterHasFlag(character, "zero") == 0,
              "SetTimedFlag with days below 1 writes nothing");
        Check(ck2net::CharacterReduceFlagDays(character, "plain", 0, &left) == 0 &&
                  ck2net::CharacterExtendFlagDays(character, "plain", 0, &left) == 0,
              "ReduceFlag and ExtendFlag refuse days below 1");
        Check(g_logLines.size() == 1 && Logged("at least 1"),
              "days below 1 is one log line, once per process");

        g_logLines.clear();
        Check(ck2net::CharacterFlagDaysLeft(character, "absent", &days) == 0 &&
                  ck2net::CharacterReduceFlagDays(character, "absent", 1, &left) == 0 &&
                  ck2net::CharacterExtendFlagDays(character, "absent", 1, &left) == 0,
              "an unheld flag is not held for reads and refused for changes");
        Check(g_logLines.empty(), "an unheld flag writes no line");

        FillLiveCharacter();
        g_currentDateWord = 5000;
        ck2net::TimedFlagIndexClear();
        g_logLines.clear();
        const int probeCallsBeforeNull = g_flagProbeCalls;
        int nullDays = 0;
        Check(ck2net::CharacterFlagDaysLeft(character, nullptr, &nullDays) == 0 &&
                  nullDays == -2 && ck2net::CharacterFlagDaysLeft(character, "", &nullDays) == 0,
              "a null or empty name is no timed flag");
        ck2net::CharacterSetTimedFlag(character, nullptr, 3);
        Check(ck2net::CharacterReduceFlagDays(character, nullptr, 1, &left) == 0 &&
                  ck2net::CharacterExtendFlagDays(character, "", 1, &left) == 0 &&
                  g_flagProbeCalls == probeCallsBeforeNull && g_logLines.empty(),
              "no null or empty name reaches the flag engine");

        Place(g_character, ck2net::kCharacterRecordOffset, static_cast<void*>(nullptr));
        Check(ck2net::CharacterFlagDaysLeft(character, "timed", &days) == 0 &&
                  ck2net::CharacterReduceFlagDays(character, "timed", 1, &left) == 0 &&
                  ck2net::CharacterExtendFlagDays(character, "timed", 1, &left) == 0,
              "with no record the timed flag entries answer no data");
        ck2net::CharacterSetTimedFlag(character, "timed", 1);
        Check(g_logLines.empty(), "a missing record writes no line");
        Place(g_character, ck2net::kCharacterRecordOffset, static_cast<void*>(g_record));
        Place(g_character, ck2net::kCharacterValidityFlagsOffset, static_cast<unsigned char>(0));
        Check(ck2net::CharacterFlagDaysLeft(character, "timed", &days) == 0 &&
                  ck2net::CharacterReduceFlagDays(character, "timed", 1, &left) == 0 &&
                  ck2net::CharacterExtendFlagDays(character, "timed", 1, &left) == 0,
              "a dead handle answers no data for the timed flag entries");
        ck2net::CharacterSetTimedFlag(character, "timed", 1);
        Check(g_logLines.empty(), "a dead handle writes no line");

        FillLiveCharacter();
        FillWorldFixtures();
        ResetStandInFlags();
        g_currentDateWord = 5000;
        ck2net::TimedFlagsSetHookInstalled(true);
        ck2net::TimedFlagIndexClear();
        ck2net::ResetTimedFlagRefusals();
        g_logLines.clear();
        ck2net::CharacterEngine withoutDate = engine;
        withoutDate.currentDate = nullptr;
        ck2net::Character_Initialize(withoutDate);
        Check(ck2net::CharacterFlagDaysLeft(character, "timed", &days) == 0 &&
                  ck2net::CharacterReduceFlagDays(character, "timed", 1, &left) == 0 &&
                  ck2net::CharacterExtendFlagDays(character, "timed", 1, &left) == 0,
              "without the date accessor the timed flag entries answer no data");
        ck2net::CharacterSetTimedFlag(character, "timed", 1);
        Check(g_flagSetCalls == 0 && g_logLines.size() == 1 && Logged("not wired"),
              "the missing date accessor is one not-wired line");
        ck2net::Character_Initialize(engine);

        ck2net::CharacterSetFlag(character, "fault_flag");
        g_currentDateFault = true;
        g_logLines.clear();
        ck2net::ResetTimedFlagRefusals();
        Check(ck2net::CharacterFlagDaysLeft(character, "fault_flag", &days) == 0 &&
                  ck2net::CharacterExtendFlagDays(character, "fault_flag", 1, &left) == 0,
              "a faulting date accessor answers no data");
        Check(g_logLines.size() == 1 && Logged("current date could not be read"),
              "the date fault is one log line, once per process");
        g_currentDateFault = false;

        ck2net::TimedFlagsSetHookInstalled(false);
        ck2net::TimedFlagIndexClear();
        ck2net::ResetTimedFlagRefusals();
        FillLiveCharacter();
        FillWorldFixtures();
        ResetStandInFlags();
        g_currentDateWord = 5000;
    }

    FillLiveCharacter();
    Place(g_character, ck2net::kCharacterRecordOffset, static_cast<void*>(nullptr));
    Check(ck2net::CharacterGetWealth(character) == 0 && ck2net::CharacterGetPiety(character) == 0 &&
              ck2net::CharacterGetPrestige(character) == 0,
          "with no record the numeric accessors answer 0");
    g_addWealthCalls = 0;
    g_logLines.clear();
    ck2net::CharacterSetWealth(character, 10.0);
    Check(g_addWealthCalls == 0 &&
              Placed<std::int64_t>(g_record, ck2net::kRecordWealthOffset) ==
                  100 * ck2net::kWealthUnit,
          "SetWealth with no record leaves the field alone, and does not crash");
    Check(Logged("no record"), "and one line says there is no current value to add to");

    FillLiveCharacter();
    ck2net::CharacterEngine wrong = engine;
    wrong.version = ck2net::kCharacterEngineVersion + 1;
    g_logLines.clear();
    ck2net::Character_Initialize(wrong);
    Check(ck2net::CharacterIsLanded(character) == 0 && ck2net::CharacterHasTrait(character, "brave") == 0,
          "a mismatched engine version leaves the accessors inert");
    Check(Logged("character engine version"), "the version refusal is logged");
    ck2net::Character_Initialize(engine);
    Check(ck2net::CharacterIsLanded(character) == 1, "the right engine version wires them again");

    {
        SYSTEM_INFO info{};
        GetSystemInfo(&info);
        auto* pages = static_cast<unsigned char*>(
            VirtualAlloc(nullptr, info.dwPageSize * 2, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
        Check(pages != nullptr, "the short-engine stand-in allocates two pages");
        if (pages != nullptr) {
            DWORD previous = 0;
            VirtualProtect(pages + info.dwPageSize, info.dwPageSize, PAGE_NOACCESS, &previous);
            auto* shortEngine = reinterpret_cast<ck2net::CharacterEngine*>(
                pages + info.dwPageSize - sizeof(std::int32_t));
            const std::int32_t oldVersion = ck2net::kCharacterEngineVersion - 1;
            std::memcpy(shortEngine, &oldVersion, sizeof(oldVersion));

            g_logLines.clear();
            bool survived = true;
            __try {
                ck2net::Character_Initialize(*shortEngine);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                survived = false;
            }
            Check(survived, "an older, shorter struct is refused without reading past its version");
            Check(Logged("character engine version"),
                  "and the refusal is the same one-line version mismatch");
            VirtualFree(pages, 0, MEM_RELEASE);
        }
        ck2net::Character_Initialize(engine);
        Check(ck2net::CharacterIsLanded(character) == 1,
              "the right engine version wires the accessors again after the short-struct refusal");
    }

    FillHeresyFixtures();
    FillLiveCharacter();
    Place(g_character, ck2net::kCharacterReligionOffset,
          static_cast<void*>(g_religionCatholic));
    Check(ck2net::CharacterHasHeresies(character) == 1,
          "has_heresies finds sunni's parent link to catholic in the registry");
    Place(g_religionSunni, ck2net::kReligionSecondLinkOffset,
          static_cast<void*>(g_religionCatholic));
    Check(ck2net::CharacterHasHeresies(character) == 0,
          "the +0x120 compare excludes the child that points back at the same religion");
    Check(ck2net::CharacterHasHeresies(nullptr) == 0, "a null character has no heresies");
    Place(g_character, ck2net::kCharacterReligionOffset, nullptr);
    Check(ck2net::CharacterHasHeresies(character) == 0,
          "a character with no religion has no heresies, not the province's faith");
    FillReligionFixtures();
    Place(g_character, ck2net::kCharacterReligionOffset,
          static_cast<void*>(g_religionCatholic));

    g_dlcPresentCalls = 0;
    g_dlcPresentAnswer = 1;
    Check(ck2net::CharacterHasDlc(character, "Sons of Abraham") == 1,
          "HasDlc asks the DLC list for the name the clause parsed");
    Check(g_dlcPresentCalls == 1 && g_dlcPresentName == "Sons of Abraham",
          "and passes that spelling through unchanged");
    Check(ck2net::CharacterHasDlc(nullptr, "Sons of Abraham") == 1,
          "the character is not consulted: the clause body reads the clause's bit only");
    Check(ck2net::CharacterHasDlc(character, "Reapers") == 1 &&
              g_dlcPresentName == "The Reaper's Due",
          "the parse's Reapers spelling becomes the list's name");
    Check(ck2net::CharacterHasDlc(character, "Mystics") == 1 &&
              g_dlcPresentName == "Monks And Mystics",
          "and Mystics becomes Monks And Mystics");
    Check(ck2net::CharacterHasDlc(character, "Monks and Mystics") == 1 &&
              g_dlcPresentName == "Monks And Mystics",
          "with the lower-case and form mapped the same way");
    g_dlcPresentAnswer = 0;
    Check(ck2net::CharacterHasDlc(character, "Holy Fury") == 0,
          "a DLC the game does not hold answers false");
    g_dlcPresentCalls = 0;
    Check(ck2net::CharacterHasDlc(character, nullptr) == 0 &&
              ck2net::CharacterHasDlc(character, "") == 0 &&
              g_dlcPresentCalls == 0,
          "an empty name asks the list nothing");

    g_tokenIdCalls = 0;
    g_gameRuleSelectedCalls = 0;
    g_gameRuleSelectedAnswer = 405;
    Check(ck2net::CharacterHasGameRule(character, "childhood_event_targets", "realm") == 1,
          "has_game_rule is true when the selected option id is the value's id");
    Check(g_tokenIdCalls == 2 && g_gameRuleSelectedRule == 404,
          "the rule name interns first, and the rule id reaches the manager");
    Check(g_gameRuleSelectedManager ==
              static_cast<void*>(g_world + ck2net::kWorldGameRulesOffset),
          "the manager is the world's game-rule block at +0x530");
    g_gameRuleSelectedAnswer = 406;
    Check(ck2net::CharacterHasGameRule(character, "childhood_event_targets", "realm") == 0,
          "all is a different option id, so the test is false");
    g_gameRuleSelectedAnswer = -1;
    Check(ck2net::CharacterHasGameRule(character, "childhood_event_targets", "realm") == 0,
          "-1 is an unknown rule, never a match");
    g_tokenIdCalls = 0;
    g_gameRuleSelectedCalls = 0;
    Check(ck2net::CharacterHasGameRule(character, "not_a_rule", "realm") == 0 &&
              g_tokenIdCalls == 2 && g_gameRuleSelectedCalls == 1,
          "an unknown rule name still interns (the table does not refuse) and the manager's -1 "
          "never matches");

    {
        ck2net::CharacterEngine withoutEnvironment = engine;
        withoutEnvironment.dlcPresent = nullptr;
        withoutEnvironment.gameRuleSelected = nullptr;
        ck2net::Character_Initialize(withoutEnvironment);
        g_dlcPresentCalls = 0;
        Check(ck2net::CharacterHasDlc(character, "Sons of Abraham") == 0 &&
                  ck2net::CharacterHasGameRule(character, "childhood_event_targets", "realm") == 0,
              "a missing list or manager entry answers false and calls nothing");
        ck2net::Character_Initialize(engine);
    }

    // --- create_character: the one creator call, then the fields the body applies -------------
    // The scope supplies the culture and religion defaults (the parsed fields are absent here), and
    // its court head is the employer the body resolves through 0x1405C1800: self for a ruler.
    Place(g_character, ck2net::kCharacterCultureOffset, g_createCulture);
    Place(g_character, ck2net::kCharacterReligionOffset, g_createReligion);
    Place(g_character, ck2net::kCharacterCourtHeadOffset, static_cast<void*>(g_character));
    {
        static const char* traits[] = {"brave"};
        ck2net::CreateCharacterSpec spec{};
        spec.age = 12;
        spec.female = 1;
        spec.randomTraits = 0;
        spec.hasAttributes = 1;
        spec.diplomacy = 2;
        spec.martial = 11;
        spec.stewardship = 10;
        spec.learning = 5;
        spec.name = "Cassie";
        spec.dynasty = 906;
        spec.dna = "abc";
        spec.traits = traits;
        spec.traitCount = 1;
        void* created = ck2net::CharacterCreate(g_character, &spec);
        Check(created == g_createdCharacter,
              "CreateCharacter returns the handle the engine creator built");
        Check(g_createCalls == 1 && g_createFemale == 1 && g_createRandomTraits == 0 &&
                  g_createAge == 12,
              "female, random_traits and age reach the engine creator");
        Check(g_createDefaultCharacter == nullptr,
              "the seventh slot is null, the province the execute body passes as 0 "
              "(0x1405C1940#L183-L184)");
        Check(g_createEmployer ==
                  Placed<void*>(g_character, ck2net::kCharacterCourtHeadOffset),
              "the employer is the scope's court head, not the scope "
              "(0x1405C1800#L12-L19 called at 0x1405C1940#L176)");
        Check(ck2net::CharacterGetId(created) == 7001,
              "the handle carries the id the creator assigned");
        Check(ck2net::CharacterGetAge(created) == 12,
              "the age reads back off the created character");
        Check(ck2net::CharacterIsFemale(created) == 1,
              "female set the created record's +0x1e9 sex bit");
        Check(ck2net::CharacterGetDiplomacy(created) == 2 &&
                  ck2net::CharacterGetMartial(created) == 11,
              "the attributes block landed on the created record at +0x1e1..+0x1e5");
        Check(g_createCulture == Placed<void*>(g_character, ck2net::kCharacterCultureOffset) &&
                  g_createReligion == Placed<void*>(g_character, ck2net::kCharacterReligionOffset) &&
                  Placed<void*>(g_createdCharacter, ck2net::kCharacterCultureOffset) ==
                      g_createCulture &&
                  Placed<void*>(g_createdCharacter, ck2net::kCharacterReligionOffset) ==
                      g_createReligion,
              "the scope's culture and religion reached the creator and the created record");
        Check(Placed<void*>(g_createdCharacter, ck2net::kCharacterDynastyOffset) ==
                  g_knownDynastyObject,
              "the numeric dynasty id resolved through the engine hash and was written at +0xc0");
        Check(g_dynastySetCalls == 1, "the dynasty writer ran once");
        Check(g_assignNameCalls == 1 &&
                  *reinterpret_cast<std::string*>(g_createdCharacter + 0x38) == "Cassie",
              "the explicit name was written into the character's own +0x38 string");
        Check(g_dnaMoveCalls == 1 &&
                  std::memcmp(Placed<void*>(g_createdCharacter, 0x178), "abc", 3) == 0,
              "the dna bytes moved into the character's +0x178 vector");
        Check(ck2net::CharacterHasTraitId(created, 7) == 1,
              "the trait name resolved and was inserted into the created character");
        Check(g_finaliseCalls == 1, "the engine finalise ran once on the created character");
    }
    {
        ck2net::CreateCharacterSpec randomSpec{};
        randomSpec.age = 16;
        randomSpec.randomTraits = 1;
        void* created = ck2net::CharacterCreate(g_character, &randomSpec);
        Check(g_createRandomTraits == 1 && ck2net::CharacterGetDiplomacy(created) == 9 &&
                  ck2net::CharacterGetMartial(created) == 8,
              "random_traits asks the creator to randomise, and no attributes block leaves them");
    }
    {
        ck2net::CreateCharacterSpec zeroSpec{};
        zeroSpec.age = 16;
        zeroSpec.randomTraits = 1;
        zeroSpec.hasAttributes = 1;
        zeroSpec.diplomacy = 0;
        zeroSpec.martial = 11;
        void* created = ck2net::CharacterCreate(g_character, &zeroSpec);
        Check(ck2net::CharacterGetDiplomacy(created) == 9 &&
                  ck2net::CharacterGetMartial(created) == 11,
              "an attribute of 0 is skipped, as the body's 0 < byte test skips it");
    }
    {
        g_dynastySetCalls = 0;
        ck2net::CreateCharacterSpec noneSpec{};
        void* created = ck2net::CharacterCreate(g_character, &noneSpec);
        Check(created != nullptr &&
                  Placed<void*>(g_createdCharacter, ck2net::kCharacterDynastyOffset) ==
                      g_noDynastyObject &&
                  g_dynastySetCalls == 0,
              "dynasty 0 is NO_DYNASTY, and the dynasty writer is not called");
    }
    {
        // A courtier: puer.1000 runs create_character on a child of its parent's court, and
        // 0x1405C1800 answers the host's court head there, not the character. The scope's +0x130
        // is that head; passing the scope again would create the playmate in the wrong court.
        Place(g_character, ck2net::kCharacterCourtHeadOffset, static_cast<void*>(g_characterFlagB));
        ck2net::CreateCharacterSpec courtierSpec{};
        courtierSpec.age = 6;
        void* created = ck2net::CharacterCreate(g_character, &courtierSpec);
        Check(created == g_createdCharacter &&
                  g_createEmployer == static_cast<void*>(g_characterFlagB) &&
                  g_createEmployer != static_cast<void*>(g_character),
              "a courtier scope supplies its court head as the employer, never itself");
        Place(g_character, ck2net::kCharacterCourtHeadOffset, static_cast<void*>(g_character));
    }
    {
        ck2net::CreateCharacterSpec spec{};
        Place(g_character, ck2net::kCharacterCourtHeadOffset, static_cast<void*>(nullptr));
        g_createCalls = 0;
        g_logLines.clear();
        Check(ck2net::CharacterCreate(g_character, &spec) == nullptr && g_createCalls == 0 &&
                  Logged("create_character: the scope's court head did not resolve"),
              "a scope with no court head is refused before the creator runs");
        Place(g_character, ck2net::kCharacterCourtHeadOffset, static_cast<void*>(g_character));
    }
    {
        ck2net::CreateCharacterSpec spec{};
        ck2net::CharacterEngine withoutCreator = engine;
        withoutCreator.createCharacter = nullptr;
        ck2net::Character_Initialize(withoutCreator);
        g_logLines.clear();
        Check(ck2net::CharacterCreate(g_character, &spec) == nullptr &&
                  Logged("create_character: the creator, dynasty writer or finalise did not "
                         "resolve"),
              "without the creator CreateCharacter refuses and names the missing bodies");
        ck2net::Character_Initialize(engine);
    }
    {
        std::printf("\n[game status: phase, session globals and player copy]\n");
        alignas(16) unsigned char statusWorld[0x700] = {};
        alignas(16) unsigned char statusIdler[0x5240] = {};
        alignas(16) unsigned char statusPlayer[0x1F0] = {};
        void* statusWorldCell = nullptr;
        void* statusIdlerCell = nullptr;
        ck2net::CharacterEngine statusEngine = engine;
        statusEngine.worldPointerCell = &statusWorldCell;
        statusEngine.idlerPointerCell = &statusIdlerCell;
        ck2net::Character_Initialize(statusEngine);

        int values[10] = {};
        char name[64] = {};
        auto clear = [&]() {
            std::memset(values, 0, sizeof(values));
            std::memset(name, 0, sizeof(name));
        };

        Check(ck2net::GameStatusRead(nullptr, name, sizeof(name)) == 0,
              "GameStatusRead refuses a null values block");
        clear();
        statusWorldCell = nullptr;
        Check(ck2net::GameStatusRead(values, name, sizeof(name)) == 1 && values[0] == 1 &&
                  values[1] == 0 && values[3] == 0 && values[5] == 0 && values[7] == 0,
              "no world (the launcher branch) reads phase launcher with no session fields");

        clear();
        statusWorldCell = statusWorld;
        statusEngine.idlerPointerCell = nullptr;
        ck2net::Character_Initialize(statusEngine);
        Check(ck2net::GameStatusRead(values, name, sizeof(name)) == 1 && values[0] == 0,
              "an unresolved idler cell reads phase unknown, never a guessed menu or session");

        statusEngine.idlerPointerCell = &statusIdlerCell;
        ck2net::Character_Initialize(statusEngine);
        clear();
        statusIdlerCell = nullptr;
        Check(ck2net::GameStatusRead(values, name, sizeof(name)) == 1 && values[0] == 2 &&
                  values[1] == 0 && values[3] == 0 && values[5] == 0 && values[7] == 0,
              "a world with no session idler is the main menu with no session fields");

        std::uint32_t dateTicks = 52316376u;  // 972.3.11 in date ticks
        std::int32_t speedIndex = 2;
        unsigned char pausedByte = 1;
        int playerId = 4242;
        Place(statusWorld, ck2net::kWorldDateOffset, dateTicks);
        Place(statusWorld, ck2net::kWorldGameSpeedOffset, speedIndex);
        Place(statusWorld, ck2net::kWorldPlayerOffset, static_cast<void*>(statusPlayer));
        Place(statusPlayer, ck2net::kCharacterIdOffset, playerId);
        statusPlayer[ck2net::kCharacterValidityFlagsOffset] = ck2net::kCharacterValidBit;
        const char cp1252Name[] = {'A', 'n', 'd', 'r', static_cast<char>(0xe9)};
        std::memcpy(statusPlayer + ck2net::kCharacterNameOffset, cp1252Name,
                    sizeof(cp1252Name));
        const std::size_t nameSize = sizeof(cp1252Name);
        const std::size_t nameCapacity = 15;
        Place(statusPlayer, ck2net::kCharacterNameOffset + 0x10, nameSize);
        Place(statusPlayer, ck2net::kCharacterNameOffset + 0x18, nameCapacity);
        Place(statusIdler, ck2net::kSessionIdlerPausedOffset, pausedByte);
        statusIdlerCell = statusIdler;
        clear();
        Check(ck2net::GameStatusRead(values, name, sizeof(name)) == 1 && values[0] == 3 &&
                  values[1] == 1 && values[2] == 1 && values[3] == 1 && values[4] == 3 &&
                  values[5] == 1 && values[6] == 9720311 && values[7] == 1 && values[8] == 4242,
              "inGame reads paused, speed+1, 972.3.11 as 9720311 and the player id");
        Check(std::strcmp(name, "Andr\xc3\xa9") == 0,
              "the player name is copied as UTF-8 from the character's +0x38 std::string");

        pausedByte = 0;
        Place(statusIdler, ck2net::kSessionIdlerPausedOffset, pausedByte);
        speedIndex = 5;  // outside 0..4: not a known speed
        Place(statusWorld, ck2net::kWorldGameSpeedOffset, speedIndex);
        dateTicks = 0;
        Place(statusWorld, ck2net::kWorldDateOffset, dateTicks);
        Place(statusWorld, ck2net::kWorldPlayerOffset, static_cast<void*>(nullptr));
        clear();
        Check(ck2net::GameStatusRead(values, name, sizeof(name)) == 1 && values[0] == 3 &&
                  values[1] == 1 && values[2] == 0 && values[3] == 0 && values[5] == 0 &&
                  values[7] == 0,
              "an out-of-range speed, zero date and null player are omitted, not guessed");

        // A 200-byte Windows-1252 accented name is 400 UTF-8 bytes: truncate at a character boundary.
        char longRaw[200];
        std::memset(longRaw, 0xe9, sizeof(longRaw));
        Place(statusPlayer, ck2net::kCharacterNameOffset, static_cast<void*>(longRaw));
        const std::size_t longSize = sizeof(longRaw);
        const std::size_t longCapacity = 255;
        Place(statusPlayer, ck2net::kCharacterNameOffset + 0x10, longSize);
        Place(statusPlayer, ck2net::kCharacterNameOffset + 0x18, longCapacity);
        Place(statusWorld, ck2net::kWorldPlayerOffset, static_cast<void*>(statusPlayer));
        char smallName[34];
        std::memset(smallName, 0x7f, sizeof(smallName));
        clear();
        Check(ck2net::GameStatusRead(values, smallName, 32) == 1 && values[7] == 1 &&
                  values[8] == 4242 && std::strlen(smallName) == 30 &&
                  smallName[30] == '\0' && static_cast<unsigned char>(smallName[32]) == 0x7f &&
                  static_cast<unsigned char>(smallName[33]) == 0x7f,
              "an over-long accented name truncates at a UTF-8 boundary without overflow");
        bool utf8Pairs = true;
        for (int index = 0; index < 15; ++index) {
            if (static_cast<unsigned char>(smallName[index * 2]) != 0xc3 ||
                static_cast<unsigned char>(smallName[index * 2 + 1]) != 0xa9)
                utf8Pairs = false;
        }
        Check(utf8Pairs, "the truncated name keeps whole U+00E9 UTF-8 code points");
        char tinyName[4];
        std::memset(tinyName, 0x7f, sizeof(tinyName));
        clear();
        Check(ck2net::GameStatusRead(values, tinyName, 2) == 1 && values[7] == 0 &&
                  tinyName[0] == '\0' && static_cast<unsigned char>(tinyName[2]) == 0x7f,
              "a name that cannot fit one UTF-8 character omits the player");

        // pausedByEvent (slot 9) and effective paused (slot 2): the engine event-wait stop is
        // idler+0x16c8 > 0 with single-player idler+0x328 == 0 and a valid active player
        // (world+0x3f0); the manual pause byte idler+0x5238 alone is manual/pauseOn pause.
        {
            char windowVtable = 0;
            char textBoxVtable = 0;
            char guiWindowVtable = 0;
            char guiButtonVtable = 0;
            char contextVtable = 0;
            ck2net::ActiveEventRuntime runtime{};
            runtime.version = ck2net::kActiveEventRuntimeVersion;
            runtime.sessionPointers = &ck2net::SessionWorldIdlerRead;
            runtime.eventWindowVtable = &windowVtable;
            runtime.instantTextBoxVtable = &textBoxVtable;
            runtime.guiWindowVtable = &guiWindowVtable;
            runtime.guiButtonVtable = &guiButtonVtable;
            runtime.contextVtable = &contextVtable;
            ck2net::SetActiveEventRuntime(&runtime);
            ck2net::ResetActiveEventState();
            Place(statusWorld, ck2net::kWorldPlayerOffset,
                  static_cast<void*>(statusPlayer));
            Place(statusPlayer, ck2net::kCharacterValidityFlagsOffset,
                  static_cast<unsigned char>(ck2net::kCharacterValidBit));
            Place(statusIdler, 0x328, static_cast<unsigned char>(0));
            Place(statusIdler, 0x16c8, 0);

            Place(statusIdler, ck2net::kSessionIdlerPausedOffset, static_cast<unsigned char>(1));
            clear();
            Check(ck2net::GameStatusRead(values, name, sizeof(name)) == 1 && values[1] == 1 &&
                      values[2] == 1 && values[9] == 0,
                  "manual pause with no waiting event reports paused true and pausedByEvent false");

            Place(statusIdler, ck2net::kSessionIdlerPausedOffset, static_cast<unsigned char>(0));
            clear();
            Check(ck2net::GameStatusRead(values, name, sizeof(name)) == 1 && values[2] == 0 &&
                      values[9] == 0,
                  "not paused with no waiting event reports false/false");

            // Pass-5 regression: pause byte 0 with a waiting event window stops engine time.
            Place(statusIdler, 0x16c8, 1);
            clear();
            Check(ck2net::GameStatusRead(values, name, sizeof(name)) == 1 && values[1] == 1 &&
                      values[2] == 1 && values[9] == 1,
                  "pause byte 0 with a waiting event reports paused true and pausedByEvent true");

            Place(statusIdler, 0x16c8, 14);
            clear();
            Check(ck2net::GameStatusRead(values, name, sizeof(name)) == 1 && values[2] == 1 &&
                      values[9] == 1,
                  "an event backlog reports pausedByEvent true");

            Place(statusIdler, ck2net::kSessionIdlerPausedOffset, static_cast<unsigned char>(1));
            clear();
            Check(ck2net::GameStatusRead(values, name, sizeof(name)) == 1 && values[2] == 1 &&
                      values[9] == 1,
                  "manual pause with a waiting event still reports pausedByEvent true");

            Place(statusIdler, 0x328, static_cast<unsigned char>(1));
            clear();
            Check(ck2net::GameStatusRead(values, name, sizeof(name)) == 1 && values[2] == 1 &&
                      values[9] == 0,
                  "multiplayer with a waiting event keeps manual pause and pausedByEvent false");
            Place(statusIdler, 0x328, static_cast<unsigned char>(0));

            Place(statusIdler, ck2net::kSessionIdlerPausedOffset, static_cast<unsigned char>(0));
            Place(statusWorld, ck2net::kWorldPlayerOffset, static_cast<void*>(nullptr));
            clear();
            Check(ck2net::GameStatusRead(values, name, sizeof(name)) == 1 && values[2] == 0 &&
                      values[9] == 0,
                  "no valid active player means the event-wait stop is false");
            Place(statusWorld, ck2net::kWorldPlayerOffset,
                  static_cast<void*>(statusPlayer));

            ck2net::ActiveEventRuntime faultingRuntime = runtime;
            faultingRuntime.sessionPointers = &FaultingSessionPointers;
            ck2net::SetActiveEventRuntime(&faultingRuntime);
            Place(statusIdler, ck2net::kSessionIdlerPausedOffset, static_cast<unsigned char>(1));
            clear();
            Check(ck2net::GameStatusRead(values, name, sizeof(name)) == 1 && values[2] == 1 &&
                      values[9] == -1,
                  "paused with an unreadable event state omits pausedByEvent");
            Place(statusIdler, ck2net::kSessionIdlerPausedOffset, static_cast<unsigned char>(0));
            clear();
            Check(ck2net::GameStatusRead(values, name, sizeof(name)) == 1 && values[2] == 0 &&
                      values[9] == -1,
                  "not paused with an unreadable event state keeps paused false and omits "
                  "pausedByEvent");

            ck2net::SetActiveEventRuntime(nullptr);
            Place(statusIdler, ck2net::kSessionIdlerPausedOffset, static_cast<unsigned char>(1));
            clear();
            Check(ck2net::GameStatusRead(values, name, sizeof(name)) == 1 && values[2] == 1 &&
                      values[9] == -1,
                  "paused with no active-event runtime omits pausedByEvent");

            statusWorldCell = nullptr;
            clear();
            Check(ck2net::GameStatusRead(values, name, sizeof(name)) == 1 && values[0] == 1 &&
                      values[9] == -1,
                  "outside inGame pausedByEvent is unknown");
            statusWorldCell = statusWorld;
            Place(statusIdler, ck2net::kSessionIdlerPausedOffset, static_cast<unsigned char>(0));
            Place(statusIdler, 0x16c8, 0);
            ck2net::ResetActiveEventState();
            ck2net::SetActiveEventRuntime(nullptr);
        }
        ck2net::Character_Initialize(engine);
    }
    {
        std::printf("\n[game time: pause, speed, pauseOn on the game thread]\n");
        alignas(16) unsigned char timeWorld[0x700] = {};
        alignas(16) unsigned char timeIdler[0x5240] = {};
        alignas(16) unsigned char timeOtherIdler[0x5240] = {};
        void* timeWorldCell = nullptr;
        void* timeIdlerCell = nullptr;
        ck2net::CharacterEngine timeEngine = engine;
        timeEngine.worldPointerCell = &timeWorldCell;
        timeEngine.idlerPointerCell = &timeIdlerCell;
        ck2net::Character_Initialize(timeEngine);
        ck2net::GameTimeClearPauseOn();

        auto dayTicks = [](int year, int month, int day) -> std::uint32_t {
            static const int days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
            int dayOfYear = day - 1;
            for (int earlier = 0; earlier < month - 1; ++earlier) dayOfYear += days[earlier];
            const long long absoluteDay = static_cast<long long>(year) * 365 + dayOfYear;
            return static_cast<std::uint32_t>(43800000LL + absoluteDay * 24);
        };
        auto setDate = [&](int year, int month, int day) {
            Place(timeWorld, ck2net::kWorldDateOffset, dayTicks(year, month, day));
        };
        auto readPaused = [&]() -> unsigned char {
            unsigned char paused = 0xff;
            std::memcpy(&paused, timeIdler + ck2net::kSessionIdlerPausedOffset, 1);
            return paused;
        };
        auto readSpeedIndex = [&]() -> std::int32_t {
            std::int32_t index = -1;
            std::memcpy(&index, timeWorld + ck2net::kWorldGameSpeedOffset, sizeof(index));
            return index;
        };
        auto responseClear = [&](int* reply) {
            reply[0] = -1;
            reply[1] = -1;
            reply[2] = -1;
        };
        auto countLogLines = [&](const char* needle) {
            int count = 0;
            for (const std::string& line : g_logLines)
                if (line.find(needle) != std::string::npos) ++count;
            return count;
        };

        std::int32_t speedIndex = 2;
        unsigned char pausedByte = 1;
        Place(timeWorld, ck2net::kWorldGameSpeedOffset, speedIndex);
        Place(timeIdler, ck2net::kSessionIdlerPausedOffset, pausedByte);
        setDate(1066, 9, 15);
        timeWorldCell = timeWorld;
        timeIdlerCell = timeIdler;

        int request[4] = {};
        int reply[3] = {};
        auto send = [&](int flags, int pause, int speed, int pauseOn) -> unsigned char {
            request[0] = flags;
            request[1] = pause;
            request[2] = speed;
            request[3] = pauseOn;
            responseClear(reply);
            return ck2net::GameTimeWrite(request, reply);
        };

        // Request-block refusals fail closed and touch nothing.
        responseClear(reply);
        Check(ck2net::GameTimeWrite(nullptr, reply) == 4 && reply[0] == 0 && reply[1] == 0 &&
                  reply[2] == 0,
              "a null request is refused and clears the reply block");
        Check(ck2net::GameTimeWrite(request, nullptr) == 4,
              "a null reply is refused");
        Check(send(0, 0, 3, 0) == 4 && send(8, 0, 3, 0) == 4 &&
                  send(1, 2, 3, 0) == 4 && send(2, 0, 0, 0) == 4 && send(2, 0, 6, 0) == 4 &&
                  send(4, 0, 3, -1) == 4,
              "a zero/unknown flag, non-boolean pause, speed outside 1..5 or negative pauseOn is refused");
        Check(readPaused() == 1 && readSpeedIndex() == 2 && ck2net::GameTimeArmedPauseOn() == 0,
              "refused requests leave the paused byte, speed index and armed date unchanged");

        // Phase gating: launcher, main menu, unknown.
        timeWorldCell = nullptr;
        Check(send(1, 0, 3, 0) == 1 && reply[0] == 0,
              "no world (launcher) answers status 1 and applies nothing");
        timeWorldCell = timeWorld;
        timeIdlerCell = nullptr;
        Check(send(1, 0, 3, 0) == 2 && reply[0] == 0,
              "a world with no idler (main menu) answers status 2 and applies nothing");
        timeIdlerCell = timeIdler;
        timeEngine.idlerPointerCell = nullptr;
        ck2net::Character_Initialize(timeEngine);
        Check(send(1, 0, 3, 0) == 3, "an unresolved idler cell answers phase unknown (3)");
        timeEngine.idlerPointerCell = &timeIdlerCell;
        ck2net::Character_Initialize(timeEngine);
        Check(readPaused() == 1 && readSpeedIndex() == 2,
              "the phase refusals leave the session fields unchanged");

        // Each field independently, then together.
        Check(send(1, 0, 99, 999) == 0 && reply[0] == 0 && reply[1] == 3 && reply[2] == 0 &&
                  readPaused() == 0 && readSpeedIndex() == 2,
              "pause=false alone clears the paused byte and echoes speed index+1");
        Check(send(2, 9, 5, 99) == 0 && reply[0] == 0 && reply[1] == 5 && reply[2] == 0 &&
                  readSpeedIndex() == 4 && readPaused() == 0,
              "speed=5 alone writes world+0x378 index 4 and leaves pause and pauseOn alone");
        Check(send(2, 0, 1, 0) == 0 && reply[1] == 1 && readSpeedIndex() == 0,
              "speed=1 maps to engine index 0");
        Check(send(4, 0, 0, 10661001) == 0 && reply[0] == 0 && reply[1] == 1 &&
                  reply[2] == 10661001 && ck2net::GameTimeArmedPauseOn() == 10661001 &&
                  readSpeedIndex() == 0,
              "pauseOn alone arms the date and leaves pause and speed alone");
        Check(send(2, 0, 3, 0) == 0 && reply[2] == 10661001 &&
                  ck2net::GameTimeArmedPauseOn() == 10661001,
              "omitting pauseOn keeps the armed date");
        Check(send(7, 1, 4, 10661231) == 0 && reply[0] == 1 && reply[1] == 4 &&
                  reply[2] == 10661231 && readPaused() == 1 && readSpeedIndex() == 3 &&
                  ck2net::GameTimeArmedPauseOn() == 10661231,
              "pause, speed and pauseOn together apply and echo the effective state");
        Check(send(4, 0, 0, 0) == 0 && reply[2] == 0 && ck2net::GameTimeArmedPauseOn() == 0,
              "pauseOn 0 clears the armed date");
        speedIndex = 5;
        Place(timeWorld, ck2net::kWorldGameSpeedOffset, speedIndex);
        Check(send(1, 0, 0, 0) == 5,
              "an out-of-range speed index already in the session answers unavailable (5)");
        speedIndex = 3;
        Place(timeWorld, ck2net::kWorldGameSpeedOffset, speedIndex);

        // pauseOn tick: not yet reached, reached, one-shot, one log line.
        Place(timeIdler, ck2net::kSessionIdlerPausedOffset, static_cast<unsigned char>(0));
        setDate(1066, 9, 14);
        Check(send(4, 0, 0, 10660915) == 0 && ck2net::GameTimeArmedPauseOn() == 10660915,
              "pauseOn 10660915 arms while the game is at 10660914");
        g_logLines.clear();
        ck2net::GameTimeTick(false);
        Check(readPaused() == 0 && ck2net::GameTimeArmedPauseOn() == 10660915 &&
                  countLogLines("game time: pauseOn") == 0,
              "a tick before the armed date does not pause, clear or log");
        setDate(1066, 9, 15);
        ck2net::GameTimeTick(false);
        Check(readPaused() == 1 && ck2net::GameTimeArmedPauseOn() == 0 &&
                  countLogLines("game time: pauseOn 10660915 reached at game date 10660915") == 1,
              "the first tick whose date reaches YYYYMMDD pauses once and clears the armed date");
        ck2net::GameTimeTick(false);
        Check(readPaused() == 1 && ck2net::GameTimeArmedPauseOn() == 0 &&
                  countLogLines("game time: pauseOn") == 1,
              "later ticks do not fire or log again");
        setDate(1066, 10, 1);
        Place(timeIdler, ck2net::kSessionIdlerPausedOffset, static_cast<unsigned char>(0));
        Check(send(4, 0, 0, 10660915) == 0,
              "a date already past the armed date can still be armed");
        g_logLines.clear();
        ck2net::GameTimeTick(false);
        Check(readPaused() == 1 && ck2net::GameTimeArmedPauseOn() == 0 &&
                  countLogLines("game time: pauseOn 10660915 reached at game date 10661001") == 1,
              "when the game date is already >= YYYYMMDD the next tick pauses and logs its own date");

        // The save guard holds the check, and the phase/pointer rules clear the armed date.
        setDate(1066, 9, 15);
        Place(timeIdler, ck2net::kSessionIdlerPausedOffset, static_cast<unsigned char>(0));
        g_logLines.clear();
        Check(send(4, 0, 0, 10660915) == 0, "pauseOn armed for the save-guard check");
        ck2net::GameTimeTick(true);
        Check(readPaused() == 0 && ck2net::GameTimeArmedPauseOn() == 10660915 &&
                  countLogLines("game time: pauseOn") == 0,
              "a tick while the save guard holds skips the pauseOn check");
        ck2net::GameTimeTick(false);
        Check(readPaused() == 1 && countLogLines("game time: pauseOn") == 1,
              "the tick after the save guard clears fires the armed pauseOn");
        Check(send(4, 0, 0, 10661231) == 0, "pauseOn armed before leaving inGame");
        timeIdlerCell = nullptr;
        ck2net::GameTimeTick(false);
        Check(ck2net::GameTimeArmedPauseOn() == 0 && readPaused() == 1,
              "leaving inGame for the main menu clears the armed date");
        timeIdlerCell = timeIdler;
        Check(send(4, 0, 0, 10661231) == 0, "pauseOn armed before a session pointer change");
        timeIdlerCell = timeOtherIdler;
        std::memset(timeOtherIdler, 0, sizeof(timeOtherIdler));
        ck2net::GameTimeTick(false);
        Check(ck2net::GameTimeArmedPauseOn() == 0 &&
                  static_cast<unsigned char>(timeOtherIdler[ck2net::kSessionIdlerPausedOffset]) ==
                      0,
              "a changed idler pointer clears the armed date without pausing the new session");
        timeIdlerCell = timeIdler;
        Check(send(4, 0, 0, 10661231) == 0, "pauseOn armed before an unreadable date");
        Place(timeWorld, ck2net::kWorldDateOffset, static_cast<std::uint32_t>(0));
        ck2net::GameTimeTick(false);
        Check(ck2net::GameTimeArmedPauseOn() == 10661231 && readPaused() == 1,
              "a zero date word leaves the armed date armed");
        ck2net::GameTimeClearPauseOn();
        Check(ck2net::GameTimeArmedPauseOn() == 0, "the save-event clear empties the armed date");
        ck2net::Character_Initialize(engine);
    }
    {
        std::printf("\n[game load: path checks, phase gate and engine calls on the game thread]\n");
        char tempBase[MAX_PATH] = {};
        char root[MAX_PATH * 2] = {};
        char saveFolder[MAX_PATH * 2] = {};
        char autosaveFolder[MAX_PATH * 2] = {};
        char probeFile[MAX_PATH * 2] = {};
        char subFile[MAX_PATH * 2] = {};
        char lockedFile[MAX_PATH * 2] = {};
        char dirFile[MAX_PATH * 2] = {};
        char moddedUserFolder[MAX_PATH * 2] = {};
        char moddedSaveFolder[MAX_PATH * 2] = {};
        char moddedFile[MAX_PATH * 2] = {};
        const DWORD tempLength = GetTempPathA(MAX_PATH, tempBase);
        Check(tempLength > 0 && tempLength < MAX_PATH, "GetTempPathA answers for the load fixture");
        std::snprintf(root, sizeof(root), "%sck2net-load-test-%lu", tempBase,
                      static_cast<unsigned long>(GetCurrentProcessId()));
        std::snprintf(saveFolder, sizeof(saveFolder), "%s\\save games", root);
        std::snprintf(autosaveFolder, sizeof(autosaveFolder), "%s\\Autosaves", saveFolder);
        std::snprintf(probeFile, sizeof(probeFile), "%s\\probe.ck2", saveFolder);
        std::snprintf(subFile, sizeof(subFile), "%s\\Auto1.ck2", autosaveFolder);
        std::snprintf(lockedFile, sizeof(lockedFile), "%s\\locked.ck2", saveFolder);
        std::snprintf(dirFile, sizeof(dirFile), "%s\\dir.ck2", saveFolder);
        std::snprintf(moddedUserFolder, sizeof(moddedUserFolder), "%s\\ModdedUser", root);
        std::snprintf(moddedSaveFolder, sizeof(moddedSaveFolder), "%s\\save games",
                      moddedUserFolder);
        std::snprintf(moddedFile, sizeof(moddedFile), "%s\\ModSave.ck2", moddedSaveFolder);
        CreateDirectoryA(root, nullptr);
        CreateDirectoryA(saveFolder, nullptr);
        CreateDirectoryA(autosaveFolder, nullptr);
        CreateDirectoryA(moddedUserFolder, nullptr);
        CreateDirectoryA(moddedSaveFolder, nullptr);
        auto writeFixture = [](const char* path) {
            HANDLE file = CreateFileA(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                                      FILE_ATTRIBUTE_NORMAL, nullptr);
            if (file == INVALID_HANDLE_VALUE) return false;
            const char bytes[] = "CK2txt\n";
            DWORD written = 0;
            WriteFile(file, bytes, static_cast<DWORD>(sizeof(bytes) - 1), &written, nullptr);
            CloseHandle(file);
            return true;
        };
        Check(writeFixture(probeFile) && writeFixture(subFile) && writeFixture(lockedFile) &&
                  writeFixture(moddedFile) && CreateDirectoryA(dirFile, nullptr) != 0,
              "the load fixture files and directory exist under the temp save folder");
        HANDLE lockedHandle = CreateFileA(lockedFile, GENERIC_READ, 0, nullptr, OPEN_EXISTING,
                                          FILE_ATTRIBUTE_NORMAL, nullptr);
        Check(lockedHandle != INVALID_HANDLE_VALUE, "the unreadable save fixture is held with no share");

        ck2net::SetSaveDirectory(saveFolder);
        char buffer[2048] = {};
        const int folderLength = static_cast<int>(std::strlen(saveFolder));
        Check(ck2net::GetSaveDirectory(nullptr, 100) == 0,
              "GetSaveDirectory refuses a null buffer");
        Check(ck2net::GetSaveDirectory(buffer, 4) == 0 && buffer[0] == '\0',
              "a buffer too small for the save folder answers 0 and an empty string");
        Check(ck2net::GetSaveDirectory(buffer, sizeof(buffer)) == folderLength &&
                  std::strcmp(buffer, saveFolder) == 0,
              "GetSaveDirectory copies the captured save folder and returns its byte count");

        alignas(16) unsigned char loadWorld[0x400] = {};
        alignas(16) unsigned char loadIdler[0x40] = {};
        void* loadWorldCell = nullptr;
        void* loadIdlerCell = nullptr;
        ck2net::CharacterEngine loadEngine = engine;
        loadEngine.worldPointerCell = &loadWorldCell;
        loadEngine.idlerPointerCell = &loadIdlerCell;
        loadEngine.saveLoad = reinterpret_cast<void*>(&StandInSaveLoad);
        loadEngine.savePostLoad = reinterpret_cast<void*>(&StandInSavePostLoad);
        loadEngine.saveApplyPlayers = reinterpret_cast<void*>(&StandInSaveApplyPlayers);
        loadEngine.saveReassignControllers = reinterpret_cast<void*>(&StandInSaveReassignControllers);
        ck2net::Character_Initialize(loadEngine);
        auto resetProbe = []() { g_saveLoadProbe = SaveLoadProbe{}; };
        auto countLogLines = [&](const char* needle) {
            int count = 0;
            for (const std::string& line : g_logLines)
                if (line.find(needle) != std::string::npos) ++count;
            return count;
        };

        loadWorldCell = loadWorld;
        loadIdlerCell = loadIdler;
        resetProbe();
        g_logLines.clear();
        int phase = -1;
        Check(ck2net::LoadSave(nullptr, &phase) == 3 && phase == 0 &&
                  g_saveLoadProbe.loadCalls == 0,
              "a null save path is refused (3) with no engine call");
        Check(ck2net::LoadSave("", &phase) == 3 && g_saveLoadProbe.loadCalls == 0,
              "an empty save path is refused before any engine call");
        const char* refusedPaths[] = {
            "probe.ck2",
            "save games/../probe.ck2",
            "save games\\probe.ck2",
            "save games//probe.ck2",
            "save games/x:y.ck2",
            "save games/probe.ck2/",
            "save games/./probe.ck2",
            "/save games/probe.ck2",
            "other/probe.ck2",
        };
        g_logLines.clear();
        for (const char* path : refusedPaths) {
            Check(ck2net::LoadSave(path, &phase) == 3 && phase == 0 &&
                      g_saveLoadProbe.loadCalls == 0,
                  "a path outside save games/ is refused (3) with no engine call");
        }
        Check(countLogLines("refused a path outside save games/") ==
                  static_cast<int>(sizeof(refusedPaths) / sizeof(refusedPaths[0])),
              "each refused path writes one refusal log line");
        Check(ck2net::LoadSave("save games/nosuch.ck2", &phase) == 3 && phase == 0 &&
                  g_saveLoadProbe.loadCalls == 0,
              "a missing save file answers 3 before the engine is called");
        Check(ck2net::LoadSave("save games/dir.ck2", &phase) == 3 &&
                  g_saveLoadProbe.loadCalls == 0,
              "a directory with a save name answers 3, never a load");
        Check(ck2net::LoadSave("save games/locked.ck2", &phase) == 3 &&
                  g_saveLoadProbe.loadCalls == 0,
              "an unreadable save file answers 3 before the engine is called");
        Check(countLogLines("missing or unreadable under the save folder") == 3,
              "each missing or unreadable save writes one 404 log line");

        // A junction inside save games pointing outside is a reparse point: refused before the engine.
        char outsideFolder[MAX_PATH * 2] = {};
        char outsideFile[MAX_PATH * 2] = {};
        char linkedFolder[MAX_PATH * 2] = {};
        std::snprintf(outsideFolder, sizeof(outsideFolder), "%s\\outside", root);
        std::snprintf(outsideFile, sizeof(outsideFile), "%s\\outside.ck2", outsideFolder);
        std::snprintf(linkedFolder, sizeof(linkedFolder), "%s\\Linked", saveFolder);
        CreateDirectoryA(outsideFolder, nullptr);
        bool junctionReady = writeFixture(outsideFile);
        if (junctionReady) {
            char junctionCommand[MAX_PATH * 6] = {};
            std::snprintf(junctionCommand, sizeof(junctionCommand), "mklink /J \"%s\" \"%s\"",
                          linkedFolder, outsideFolder);
            junctionReady = std::system(junctionCommand) == 0;
        }
        Check(junctionReady, "the reparse-point fixture junction exists under the save folder");
        resetProbe();
        g_logLines.clear();
        Check(ck2net::LoadSave("save games/Linked/outside.ck2", &phase) == 3 &&
                  g_saveLoadProbe.loadCalls == 0,
              "a junction inside save games is refused (3) and never reaches the engine");
        RemoveDirectoryA(linkedFolder);

        // The wide conversion boundary: absolute paths of 1023, 1024 and 1025 UTF-16 units are
        // refused without writing past the wide buffer (1024 was an off-by-one NUL write).
        char longDirectory[801] = {};
        longDirectory[0] = 'C';
        longDirectory[1] = ':';
        longDirectory[2] = '\\';
        std::memset(longDirectory + 3, 'd', 797);
        longDirectory[800] = '\0';
        ck2net::SetSaveDirectory(longDirectory);
        for (int width = 1023; width <= 1025; ++width) {
            const int nameLength = width - 800 - 1;  // suffix = 1 + name length
            char longRelative[260] = {};
            std::memcpy(longRelative, "save games/", 11);
            std::memset(longRelative + 11, 'a', static_cast<std::size_t>(nameLength - 4));
            std::memcpy(longRelative + 11 + (nameLength - 4), ".ck2", 4);
            longRelative[11 + nameLength] = '\0';
            resetProbe();
            phase = -1;
            Check(ck2net::LoadSave(longRelative, &phase) == 3 && phase == 0 &&
                      g_saveLoadProbe.loadCalls == 0,
                  "a save path whose wide form is 1023..1025 units is refused (3) without overflow");
        }
        ck2net::SetSaveDirectory(saveFolder);

        resetProbe();
        loadWorldCell = nullptr;
        Check(ck2net::LoadSave("save games/probe.ck2", &phase) == 1 && phase == 0 &&
                  g_saveLoadProbe.loadCalls == 0,
              "no world (launcher) answers status 1, leaves outPhase 0 and makes no engine call");
        loadWorldCell = loadWorld;
        loadEngine.idlerPointerCell = nullptr;
        ck2net::Character_Initialize(loadEngine);
        Check(ck2net::LoadSave("save games/probe.ck2", &phase) == 2 && phase == 0 &&
                  g_saveLoadProbe.loadCalls == 0,
              "an unresolved idler cell answers status 2 and phase 0 with no engine call");
        loadEngine.idlerPointerCell = &loadIdlerCell;
        ck2net::Character_Initialize(loadEngine);

        resetProbe();
        loadIdlerCell = nullptr;
        Check(ck2net::LoadSave("save games/probe.ck2", &phase) == 0 && phase == 2,
              "a world with no idler (main menu) accepts the load and reports phase mainMenu (2)");
        Check(g_saveLoadProbe.loadCalls == 1 && g_saveLoadProbe.world == loadWorld &&
                  g_saveLoadProbe.path == "save games/probe.ck2" &&
                  g_saveLoadProbe.order == "load;post;",
              "the mainMenu loader runs only the loader and the post-load pass (the launch restores players later)");
        resetProbe();
        Check(ck2net::LoadSave("save games/Autosaves/Auto1.ck2", &phase) == 0 && phase == 2 &&
                  g_saveLoadProbe.path == "save games/Autosaves/Auto1.ck2",
              "a save in a subfolder is passed through as given");
        resetProbe();
        Check(ck2net::LoadSave("save games/probe.ck2", nullptr) == 0 &&
                  g_saveLoadProbe.loadCalls == 1,
              "a null outPhase is accepted and still loads");
        Check(countLogLines("game load: loaded 'save games/probe.ck2' into the world on the game "
                            "thread (phase mainMenu)") == 2,
              "each accepted mainMenu load writes one log line naming the path and phase");
        Check(countLogLines("game load: loaded 'save games/Autosaves/Auto1.ck2' into the world on the game "
                            "thread (phase mainMenu)") == 1,
              "the subfolder mainMenu load logs the world load without claiming a session");

        // An inGame load is refused fail-closed before any engine call: the engine has no in-game
        // load and the kept-idler post-restore sequence faulted at 0x1402330EE.
        loadIdlerCell = loadIdler;
        resetProbe();
        g_logLines.clear();
        void* sentinelPlayer = reinterpret_cast<void*>(0x1234);
        std::memcpy(loadWorld + 0x3f0, &sentinelPlayer, sizeof(sentinelPlayer));
        phase = -1;
        Check(ck2net::LoadSave("save games/probe.ck2", &phase) == 7 && phase == 0 &&
                  g_saveLoadProbe.loadCalls == 0 && g_saveLoadProbe.postLoadCalls == 0 &&
                  g_saveLoadProbe.applyPlayersCalls == 0 && g_saveLoadProbe.reassignCalls == 0 &&
                  g_saveLoadProbe.order.empty(),
              "inGame (idler present) LoadSave is refused (7) before any engine call and leaves outPhase 0");
        Check(countLogLines("game load: refused an inGame load of 'save games/probe.ck2' - the engine "
                            "has no in-game load; the live session is kept (409)") == 1,
              "the inGame refusal writes one log line naming the path and the reason");
        void* afterSentinel = nullptr;
        std::memcpy(&afterSentinel, loadWorld + 0x3f0, sizeof(afterSentinel));
        Check(afterSentinel == sentinelPlayer && loadIdlerCell == loadIdler,
              "the inGame refusal leaves the world player slot and the live idler cell untouched");

        // The inGame refusal comes before the engine-entry checks: a missing loader entry does
        // not turn an inGame request into engine-unavailable (4).
        loadEngine.saveLoad = nullptr;
        ck2net::Character_Initialize(loadEngine);
        resetProbe();
        phase = -1;
        Check(ck2net::LoadSave("save games/probe.ck2", &phase) == 7 && phase == 0 &&
                  g_saveLoadProbe.loadCalls == 0,
              "an inGame request is refused (7) before the missing-engine-entry check");
        loadEngine.saveLoad = reinterpret_cast<void*>(&StandInSaveLoad);
        ck2net::Character_Initialize(loadEngine);
        loadIdlerCell = nullptr;

        // A modded user_dir path: the active user directory is <root>\ModdedUser, whose
        // save games folder holds ModSave.ck2; the base folder's probe.ck2 must not answer.
        g_testActiveUserDirectory = moddedUserFolder;
        ck2net::SetActiveUserDirectorySource(&TestActiveUserDirectory);
        char activeBuffer[2048] = {};
        const int moddedLength = static_cast<int>(std::strlen(moddedSaveFolder));
        Check(ck2net::ReadActiveSaveDirectory(nullptr, 100) == 0,
              "ReadActiveSaveDirectory refuses a null buffer");
        Check(ck2net::ReadActiveSaveDirectory(activeBuffer, sizeof(activeBuffer)) == moddedLength &&
                  std::strcmp(activeBuffer, moddedSaveFolder) == 0,
              "ReadActiveSaveDirectory asks the active user directory source and appends save games");
        Check(ck2net::GetSaveDirectory(buffer, sizeof(buffer)) == moddedLength &&
                  std::strcmp(buffer, moddedSaveFolder) == 0,
              "ReadActiveSaveDirectory becomes the folder LoadSave re-checks under");
        resetProbe();
        Check(ck2net::LoadSave("save games/ModSave.ck2", &phase) == 0 && phase == 2 &&
                  g_saveLoadProbe.loadCalls == 1 &&
                  g_saveLoadProbe.path == "save games/ModSave.ck2" &&
                  g_saveLoadProbe.order == "load;post;",
              "a save under the modded user_dir active folder loads (mainMenu)");
        resetProbe();
        Check(ck2net::LoadSave("save games/probe.ck2", &phase) == 3 &&
                  g_saveLoadProbe.loadCalls == 0,
              "the base-folder save is refused once the active folder is the modded one");
        g_testActiveUserDirectory.clear();
        Check(ck2net::ReadActiveSaveDirectory(activeBuffer, sizeof(activeBuffer)) == 0 &&
                  ck2net::GetSaveDirectory(buffer, sizeof(buffer)) == 0,
              "an unresolved active user directory clears the save folder");
        ck2net::SetActiveUserDirectorySource(nullptr);
        ck2net::SetSaveDirectory(saveFolder);

        ck2net::CharacterEngine missingLoad = loadEngine;
        missingLoad.saveLoad = nullptr;
        ck2net::Character_Initialize(missingLoad);
        resetProbe();
        g_logLines.clear();
        Check(ck2net::LoadSave("save games/probe.ck2", &phase) == 4 &&
                  g_saveLoadProbe.loadCalls == 0,
              "a missing loader entry answers engine unavailable (4) with no call");
        Check(countLogLines("the engine save loader did not resolve") == 1,
              "the engine-unavailable refusal writes one log line");
        missingLoad = loadEngine;
        missingLoad.savePostLoad = nullptr;
        ck2net::Character_Initialize(missingLoad);
        resetProbe();
        Check(ck2net::LoadSave("save games/probe.ck2", &phase) == 4 &&
                  g_saveLoadProbe.loadCalls == 0,
              "a missing post-load pass is refused before the loader runs");
        ck2net::Character_Initialize(loadEngine);

        resetProbe();
        g_saveLoadProbe.faultLoad = true;
        g_logLines.clear();
        Check(ck2net::LoadSave("save games/probe.ck2", &phase) == 5 &&
                  g_saveLoadProbe.loadCalls == 0,
              "a fault in the loader answers status 5");
        Check(countLogLines("the engine save loader faulted on 'save games/probe.ck2'") == 1,
              "the loader fault writes one log line naming the path");
        resetProbe();
        g_saveLoadProbe.faultPostLoad = true;
        g_logLines.clear();
        Check(ck2net::LoadSave("save games/probe.ck2", &phase) == 5 &&
                  g_saveLoadProbe.loadCalls == 1 && g_saveLoadProbe.postLoadCalls == 0 &&
                  countLogLines("post-load character pass faulted") == 1,
              "a fault in the post-load pass answers status 5 after the loader ran");
        // An inGame request never reaches the old kept-idler post-restore passes: a planted
        // fault in the player restore (0x14078F5D0) is not triggered because the request is
        // refused before any engine call.
        resetProbe();
        g_saveLoadProbe.faultApplyPlayers = true;
        g_logLines.clear();
        loadIdlerCell = loadIdler;
        Check(ck2net::LoadSave("save games/probe.ck2", &phase) == 7 &&
                  g_saveLoadProbe.loadCalls == 0 && g_saveLoadProbe.postLoadCalls == 0 &&
                  g_saveLoadProbe.applyPlayersCalls == 0 && g_saveLoadProbe.reassignCalls == 0 &&
                  countLogLines("refused an inGame load of 'save games/probe.ck2'") == 1,
              "the inGame refusal skips the loader and the kept-idler player/controller passes");
        loadIdlerCell = nullptr;

        resetProbe();
        ck2net::SetSaveDirectory(nullptr);
        Check(ck2net::GetSaveDirectory(buffer, sizeof(buffer)) == 0 &&
                  ck2net::LoadSave("save games/probe.ck2", &phase) == 3 &&
                  g_saveLoadProbe.loadCalls == 0,
              "without a resolved save folder every load is missing (3) with no engine call");

        if (lockedHandle != INVALID_HANDLE_VALUE) CloseHandle(lockedHandle);
        DeleteFileA(probeFile);
        DeleteFileA(subFile);
        DeleteFileA(lockedFile);
        DeleteFileA(outsideFile);
        DeleteFileA(moddedFile);
        RemoveDirectoryA(dirFile);
        RemoveDirectoryA(autosaveFolder);
        RemoveDirectoryA(moddedSaveFolder);
        RemoveDirectoryA(moddedUserFolder);
        RemoveDirectoryA(saveFolder);
        RemoveDirectoryA(outsideFolder);
        RemoveDirectoryA(root);
        ck2net::Character_Initialize(engine);
    }
    {
        std::printf("\n[save load with player restore: set_controller, status player and inGame transition]\n");
        alignas(16) unsigned char playerWorld[0x800] = {};
        alignas(16) unsigned char playerIdler[0x40] = {};
        alignas(16) unsigned char playerCharacter[0x1F0] = {};
        alignas(16) unsigned char previousPlayer[0x1F0] = {};
        alignas(16) unsigned char uiRootBytes[8] = {};
        alignas(16) unsigned char uiVtable[0xE8] = {};
        void* worldCell = playerWorld;
        void* idlerCell = nullptr;

        char blockTemp[MAX_PATH] = {};
        GetTempPathA(MAX_PATH, blockTemp);
        char blockRoot[MAX_PATH * 2] = {};
        char blockSaveDir[MAX_PATH * 2] = {};
        std::snprintf(blockRoot, sizeof(blockRoot), "%sck2net-player-load-%lu", blockTemp,
                      static_cast<unsigned long>(GetCurrentProcessId()));
        CreateDirectoryA(blockRoot, nullptr);
        std::snprintf(blockSaveDir, sizeof(blockSaveDir), "%s\\save games", blockRoot);
        CreateDirectoryA(blockSaveDir, nullptr);
        char blockFile[MAX_PATH * 2] = {};
        std::snprintf(blockFile, sizeof(blockFile), "%s\\probe.ck2", blockSaveDir);
        bool wrote = false;
        {
            HANDLE handle = CreateFileA(blockFile, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                                        FILE_ATTRIBUTE_NORMAL, nullptr);
            if (handle != INVALID_HANDLE_VALUE) {
                const char bytes[] =
                    "CK2txt\n\tplayer=\n\t{\n\t\tid=82060\n\t\ttype=66\n\t}\n";
                DWORD written = 0;
                wrote = WriteFile(handle, bytes, static_cast<DWORD>(sizeof(bytes) - 1), &written,
                                  nullptr) != 0;
                CloseHandle(handle);
            }
        }
        Check(wrote, "the player-load fixture save file exists");
        ck2net::SetSaveDirectory(blockSaveDir);

        std::memset(playerWorld, 0, sizeof(playerWorld));
        std::memset(playerIdler, 0, sizeof(playerIdler));
        std::memset(playerCharacter, 0, sizeof(playerCharacter));
        std::memset(previousPlayer, 0, sizeof(previousPlayer));
        std::memset(uiVtable, 0, sizeof(uiVtable));
        playerCharacter[ck2net::kCharacterValidityFlagsOffset] = ck2net::kCharacterValidBit;
        Place(playerCharacter, ck2net::kCharacterIdOffset, 82060);
        const char nameRaw[] = {'R', 'a', 'n', 'u', 'l', 'f'};
        std::memcpy(playerCharacter + ck2net::kCharacterNameOffset, nameRaw, sizeof(nameRaw));
        Place(playerCharacter, ck2net::kCharacterNameOffset + 0x10, sizeof(nameRaw));
        Place(playerCharacter, ck2net::kCharacterNameOffset + 0x18, static_cast<std::size_t>(15));
        previousPlayer[ck2net::kCharacterValidityFlagsOffset] = ck2net::kCharacterValidBit;
        auto accessor = &StandInSessionAccessor;
        std::memcpy(uiVtable + 0xe0, &accessor, sizeof(accessor));
        void* uiVtablePtr = uiVtable;
        void* uiRootPtr = uiRootBytes;
        std::memcpy(uiRootBytes, &uiVtablePtr, sizeof(uiVtablePtr));
        Place(playerWorld, 0x370, uiRootPtr);
        Place(playerWorld, 0x3f0, static_cast<void*>(previousPlayer));
        Place(playerWorld, ck2net::kWorldGameSpeedOffset, std::int32_t{2});
        Place(playerWorld, ck2net::kWorldDateOffset, std::uint32_t{52316376u});
        std::memset(g_fakeSession, 0, sizeof(g_fakeSession));
        Place(g_fakeSession, 0xac, 1);

        ck2net::CharacterEngine playerEngine = engine;
        playerEngine.worldPointerCell = &worldCell;
        playerEngine.idlerPointerCell = &idlerCell;
        playerEngine.saveLoad = reinterpret_cast<void*>(&StandInSaveLoad);
        playerEngine.savePostLoad = reinterpret_cast<void*>(&StandInSavePostLoad);
        playerEngine.saveApplyPlayers = reinterpret_cast<void*>(&StandInSaveApplyPlayers);
        playerEngine.saveReassignControllers = reinterpret_cast<void*>(&StandInSaveReassignControllers);
        playerEngine.saveClearControllers = reinterpret_cast<void*>(&StandInSaveClearControllers);
        playerEngine.saveAiStart = reinterpret_cast<void*>(&StandInSaveAiStart);
        playerEngine.objectResolve = reinterpret_cast<void*>(&StandInObjectResolve);
        playerEngine.controllerCommandAlloc = reinterpret_cast<void*>(&StandInControllerCommandAlloc);
        playerEngine.controllerCommandBuild = reinterpret_cast<void*>(&StandInControllerCommandBuild);
        playerEngine.controllerCommandExecute = reinterpret_cast<void*>(&StandInControllerCommandExecute);
        playerEngine.humanRecordFind = reinterpret_cast<void*>(&StandInHumanRecordFind);
        playerEngine.humanRecordCtor = reinterpret_cast<void*>(&StandInHumanRecordCtor);
        playerEngine.humanRecordBind = reinterpret_cast<void*>(&StandInHumanRecordBind);
        playerEngine.humanRecordAdd = reinterpret_cast<void*>(&StandInHumanRecordAdd);
        playerEngine.humanRecordLocal = reinterpret_cast<void*>(&StandInHumanRecordLocal);
        playerEngine.saveSetController = reinterpret_cast<void*>(&StandInSaveSetController);
        ck2net::Character_Initialize(playerEngine);
        auto countPlayerLog = [&](const char* needle) {
            int count = 0;
            for (const std::string& line : g_logLines)
                if (line.find(needle) != std::string::npos) ++count;
            return count;
        };

        auto resetPlayerProbe = [&]() {
            g_saveLoadProbe = SaveLoadProbe{};
            g_savePlayerProbe = SavePlayerProbe{};
            g_savePlayerProbe.resolvedCharacter = playerCharacter;
            Place(g_savePlayerProbe.fallbackRecord, 0x30, -1);
            g_saveFlowOrder.clear();
            std::memset(g_controllerCommandBuffer, 0, sizeof(g_controllerCommandBuffer));
            // A main-menu load: no learning scenario flag and the in-game UI not active.
            playerWorld[0x50c] = 0;
            playerWorld[0x62a] = 0;
        };

        // mainMenu: the engine command's guard returns early (world+0x50C = world+0x62A = 0 and
        // the local human record's +0x54 is 0), so world+0x3F0 stays the post-load singleton; the
        // fallback must create/bind the "Human" record and run 0x14078C3C0 like 0x1403D7F00.
        resetPlayerProbe();
        idlerCell = nullptr;
        Place(playerWorld, 0x3f0, static_cast<void*>(previousPlayer));
        g_logLines.clear();
        int phase = -1;
        Check(ck2net::LoadSaveWithPlayer("save games/probe.ck2", 66, 82060, &phase) == 0 &&
                  phase == 2,
              "mainMenu LoadSaveWithPlayer answers loaded (2 mainMenu) with phase 2");
        Check(g_saveFlowOrder ==
                  "clear;load;post;resolve;commandBuild;commandExecute;commandGuarded;"
                  "commandDestroy;recordFind;recordCtor;recordBind;recordAdd;setController;"
                  "recordLocal;",
              "mainMenu runs the guarded set_controller, then the human record bind and set-controller fallback");
        Check(g_saveLoadProbe.loadCalls == 1 && g_savePlayerProbe.clearCalls == 1 &&
                  g_savePlayerProbe.buildCalls == 1 && g_savePlayerProbe.executeCalls == 1 &&
                  g_savePlayerProbe.destroyCalls == 1 && g_savePlayerProbe.destroyFlag == 1 &&
                  g_savePlayerProbe.aiStartCalls == 0 && g_saveLoadProbe.applyPlayersCalls == 0 &&
                  g_saveLoadProbe.reassignCalls == 0 &&
                  g_savePlayerProbe.recordCtorCalls == 1 && g_savePlayerProbe.recordBindCalls == 1 &&
                  g_savePlayerProbe.recordAddCalls == 1 && g_savePlayerProbe.recordLocalCalls == 1 &&
                  g_savePlayerProbe.setControllerCalls == 1,
              "mainMenu restore runs once before the launch idler does the player/controller/AI passes");
        Check(g_savePlayerProbe.resolveType == 66 && g_savePlayerProbe.resolveId == 82060 &&
                  g_savePlayerProbe.builtNewCharacter == playerCharacter &&
                  g_savePlayerProbe.builtPreviousCharacter == previousPlayer &&
                  g_savePlayerProbe.builtLocalPlayerId == 1 && g_savePlayerProbe.buildFlag == 0,
              "the set_controller command receives {66,82060}, the post-load player, and session local id 1");
        Check(g_savePlayerProbe.ctorLocalId == 1 && g_savePlayerProbe.boundCharacter == playerCharacter &&
                  g_savePlayerProbe.boundType == 66 && g_savePlayerProbe.boundId == 82060 &&
                  g_savePlayerProbe.setControllerCharacter == playerCharacter &&
                  g_savePlayerProbe.setControllerKind == 1,
              "the mainMenu fallback builds the human record for local id 1 and binds {66,82060} to the saved character");
        void* activePlayer = nullptr;
        std::memcpy(&activePlayer, playerWorld + 0x3f0, sizeof(activePlayer));
        Check(activePlayer == playerCharacter,
              "mainMenu load leaves world+0x3f0 at the resolved saved player for the launch");
        int recordId = -1;
        void* recordCharacter = nullptr;
        unsigned int recordKey[2] = {0, 0};
        auto* listedBytes = static_cast<unsigned char*>(g_savePlayerProbe.listedRecord);
        std::memcpy(&recordId, listedBytes + 0x30, 4);
        std::memcpy(&recordCharacter, listedBytes + 0x38, 8);
        std::memcpy(recordKey, listedBytes + 0x40, 8);
        Check(recordId == 1 && recordCharacter == playerCharacter && recordKey[0] == 66 &&
                  recordKey[1] == 82060 && listedBytes[0x50] == 1 &&
                  listedBytes[0x59] == 0,
              "the installed local human record holds the saved character key and the local/observer bytes");
        Check(countPlayerLog("the set_controller command 0x140405660 left world+0x3F0") == 1 &&
                  countPlayerLog("restored the saved player character (type 66 id 82060)") == 1 &&
                  countPlayerLog("loaded 'save games/probe.ck2' into the world on the game thread (phase mainMenu)") == 1,
              "mainMenu logs the guarded no-op, the restored player line and the loaded line");
        Check(countPlayerLog("saved player restore failed at") == 0,
              "a successful mainMenu restore writes no per-step failure line");

        // The listed-record branch: an existing record for the local id is rebound, not duplicated.
        resetPlayerProbe();
        std::memset(g_savePlayerProbe.addedRecord, 0, sizeof(g_savePlayerProbe.addedRecord));
        Place(g_savePlayerProbe.addedRecord, 0x30, 1);
        g_savePlayerProbe.listedRecord = g_savePlayerProbe.addedRecord;
        Place(playerWorld, 0x3f0, static_cast<void*>(previousPlayer));
        phase = -1;
        Check(ck2net::LoadSaveWithPlayer("save games/probe.ck2", 66, 82060, &phase) == 0 &&
                  phase == 2 &&
                  g_saveFlowOrder ==
                      "clear;load;post;resolve;commandBuild;commandExecute;commandGuarded;"
                      "commandDestroy;recordFind;recordBind;setController;recordLocal;" &&
                  g_savePlayerProbe.recordCtorCalls == 0 && g_savePlayerProbe.recordAddCalls == 0 &&
                  g_savePlayerProbe.recordBindCalls == 1 &&
                  g_savePlayerProbe.setControllerCalls == 1,
              "mainMenu with an existing local human record rebinds it instead of adding a second one");

        // A record-add fault leaves the player slot at the post-load singleton and answers 6.
        resetPlayerProbe();
        g_savePlayerProbe.faultRecordAdd = true;
        Place(playerWorld, 0x3f0, static_cast<void*>(previousPlayer));
        g_logLines.clear();
        phase = -1;
        Check(ck2net::LoadSaveWithPlayer("save games/probe.ck2", 66, 82060, &phase) == 6 &&
                  phase == 0 &&
                  countPlayerLog("saved player restore failed at human-record") == 1 &&
                  countPlayerLog("could not be restored - the loaded session has no active player") == 1,
              "a human record add fault answers 6 and names the failing step");
        activePlayer = nullptr;
        std::memcpy(&activePlayer, playerWorld + 0x3f0, sizeof(activePlayer));
        Check(activePlayer == previousPlayer && g_savePlayerProbe.setControllerCalls == 0,
              "the record-add fault leaves world+0x3f0 unchanged and never writes the controller");

        // inGame: world+0x62A is set (idler UI active) and an idler exists. The route refuses
        // before any engine call (no controller reset, no loader, no set_controller, no
        // post-restore passes) so the live session is untouched; this is the path that faulted
        // at 0x1402330EE on the kept-idler post-restore sequence.
        resetPlayerProbe();
        idlerCell = playerIdler;
        playerWorld[0x62a] = 1;
        Place(playerWorld, 0x3f0, static_cast<void*>(previousPlayer));
        Place(playerWorld, ck2net::kWorldGameSpeedOffset, std::int32_t{3});
        Place(playerWorld, ck2net::kWorldDateOffset, std::uint32_t{52316400u});
        int beforeValues[10] = {};
        char beforeName[64] = {};
        Check(ck2net::GameStatusRead(beforeValues, beforeName, sizeof(beforeName)) == 1 &&
                  beforeValues[0] == 3 && beforeValues[7] == 1 && beforeValues[8] == 0,
              "the live inGame status baseline reports the unchanged player slot");
        activePlayer = nullptr;
        std::memcpy(&activePlayer, playerWorld + 0x3f0, sizeof(activePlayer));
        void* livePlayer = activePlayer;
        g_logLines.clear();
        phase = -1;
        Check(ck2net::LoadSaveWithPlayer("save games/probe.ck2", 66, 82060, &phase) == 7 &&
                  phase == 0,
              "inGame LoadSaveWithPlayer is refused (7) with outPhase 0");
        Check(g_saveFlowOrder.empty() && g_saveLoadProbe.loadCalls == 0 &&
                  g_saveLoadProbe.postLoadCalls == 0 && g_saveLoadProbe.applyPlayersCalls == 0 &&
                  g_saveLoadProbe.reassignCalls == 0 && g_savePlayerProbe.clearCalls == 0 &&
                  g_savePlayerProbe.buildCalls == 0 && g_savePlayerProbe.executeCalls == 0 &&
                  g_savePlayerProbe.destroyCalls == 0 && g_savePlayerProbe.recordFindCalls == 0 &&
                  g_savePlayerProbe.recordCtorCalls == 0 && g_savePlayerProbe.setControllerCalls == 0 &&
                  g_savePlayerProbe.aiStartCalls == 0,
              "the inGame refusal makes no engine call: no controller reset, loader, post-load, set_controller, player/controller/AI pass or fallback");
        activePlayer = nullptr;
        std::memcpy(&activePlayer, playerWorld + 0x3f0, sizeof(activePlayer));
        int afterValues[10] = {};
        char afterName[64] = {};
        Check(activePlayer == livePlayer && playerWorld[0x62a] == 1 && idlerCell == playerIdler &&
                  ck2net::GameStatusRead(afterValues, afterName, sizeof(afterName)) == 1 &&
                  std::memcmp(beforeValues, afterValues, sizeof(beforeValues)) == 0 &&
                  std::strcmp(beforeName, afterName) == 0,
              "the refused inGame load leaves the live session player, flags, idler and status untouched");
        Check(countPlayerLog("game load: refused an inGame load of 'save games/probe.ck2' - the engine "
                             "has no in-game load; the live session is kept (409)") == 1 &&
                  countPlayerLog("restored the saved player character") == 0 &&
                  countPlayerLog("loaded 'save games/probe.ck2'") == 0,
              "the refused inGame load writes one refusal line and no restore/loaded line");

        // The refusal precedes the saved-player restore entries check: a missing
        // set_controller execute entry still answers 7 in inGame (never a faulted load).
        ck2net::CharacterEngine missingRestore = playerEngine;
        missingRestore.controllerCommandExecute = nullptr;
        ck2net::Character_Initialize(missingRestore);
        resetPlayerProbe();
        g_logLines.clear();
        phase = -1;
        Check(ck2net::LoadSaveWithPlayer("save games/probe.ck2", 66, 82060, &phase) == 7 &&
                  phase == 0 && g_saveFlowOrder.empty(),
              "the inGame refusal precedes the missing set_controller entry check");
        ck2net::Character_Initialize(playerEngine);

        // mainMenu: a missing saved player character still answers 6 and never marks a player.
        resetPlayerProbe();
        idlerCell = nullptr;
        g_savePlayerProbe.resolvedCharacter = nullptr;
        Place(playerWorld, 0x3f0, static_cast<void*>(previousPlayer));
        phase = -1;
        Check(ck2net::LoadSaveWithPlayer("save games/probe.ck2", 66, 82060, &phase) == 6 &&
                  phase == 0 && g_saveLoadProbe.loadCalls == 1 &&
                  g_savePlayerProbe.buildCalls == 0 && g_savePlayerProbe.executeCalls == 0,
              "a missing saved player character answers 6 and never marks a player");
        activePlayer = nullptr;
        std::memcpy(&activePlayer, playerWorld + 0x3f0, sizeof(activePlayer));
        Check(activePlayer == previousPlayer,
              "a refused restore leaves the active player slot unchanged");

        resetPlayerProbe();
        ck2net::CharacterEngine missingRestoreMainMenu = playerEngine;
        missingRestoreMainMenu.controllerCommandExecute = nullptr;
        ck2net::Character_Initialize(missingRestoreMainMenu);
        phase = -1;
        Check(ck2net::LoadSaveWithPlayer("save games/probe.ck2", 66, 82060, &phase) == 4 &&
                  phase == 0 && g_saveLoadProbe.loadCalls == 0,
              "a missing set_controller execute entry refuses with engine unavailable (4) in mainMenu");
        ck2net::Character_Initialize(playerEngine);

        DeleteFileA(blockFile);
        RemoveDirectoryA(blockSaveDir);
        RemoveDirectoryA(blockRoot);
        ck2net::SetSaveDirectory(nullptr);
        ck2net::Character_Initialize(engine);
    }
    {
        std::printf("\n[frontend launch arm: main-menu frontend flag and Launch session on the game thread]\n");
        alignas(16) unsigned char armWorld[0x400] = {};
        alignas(16) unsigned char armFrontend[0x1430] = {};
        alignas(16) unsigned char armIdler[0x40] = {};
        void* armFrontendVtable[0x1d] = {};
        void* armWrongVtable[0x1d] = {};
        void* armWorldCell = armWorld;
        void* armIdlerCell = nullptr;
        ck2net::CharacterEngine armEngine = engine;
        armEngine.worldPointerCell = &armWorldCell;
        armEngine.idlerPointerCell = &armIdlerCell;
        armEngine.frontendVtable = armFrontendVtable;
        armEngine.sessionAllocate = reinterpret_cast<void*>(&StandInLaunchSessionAllocate);
        armEngine.sessionCreate = reinterpret_cast<void*>(&StandInLaunchSessionCreate);
        armEngine.sessionInstall = reinterpret_cast<void*>(&StandInLaunchSessionInstall);
        armEngine.sessionFree = reinterpret_cast<void*>(&StandInLaunchSessionFree);
        armEngine.randomStateSeed = reinterpret_cast<void*>(&StandInRandomStateSeed);
        ck2net::Character_Initialize(armEngine);
        auto countLogLines = [&](const char* needle) {
            int count = 0;
            for (const std::string& line : g_logLines)
                if (line.find(needle) != std::string::npos) ++count;
            return count;
        };
        auto resetFrontend = [&]() {
            std::memset(armFrontend, 0, sizeof(armFrontend));
            *reinterpret_cast<void**>(armFrontend) = armFrontendVtable;
            *reinterpret_cast<void**>(armWorld + 0x370) = armFrontend;
        };
        auto resetSessionProbe = []() {
            g_launchSessionProbe = LaunchSessionProbe{};
            g_randomStateSeedProbe = RandomStateSeedProbe{};
        };
        resetFrontend();
        resetSessionProbe();
        armWorldCell = nullptr;
        Check(ck2net::ArmFrontendLaunch() == 2 && g_launchSessionProbe.order.empty(),
              "a null world (launcher) answers not-main-menu (2) with no session setup");
        armWorldCell = armWorld;
        armEngine.idlerPointerCell = nullptr;
        ck2net::Character_Initialize(armEngine);
        Check(ck2net::ArmFrontendLaunch() == 2 && g_launchSessionProbe.order.empty(),
              "an unresolved idler cell answers not-main-menu (2) with no session setup");
        armEngine.idlerPointerCell = &armIdlerCell;
        ck2net::Character_Initialize(armEngine);

        g_logLines.clear();
        *reinterpret_cast<void**>(armWorld + 0x370) = nullptr;
        Check(ck2net::ArmFrontendLaunch() == 3 &&
                  countLogLines("the main-menu UI root (world+0x370) is unreadable") == 1 &&
                  g_launchSessionProbe.order.empty(),
              "a null UI root is not armable (3) and logs one line");
        resetFrontend();
        resetSessionProbe();
        *reinterpret_cast<void**>(armFrontend) = armWrongVtable;
        Check(ck2net::ArmFrontendLaunch() == 3 &&
                  countLogLines("not the main-menu frontend object") == 1 &&
                  g_launchSessionProbe.order.empty(),
              "a UI root with another vtable is not armable (3)");
        resetFrontend();
        armEngine.frontendVtable = nullptr;
        ck2net::Character_Initialize(armEngine);
        Check(ck2net::ArmFrontendLaunch() == 3 &&
                  countLogLines("frontend vtable did not resolve") == 1 &&
                  g_launchSessionProbe.order.empty(),
              "an unresolved frontend vtable (not the pinned image) is not armable (3)");
        armEngine.frontendVtable = armFrontendVtable;
        ck2net::Character_Initialize(armEngine);

        resetFrontend();
        resetSessionProbe();
        armFrontend[0x65] = 1;
        Check(ck2net::ArmFrontendLaunch() == 3 && armFrontend[0x1425] == 0 &&
                  countLogLines("multiplayer mode") == 1 && g_launchSessionProbe.order.empty(),
              "a multiplayer frontend is not armed, the flag stays 0 and no session is installed");
        resetFrontend();

        // Missing session entry and a faulting session ctor: neither arms nor writes the flag.
        armEngine.sessionCreate = nullptr;
        ck2net::Character_Initialize(armEngine);
        resetSessionProbe();
        resetFrontend();
        Check(ck2net::ArmFrontendLaunch() == 3 && armFrontend[0x1425] == 0 &&
                  g_launchSessionProbe.order.empty() &&
                  countLogLines("session setup entry did not resolve") == 1,
              "a missing launch session entry is not armable (3) and logs one line");
        armEngine.sessionCreate = reinterpret_cast<void*>(&StandInLaunchSessionCreate);
        ck2net::Character_Initialize(armEngine);

        // Missing RNG-state seed entry: not armable, no session setup, one log line.
        armEngine.randomStateSeed = nullptr;
        ck2net::Character_Initialize(armEngine);
        resetSessionProbe();
        resetFrontend();
        g_logLines.clear();
        Check(ck2net::ArmFrontendLaunch() == 3 && armFrontend[0x1425] == 0 &&
                  g_launchSessionProbe.order.empty() &&
                  countLogLines("RNG-state seed entry did not resolve") == 1,
              "a missing RNG-state seed entry is not armable (3), logs one line and installs no session");
        armEngine.randomStateSeed = reinterpret_cast<void*>(&StandInRandomStateSeed);
        ck2net::Character_Initialize(armEngine);

        // Faulting RNG-state seed call: answers 4, installs nothing.
        resetSessionProbe();
        resetFrontend();
        g_randomStateSeedProbe.fault = true;
        g_logLines.clear();
        Check(ck2net::ArmFrontendLaunch() == 4 && armFrontend[0x1425] == 0 &&
                  g_launchSessionProbe.order == "seed;" &&
                  g_launchSessionProbe.allocateCalls == 0 &&
                  countLogLines("seeding the engine random state faulted") == 1,
              "a fault in the RNG-state seed call answers 4, installs no session and logs one line");

        resetSessionProbe();
        resetFrontend();
        g_launchSessionProbe.faultCreate = true;
        Check(ck2net::ArmFrontendLaunch() == 3 && armFrontend[0x1425] == 0 &&
                  g_launchSessionProbe.allocateCalls == 1 &&
                  g_launchSessionProbe.createCalls == 1 &&
                  g_launchSessionProbe.installCalls == 0 &&
                  g_launchSessionProbe.freeCalls == 1 &&
                  g_launchSessionProbe.order == "seed;allocate;create;free;" &&
                  countLogLines("creating or installing the Launch session failed or faulted") == 1,
              "a fault in the launch session ctor answers 3, frees the raw allocation, installs nothing and logs one line");
        resetSessionProbe();
        resetFrontend();
        g_launchSessionProbe.faultInstall = true;
        Check(ck2net::ArmFrontendLaunch() == 3 && armFrontend[0x1425] == 0 &&
                  g_launchSessionProbe.allocateCalls == 1 &&
                  g_launchSessionProbe.createCalls == 1 &&
                  g_launchSessionProbe.installCalls == 1 &&
                  g_launchSessionProbe.freeCalls == 0 &&
                  g_launchSessionProbe.order == "seed;allocate;create;install;" &&
                  countLogLines("creating or installing the Launch session failed or faulted") == 2,
              "a fault in the launch session installer answers 3 and logs one line");

        resetFrontend();
        resetSessionProbe();
        g_logLines.clear();
        Check(ck2net::ArmFrontendLaunch() == 0 && armFrontend[0x1425] == 1 &&
                  armFrontend[0x328] == 0,
              "the main-menu frontend installs the Launch session and sets +0x328 = 0, +0x1425 = 1");
        Check(g_launchSessionProbe.order == "seed;allocate;create;install;" &&
                  g_launchSessionProbe.allocateCalls == 1 &&
                  g_launchSessionProbe.createCalls == 1 &&
                  g_launchSessionProbe.installCalls == 1 &&
                  g_launchSessionProbe.frontend == armFrontend &&
                  g_launchSessionProbe.session == g_launchSessionBuffer &&
                  g_launchSessionProbe.name == "Launch" &&
                  g_launchSessionProbe.host == "localhost",
              "the arm allocates the 0x3f8 session, builds it with Launch/localhost and installs it on the frontend");
        Check(g_randomStateSeedProbe.calls == 1 && g_randomStateSeedProbe.seed != 0 &&
                  g_randomStateSeedProbe.counter == 0,
              "the arm runs the RNG-state command body once with a nonzero seed and counter 0 before installing the session");
        Check(countLogLines("seeded the engine random state") == 1 &&
                  countLogLines("installed the Launch session and armed the frontend launch") == 1,
              "the arm writes the RNG-seed and launch-install log lines");
        resetSessionProbe();
        Check(ck2net::ArmFrontendLaunch() == 1 && armFrontend[0x1425] == 1 &&
                  g_launchSessionProbe.order.empty(),
              "a second arm answers already launching (1) and installs no second session");
        armIdlerCell = armIdler;
        Check(ck2net::ArmFrontendLaunch() == 1 && g_launchSessionProbe.order.empty(),
              "an inGame phase answers already launching or inGame (1)");
        armIdlerCell = nullptr;
        armFrontend[0x1425] = 0;

        // A read-only frontend page (two pages: the object spans 0x1430 bytes): the session
        // install completes and the launch-byte writes fault -> 4.
        void* readOnlyPage = VirtualAlloc(nullptr, 0x2000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        bool faultArmed = false;
        if (readOnlyPage != nullptr) {
            std::memset(readOnlyPage, 0, 0x2000);
            *reinterpret_cast<void**>(readOnlyPage) = armFrontendVtable;
            DWORD oldProtect = 0;
            if (VirtualProtect(readOnlyPage, 0x2000, PAGE_READONLY, &oldProtect)) {
                *reinterpret_cast<void**>(armWorld + 0x370) = readOnlyPage;
                resetSessionProbe();
                g_logLines.clear();
                faultArmed = ck2net::ArmFrontendLaunch() == 4 &&
                             g_launchSessionProbe.installCalls == 1 &&
                             countLogLines("writing the frontend launch bytes faulted") == 1;
                VirtualProtect(readOnlyPage, 0x2000, oldProtect, &oldProtect);
            }
            VirtualFree(readOnlyPage, 0, MEM_RELEASE);
        }
        Check(faultArmed, "a write fault on the launch bytes answers status 4 and logs one line");
        ck2net::Character_Initialize(engine);
    }
    {
        std::printf("\n[launcher play: Play button handler on the game thread]\n");
        alignas(16) unsigned char launcherUi[0x100] = {};
        alignas(16) unsigned char launcherWorld[0x40] = {};
        void* launcherWorldCell = nullptr;
        void* launcherIdlerCell = nullptr;
        ck2net::CharacterEngine launchEngine = engine;
        launchEngine.worldPointerCell = &launcherWorldCell;
        launchEngine.idlerPointerCell = &launcherIdlerCell;
        launchEngine.launcherPlay = reinterpret_cast<void*>(&StandInLauncherPlay);
        ck2net::Character_Initialize(launchEngine);
        ck2net::ResetLauncherPlayState();
        auto resetProbe = [&]() {
            g_launcherPlayProbe = LauncherPlayProbe{};
            std::memset(launcherUi, 0, sizeof(launcherUi));
        };
        auto countLogLines = [&](const char* needle) {
            int count = 0;
            for (const std::string& line : g_logLines)
                if (line.find(needle) != std::string::npos) ++count;
            return count;
        };
        auto exitFlag = [&]() -> unsigned char { return launcherUi[0x88]; };
        auto resultWord = [&]() -> int {
            int value = -1;
            std::memcpy(&value, launcherUi + 0x30, sizeof(value));
            return value;
        };
        auto setResultWord = [&](int value) {
            std::memcpy(launcherUi + 0x30, &value, sizeof(value));
        };

        resetProbe();
        g_logLines.clear();
        ck2net::CharacterEngine unresolved = launchEngine;
        unresolved.worldPointerCell = nullptr;
        ck2net::Character_Initialize(unresolved);
        Check(ck2net::LauncherPlay() == 2 && g_launcherPlayProbe.calls == 0,
              "an unresolved world cell answers phase unknown (2) with no Play call");
        ck2net::Character_Initialize(launchEngine);

        resetProbe();
        g_logLines.clear();
        launcherWorldCell = nullptr;
        Check(ck2net::LauncherPlay() == 4 && g_launcherPlayProbe.calls == 0 &&
                  countLogLines("the launcher UI object is not available") == 1 && exitFlag() == 0,
              "launcher phase with no captured UI object answers unavailable (4) with one log line");
        Check(ck2net::LauncherPlay() == 4 && countLogLines("the launcher UI object is not available") == 2,
              "a failed invocation does not latch the accepted guard: the next call is not 'already launching'");

        resetProbe();
        g_logLines.clear();
        launcherWorldCell = launcherWorld;
        ck2net::NoteLauncherUiObject(launcherUi);
        launcherWorldCell = nullptr;
        Check(ck2net::LauncherPlay() == 4 && g_launcherPlayProbe.calls == 0,
              "a pump frame past the launcher does not capture its UI object for Play");
        ck2net::NoteLauncherUiObject(nullptr);
        Check(ck2net::LauncherPlay() == 4,
              "a null pump UI object is ignored");

        resetProbe();
        g_logLines.clear();
        launcherWorldCell = nullptr;
        ck2net::NoteLauncherUiObject(launcherUi);
        Check(ck2net::LauncherPlay() == 0 && g_launcherPlayProbe.calls == 1 &&
                  g_launcherPlayProbe.uiObject == launcherUi && exitFlag() == 1 &&
                  resultWord() == 0 && countLogLines("pressed Play in the in-process launcher") == 1,
              "the Play callback runs with the launcher UI object and sets exit flag 1 and result 0");
        g_logLines.clear();
        Check(ck2net::LauncherPlay() == 3 && g_launcherPlayProbe.calls == 1 &&
                  countLogLines("game launch:") == 0,
              "a second call is refused as already launching (3) and invokes no second Play");

        resetProbe();
        g_logLines.clear();
        launcherWorldCell = launcherWorld;
        launcherIdlerCell = nullptr;
        Check(ck2net::LauncherPlay() == 1 && g_launcherPlayProbe.calls == 0,
              "mainMenu (world, no idler) answers already past the launcher (1)");
        launcherIdlerCell = launcherUi;
        Check(ck2net::LauncherPlay() == 1 && g_launcherPlayProbe.calls == 0,
              "inGame (world and idler) answers already past the launcher (1)");
        launcherWorldCell = nullptr;
        launcherIdlerCell = nullptr;

        resetProbe();
        g_logLines.clear();
        launcherUi[0x88] = 1;
        setResultWord(2);
        ck2net::NoteLauncherUiObject(launcherUi);
        Check(ck2net::LauncherPlay() == 3 && g_launcherPlayProbe.calls == 0 &&
                  resultWord() == 2 && countLogLines("game launch:") == 0,
              "a launcher already exiting (exit flag 1) answers 3 and keeps its result word");
        ck2net::ResetLauncherPlayState();

        resetProbe();
        g_logLines.clear();
        ck2net::NoteLauncherUiObject(launcherUi);
        launchEngine.launcherPlay = nullptr;
        ck2net::Character_Initialize(launchEngine);
        Check(ck2net::LauncherPlay() == 4 && g_launcherPlayProbe.calls == 0 &&
                  countLogLines("the launcher Play handler did not resolve") == 1 && exitFlag() == 0,
              "an unresolved Play handler answers 4 with one log line");
        launchEngine.launcherPlay = reinterpret_cast<void*>(&StandInLauncherPlay);
        ck2net::Character_Initialize(launchEngine);
        Check(ck2net::LauncherPlay() == 0 && g_launcherPlayProbe.calls == 1,
              "after a missing-handler refusal a wired Play call still succeeds (guard not latched)");

        resetProbe();
        g_logLines.clear();
        ck2net::ResetLauncherPlayState();
        ck2net::NoteLauncherUiObject(launcherUi);
        g_launcherPlayProbe.fault = true;
        Check(ck2net::LauncherPlay() == 4 && g_launcherPlayProbe.calls == 1 &&
                  countLogLines("the launcher Play handler faulted") == 1 && exitFlag() == 0,
              "a Play handler fault answers 4 with one log line and leaves the exit flag clear");
        g_launcherPlayProbe.fault = false;
        Check(ck2net::LauncherPlay() == 0 && g_launcherPlayProbe.calls == 2 &&
                  exitFlag() == 1,
              "after a fault the guard is clear and a retry presses Play once");

        ck2net::ResetLauncherPlayState();
        ck2net::Character_Initialize(engine);
    }
}

}  // namespace ck2net_test
