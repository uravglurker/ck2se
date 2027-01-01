// The ck2net harness: every stand-in, every fixture and every entry point the test files share.
// Nothing here runs on its own; ck2net_plugin_test_main.cpp drives the areas in order.
#pragma once

#include "ck2se_plugin_api.h"

#include "ck2net_base_fixture.h"
#include "ck2net_content_fixture.h"
#include "ck2net_action.h"
#include "ck2net_tier2.h"

#include "ck2net_character.h"
#include "ck2net_timed_flags.h"
#include "ck2net_world.h"
#include "ck2net_rules.h"
#include "ck2net_modifier_fixture.h"

#include "../../ck2al/include/ck2al.hpp"

#include <windows.h>

#include <climits>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <new>
#include <string>
#include <unordered_map>
#include <vector>

namespace ck2net_test {
struct ManifestRow {
    std::uint64_t id = 0;
    std::uintptr_t address = 0;
    std::string name;
};
struct FakeContext {
    unsigned char bytes[ck2net::kValueTokenOffset + ck2net::kTokenRecordSize];
};
struct FakeEffectContext {
    unsigned char bytes[ck2net::kValueTokenOffset + ck2net::kTokenRecordSize];
};
struct FakeStatement {
    unsigned char bytes[ck2net::kValueTokenOffset + ck2net::kTokenRecordSize];
};
using CreatorFn = void* (*)(void*, char, void*, void*);
struct FakeAction {
    unsigned char prefix[0x10];
    std::string name;
};
extern void* g_scopeVtable[17];
extern void* g_idlerCell;
extern void* g_contextField58Cell;
extern void* g_contextField20Cell;
extern void* g_contextFieldA0Cell;
extern void* g_nullCharacterCell;
extern void* g_contextField28Cell;
extern int g_firedContextSeed;
extern int g_firedContextWordD4;
extern void* g_firedContextField58;
extern void* g_firedContextField20;
extern void* g_firedContextField28;
extern void* g_firedContextFieldA0;
extern void* g_firedContextCharacter;
extern void* g_firedHumanRecord;
struct StandInVariable {
    std::string name;
    std::int32_t value;
};
struct StandInFlagName {
    std::string key;
    int id;
};
template <typename T>
void Place(void* base, std::size_t offset, T value) {
    std::memcpy(static_cast<unsigned char*>(base) + offset, &value, sizeof(T));
}
template <typename T>
T Placed(const void* base, std::size_t offset) {
    T value{};
    std::memcpy(&value, static_cast<const unsigned char*>(base) + offset, sizeof(T));
    return value;
}
struct StandInFlagVectors {
    std::int32_t* idsBegin;
    std::int32_t* idsEnd;
    std::int32_t* datesBegin;
    std::int32_t* datesEnd;
};
struct StandInVector {
    void** storage = nullptr;
    std::size_t size = 0;
    std::size_t capacity = 0;
    std::size_t bytes = 0;
    void** retired = nullptr;  // the page a grow made NOACCESS
};
struct EffectChildMarker {
    void* vtable;
};
struct Tier2Character
{
    int piety;
    int prestige;
};
struct StandInTitleEntry {
    std::uint32_t next;
    std::uint32_t prev;
    void* slot;
};
struct StandInTarget
{
    int nameIndex;
    void* character;
    void* title;
    std::uint32_t province;
    int kind;  // the slot the reader would fill: 1 character, 2 title, 3 province
};
struct ScopeLinkAnswer {
    int result;
    void* object;
    int kind;
};
struct ClrProbeRecord {
    DWORD code;
    std::uintptr_t address;
    ULONG_PTR magic;
    std::uint32_t unwind_rva;     // _ThrowInfo.pmfnUnwind; 0 is CoreCLR's
    int catchable_count;
    int names;
    char name[3][96];
};
using ClrProbeFn = int (*)(int);
constexpr std::uint32_t kExpectedHostSize = 24236024u;
constexpr char kExpectedHostSha[] =
    "a0cc8e92287ac900b0552f5cca20df5acedf4773244923a77b15bcdbe143b13d";
constexpr std::uint64_t kExpectedImageBase = 0x140000000ull;
constexpr std::size_t kRealMtthCodeSize = 0x1000;
constexpr std::size_t kOperatorOffset = 0x234;
constexpr std::int32_t kEqualsKind = 1;
constexpr std::int32_t kNumberKind = 0xC;
constexpr std::int32_t kBlockKind = 3;
constexpr std::int32_t kYesKind = 10137;
constexpr std::int32_t kNoKind = 10138;
constexpr int kValueNone = 0;
constexpr int kValueInt = 1;
constexpr int kValueBool = 2;
constexpr int kValueString = 3;
constexpr int kValueScope = 4;
constexpr std::uint32_t kStandInProvinceSlots = 5;
constexpr int kStandInWorldCharacterCount = 4;
constexpr int kStandInWorldCharacterBaseId = 11;
constexpr int kWorldBCharacterCount = 3;
constexpr int kWorldBCharacterBaseId = 31;
constexpr int kStandInVariableCount = 8;
constexpr int kStandInFlagNameCount = 16;
constexpr int kStandInFlagCapacity = 16;
constexpr std::size_t kStandInCtitleBytes = 0x9e0;
constexpr std::uint32_t kTier2NameMax = 10405;  // the stand-in static_max_token_id cell
// 0x141667590 has 0x1fffe cells, indexed 0..0x1fffd; the interner refuses ids past 0x1fffd.
constexpr std::uint32_t kTokenSpaceMaxId = 0x1fffd;
constexpr std::size_t kStandInBuildingSize = 0x7a8;
constexpr std::size_t kStandInEventModifierSize = 0x398;
constexpr std::uint32_t kStandInEventModifierCtorId = 15221;  // 0x140866A00
constexpr std::uint32_t kStandInTitleCount = 7483;   // ids 0..7482, the census domain
constexpr std::uint32_t kStandInTitleNamed = 6475;   // ids 0..6474 carry a name
constexpr std::uint32_t kStandInTitleBlocks = 8;     // 8 * 0x400 slots covers 7,483 ids
constexpr std::uint32_t kStandInTitleBlockSlots = 0x400;
constexpr std::uintptr_t kStandInHolderA = 0x10010;
constexpr std::uintptr_t kStandInHolderB = 0x10020;
constexpr std::size_t kScopeContextBytes = 0x108;
constexpr int kStandInTargetCount = 8;
constexpr std::uint32_t kEhMagic = 0x19930520ul;
constexpr DWORD kCppEhCode = 0xE06D7363ul;
constexpr int kClrProbeMax = 16;

// --- the shared state and the entry points -------------------------------
extern int g_checks;
extern int g_failures;
void Check(bool condition, const char* what);
extern std::vector<ManifestRow> g_manifest;
extern std::unordered_map<std::uint64_t, std::uintptr_t> g_idToAddress;
extern std::unordered_map<std::uintptr_t, std::uint64_t> g_addressToId;
bool LoadManifest(const wchar_t* path);
std::uintptr_t ManifestAddress(std::uint64_t id);
std::uintptr_t ManifestAddressNamed(const char* name);
extern std::vector<std::uint8_t> g_gameImage;
extern const wchar_t* g_gameExePath;
extern bool g_skipImage;
extern std::string g_imageGateFailure;
bool LoadGameImage(const wchar_t* path, std::string& reason);
bool ImageBytes(std::uintptr_t va, void* out, std::size_t size);
extern void* g_realMtthCode;
void* RealMtthCodePage();
void* CopyImageFunction(std::uintptr_t address, std::size_t size, std::size_t slot,
                        std::string& reason);
std::uint64_t Fnv1a(const void* data, std::size_t size);
void SetToken(FakeContext& context, std::int32_t kind, const char* text);
void SetEffectToken(FakeEffectContext& context, std::int32_t keyKind, const char* key,
                    std::int32_t valueKind, const char* value);
void SetRecord(unsigned char* record, std::int32_t kind, const char* text);
void SetStatement(FakeStatement& statement, const char* key, std::int32_t operatorKind,
                  std::int32_t valueKind, const char* value);
void RunKeyRuleTests();
void RunNamespaceRuleTests();
void RunTokenReadTests();
void RunMatchTests();
extern volatile int g_creatorCalls;
extern int g_creatorMarker;
extern void* g_creatorReturn;
__declspec(noinline) void* StandInCreator(void* context, char topLevel, void* arg2, void* arg3);
extern volatile int g_makeCalls;
extern char g_makeTopLevel;
extern const ck2net::Key* g_madeKey;
extern int g_clauseMarker;
void* TestMakeClause(void* /*user*/, const ck2net::Key& key, void* /*context*/, char topLevel);
extern int g_adoptCalls;
extern void* g_adoptedClause;
void* TestAdoptClause(void* /*user*/, void* clause);
extern std::vector<std::string> g_logLines;
void TestLog(int level, const char* text);
bool Logged(const char* needle);
extern ck2se::HookHandle g_hook;
void RunDetourTests();
extern FakeAction g_onBirthAction;
extern FakeAction g_onDeathAction;
extern FakeAction g_onYearlyAction;
extern FakeAction g_longNameAction;
extern FakeAction g_longNameOtherAction;
extern int g_actionManagerMarker;
void* __cdecl StandInManagedActionManager();
void* __cdecl StandInActionAwareFind(void* dictionary, void* nameString);
extern int g_actionMarker;
extern volatile int g_actionLookupCalls;
extern volatile int g_actionBodyCalls;
extern volatile int g_actionBody2Calls;
extern volatile int g_actionOriginalCalls;
extern volatile int g_actionOriginalAfterBody;
extern volatile int g_actionReentrantCalls;
extern volatile int g_actionFaultCalls;
extern volatile int g_actionCppThrowCalls;
extern void* g_actionLastCharacter;
extern std::string g_actionLastName;
extern int g_actionReleases;
void* StandInActionLookup(const char* name);
void* StandInActionResolve(void* context);
extern volatile int g_actionFaultResolverCalls;
void* FaultingActionResolve(void* context);
void StandInActionOriginal(void* action, void* context);
void __cdecl StandInActionBody(void* character, void* value, void* state);
void __cdecl StandInActionBody2(void* character, void* value, void* state);
void __cdecl ReentrantActionBody(void* character, void* value, void* state);
void __cdecl FaultingActionBody(void* character, void* value, void* state);
void __cdecl CppThrowingActionBody(void* character, void* value, void* state);
void StandInActionRelease(void* state);
int CountLogLines(const char* needle);
void RunActionTests();
extern unsigned char g_character[0x1F0];
extern std::uint16_t g_traitIds[4];
extern unsigned char g_record[0xD70];
extern unsigned char g_characterFlagB[0x1F0];
extern unsigned char g_recordFlagB[0xD70];
extern unsigned char g_trait[0xF00];
extern unsigned char g_unknownTraitObject[0xF00];
extern unsigned char g_title[0x9e0];
extern unsigned char g_dynasty[0x1A0];
extern unsigned char g_noDynasty[0x1A0];
extern std::uintptr_t g_traitVtable[32];
extern std::uintptr_t g_unknownTraitVtable[32];
extern std::uintptr_t g_titleVtable[16];
extern std::uintptr_t g_dynastyVtable[16];
extern std::uintptr_t g_noDynastyVtable[16];
extern std::uintptr_t g_titleRecordClass[16];
extern void* g_titleEmptyCell;
extern void* g_titlePoolCell;
extern unsigned char g_world[0x700];
extern void* g_provinces[kStandInProvinceSlots];
extern unsigned char g_provinceObjects[3][0xD00];
extern void* g_worldCell;
extern bool g_missingWorldPointerCell;
void FillProvinceFixtures();
extern unsigned char g_worldCharacters[kStandInWorldCharacterCount][0x1F0];
extern void* g_worldCharacterVector[kStandInWorldCharacterCount];
extern unsigned char g_worldCharacterGrown[0x1F0];
extern void* g_worldCharacterVectorGrown[kStandInWorldCharacterCount + 1];
extern unsigned char g_nullCharacter[0x1F0];
extern unsigned char g_worldB[0x700];
extern void* g_worldBCharacterVector[3];
void SetWorldDate(std::int64_t day, std::uint32_t tick);
void FillWorldFixtures();
void FillWorldB();
void* __cdecl StandInCharacterById(void* context, void*, char);
void* __cdecl StandInCurrentBodyContext();
void __cdecl StandInScopeClone(void* destination, const void* source, char deep);
void __cdecl StandInScopeSetCharacter(void* context, void* character);
void __cdecl StandInScopeDestroy(void* context);
void __cdecl StandInScopeChainCopy(void* destination, const void* source, int depth);
bool FillTitleFixtures();
unsigned char* StandInTitleRecord(std::uint32_t id);
void PlaceCtitleName(unsigned char* ctitle, const char* bytes, std::size_t length);
void WriteStandInStringAt(void* object, std::size_t offset, const char* name);
void BindStandInCtitle(unsigned char* object, std::uint32_t id);
extern StandInVariable g_variables[kStandInVariableCount];
extern int g_variableCount;
extern int g_variableFindCalls;
extern int g_variableSetCalls;
extern std::string g_variableSought;
extern void* g_variableStore;
extern StandInFlagName g_flagNames[kStandInFlagNameCount];
extern int g_flagNameCount;
extern int g_flagNextId;
extern int g_flagProbeCalls;
extern int g_flagInternCalls;
extern int g_flagSetCalls;
extern int g_flagClearCalls;
extern std::string g_flagSought;
extern std::int32_t g_flagIds[kStandInFlagCapacity];
extern std::int32_t g_flagDates[kStandInFlagCapacity];
extern std::int32_t g_flagIdsB[kStandInFlagCapacity];
extern std::int32_t g_flagDatesB[kStandInFlagCapacity];
extern std::int32_t g_worldFlagIds[kStandInFlagCapacity];
extern std::int32_t g_worldFlagDates[kStandInFlagCapacity];
extern unsigned char g_traitValid;
extern unsigned char g_titleValid;
extern int g_titleCalls;
extern void* g_titleAnswer;
extern int g_primaryTitleCalls;
extern std::string g_knownTrait;
extern void* g_addTraitCharacter;
extern void* g_addTraitTrait;
extern int g_addTraitMode;
extern void* g_eraseTraitCharacter;
extern void* g_eraseTraitTrait;
extern int g_eraseTraitMode;
extern void* g_addWealthCharacter;
extern std::int64_t g_addWealthAmount;
extern int g_addWealthCalls;
extern int g_wealthRemoveCalls;
extern int g_wealthRemoveReason;
extern std::int64_t g_wealthRemoveAmount;
extern void* g_wealthRemoveRecord;
void __cdecl StandInWealthRemove(void* record, int reason, std::int64_t* amount, char);
extern void* g_opinionCharacter;
extern void* g_opinionOther;
extern void* g_opinionRealm;
extern void* g_opinionBreakdown;
extern unsigned int g_opinionFlags;
extern int g_opinionCalls;
extern int g_opinionAnswer;
// The relation writers (AddOpinion/AddFriend/AddRival/AddLover) and their stand-ins.
extern int g_opinionAddCalls;
extern void* g_opinionAddCharacter;
extern void* g_opinionAddOther;
extern void* g_opinionAddType;
extern std::int32_t g_opinionAddExpiry;
extern std::string g_opinionAddOrigin;
extern unsigned int g_opinionAddCount;
extern void* g_opinionTypeObject;
extern void* g_relationManagerObject;
extern std::string g_relationTypeQuery;
extern void* g_relationTypeAnswer;
extern int g_relationTypeFindCalls;
extern int g_addMonthsCalls;
extern std::int32_t g_addMonthsValue;
extern void* g_relationWriteCharacter;
extern void* g_relationWriteOther;
extern int g_addFriendCalls;
extern int g_addRivalCalls;
extern int g_addLoverCalls;
extern int g_betrothCalls;
extern int g_divorceCalls;
extern void* g_divorceCharacters[4];
extern void* g_divorceSpouses[4];
extern void* g_plotToReturn;
extern int g_characterPlotCalls;
extern void* g_revealPlotObject;
extern void* g_revealPlotDiscoverer;
extern int g_revealPlotParam2;
extern int g_revealPlotParam3;
extern int g_revealPlotCalls;
void __cdecl StandInOpinionAdd(void* character, void* other, void* type, std::int32_t* expiry,
                               std::string* origin, unsigned int count);
void* __cdecl StandInRelationTypeFind(void* map, std::string* name);
void __cdecl StandInAddMonths(std::int32_t* date, int months);
void __cdecl StandInAddFriend(void* character, void* other);
void __cdecl StandInAddRival(void* character, void* other);
void __cdecl StandInAddLover(void* character, void* other);
void __cdecl StandInBetroth(void* character, void* other);
void __cdecl StandInDivorce(void* character, void* unused, void* spouse);
void* __cdecl StandInCharacterPlot(void* character);
void __cdecl StandInRevealPlot(void* plot, char param2, char param3, void* discoverer);
// The relation, location and liveness clause bodies.
extern int g_pairFriendCalls;
extern int g_pairRivalCalls;
extern int g_locationProvinceCalls;
extern int g_currentDateCalls;
extern int g_powerfulVassalCalls;
extern unsigned char g_pairFriendAnswer;
extern unsigned char g_pairRivalAnswer;
extern unsigned char g_powerfulVassalAnswer;
extern void* g_locationProvinceCharacter;
extern void* g_locationProvinceAnswer;
extern std::int32_t g_currentDateWord;
extern bool g_currentDateFault;
unsigned char __cdecl StandInPairFriend(void* character, void* other);
unsigned char __cdecl StandInPairRival(void* character, void* other);
void* __cdecl StandInLocationProvince(void* character);
std::int32_t* __cdecl StandInCurrentDate(void* world);
unsigned char __cdecl StandInPowerfulVassal(void* character);
// The engine's in_command test: 0x1401AE040's read over the fixture record.
extern int g_inCommandCalls;
extern void* g_inCommandCharacter;
unsigned char __cdecl StandInInCommand(void* character);
// The society clauses: the pool's id lookup and the two member-list leaves (0x1401524D0,
// 0x140A0B7C0, 0x140A08CD0), over the fixture's own society object.
constexpr std::uint32_t kFixtureSocietyId = 3;
constexpr std::uint32_t kFixtureSocietyToken = 0x2a;
extern unsigned char g_society[0x140];
extern unsigned char g_noSociety[0x140];
extern unsigned char g_societyType[0x400];
extern unsigned char g_societyMember[0x28];
extern int g_societyByIdCalls;
// Counts member-list walks, not leaf calls: StandInSocietyMember delegates to StandInSocietyMemberAt,
// so the plugin's isMember + memberAt pair is two walks.
extern int g_societyMemberWalks;
// The token -> name row the members read: the clause fixture owns that array and clears it, so the
// row is re-set here (FillLiveCharacter and BuildStandInCharacters both call it).
void SetSocietyNameCell();
void* __cdecl StandInSocietyById(void* idPointer);
unsigned char __cdecl StandInSocietyMember(void* society, void* character);
void* __cdecl StandInSocietyMemberAt(void* society, void* character);
// The province culture/religion getters and the two character-scope effect writers
// (0x140930E70, 0x140931360, 0x1401FA4A0, 0x1401F90F0, 0x1404A53C0) over the fixture objects.
extern int g_provinceCultureCalls;
extern void* g_provinceCultureProvince;
void* __cdecl StandInProvinceCulture(void* province);
extern int g_provinceReligionCalls;
extern void* g_provinceReligionProvince;
void* __cdecl StandInProvinceReligion(void* province);
extern int g_setCultureCalls;
extern void* g_setCultureCharacter;
extern void* g_setCultureCulture;
extern int g_setCultureFlag;
void __cdecl StandInCharacterSetCulture(void* character, void* culture, char flag);
extern int g_setReligionCalls;
extern void* g_setReligionCharacter;
extern void* g_setReligionReligion;
extern int g_setReligionFlag1;
extern int g_setReligionFlag2;
void __cdecl StandInCharacterSetReligion(void* character, void* religion, char flag1, char flag2);
extern int g_realmCultureCalls;
extern void* g_realmCultureRealm;
extern void* g_realmCultureCulture;
extern int g_realmCultureRecurse;
void __cdecl StandInRealmCulture(void* realm, void* culture, char recurse);
// The two effect Execute bodies (0x1405B07A0, 0x140592660) over the fixture objects.
extern int g_abdicateBodyCalls;
extern void* g_abdicateBodyEffect;
extern void* g_abdicateBodyContext;
extern void* g_abdicateBodyCharacter;
extern unsigned char g_abdicateBodyOperand;
void __cdecl StandInAbdicateBody(void* effect, void* context);
extern int g_banishBodyCalls;
extern void* g_banishBodyEffect;
extern void* g_banishBodyContext;
extern void* g_banishBodyCharacter;
extern unsigned char g_banishBodyRandomFlag;
extern unsigned char g_banishBodyReverseFlag;
extern int g_banishBodySeedIn;
extern int g_banishBodySeedOut;
void __cdecl StandInBanishBody(void* effect, void* context);
// The lover relation and the record tests.
extern int g_familyPalaceCalls;
extern int g_relationKindCalls;
extern void* g_familyPalaceAnswer;
extern unsigned int g_relationKindAnswer;
void* __cdecl StandInFamilyPalace(void* character);
unsigned int __cdecl StandInRelationKind(void* character, void* other);
unsigned char __cdecl TraitIsValid(void*);
unsigned char __cdecl UnknownTraitIsValid(void*);
unsigned char __cdecl TitleIsValid(void*);
extern int g_dynastyCalls;
unsigned char __cdecl DynastyNotLowborn(void*);
unsigned char __cdecl NoDynastyNotLowborn(void*);
void* __cdecl StandInPrimaryTitle(void*);
extern int g_resolveNamedCalls;
void* __cdecl StandInResolveNamed(void* argument);
void __cdecl StandInTraitInsert(void* character, void* trait, char mode);
void __cdecl StandInTraitErase(void* character, void* trait, char mode);
void __cdecl StandInAddWealth(void* character, std::int64_t* amount);
// The `fertility` effect body's setter (0x1401EF760): writes the base and recomputes the effective slot.
extern int g_fertilitySetCalls;
extern std::int32_t g_fertilitySetValue;
void __cdecl StandInFertilitySet(void* character, std::int32_t* value);
// The `death`, `give_nickname` and province-modifier effect writers.
extern int g_nicknameSetCalls;
extern std::string g_nicknameName;
extern void* g_nicknameTarget;
void __cdecl StandInNicknameSet(void* character, const void* name, void* target,
                                unsigned char flag);
extern int g_provinceAddCalls;
extern void* g_provinceAddTarget;
extern std::string g_provinceAddName;
extern int g_provinceAddDays;
void __cdecl StandInProvinceModifierAdd(void* province, const void* name, int days,
                                        unsigned char hidden);
extern int g_provinceRemoveCalls;
extern void* g_provinceRemoveTarget;
extern std::string g_provinceRemoveName;
void __cdecl StandInProvinceModifierRemove(void* province, const void* name, char flag,
                                           void* extra);
int __cdecl StandInOpinion(void* request);
bool SameName(const char* left, const char* right);
StandInVariable* FindStandInVariable(const char* name);
StandInFlagName* FindStandInFlag(const std::string& key);
void ResetStandInFlags();
void ResetStandInVariables();
void* __cdecl StandInVariableFind(void* store, const char* name);
void __cdecl StandInVariableSet(void* store, const void* nameString, const std::int32_t* value);
int __cdecl StandInFlagProbe(const std::string* key);
int __cdecl StandInFlagIntern(const std::string* key);
StandInFlagVectors ReadStandInFlagVectors(void* store);
void __cdecl StandInFlagSet(void* store, int id);
void __cdecl StandInFlagClear(void* store, int id);
void BuildStandInCharacters();
// The create_character creator's fixtures and its engine writers.
void BuildCreateCharacterFixtures();
extern unsigned char g_createdCharacter[0x1F0];
extern unsigned char g_createdRecord[0xD70];
extern unsigned char g_createdTraitBuffer[4];
extern int g_createCalls;
extern int g_createFemale;
extern int g_createRandomTraits;
extern int g_createAge;
extern void* g_createEmployer;
extern void* g_createDefaultCharacter;
extern void* g_createCulture;
extern void* g_createReligion;
extern void* g_createDynasty;
extern void* g_createFather;
extern void* g_createMother;
extern int g_dynastySetCalls;
extern int g_finaliseCalls;
extern int g_assignNameCalls;
extern int g_dnaMoveCalls;
extern void* g_dynastyRegistryCell;
extern void* g_noDynastyCell;
extern void* g_knownDynastyObject;
extern void* g_noDynastyObject;
void* __cdecl StandInCreateCharacter(void* manager, void* employer, void* culture, void* religion,
                                     unsigned char female, void* dynasty, void* defaultCharacter,
                                     int age, unsigned char reserved9, int* rng,
                                     unsigned char randomTraits, unsigned char reserved12,
                                     void* reserved13, void* race, void* father, void* mother);
void* __cdecl StandInStringAssign(void* target, const void* source, std::size_t length);
void __cdecl StandInDynastySet(void* character, void* dynasty, char refresh);
void __cdecl StandInCharacterFinalise(void* character);
void __cdecl StandInDnaInsert(void* vector, void* position, const void* first, const void* last);
void* __cdecl StandInDnaMove(void* destination, void* source);
void __cdecl StandInDnaVectorFree(void* vector, void* begin, std::size_t bytes);
void FillLiveCharacter();
void FillCollisionCharacter();
void* __cdecl StandInBuildingRegistry();
void* __cdecl StandInLawFind(void*, const void* name);
void RunCharacterAccessorTests();
void RunSessionControlTests();
extern unsigned char g_realmWrapper[0x20];
extern unsigned char g_realm[0x300];
extern unsigned char g_realmWrapperHost[0x20];
extern unsigned char g_realmHost[0x300];
extern unsigned char g_containerTitleA[kStandInCtitleBytes];
extern unsigned char g_containerTitleB[kStandInCtitleBytes];
extern unsigned char g_containerTitleC[kStandInCtitleBytes];
extern unsigned char g_containerTitleD[kStandInCtitleBytes];
extern unsigned char g_containerTitleE[kStandInCtitleBytes];
extern unsigned char g_containerTitleF[kStandInCtitleBytes];
extern unsigned char g_attributeCharacter[0x200];
extern unsigned char g_attributeRecord[0x900];
extern unsigned char g_traitRecord[0x300];
extern unsigned char g_emptyTraitRecord[0x300];
extern unsigned char g_traitRegistry[0x20];
extern unsigned char g_lawObject[0x20];
extern unsigned char g_lawVtable[0x100];
extern void* g_traitVector[1];
extern void* g_attributeTitles[3];
extern void* g_attributeLaw[1];
extern void* g_traitRegistryCells[2];
extern void* g_lawStandIn;
extern std::uint16_t g_attributeTraitIds[1];
unsigned char __cdecl StandInLawValid(void*);
bool StandInVectorReserve(StandInVector& vector, std::size_t capacity);
void StandInVectorPublish(const StandInVector& vector, void* object, std::size_t beginOffset,
                          std::size_t endOffset);
bool StandInVectorPush(StandInVector& vector, void* value, void* object, std::size_t beginOffset,
                       std::size_t endOffset);
void StandInVectorErase(StandInVector& vector, std::size_t index, void* object,
                        std::size_t beginOffset, std::size_t endOffset);
void StandInVectorFree(StandInVector& vector);
std::uint32_t StandInCtitleId(const unsigned char* title);
void FillContainerTitle(unsigned char* title, std::int32_t kind);
void FillAttributeFixtures();
void RunContainerTests();
void RunSetWalkTests();
void* __cdecl StandInContextCharacter(int slot);
extern std::uintptr_t g_triggerVtable[17];
extern std::uintptr_t g_overrideTriggerClassVtable[17];
extern std::uintptr_t g_overrideScriptedTriggerClassVtable[17];
extern std::uintptr_t g_overrideEffectClassVtable[15];
void RunOverrideTests(HMODULE module);
void RunScoreValueTests(HMODULE module);
// Reinstalls the score-value class stand-ins for the managed-host fixture's applied score value.
void InstallManagedHostScoreValueStandIns();
extern std::uintptr_t g_customTooltipVtable[15];
extern std::uintptr_t g_hiddenTooltipVtable[15];
extern std::uintptr_t g_triggerCustomTooltipVtable[17];
// Mirrors ck2net::EffectStatementSpec: one pre-order node of a composed effect body.
struct TestEffectStatementSpec {
    int kind;
    int children;
    void* body;
    void* state;
    const char* textKey;
};
static_assert(sizeof(TestEffectStatementSpec) == 32, "the statement spec is 32 bytes");
void* __cdecl StandInWrapperDtor(void* self, int flags);
extern std::uintptr_t g_effectVtable[15];
extern int g_vtableCalls;
void __cdecl StandInVoid(void*);
unsigned char __cdecl StandInBool();
void* __cdecl StandInDestroy(void* self, int);
extern std::uintptr_t g_ctorTrigger;
extern std::uintptr_t g_ctorEffect;
extern void* g_ctorSelf;
extern void* g_ctorArg0;
extern void* g_ctorArg1;
extern void* g_ctorArg2;
void FillClauseBase(unsigned char* self, std::size_t size);
void FillTriggerValue(unsigned char* self);
void __cdecl StandInCtorTrigger(void* self, void* arg0, void* arg1, void* arg2);
void __cdecl StandInCtorEffect(void* self, void* arg0, void* arg1, void* arg2);
void __cdecl StandInBaseDtor(void* self);
void* __cdecl TestAssignString(void* destination, const void* source, std::size_t length);
extern int g_effectCursor;
extern int g_effectCursorCalls;
extern int g_effectValueCalls;
extern int g_effectParsedChildren;
extern int g_effectParsedChildRuns;
extern int g_effectBaseWalkCalls;
extern void* g_parentEffectVector;
extern int g_effectParentPushed;
extern int g_effectArmSawParentPush;
extern int g_effectArmStamp;
extern std::uintptr_t g_effectChildVtable[15];
extern EffectChildMarker g_effectChildMarker;
void __cdecl TestPushBack(void* vector, void** value);  // the FUN_1400b21e0 stand-in, below
void ApplyArmStamp(void* self);
void __cdecl StandInEffectCursor(void* self, void* /*context*/);
void __cdecl StandInEffectValue(void* self, void* valueToken);
void __cdecl StandInEffectBaseWalker(void* self, void* context);
void __cdecl StandInParsedChild(void*, void*);
void BuildScopeStandIn();
extern std::uintptr_t g_tier2TriggerVtable[17];
extern std::uintptr_t g_tier2EffectVtable[15];
extern std::uintptr_t g_tier2TriggerChildVtable[17];
extern std::uintptr_t g_tier2EffectChildVtable[15];
extern std::uintptr_t g_tier2NestedVtable[15];
extern std::uintptr_t g_tier2SentinelVtable[15];
extern Tier2Character g_tier2CharacterA;
extern Tier2Character g_tier2CharacterB;
extern unsigned char g_tier2Context[0x108];
extern void* g_tier2TriggerChildren[2];
extern void* g_tier2EffectChildren[8];
extern void* g_tier2NestedChildren[2];
extern void* g_tier2TelemetryChildren[5];
extern unsigned char g_tier2TriggerChild[0x80];
extern unsigned char g_tier2EffectLeaf[0x80];
extern unsigned char g_tier2Sentinel[0x80];
extern unsigned char g_tier2NestedBlock[0x80];
extern unsigned char g_tier2NestedLeaf[0x80];
extern unsigned char g_tier2TelemetryWealth[0x80];
extern unsigned char g_tier2TelemetryAge[0x80];
extern unsigned char g_tier2TelemetryUnknown[0x80];
extern unsigned char g_tier2TelemetryDynamic[0x80];
extern unsigned char g_tier2TelemetryOutOfSpace[0x80];
extern std::string g_tier2DynamicName;
extern std::string g_tier2PietyName;
extern std::string g_tier2PrestigeName;
extern std::string g_tier2WealthName;
extern std::string g_tier2AgeName;
extern std::string g_tier2IfName;
extern std::string* g_tier2NameArray[kTokenSpaceMaxId + 1];
extern std::uint32_t g_tier2NameMaxCell;
extern int g_tier2TriggerParses;
extern int g_tier2EffectParses;
extern char g_tier2LastTriggerText[512];
extern char g_tier2LastEffectText[512];
extern int g_tier2TriggerOwnerEvals;
extern int g_tier2EffectWalkerCalls;
extern int g_tier2NestedWalkerCalls;
extern int g_tier2EffectRuns;
extern int g_tier2TriggerChildEvals;
extern int g_tier2TriggerDestroys;
extern int g_tier2EffectDestroys;
extern int g_tier2SetCharCalls;
extern int g_tier2Threshold;
extern bool g_tier2VtableOk;
extern bool g_tier2FaultParse;
extern int g_tier2LinkByteSeen;
extern int g_tier2AbortByteSeen;
void SetTier2Children(unsigned char* object, void** store, int count);
void* __cdecl StandInTier2TriggerDestroy(void* self, int flags);
void* __cdecl StandInTier2EffectDestroy(void* self, int flags);
void FillTier2Base(unsigned char* self, int id);
void* __cdecl StandInTier2TriggerCtor(void* self, int id);
void __cdecl StandInTier2EffectCtor(void* self, void*, void*, void*);
unsigned char __cdecl StandInTier2TriggerChildEval(void* self, void* context);
unsigned char __cdecl StandInTier2TriggerEvaluate(void* self, void* context);
unsigned char __cdecl StandInTier2SentinelEval(void*, void*);
void __cdecl StandInTier2SentinelRun(void*, void*);
void __cdecl StandInTier2ParseTrigger(void* owner);
void __cdecl StandInTier2EffectLeafRun(void* self, void* context);
void WalkTier2Children(void* self, void* context, int& counter);
void __cdecl StandInTier2Walker(void* self, void* context);
void __cdecl StandInTier2NestedWalker(void* self, void* context);
void SetTier2EffectOwnerChildren(void* block, int count);
void __cdecl StandInTier2ParseEffect(void* block);
extern std::uintptr_t g_tier2ScriptedTriggerVtable[18];
extern std::uintptr_t g_tier2ScriptedEffectVtable[16];
extern unsigned char g_tier2ScriptedTrue[0x88];
extern unsigned char g_tier2ScriptedFalse[0x88];
extern unsigned char g_tier2ScriptedEffectDef[0x80];
extern unsigned char g_tier2ScriptedForeign[0x80];
extern unsigned char g_tier2ScriptedFalseChild[0x80];
extern void* g_tier2ScriptedTrueChildren[1];
extern void* g_tier2ScriptedFalseChildren[1];
extern void* g_tier2ScriptedEffectChildren[1];
extern char g_tier2LastScriptedName[128];
extern int g_tier2ScriptedLookups;
extern bool g_tier2FaultScriptedLookup;
extern bool g_tier2FaultScriptedEvaluate;
unsigned char __cdecl StandInMtthEntryTrigger(void* self, void* context);
const char* Tier2MsStringText(const void* text);
extern std::uintptr_t g_tier2TraitVtable[32];
extern unsigned char g_tier2TraitRecord[0x80];
extern unsigned char g_tier2TechRecord[0x478];
extern void* g_tier2TraitRegistryObject;
extern void* g_tier2TraitRegistryCell;
extern unsigned char g_tier2TraitHit;
extern unsigned int g_tier2TechCount;
extern char g_tier2TraitName[64];
extern char g_tier2TechName[64];
void PlaceTier2String(unsigned char* object, std::size_t offset, const char* text);
unsigned char __cdecl StandInTier2TraitFound(void*);
void* __cdecl StandInTier2TraitFind(void*, void* nameString);
unsigned int __cdecl StandInTier2TechCount();
void* __cdecl StandInTier2TechRecord(unsigned int index);
unsigned char __cdecl StandInTier2NameEquals(void* field, const char* text);
void __cdecl StandInTier2Log(int, const char*);
void* __cdecl StandInScriptedTriggerTable();
void* __cdecl StandInScriptedTriggerByName(void*, void* nameString);
void* __cdecl StandInScriptedEffectTable();
void* __cdecl StandInScriptedEffectByName(void*, void* nameString);
void BuildStandInTier2();
void BuildStandInEngine();
extern std::vector<std::string> g_pluginLog;
extern bool g_loggingProvided;
extern bool g_addressLibraryProvided;
extern bool g_missingEngineStringDestroy;
extern int g_engineStringDestroyCalls;
extern bool g_trampolineProvided;
extern bool g_userDirectoryProvided;
extern int g_installedId;
extern int g_creatorInstalledId;
extern int g_effectInstalledId;
extern int g_pumpInstalledId;
extern int g_dailyUpdateInstalledId;
extern void* g_dailyUpdateDetour;
extern int g_dailyUpdateTrampolineCalls;
extern void* g_dailyUpdateTrampolineWorld;
extern int g_dailyTrampolineFlagCount;
extern void* g_sweepMonitorStore;
extern bool g_refuseDailyUpdate;
void __cdecl StandInTrampolineDailyUpdate(void* world);
extern void* g_creatorDetour;
extern void* g_effectDetour;
extern void* g_pumpDetour;
extern void* g_worldCtorDetour;
extern int g_worldCtorInstalledId;
extern int g_worldCtorTrampolineCalls;
extern int g_definedTextEvaluateInstalledId;
extern void* g_definedTextEvaluateDetour;
extern int g_definedTextEvaluateCalls;
extern int g_definedTextTrampolineIndex;
extern void* g_definedTextTrampolineProvider;
extern void* g_definedTextTrampolineContext;
extern std::string g_definedTextTrampolineKey;
void* __cdecl StandInTrampolineDefinedText(void* provider, void* out, void* context);
extern int g_trampolineCalls;
extern int g_effectTrampolineCalls;
extern int g_pumpTrampolineCalls;
void __cdecl PluginLogFn(PluginHandle, std::uint32_t level, const char* format, ...);
int __cdecl StandInTrampolineCreator(void* context, char topLevel, void* arg2, void* arg3);
void __cdecl TestPushBack(void* vector, void** value);
extern int g_engineClauseMarker;
extern bool g_stompEventDlc;
extern void* g_eventUnderConstruction;
void __cdecl StandInTrampolineEffect(void* block, void* context, int id);
unsigned long long __cdecl StandInTrampolinePump(void*, void*, void*);
void __cdecl StandInTrampolineWorldCtor();
void __cdecl StandInWorldCtor();
void __cdecl TestPushBack(void* vector, void** value);
extern std::uintptr_t g_decisionVtable[33];
extern std::uintptr_t g_allowBlockVtable[17];
extern std::uintptr_t g_councilPositionBlockVtable[24];
// defined_text: the entry ctor's stand-in writes this class word at entry+0, which the builder
// compares with the class word the harness hands it.
extern std::uintptr_t g_definedTextEntryVtable[8];
void* __cdecl StandInDefinedTextEntryCtor(void* object);
extern std::uintptr_t g_decisionScoreVtable[24];
extern unsigned char g_decisionManager[0x328];
extern void* g_decisionFamilySentinel[4];
extern void* g_decisionMapItems[16];
extern int g_decisionMapCount;
extern int g_decisionAllocations;
extern int g_decisionFrees;
extern int g_decisionDestroys;
extern int g_decisionCtors;
void* __cdecl TestDecisionAlloc(std::size_t size);
void __cdecl TestDecisionFree(void* block);
void* __cdecl TestDecisionMapInsert(void* map, void* decision);
void __cdecl TestDecisionVectorPush(void* vector, void** value);
void* __cdecl StandInDecisionManager(void*, void*, void*, void*);
const char* MsStringText(const void* text);
extern unsigned char g_buildingStandIn[0x20];
void* __cdecl StandInBuildingFind(void*, const void* name);
void* __cdecl StandInLawFind(void*, const void* name);
void* __cdecl StandInBuildingRegistry();
extern void* g_lastBuildingObject;
extern unsigned char g_buildingClauseClassWord[0x10];
extern unsigned char g_buildingRegistry[0x28];
void* BuildingRegistrySlot();
extern int g_buildingConstructs;
extern int g_buildingPrepares;
extern int g_buildingFinalises;
extern std::vector<std::string> g_buildingNames;
void* __cdecl StandInBuildingCtor(void* self, void* text, unsigned int ordinal,
                                  unsigned int holding);
// The minor-title registry stand-in: the hash at db+0x160 that AttachMinorTitleClauses reads.
// The finder answers the address CK2AL gives id 18147 (0x140A87680), so a wrong id resolves to
// nothing and the attach finds no object.
constexpr std::size_t kStandInMinorTitleSize = 0x4b8;
constexpr std::size_t kStandInMinorTitleObjectCount = 8;
void* MinorTitleStandInSlot();
void ResetMinorTitleStandIn();
void* SeedMinorTitleStandIn(const char* name, unsigned int ordinal, unsigned char voter,
                            unsigned char offmap);
int MinorTitleStandInChildren(void* object, std::size_t slotOffset);
void* __cdecl StandInMinorTitleFind(void* hash, const void* name);
// The real ctor's two identity stores (name at +0x298, the short ordinal at +0x2bc), so a title
// the applier builds is findable and carries the ordinal the applier assigned.
void* __cdecl StandInMinorTitleCtor(void* self, void* text, unsigned int ordinal);
void* __cdecl StandInMinorTitleInsert(void* registry, void* object);
// A job-title definition in the title DB's +0x88 hash, and the give path's two stores.
void* SeedJobTitleStandIn(const char* name, unsigned int ordinal);
void InitJobTitleStandInBlocks(void* object);
void* __cdecl StandInJobTitleCtor(void* self, void* text, unsigned int ordinal);
void __cdecl StandInJobTitleFinaliser(void* object);
extern int g_jobTitleFinaliseCalls;
extern std::vector<std::string> g_jobTitleFinaliseNames;
extern std::vector<std::string> g_jobTitleFinaliseActions;
extern int g_titleHashInsertCalls;
extern void* g_titleHashInsertLastHash;
extern void* g_titleHashInsertLastObject;
void __cdecl StandInGiveMinorTitle(void* character, void* definition, int mode, int flag);
void __cdecl StandInRevokeMinorTitle(void* character, void* definition, int kind);
void* FindMinorTitleStandIn(const char* name);
void* FindJobTitleStandIn(const char* name);
void* JobTitleStandInDatabase();

// The job_action registry stand-in: the 0x28 hash+vector object behind DAT_141665DD8
// (name hash count +0, 0x1ff bucket count +4, buckets +8, vector +0x10/+0x18/+0x20), the
// 0x5c0 definition with its name at +0x10, trigger blocks at +0xb0/+0x110 and embedded
// event_modifier block at +0x188; the ctor, finaliser, insert and finder the applier resolves.
void ResetJobActionStandIn();
void* JobActionStandInSlot();
void* SeedJobActionStandIn(const char* name);
void* FindJobActionStandIn(const char* name);
void* __cdecl StandInJobActionCtor(void* self, void* text, unsigned int ordinal);
void __cdecl StandInJobActionFinaliser(void* object);
void* JobActionStandInVectorAt(int index);
int JobActionStandInVectorCount();
extern int g_jobActionFinaliseCalls;
extern std::vector<std::string> g_jobActionFinaliseEvents;
extern int g_jobActionCtorCalls;

// The council_position shared manager stand-in: the 0x50 manager behind DAT_141665E38 with the
// positions hash/vector at +0 (+0x1ff buckets) and the 0x1b8 definition (name +0x10, display
// string +0x30, icon +0x50 default 1, law-change byte +0x54, pointer clauses +0x58/+0x180,
// 0x90 weighted blocks +0x60/+0xf0); ctor 8232 and the shared name hash insert/find.
void ResetCouncilPositionStandIn();
void* CouncilPositionStandInSlot();
void* SeedCouncilPositionStandIn(const char* name);
void* FindCouncilPositionStandIn(const char* name);
void* __cdecl StandInCouncilPositionCtor(void* self, void* text, unsigned int ordinal);
void* CouncilPositionStandInVectorAt(int index);
int CouncilPositionStandInVectorCount();
extern int g_councilPositionCtorCalls;

void RunCouncilPositionTests(HMODULE module);

// The cb_type content kind stand-in: the 0xb0 manager behind DAT_141665D90 (name hash, main
// vector +0x10, is_permanent vector +0x28, cached pointers +0x40..+0xa8) and the 0xcd8 object
// (name +0x10, 5 trigger clauses, 18 effect clauses, 5 float-factor weighted blocks, scalars
// +0xbb0..+0xcd4); ctor 4361 and the shared hash insert/find.
void ResetCbTypeStandIn();
void* CbTypeStandInSlot();
void* SeedCbTypeStandIn(const char* name);
void* FindCbTypeStandIn(const char* name);
void* __cdecl StandInCbTypeCtor(void* self, void* text, unsigned int param3);
void* CbTypeStandInVectorAt(int index);
int CbTypeStandInVectorCount();
void* CbTypeStandInPermanentAt(int index);
int CbTypeStandInPermanentCount();
void* CbTypeStandInCached(std::size_t offset);
extern int g_cbTypeCtorCalls;

void RunCbTypeTests(HMODULE module);

// The mercenary content kind stand-in: the 0x28 manager behind DAT_141666D38 (name hash, vector
// +0x10) and the 0x80 object (name +0x10, composition counts +0x38..+0x58, num_subunits +0x5c,
// special-troop pointer +0x60, runtime links +0x68..+0x78); ctor 14899, insert 14912, find 8446.
void ResetMercenaryStandIn();
void* MercenaryStandInSlot();
void* SeedMercenaryStandIn(const char* name);
void* __cdecl StandInMercenaryCtor(void* self, void* text, unsigned int param3);
void* MercenaryStandInVectorAt(int index);
int MercenaryStandInVectorCount();
extern int g_mercenaryCtorCalls;

// The special_troops registry stand-in behind DAT_1416674C0 (hash at +0, same 0x28 layout) and
// its sentinel DAT_1416674B8.
void ResetSpecialTroopStandIn();
void* SpecialTroopStandInSlot();
void* SpecialTroopSentinelStandIn();
void* SeedSpecialTroopStandIn(const char* name);

void RunMercenaryTests(HMODULE module);

// The retinue_subunit content kind stand-in: the heap vector behind DAT_141667448 (shape A2,
// begin/end/cap at +0/+8/+0x10), the 0x4e0 objects (name +0x10, types/amounts +0x30..+0x3c,
// special_troops +0x40, modifier block +0x48, potential clause +0x468, costs +0x4c8/+0x4d0/+0x4d8),
// ctor 17095 and the linear-scan finder 17108 (sentinel on a miss).
void ResetRetinueStandIn();
void* RetinueStandInSlot();
void* SeedRetinueStandIn(const char* name);
void* __cdecl StandInRetinueCtor(void* self, void* text, unsigned int ordinal);
void* __cdecl StandInRetinueFind(void* vector, void* nameString);
void* RetinueStandInVectorAt(int index);
int RetinueStandInVectorCount();
extern int g_retinueCtorCalls;
void RunRetinueSubunitTests(HMODULE module);

// wonder/wonder_upgrade content-kind stand-ins: two shape-A3 database objects (0x48 bytes with
// the vector header at +0x30/+0x38/+0x40), 0x280 wonder objects (name +0x10, clauses +0x58/+0x128)
// and 0x970 wonder_upgrade objects (name +0x10, clauses +0x50/+0xb0/+0x110, modifier blocks
// +0x218/+0x5b0), constructors 21629/21752 and the plugin-side linear name scan.
void ResetWonderStandIn();
void* WonderStandInSlot();
void* WonderUpgradeStandInSlot();
void* SeedWonderStandIn(const char* name);
void* SeedWonderUpgradeStandIn(const char* name);
void* __cdecl StandInWonderCtor(void* self, unsigned int ordinal, void* text);
void* __cdecl StandInWonderUpgradeCtor(void* self, unsigned int ordinal, void* text);
void* WonderStandInVectorAt(int index);
int WonderStandInVectorCount();
void* WonderUpgradeStandInVectorAt(int index);
int WonderUpgradeStandInVectorCount();
void* __cdecl StandInTokenListAppend(void* collection, unsigned int count, const void* value);
void* __cdecl StandInUpgradeRefAppend(void* collection, unsigned int count, const void* value);
extern int g_wonderCtorCalls;
extern int g_wonderUpgradeCtorCalls;
void RunWonderTests(HMODULE module);

// trade_route / offmap_power / offmap_policy / offmap_status content-kind stand-ins.
void ResetTradeOffmapStandIn();
void* TradeRouteStandInSlot();
void* OffmapPowerStandInSlot();
void* OffmapPolicyStandInSlot();
void* OffmapStatusStandInSlot();
void* SeedTradeRouteStandIn(const char* name);
void* __cdecl StandInTradeRouteCtor(void* self, void* text, unsigned int ordinal);
void* __cdecl StandInTradeRouteHashInsert(void* hashHeader, void* object);
void* __cdecl StandInTradeRouteFind(void* hashHeader, const void* name);
int TradeRouteStandInVectorCount();
void* TradeRouteStandInVectorAt(int index);
void* SeedOffmapPowerStandIn(const char* name);
void* __cdecl StandInOffmapPowerCtor(void* self, unsigned int token);
void* __cdecl StandInOffmapPowerFind(void* vector, unsigned int token);
void* OffmapPowerStandInSentinelCell();
void* OffmapPowerStandInSentinel();
void* OffmapPowerStandInFindRaw(const char* name);
int OffmapPowerStandInVectorCount();
void* OffmapPowerStandInVectorAt(int index);
void* SeedOffmapPolicyStandIn(const char* name);
void* SeedOffmapStatusStandIn(const char* name);
int OffmapPolicyStandInVectorCount();
void* OffmapPolicyStandInVectorAt(int index);
int OffmapStatusStandInVectorCount();
void* OffmapStatusStandInVectorAt(int index);
void __cdecl StandInIntTokenGrow(void* header, std::size_t count);
extern int g_tradeRouteCtorCalls;
extern int g_offmapPowerCtorCalls;
void RunTradeRouteOffmapTests(HMODULE module);

// artifact / bloodline content-kind stand-ins.
void ResetArtifactBloodlineStandIn();
void* ArtifactStandInSlot();
void* BloodlineStandInSlot();
void* SeedArtifactStandIn(const char* name);
void* SeedBloodlineStandIn(const char* name);
int ArtifactStandInVectorCount();
void* ArtifactStandInVectorAt(int index);
int BloodlineStandInVectorCount();
void* BloodlineStandInVectorAt(int index);
void RunArtifactBloodlineTests(HMODULE module);

// objective / execution_method content-kind stand-ins.
void ResetObjectiveStandIn();
void* ObjectiveStandInSlot();
void* ObjectiveStandInManager();
void* __cdecl StandInObjectiveCtor(void* self, void* text, unsigned int ordinal);
void* SeedObjectiveStandIn(const char* name, std::size_t pairOffset);
int ObjectiveStandInCount(std::size_t pairOffset);
void* ObjectiveStandInAt(std::size_t pairOffset, int index);
void ResetExecutionMethodStandIn();
void* ExecutionMethodStandInRegistry();
void* __cdecl StandInExecutionMethodCtor(void* self);
void* SeedExecutionMethodStandIn();
int ExecutionMethodStandInCount();
void* ExecutionMethodStandInAt(int index);
extern int g_executionMethodCtorCalls;
void RunObjectiveExecutionTests(HMODULE module);
void* CouncilVotingStandInSlot();
void* SeedCouncilVotingStandIn(const char* name);
void* FindCouncilVotingStandIn(const char* name);
int CouncilVotingStandInVectorCount();
void* CouncilVotingStandInVectorAt(int index);
void RunCouncilVotingTests(HMODULE module);

// religion_feature two-level registry stand-ins.
void ResetReligionFeatureStandIn();
void* ReligionFeatureDbSlot();
void* ReligionFeatureDb();
void* SeedReligionFeatureGroupStandIn(const char* name);
void* SeedReligionFeatureChildStandIn(void* group, const char* name);
void* __cdecl StandInReligionFeatureChildCtor(void* self, std::uint32_t token);
void* __cdecl StandInReligionFeatureGroupCtor(void* self, std::uint32_t token);
void* __cdecl StandInReligionFeatureFind(void* db, std::uint32_t token);
int ReligionFeatureGroupChildCount(void* group);
void* ReligionFeatureGroupChildAt(void* group, int index);
void RunReligionFeatureTests(HMODULE module);

// The holding_type modify-only stand-in: the fixed 9-slot pointer array behind DAT_1416674A0
// and the nine 0x78 objects (class 0x18E, trigger clause at +0x10, slot index at +0x70).
void ResetHoldingTypeStandIn();
void* HoldingTypeStandInSlot();
void* HoldingTypeStandInObject(int slot);
void RunHoldingTypeTests(HMODULE module);

// The government content kind: 0x1978 object on the shared decision manager +0x240/+0x250; the
// ctor FUN_1407AE330 with five section flags; 0x196c..0x1971 bit-packed flags; three embedded
// modifier blocks at +0xc88/+0x10a8/+0x14c8; holding/tier/string lists at +0x940..+0xc70.
void ResetGovernmentStandIn();
void* SeedGovernmentStandIn(const char* name, int section);
void* __cdecl StandInGovernmentCtor(void* self, void* text, unsigned char feudal,
                                    unsigned char republic, unsigned char theocracy,
                                    unsigned char tribal, unsigned char nomadic);
void* GovernmentManagerVectorAt(int offset, int index);
int GovernmentManagerVectorCount(int offset);
int __cdecl StandInHoldingIndexMap(int token);
int __cdecl StandInTierMap(int token);
extern int g_governmentCtorCalls;
extern int g_governmentLastFlags;
void RunGovernmentTests(HMODULE module);

// The trait content kind's registry stand-in: the 0x258-byte DB with the 18 category vectors,
// 19 cached pointers and name hash; the 0xfb0 objects with the script name at +0x368 and id at
// +0xe8c; the ctor, hash insert, name finder and object finaliser the applier resolves.
void ResetTraitStandIn();
void* TraitStandInSlot();
void* TraitStandInDatabase();
void* SeedTraitStandIn(const char* name, unsigned int ordinal);
void* FindTraitStandIn(const char* name);
void* __cdecl StandInTraitCtor(void* self, void* text, unsigned int ordinal);
void* __cdecl StandInTraitHashInsert(void* hashHeader, void* object);
void* __cdecl StandInTraitFind(void* database, void* nameString);
void __cdecl StandInTraitFinaliser(void* object);
void InitTraitStandInObject(void* object, const char* name, unsigned int ordinal);
void* TraitStandInVectorAt(std::size_t vectorOffset, int index);
int TraitStandInVectorCount(std::size_t vectorOffset);
extern int g_traitHashInsertCalls;
extern void* g_traitHashInsertLastHash;
extern void* g_traitHashInsertLastObject;
extern int g_traitFinaliseCalls;
extern std::vector<std::string> g_traitFinaliseNames;
extern std::vector<std::string> g_traitFinaliseOpposites;

void RunTraitTests(HMODULE module);

// The culture/culture_group content kinds: registry DB stand-in, group ctor/finder, culture
// ctor/hash insert/finder, alias map, name-list vector pushes and the embedded block namer.
void ResetCultureStandIn();
void* CultureStandInSlot();
void* SeedCultureGroupStandIn(const char* name);
void* SeedCultureStandIn(const char* name);
void* FindCultureGroupStandIn(const char* name);
void* FindCultureStandIn(const char* name);
void* __cdecl StandInCultureContentGroupCtor(void* self, void* text, unsigned int ordinal);
void* __cdecl StandInCultureContentCtor(void* self, void* parent, void* text);
void* __cdecl StandInCultureContentGroupFind(void* database, void* nameString);
void* __cdecl StandInCultureContentFind(void* database, void* nameString);
void* __cdecl StandInCultureContentHashInsert(void* database, void* object);
void __cdecl StandInCultureContentAliasMap(void* database, void* primary, void* alternate);
void __cdecl StandInCultureContentStringVectorPush(void* vector, void* stringPointer);
void __cdecl StandInCultureContentIntVectorPush(void* vector, int* value);
void __cdecl StandInCultureContentBlockName(void* block, const char* name);
void* StandInCultureContentGraphicalManager();
void* __cdecl StandInCultureContentGraphicalLookup(void* manager, void* nameString);
extern int g_cultureCtorCalls;
extern int g_cultureGroupCtorCalls;
extern std::vector<std::pair<std::string, std::string>> g_cultureAliasCalls;
extern std::string g_cultureBlockName;
extern bool g_cultureContentMode;
void RunCultureTests(HMODULE module);

// The religion/religion_group content kinds: the religion DB stand-in (groups +0x10, religions
// +0x28, order list +0x58, next ordinal +0x70), the source 0x1a50 object and the DB-visible
// 0x1aa0 clone FUN_140991270 registers.
void ResetReligionStandIn();
void* ReligionStandInSlot();
void* SeedReligionGroupStandIn(const char* name);
void* SeedReligionStandIn(const char* name);
void* FindReligionGroupStandIn(const char* name);
void* FindReligionStandIn(const char* name);
void* ReligionSourceForClone(void* clone);
void* ReligionCloneForSource(void* source);
void* __cdecl StandInReligionContentGroupCtor(void* self, void* text, unsigned int ordinal);
void* __cdecl StandInReligionContentCtor(void* self, void* parent, void* text);
void* __cdecl StandInReligionContentGroupFind(void* database, void* nameString);
void* __cdecl StandInReligionContentFind(void* database, void* nameString);
void __cdecl StandInReligionContentClone(void* database, void* source);
void __cdecl StandInReligionContentLinker(void* clone);
void __cdecl StandInReligionContentFinaliser(void* clone);
extern int g_religionCtorCalls;
extern int g_religionGroupCtorCalls;
extern int g_religionCloneCalls;
extern int g_religionLinkerCalls;
extern int g_religionFinaliserCalls;
extern bool g_religionContentMode;
void RunReligionTests(HMODULE module);

// The succession_voting token-keyed registry stand-in: vector at +0x00/+0x08/+0x10, count +0x18,
// bucket count 0x1ff at +0x1c and bucket pointers at +0x20; the object ctor lays out the 0x248
// definition and finder FUN_140a2e3a0 walks buckets comparing the u32 token id at +0x10.
void ResetSuccessionVotingStandIn();
void* SuccessionVotingRegistry();
void* SuccessionVotingCell();
void* SeedSuccessionVotingStandIn(const char* name);
void* FindSuccessionVotingStandIn(const char* name);
void* __cdecl StandInSuccessionVotingCtor(void* self, unsigned int id);
void* __cdecl StandInSuccessionVotingStanceCtor(void* self, void* nameText);
unsigned char __cdecl StandInSuccessionVotingStanceDestroy(void* self, int flags);
void* __cdecl StandInSuccessionVotingFind(void* registry, unsigned int id);
int SuccessionVotingStanceDestroys();
extern int g_successionVotingStanceCtors;
void* SeedSuccessionVotingSharedEntry(void* object, std::size_t blockOffset);
int SuccessionVotingSharedClauseDestroys();
int SuccessionVotingSharedChildDestroys();
void* SuccessionVotingSharedVtable();
int SuccessionVotingClauseChildCount(void* clause);
void* SeedScoreBlockSharedBaseTrigger(void* object, std::size_t blockOffset);
int ScoreBlockSharedBaseTriggerDestroys();
void* ScoreBlockSharedBaseTriggerVtable();

// The law/law_group manager stand-in: the 0x328 decision manager behind the pointer cell, with
// the law pair at +0x218, the group pair at +0x268, the council list at +0x290, the cached law
// slots at +0x2c0..+0x318 and the default law group at DAT_141665E70.
void* LawManagerSlot();
void* LawManagerBase();
void* LawDefaultGroupCell();
void* LawDefaultGroupObject();
void ResetLawStandIn();
void* SeedLawGroupStandIn(const char* name);
void* SeedLawStandIn(const char* name, int section);
void* LawManagerVectorAt(std::size_t offset, int index);
int LawManagerVectorCount(std::size_t offset);
void* __cdecl StandInLawGroupCtor(void* self, void* text);
void* __cdecl StandInLawGroupInsert(void* registry, void* object);
void* __cdecl StandInLawGroupFind(void* hash, void* name);
void __cdecl StandInLawAttachDefault(void* law, void* group);
void __cdecl StandInLawAttachParent(void* manager, void* law, void* nameString);

// The opinion-modifier registry stand-in: the 0x290 opinion manager's name hash and vector at
// +0x240. The ctor writes the name std::string at +0x10 and the loader ordinal at +0x50; the
// key handler's opinion value is the int at +0x54 (0x1408B1130#L31-L33).
constexpr std::size_t kStandInOpinionModifierSize = 0x70;
constexpr std::size_t kStandInOpinionModifierCount = 64;
void* OpinionModifierStandInSlot();
void ResetOpinionModifierStandIn();
void* SeedOpinionModifierStandIn(const char* name, unsigned int ordinal, int opinion);
void* FindOpinionModifierStandIn(const char* name);
void* __cdecl StandInOpinionModifierCtor(void* self, void* text, unsigned int ordinal);
void* __cdecl StandInOpinionModifierInsert(void* registry, void* object);
void* __cdecl StandInOpinionModifierFind(void* hash, const void* name);
int OpinionModifierStandInInserts();
// The religion-modifier registry stand-in: the same 0x290 opinion manager, second hash+vector
// at +0x268 (relative offsets count 0, bucket 4, buckets 8, vector 16/24/32).
void ResetReligionModifierStandIn();
void* SeedReligionModifierStandIn(const char* name, unsigned int ordinal, int opinion);
void* FindReligionModifierStandIn(const char* name);
int ReligionModifierStandInInserts();

// The event-modifier registry stand-in: the 0xc78 manager behind DAT_1417726D8, its name hash and
// vector at +0, and the 0x420 definition entry the loader builds (name +0x368, icon +0x340, the
// shared modifier block at +0 with slots at +0x28+4*slot and has-value +0x391).
constexpr std::size_t kStandInEventModifierObjectSize = 0x420;
constexpr std::size_t kStandInEventModifierObjectCount = 64;
void* EventModifierStandInSlot();
void ResetEventModifierStandIn();
void* FindEventModifierStandIn(const char* name);
void* __cdecl StandInEventModifierDefinitionCtor(void* self, void* text, unsigned int ordinal);
void* __cdecl StandInEventModifierDefinitionInsert(void* registry, void* object);
int EventModifierStandInInserts();

// The plot manager's +0x28 map and the definition StandInLawFind answers for a plot name.
void* __cdecl StandInPlotManager();
void SetPlotDefinitionStandIn(const char* name, void* definition);
void __cdecl StandInBuildingPrepare(void* self);
void __cdecl StandInBuildingFinalise(void* self);
void* __cdecl StandInBuildingFind(void*, const void* name);
extern int g_eventModifierConstructs;
extern void* g_lastEventModifierObject;
void* __cdecl StandInEventModifierCtor(void* self, void* text, unsigned int ordinal);
extern const ck2net::Ck2NetKindDesc g_standInEventModifierKind;
extern int g_buildingPotentialCalls;
extern int g_buildingTriggerCalls;
extern void* g_buildingPotentialScope;
extern void* g_buildingTriggerScope;
extern void* g_buildingScopeFrom;
extern void* g_buildingScopeFromfrom;
extern int g_buildingScopeFromfromKind;
extern int g_buildingPotentialAnswer;
extern int g_buildingTriggerAnswer;
extern void* (__cdecl* g_seamFrom)(int, void*);
extern int (__cdecl* g_seamScopeLink)(void*, const char*, void**, int*);
extern int (*g_seamProvinceTech)(int, const char*);
extern int g_buildingCapitalHoldingKind;
extern void* g_buildingCapitalHolding;
extern int g_buildingProvinceTech;
extern bool g_provinceTechMode;
// Builds the province record, its +0x110 level array and the one technology record whose name is
// TECH_CONSTRUCTION, and points the world cell at it until the caller restores the old cell.
void BuildProvinceTechStandIn();
unsigned char __cdecl TestBuildingPotentialBody(void* scope, void*, void* /*state*/);
unsigned char __cdecl TestBuildingTriggerBody(void* scope, void*, void* /*state*/);
extern unsigned char g_religionRegistry[0x40];
extern unsigned char g_religionCatholic[0x300];
extern unsigned char g_religionOrthodox[0x300];
extern unsigned char g_religionSunni[0x300];
extern unsigned char g_religionGroupChristian[0x80];
extern unsigned char g_religionGroupMuslim[0x80];
extern unsigned char g_religionVtable[0x100];
extern unsigned char g_religionInvalidSecret[0x300];
extern unsigned char g_religionInvalidVtable[0x100];
extern void* g_religionVector[8];
extern void* g_religionGroupVector[2];
unsigned char __cdecl StandInReligionValid(void*);
unsigned char __cdecl StandInReligionInvalid(void*);
void* __cdecl StandInReligionRegistry(void*, void*, void*, void*);
void* __cdecl StandInReligionFind(void*, const void* name);
void* __cdecl StandInReligionGroupFind(void*, const void* name);
void PlaceReligionName(unsigned char* object, std::size_t offset, const char* name);
void FillReligionFixtures();
void FillHeresyFixtures();
// `has_dlc` and `has_game_rule`: the DLC list test, the token table and the rule manager.
extern int g_dlcPresentCalls;
extern std::string g_dlcPresentName;
extern int g_dlcPresentAnswer;
// When non-empty, StandInDlcPresent answers membership here (the DLC list route asks per row).
extern std::vector<std::string> g_dlcActiveNames;
unsigned char __cdecl StandInDlcPresent(const void* name);
extern int g_tokenIdCalls;
extern std::string g_tokenIdName;
// The fresh id an unknown name gets: the real table interns (0x140C37D50#L64-L161), it does not refuse.
extern int g_nextFreshTokenId;
int __cdecl StandInTokenId(const void* text);
extern int g_tokenProbeCalls;
extern int g_tokenProbeMisses;
int __cdecl StandInTokenProbe(const void* map, const char* word);
extern unsigned char g_tokenNameMapStandIn[0x10];
extern int g_gameRuleSelectedCalls;
extern int g_gameRuleSelectedRule;
extern int g_gameRuleSelectedAnswer;
extern void* g_gameRuleSelectedManager;
int __cdecl StandInGameRuleSelected(void* manager, int rule);

// The game-rule DB stand-in: the record vector at +0x10 (0x90 stride), the identity u32 vector at
// +0x28, and the records' option vectors (0x60 stride). The loader's tail and the ctor are stand-ins
// too, so the real applier can register a rule into it and `has_game_rule` can read it back.
void* GameRuleDbSlot();
void* GameRuleClassWord();
void ResetGameRuleStandIn();
void* __cdecl StandInGameRuleCtor(void* self, unsigned int id);
void* __cdecl StandInGameRuleFind(void* db, unsigned int id, char participate);
void __cdecl StandInGameRuleValueGrow(void* header);
void __cdecl StandInGameRuleOptionGrow(void* header);
void __cdecl StandInGameRuleIdGrow(void* header, std::size_t count);
void __cdecl StandInGameRuleFinalise(void* db);
int ReadGameRuleSelectedOption(void* manager, int rule);

// The nickname DB stand-in: the 0x38-byte object on DAT_141667350, its definition vector at +0x10
// and its name hash at +0x28, plus the 0x148-byte definition ctor, so the real applier can register
// a nickname into it and the plugin's own finder can read it back by name.
void* NicknameDbSlot();
void ResetNicknameStandIn();
void* __cdecl StandInNicknameCtor(void* self, const void* text);
void* SeedNicknameStandIn(const char* name);
int NicknameCtorCalls();
std::size_t NicknameVectorCount();
void ResetContentStringListStandIn();
void __cdecl StandInContentStringListGrow(void* header, std::size_t count);
extern bool g_gameRuleSelectedFromDb;
extern int g_gameRuleCtorCalls;
extern int g_gameRuleValueGrows;
extern unsigned char g_cultureRegistry[0x40];
extern unsigned char g_cultureGreek[0x200];
extern unsigned char g_cultureNorse[0x200];
extern unsigned char g_cultureNoCulture[0x200];
extern unsigned char g_cultureVtable[0x100];
unsigned char __cdecl StandInCultureValid(void*);
void* __cdecl StandInCultureRegistry(void*, void*, void*, void*);
void* __cdecl StandInCultureFind(void*, const void* name);
void FillCultureFixtures();
extern unsigned char g_titlePool[0x40];
extern unsigned char* g_titleBlocks;
extern unsigned char* g_titleCtitles;
extern StandInTitleEntry* g_titleEntries;
extern unsigned char g_emptyTitle[kStandInCtitleBytes];
extern void* g_titleBlockPointers[kStandInTitleBlocks];
extern bool g_missingTitleCells;
extern bool g_missingEmptyTitleCell;
unsigned char* StandInTitleRecord(std::uint32_t id);
void PlaceCtitleName(unsigned char* ctitle, const char* bytes, std::size_t length);
void WriteStandInStringAt(void* object, std::size_t offset, const char* name);
void BindStandInCtitle(unsigned char* object, std::uint32_t id);
bool FillTitleFixtures();
unsigned char __cdecl StandInEvaluateChildrenAnd(void* self, void* context);
extern int g_eventPreTriggerCtors;
extern int g_optionTriggerWordMode;
void* __cdecl StandInPreTriggerCtor(void* self);
void DestroyBlockChildren(unsigned char* block);
void* __cdecl StandInDecisionDestroy(void* self, int flags);
void* __cdecl StandInDecisionCtor(void* self, void* name, unsigned char, unsigned char,
                                  unsigned char, unsigned char, unsigned char, unsigned char,
                                  unsigned char, unsigned char, unsigned char, unsigned char,
                                  unsigned char, unsigned char, unsigned char);
void BuildStandInDecisionEngine();
int DecisionVectorCount();
void* DecisionVectorAt(int index);
int DecisionSectionCount(std::size_t pairOffset);
void* DecisionSectionAt(std::size_t pairOffset, int index);
void* SeedParsedDecision(std::size_t pairOffset, const char* name, int flagIndex);
std::int32_t __cdecl StandInDecisionTargetFilter(std::int32_t token);
extern int g_decisionFilterCalls;
extern int g_decisionFilterToken;
void* DecisionMapFind(const char* name);
int DecisionBlockChildren(void* decision, std::size_t blockOffset);
extern std::uintptr_t g_eventVtableStandIn[8];
extern std::uintptr_t g_eventOptionVtableStandIn[6];
extern std::uintptr_t g_eventTextVtableStandIn[6];
extern std::uintptr_t g_eventPickerVtableStandIn[6];
extern unsigned char g_eventManagerStorage[0x100];
extern int g_eventCtors;
extern int g_eventRegisters;
extern int g_eventDestroys;
extern int g_eventFrees;
extern int g_eventOptionCtors;
extern int g_eventOptionDestroys;
extern int g_eventTextCtors;
extern int g_eventTextDestroys;
extern int g_eventPickerCtors;
extern int g_eventPickerDestroys;
extern int g_eventNamespaceInserts;
extern int g_eventFireCalls;
extern int g_immediateRuns;
extern int g_immediateRanBeforeOptions;
extern int g_optionEffectRunsOnFire;
extern int g_runOptionEffectsOnFire;
extern bool g_eventRefuseRegister;
extern void* g_firedEvent;
extern void* g_firedContext;
extern void* g_firedScope;
// The chain slots the fire handed the arm, read while the carry is alive (0x1406CE130#L113).
extern void* g_firedRoot;
extern void* g_firedFrom;
extern void* g_firedPrev;
extern void* g_firedRootCharacter;
extern void* g_firedFromCharacter;
extern void* g_firedPrevCharacter;
extern void* g_firedContextTable;
extern void* g_firedFromTable;
extern int g_firedId;
extern int g_testEventCounter;
extern int (*g_reentrantFire)(const char*, void*);
unsigned char __cdecl StandInEventDestroy(void* self, int flags);
unsigned char __cdecl StandInOptionDestroy(void* self, int flags);
void* __cdecl StandInEventCtor(void* self);
unsigned char __cdecl StandInEventRegister(void* self, void* pair, int);
void FreeVectorArray(void* vector);
unsigned char __cdecl StandInEventDestroy(void* self, int flags);
void* __cdecl StandInOptionCtor(void* self, void*, void*, void*);
unsigned char __cdecl StandInOptionDestroy(void* self, int flags);
void* __cdecl StandInTextCtor(void* self, void*, void*, void*);
unsigned char __cdecl StandInTextDestroy(void* self, int flags);
void* __cdecl StandInPickerCtor(void* self, void* key);
unsigned char __cdecl StandInPickerDestroy(void* self, int flags);
void* __cdecl StandInEventManager(void*, void*, void*, void*);
void* __cdecl TestNamespaceFind(void* manager, void* name);
void __cdecl TestNamespaceInsert(void*, void*);
void* __cdecl StandInEventLookup(void* manager, int id);
void* __cdecl StandInEventCopyOver(void* survivor, void* source);
extern int g_scheduledCalls;
extern void* g_scheduledCharacter;
extern void* g_scheduledEvent;
extern void* g_scheduledContext;
extern int g_scheduledDays;
void __cdecl StandInEventSchedule(void* character, void* event, void* context, int days);
void __cdecl StandInEventFire(void* /*manager*/, void* event, void* context, char runImmediate,
                              void* humanRecord, char, unsigned char);
extern std::uintptr_t g_mtthEntryVtable[24];
extern std::uintptr_t g_scoreValueEntryVtables[6][24];
unsigned char __cdecl StandInMtthEntryDestroy(void* self, int flags);
void __cdecl StandInMtthEntryApply(void* self, int* value, unsigned char* keepGoing, void*);
void BuildStandInEventEngine();
int EventVectorCount();
void* EventVectorAt(int index);
int NamespaceVectorCount();
std::string NamespaceNameForId(int id, int& picked);
int BucketCount(std::size_t offset);
void* BucketAt(std::size_t offset, int index);
extern int g_eventIndexBuildCalls;
extern int g_testEventAvailable;
unsigned char __cdecl StandInEventAvailable(void*);
extern int g_testCourtiersMtthEvents;
void __cdecl StandInEventIndexBuild(void* manager);
extern int g_mtthEntryTriggerCalls;
extern int g_mtthEntryApplyCalls;
unsigned char __cdecl StandInMtthEntryDestroy(void* self, int flags);
unsigned char __cdecl StandInMtthEntryTrigger(void* self, void* context);
void __cdecl StandInMtthEntryApply(void* self, int* value, unsigned char* keepGoing, void*);
int __cdecl StandInMtthEvaluate(void* base, void* context, int roll);
bool BuildRealMtthEvaluator(void** evaluate, std::uintptr_t* trigger, std::uintptr_t* apply,
                            std::string& reason);
int VectorCountAt(void* base, std::size_t offset);
bool __cdecl StubInstallById(PluginHandle, std::uint64_t id, void* detour,
                             ck2se::HookHandle* out);
bool __cdecl StubUninstall(PluginHandle, const ck2se::HookHandle*);
bool __cdecl StubInstallByAddress(PluginHandle, void*, void*, ck2se::HookHandle*);
extern unsigned char g_scopeLive[kScopeContextBytes];
extern int g_scopeMarker;
extern unsigned char g_scopeNullCharacter[0x1F0];
extern int g_scopeScopeCharacter;
extern int g_scopeTargetCharacter;
extern int g_scopeTargetTitle;
extern int g_scopeTargetObject;
extern void* g_scopeVtable[17];
void* __cdecl StandInCurrentBodyContext();
extern int g_scopeClones;
extern int g_scopeDestroys;
extern int g_scopeChainCopies;
extern int g_scopeResolves;
extern int g_tier2Clones;
extern int g_scopeUnexpectedIds;
extern int g_scopeLastValueId;
extern int g_scopeLastAllow;
extern void* g_scopeLastInputCharacter;
extern int g_scopeLastInputResultByte;
extern int g_scopeFakeKindToken;
extern bool g_scopeFaultClone;
extern bool g_scopeFaultResolve;
extern bool g_scopeFaultChainCopy;
extern StandInTarget g_standInTargets[kStandInTargetCount];
extern int g_standInTargetCount;
extern int g_eventTargetSaves;
extern int g_eventTargetResolves;
extern int g_eventTargetLastIndex;
extern void* g_eventTargetLastScope;
extern void* g_eventTargetLastContext;
extern void* g_eventTargetLastCharacter;
extern void* g_eventTargetLastTitle;
extern std::uint32_t g_eventTargetLastMarker;
extern std::uint32_t g_eventTargetLastProvince;
extern int g_eventTargetArmCalls;
extern unsigned char g_eventTargetCharacter[0x1F0];
extern unsigned char g_eventTargetDeadCharacter[0x1F0];
extern unsigned char g_eventTargetCourtier[0x1F0];
void ResetStandInTargets();
void __cdecl StandInEventTargetSave(void* context, int nameIndex, void* scope, int /*reserved*/);
void __cdecl StandInScopeClear(void* self);
void __cdecl StandInScopeSetCharacter(void* context, void* character);
void __cdecl StandInScopeClone(void* destination, const void* source, char deep);
void __cdecl StandInScopeDestroy(void* /*context*/);
void __cdecl StandInScopeResolve(void* value, const void* in, void* out, char allow);
void BuildScopeStandIn();
extern bool g_missingCharacterIds;
extern bool g_missingCharacterEntryPoints;
extern bool g_missingArtifactIds;
extern bool g_missingWorldCtor;
extern bool g_missingByIdContext;
extern bool g_missingVariableResolver;
extern bool g_missingDailyUpdate;
extern bool g_missingDecisionCtor;
extern bool g_missingEventCtor;
extern bool g_missingTier2Parse;
extern bool g_missingScriptedRows;
extern bool g_missingConsoleExecute;
extern int g_witnessResolutions;
std::uintptr_t __cdecl StubLookup(std::uint64_t id);
void* __cdecl StandInConsoleExecute(void* table, void* result, void* commandContext,
                                    void* humanRecord, const void* args, char runDirect);
void* __cdecl StandInConsoleRecordLocal(void* world);
extern int g_consoleRecordCalls;
extern void* g_consoleRecordWorld;
extern void* g_consoleRecordAnswer;
void __cdecl StandInStringFree(void* text, void* buffer, std::size_t size);
extern Ck2seLoggingInterface g_loggingInterface;
extern Ck2seTrampolineInterface g_trampolineInterface;
extern Ck2seAddressLibraryInterface g_addressLibraryInterface;
extern Ck2seUserDirectoryInterface g_userDirectoryInterface;
extern Ck2seInterface g_interface;
extern PluginHandle g_pluginHandle;
void StubAddOverrideClass(std::uint64_t id, void* vtable);
void StubClearOverrideClasses();
void* StubQueryInterface(std::uint32_t id);
std::uint32_t StubGetUserDirectory(char* buffer, std::uint32_t capacity);
std::uint32_t StubGetActiveUserDirectory(char* buffer, std::uint32_t capacity);
extern std::string g_stubActiveUserDirectory;
PluginHandle StubGetPluginHandle();
bool PluginLogged(const char* needle);
void RunTitleTests(HMODULE module, bool (*load)(const Ck2seInterface*));
void RunCharacterWiringTests(HMODULE module, bool (*load)(const Ck2seInterface*));
void RunTimedFlagTests(HMODULE module);
void RunArtifactRuntimeTests();
void ReportBaseCheck(const char* what, int ok);
void RunBaseWiringTests(HMODULE module, bool (*load)(const Ck2seInterface*));
void RunManifestTests(HMODULE module);
void RunModifierWiringTests(HMODULE module, bool (*load)(const Ck2seInterface*));
void RunPluginLoadTests(const wchar_t* pluginPath, HMODULE& module);
void RunGameThreadDispatchTests(HMODULE module);
void RunSaveBridgeTests(HMODULE module);
void RunScreenshotTests();
void RunImageDecoderTests();
void RunSpritePipelineTests();
void RunSpriteTests(HMODULE module);
// Child-process mode: load the test-seams plugin, start the sprite worker and exit normally
// without SpriteShutdown; the exit code proves a live worker does not fastfail at DLL detach.
int RunSpriteExitProbe(const wchar_t* pluginPath);
void RunSpriteExitCheck(const wchar_t* pluginPath);
void RunActiveEventTests();
void RunActiveEventTooltipTests();
void RunDecisionTooltipTests();
void RunModifierWiringTests(HMODULE module, bool (*load)(const Ck2seInterface*));
void RunScopeLinkTests(HMODULE module);
void RunEventTargetTests(HMODULE module);
extern unsigned char g_effectBlock[0x60];
extern void* g_effectBlockChildren[4];
void ResetEffectBlock();
int EffectBlockChildren();
int ClauseChildren(void* clause);
int WalkEffectBlock(void* context);
void DestroyEffectChildren();
extern ClrProbeRecord g_clrProbe[kClrProbeMax];
extern int g_clrProbeCount;
bool ClrProbeReadU32(const void* address, std::uint32_t& out);
void ClrProbeCapture(const EXCEPTION_RECORD* record, ClrProbeRecord& out);
LONG CALLBACK ClrFirstChanceProbe(EXCEPTION_POINTERS* info);
__declspec(noinline) int ProbePlainFault();
extern volatile int g_clrTargetCalls;
extern volatile int g_clrDetourCalls;
extern volatile int g_clrAfterFault;
extern volatile int g_clrEvaluateAnswer;
extern void* g_clrClause;
extern void* g_clrContext;
extern unsigned char (*g_clrEvaluate)(void*, void*);
extern char g_clrLoaderFolder[MAX_PATH * 4];
extern int (*g_clrConfigureList)(const char*, int);
extern int g_clrLoaderAnswer;
extern ck2se::HookHandle g_clrHook;
extern int g_clrFaultReports;
extern DWORD g_clrFaultCode;
extern int g_clrFaultContinued;
void ClrFaultReporter(void* /*context*/, const ck2se::HookFaultDetails& fault,
                      bool chain_continues) noexcept;
__declspec(noinline) int ClrProbeTarget(int x);
__declspec(noinline) int ClrProbeDetour(int x);
void RunManagedHostTests(HMODULE module, const wchar_t* pluginDirectory, const wchar_t* goodNet,
                         const wchar_t* badNet);
void RunTier2Tests(HMODULE module);
ck2net::Ck2NetFieldDesc ContentFieldNamed(const ck2net::Ck2NetKindDesc& kind,
                                          const char* script);
void RunContentSelfCheckTests();
void RunContentTests();
void RunContentRegistryGuardTests(HMODULE module);
void RunContentManifestTests(HMODULE module);
void RunContentOverrideTests(HMODULE module);
void RunDefinedTextTests(HMODULE module);
void RunMinorTitleTests(HMODULE module);
void RunJobTitleTests(HMODULE module);
void RunJobActionTests(HMODULE module);
void RunLawTests(HMODULE module);
void RunSuccessionVotingTests(HMODULE module);
void RunOpinionModifierTests(HMODULE module);
void RunReligionModifierTests(HMODULE module);
void RunEventModifierTests(HMODULE module);
void RunModifierBlockTests(HMODULE module);
void RunGameRuleTests(HMODULE module);
void RunNicknameTests(HMODULE module);

static_assert(offsetof(FakeAction, name) == 0x10,
              "the action name is the std::string at +0x10");

static_assert(sizeof(StandInVariable) == 0x28,
              "the engine's variable entry is 0x28 bytes");

static_assert(sizeof(StandInTitleEntry) == ck2net::kTitleEntryStride,
              "the entry array's stride is the pool's");

static_assert(sizeof(g_emptyTitle) >= ck2net::kTitleCtitleIdOffset + sizeof(std::uint32_t),
              "the empty CTitle must hold the id word at +0x3e0");

}  // namespace ck2net_test
