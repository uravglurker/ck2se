// The stand-in CCharacter, its record, dynasty, titles and flag store.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

alignas(16) unsigned char g_character[0x1F0];   // CCharacter is 0x1ec bytes
std::uint16_t g_traitIds[4] = {};               // the buffer +0x150 points at
alignas(16) unsigned char g_record[0xD70];      // *(character + 0x28)
alignas(16) unsigned char g_characterFlagB[0x1F0];  // the collision character (id 44242)
alignas(16) unsigned char g_recordFlagB[0xD70];     // its own record and flag store
alignas(16) unsigned char g_trait[0xF00];       // a resolved trait object
alignas(16) unsigned char g_unknownTraitObject[0xF00];
alignas(16) unsigned char g_title[0x9e0];  // a landed title (a CTitle: 0x9e0 bytes)
alignas(16) unsigned char g_dynasty[0x1A0];    // a CDynasty: 0x1a0 bytes
alignas(16) unsigned char g_noDynasty[0x1A0];  // the NO_DYNASTY singleton (0x140523170)

std::uintptr_t g_traitVtable[32];
std::uintptr_t g_unknownTraitVtable[32];
std::uintptr_t g_titleVtable[16];
std::uintptr_t g_dynastyVtable[16];
std::uintptr_t g_noDynastyVtable[16];
std::uintptr_t g_titleRecordClass[16] = {};

void* g_titleEmptyCell = nullptr;
void* g_titlePoolCell = nullptr;

alignas(16) unsigned char g_world[0x700];
void* g_provinces[kStandInProvinceSlots] = {};
unsigned char g_provinceObjects[3][0xD00] = {};
void* g_worldCell = nullptr;
bool g_missingWorldPointerCell = false;  // withhold the world pointer cell

void FillProvinceFixtures() {
    std::memset(g_world, 0, sizeof(g_world));
    std::memset(g_provinceObjects, 0, sizeof(g_provinceObjects));
    std::memset(g_provinces, 0, sizeof(g_provinces));
    g_provinces[1] = g_provinceObjects[0];
    g_provinces[2] = g_provinceObjects[1];
    g_provinces[4] = g_provinceObjects[2];  // slot 3 stays null: an empty slot
    void* begin = g_provinces;
    void* end = g_provinces + kStandInProvinceSlots;
    std::memcpy(g_world + ck2net::kWorldProvinceBeginOffset, &begin, sizeof(begin));
    std::memcpy(g_world + ck2net::kWorldProvinceEndOffset, &end, sizeof(end));
    g_worldCell = g_world;
}

alignas(16) unsigned char g_worldCharacters[kStandInWorldCharacterCount][0x1F0];
void* g_worldCharacterVector[kStandInWorldCharacterCount] = {};
alignas(16) unsigned char g_worldCharacterGrown[0x1F0];
void* g_worldCharacterVectorGrown[kStandInWorldCharacterCount + 1] = {};
alignas(16) unsigned char g_nullCharacter[0x1F0];
alignas(16) unsigned char g_worldB[0x700];
void* g_worldBCharacterVector[3] = {};

void SetWorldDate(std::int64_t day, std::uint32_t tick) {
    const std::uint32_t date = static_cast<std::uint32_t>(
        ck2net::kWorldDateEpoch + day * ck2net::kWorldDateTicksPerDay +
        static_cast<std::int64_t>(tick));
    std::memcpy(g_world + ck2net::kWorldDateOffset, &date, sizeof(date));
}

// The world's flag store container at world+0x68: the same 0x40-byte shape as a character's.
void InstallWorldFlagStore() {
    const std::size_t store = ck2net::kWorldFlagStoreOffset;
    Place(g_world, store + ck2net::kFlagStoreIdBeginOffset,
          static_cast<void*>(g_worldFlagIds));
    Place(g_world, store + ck2net::kFlagStoreIdEndOffset,
          static_cast<void*>(g_worldFlagIds));
    Place(g_world, store + 0x20, static_cast<void*>(g_worldFlagIds + kStandInFlagCapacity));
    Place(g_world, store + 0x28, static_cast<void*>(g_worldFlagDates));
    Place(g_world, store + 0x30, static_cast<void*>(g_worldFlagDates));
    Place(g_world, store + 0x38,
          static_cast<void*>(g_worldFlagDates + kStandInFlagCapacity));
}

void FillWorldFixtures() {
    FillProvinceFixtures();
    InstallWorldFlagStore();
    std::memset(g_worldCharacters, 0, sizeof(g_worldCharacters));
    std::memset(g_nullCharacter, 0, sizeof(g_nullCharacter));
    for (int index = 0; index < kStandInWorldCharacterCount; ++index) {
        unsigned char* character = g_worldCharacters[index];
        const std::uint32_t id = static_cast<std::uint32_t>(kStandInWorldCharacterBaseId + index);
        std::memcpy(character + ck2net::kCharacterIdOffset, &id, sizeof(id));
        if (id != 13) character[ck2net::kCharacterValidityFlagsOffset] = ck2net::kCharacterValidBit;
        g_worldCharacterVector[index] = character;
    }
    void* begin = g_worldCharacterVector;
    void* end = g_worldCharacterVector + kStandInWorldCharacterCount;
    std::memcpy(g_world + ck2net::kWorldCharacterBeginOffset, &begin, sizeof(begin));
    std::memcpy(g_world + ck2net::kWorldCharacterEndOffset, &end, sizeof(end));
    const std::uint32_t highest = static_cast<std::uint32_t>(
        kStandInWorldCharacterBaseId + kStandInWorldCharacterCount - 1);
    std::memcpy(g_world + ck2net::kWorldHighestCharacterIdOffset, &highest, sizeof(highest));
    SetWorldDate(100, 0);
    g_worldCell = g_world;
}

void FillWorldB() {
    std::memset(g_worldB, 0, sizeof(g_worldB));
    std::memset(g_worldBCharacterVector, 0, sizeof(g_worldBCharacterVector));
    for (int index = 0; index < kWorldBCharacterCount; ++index) {
        unsigned char* character = g_worldCharacters[index];
        std::memset(character, 0, 0x1F0);
        const std::uint32_t id = static_cast<std::uint32_t>(kWorldBCharacterBaseId + index);
        std::memcpy(character + ck2net::kCharacterIdOffset, &id, sizeof(id));
        character[ck2net::kCharacterValidityFlagsOffset] = ck2net::kCharacterValidBit;
        g_worldBCharacterVector[index] = character;
    }
    void* begin = g_worldBCharacterVector;
    void* end = g_worldBCharacterVector + kWorldBCharacterCount;
    std::memcpy(g_worldB + ck2net::kWorldCharacterBeginOffset, &begin, sizeof(begin));
    std::memcpy(g_worldB + ck2net::kWorldCharacterEndOffset, &end, sizeof(end));
    const std::uint32_t highest = static_cast<std::uint32_t>(
        kWorldBCharacterBaseId + kWorldBCharacterCount - 1);
    std::memcpy(g_worldB + ck2net::kWorldHighestCharacterIdOffset, &highest, sizeof(highest));
    const std::uint32_t date = static_cast<std::uint32_t>(
        ck2net::kWorldDateEpoch + 500 * ck2net::kWorldDateTicksPerDay);
    std::memcpy(g_worldB + ck2net::kWorldDateOffset, &date, sizeof(date));
    g_worldCell = g_worldB;
}

void* __cdecl StandInCharacterById(void* context, void*, char) {
    if (context == nullptr) return g_nullCharacter;
    int id = 0;
    std::memcpy(&id, context, sizeof(id));
    for (int index = 0; index < kStandInWorldCharacterCount; ++index) {
        if (id == kStandInWorldCharacterBaseId + index) return g_worldCharacters[index];
    }
    return g_nullCharacter;
}




