// Character artifacts at runtime: HasArtifact, AddArtifact, DestroyArtifact and ArtifactSet over
// stand-in registry, pool and instance objects.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

namespace {

constexpr std::size_t kArtifactInstanceSize = 0x180;
constexpr std::size_t kArtifactDefinitionSize = 0x480;
constexpr int kArtifactPoolSlots = 32;
constexpr int kArtifactOwnedCapacity = 16;
constexpr int kArtifactDefinitionCount = 4;

// The definition validity virtual: the artifact vtable's slot +0xd0 (true on a real definition,
// false on the no-definition sentinel).
unsigned char __cdecl ArtifactDefinitionValid(void*) { return 1; }
unsigned char __cdecl ArtifactDefinitionInvalid(void*) { return 0; }
// A trap: the engine's unfiltered has scan trusts stale ids; the host must not call it.
unsigned char __cdecl ArtifactHasScanTrap(void*, void*) { return 99; }

alignas(16) std::uintptr_t g_artifactDefinitionVtable[0xE0 / sizeof(void*)];
alignas(16) std::uintptr_t g_artifactInvalidVtable[0xE0 / sizeof(void*)];

alignas(16) unsigned char g_artifactDefinitions[kArtifactDefinitionCount][kArtifactDefinitionSize];
alignas(16) unsigned char g_artifactNoDefinition[kArtifactDefinitionSize];
alignas(16) unsigned char g_artifactRegistryObject[0x40];
const char* const kArtifactDefinitionNames[kArtifactDefinitionCount] = {
    "crown", "sword", "holy_relic", "late_relic",
};
bool g_artifactDefinitionPresent[kArtifactDefinitionCount] = {};

alignas(16) unsigned char g_artifactInstances[kArtifactPoolSlots][kArtifactInstanceSize];
alignas(16) unsigned char g_artifactNoObject[kArtifactInstanceSize];
struct ArtifactPoolSlot {
    std::uint32_t id;
    bool used;
    void* instance;
};
ArtifactPoolSlot g_artifactPool[kArtifactPoolSlots] = {};
std::uint32_t g_artifactNextId = 0x01000001u;

alignas(16) unsigned char g_artifactCharacter[0x1F0];
alignas(16) unsigned char g_artifactRecord[0xD70];
std::uint32_t g_artifactOwnedIds[kArtifactOwnedCapacity] = {};

void* g_artifactRegistryCellValue = nullptr;
void* g_artifactNoDefinitionCellValue = nullptr;
void* g_artifactPoolCellValue = nullptr;
void* g_artifactNoObjectCellValue = nullptr;

int g_artifactNow = 5000;
int g_artifactFindCalls = 0;
std::string g_artifactFindLast;
void* g_artifactFindLastHash = nullptr;
int g_artifactCreateCalls = 0;
void* g_artifactCreateWorld = nullptr;
void* g_artifactCreateDefinition = nullptr;
int g_artifactCreateInit = -1;
int g_artifactAddCalls = 0;
void* g_artifactAddCharacter = nullptr;
int g_artifactRemoveCalls = 0;
int g_artifactFreeCalls = 0;
void* g_artifactFreePool = nullptr;
std::uint32_t g_artifactFreeId = 0;
int g_artifactDuplicatesDestroyed = 0;

std::uint32_t* OwnedIdsOf(void* character) {
    void* record = Placed<void*>(character, ck2net::kCharacterRecordOffset);
    if (record == nullptr) return nullptr;
    return Placed<std::uint32_t*>(record, ck2net::kRecordArtifactDataOffset);
}

int OwnedCountOf(void* character) {
    void* record = Placed<void*>(character, ck2net::kCharacterRecordOffset);
    if (record == nullptr) return -1;
    return Placed<int>(record, ck2net::kRecordArtifactCountOffset);
}

void SetOwnedCount(int count) {
    Place(g_artifactRecord, ck2net::kRecordArtifactCountOffset, count);
}

void AppendOwned(std::uint32_t id) {
    int count = OwnedCountOf(g_artifactCharacter);
    if (count < 0 || count >= kArtifactOwnedCapacity) return;
    g_artifactOwnedIds[count] = id;
    SetOwnedCount(count + 1);
}

bool EraseOwned(std::uint32_t id) {
    const int count = OwnedCountOf(g_artifactCharacter);
    for (int index = 0; index < count; ++index) {
        if (g_artifactOwnedIds[index] != id) continue;
        for (int move = index; move + 1 < count; ++move) {
            g_artifactOwnedIds[move] = g_artifactOwnedIds[move + 1];
        }
        g_artifactOwnedIds[count - 1] = 0;
        SetOwnedCount(count - 1);
        return true;
    }
    return false;
}

void* PoolInstance(std::uint32_t id) {
    for (int slot = 0; slot < kArtifactPoolSlots; ++slot) {
        if (g_artifactPool[slot].used && g_artifactPool[slot].id == id)
            return g_artifactPool[slot].instance;
    }
    return nullptr;
}

void FreePoolSlot(std::uint32_t id) {
    for (int slot = 0; slot < kArtifactPoolSlots; ++slot) {
        if (g_artifactPool[slot].used && g_artifactPool[slot].id != id) continue;
        if (!g_artifactPool[slot].used) continue;
        g_artifactPool[slot].used = false;
        Place(g_artifactPool[slot].instance, ck2net::kArtifactIdOffset,
              static_cast<std::uint32_t>(ck2net::kArtifactNoWorldId));
        return;
    }
}

bool OwnsDefinition(void* definition) {
    const int count = OwnedCountOf(g_artifactCharacter);
    for (int index = 0; index < count; ++index) {
        void* instance = PoolInstance(g_artifactOwnedIds[index]);
        if (instance == nullptr) continue;
        if (Placed<void*>(instance, ck2net::kArtifactDefinitionOffset) == definition) return true;
    }
    return false;
}

void* __cdecl StandInArtifactFind(void* hash, std::string* key) {
    ++g_artifactFindCalls;
    g_artifactFindLastHash = hash;
    if (key == nullptr) return nullptr;
    g_artifactFindLast = *key;
    for (int index = 0; index < kArtifactDefinitionCount; ++index) {
        if (g_artifactDefinitionPresent[index] && g_artifactFindLast == kArtifactDefinitionNames[index])
            return g_artifactDefinitions[index];
    }
    return nullptr;
}

void* __cdecl StandInArtifactLookup(std::uint32_t* id) {
    if (id == nullptr) return g_artifactNoObject;
    void* found = PoolInstance(*id);
    return found != nullptr ? found : static_cast<void*>(g_artifactNoObject);
}

void* __cdecl StandInArtifactCreate(void* world, void* definition, char init) {
    ++g_artifactCreateCalls;
    g_artifactCreateWorld = world;
    g_artifactCreateDefinition = definition;
    g_artifactCreateInit = init;
    int slot = -1;
    for (int index = 0; index < kArtifactPoolSlots; ++index) {
        if (!g_artifactPool[index].used) {
            slot = index;
            break;
        }
    }
    if (slot < 0) return g_artifactNoObject;
    unsigned char* instance = g_artifactInstances[slot];
    std::memset(instance, 0, kArtifactInstanceSize);
    const std::uint32_t id = g_artifactNextId++;
    g_artifactPool[slot].id = id;
    g_artifactPool[slot].used = true;
    g_artifactPool[slot].instance = instance;
    Place(instance, ck2net::kArtifactIdOffset, id);
    Place(instance, ck2net::kArtifactDefinitionOffset, definition);
    Place(instance, ck2net::kArtifactActiveOffset, static_cast<unsigned char>(1));
    Place(instance, ck2net::kArtifactEquippedOffset, static_cast<unsigned char>(0));
    return instance;
}

void __cdecl StandInArtifactAdd(void* character, std::uint32_t* id) {
    ++g_artifactAddCalls;
    g_artifactAddCharacter = character;
    if (character == nullptr || id == nullptr) return;
    const std::uint32_t newId = *id;
    void* instance = PoolInstance(newId);
    if (instance == nullptr) return;
    void* definition = Placed<void*>(instance, ck2net::kArtifactDefinitionOffset);
    if (definition == nullptr) return;
    const unsigned char stacking =
        Placed<unsigned char>(definition, ck2net::kArtifactDefinitionStackingOffset);
    if (stacking == 0 && OwnsDefinition(definition)) {
        FreePoolSlot(newId);
        *id = ck2net::kArtifactNoWorldId;
        ++g_artifactDuplicatesDestroyed;
        return;
    }
    AppendOwned(newId);
}

std::uintptr_t __cdecl StandInArtifactRemove(void* character, std::uint32_t* id) {
    ++g_artifactRemoveCalls;
    if (character == nullptr || id == nullptr) return 0;
    return EraseOwned(*id) ? 1 : 0;
}

void __cdecl StandInArtifactFree(void* pool, std::uint32_t id) {
    ++g_artifactFreeCalls;
    g_artifactFreePool = pool;
    g_artifactFreeId = id;
    FreePoolSlot(id);
}

int* __cdecl StandInArtifactDate(void*) { return &g_artifactNow; }

void ResetArtifactRuntime() {
    std::memset(g_artifactDefinitionVtable, 0, sizeof(g_artifactDefinitionVtable));
    std::memset(g_artifactInvalidVtable, 0, sizeof(g_artifactInvalidVtable));
    g_artifactDefinitionVtable[ck2net::kArtifactIsValidSlot / sizeof(void*)] =
        reinterpret_cast<std::uintptr_t>(&ArtifactDefinitionValid);
    g_artifactInvalidVtable[ck2net::kArtifactIsValidSlot / sizeof(void*)] =
        reinterpret_cast<std::uintptr_t>(&ArtifactDefinitionInvalid);

    std::memset(g_artifactDefinitions, 0, sizeof(g_artifactDefinitions));
    std::memset(g_artifactNoDefinition, 0, sizeof(g_artifactNoDefinition));
    for (int index = 0; index < kArtifactDefinitionCount; ++index) {
        unsigned char* definition = g_artifactDefinitions[index];
        Place(definition, 0, static_cast<void*>(g_artifactDefinitionVtable));
        WriteStandInStringAt(definition, ck2net::kArtifactDefinitionNameOffset,
                             kArtifactDefinitionNames[index]);
        g_artifactDefinitionPresent[index] = index != 3;  // late_relic starts absent
    }
    Place(g_artifactDefinitions[0], ck2net::kArtifactDefinitionStackingOffset,
          static_cast<unsigned char>(1));  // crown stacks
    Place(g_artifactDefinitions[1], ck2net::kArtifactDefinitionStackingOffset,
          static_cast<unsigned char>(0));  // sword does not stack
    Place(g_artifactDefinitions[2], ck2net::kArtifactDefinitionIndestructibleOffset,
          static_cast<unsigned char>(1));  // holy_relic is indestructible
    Place(g_artifactDefinitions[3], ck2net::kArtifactDefinitionStackingOffset,
          static_cast<unsigned char>(1));
    Place(g_artifactNoDefinition, 0, static_cast<void*>(g_artifactInvalidVtable));

    std::memset(g_artifactRegistryObject, 0, sizeof(g_artifactRegistryObject));
    std::memset(g_artifactPool, 0, sizeof(g_artifactPool));
    std::memset(g_artifactInstances, 0, sizeof(g_artifactInstances));
    std::memset(g_artifactNoObject, 0, sizeof(g_artifactNoObject));
    Place(g_artifactNoObject, ck2net::kArtifactIdOffset,
          static_cast<std::uint32_t>(ck2net::kArtifactNoWorldId));
    g_artifactNextId = 0x01000001u;

    g_artifactRegistryCellValue = g_artifactRegistryObject;
    g_artifactNoDefinitionCellValue = g_artifactNoDefinition;
    g_artifactPoolCellValue = g_artifactPool;
    g_artifactNoObjectCellValue = g_artifactNoObject;

    std::memset(g_artifactCharacter, 0, sizeof(g_artifactCharacter));
    std::memset(g_artifactRecord, 0, sizeof(g_artifactRecord));
    std::memset(g_artifactOwnedIds, 0, sizeof(g_artifactOwnedIds));
    Place(g_artifactCharacter, ck2net::kCharacterValidityFlagsOffset,
          static_cast<unsigned char>(ck2net::kCharacterValidBit));
    Place(g_artifactCharacter, ck2net::kCharacterIdOffset, static_cast<std::uint32_t>(4242));
    Place(g_artifactCharacter, ck2net::kCharacterRecordOffset,
          static_cast<void*>(g_artifactRecord));
    Place(g_artifactRecord, ck2net::kRecordArtifactDataOffset,
          static_cast<void*>(g_artifactOwnedIds));
    SetOwnedCount(0);

    g_artifactNow = 5000;
    g_artifactFindCalls = 0;
    g_artifactFindLast.clear();
    g_artifactFindLastHash = nullptr;
    g_artifactCreateCalls = 0;
    g_artifactCreateWorld = nullptr;
    g_artifactCreateDefinition = nullptr;
    g_artifactCreateInit = -1;
    g_artifactAddCalls = 0;
    g_artifactAddCharacter = nullptr;
    g_artifactRemoveCalls = 0;
    g_artifactFreeCalls = 0;
    g_artifactFreePool = nullptr;
    g_artifactFreeId = 0;
    g_artifactDuplicatesDestroyed = 0;
}

ck2net::CharacterEngine BuildArtifactEngine() {
    ck2net::CharacterEngine engine{};
    engine.version = ck2net::kCharacterEngineVersion;
    engine.artifactFind = reinterpret_cast<void*>(&StandInArtifactFind);
    engine.artifactLookup = reinterpret_cast<void*>(&StandInArtifactLookup);
    engine.artifactCreate = reinterpret_cast<void*>(&StandInArtifactCreate);
    engine.artifactHasScan = reinterpret_cast<void*>(&ArtifactHasScanTrap);
    engine.artifactAdd = reinterpret_cast<void*>(&StandInArtifactAdd);
    engine.artifactRemove = reinterpret_cast<void*>(&StandInArtifactRemove);
    engine.artifactFree = reinterpret_cast<void*>(&StandInArtifactFree);
    engine.artifactRegistryCell = &g_artifactRegistryCellValue;
    engine.artifactNoDefinitionCell = &g_artifactNoDefinitionCellValue;
    engine.artifactPoolCell = &g_artifactPoolCellValue;
    engine.artifactNoObjectCell = &g_artifactNoObjectCellValue;
    engine.worldPointerCell = reinterpret_cast<void*>(&g_worldCell);
    engine.currentDate = reinterpret_cast<void*>(&StandInArtifactDate);
    engine.log = &TestLog;
    return engine;
}

void* DefinitionNamed(const char* name) {
    for (int index = 0; index < kArtifactDefinitionCount; ++index) {
        if (std::strcmp(kArtifactDefinitionNames[index], name) == 0) {
            return g_artifactDefinitions[index];
        }
    }
    return nullptr;
}

}  // namespace

