#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

namespace {

void* g_setRoot = nullptr;
void* g_setPrev = nullptr;

alignas(16) unsigned char g_setSubject[0x1F0];
alignas(16) unsigned char g_setSubjectRecord[0xD70];
alignas(16) unsigned char g_setFather[0x1F0];
alignas(16) unsigned char g_setMother[0x1F0];
alignas(16) unsigned char g_setSiblingA[0x1F0];
alignas(16) unsigned char g_setSiblingARecord[0xD70];
alignas(16) unsigned char g_setSiblingB[0x1F0];
alignas(16) unsigned char g_setSiblingBRecord[0xD70];
alignas(16) unsigned char g_setSiblingC[0x1F0];
alignas(16) unsigned char g_setSiblingCRecord[0xD70];
alignas(16) unsigned char g_setSiblingUnborn[0x1F0];
alignas(16) unsigned char g_setSiblingUnbornRecord[0xD70];

alignas(16) unsigned char g_setDynasty[0x1A0];
alignas(16) unsigned char g_setUncle[0x1F0];
alignas(16) unsigned char g_setUncleRecord[0xD70];
alignas(16) unsigned char g_setDeadUncle[0x1F0];
alignas(16) unsigned char g_setDeadUncleRecord[0xD70];

alignas(16) unsigned char g_setRealm[0x300];
alignas(16) unsigned char g_setRealmWrapper[0x20];
alignas(16) unsigned char g_setCourtRealm[0x300];
alignas(16) unsigned char g_setCourtRealmWrapper[0x20];
alignas(16) unsigned char g_setLordRealm[0x300];
alignas(16) unsigned char g_setLordRealmWrapper[0x20];
alignas(16) unsigned char g_setCourtHead[0x1F0];
alignas(16) unsigned char g_setCourtHeadRecord[0xD70];
alignas(16) unsigned char g_setLord[0x1F0];
alignas(16) unsigned char g_setLordRecord[0xD70];

alignas(16) unsigned char g_setCourtierRoot[0x1F0];
alignas(16) unsigned char g_setCourtierA[0x1F0];
alignas(16) unsigned char g_setCourtierB[0x1F0];
alignas(16) unsigned char g_setCourtierC[0x1F0];
alignas(16) unsigned char g_setCourtierD[0x1F0];
alignas(16) unsigned char g_setLordCourtier[0x1F0];
alignas(16) unsigned char g_setVassalA[0x1F0];
alignas(16) unsigned char g_setVassalPlayer[0x1F0];
alignas(16) unsigned char g_setVassalPlayerRecord[0xD70];
alignas(16) unsigned char g_setVassalSelf[0x1F0];
alignas(16) unsigned char g_setVassalSelfRecord[0xD70];
alignas(16) unsigned char g_setTitle[0x20];

void* g_fatherChildren[4] = {&g_setSubject, &g_setSiblingA, &g_setSiblingB, &g_setSiblingUnborn};
void* g_motherChildren[2] = {&g_setSiblingA, &g_setSiblingC};
void* g_dynastyMembers[3] = {&g_setSubject, &g_setUncle, &g_setDeadUncle};
void* g_realmCourt[3] = {&g_setSubject, &g_setCourtierRoot, &g_setCourtierA};
void* g_realmTitles[1] = {&g_setTitle};
void* g_realmLords[1] = {&g_setLord};
void* g_lordCourt[1] = {&g_setLordCourtier};
void* g_courtFirst[2] = {&g_setCourtierB, &g_setCourtierC};
void* g_courtSecond[1] = {&g_setCourtierD};
void* g_vassals[3] = {&g_setVassalA, &g_setVassalPlayer, &g_setVassalSelf};
void* g_noItems[1] = {nullptr};

std::int32_t g_setNow = 0;

void FillSetCharacter(unsigned char* character, unsigned char* record, std::uint32_t id) {
    std::memset(character, 0, 0x1F0);
    Place(character, ck2net::kCharacterValidityFlagsOffset,
          static_cast<unsigned char>(ck2net::kCharacterValidBit));
    Place(character, ck2net::kCharacterIdOffset, id);
    if (record != nullptr) {
        std::memset(record, 0, 0xD70);
        Place(character, ck2net::kCharacterRecordOffset, static_cast<void*>(record));
    }
    Place(character, ck2net::kCharacterBirthDateOffset, g_setNow - 1000);
    Place(character, ck2net::kCharacterDeathDateOffset, g_setNow + 1000);
}

void PublishRealm(unsigned char* realm, unsigned char* wrapper) {
    std::memset(realm, 0, 0x300);
    std::memset(wrapper, 0, 0x20);
    Place(wrapper, ck2net::kRealmWrapperObjectOffset, static_cast<void*>(realm));
}

void SetPair(unsigned char* base, std::size_t beginOffset, std::size_t endOffset, void** items,
             int count) {
    Place(base, beginOffset, static_cast<void*>(items));
    Place(base, endOffset, static_cast<void*>(items + count));
}

void FillSetFixtures() {
    SetWorldDate(1000, 0);
    g_setNow = Placed<std::int32_t>(g_world, ck2net::kWorldDateOffset);

    FillSetCharacter(g_setSubject, g_setSubjectRecord, 900);
    FillSetCharacter(g_setFather, nullptr, 901);
    FillSetCharacter(g_setMother, nullptr, 902);
    FillSetCharacter(g_setSiblingA, g_setSiblingARecord, 903);
    FillSetCharacter(g_setSiblingB, g_setSiblingBRecord, 904);
    FillSetCharacter(g_setSiblingC, g_setSiblingCRecord, 905);
    FillSetCharacter(g_setSiblingUnborn, g_setSiblingUnbornRecord, 906);
    Place(g_setSiblingUnborn, ck2net::kCharacterBirthDateOffset, g_setNow + 500);

    const unsigned char dead = ck2net::kRecordSecondFlagBit;
    Place(g_setSiblingBRecord, ck2net::kRecordSecondFlagsOffset, dead);

    SetPair(g_setFather, ck2net::kCharacterChildBeginOffset, ck2net::kCharacterChildEndOffset,
            g_fatherChildren, 3);
    SetPair(g_setMother, ck2net::kCharacterChildBeginOffset, ck2net::kCharacterChildEndOffset,
            g_motherChildren, 2);
    Place(g_setSubject, ck2net::kCharacterFatherOffset, static_cast<void*>(g_setFather));
    Place(g_setSubject, ck2net::kCharacterMotherOffset, static_cast<void*>(g_setMother));

    std::memset(g_setDynasty, 0, sizeof(g_setDynasty));
    FillSetCharacter(g_setUncle, g_setUncleRecord, 907);
    FillSetCharacter(g_setDeadUncle, g_setDeadUncleRecord, 908);
    Place(g_setDeadUncleRecord, ck2net::kRecordSecondFlagsOffset, dead);
    SetPair(g_setDynasty, ck2net::kDynastyMemberBeginOffset, ck2net::kDynastyMemberEndOffset,
            g_dynastyMembers, 3);
    Place(g_setSubject, ck2net::kCharacterDynastyOffset, static_cast<void*>(g_setDynasty));

    PublishRealm(g_setRealm, g_setRealmWrapper);
    Place(g_setSubjectRecord, ck2net::kRecordRealmWrapperOffset,
          static_cast<void*>(g_setRealmWrapper));
    FillSetCharacter(g_setCourtierRoot, nullptr, 910);
    FillSetCharacter(g_setCourtierA, nullptr, 911);
    SetPair(g_setRealm, ck2net::kRealmCourtierBeginOffset, ck2net::kRealmCourtierEndOffset,
            g_realmCourt, 3);
    SetPair(g_setRealm, ck2net::kRealmTitleBeginOffset, ck2net::kRealmTitleEndOffset, g_realmTitles,
            1);
    FillSetCharacter(g_setLord, g_setLordRecord, 912);
    SetPair(g_setRealm, ck2net::kRealmLordBeginOffset, ck2net::kRealmLordEndOffset, g_realmLords, 1);
    PublishRealm(g_setLordRealm, g_setLordRealmWrapper);
    Place(g_setLordRecord, ck2net::kRecordRealmWrapperOffset,
          static_cast<void*>(g_setLordRealmWrapper));
    FillSetCharacter(g_setLordCourtier, nullptr, 913);
    SetPair(g_setLordRealm, ck2net::kRealmCourtierBeginOffset,
            ck2net::kRealmCourtierEndOffset, g_lordCourt, 1);

    FillSetCharacter(g_setCourtHead, g_setCourtHeadRecord, 914);
    Place(g_setSubject, ck2net::kCharacterCourtHeadOffset, static_cast<void*>(g_setCourtHead));
    PublishRealm(g_setCourtRealm, g_setCourtRealmWrapper);
    Place(g_setCourtHeadRecord, ck2net::kRecordRealmWrapperOffset,
          static_cast<void*>(g_setCourtRealmWrapper));
    FillSetCharacter(g_setCourtierB, nullptr, 915);
    FillSetCharacter(g_setCourtierC, nullptr, 916);
    FillSetCharacter(g_setCourtierD, nullptr, 917);
    SetPair(g_setCourtRealm, ck2net::kRealmCourtierBeginOffset,
            ck2net::kRealmCourtierEndOffset, g_courtFirst, 2);
    SetPair(g_setCourtRealm, ck2net::kRealmCourtSecondBeginOffset,
            ck2net::kRealmCourtSecondEndOffset, g_courtSecond, 1);

    FillSetCharacter(g_setVassalA, nullptr, 918);
    FillSetCharacter(g_setVassalPlayer, g_setVassalPlayerRecord, 919);
    Place(g_setVassalPlayerRecord, ck2net::kRecordFlagsOffset,
          static_cast<unsigned char>(ck2net::kRecordPlayerBit));
    Place(g_setVassalPlayer, ck2net::kCharacterCourtLinkOffset,
          static_cast<void*>(g_setCourtHead));
    FillSetCharacter(g_setVassalSelf, g_setVassalSelfRecord, 920);
    Place(g_setVassalSelfRecord, ck2net::kRecordFlagsOffset,
          static_cast<unsigned char>(ck2net::kRecordPlayerBit));
    Place(g_setVassalSelf, ck2net::kCharacterCourtLinkOffset,
          static_cast<void*>(g_setVassalSelf));
    SetPair(g_setCourtRealm, ck2net::kRealmVassalBeginOffset, ck2net::kRealmVassalEndOffset,
            g_vassals, 3);
}

int SetCount(void* character, int kind) {
    return ck2net::CharacterContainerCount(character, kind);
}

void* SetStep(void* character, int kind, int index, int& count) {
    void* element = nullptr;
    count = ck2net::CharacterContainerStep(character, kind, index, &element);
    return element;
}

}  // namespace