StandInVariable g_variables[kStandInVariableCount];
int g_variableCount = 0;
int g_variableFindCalls = 0;
int g_variableSetCalls = 0;
std::string g_variableSought;   // the name the last lookup asked for
void* g_variableStore = nullptr;  // the store pointer the last call carried

StandInFlagName g_flagNames[kStandInFlagNameCount];
int g_flagNameCount = 0;
int g_flagNextId = 0;
int g_flagProbeCalls = 0;
int g_flagInternCalls = 0;
int g_flagSetCalls = 0;
int g_flagClearCalls = 0;
std::string g_flagSought;

std::int32_t g_flagIds[kStandInFlagCapacity];
std::int32_t g_flagDates[kStandInFlagCapacity];
std::int32_t g_flagIdsB[kStandInFlagCapacity];
std::int32_t g_flagDatesB[kStandInFlagCapacity];
std::int32_t g_worldFlagIds[kStandInFlagCapacity];
std::int32_t g_worldFlagDates[kStandInFlagCapacity];

unsigned char g_traitValid = 1;
unsigned char g_titleValid = 1;
int g_titleCalls = 0;
void* g_titleAnswer = nullptr;
int g_primaryTitleCalls = 0;
std::string g_knownTrait = "brave";
void* g_addTraitCharacter = nullptr;
void* g_addTraitTrait = nullptr;
int g_addTraitMode = -1;
void* g_eraseTraitCharacter = nullptr;
void* g_eraseTraitTrait = nullptr;
int g_eraseTraitMode = -1;
void* g_addWealthCharacter = nullptr;
std::int64_t g_addWealthAmount = 0;
int g_addWealthCalls = 0;
void* g_opinionCharacter = nullptr;
void* g_opinionOther = nullptr;
void* g_opinionRealm = nullptr;
void* g_opinionBreakdown = nullptr;
unsigned int g_opinionFlags = 0xffffffffu;
int g_opinionCalls = 0;
int g_opinionAnswer = 0;
int g_opinionAddCalls = 0;
void* g_opinionAddCharacter = nullptr;
void* g_opinionAddOther = nullptr;
void* g_opinionAddType = nullptr;
std::int32_t g_opinionAddExpiry = 0;
std::string g_opinionAddOrigin;
unsigned int g_opinionAddCount = 0;
void* g_opinionTypeObject = nullptr;
void* g_relationManagerObject = nullptr;
std::string g_relationTypeQuery;
void* g_relationTypeAnswer = nullptr;
int g_relationTypeFindCalls = 0;
int g_addMonthsCalls = 0;
std::int32_t g_addMonthsValue = 0;
void* g_relationWriteCharacter = nullptr;
void* g_relationWriteOther = nullptr;
int g_addFriendCalls = 0;
int g_addRivalCalls = 0;
int g_addLoverCalls = 0;
int g_betrothCalls = 0;
int g_divorceCalls = 0;
void* g_divorceCharacters[4] = {};
void* g_divorceSpouses[4] = {};
void* g_plotToReturn = nullptr;
int g_characterPlotCalls = 0;void* g_revealPlotObject = nullptr;
void* g_revealPlotDiscoverer = nullptr;
int g_revealPlotParam2 = -1;
int g_revealPlotParam3 = -1;
int g_revealPlotCalls = 0;
int g_pairFriendCalls = 0;
int g_pairRivalCalls = 0;
int g_locationProvinceCalls = 0;
int g_currentDateCalls = 0;
int g_powerfulVassalCalls = 0;
int g_inCommandCalls = 0;
void* g_inCommandCharacter = nullptr;
int g_societyByIdCalls = 0;
int g_societyMemberWalks = 0;
unsigned char g_society[0x140];
unsigned char g_noSociety[0x140];
unsigned char g_societyType[0x400];
unsigned char g_societyMember[0x28];
int g_familyPalaceCalls = 0;
int g_relationKindCalls = 0;
unsigned char g_pairFriendAnswer = 0;
unsigned char g_pairRivalAnswer = 0;
unsigned char g_powerfulVassalAnswer = 0;
void* g_familyPalaceAnswer = nullptr;
unsigned int g_relationKindAnswer = 0;
void* g_locationProvinceCharacter = nullptr;
void* g_locationProvinceAnswer = nullptr;
std::int32_t g_currentDateWord = 0;
bool g_currentDateFault = false;

unsigned char __cdecl TraitIsValid(void*) { return g_traitValid; }
unsigned char __cdecl UnknownTraitIsValid(void*) { return 0; }
unsigned char __cdecl TitleIsValid(void*) {
    ++g_titleCalls;
    return g_titleValid;
}

int g_dynastyCalls = 0;
unsigned char __cdecl DynastyNotLowborn(void*) {
    ++g_dynastyCalls;
    return 1;
}
unsigned char __cdecl NoDynastyNotLowborn(void*) {
    ++g_dynastyCalls;
    return 0;
}

void* __cdecl StandInPrimaryTitle(void*) {
    ++g_primaryTitleCalls;
    return g_titleAnswer;
}

int g_resolveNamedCalls = 0;

void* __cdecl StandInResolveNamed(void* argument) {
    ++g_resolveNamedCalls;
    const auto* name =
        reinterpret_cast<const std::string*>(static_cast<unsigned char*>(argument) + 8);
    if (*name == g_knownTrait) return g_trait;
    return g_unknownTraitObject;
}

void __cdecl StandInTraitInsert(void* character, void* trait, char mode) {
    g_addTraitCharacter = character;
    g_addTraitTrait = trait;
    g_addTraitMode = mode;
    if (character == nullptr || trait == nullptr) return;
    const std::uint16_t id =
        static_cast<std::uint16_t>(Placed<std::uint32_t>(trait, ck2net::kTraitIdOffset));
    auto* begin = Placed<std::uint16_t*>(character, ck2net::kCharacterTraitBeginOffset);
    auto* end = Placed<std::uint16_t*>(character, ck2net::kCharacterTraitEndOffset);
    if (begin == nullptr || end == nullptr || end < begin) return;
    const std::size_t count = static_cast<std::size_t>(end - begin);
    for (std::size_t index = 0; index < count; ++index) {
        if (begin[index] == id) return;  // already there: add_trait's scan returns first
    }
    if (count >= 4) return;
    begin[count] = id;
    Place(character, ck2net::kCharacterTraitEndOffset, begin + (count + 1));
}

void __cdecl StandInTraitErase(void* character, void* trait, char mode) {
    g_eraseTraitCharacter = character;
    g_eraseTraitTrait = trait;
    g_eraseTraitMode = mode;
    if (character == nullptr || trait == nullptr) return;
    const std::uint16_t id =
        static_cast<std::uint16_t>(Placed<std::uint32_t>(trait, ck2net::kTraitIdOffset));
    auto* begin = Placed<std::uint16_t*>(character, ck2net::kCharacterTraitBeginOffset);
    auto* end = Placed<std::uint16_t*>(character, ck2net::kCharacterTraitEndOffset);
    if (begin == nullptr || end == nullptr || end < begin) return;
    const std::size_t count = static_cast<std::size_t>(end - begin);
    std::size_t at = count;
    for (std::size_t index = 0; index < count; ++index) {
        if (begin[index] == id) {
            at = index;
            break;
        }
    }
    if (at == count) return;
    for (std::size_t index = at; index + 1 < count; ++index) begin[index] = begin[index + 1];
    Place(character, ck2net::kCharacterTraitEndOffset, begin + (count - 1));
}

void __cdecl StandInAddWealth(void* character, std::int64_t* amount) {
    ++g_addWealthCalls;
    g_addWealthCharacter = character;
    g_addWealthAmount = amount != nullptr ? *amount : 0;
    if (character == nullptr || amount == nullptr) return;

    void* record = *reinterpret_cast<void**>(
        static_cast<unsigned char*>(character) + ck2net::kCharacterRecordOffset);
    if (record == nullptr) return;
    auto* stored = reinterpret_cast<std::int64_t*>(
        static_cast<unsigned char*>(record) + ck2net::kRecordWealthOffset);
    *stored += *amount;
}