void RunArtifactRuntimeTests() {
    using namespace ck2net;
    std::printf("\n[artifact runtime: has/add/destroy and the owned-list walk]\n");

    Check(kCharacterEngineVersion == 48, "the CharacterEngine version is 48 with the artifact append");

    FillWorldFixtures();
    ResetArtifactRuntime();
    CharacterEngine engine = BuildArtifactEngine();
    Character_Initialize(engine);
    void* character = g_artifactCharacter;

    // HasArtifact: type level, two copies, stale ids filtered, unknown name, refusals.
    {
        g_logLines.clear();
        Check(CharacterHasArtifact(character, "crown") == 0,
              "HasArtifact is false before any instance is owned");
        Check(CharacterAddArtifact(character, "crown") == 1 &&
                  CharacterAddArtifact(character, "crown") == 1 && OwnedCountOf(character) == 2,
              "two stacking copies of one type are owned");
        Check(g_artifactCreateCalls == 2 && g_artifactAddCalls == 2 &&
                  g_artifactCreateWorld == g_worldCell &&
                  g_artifactCreateDefinition == DefinitionNamed("crown") &&
                  g_artifactCreateInit == 0,
              "AddArtifact creates through the engine create body with the world, definition and init 0");
        const int firstCreated = g_artifactAddCalls;
        Check(firstCreated == 2 && g_artifactFindCalls >= 2,
              "each AddArtifact resolves the name live through the registry hash");
        Check(g_artifactFindLastHash ==
                  static_cast<unsigned char*>(g_artifactRegistryObject) +
                      kArtifactRegistryHashOffset &&
                  g_artifactFindLast == "crown",
              "the finder receives the registry hash at +0x18 and an MSVC std::string key");
        Check(CharacterHasArtifact(character, "crown") == 1,
              "HasArtifact is type level: two copies of one type answer true");
        Check(CharacterHasArtifact(character, "sword") == 0,
              "HasArtifact is false for a type the character does not own");
        void* firstInstance = PoolInstance(g_artifactOwnedIds[0]);
        Check(firstInstance != nullptr &&
                  Placed<int>(firstInstance, kArtifactCreatedOffset) == g_artifactNow,
              "AddArtifact stamps the instance's created date to today");

        // A stale list id: not in the pool -> the lookup returns the no-object sentinel.
        const std::uint32_t crownId = g_artifactOwnedIds[0];
        g_artifactOwnedIds[1] = 0x00fffffdu;
        Check(CharacterHasArtifact(character, "crown") == 1,
              "a stale id beside a live copy does not break the scan");
        g_artifactOwnedIds[0] = 0x00fffffdu;
        g_artifactOwnedIds[1] = 0x00fffffeu;
        Check(CharacterHasArtifact(character, "crown") == 0,
              "only stale ids answer false: the pool lookup filters them before any match");
        // A pool slot that resolves but fails the +0x18 id validity test.
        void* deadSlot = g_artifactInstances[10];
        std::memset(deadSlot, 0, kArtifactInstanceSize);
        Place(deadSlot, kArtifactIdOffset, static_cast<std::uint32_t>(kArtifactNoWorldId));
        Place(deadSlot, kArtifactDefinitionOffset, static_cast<void*>(DefinitionNamed("crown")));
        g_artifactPool[10].id = 0x01234567u;
        g_artifactPool[10].used = true;
        g_artifactPool[10].instance = deadSlot;
        g_artifactOwnedIds[0] = 0x01234567u;
        Check(CharacterHasArtifact(character, "crown") == 0,
              "an instance whose id word is 0xffffffff is a stale id and is filtered");
        g_artifactPool[10].used = false;
        g_artifactOwnedIds[0] = crownId;
        g_artifactOwnedIds[1] = crownId;
        SetOwnedCount(2);

        g_logLines.clear();
        Check(CharacterHasArtifact(character, "missing_artifact_name") == 0 &&
                  Logged("unknown artifact name") && Logged("missing_artifact_name"),
              "an unknown name answers false with one line naming it");
        g_logLines.clear();
        (void)CharacterHasArtifact(character, "missing_artifact_name");
        Check(!Logged("unknown artifact name"),
              "the unknown-name line is said once per distinct name");

        g_logLines.clear();
        Check(CharacterHasArtifact(nullptr, "crown") == 0 && Logged("empty or dead character handle"),
              "a dead handle answers false with its one line");
        unsigned char dead[0x1F0] = {};
        Place(dead, kCharacterValidityFlagsOffset, static_cast<unsigned char>(0));
        Check(CharacterHasArtifact(dead, "crown") == 0, "a destroyed character answers false");
        unsigned char noRecord[0x1F0] = {};
        Place(noRecord, kCharacterValidityFlagsOffset,
              static_cast<unsigned char>(kCharacterValidBit));
        g_logLines.clear();
        Check(CharacterHasArtifact(noRecord, "crown") == 0 &&
                  Logged("character has no record"),
              "a missing record answers false with its one line");
        g_logLines.clear();
        Check(CharacterHasArtifact(character, nullptr) == 0 &&
                  CharacterHasArtifact(character, "") == 0 && g_logLines.empty(),
              "a null or empty name answers false silently");
    }

    // AddArtifact: duplicate refusal for a non-stacking definition, and unknown/dead refusals.
    {
        ResetArtifactRuntime();
        Character_Initialize(BuildArtifactEngine());
        void* actor = g_artifactCharacter;
        g_logLines.clear();
        Check(CharacterAddArtifact(actor, "sword") == 1 && OwnedCountOf(actor) == 1,
              "the first add of a non-stacking definition succeeds");
        g_artifactDuplicatesDestroyed = 0;
        const int createsBefore = g_artifactCreateCalls;
        Check(CharacterAddArtifact(actor, "sword") == 0 && OwnedCountOf(actor) == 1 &&
                  g_artifactCreateCalls == createsBefore + 1 &&
                  g_artifactDuplicatesDestroyed == 1 &&
                  Logged("artifact not stacking and already owned"),
              "a non-stacking duplicate is refused with one line and the engine destroys the new instance");
        g_logLines.clear();
        Check(CharacterAddArtifact(actor, "another_missing_artifact") == 0 &&
                  Logged("unknown artifact name"),
              "AddArtifact refuses an unknown name with one line");
        g_logLines.clear();
        Check(CharacterAddArtifact(nullptr, "crown") == 0 &&
                  Logged("empty or dead character handle"),
              "AddArtifact refuses a dead handle with one line");
        unsigned char noRecord[0x1F0] = {};
        Place(noRecord, kCharacterValidityFlagsOffset,
              static_cast<unsigned char>(kCharacterValidBit));
        g_logLines.clear();
        Check(CharacterAddArtifact(noRecord, "crown") == 0 &&
                  Logged("character has no record"),
              "AddArtifact refuses a missing record with one line");
    }

    // DestroyArtifact: first owned instance, indestructible/not owned/unknown refusals.
    {
        ResetArtifactRuntime();
        Character_Initialize(BuildArtifactEngine());
        void* actor = g_artifactCharacter;
        Check(CharacterAddArtifact(actor, "crown") == 1 &&
                  CharacterAddArtifact(actor, "crown") == 1 && OwnedCountOf(actor) == 2,
              "two crown instances are owned before the destroy");
        const std::uint32_t firstId = g_artifactOwnedIds[0];
        const std::uint32_t secondId = g_artifactOwnedIds[1];
        g_artifactRemoveCalls = 0;
        g_artifactFreeCalls = 0;
        Check(CharacterDestroyArtifact(actor, "crown") == 1 && OwnedCountOf(actor) == 1 &&
                  g_artifactRemoveCalls == 1 && g_artifactFreeCalls == 1 &&
                  g_artifactFreeId == firstId && g_artifactOwnedIds[0] == secondId,
              "DestroyArtifact removes the first owned instance through remove then free");
        Check(PoolInstance(firstId) == nullptr && PoolInstance(secondId) != nullptr,
              "the destroyed instance left the pool and the second copy stayed");
        Check(CharacterDestroyArtifact(actor, "crown") == 1 && OwnedCountOf(actor) == 0,
              "the second crown instance is destroyed by the next call");
        g_logLines.clear();
        Check(CharacterDestroyArtifact(actor, "crown") == 0 &&
                  Logged("artifact not owned"),
              "a type the character does not own is refused with one line");

        Check(CharacterAddArtifact(actor, "holy_relic") == 1 && OwnedCountOf(actor) == 1,
              "an indestructible artifact can still be owned");
        g_logLines.clear();
        Check(CharacterDestroyArtifact(actor, "holy_relic") == 0 && OwnedCountOf(actor) == 1 &&
                  g_artifactFreeCalls == 2 && Logged("artifact is indestructible"),
              "an indestructible definition is refused with one line and nothing is freed");
        g_logLines.clear();
        Check(CharacterDestroyArtifact(actor, "unowned_missing_artifact") == 0 &&
                  Logged("unknown artifact name"),
              "DestroyArtifact refuses an unknown name with one line");
        g_logLines.clear();
        Check(CharacterDestroyArtifact(nullptr, "crown") == 0 &&
                  Logged("empty or dead character handle"),
              "DestroyArtifact refuses a dead handle with one line");
        unsigned char noRecord[0x1F0] = {};
        Place(noRecord, kCharacterValidityFlagsOffset,
              static_cast<unsigned char>(kCharacterValidBit));
        g_logLines.clear();
        Check(CharacterDestroyArtifact(noRecord, "crown") == 0 &&
                  Logged("character has no record"),
              "DestroyArtifact refuses a missing record with one line");
    }

    // ArtifactSet: count, id, definition name, active/equipped, count-only, short buffer, cleared.
    {
        ResetArtifactRuntime();
        Character_Initialize(BuildArtifactEngine());
        void* actor = g_artifactCharacter;
        Check(CharacterAddArtifact(actor, "crown") == 1 &&
                  CharacterAddArtifact(actor, "sword") == 1,
              "two artifacts are owned for the walk");
        const std::uint32_t crownId = g_artifactOwnedIds[0];
        const std::uint32_t swordId = g_artifactOwnedIds[1];
        void* crown = PoolInstance(crownId);
        void* sword = PoolInstance(swordId);
        Place(crown, kArtifactActiveOffset, static_cast<unsigned char>(1));
        Place(crown, kArtifactEquippedOffset, static_cast<unsigned char>(1));
        Place(sword, kArtifactActiveOffset, static_cast<unsigned char>(0));
        Place(sword, kArtifactEquippedOffset, static_cast<unsigned char>(1));
        // A stale id in the middle: index 1 is skipped, index 2 is the sword.
        g_artifactOwnedIds[1] = 0x00fffffcu;
        g_artifactOwnedIds[2] = swordId;
        SetOwnedCount(3);

        int id = 77;
        char name[64] = "x";
        unsigned char active = 9;
        unsigned char equipped = 9;
        Check(CharacterArtifactSet(actor, -1, &id, nullptr, 0, nullptr, nullptr) == 3 &&
                  id == -1,
              "a negative index is the count-only form and clears the outputs");
        id = -1;
        name[0] = '\0';
        active = 0;
        equipped = 0;
        Check(CharacterArtifactSet(actor, 0, &id, name, sizeof(name), &active, &equipped) == 3 &&
                  id == static_cast<int>(crownId) && std::strcmp(name, "crown") == 0 &&
                  active == 1 && equipped == 1,
              "ArtifactSet writes the world id, the definition name and the active/equipped bytes");
        id = 55;
        std::snprintf(name, sizeof(name), "keep");
        active = 7;
        equipped = 7;
        Check(CharacterArtifactSet(actor, 1, &id, name, sizeof(name), &active, &equipped) == 3 &&
                  id == -1 && name[0] == '\0' && active == 0 && equipped == 0,
              "a stale id is reported as id -1 with cleared outputs so the walk skips it");
        Check(CharacterArtifactSet(actor, 2, &id, name, sizeof(name), &active, &equipped) == 3 &&
                  id == static_cast<int>(swordId) && std::strcmp(name, "sword") == 0 &&
                  active == 0 && equipped == 1,
              "the next live entry answers its id, name and bytes");
        id = 55;
        std::snprintf(name, sizeof(name), "keep");
        Check(CharacterArtifactSet(actor, 3, &id, name, sizeof(name), &active, &equipped) == 3 &&
                  id == -1 && name[0] == '\0',
              "an index at or past the count is a miss with cleared outputs");
        id = 55;
        std::snprintf(name, sizeof(name), "keep");
        active = 7;
        Check(CharacterArtifactSet(actor, 0, &id, name, 3, &active, &equipped) == -1 &&
                  id == -1 && name[0] == '\0' && active == 0,
              "a short name buffer is refused with -1 and cleared outputs");
        Check(CharacterArtifactSet(actor, 0, &id, nullptr, 0, nullptr, nullptr) == -1,
              "a null name buffer at an in-range index is refused with -1");
        id = 55;
        std::snprintf(name, sizeof(name), "keep");
        int noRecordResult = CharacterArtifactSet(nullptr, 0, &id, name, sizeof(name), nullptr,
                                                   nullptr);
        Check(noRecordResult == -1 && id == -1 && name[0] == '\0',
              "a dead handle answers -1 and clears the outputs");
        unsigned char noRecord[0x1F0] = {};
        Place(noRecord, kCharacterValidityFlagsOffset,
              static_cast<unsigned char>(kCharacterValidBit));
        Check(CharacterArtifactSet(noRecord, -1, &id, name, sizeof(name), nullptr, nullptr) == -1,
              "a missing record answers -1");
    }

    // A definition appended at the content window is visible to a later call (live resolution).
    {
        ResetArtifactRuntime();
        Character_Initialize(BuildArtifactEngine());
        void* actor = g_artifactCharacter;
        Check(CharacterHasArtifact(actor, "late_relic") == 0,
              "an artifact name absent from the registry answers false");
        g_artifactDefinitionPresent[3] = true;
        Check(CharacterAddArtifact(actor, "late_relic") == 1 &&
                  CharacterHasArtifact(actor, "late_relic") == 1,
              "a definition added to the registry after the engine was wired is visible at call time");
        g_artifactDefinitionPresent[3] = false;
        Check(CharacterHasArtifact(actor, "late_relic") == 0,
              "removing it from the registry makes a later HasArtifact false again");
    }

    // Unwired cells fail closed with one line.
    {
        ResetArtifactRuntime();
        CharacterEngine missing = BuildArtifactEngine();
        missing.artifactRegistryCell = nullptr;
        missing.artifactNoDefinitionCell = nullptr;
        missing.artifactPoolCell = nullptr;
        missing.artifactNoObjectCell = nullptr;
        Character_Initialize(missing);
        g_logLines.clear();
        void* actor = g_artifactCharacter;
        int id = 1;
        char name[16] = "x";
        Check(CharacterHasArtifact(actor, "crown") == 0 &&
                  CharacterAddArtifact(actor, "crown") == 0 &&
                  CharacterDestroyArtifact(actor, "crown") == 0 &&
                  CharacterArtifactSet(actor, 0, &id, name, sizeof(name), nullptr, nullptr) == -1 &&
                  id == -1 && Logged("artifact runtime is not wired"),
              "missing artifact cells answer false, no-op and -1 with one line");
        Character_Initialize(BuildArtifactEngine());
    }
}

}  // namespace ck2net_test