void* __cdecl StandInContextCharacter(int slot) {
    if (slot == ck2net::kContextSlotRoot) return g_setRoot;
    if (slot == ck2net::kContextSlotPrev) return g_setPrev;
    return nullptr;
}

void RunSetWalkTests() {
    std::printf("\n[grouping sets: any_sibling, any_dynasty_member, any_realm_character, "
                "any_courtier_or_vassal]\n");
    FillSetFixtures();
    void* subject = g_setSubject;
    g_setRoot = nullptr;
    g_setPrev = nullptr;

    int count = SetCount(subject, ck2net::kContainerSiblings);
    Check(count == 2,
          "Siblings: the duplicate child counts once, the dead and unborn ones not at all");
    Check(SetStep(subject, ck2net::kContainerSiblings, 0, count) == g_setSiblingA && count == 2,
          "Siblings step 0 is the father's first living child");
    Check(SetStep(subject, ck2net::kContainerSiblings, 1, count) == g_setSiblingC && count == 2,
          "Siblings step 1 is the mother's child, so both parents' vectors were walked");
    Check(SetStep(subject, ck2net::kContainerSiblings, 2, count) == nullptr && count == 2,
          "Siblings step 2 is past the end");

    SetPair(g_setFather, ck2net::kCharacterChildBeginOffset, ck2net::kCharacterChildEndOffset,
            g_fatherChildren, 4);
    Check(SetCount(subject, ck2net::kContainerSiblings) == 2,
          "Siblings: a child born after the world date is not offered");
    SetPair(g_setFather, ck2net::kCharacterChildBeginOffset, ck2net::kCharacterChildEndOffset,
            g_fatherChildren, 3);

    Check(SetCount(subject, ck2net::kContainerDynastyMembers) == 1,
          "DynastyMembers: one living member remains once self and the dead one drop out");
    Check(SetStep(subject, ck2net::kContainerDynastyMembers, 0, count) == g_setUncle &&
              count == 1,
          "DynastyMembers step 0 is the living uncle");

    g_setRoot = g_setCourtierRoot;
    Check(SetCount(subject, ck2net::kContainerRealmCharacters) == 4,
          "RealmCharacters: the root is no longer excluded, and the receiver is in the set");
    Check(SetStep(subject, ck2net::kContainerRealmCharacters, 0, count) == subject && count == 4,
          "RealmCharacters step 0 is the character itself, which script's root exclusion hides");
    Check(SetStep(subject, ck2net::kContainerRealmCharacters, 1, count) == g_setCourtierRoot &&
              count == 4,
          "RealmCharacters step 1 is the character the script's root points at");
    Check(SetStep(subject, ck2net::kContainerRealmCharacters, 2, count) == g_setCourtierA &&
              count == 4,
          "RealmCharacters step 2 is the other courtier of the subject's own realm");
    Check(SetStep(subject, ck2net::kContainerRealmCharacters, 3, count) == g_setLordCourtier &&
              count == 4,
          "RealmCharacters step 3 is the realm lord's courtier, so the second level was walked");

    SetPair(g_setRealm, ck2net::kRealmTitleBeginOffset, ck2net::kRealmTitleEndOffset, g_noItems, 0);
    Check(SetCount(subject, ck2net::kContainerRealmCharacters) == 2,
          "RealmCharacters: an untitled character walks the court head's realm instead");
    Check(SetStep(subject, ck2net::kContainerRealmCharacters, 0, count) == g_setCourtierB &&
              count == 2,
          "RealmCharacters fallback step 0 is the court head's first courtier");
    SetPair(g_setRealm, ck2net::kRealmTitleBeginOffset, ck2net::kRealmTitleEndOffset, g_realmTitles,
            1);

    g_setPrev = g_setCourtierB;
    Check(SetCount(subject, ck2net::kContainerCourtiers) == 3,
          "Courtiers: prev is not excluded (a receiver has no enclosing scope), both vectors walk");
    Check(SetStep(subject, ck2net::kContainerCourtiers, 0, count) == g_setCourtierB && count == 3,
          "Courtiers step 0 is the courtier the script's prev points at");
    Check(SetStep(subject, ck2net::kContainerCourtiers, 1, count) == g_setCourtierC && count == 3,
          "Courtiers step 1 is the first vector's survivor");
    Check(SetStep(subject, ck2net::kContainerCourtiers, 2, count) == g_setCourtierD && count == 3,
          "Courtiers step 2 is the second vector's member");

    Check(SetCount(subject, ck2net::kContainerCourtiersOrVassals) == 5,
          "CourtiersOrVassals: three courtiers and two vassals, prev not excluded and the player "
          "vassal whose link is the court head dropped");
    Check(SetStep(subject, ck2net::kContainerCourtiersOrVassals, 3, count) == g_setVassalA &&
              count == 5,
          "CourtiersOrVassals step 3 is the plain vassal");
    Check(SetStep(subject, ck2net::kContainerCourtiersOrVassals, 4, count) == g_setVassalSelf &&
              count == 5,
          "CourtiersOrVassals step 4 is the player vassal whose link is itself");

    SetPair(g_setCourtRealm, ck2net::kRealmCourtierBeginOffset, ck2net::kRealmCourtierEndOffset,
            g_noItems, 0);
    SetPair(g_setCourtRealm, ck2net::kRealmCourtSecondBeginOffset,
            ck2net::kRealmCourtSecondEndOffset, g_noItems, 0);
    SetPair(g_setCourtRealm, ck2net::kRealmVassalBeginOffset, ck2net::kRealmVassalEndOffset,
            g_noItems, 0);
    Check(SetCount(subject, ck2net::kContainerCourtiers) == 0 &&
              SetCount(subject, ck2net::kContainerCourtiersOrVassals) == 0,
          "an empty court is 0 for both the courtier walk and the union");
    Check(SetStep(subject, ck2net::kContainerCourtiersOrVassals, 0, count) == nullptr &&
              count == 0,
          "step 0 of an empty union is no element and a count of 0");

    Place(subject, ck2net::kCharacterValidityFlagsOffset, static_cast<unsigned char>(0));
    Check(SetCount(subject, ck2net::kContainerSiblings) == 0 &&
              SetCount(subject, ck2net::kContainerRealmCharacters) == 0 &&
              SetCount(subject, ck2net::kContainerCourtiers) == 0,
          "a destroyed character answers 0 for every grouping set");
    Place(subject, ck2net::kCharacterValidityFlagsOffset,
          static_cast<unsigned char>(ck2net::kCharacterValidBit));

    Check(SetCount(subject, ck2net::kContainerCount) == -1,
          "the set after the last kind is refused, not answered as empty");
    g_setRoot = nullptr;
    g_setPrev = nullptr;
}

}  // namespace ck2net_test