int g_fertilitySetCalls = 0;
std::int32_t g_fertilitySetValue = 0;

// The engine's setter at 0x1401EF760, whose two statements the effect body's comment names:
// write the base at +0x194, then recompute the effective slot from the base and the two aggregates.
void __cdecl StandInFertilitySet(void* character, std::int32_t* value) {
    ++g_fertilitySetCalls;
    g_fertilitySetValue = value != nullptr ? *value : 0;
    if (character == nullptr || value == nullptr) return;
    void* record = *reinterpret_cast<void**>(
        static_cast<unsigned char*>(character) + ck2net::kCharacterRecordOffset);
    if (record == nullptr) return;
    auto* base = reinterpret_cast<std::int32_t*>(
        static_cast<unsigned char*>(record) + ck2net::kRecordBaseFertilityOffset);
    *base = *value;
    const std::int32_t bonus = Placed<std::int32_t>(record, ck2net::kRecordFertilityBonusOffset);
    const std::int32_t modifier =
        Placed<std::int32_t>(record, ck2net::kRecordFertilityModifierOffset);
    Place(record, ck2net::kRecordFertilityOffset,
          (bonus > 0 ? bonus : 0) + modifier + *value);
}

int g_nicknameSetCalls = 0;
std::string g_nicknameName;
void* g_nicknameTarget = nullptr;

// The nickname writer at 0x1401BD640, whose first statement queues the request at character+0xc8
// (#L93-L99) after building it from the name and the target; the stand-in writes the cell and records
// the arguments so the test can prove the member passed the scope character and the name.
void __cdecl StandInNicknameSet(void* character, const void* name, void* target,
                                unsigned char flag) {
    ++g_nicknameSetCalls;
    g_nicknameName = name != nullptr ? MsStringText(name) : std::string();
    g_nicknameTarget = target;
    (void)flag;
    if (character == nullptr) return;
    void* request = const_cast<void*>(name);
    std::memcpy(static_cast<unsigned char*>(character) + ck2net::kCharacterNicknameRequestOffset,
                &request, sizeof(request));
}

int g_provinceAddCalls = 0;
void* g_provinceAddTarget = nullptr;
std::string g_provinceAddName;
int g_provinceAddDays = 0;

// The province add at 0x140927FD0: it resolves the name and FUN_140928120#L57-L70 pushes the node onto
// the province list whose head is +0xca8. The stand-in writes that head and records the arguments.
void __cdecl StandInProvinceModifierAdd(void* province, const void* name, int days,
                                        unsigned char hidden) {
    ++g_provinceAddCalls;
    g_provinceAddTarget = province;
    g_provinceAddName = name != nullptr ? MsStringText(name) : std::string();
    g_provinceAddDays = days;
    (void)hidden;
    if (province == nullptr) return;
    void* node = const_cast<void*>(name);
    std::memcpy(static_cast<unsigned char*>(province) + ck2net::kProvinceModifierHeadOffset,
                &node, sizeof(node));
}

int g_provinceRemoveCalls = 0;
void* g_provinceRemoveTarget = nullptr;
std::string g_provinceRemoveName;

// The province remove at 0x140927BD0, which walks the +0xca8 list by the modifier's own name
// (#L10-L26); the stand-in records the arguments.
void __cdecl StandInProvinceModifierRemove(void* province, const void* name, char flag,
                                           void* extra) {
    ++g_provinceRemoveCalls;
    g_provinceRemoveTarget = province;
    g_provinceRemoveName = name != nullptr ? MsStringText(name) : std::string();
    (void)flag;
    (void)extra;
}

int __cdecl StandInOpinion(void* request) {
    ++g_opinionCalls;
    if (request == nullptr) return INT_MIN;
    const unsigned char* bytes = static_cast<const unsigned char*>(request);
    std::memcpy(&g_opinionCharacter, bytes, sizeof(void*));
    std::memcpy(&g_opinionOther, bytes + 0x08, sizeof(void*));
    std::memcpy(&g_opinionRealm, bytes + 0x10, sizeof(void*));
    std::memcpy(&g_opinionBreakdown, bytes + 0x18, sizeof(void*));
    std::memcpy(&g_opinionFlags, bytes + 0x20, sizeof(unsigned int));
    if (g_opinionCharacter == g_opinionOther) return 100;
    return g_opinionAnswer;
}

void __cdecl StandInOpinionAdd(void* character, void* other, void* type, std::int32_t* expiry,
                               std::string* origin, unsigned int count) {
    ++g_opinionAddCalls;
    g_opinionAddCharacter = character;
    g_opinionAddOther = other;
    g_opinionAddType = type;
    g_opinionAddExpiry = expiry != nullptr ? *expiry : 0;
    g_opinionAddOrigin = origin != nullptr ? *origin : std::string("unset");
    g_opinionAddCount = count;
}

void* __cdecl StandInRelationTypeFind(void* map, std::string* name) {
    ++g_relationTypeFindCalls;
    g_relationTypeQuery = name != nullptr ? *name : std::string("unset");
    (void)map;
    return g_relationTypeAnswer;
}

void __cdecl StandInAddMonths(std::int32_t* date, int months) {
    ++g_addMonthsCalls;
    if (date != nullptr) {
        *date += months * 30 * 24;
        g_addMonthsValue = *date;
    }
}

void __cdecl StandInAddFriend(void* character, void* other) {
    ++g_addFriendCalls;
    g_relationWriteCharacter = character;
    g_relationWriteOther = other;
}

void __cdecl StandInAddRival(void* character, void* other) {
    ++g_addRivalCalls;
    g_relationWriteCharacter = character;
    g_relationWriteOther = other;
}

void __cdecl StandInAddLover(void* character, void* other) {
    ++g_addLoverCalls;
    g_relationWriteCharacter = character;
    g_relationWriteOther = other;
}

void __cdecl StandInBetroth(void* character, void* other) {
    ++g_betrothCalls;
    g_relationWriteCharacter = character;
    g_relationWriteOther = other;
}

// Mirrors FUN_14020F540: its liveness gate is on the spouse (#L88), and a divorce empties the
// character's spouse pair. The counter records the call even when that gate declines it.
void __cdecl StandInDivorce(void* character, void*, void* spouse) {
    if (g_divorceCalls < 4) {
        g_divorceCharacters[g_divorceCalls] = character;
        g_divorceSpouses[g_divorceCalls] = spouse;
    }
    ++g_divorceCalls;
    if (character == nullptr || spouse == nullptr) return;
    unsigned char flags = 0;
    std::memcpy(&flags, static_cast<unsigned char*>(spouse) + ck2net::kCharacterValidityFlagsOffset,
                sizeof(flags));
    if ((flags & ck2net::kCharacterValidBit) == 0) return;
    void* begin = nullptr;
    std::memcpy(&begin, static_cast<unsigned char*>(character) + ck2net::kCharacterSpouseBeginOffset,
                sizeof(begin));
    std::memcpy(static_cast<unsigned char*>(character) + ck2net::kCharacterSpouseEndOffset, &begin,
                sizeof(begin));
}

void* __cdecl StandInCharacterPlot(void*) {
    ++g_characterPlotCalls;
    return g_plotToReturn;
}

void __cdecl StandInRevealPlot(void* plot, char param2, char param3, void* discoverer) {
    ++g_revealPlotCalls;
    g_revealPlotObject = plot;
    g_revealPlotParam2 = param2;
    g_revealPlotParam3 = param3;
    g_revealPlotDiscoverer = discoverer;
}

unsigned char __cdecl StandInPairFriend(void* character, void* other) {
    ++g_pairFriendCalls;
    (void)character;
    (void)other;
    return g_pairFriendAnswer;
}

unsigned char __cdecl StandInPairRival(void* character, void* other) {
    ++g_pairRivalCalls;
    (void)character;
    (void)other;
    return g_pairRivalAnswer;
}

