// The four character containers, their counts and a walk that mutates.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

alignas(16) unsigned char g_realmWrapper[0x20];
alignas(16) unsigned char g_realm[0x300];
alignas(16) unsigned char g_realmWrapperHost[0x20];
alignas(16) unsigned char g_realmHost[0x300];
alignas(16) unsigned char g_containerTitleA[kStandInCtitleBytes];
alignas(16) unsigned char g_containerTitleB[kStandInCtitleBytes];
alignas(16) unsigned char g_containerTitleC[kStandInCtitleBytes];
alignas(16) unsigned char g_containerTitleD[kStandInCtitleBytes];
alignas(16) unsigned char g_containerTitleE[kStandInCtitleBytes];
alignas(16) unsigned char g_containerTitleF[kStandInCtitleBytes];


alignas(16) unsigned char g_attributeCharacter[0x200];
alignas(16) unsigned char g_attributeRecord[0x900];
alignas(16) unsigned char g_traitRecord[0x300];
alignas(16) unsigned char g_emptyTraitRecord[0x300];
alignas(16) unsigned char g_traitRegistry[0x20];
alignas(16) unsigned char g_lawObject[0x20];
alignas(16) unsigned char g_lawVtable[0x100];
void* g_traitVector[1] = {nullptr};
void* g_attributeTitles[3] = {nullptr, nullptr, nullptr};
void* g_attributeLaw[1] = {nullptr};
void* g_traitRegistryCells[2] = {nullptr, nullptr};
void* g_lawStandIn = g_lawObject;
std::uint16_t g_attributeTraitIds[1] = {0};

unsigned char __cdecl StandInLawValid(void*) { return 1; }


