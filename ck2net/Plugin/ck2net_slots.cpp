#include "ck2net_internal.h"

namespace ck2net_internal {

const char* SlotName(int slot) {
    switch (slot) {
        case kSlotGetId: return "GetId";
        case kSlotIsValid: return "IsValid";
        case kSlotAge: return "GetAge";
        case kSlotPiety: return "GetPiety";
        case kSlotWealth: return "GetWealth";
        case kSlotPrestige: return "GetPrestige";
        case kSlotLanded: return "IsLanded";
        case kSlotInCommand: return "InCommand";
        case kSlotHasTrait: return "HasTrait";
        case kSlotHasFlag: return "HasFlag";
        case kSlotHasVariable: return "HasVariable";
        case kSlotGetVariable: return "GetVariable";
        case kSlotAddVariable: return "AddVariable";
        case kSlotSetVariable: return "SetVariable";
        case kSlotAddTrait: return "AddTrait";
        case kSlotSetFlag: return "SetFlag";
        case kSlotSetWealth: return "SetWealth";
        case kSlotOpinion: return "OpinionOf";
        case kSlotRandom: return "Random";
        case kSlotCheck: return "Check";
        case kSlotDo: return "Do";
        case kSlotRoot: return "Root";
        case kSlotFrom: return "From";
        case kSlotPrev: return "Prev";
        case kSlotClearFlag: return "ClearFlag";
        case kSlotLearning: return "GetLearning";
        case kSlotMartial: return "GetMartial";
        case kSlotDiplomacy: return "GetDiplomacy";
        case kSlotStewardship: return "GetStewardship";
        case kSlotIntrigue: return "GetIntrigue";
        case kSlotTier: return "GetTier";
        case kSlotHasLaw: return "HasLaw";
        case kSlotTraitSet: return "TraitSet";
        case kSlotRemoveTrait: return "RemoveTrait";
        case kSlotTraitNamed: return "TraitNamed";
        case kSlotHasTraitId: return "HasTraitId";
        case kSlotReligionId: return "ReligionId";
        case kSlotMarried: return "IsMarried";
        case kSlotSameSex: return "SameSex";
        case kSlotOppositeSex: return "IsOppositeSex";
        case kSlotAi: return "IsAi";
        case kSlotHasHeresies: return "HasHeresies";
        case kSlotHasDlc: return "HasDlc";
        case kSlotHasGameRule: return "HasGameRule";
        case kSlotIsFriend: return "IsFriend";
        case kSlotIsRival: return "IsRival";
        case kSlotIsSibling: return "IsSibling";
        case kSlotIsLiegeOrAbove: return "IsLiegeOrAbove";
        case kSlotIsAtLocation: return "IsAtLocation";
        case kSlotIsAlive: return "IsAlive";
        case kSlotIsPowerfulVassal: return "IsPowerfulVassal";
        case kSlotLocationProvince: return "LocationProvince";
        case kSlotIsLover: return "IsLover";
        case kSlotIsFemale: return "IsFemale";
        case kSlotIsPatrician: return "IsPatrician";
        case kSlotIsHeretic: return "IsHeretic";
        case kSlotIsCloseRelative: return "IsCloseRelative";
        case kSlotIsMotherOf: return "IsMotherOf";
        case kSlotPrisoner: return "Prisoner";
        case kSlotAddFertility: return "AddFertility";
        case kSlotAddMilitaryTechPoints: return "AddMilitaryTechPoints";
        case kSlotAddEconomyTechPoints: return "AddEconomyTechPoints";
        case kSlotAddCultureTechPoints: return "AddCultureTechPoints";
        case kSlotDeath: return "Death";
        case kSlotGiveNickname: return "GiveNickname";
        case kSlotAddProvinceModifier: return "AddProvinceModifier";
        case kSlotRemoveProvinceModifier: return "RemoveProvinceModifier";
        case kSlotCreateCharacter: return "CreateCharacter";
        case kSlotSocietyMemberOf: return "SocietyMemberOf";
        case kSlotSocietyRank: return "SocietyRank";
        case kSlotSocietyRankIs: return "SocietyRankIs";
        case kSlotProvinceCulture: return "ProvinceCulture";
        case kSlotProvinceReligion: return "ProvinceReligion";
        case kSlotSetCulture: return "SetCulture";
        case kSlotSetReligion: return "SetReligion";
        case kSlotAbdicate: return "Abdicate";
        case kSlotBanish: return "Banish";
        case kSlotHasGlobalFlag: return "HasGlobalFlag";
        case kSlotSetGlobalFlag: return "SetGlobalFlag";
        case kSlotClearGlobalFlag: return "ClearGlobalFlag";
        case kSlotFlagDaysLeft: return "FlagDaysLeft";
        case kSlotSetTimedFlag: return "SetTimedFlag";
        case kSlotReduceFlagDays: return "ReduceFlagDays";
        case kSlotExtendFlagDays: return "ExtendFlagDays";
        case kSlotHasArtifact: return "HasArtifact";
        case kSlotAddArtifact: return "AddArtifact";
        case kSlotDestroyArtifact: return "DestroyArtifact";
        case kSlotArtifactSet: return "ArtifactSet";
        default: return "?";
    }
}

// An unwired entry fails closed: INT_MIN fails every "> 0" and "== id" test, so a trigger
// cannot pass by accident; GetVariable answers 0 because 0 is its documented answer for an absent name.
// The Q15 getter answers INT64_MIN for the same reason at 64-bit range.
constexpr int kNotWiredInt = INT_MIN;
constexpr std::int64_t kNotWiredLong = INT64_MIN;

void NotWired(int slot, const char* answer) {
    if (slot >= 0 && slot < kSlotCount && !g_slotSaid[slot]) {
        g_slotSaid[slot] = true;
        Log(2, "table entry %s is not wired in this build - it answers %s, not data",
            SlotName(slot), answer);
    }
}

int __cdecl StubGetId(void*) { NotWired(kSlotGetId, "INT_MIN"); return kNotWiredInt; }
unsigned char __cdecl StubIsValid(void*) { NotWired(kSlotIsValid, "false"); return 0; }
int __cdecl StubGetAge(void*) { NotWired(kSlotAge, "INT_MIN"); return kNotWiredInt; }
int __cdecl StubGetPiety(void*) { NotWired(kSlotPiety, "INT_MIN"); return kNotWiredInt; }
std::int64_t __cdecl StubGetWealth(void*) { NotWired(kSlotWealth, "INT64_MIN"); return kNotWiredLong; }
int __cdecl StubGetPrestige(void*) { NotWired(kSlotPrestige, "INT_MIN"); return kNotWiredInt; }
unsigned char __cdecl StubIsLanded(void*) { NotWired(kSlotLanded, "false"); return 0; }
unsigned char __cdecl StubMarried(void*) { NotWired(kSlotMarried, "false"); return 0; }
unsigned char __cdecl StubSameSex(void*, void*) { NotWired(kSlotSameSex, "false"); return 0; }
unsigned char __cdecl StubOppositeSex(void*, void*) {
    NotWired(kSlotOppositeSex, "false");
    return 0;
}
unsigned char __cdecl StubAi(void*) { NotWired(kSlotAi, "false"); return 0; }
unsigned char __cdecl StubHasHeresies(void*) {
    NotWired(kSlotHasHeresies, "false");
    return 0;
}
unsigned char __cdecl StubHasDlc(void*, const char*) {
    NotWired(kSlotHasDlc, "false");
    return 0;
}
unsigned char __cdecl StubHasGameRule(void*, const char*, const char*) {
    NotWired(kSlotHasGameRule, "false");
    return 0;
}
unsigned char __cdecl StubIsFriend(void*, void*) {
    NotWired(kSlotIsFriend, "false");
    return 0;
}
unsigned char __cdecl StubIsRival(void*, void*) {
    NotWired(kSlotIsRival, "false");
    return 0;
}
unsigned char __cdecl StubIsSibling(void*, void*) {
    NotWired(kSlotIsSibling, "false");
    return 0;
}
unsigned char __cdecl StubIsLiegeOrAbove(void*, void*) {
    NotWired(kSlotIsLiegeOrAbove, "false");
    return 0;
}
unsigned char __cdecl StubIsAtLocation(void*, int) {
    NotWired(kSlotIsAtLocation, "false");
    return 0;
}
unsigned char __cdecl StubIsAlive(void*) {
    NotWired(kSlotIsAlive, "false");
    return 0;
}
unsigned char __cdecl StubIsPowerfulVassal(void*) {
    NotWired(kSlotIsPowerfulVassal, "false");
    return 0;
}
int __cdecl StubLocationProvince(void*) {
    NotWired(kSlotLocationProvince, "-1");
    return -1;
}
unsigned char __cdecl StubIsLover(void*, void*) {
    NotWired(kSlotIsLover, "false");
    return 0;
}
unsigned char __cdecl StubIsFemale(void*) {
    NotWired(kSlotIsFemale, "false");
    return 0;
}
unsigned char __cdecl StubIsPatrician(void*) {
    NotWired(kSlotIsPatrician, "false");
    return 0;
}
unsigned char __cdecl StubIsHeretic(void*) {
    NotWired(kSlotIsHeretic, "false");
    return 0;
}
unsigned char __cdecl StubIsCloseRelative(void*, void*) {
    NotWired(kSlotIsCloseRelative, "false");
    return 0;
}
unsigned char __cdecl StubIsMotherOf(void*, void*) {
    NotWired(kSlotIsMotherOf, "false");
    return 0;
}
unsigned char __cdecl StubHasMinorTitle(void*, const char*) {
    NotWired(kSlotHasMinorTitle, "false");
    return 0;
}
unsigned char __cdecl StubHasJobTitle(void*, const char*) {
    NotWired(kSlotHasJobTitle, "false");
    return 0;
}
unsigned char __cdecl StubHasPlot(void*, const char*) {
    NotWired(kSlotHasPlot, "false");
    return 0;
}
int __cdecl StubNumOfCountTitles(void*) {
    NotWired(kSlotNumOfCountTitles, "0");
    return 0;
}
unsigned char __cdecl StubPrisoner(void*) { NotWired(kSlotPrisoner, "false"); return 0; }
unsigned char __cdecl StubSocietyMemberOf(void*, const char*) {
    NotWired(kSlotSocietyMemberOf, "false");
    return 0;
}
int __cdecl StubSocietyRank(void*) { NotWired(kSlotSocietyRank, "INT_MIN"); return kNotWiredInt; }
unsigned char __cdecl StubSocietyRankIs(void*, const char*, int) {
    NotWired(kSlotSocietyRankIs, "false");
    return 0;
}
int __cdecl StubProvinceCulture(int, void** outObject) {
    NotWired(kSlotProvinceCulture, "no culture");
    if (outObject != nullptr) *outObject = nullptr;
    return 0;
}
int __cdecl StubProvinceReligion(int, int* outId, void** outObject, void** outGroup) {
    NotWired(kSlotProvinceReligion, "no religion");
    if (outId != nullptr) *outId = -1;
    if (outObject != nullptr) *outObject = nullptr;
    if (outGroup != nullptr) *outGroup = nullptr;
    return 0;
}
unsigned char __cdecl StubSetCulture(void*, void*) {
    NotWired(kSlotSetCulture, "a no-op");
    return 0;
}
unsigned char __cdecl StubSetReligion(void*, void*) {
    NotWired(kSlotSetReligion, "a no-op");
    return 0;
}
unsigned char __cdecl StubAbdicate(void*, unsigned char) {
    NotWired(kSlotAbdicate, "a no-op");
    return 0;
}
unsigned char __cdecl StubBanish(void*) {
    NotWired(kSlotBanish, "a no-op");
    return 0;
}
unsigned char __cdecl StubAddFertility(void*, int) {
    NotWired(kSlotAddFertility, "a no-op");
    return 0;
}
unsigned char __cdecl StubAddMilitaryTechPoints(void*, int) {
    NotWired(kSlotAddMilitaryTechPoints, "a no-op");
    return 0;
}
unsigned char __cdecl StubAddEconomyTechPoints(void*, int) {
    NotWired(kSlotAddEconomyTechPoints, "a no-op");
    return 0;
}
unsigned char __cdecl StubAddCultureTechPoints(void*, int) {
    NotWired(kSlotAddCultureTechPoints, "a no-op");
    return 0;
}
unsigned char __cdecl StubDeath(void*, const char*, void*) {
    NotWired(kSlotDeath, "a no-op");
    return 0;
}
unsigned char __cdecl StubGiveNickname(void*, const char*) {
    NotWired(kSlotGiveNickname, "a no-op");
    return 0;
}
unsigned char __cdecl StubAddProvinceModifier(int, const char*, int) {
    NotWired(kSlotAddProvinceModifier, "a no-op");
    return 0;
}
unsigned char __cdecl StubRemoveProvinceModifier(int, const char*) {
    NotWired(kSlotRemoveProvinceModifier, "a no-op");
    return 0;
}
void* __cdecl StubCreateCharacter(void*, const ck2net::CreateCharacterSpec*) {
    NotWired(kSlotCreateCharacter, "no character");
    return nullptr;
}
unsigned char __cdecl StubInCommand(void*) { NotWired(kSlotInCommand, "false"); return 0; }
unsigned char __cdecl StubHasTrait(void*, const char*) { NotWired(kSlotHasTrait, "false"); return 0; }
unsigned char __cdecl StubHasFlag(void*, const char*) { NotWired(kSlotHasFlag, "false"); return 0; }
unsigned char __cdecl StubHasVariable(void*, const char*) {
    NotWired(kSlotHasVariable, "false");
    return 0;
}
// 0, not INT_MIN: docs/ABI.md item 7 promises 0 for an unset name (0x140B01DA0#L37-L41).
int __cdecl StubGetVariable(void*, const char*) {
    NotWired(kSlotGetVariable, "0");
    return 0;
}
void __cdecl StubAddVariable(void*, const char*, int) { NotWired(kSlotAddVariable, "a no-op"); }
void __cdecl StubSetVariable(void*, const char*, int) { NotWired(kSlotSetVariable, "a no-op"); }
void __cdecl StubAddTrait(void*, const char*) { NotWired(kSlotAddTrait, "a no-op"); }
void __cdecl StubSetFlag(void*, const char*) { NotWired(kSlotSetFlag, "a no-op"); }
void __cdecl StubClearFlag(void*, const char*) { NotWired(kSlotClearFlag, "a no-op"); }
unsigned char __cdecl StubHasGlobalFlag(const char*) {
    NotWired(kSlotHasGlobalFlag, "false");
    return 0;
}
void __cdecl StubSetGlobalFlag(const char*) { NotWired(kSlotSetGlobalFlag, "a no-op"); }
void __cdecl StubClearGlobalFlag(const char*) { NotWired(kSlotClearGlobalFlag, "a no-op"); }
unsigned char __cdecl StubFlagDaysLeft(void*, const char*, int* outDays) {
    if (outDays != nullptr) *outDays = -2;
    NotWired(kSlotFlagDaysLeft, "no days");
    return 0;
}
void __cdecl StubSetTimedFlag(void*, const char*, int) {
    NotWired(kSlotSetTimedFlag, "a no-op");
}
int __cdecl StubReduceFlagDays(void*, const char*, int, int*) {
    NotWired(kSlotReduceFlagDays, "0");
    return 0;
}
int __cdecl StubExtendFlagDays(void*, const char*, int, int*) {
    NotWired(kSlotExtendFlagDays, "0");
    return 0;
}
unsigned char __cdecl StubHasArtifact(void*, const char*) {
    NotWired(kSlotHasArtifact, "false");
    return 0;
}
unsigned char __cdecl StubAddArtifact(void*, const char*) {
    NotWired(kSlotAddArtifact, "a no-op");
    return 0;
}
unsigned char __cdecl StubDestroyArtifact(void*, const char*) {
    NotWired(kSlotDestroyArtifact, "a no-op");
    return 0;
}
int __cdecl StubArtifactSet(void*, int, int* outId, char* outName, int nameCapacity,
                            unsigned char* outActive, unsigned char* outEquipped) {
    if (outId != nullptr) *outId = -1;
    if (outName != nullptr && nameCapacity > 0) outName[0] = '\0';
    if (outActive != nullptr) *outActive = 0;
    if (outEquipped != nullptr) *outEquipped = 0;
    NotWired(kSlotArtifactSet, "no set");
    return -1;
}
void __cdecl StubSetWealth(void*, double) { NotWired(kSlotSetWealth, "a no-op"); }
int __cdecl StubOpinionOf(void*, void*) { NotWired(kSlotOpinion, "INT_MIN"); return kNotWiredInt; }
unsigned char __cdecl StubCheck(void*, const char*) { NotWired(kSlotCheck, "false"); return 0; }
void __cdecl StubDo(void*, const char*) { NotWired(kSlotDo, "a no-op"); }
// Root/From/Prev answer from the clause context, so they have no g_characterWired slot.
int __cdecl StubGetLearning(void*) { NotWired(kSlotLearning, "0"); return 0; }
int __cdecl StubGetMartial(void*) { NotWired(kSlotMartial, "0"); return 0; }
int __cdecl StubGetDiplomacy(void*) { NotWired(kSlotDiplomacy, "0"); return 0; }
int __cdecl StubGetStewardship(void*) { NotWired(kSlotStewardship, "0"); return 0; }
int __cdecl StubGetIntrigue(void*) { NotWired(kSlotIntrigue, "0"); return 0; }
int __cdecl StubGetTier(void*) { NotWired(kSlotTier, "0"); return 0; }
unsigned char __cdecl StubHasLaw(void*, const char*) {
    NotWired(kSlotHasLaw, "false");
    return 0;
}
int __cdecl StubTraitSet(void*, int, int* outId) {
    NotWired(kSlotTraitSet, "0");
    if (outId != nullptr) *outId = -1;
    return 0;
}
void __cdecl StubRemoveTrait(void*, const char*) { NotWired(kSlotRemoveTrait, "a no-op"); }

int __cdecl StubTraitNamed(const char*, int* outId, void** outTrait) {
    NotWired(kSlotTraitNamed, "no id");
    if (outId != nullptr) *outId = -1;
    if (outTrait != nullptr) *outTrait = nullptr;
    return 0;
}
unsigned char __cdecl StubHasTraitId(void*, int) {
    NotWired(kSlotHasTraitId, "false");
    return 0;
}
int __cdecl StubReligionId(void*) {
    NotWired(kSlotReligionId, "-1");
    return -1;
}

bool g_worldSaid = false;

void WorldNotWired() {
    if (g_worldSaid) return;
    g_worldSaid = true;
    Log(2, "the world entries are not wired in this build - the id set is empty and ById "
           "answers no character, not a guessed one");
}

int __cdecl StubWorldSourceCount(int, const char*) {
    WorldNotWired();
    return 0;
}

int __cdecl StubWorldSourceStep(int, int, int* outId) {
    WorldNotWired();
    if (outId != nullptr) *outId = -1;
    return 0;
}

int __cdecl StubCharacterById(int, void** outCharacter) {
    WorldNotWired();
    if (outCharacter != nullptr) *outCharacter = nullptr;
    return 0;
}

bool g_religionSaid = false;

void ReligionNotWired() {
    if (g_religionSaid) return;
    g_religionSaid = true;
    Log(2, "the religion entries are not wired in this build - the handles are empty and "
           "every name misses, not data");
}

int __cdecl StubReligionOf(void*, int, int* outId, void** outObject, void** outGroup) {
    ReligionNotWired();
    if (outId != nullptr) *outId = -1;
    if (outObject != nullptr) *outObject = nullptr;
    if (outGroup != nullptr) *outGroup = nullptr;
    return 0;
}

int __cdecl StubReligionName(void*, int, char* buffer, int capacity) {
    ReligionNotWired();
    if (buffer != nullptr && capacity > 0) buffer[0] = '\0';
    return -1;
}

int __cdecl StubReligionNamed(const char*, int, void** outObject) {
    ReligionNotWired();
    if (outObject != nullptr) *outObject = nullptr;
    return 0;
}

bool g_cultureSaid = false;

void CultureNotWired() {
    if (g_cultureSaid) return;
    g_cultureSaid = true;
    Log(2, "the culture entries are not wired in this build - the handle is empty and every "
           "name misses, not data");
}

int __cdecl StubCultureOf(void*, void** outObject) {
    CultureNotWired();
    if (outObject != nullptr) *outObject = nullptr;
    return 0;
}

int __cdecl StubCultureName(void*, char* buffer, int capacity) {
    CultureNotWired();
    if (buffer != nullptr && capacity > 0) buffer[0] = '\0';
    return -1;
}

int __cdecl StubCultureNamed(const char*, void** outObject) {
    CultureNotWired();
    if (outObject != nullptr) *outObject = nullptr;
    return 0;
}

bool g_titlesSaid = false;

void TitlesNotWired() {
    if (g_titlesSaid) return;
    g_titlesSaid = true;
    Log(2, "the title entries are not wired in this build - Get resolves nothing, Name and "
           "Holder are null and Id is -1, not data");
}

int __cdecl StubTitleGet(int, void** outTitle) {
    TitlesNotWired();
    if (outTitle != nullptr) *outTitle = nullptr;
    return 0;
}

int __cdecl StubTitleName(void*, char* buffer, int capacity) {
    TitlesNotWired();
    if (buffer != nullptr && capacity > 0) buffer[0] = '\0';
    return -1;
}

int __cdecl StubTitleId(void*) {
    TitlesNotWired();
    return -1;
}

void* __cdecl StubTitleHolder(void*) {
    TitlesNotWired();
    return nullptr;
}

int __cdecl StubTitleProvince(void*) {
    TitlesNotWired();
    return 0;
}

unsigned char __cdecl StubTitleHasBuilding(void*, const char*) {
    TitlesNotWired();
    return 0;
}

// -1 stays reserved for a container number this build does not know, even on a stub.
bool g_containersSaid = false;

void ContainersNotWired() {
    if (g_containersSaid) return;
    g_containersSaid = true;
    Log(2, "the character's container entries are not wired in this build - Count answers 0 "
           "and every walk is empty, not data");
}

int __cdecl StubContainerCount(void*, int container) {
    ContainersNotWired();
    return container >= 0 && container < ck2net::kContainerCount ? 0 : -1;
}

int __cdecl StubContainerStep(void*, int container, int, void** outElement) {
    ContainersNotWired();
    if (outElement != nullptr) *outElement = nullptr;
    return container >= 0 && container < ck2net::kContainerCount ? 0 : -1;
}

int __cdecl StubTitleRank(void*) {
    ContainersNotWired();
    return 0;
}

// One line, not one per call: the entry is asked from a handle's IsValid, which a body
// can reach in a loop.
bool g_validityScopeSaid = false;

void ValidityScopeNotWired() {
    if (g_validityScopeSaid) return;
    g_validityScopeSaid = true;
    Log(2, "the IsValidScope entry is not wired in this build - every kind answers 0, not "
           "data");
}

unsigned char __cdecl StubIsValidScope(void*, int) {
    ValidityScopeNotWired();
    return 0;
}

// The modifier entries fail closed as false: no modifier is added, removed or reported
// held. One line between them, and never a guessed modifier object.
bool g_modifiersSaid = false;

void ModifiersNotWired() {
    if (g_modifiersSaid) return;
    g_modifiersSaid = true;
    Log(2, "the modifier entries are not wired in this build - Has answers false and Add "
           "and Remove do nothing, not a guessed modifier");
}

unsigned char __cdecl StubHasModifier(void*, const char*) {
    ModifiersNotWired();
    return 0;
}

unsigned char __cdecl StubAddModifier(void*, const char*, int, unsigned char) {
    ModifiersNotWired();
    return 0;
}

unsigned char __cdecl StubRemoveModifier(void*, const char*) {
    ModifiersNotWired();
    return 0;
}

unsigned char __cdecl StubRemoveModifiers(void*) {
    ModifiersNotWired();
    return 0;
}

unsigned char __cdecl StubModifierDaysLeft(void*, const char*, int* outDays) {
    if (outDays != nullptr) *outDays = -2;
    ModifiersNotWired();
    return 0;
}

int __cdecl StubModifierReduceDays(void*, const char*, int, int*) {
    ModifiersNotWired();
    return 0;
}

int __cdecl StubModifierExtendDays(void*, const char*, int, int*) {
    ModifiersNotWired();
    return 0;
}

// InvalidateModifiers fails closed as false: no recalculation is requested. One line, since a
// mod may call it in a loop.
bool g_modifierInvalidateSaid = false;

void ModifierInvalidationNotWired() {
    if (g_modifierInvalidateSaid) return;
    g_modifierInvalidateSaid = true;
    Log(2, "InvalidateModifiers is not wired in this build - nothing is requested, not a "
           "guessed recalculation");
}

unsigned char __cdecl StubInvalidateModifiers(void*) {
    ModifierInvalidationNotWired();
    return 0;
}


std::uint64_t SplitMix64(std::uint64_t& state) {
    state += 0x9E3779B97F4A7C15ull;
    std::uint64_t z = state;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

// me.Random's splitmix64 stream is game-thread only: a concurrent call would break the replay
// contract. The first off-thread call is refused with one line and leaves the state untouched.
bool RefuseRandomOffThread() {
    const unsigned long gameThread = g_gameThreadId.load(std::memory_order_acquire);
    if (gameThread == 0 || gameThread == GetCurrentThreadId()) return false;
    if (!g_randomThreadRefused.exchange(true, std::memory_order_relaxed)) {
        Log(2, "me.Random called off the game thread - refused; the splitmix64 stream is "
               "game-thread only (answering min)");
    }
    return true;
}

void SeedRandom(std::uint64_t seed) {
    if (RefuseRandomOffThread()) return;
    g_randomState = seed;
    g_randomSeeded = true;
}

void SeedRandomOnce(void* character) {
    if (g_randomSeeded) return;
    std::uint64_t seed = kRandomSeedSalt;
    if (character != nullptr && g_characterWired[kSlotGetId]) {
        seed ^= static_cast<std::uint64_t>(
                    static_cast<std::uint32_t>(ck2net::CharacterGetId(character)))
                << 32;
    }
    SeedRandom(seed);
}

// min inclusive, max exclusive, like Random.Next; an empty range answers min.
int __cdecl TableRandom(void* character, int min, int max) {
    if (RefuseRandomOffThread()) return min;
    if (max <= min) {
        if (!g_randomRangeSaid) {
            g_randomRangeSaid = true;
            Log(2, "Random(%d, %d) has an empty range - answering %d", min, max, min);
        }
        return min;
    }
    SeedRandomOnce(character);
    const std::uint64_t span = static_cast<std::uint64_t>(
        static_cast<std::int64_t>(max) - static_cast<std::int64_t>(min));
    const std::uint64_t value = SplitMix64(g_randomState) % span;
    return static_cast<int>(static_cast<std::int64_t>(min) +
                            static_cast<std::int64_t>(value));
}

void ReleaseManagedState(void*) {
// The managed side owns every state handle; this exists only because a clause refuses a state without one.
}

// -> 1 the key table took the body, 0 refused (the caller then releases the state it handed over).
unsigned char RegisterKey(const char* kindName, ck2net::KeyKind kind, const char* name,
                          int valueKind, void* body, void* state) {
    if (name == nullptr || name[0] == '\0') {
        Log(2, "a %s was registered without a name - refused", kindName);
        return 0;
    }
    if (g_currentMod[0] == '\0') {
        Log(2, "%s '%s' registered outside a mod's Configure - refused", kindName, name);
        return 0;
    }

    char key[ck2net::kKeyTextMax + 1];
    const int keyLength = std::snprintf(key, sizeof(key), "%s_%s", g_currentMod, name);
    if (keyLength < 0 || static_cast<std::size_t>(keyLength) >= sizeof(key)) {
        Log(2, "%s '%s' (mod '%s') makes a script key longer than %zu bytes - refused "
               "rather than registering a truncated one",
            kindName, name, g_currentMod, ck2net::kKeyTextMax);
        return 0;
    }

    const char* problem = ck2net::KeyTextProblem(key);
    if (problem != nullptr) {
        Log(2, "%s '%s' (mod '%s') is not a usable script key: '%s' %s", kindName, name,
            g_currentMod, key, problem);
        return 0;
    }

    if (valueKind != CK2NET_VALUE_NONE && valueKind != CK2NET_VALUE_INT &&
        valueKind != CK2NET_VALUE_BOOL && valueKind != CK2NET_VALUE_STRING &&
        valueKind != CK2NET_VALUE_SCOPE) {
        Log(2, "%s '%s' (mod '%s') asks for value kind %d, and this build delivers int (1), "
               "bool (2), string (3) and scope (4) - refused",
            kindName, key, g_currentMod, valueKind);
        return 0;
    }

    const ck2net::KeyTable::AddResult result =
        g_keys.Add(key, g_currentMod, body, state, &ReleaseManagedState, kind, valueKind);
    switch (result) {
        case ck2net::KeyTable::AddResult::Added:
            Log(0, "registered %s '%s' (value kind %d, body %p)", kindName, key, valueKind,
                body);
            return 1;
        case ck2net::KeyTable::AddResult::Duplicate: {
            const ck2net::Key* existing = g_keys.Find(key);
            const char* existingKind =
                existing != nullptr && existing->kind == ck2net::KeyKind::Effect ? "effect"
                                                                                : "trigger";
            Log(2, "%s '%s' is already registered as a %s - refused", kindName, key,
                existingKind);
            break;
        }
        case ck2net::KeyTable::AddResult::Full:
            Log(2, "the key table could not grow past %zu entries - %s '%s' refused",
                g_keys.Size(), kindName, key);
            break;
        default:
            Log(2, "%s '%s' could not be registered", kindName, key);
            break;
    }
    return 0;
}

unsigned char __cdecl TableRegisterTrigger(const char* name, int valueKind, void* body,
                                           void* state) {
    return RegisterKey("trigger", ck2net::KeyKind::Trigger, name, valueKind, body, state);
}
unsigned char __cdecl TableRegisterEffect(const char* name, int valueKind, void* body,
                                          void* state) {
    if (g_effectHook.target == nullptr) {
        Log(2, "effect '%s' (mod '%s') refused: the effect factory detour is not "
               "installed in this load - it would never run",
            name != nullptr ? name : "?", g_currentMod[0] != '\0' ? g_currentMod : "?");
        return 0;
    }
    return RegisterKey("effect", ck2net::KeyKind::Effect, name, valueKind, body, state);
}

unsigned char __cdecl TableRegisterTriggerOverride(const char* name, int wrap, void* body,
                                                   void* state) {
    return RegisterOverride("trigger", CK2NET_CLAUSE_TRIGGER, name, wrap, body, state);
}

unsigned char __cdecl TableRegisterEffectOverride(const char* name, int wrap, void* body,
                                                  void* state) {
    if (g_effectHook.target == nullptr) {
        Log(2, "effect override '%s' (mod '%s') refused: the effect factory detour is not "
               "installed in this load - it would never run",
            name != nullptr ? name : "?", g_currentMod[0] != '\0' ? g_currentMod : "?");
        return 0;
    }
    return RegisterOverride("effect", CK2NET_CLAUSE_EFFECT, name, wrap, body, state);
}

unsigned char __cdecl TableHasArtifact(void* character, const char* name) {
    unsigned char result = 0;
    __try {
        result = ck2net::CharacterHasArtifact(character, name);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log(2, "HasArtifact faulted (exception 0x%08lx) - answering false", GetExceptionCode());
        result = 0;
    }
    return result;
}

unsigned char __cdecl TableAddArtifact(void* character, const char* name) {
    unsigned char result = 0;
    __try {
        result = ck2net::CharacterAddArtifact(character, name);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log(2, "AddArtifact faulted (exception 0x%08lx) - nothing was added", GetExceptionCode());
        result = 0;
    }
    return result;
}

unsigned char __cdecl TableDestroyArtifact(void* character, const char* name) {
    unsigned char result = 0;
    __try {
        result = ck2net::CharacterDestroyArtifact(character, name);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log(2, "DestroyArtifact faulted (exception 0x%08lx) - nothing was destroyed",
            GetExceptionCode());
        result = 0;
    }
    return result;
}

int __cdecl TableArtifactSet(void* character, int index, int* outId, char* outName,
                             int nameCapacity, unsigned char* outActive,
                             unsigned char* outEquipped) {
    int result = -1;
    __try {
        result = ck2net::CharacterArtifactSet(character, index, outId, outName, nameCapacity,
                                              outActive, outEquipped);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log(2, "ArtifactSet faulted (exception 0x%08lx) - answering no set", GetExceptionCode());
        result = -1;
    }
    return result;
}

#if defined(CK2NET_TEST_SEAMS)
// The four artifact pointer cells for a harness with no game image: null clears the override and
// leaves the pinned-image proof in charge.
CK2SE_PLUGIN_EXPORT void Ck2NetTest_SetArtifactCells(void* registryCell, void* noDefinitionCell,
                                                      void* poolCell, void* noObjectCell) {
    g_artifactRegistryCellOverride = static_cast<void**>(registryCell);
    g_artifactNoDefinitionCellOverride = static_cast<void**>(noDefinitionCell);
    g_artifactPoolCellOverride = static_cast<void**>(poolCell);
    g_artifactNoObjectCellOverride = static_cast<void**>(noObjectCell);
}
#endif

unsigned char __cdecl TableRegisterAction(const char* name, void* body, void* state) {
    if (!g_actionWired) {
        Log(2, "action '%s' (mod '%s') registered, but the on_action hook is not wired in "
               "this load - refused",
            name != nullptr ? name : "?", g_currentMod[0] != '\0' ? g_currentMod : "?");
        return 0;
    }
    if (g_currentMod[0] == '\0') {
        Log(2, "action '%s' registered outside a mod's Configure - refused",
            name != nullptr ? name : "?");
        return 0;
    }
    NoteContentDeclared(g_currentMod, "on_actions", name);
    const unsigned char registered =
        Ck2NetAction_Register(g_currentMod, name, body, state, &ReleaseManagedState) ? 1 : 0;
    if (registered != 0) NoteContentApplied(g_currentMod, "on_actions", name);
    return registered;
}


}  // namespace ck2net_internal