// The engine's at_location resolver (0x1402026F0#L721-L812): a landed character answers its own
// province, a courtier follows its court head (+0x130) to the host that holds the province.
void* __cdecl StandInLocationProvince(void* character) {
    ++g_locationProvinceCalls;
    g_locationProvinceCharacter = character;
    void* current = character;
    for (int step = 0; step < 8 && current != nullptr; ++step) {
        void* courtHead = nullptr;
        std::memcpy(&courtHead, static_cast<unsigned char*>(current) +
                                   ck2net::kCharacterCourtHeadOffset,
                    sizeof(courtHead));
        if (courtHead == nullptr || courtHead == current) return g_locationProvinceAnswer;
        current = courtHead;
    }
    return nullptr;
}

std::int32_t* __cdecl StandInCurrentDate(void* world) {
    ++g_currentDateCalls;
    (void)world;
    if (g_currentDateFault) return reinterpret_cast<std::int32_t*>(16);
    return &g_currentDateWord;
}

unsigned char __cdecl StandInPowerfulVassal(void* character) {
    ++g_powerfulVassalCalls;
    (void)character;
    return g_powerfulVassalAnswer;
}

// The engine's own in_command read (0x1401AE040#L9-L18, and the trigger's inline copy at
// 0x140B1C8D0#L11-L25): the +0xcf0 object's vtable slot 9, then the record's +0xcf8 pointer.
unsigned char __cdecl StandInInCommand(void* character) {
    ++g_inCommandCalls;
    g_inCommandCharacter = character;
    if (character == nullptr) return 0;
    auto* record = *reinterpret_cast<unsigned char**>(
        static_cast<unsigned char*>(character) + ck2net::kCharacterRecordOffset);
    if (record == nullptr) return 0;
    void* object = *reinterpret_cast<void**>(record + ck2net::kRecordInCommandObjectOffset);
    if (object != nullptr) {
        auto** vtable = *reinterpret_cast<void***>(object);
        if (vtable != nullptr) {
            auto method = reinterpret_cast<unsigned char(__cdecl*)(void*)>(
                vtable[ck2net::kInCommandMethodOffset / sizeof(void*)]);
            if (method != nullptr && method(object) != 0) return 1;
        }
    }
    return *reinterpret_cast<void**>(record + ck2net::kRecordInCommandUnitOffset) != nullptr ? 1
                                                                                            : 0;
}

// The society clauses over the fixture's own objects: the pool lookup returns the object whose id
// the record names (0x1401524D0#L10-L18), the type pointer sits at +0xc8 (0x140B5B2A0#L55), the
// member list is the 0x28-stride vector at +0xd0..+0xd8 with the character at element+0x10 and the
// rank at element+0x1c (0x140A0B7C0#L12-L25, 0x140A08CD0#L13-L20).
void* __cdecl StandInSocietyById(void* idPointer) {
    ++g_societyByIdCalls;
    if (idPointer == nullptr) return g_noSociety;
    // The engine's test is the whole word (0x140B5B040#L45-L47); the lookup masks what it is given
    // (0x1401524D0#L10), and so does this stand-in.
    const std::uint32_t raw = *static_cast<std::uint32_t*>(idPointer);
    if (raw == ck2net::kNoSocietyId) return g_noSociety;
    const std::uint32_t id = raw & 0xffffffu;
    return id == kFixtureSocietyId ? static_cast<void*>(g_society) : static_cast<void*>(g_noSociety);
}

unsigned char __cdecl StandInSocietyMember(void* society, void* character) {
    return StandInSocietyMemberAt(society, character) != nullptr ? 1 : 0;
}

// One walk of the vector; the member test above is a second walk of the same list, so a rank read
// increments the counter twice.
void* __cdecl StandInSocietyMemberAt(void* society, void* character) {
    ++g_societyMemberWalks;
    if (society == nullptr || character == nullptr) return nullptr;
    auto* base = static_cast<unsigned char*>(society);
    auto** begin = *reinterpret_cast<void***>(base + ck2net::kSocietyMemberBeginOffset);
    auto** end = *reinterpret_cast<void***>(base + ck2net::kSocietyMemberEndOffset);
    if (begin == nullptr || end == nullptr) return nullptr;
    for (auto* element = begin; element < end;
         element = reinterpret_cast<void**>(reinterpret_cast<unsigned char*>(element) +
                                            ck2net::kSocietyMemberStride)) {
        if (*reinterpret_cast<void**>(reinterpret_cast<unsigned char*>(element) +
                                      ck2net::kSocietyMemberCharacterOffset) == character) {
            return element;
        }
    }
    return nullptr;
}

int g_provinceCultureCalls = 0;
void* g_provinceCultureProvince = nullptr;
void* __cdecl StandInProvinceCulture(void* province) {
    ++g_provinceCultureCalls;
    g_provinceCultureProvince = province;
    if (province == g_provinces[1]) return g_cultureGreek;
    if (province == g_provinces[2]) return g_cultureNorse;
    return nullptr;
}

int g_provinceReligionCalls = 0;
void* g_provinceReligionProvince = nullptr;
void* __cdecl StandInProvinceReligion(void* province) {
    ++g_provinceReligionCalls;
    g_provinceReligionProvince = province;
    if (province == g_provinces[1]) return g_religionCatholic;
    if (province == g_provinces[2]) return g_religionSunni;
    return nullptr;
}

int g_setCultureCalls = 0;
void* g_setCultureCharacter = nullptr;
void* g_setCultureCulture = nullptr;
int g_setCultureFlag = -1;
void __cdecl StandInCharacterSetCulture(void* character, void* culture, char flag) {
    ++g_setCultureCalls;
    g_setCultureCharacter = character;
    g_setCultureCulture = culture;
    g_setCultureFlag = flag;
    if (character != nullptr) Place(character, ck2net::kCharacterCultureOffset, culture);
}

int g_setReligionCalls = 0;
void* g_setReligionCharacter = nullptr;
void* g_setReligionReligion = nullptr;
int g_setReligionFlag1 = -1;
int g_setReligionFlag2 = -1;
void __cdecl StandInCharacterSetReligion(void* character, void* religion, char flag1, char flag2) {
    ++g_setReligionCalls;
    g_setReligionCharacter = character;
    g_setReligionReligion = religion;
    g_setReligionFlag1 = flag1;
    g_setReligionFlag2 = flag2;
    if (character != nullptr) Place(character, ck2net::kCharacterReligionOffset, religion);
}

int g_realmCultureCalls = 0;
void* g_realmCultureRealm = nullptr;
void* g_realmCultureCulture = nullptr;
int g_realmCultureRecurse = -1;
void __cdecl StandInRealmCulture(void* realm, void* culture, char recurse) {
    ++g_realmCultureCalls;
    g_realmCultureRealm = realm;
    g_realmCultureCulture = culture;
    g_realmCultureRecurse = recurse;
}

int g_abdicateBodyCalls = 0;
void* g_abdicateBodyEffect = nullptr;
void* g_abdicateBodyContext = nullptr;
void* g_abdicateBodyCharacter = nullptr;
unsigned char g_abdicateBodyOperand = 0;