bool StandInVectorReserve(StandInVector& vector, std::size_t capacity) {
    SYSTEM_INFO info{};
    GetSystemInfo(&info);
    void** page = static_cast<void**>(
        VirtualAlloc(nullptr, info.dwPageSize, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (page == nullptr) return false;
    vector.storage = page;
    vector.size = 0;
    vector.capacity = capacity;
    vector.bytes = info.dwPageSize;
    return true;
}

void StandInVectorPublish(const StandInVector& vector, void* object, std::size_t beginOffset,
                          std::size_t endOffset) {
    Place(object, beginOffset, static_cast<void*>(vector.storage));
    Place(object, endOffset, static_cast<void*>(vector.storage + vector.size));
}

bool StandInVectorPush(StandInVector& vector, void* value, void* object, std::size_t beginOffset,
                       std::size_t endOffset) {
    if (vector.storage == nullptr) return false;
    if (vector.size == vector.capacity) {
        SYSTEM_INFO info{};
        GetSystemInfo(&info);
        void** grown = static_cast<void**>(
            VirtualAlloc(nullptr, info.dwPageSize, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
        if (grown == nullptr) return false;
        if (vector.size != 0) std::memcpy(grown, vector.storage, vector.size * sizeof(void*));
        DWORD previous = 0;
        VirtualProtect(vector.storage, vector.bytes, PAGE_NOACCESS, &previous);
        vector.retired = vector.storage;
        vector.storage = grown;
        vector.capacity = info.dwPageSize / sizeof(void*);
        vector.bytes = info.dwPageSize;
    }
    vector.storage[vector.size++] = value;
    StandInVectorPublish(vector, object, beginOffset, endOffset);
    return true;
}

void StandInVectorErase(StandInVector& vector, std::size_t index, void* object,
                        std::size_t beginOffset, std::size_t endOffset) {
    for (std::size_t slot = index; slot + 1 < vector.size; ++slot)
        vector.storage[slot] = vector.storage[slot + 1];
    if (vector.size != 0) --vector.size;
    StandInVectorPublish(vector, object, beginOffset, endOffset);
}

void StandInVectorFree(StandInVector& vector) {
    if (vector.storage != nullptr) VirtualFree(vector.storage, 0, MEM_RELEASE);
    if (vector.retired != nullptr) VirtualFree(vector.retired, 0, MEM_RELEASE);
    vector = StandInVector{};
}


std::uint32_t StandInCtitleId(const unsigned char* title) {
    if (title == g_containerTitleA) return 100;
    if (title == g_containerTitleB) return 101;
    if (title == g_containerTitleC) return 102;
    if (title == g_containerTitleD) return 103;
    if (title == g_containerTitleE) return 105;
    if (title == g_containerTitleF) return 106;
    if (title == g_title) return 104;
    return 0xffffffff;
}

void FillContainerTitle(unsigned char* title, std::int32_t kind) {
    std::memset(title, 0, kStandInCtitleBytes);
    Place(title, 0, static_cast<void*>(g_titleVtable));  // the CTitle class word
    Place(title, ck2net::kTitleKindOffset, kind);
    BindStandInCtitle(title, StandInCtitleId(title));
}

void FillAttributeFixtures() {
    std::memset(g_attributeCharacter, 0, sizeof(g_attributeCharacter));
    std::memset(g_attributeRecord, 0, sizeof(g_attributeRecord));
    std::memset(g_traitRecord, 0, sizeof(g_traitRecord));
    std::memset(g_emptyTraitRecord, 0, sizeof(g_emptyTraitRecord));
    std::memset(g_traitRegistry, 0, sizeof(g_traitRegistry));
    std::memset(g_lawObject, 0, sizeof(g_lawObject));
    std::memset(g_lawVtable, 0, sizeof(g_lawVtable));

    Place(g_attributeCharacter, ck2net::kCharacterValidityFlagsOffset,
          static_cast<unsigned char>(ck2net::kCharacterValidBit));
    Place(g_attributeCharacter, ck2net::kCharacterIdOffset, static_cast<std::uint32_t>(9001));
    Place(g_attributeCharacter, ck2net::kCharacterLearningOffset, static_cast<std::int8_t>(5));
    Place(g_attributeCharacter, ck2net::kCharacterMartialOffset, static_cast<std::int8_t>(4));
    Place(g_attributeCharacter, ck2net::kCharacterDiplomacyOffset, static_cast<std::int8_t>(3));
    Place(g_attributeCharacter, ck2net::kCharacterStewardshipOffset, static_cast<std::int8_t>(2));
    Place(g_attributeCharacter, ck2net::kCharacterIntrigueOffset, static_cast<std::int8_t>(8));
    Place(g_attributeCharacter, ck2net::kCharacterTraitBeginOffset,
          static_cast<void*>(g_attributeTraitIds));
    Place(g_attributeCharacter, ck2net::kCharacterTraitEndOffset,
          static_cast<void*>(g_attributeTraitIds + 1));

    g_traitVector[0] = g_traitRecord;
    g_attributeTraitIds[0] = 0;
    Place(g_traitRegistry, ck2net::kTraitRegistryBeginOffset, static_cast<void*>(g_traitVector));
    Place(g_traitRegistry, ck2net::kTraitRegistryEndOffset,
          static_cast<void*>(g_traitVector + 1));
    Place(g_traitRecord, ck2net::kTraitModifierBaseOffset + ck2net::kLearningModifierIndex * 4,
          static_cast<std::int32_t>(3000));
    Place(g_traitRecord, ck2net::kTraitModifierBaseOffset + ck2net::kLearningPenaltyIndex * 4,
          static_cast<std::int32_t>(-1500));
    Place(g_traitRecord, ck2net::kTraitModifierBaseOffset + ck2net::kMartialModifierIndex * 4,
          static_cast<std::int32_t>(1000));
    Place(g_traitRecord, ck2net::kTraitModifierBaseOffset + ck2net::kMartialPenaltyIndex * 4,
          static_cast<std::int32_t>(0));
    Place(g_traitRecord, ck2net::kTraitModifierBaseOffset + ck2net::kDiplomacyModifierIndex * 4,
          static_cast<std::int32_t>(4000));
    Place(g_traitRecord, ck2net::kTraitModifierBaseOffset + ck2net::kStewardshipModifierIndex * 4,
          static_cast<std::int32_t>(-2000));
    Place(g_traitRecord, ck2net::kTraitModifierBaseOffset + ck2net::kStewardshipPenaltyIndex * 4,
          static_cast<std::int32_t>(-1000));
    g_traitRegistryCells[0] = g_traitRegistry;
    g_traitRegistryCells[1] = g_emptyTraitRecord;

    Place(g_attributeRecord, ck2net::kRecordLearningModifierOffset,
          static_cast<std::int32_t>(2000));
    Place(g_attributeRecord, ck2net::kRecordLearningPenaltyOffset,
          static_cast<std::int32_t>(-1500));
    Place(g_attributeRecord, ck2net::kRecordMartialModifierOffset,
          static_cast<std::int32_t>(-1000));
    Place(g_attributeRecord, ck2net::kRecordMartialPenaltyOffset,
          static_cast<std::int32_t>(-1500));
    Place(g_attributeRecord, ck2net::kRecordDiplomacyModifierOffset,
          static_cast<std::int32_t>(2000));
    Place(g_attributeRecord, ck2net::kRecordDiplomacyPenaltyOffset,
          static_cast<std::int32_t>(-2000));
    Place(g_attributeRecord, ck2net::kRecordStewardshipModifierOffset,
          static_cast<std::int32_t>(1000));
    Place(g_attributeRecord, ck2net::kRecordStewardshipPenaltyOffset,
          static_cast<std::int32_t>(1000));
    Place(g_attributeRecord, ck2net::kRecordIntrigueModifierOffset,
          static_cast<std::int32_t>(-4000));
    Place(g_attributeRecord, ck2net::kRecordIntriguePenaltyOffset,
          static_cast<std::int32_t>(-500));

    Place(g_lawVtable, ck2net::kLawIsValidSlot,
          reinterpret_cast<void*>(&StandInLawValid));
    Place(g_lawObject, 0, static_cast<void*>(g_lawVtable));
}

void RunContainerTests() {
    std::printf("\n[character containers: the four vectors, their counts, and a walk that mutates]\n");

    FillLiveCharacter();
    Place(g_record, ck2net::kRecordRealmWrapperOffset, static_cast<void*>(g_realmWrapper));
    Place(g_realmWrapper, ck2net::kRealmWrapperObjectOffset, static_cast<void*>(g_realm));

    FillContainerTitle(g_containerTitleA, 2);  // county
    FillContainerTitle(g_containerTitleB, 4);  // kingdom
    FillContainerTitle(g_containerTitleC, 5);  // empire
    FillContainerTitle(g_containerTitleD, 1);  // barony
    FillContainerTitle(g_containerTitleE, 2);  // county
    FillContainerTitle(g_containerTitleF, 2);  // county
    Place(g_containerTitleA, ck2net::kTitleProvinceOffset, static_cast<std::uint16_t>(12));
    Place(g_containerTitleE, ck2net::kTitleProvinceOffset, static_cast<std::uint16_t>(3));
    Place(g_containerTitleF, ck2net::kTitleProvinceOffset, static_cast<std::uint16_t>(7));
    Place(g_containerTitleB, ck2net::kTitleProvinceOffset, static_cast<std::uint16_t>(99));
    Place(g_containerTitleD, ck2net::kTitleProvinceOffset, static_cast<std::uint16_t>(55));

    StandInVector titles{};
    Check(StandInVectorReserve(titles, 3), "the stand-in title vector reserves three slots");
    StandInVectorPublish(titles, g_realm, ck2net::kRealmTitleBeginOffset,
                         ck2net::kRealmTitleEndOffset);
    Check(ck2net::CharacterContainerCount(g_character, ck2net::kContainerTitles) == 0,
          "an empty title vector counts 0");
    Check(StandInVectorPush(titles, g_containerTitleA, g_realm, ck2net::kRealmTitleBeginOffset,
                            ck2net::kRealmTitleEndOffset) &&
              StandInVectorPush(titles, g_containerTitleB, g_realm,
                                ck2net::kRealmTitleBeginOffset, ck2net::kRealmTitleEndOffset) &&
              StandInVectorPush(titles, g_containerTitleC, g_realm,
                                ck2net::kRealmTitleBeginOffset, ck2net::kRealmTitleEndOffset),
          "the stand-in vector takes the three titles");
    Check(ck2net::CharacterContainerCount(g_character, ck2net::kContainerTitles) == 3,
          "Count reads (end - begin) >> 3 from the live pair");

    void* element = nullptr;
    Check(ck2net::CharacterContainerStep(g_character, ck2net::kContainerTitles, 0, &element) == 3 &&
              element == g_containerTitleA,
          "step 0 is the first title");
    Check(ck2net::CharacterContainerStep(g_character, ck2net::kContainerTitles, 1, &element) == 3 &&
              element == g_containerTitleB,
          "step 1 is the second title");
    Check(ck2net::CharacterContainerStep(g_character, ck2net::kContainerTitles, 2, &element) == 3 &&
              element == g_containerTitleC,
          "step 2 is the third title");
    Check(ck2net::CharacterContainerStep(g_character, ck2net::kContainerTitles, 3, &element) == 3 &&
              element == nullptr,
          "step 3 is past the end: count 3 and no element");
    Check(ck2net::CharacterContainerStep(g_character, ck2net::kContainerTitles, -1, &element) == 0 &&
              element == nullptr,
          "a negative index is an empty answer");

    Check(ck2net::CharacterTitleRank(g_containerTitleA) == 2 &&
              ck2net::CharacterTitleRank(g_containerTitleB) == 4 &&
              ck2net::CharacterTitleRank(g_containerTitleC) == 5 &&
              ck2net::CharacterTitleRank(g_containerTitleD) == 1,
          "Rank reads county, kingdom, empire and barony from the CTitle's +0x3f0");
    Check(ck2net::CharacterTitleRank(nullptr) == 0, "a null title has no rank");
    Place(g_containerTitleD, ck2net::kTitleKindOffset, static_cast<std::int32_t>(9));
    Check(ck2net::CharacterTitleRank(g_containerTitleD) == 0,
          "a kind outside 1..5 reads no rank instead of an unknown one");
    Place(g_containerTitleD, ck2net::kTitleKindOffset, static_cast<std::int32_t>(1));

    unsigned char* record = StandInTitleRecord(200);
    void* savedCtitle = nullptr;
    std::memcpy(&savedCtitle, record + ck2net::kTitleRecordCtitleOffset, sizeof(savedCtitle));
    Place(record, ck2net::kTitleRecordCtitleOffset, static_cast<void*>(g_containerTitleC));
    Check(ck2net::CharacterTitleRank(record) == 5,
          "a pool record's rank is its +0x30 CTitle's empire tier, not its own +0x3f0 (0)");
    Place(record, ck2net::kTitleKindOffset, static_cast<std::int32_t>(3));
    Check(ck2net::CharacterTitleRank(record) == 5,
          "a record's own +0x3f0 is not read as a tier, whatever it holds");
    Check(ck2net::CharacterTitleId(record) == 200 && ck2net::CharacterTitleId(g_containerTitleC) == 102,
          "Id answers each object's own id word: the record's slot 200, the CTitle's 102");
    std::memcpy(record + ck2net::kTitleRecordCtitleOffset, &savedCtitle, sizeof(savedCtitle));
    Place(record, ck2net::kTitleKindOffset, static_cast<std::int32_t>(0));

    unsigned char stranger[0x100] = {};
    const std::size_t logBefore = g_logLines.size();
    Check(ck2net::CharacterTitleRank(stranger) == 0 && ck2net::CharacterTitleId(stranger) == -1,
          "an object that is neither a record nor a CTitle answers no rank and no id");
    bool named = false;
    for (std::size_t line = logBefore; line < g_logLines.size(); ++line) {
        if (g_logLines[line].find("neither a title pool record") != std::string::npos) named = true;
    }
    Check(named, "the refusal names the object it could not identify");

    unsigned char* impostor = g_containerTitleC;
    void* savedClass = nullptr;
    std::memcpy(&savedClass, impostor, sizeof(savedClass));
    Place(impostor, 0, static_cast<void*>(g_titleRecordClass));
    const std::size_t impostorMark = g_logLines.size();
    Check(ck2net::CharacterTitleRank(impostor) == 0 && ck2net::CharacterTitleId(impostor) == -1,
          "a record-classed object the pool does not own is not re-read as a CTitle");
    bool impostorNamed = false;
    for (std::size_t line = impostorMark; line < g_logLines.size(); ++line) {
        if (g_logLines[line].find("carries the title pool record's class") != std::string::npos) {
            impostorNamed = true;
        }
    }
    Check(impostorNamed, "and the line names the pool test it failed, not a guessed shape");
    std::memcpy(impostor, &savedClass, sizeof(savedClass));
    Check(ck2net::CharacterTitleRank(impostor) == 5,
          "with its own class back the same object answers the empire tier again");

    void* vassals[2] = {static_cast<void*>(g_characterFlagB), static_cast<void*>(g_character)};
    Place(g_realm, ck2net::kRealmVassalBeginOffset, static_cast<void*>(vassals));
    Place(g_realm, ck2net::kRealmVassalEndOffset, static_cast<void*>(vassals + 2));
    Check(ck2net::CharacterContainerCount(g_character, ck2net::kContainerVassals) == 2,
          "the vassal vector at realm+0x1b0 counts 2");
    Check(ck2net::CharacterContainerStep(g_character, ck2net::kContainerVassals, 1, &element) == 2 &&
              element == vassals[1],
          "a vassal step is the character pointer stored there");

    void* ownCourt[1] = {static_cast<void*>(g_characterFlagB)};
    Place(g_realm, ck2net::kRealmCourtierBeginOffset, static_cast<void*>(ownCourt));
    Place(g_realm, ck2net::kRealmCourtierEndOffset, static_cast<void*>(ownCourt + 1));
    Place(g_character, ck2net::kCharacterCourtHeadOffset, static_cast<void*>(g_character));
    Check(ck2net::CharacterContainerCount(g_character, ck2net::kContainerCourtiers) == 1,
          "with +0x130 pointing at itself, the court is the character's own (1)");

    void* hostCourt[2] = {static_cast<void*>(g_character), static_cast<void*>(g_containerTitleA)};
    Place(g_characterFlagB, ck2net::kCharacterValidityFlagsOffset,
          static_cast<unsigned char>(ck2net::kCharacterValidBit));
    Place(g_characterFlagB, ck2net::kCharacterRecordOffset, static_cast<void*>(g_recordFlagB));
    Place(g_recordFlagB, ck2net::kRecordRealmWrapperOffset,
          static_cast<void*>(g_realmWrapperHost));
    Place(g_realmWrapperHost, ck2net::kRealmWrapperObjectOffset,
          static_cast<void*>(g_realmHost));
    Place(g_realmHost, ck2net::kRealmCourtierBeginOffset, static_cast<void*>(hostCourt));
    Place(g_realmHost, ck2net::kRealmCourtierEndOffset, static_cast<void*>(hostCourt + 2));

    Place(g_character, ck2net::kCharacterCourtHeadOffset, static_cast<void*>(g_characterFlagB));
    Check(ck2net::CharacterContainerCount(g_character, ck2net::kContainerCourtiers) == 2,
          "with +0x130 pointing at a host, the court is the host's (2), not the character's");
    Check(ck2net::CharacterContainerStep(g_character, ck2net::kContainerCourtiers, 1, &element) == 2 &&
              element == hostCourt[1],
          "a courtier step is the host's court member, not the character's own court");

    Place(g_character, ck2net::kCharacterCourtHeadOffset, static_cast<void*>(nullptr));
    Check(ck2net::CharacterContainerCount(g_character, ck2net::kContainerCourtiers) == 0,
          "with no +0x130 the court is empty, not the character's own realm");
    Place(g_character, ck2net::kCharacterCourtHeadOffset, static_cast<void*>(g_character));

    void* children[1] = {static_cast<void*>(g_characterFlagB)};
    Place(g_character, ck2net::kCharacterChildBeginOffset, static_cast<void*>(children));
    Place(g_character, ck2net::kCharacterChildEndOffset, static_cast<void*>(children + 1));
    Check(ck2net::CharacterContainerCount(g_character, ck2net::kContainerChildren) == 1,
          "the child vector on the character at +0x118 counts 1");

    Check(ck2net::CharacterContainerCount(g_character, 9) == -1 &&
              ck2net::CharacterContainerStep(g_character, 9, 0, &element) == -1,
          "an unknown container number is refused, not answered as a set");
    Check(ck2net::CharacterContainerCount(nullptr, ck2net::kContainerTitles) == 0 &&
              ck2net::CharacterContainerStep(nullptr, ck2net::kContainerTitles, 0, &element) == 0,
          "a null character has empty sets");
    Place(g_record, ck2net::kRecordRealmWrapperOffset, static_cast<void*>(nullptr));
    Check(ck2net::CharacterContainerCount(g_character, ck2net::kContainerTitles) == 0,
          "a character with no realm wrapper counts 0, not the global null realm");
    Place(g_record, ck2net::kRecordRealmWrapperOffset, static_cast<void*>(g_realmWrapper));
    Place(g_character, ck2net::kCharacterValidityFlagsOffset, static_cast<unsigned char>(0));
    Check(ck2net::CharacterContainerCount(g_character, ck2net::kContainerTitles) == 0,
          "a destroyed character has empty sets");
    Place(g_character, ck2net::kCharacterValidityFlagsOffset,
          static_cast<unsigned char>(ck2net::kCharacterValidBit));

    int visited = 0;
    void* seen[8] = {};
    int live = ck2net::CharacterContainerStep(g_character, ck2net::kContainerTitles, 0, &element);
    Check(live == 3 && element == g_containerTitleA, "step 0 before the mutation is A");
    seen[visited++] = element;
    live = ck2net::CharacterContainerStep(g_character, ck2net::kContainerTitles, 1, &element);
    Check(live == 3 && element == g_containerTitleB, "step 1 before the mutation is B");
    seen[visited++] = element;

    Check(StandInVectorPush(titles, g_containerTitleD, g_realm, ck2net::kRealmTitleBeginOffset,
                            ck2net::kRealmTitleEndOffset),
          "a push_back mid-walk outgrows the vector, reallocates and retires the old page");

    for (int index = visited;; ++index) {
        live = ck2net::CharacterContainerStep(g_character, ck2net::kContainerTitles, index,
                                              &element);
        if (index >= live) {
            Check(element == nullptr, "the last step is past the live end");
            break;
        }
        if (visited < 8) seen[visited] = element;
        ++visited;
    }
    Check(visited == 4 && seen[0] == g_containerTitleA && seen[1] == g_containerTitleB &&
              seen[2] == g_containerTitleC && seen[3] == g_containerTitleD,
          "the step after the reallocation reads the new buffer and the appended title is visited");

    StandInVectorFree(titles);
    Check(StandInVectorReserve(titles, 4), "the second stand-in vector reserves four slots");
    Check(StandInVectorPush(titles, g_containerTitleA, g_realm, ck2net::kRealmTitleBeginOffset,
                            ck2net::kRealmTitleEndOffset) &&
              StandInVectorPush(titles, g_containerTitleB, g_realm,
                                ck2net::kRealmTitleBeginOffset, ck2net::kRealmTitleEndOffset) &&
              StandInVectorPush(titles, g_containerTitleC, g_realm,
                                ck2net::kRealmTitleBeginOffset, ck2net::kRealmTitleEndOffset) &&
              StandInVectorPush(titles, g_containerTitleD, g_realm,
                                ck2net::kRealmTitleBeginOffset, ck2net::kRealmTitleEndOffset),
          "the stand-in vector takes four titles without growing");

    visited = 0;
    std::memset(seen, 0, sizeof(seen));
    live = ck2net::CharacterContainerStep(g_character, ck2net::kContainerTitles, 0, &element);
    Check(live == 4 && element == g_containerTitleA, "step 0 before the erase is A");
    seen[visited++] = element;
    live = ck2net::CharacterContainerStep(g_character, ck2net::kContainerTitles, 1, &element);
    Check(live == 4 && element == g_containerTitleB, "step 1 before the erase is B");
    seen[visited++] = element;

    StandInVectorErase(titles, 2, g_realm, ck2net::kRealmTitleBeginOffset,
                       ck2net::kRealmTitleEndOffset);
    titles.storage[3] = g_containerTitleC;
    Check(ck2net::CharacterContainerCount(g_character, ck2net::kContainerTitles) == 3,
          "a removal mid-walk shrinks the live count");

    for (int index = visited;; ++index) {
        live = ck2net::CharacterContainerStep(g_character, ck2net::kContainerTitles, index,
                                              &element);
        if (index >= live) {
            Check(element == nullptr, "the walk stops at the live end after the erase");
            break;
        }
        if (visited < 8) seen[visited] = element;
        ++visited;
    }
    Check(visited == 3 && seen[0] == g_containerTitleA && seen[1] == g_containerTitleB &&
              seen[2] == g_containerTitleD,
          "the erased title is never visited: the walk ends at the live 3, not at its first count");

    StandInVectorFree(titles);
    Check(titles.storage == nullptr && titles.retired == nullptr,
          "the stand-in pages are released");

    StandInVector demesne{};
    Check(StandInVectorReserve(demesne, 5), "the demesne stand-in vector reserves five slots");
    Check(StandInVectorPush(demesne, g_containerTitleA, g_realm,
                            ck2net::kRealmTitleBeginOffset, ck2net::kRealmTitleEndOffset) &&
              StandInVectorPush(demesne, g_containerTitleB, g_realm,
                                ck2net::kRealmTitleBeginOffset, ck2net::kRealmTitleEndOffset) &&
              StandInVectorPush(demesne, g_containerTitleE, g_realm,
                                ck2net::kRealmTitleBeginOffset, ck2net::kRealmTitleEndOffset) &&
              StandInVectorPush(demesne, g_containerTitleF, g_realm,
                                ck2net::kRealmTitleBeginOffset, ck2net::kRealmTitleEndOffset) &&
              StandInVectorPush(demesne, g_containerTitleD, g_realm,
                                ck2net::kRealmTitleBeginOffset, ck2net::kRealmTitleEndOffset),
          "the demesne vector takes a kingdom, two counties and a barony");

    Check(ck2net::CharacterTitleProvince(g_containerTitleA) == 12 &&
              ck2net::CharacterTitleProvince(g_containerTitleE) == 3 &&
              ck2net::CharacterTitleProvince(g_containerTitleF) == 7,
          "Title.Province reads each county's +0x3e4 id");
    Check(ck2net::CharacterTitleProvince(g_containerTitleB) == 0 &&
              ck2net::CharacterTitleProvince(g_containerTitleD) == 0,
          "a kingdom and a barony carry non-zero +0x3e4 words the rank gate answers as 0");
    Check(ck2net::CharacterTitleProvince(nullptr) == 0, "a null title has no province");

    Check(ck2net::CharacterContainerCount(g_character, ck2net::kContainerDemesneProvinces) == 3,
          "the demesne count is the three held counties, not the kingdom or the barony");
    void* provinceElement = nullptr;
    Check(ck2net::CharacterContainerStep(g_character, ck2net::kContainerDemesneProvinces, 0,
                                         &provinceElement) == 3 &&
              reinterpret_cast<std::uintptr_t>(provinceElement) == 12,
          "demesne step 0 is province 12 (title-vector order, not id order)");
    Check(ck2net::CharacterContainerStep(g_character, ck2net::kContainerDemesneProvinces, 1,
                                         &provinceElement) == 3 &&
              reinterpret_cast<std::uintptr_t>(provinceElement) == 3,
          "demesne step 1 is province 3");
    Check(ck2net::CharacterContainerStep(g_character, ck2net::kContainerDemesneProvinces, 2,
                                         &provinceElement) == 3 &&
              reinterpret_cast<std::uintptr_t>(provinceElement) == 7,
          "demesne step 2 is province 7");
    Check(ck2net::CharacterContainerStep(g_character, ck2net::kContainerDemesneProvinces, 3,
                                         &provinceElement) == 3 &&
              provinceElement == nullptr,
          "demesne step 3 is past the end: count 3 and no province");


    Place(g_containerTitleF, ck2net::kTitleProvinceOffset, static_cast<std::uint16_t>(0));
    Check(ck2net::CharacterContainerCount(g_character, ck2net::kContainerDemesneProvinces) == 2,
          "a county with no province (id 0) drops out of the demesne");
    Place(g_containerTitleF, ck2net::kTitleProvinceOffset, static_cast<std::uint16_t>(7));

    unsigned char* demesneRecord = StandInTitleRecord(201);
    void* savedDemesneCtitle = nullptr;
    std::memcpy(&savedDemesneCtitle, demesneRecord + ck2net::kTitleRecordCtitleOffset,
                sizeof(savedDemesneCtitle));
    Place(demesneRecord, ck2net::kTitleRecordCtitleOffset, static_cast<void*>(g_containerTitleA));
    Check(ck2net::CharacterTitleProvince(demesneRecord) == 12,
          "a pool record's province is its +0x30 CTitle's county id");
    std::memcpy(demesneRecord + ck2net::kTitleRecordCtitleOffset, &savedDemesneCtitle,
                sizeof(savedDemesneCtitle));

    Place(demesneRecord, ck2net::kTitleKindOffset, static_cast<std::int32_t>(2));
    Place(demesneRecord, ck2net::kTitleProvinceOffset, static_cast<std::uint16_t>(42));
    Check(StandInVectorPush(demesne, demesneRecord, g_realm,
                            ck2net::kRealmTitleBeginOffset, ck2net::kRealmTitleEndOffset),
          "a pool record is pushed into the realm title vector");
    Check(ck2net::CharacterContainerCount(g_character, ck2net::kContainerDemesneProvinces) == 3,
          "the demesne walk skips the record: the count stays 3");
    Check(ck2net::CharacterContainerStep(g_character, ck2net::kContainerDemesneProvinces, 3,
                                         &provinceElement) == 3 &&
              provinceElement == nullptr,
          "the demesne walk skips the record: its 42 is never answered as a province");

    Check(StandInVectorPush(demesne, g_containerTitleA, g_realm,
                            ck2net::kRealmTitleBeginOffset, ck2net::kRealmTitleEndOffset),
          "a fourth county is appended mid-walk");
    Check(ck2net::CharacterContainerStep(g_character, ck2net::kContainerDemesneProvinces, 3,
                                         &provinceElement) == 4 &&
              reinterpret_cast<std::uintptr_t>(provinceElement) == 12,
          "the step after the append reads the new live pair and visits the added county");

    StandInVectorFree(demesne);
    Check(StandInVectorReserve(demesne, 4), "the remove stand-in vector reserves four slots");
    Check(StandInVectorPush(demesne, g_containerTitleA, g_realm,
                            ck2net::kRealmTitleBeginOffset, ck2net::kRealmTitleEndOffset) &&
              StandInVectorPush(demesne, g_containerTitleE, g_realm,
                                ck2net::kRealmTitleBeginOffset, ck2net::kRealmTitleEndOffset) &&
              StandInVectorPush(demesne, g_containerTitleF, g_realm,
                                ck2net::kRealmTitleBeginOffset, ck2net::kRealmTitleEndOffset) &&
              StandInVectorPush(demesne, g_containerTitleA, g_realm,
                                ck2net::kRealmTitleBeginOffset, ck2net::kRealmTitleEndOffset),
          "the remove vector takes four counties");
    Check(ck2net::CharacterContainerStep(g_character, ck2net::kContainerDemesneProvinces, 0,
                                         &provinceElement) == 4 &&
              reinterpret_cast<std::uintptr_t>(provinceElement) == 12,
          "remove: step 0 before the erase is province 12");
    Check(ck2net::CharacterContainerStep(g_character, ck2net::kContainerDemesneProvinces, 1,
                                         &provinceElement) == 4 &&
              reinterpret_cast<std::uintptr_t>(provinceElement) == 3,
          "remove: step 1 before the erase is province 3");
    StandInVectorErase(demesne, 0, g_realm, ck2net::kRealmTitleBeginOffset,
                       ck2net::kRealmTitleEndOffset);
    demesne.storage[3] = g_containerTitleA;
    Check(ck2net::CharacterContainerCount(g_character, ck2net::kContainerDemesneProvinces) == 3,
          "a removal mid-walk shrinks the demesne count");
    Check(ck2net::CharacterContainerStep(g_character, ck2net::kContainerDemesneProvinces, 2,
                                         &provinceElement) == 3 &&
              reinterpret_cast<std::uintptr_t>(provinceElement) == 12,
          "remove: step 2 is the county that moved into the tail");
    Check(ck2net::CharacterContainerStep(g_character, ck2net::kContainerDemesneProvinces, 3,
                                         &provinceElement) == 3 &&
              provinceElement == nullptr,
          "remove: the stale slot behind the live end is never visited");

    Check(ck2net::CharacterContainerCount(nullptr, ck2net::kContainerDemesneProvinces) == 0 &&
              ck2net::CharacterContainerStep(nullptr, ck2net::kContainerDemesneProvinces, 0,
                                             &provinceElement) == 0,
          "a null character has no demesne provinces");
    Place(g_record, ck2net::kRecordRealmWrapperOffset, static_cast<void*>(nullptr));
    Check(ck2net::CharacterContainerCount(g_character, ck2net::kContainerDemesneProvinces) == 0,
          "a character with no realm has no demesne provinces");
    Place(g_record, ck2net::kRecordRealmWrapperOffset, static_cast<void*>(g_realmWrapper));

    StandInVectorFree(demesne);
}


std::uintptr_t g_triggerVtable[17];
std::uintptr_t g_customTooltipVtable[15];
std::uintptr_t g_hiddenTooltipVtable[15];
std::uintptr_t g_triggerCustomTooltipVtable[17];

}  // namespace ck2net_test