// Emulates the two observable reads/writes of the abdicate body (0x1405B07A0): the operand byte
// at effect+0x60 and the primary title's first heir (title+0x4B0) whose record+0xB0 wrapper gets
// bit 0x04 at +0x1B3; an empty heir list substitutes the empty character and writes nothing.
void __cdecl StandInAbdicateBody(void* effect, void* context) {
    ++g_abdicateBodyCalls;
    g_abdicateBodyEffect = effect;
    g_abdicateBodyContext = context;
    g_abdicateBodyOperand = Placed<unsigned char>(effect, ck2net::kAbdicateOperandOffset);
    void* character = Placed<void*>(context, ck2net::kEffectContextCharacterOffset);
    g_abdicateBodyCharacter = character;
    if (character == nullptr) return;
    void* record = Placed<void*>(character, ck2net::kCharacterRecordOffset);
    if (record == nullptr) return;

    void* title = nullptr;
    void* wrapper = Placed<void*>(record, ck2net::kRecordRealmWrapperOffset);
    if (wrapper != nullptr) {
        void* realm = Placed<void*>(wrapper, ck2net::kRealmWrapperObjectOffset);
        if (realm != nullptr) {
            void* begin = Placed<void*>(realm, ck2net::kRealmTitleBeginOffset);
            void* end = Placed<void*>(realm, ck2net::kRealmTitleEndOffset);
            if (begin != nullptr && end != nullptr &&
                reinterpret_cast<std::uintptr_t>(end) >=
                    reinterpret_cast<std::uintptr_t>(begin) + sizeof(void*)) {
                title = *reinterpret_cast<void**>(begin);
            }
        }
    }
    if (title == nullptr) {
        void* begin = Placed<void*>(character, ck2net::kCharacterTitleBeginOffset);
        void* end = Placed<void*>(character, ck2net::kCharacterTitleEndOffset);
        if (begin != nullptr && end != nullptr &&
            reinterpret_cast<std::uintptr_t>(end) > reinterpret_cast<std::uintptr_t>(begin)) {
            title = *reinterpret_cast<void**>(begin);
        }
    }
    if (title == nullptr) return;
    const int count = Placed<int>(title, ck2net::kTitleHeirCountOffset);
    if (count < 1) return;
    void* heirs = Placed<void*>(title, ck2net::kTitleHeirBeginOffset);
    if (heirs == nullptr) return;
    void* heir = *reinterpret_cast<void**>(heirs);
    if (heir == nullptr) return;
    void* heirRecord = Placed<void*>(heir, ck2net::kCharacterRecordOffset);
    if (heirRecord == nullptr) return;
    void* heirWrapper = Placed<void*>(heirRecord, ck2net::kRecordRealmWrapperOffset);
    if (heirWrapper == nullptr) return;
    auto* flag = static_cast<unsigned char*>(heirWrapper) + ck2net::kRealmWrapperHeirFlagOffset;
    *flag = static_cast<unsigned char>(*flag | ck2net::kRealmWrapperHeirFlagBit);
}

int g_banishBodyCalls = 0;
void* g_banishBodyEffect = nullptr;
void* g_banishBodyContext = nullptr;
void* g_banishBodyCharacter = nullptr;
unsigned char g_banishBodyRandomFlag = 0xff;
unsigned char g_banishBodyReverseFlag = 0xff;
int g_banishBodySeedIn = 0;
int g_banishBodySeedOut = 0;

// Emulates the banish body's direct writes for the `banish = yes` arm (0x140592660#L113-L119):
// it reads the actor at context+0x48 and the context's PRNG word at +0xC8, advances the two LCG
// steps the body does, and stores the new word at +0xC8.
void __cdecl StandInBanishBody(void* effect, void* context) {
    ++g_banishBodyCalls;
    g_banishBodyEffect = effect;
    g_banishBodyContext = context;
    g_banishBodyRandomFlag = Placed<unsigned char>(effect, ck2net::kBanishRandomFlagOffset);
    g_banishBodyReverseFlag = Placed<unsigned char>(effect, ck2net::kBanishReverseFlagOffset);
    g_banishBodyCharacter = Placed<void*>(context, ck2net::kEffectContextCharacterOffset);
    const int seed = Placed<int>(context, ck2net::kEffectContextRandomOffset);
    g_banishBodySeedIn = seed;
    const std::uint32_t first =
        static_cast<std::uint32_t>(seed) * 0x343fdu + 0x269ec3u;
    const std::uint32_t second = first * 0x343fdu + 0x269ec3u;
    const int next = static_cast<int>(second);
    Place(context, ck2net::kEffectContextRandomOffset, next);
    g_banishBodySeedOut = next;
}

void* __cdecl StandInFamilyPalace(void* character) {
    ++g_familyPalaceCalls;
    (void)character;
    return g_familyPalaceAnswer;
}

unsigned int __cdecl StandInRelationKind(void* character, void* other) {
    ++g_relationKindCalls;
    (void)character;
    (void)other;
    return g_relationKindAnswer;
}

bool SameName(const char* left, const char* right) {
    while (*left != '\0' && *right != '\0') {
        const char a = (*left >= 'A' && *left <= 'Z') ? static_cast<char>(*left + 32) : *left;
        const char b = (*right >= 'A' && *right <= 'Z') ? static_cast<char>(*right + 32) : *right;
        if (a != b) return false;
        ++left;
        ++right;
    }
    return *left == *right;
}

StandInVariable* FindStandInVariable(const char* name) {
    for (int index = 0; index < g_variableCount; ++index) {
        if (SameName(g_variables[index].name.c_str(), name)) return &g_variables[index];
    }
    return nullptr;
}

StandInFlagName* FindStandInFlag(const std::string& key) {
    for (int index = 0; index < g_flagNameCount; ++index) {
        if (g_flagNames[index].key == key) return &g_flagNames[index];
    }
    return nullptr;
}

void ResetStandInFlags() {
    for (int index = 0; index < kStandInFlagNameCount; ++index) {
        g_flagNames[index].key.clear();
        g_flagNames[index].id = 0;
    }
    g_flagNameCount = 0;
    g_flagNextId = 0;
    g_flagProbeCalls = 0;
    g_flagInternCalls = 0;
    g_flagSetCalls = 0;
    g_flagClearCalls = 0;
    g_flagSought.clear();
    for (int index = 0; index < kStandInFlagCapacity; ++index) {
        g_flagIds[index] = 0;
        g_flagDates[index] = 0;
        g_flagIdsB[index] = 0;
        g_flagDatesB[index] = 0;
        g_worldFlagIds[index] = 0;
        g_worldFlagDates[index] = 0;
    }
}

void ResetStandInVariables() {
    for (int index = 0; index < kStandInVariableCount; ++index) {
        g_variables[index].name.clear();
        g_variables[index].value = 0;
    }
    g_variableCount = 0;
    g_variableFindCalls = 0;
    g_variableSetCalls = 0;
    g_variableSought.clear();
    g_variableStore = nullptr;
}

void* __cdecl StandInVariableFind(void* store, const char* name) {
    ++g_variableFindCalls;
    g_variableStore = store;
    if (name == nullptr) return nullptr;
    g_variableSought = name;
    return FindStandInVariable(name);
}

void __cdecl StandInVariableSet(void* store, const void* nameString, const std::int32_t* value) {
    ++g_variableSetCalls;
    g_variableStore = store;
    if (nameString == nullptr) return;
    const std::string& name = *static_cast<const std::string*>(nameString);
    StandInVariable* entry = FindStandInVariable(name.c_str());
    if (entry == nullptr) {
        if (g_variableCount >= kStandInVariableCount) return;
        entry = &g_variables[g_variableCount++];
        entry->name = name;
    }
    entry->value = value != nullptr ? *value : 0;
}

int __cdecl StandInFlagProbe(const std::string* key) {
    ++g_flagProbeCalls;
    if (key == nullptr) return -1;
    g_flagSought = *key;
    StandInFlagName* found = FindStandInFlag(*key);
    return found != nullptr ? found->id : -1;
}

int __cdecl StandInFlagIntern(const std::string* key) {
    ++g_flagInternCalls;
    if (key == nullptr) return -1;
    g_flagSought = *key;
    if (StandInFlagName* found = FindStandInFlag(*key)) return found->id;
    if (g_flagNameCount >= kStandInFlagNameCount) return -1;
    StandInFlagName& entry = g_flagNames[g_flagNameCount++];
    entry.key = *key;
    entry.id = g_flagNextId++;
    return entry.id;
}


StandInFlagVectors ReadStandInFlagVectors(void* store) {
    return {Placed<std::int32_t*>(store, ck2net::kFlagStoreIdBeginOffset),
            Placed<std::int32_t*>(store, ck2net::kFlagStoreIdEndOffset),
            Placed<std::int32_t*>(store, 0x28), Placed<std::int32_t*>(store, 0x30)};
}

void __cdecl StandInFlagSet(void* store, int id) {
    ++g_flagSetCalls;
    if (store == nullptr || id == -1) return;
    StandInFlagVectors vectors = ReadStandInFlagVectors(store);
    for (std::int32_t* flag = vectors.idsBegin; flag != vectors.idsEnd; ++flag) {
        if (*flag == id) {
            vectors.datesBegin[flag - vectors.idsBegin] = g_currentDateWord;
            return;
        }
    }
    if (vectors.idsBegin == nullptr || vectors.idsEnd == nullptr) return;
    *vectors.idsEnd = id;
    Place(store, ck2net::kFlagStoreIdEndOffset, vectors.idsEnd + 1);
    if (vectors.datesEnd != nullptr) {
        *vectors.datesEnd = g_currentDateWord;
        Place(store, 0x30, vectors.datesEnd + 1);
    }
}

void __cdecl StandInFlagClear(void* store, int id) {
    ++g_flagClearCalls;
    if (store == nullptr || id == -1) return;
    StandInFlagVectors vectors = ReadStandInFlagVectors(store);
    for (std::int32_t* flag = vectors.idsBegin; flag != vectors.idsEnd; ++flag) {
        if (*flag != id) continue;
        const std::ptrdiff_t index = flag - vectors.idsBegin;
        const std::ptrdiff_t last = vectors.idsEnd - vectors.idsBegin - 1;
        vectors.idsBegin[index] = vectors.idsBegin[last];
        if (vectors.datesBegin != nullptr) vectors.datesBegin[index] = vectors.datesBegin[last];
        Place(store, ck2net::kFlagStoreIdEndOffset, vectors.idsEnd - 1);
        if (vectors.datesEnd != nullptr) Place(store, 0x30, vectors.datesEnd - 1);
        return;
    }
}

namespace {
alignas(16) char g_societyDisplayText[0x40];

// A live MSVC std::string at base+offset: data at +0, size at +0x10, capacity at +0x18
// (the layout 0x140C420E0#L15-L30 reads). The society's display text outgrows 15 bytes, so the
// pointer form is the one under test.
void SetFixtureString(unsigned char* base, std::size_t offset, const char* text, char* storage,
                      std::size_t capacity) {
    const std::size_t length = std::strlen(text);
    std::memcpy(storage, text, length + 1);
    Place(base, offset, static_cast<void*>(storage));
    Place(base, offset + 0x10, length);
    Place(base, offset + 0x18, capacity);
}

// The token -> name row for the fixture's society: the society type's +0x310 token indexes the
// same array 0x140C37D50#L30-L33 reads, and the name is the definition key the loader interned.
alignas(16) std::string g_societyName;
}  // namespace

void SetSocietyNameCell() {
    g_societyName = "military_knights";
    g_tier2NameArray[kFixtureSocietyToken] = &g_societyName;
}

void BuildStandInCharacters() {
    for (std::uintptr_t& slot : g_traitVtable) slot = reinterpret_cast<std::uintptr_t>(&TraitIsValid);
    for (std::uintptr_t& slot : g_unknownTraitVtable) {
        slot = reinterpret_cast<std::uintptr_t>(&UnknownTraitIsValid);
    }
    for (std::uintptr_t& slot : g_titleVtable) slot = reinterpret_cast<std::uintptr_t>(&TitleIsValid);
    for (std::uintptr_t& slot : g_dynastyVtable) {
        slot = reinterpret_cast<std::uintptr_t>(&DynastyNotLowborn);
    }
    for (std::uintptr_t& slot : g_noDynastyVtable) {
        slot = reinterpret_cast<std::uintptr_t>(&NoDynastyNotLowborn);
    }
    std::memset(g_dynasty, 0, sizeof(g_dynasty));
    std::memset(g_noDynasty, 0, sizeof(g_noDynasty));
    Place(g_dynasty, 0, static_cast<void*>(g_dynastyVtable));
    Place(g_noDynasty, 0, static_cast<void*>(g_noDynastyVtable));
    g_dynastyCalls = 0;
    for (std::uintptr_t& slot : g_titleRecordClass) slot = 0;  // compared only, never called
    std::memset(g_trait, 0, sizeof(g_trait));
    Place(g_trait, 0, static_cast<void*>(g_traitVtable));
    Place(g_trait, ck2net::kTraitIdOffset, static_cast<std::uint32_t>(7));  // the "brave" id

    std::memset(g_unknownTraitObject, 0, sizeof(g_unknownTraitObject));
    Place(g_unknownTraitObject, 0, static_cast<void*>(g_unknownTraitVtable));

    std::memset(g_title, 0, sizeof(g_title));
    Place(g_title, 0, static_cast<void*>(g_titleVtable));
    BindStandInCtitle(g_title, 104);

    ResetStandInVariables();
    ResetStandInFlags();

    g_opinionAddCalls = 0;
    g_opinionAddCharacter = nullptr;
    g_opinionAddOther = nullptr;
    g_opinionAddType = nullptr;
    g_opinionAddExpiry = 0;
    g_opinionAddOrigin.clear();
    g_opinionAddCount = 0;
    g_opinionTypeObject = nullptr;
    g_relationManagerObject = nullptr;
    g_relationTypeQuery.clear();
    g_relationTypeAnswer = nullptr;
    g_relationTypeFindCalls = 0;
    g_addMonthsCalls = 0;
    g_addMonthsValue = 0;
    g_relationWriteCharacter = nullptr;
    g_relationWriteOther = nullptr;
    g_addFriendCalls = 0;
    g_addRivalCalls = 0;
    g_addLoverCalls = 0;
    g_betrothCalls = 0;
    g_divorceCalls = 0;
    std::memset(g_divorceCharacters, 0, sizeof(g_divorceCharacters));
    std::memset(g_divorceSpouses, 0, sizeof(g_divorceSpouses));
    g_plotToReturn = nullptr;
    g_characterPlotCalls = 0;
    g_revealPlotObject = nullptr;
    g_revealPlotDiscoverer = nullptr;
    g_revealPlotParam2 = -1;
    g_revealPlotParam3 = -1;
    g_revealPlotCalls = 0;
    g_pairFriendCalls = 0;
    g_pairRivalCalls = 0;
    g_locationProvinceCalls = 0;
    g_currentDateCalls = 0;
    g_powerfulVassalCalls = 0;
    g_inCommandCalls = 0;
    g_inCommandCharacter = nullptr;
    g_societyByIdCalls = 0;
    g_societyMemberWalks = 0;
    // The society fixture: one type registered under the token's interned name, its localised
    // display text parked at +0x318 (a decoy the members must not read), the type pointer at the
    // pool object's +0xc8, and one member element holding g_character at rank 1.
    std::memset(g_society, 0, sizeof(g_society));
    std::memset(g_noSociety, 0, sizeof(g_noSociety));
    std::memset(g_societyType, 0, sizeof(g_societyType));
    std::memset(g_societyMember, 0, sizeof(g_societyMember));
    Place(g_societyType, ck2net::kSocietyTypeTokenOffset,
          static_cast<std::uint32_t>(kFixtureSocietyToken));
    SetFixtureString(g_societyType, 0x318, "The Military Knights", g_societyDisplayText,
                     sizeof(g_societyDisplayText));
    SetSocietyNameCell();
    Place(g_society, ck2net::kSocietyTypeOffset, static_cast<void*>(g_societyType));
    Place(g_society, ck2net::kSocietyMemberBeginOffset, static_cast<void*>(g_societyMember));
    Place(g_society, ck2net::kSocietyMemberEndOffset,
          static_cast<void*>(g_societyMember + ck2net::kSocietyMemberStride));
    Place(g_societyMember, ck2net::kSocietyMemberCharacterOffset, static_cast<void*>(g_character));
    Place(g_societyMember, ck2net::kSocietyMemberRankOffset, static_cast<int>(1));
    g_familyPalaceCalls = 0;
    g_relationKindCalls = 0;
    g_pairFriendAnswer = 0;
    g_pairRivalAnswer = 0;
    g_powerfulVassalAnswer = 0;
    g_familyPalaceAnswer = nullptr;
    g_relationKindAnswer = 0;
    g_locationProvinceAnswer = nullptr;
    g_currentDateWord = 0;
    g_currentDateFault = false;
}

void FillLiveCharacter() {
    std::memset(g_character, 0, sizeof(g_character));
    std::memset(g_record, 0, sizeof(g_record));
    // The clause fixture's build clears the token -> name array, so the society row is restored
    // with the character the members compare against.
    SetSocietyNameCell();
    Place(g_society, ck2net::kSocietyMemberBeginOffset, static_cast<void*>(g_societyMember));
    Place(g_society, ck2net::kSocietyMemberEndOffset,
          static_cast<void*>(g_societyMember + ck2net::kSocietyMemberStride));
    Place(g_societyMember, ck2net::kSocietyMemberCharacterOffset, static_cast<void*>(g_character));
    Place(g_societyMember, ck2net::kSocietyMemberRankOffset, static_cast<int>(1));

    Place(g_character, ck2net::kCharacterValidityFlagsOffset,
          static_cast<unsigned char>(ck2net::kCharacterValidBit));
    Place(g_character, ck2net::kCharacterIdOffset, static_cast<std::uint32_t>(4242));
    Place(g_character, ck2net::kCharacterAgeOffset, static_cast<std::uint16_t>(42));
    Place(g_character, ck2net::kCharacterRecordOffset, static_cast<void*>(g_record));
    Place(g_character, ck2net::kCharacterDynastyOffset, static_cast<void*>(g_dynasty));

    g_traitIds[0] = 7;
    g_traitIds[1] = 12;
    Place(g_character, ck2net::kCharacterTraitBeginOffset, static_cast<void*>(g_traitIds));
    Place(g_character, ck2net::kCharacterTraitEndOffset, static_cast<void*>(g_traitIds + 2));

    Place(g_record, ck2net::kRecordPrestigeOffset, static_cast<std::int32_t>(1500));
    Place(g_record, ck2net::kRecordPietyOffset, static_cast<std::int32_t>(-250));
    Place(g_record, ck2net::kRecordWealthOffset,
          static_cast<std::int64_t>(100) * ck2net::kWealthUnit);

    const std::size_t flagStore = ck2net::kRecordFlagStoreOffset;
    Place(g_record, flagStore + ck2net::kFlagStoreIdBeginOffset,
          static_cast<void*>(g_flagIds));
    Place(g_record, flagStore + ck2net::kFlagStoreIdEndOffset,
          static_cast<void*>(g_flagIds));
    Place(g_record, flagStore + 0x20, static_cast<void*>(g_flagIds + kStandInFlagCapacity));
    Place(g_record, flagStore + 0x28, static_cast<void*>(g_flagDates));
    Place(g_record, flagStore + 0x30, static_cast<void*>(g_flagDates));
    Place(g_record, flagStore + 0x38,
          static_cast<void*>(g_flagDates + kStandInFlagCapacity));

    g_traitValid = 1;
    g_titleValid = 1;
    g_titleAnswer = g_title;
    g_titleCalls = 0;
    g_dynastyCalls = 0;
    g_primaryTitleCalls = 0;
    g_addTraitCharacter = nullptr;
    g_addTraitTrait = nullptr;
    g_addTraitMode = -1;
    g_eraseTraitCharacter = nullptr;
    g_eraseTraitTrait = nullptr;
    g_eraseTraitMode = -1;
    g_addWealthCharacter = nullptr;
    g_addWealthAmount = 0;
    g_addWealthCalls = 0;
    g_opinionCharacter = nullptr;
    g_opinionOther = nullptr;
    g_opinionRealm = nullptr;
    g_opinionBreakdown = nullptr;
    g_opinionFlags = 0xffffffffu;
    g_opinionCalls = 0;
    g_opinionAnswer = 0;

    ResetStandInVariables();
    ResetStandInFlags();
}

void FillCollisionCharacter() {
    std::memset(g_characterFlagB, 0, sizeof(g_characterFlagB));
    std::memset(g_recordFlagB, 0, sizeof(g_recordFlagB));
    Place(g_characterFlagB, ck2net::kCharacterValidityFlagsOffset,
          static_cast<unsigned char>(ck2net::kCharacterValidBit));
    Place(g_characterFlagB, ck2net::kCharacterIdOffset, static_cast<std::uint32_t>(44242));
    Place(g_characterFlagB, ck2net::kCharacterRecordOffset,
          static_cast<void*>(g_recordFlagB));

    const std::size_t flagStore = ck2net::kRecordFlagStoreOffset;
    Place(g_recordFlagB, flagStore + ck2net::kFlagStoreIdBeginOffset,
          static_cast<void*>(g_flagIdsB));
    Place(g_recordFlagB, flagStore + ck2net::kFlagStoreIdEndOffset,
          static_cast<void*>(g_flagIdsB));
    Place(g_recordFlagB, flagStore + 0x20,
          static_cast<void*>(g_flagIdsB + kStandInFlagCapacity));
    Place(g_recordFlagB, flagStore + 0x28, static_cast<void*>(g_flagDatesB));
    Place(g_recordFlagB, flagStore + 0x30, static_cast<void*>(g_flagDatesB));
    Place(g_recordFlagB, flagStore + 0x38,
          static_cast<void*>(g_flagDatesB + kStandInFlagCapacity));
}

// --- create_character: the creator and the writers the execute body applies ------------------
//
// The stand-in creator models what 0x140362B00 observably does with its parameter block: it
// allocates a CCharacter, sets the id, birth-age word and sex bit, and points culture, religion,
// race and dynasty at the objects it was handed. random_traits fills the five attribute bytes with
// the fixed values below, standing in for the engine's randomisation; the plugin then overwrites
// them with the spec's own values, exactly as 0x1405C1940#L457-L465 does after the creator.
// It records every argument a check can be wrong about: the employer is the scope's court head
// (0x1405C1800#L12-L19) and the seventh slot is the province, null from the execute body
// (0x1405C1940#L183-L184).

alignas(16) unsigned char g_createdCharacter[0x1F0];
alignas(16) unsigned char g_createdRecord[0xD70];
alignas(16) unsigned char g_createdTraitBuffer[4];
int g_createCalls = 0;
int g_createFemale = -1;
int g_createRandomTraits = -1;
int g_createAge = 0;
void* g_createEmployer = nullptr;
void* g_createDefaultCharacter = nullptr;
void* g_createCulture = nullptr;
void* g_createReligion = nullptr;
void* g_createDynasty = nullptr;
void* g_createFather = nullptr;
void* g_createMother = nullptr;
int g_dynastySetCalls = 0;
int g_finaliseCalls = 0;
int g_assignNameCalls = 0;
int g_dnaMoveCalls = 0;

namespace {

alignas(16) unsigned char s_cultureObject[0x40];
alignas(16) unsigned char s_religionObject[0x40];
alignas(16) unsigned char s_dynastyObject[0x40];
alignas(16) unsigned char s_noDynastyObject[0x40];
alignas(8) unsigned char s_dynastyNode[0x10];
alignas(8) void* s_dynastyBucket[1];
alignas(8) unsigned char s_dynastyRegistry[0x20];
alignas(8) unsigned char s_dnaArena[64];
void* s_dynastyRegistryStorage = nullptr;
void* s_noDynastyStorage = nullptr;

unsigned char __cdecl CreateIsValid(void*) { return 1; }

}  // namespace

void* g_dynastyRegistryCell = nullptr;
void* g_noDynastyCell = nullptr;
void* g_knownDynastyObject = nullptr;
void* g_noDynastyObject = nullptr;

void BuildCreateCharacterFixtures() {
    alignas(16) static std::uintptr_t cultureVtable[16] = {};
    alignas(16) static std::uintptr_t religionVtable[16] = {};
    cultureVtable[ck2net::kCultureIsValidSlot / sizeof(void*)] =
        reinterpret_cast<std::uintptr_t>(&CreateIsValid);
    religionVtable[ck2net::kReligionIsValidSlot / sizeof(void*)] =
        reinterpret_cast<std::uintptr_t>(&CreateIsValid);
    std::memset(s_cultureObject, 0, sizeof(s_cultureObject));
    std::memset(s_religionObject, 0, sizeof(s_religionObject));
    Place(s_cultureObject, 0, static_cast<void*>(cultureVtable));
    Place(s_religionObject, 0, static_cast<void*>(religionVtable));
    g_createCulture = s_cultureObject;
    g_createReligion = s_religionObject;

    std::memset(s_dynastyObject, 0, sizeof(s_dynastyObject));
    Place(s_dynastyObject, 0x10, static_cast<int>(0x43));
    Place(s_dynastyObject, 0x14, static_cast<int>(906));
    std::memset(s_noDynastyObject, 0, sizeof(s_noDynastyObject));
    std::memset(s_dynastyNode, 0, sizeof(s_dynastyNode));
    Place(s_dynastyNode, 0, static_cast<void*>(s_dynastyObject));
    Place(s_dynastyNode, 8, static_cast<void*>(nullptr));
    s_dynastyBucket[0] = s_dynastyNode;
    std::memset(s_dynastyRegistry, 0, sizeof(s_dynastyRegistry));
    Place(s_dynastyRegistry, 4, static_cast<unsigned int>(1));
    Place(s_dynastyRegistry, 8, static_cast<void*>(s_dynastyBucket));
    s_dynastyRegistryStorage = s_dynastyRegistry;
    s_noDynastyStorage = s_noDynastyObject;
    g_dynastyRegistryCell = &s_dynastyRegistryStorage;
    g_noDynastyCell = &s_noDynastyStorage;
    g_knownDynastyObject = s_dynastyObject;
    g_noDynastyObject = s_noDynastyObject;

    std::memset(g_createdCharacter, 0, sizeof(g_createdCharacter));
    std::memset(g_createdRecord, 0, sizeof(g_createdRecord));
    g_createCalls = 0;
    g_createFemale = -1;
    g_createRandomTraits = -1;
    g_createAge = 0;
    g_createDynasty = nullptr;
    g_createEmployer = nullptr;
    g_createDefaultCharacter = nullptr;
    g_createFather = nullptr;
    g_createMother = nullptr;
    g_dynastySetCalls = 0;
    g_finaliseCalls = 0;
    g_assignNameCalls = 0;
    g_dnaMoveCalls = 0;
}

void* __cdecl StandInCreateCharacter(void* manager, void* employer, void* culture,
                                     void* religion, unsigned char female, void* dynasty,
                                     void* defaultCharacter, int age, unsigned char reserved9,
                                     int* rng, unsigned char randomTraits,
                                     unsigned char reserved12, void* reserved13, void* race,
                                     void* father, void* mother) {
    (void)manager;
    (void)reserved9;
    (void)reserved12;
    (void)reserved13;
    ++g_createCalls;
    g_createEmployer = employer;
    g_createDefaultCharacter = defaultCharacter;
    g_createFemale = female;
    g_createRandomTraits = randomTraits;
    g_createAge = age;
    g_createCulture = culture;
    g_createReligion = religion;
    g_createDynasty = dynasty;
    g_createFather = father;
    g_createMother = mother;
    (void)rng;

    std::memset(g_createdCharacter, 0, sizeof(g_createdCharacter));
    std::memset(g_createdRecord, 0, sizeof(g_createdRecord));
    unsigned char flags = ck2net::kCharacterValidBit;
    if (female != 0) flags |= ck2net::kCharacterSexBit;
    Place(g_createdCharacter, ck2net::kCharacterValidityFlagsOffset, flags);
    Place(g_createdCharacter, ck2net::kCharacterIdOffset, static_cast<std::uint32_t>(7001));
    Place(g_createdCharacter, ck2net::kCharacterRecordOffset,
          static_cast<void*>(g_createdRecord));
    Place(g_createdCharacter, ck2net::kCharacterAgeOffset,
          static_cast<std::uint16_t>(age < 0 ? 0 : age));
    Place(g_createdCharacter, ck2net::kCharacterCultureOffset, culture);
    Place(g_createdCharacter, ck2net::kCharacterReligionOffset, religion);
    Place(g_createdCharacter, ck2net::kCharacterRaceOffset, race);
    Place(g_createdCharacter, ck2net::kCharacterDynastyOffset, dynasty);
    Place(g_createdCharacter, ck2net::kCharacterFatherOffset, father);
    Place(g_createdCharacter, ck2net::kCharacterMotherOffset, mother);
    Place(g_createdCharacter, ck2net::kCharacterTraitBeginOffset,
          static_cast<void*>(g_createdTraitBuffer));
    Place(g_createdCharacter, ck2net::kCharacterTraitEndOffset,
          static_cast<void*>(g_createdTraitBuffer));
    if (randomTraits != 0) {
        const unsigned char randomised[5] = {9, 8, 7, 6, 5};
        for (int index = 0; index < 5; ++index) {
            Place(g_createdCharacter,
                  ck2net::kCharacterDiplomacyOffset + static_cast<std::size_t>(index),
                  randomised[index]);
        }
    }
    return g_createdCharacter;
}

int g_wealthRemoveCalls = 0;
int g_wealthRemoveReason = -1;
std::int64_t g_wealthRemoveAmount = 0;
void* g_wealthRemoveRecord = nullptr;
void __cdecl StandInWealthRemove(void* record, int reason, std::int64_t* amount, char) {
    ++g_wealthRemoveCalls;
    g_wealthRemoveReason = reason;
    g_wealthRemoveRecord = record;
    g_wealthRemoveAmount = amount != nullptr ? *amount : 0;
}

void* __cdecl StandInStringAssign(void* target, const void* source, std::size_t length) {
    ++g_assignNameCalls;
    // The engine's assign writes the character's own std::string; the fixture block is large
    // enough for the object, and nothing destroys it before the test reads it.
    new (target) std::string(static_cast<const char*>(source), length);
    return target;
}

void __cdecl StandInDynastySet(void* character, void* dynasty, char refresh) {
    (void)refresh;
    ++g_dynastySetCalls;
    Place(character, ck2net::kCharacterDynastyOffset, dynasty);
}

void __cdecl StandInCharacterFinalise(void* character) {
    ++g_finaliseCalls;
    Place(character, ck2net::kCharacterInitialisedOffset, static_cast<unsigned char>(1));
}

void __cdecl StandInDnaInsert(void* vector, void* position, const void* first,
                              const void* last) {
    (void)position;
    auto* fields = static_cast<void**>(vector);
    const std::size_t bytes = static_cast<std::size_t>(
        static_cast<const unsigned char*>(last) - static_cast<const unsigned char*>(first));
    if (bytes > sizeof(s_dnaArena)) return;
    std::memcpy(s_dnaArena, first, bytes);
    fields[0] = s_dnaArena;
    fields[1] = s_dnaArena + bytes;
    fields[2] = s_dnaArena + sizeof(s_dnaArena);
}

void* __cdecl StandInDnaMove(void* destination, void* source) {
    ++g_dnaMoveCalls;
    auto* to = static_cast<void**>(destination);
    auto* from = static_cast<void**>(source);
    to[0] = from[0];
    to[1] = from[1];
    to[2] = from[2];
    from[0] = nullptr;
    from[1] = nullptr;
    from[2] = nullptr;
    return destination;
}

void __cdecl StandInDnaVectorFree(void*, void*, std::size_t) {}

}  // namespace ck2net_test
