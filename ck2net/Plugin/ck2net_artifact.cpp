// The character artifact entries: has/add/destroy over the owned world-id list and the live walk
// behind Character.Artifacts. The definitions resolve live through the artifact registry hash on
// every call, so a definition appended at the content window is visible to a later call.
#include "ck2net_character_internal.h"

#include <windows.h>

#include <cstdio>
#include <cstring>
#include <string>

namespace ck2net {
namespace {

using namespace character_host;

constexpr int kArtifactLogError = 2;
constexpr int kArtifactLogWarning = 1;

enum ArtifactRefusal : int {
    kRefusalUnwired = 0,
    kRefusalDeadHandle,
    kRefusalNoRecord,
    kRefusalUnknownName,
    kRefusalDuplicate,
    kRefusalIndestructible,
    kRefusalNotOwned,
    kRefusalNotListed,
    kRefusalFault,
};

struct SaidArtifactLine {
    std::uint64_t hash;
    int reason;
};

constexpr int kSaidArtifactSlots = 32;
SaidArtifactLine g_artifactSaid[kSaidArtifactSlots] = {};
int g_artifactSaidCursor = 0;

std::uint64_t ArtifactHash(const char* text) noexcept {
    std::uint64_t hash = 1469598103934665603ull;
    if (text != nullptr) {
        for (const unsigned char* at = reinterpret_cast<const unsigned char*>(text); *at != 0; ++at) {
            hash ^= *at;
            hash *= 1099511628211ull;
        }
    }
    return hash;
}

bool ArtifactShouldSay(std::uint64_t hash, int reason) noexcept {
    for (const SaidArtifactLine& line : g_artifactSaid) {
        if (line.hash == hash && line.reason == reason) return false;
    }
    g_artifactSaid[g_artifactSaidCursor] = SaidArtifactLine{hash, reason};
    g_artifactSaidCursor = (g_artifactSaidCursor + 1) % kSaidArtifactSlots;
    return true;
}

void SayArtifact(int level, int reason, const char* name, const char* call,
                 const char* action) noexcept {
    const std::uint64_t hash =
        ArtifactHash(name) ^ (ArtifactHash(call) * 0x9e3779b97f4a7c15ull);
    if (!ArtifactShouldSay(hash, reason)) return;
    char text[384];
    switch (reason) {
        case kRefusalUnwired:
            std::snprintf(text, sizeof(text),
                          "%s: the artifact runtime is not wired in this load - %s (said once)",
                          call, action);
            break;
        case kRefusalDeadHandle:
            std::snprintf(text, sizeof(text),
                          "%s: empty or dead character handle - %s (said once)", call, action);
            break;
        case kRefusalNoRecord:
            std::snprintf(text, sizeof(text),
                          "%s: character has no record - %s (said once)", call, action);
            break;
        case kRefusalUnknownName:
            std::snprintf(text, sizeof(text),
                          "%s: '%s' is an unknown artifact name - %s (said once per name)", call,
                          name != nullptr ? name : "", action);
            break;
        case kRefusalDuplicate:
            std::snprintf(text, sizeof(text),
                          "%s: '%s' - artifact not stacking and already owned - %s (said once per "
                          "name)",
                          call, name != nullptr ? name : "", action);
            break;
        case kRefusalIndestructible:
            std::snprintf(text, sizeof(text),
                          "%s: '%s' - artifact is indestructible - %s (said once per name)", call,
                          name != nullptr ? name : "", action);
            break;
        case kRefusalNotOwned:
            std::snprintf(text, sizeof(text), "%s: '%s' - artifact not owned - %s (said once per name)",
                          call, name != nullptr ? name : "", action);
            break;
        case kRefusalNotListed:
            std::snprintf(text, sizeof(text),
                          "%s: '%s' - the new id did not land in the owned list - %s (said once "
                          "per name)",
                          call, name != nullptr ? name : "", action);
            break;
        default:
            std::snprintf(text, sizeof(text), "%s: '%s' - %s (said once)", call,
                          name != nullptr ? name : "", action);
            break;
    }
    Log(level, text);
}

// The four cells (registry object, no-definition sentinel, pool, no-object sentinel), read live
// from the cells the plugin resolved at load: the startup initialisers fill them before a call.
struct ArtifactCells {
    void* registry;
    void* noDefinition;
    void* pool;
    void* noObject;
};

bool ArtifactCellsReady(ArtifactCells& cells) noexcept {
    cells = {};
    if (g_engine.artifactRegistryCell == nullptr || g_engine.artifactNoDefinitionCell == nullptr ||
        g_engine.artifactPoolCell == nullptr || g_engine.artifactNoObjectCell == nullptr) {
        return false;
    }
    void* registry = nullptr;
    void* noDefinition = nullptr;
    void* pool = nullptr;
    void* noObject = nullptr;
    if (!SafeRead(g_engine.artifactRegistryCell, 0, registry) || registry == nullptr) return false;
    if (!SafeRead(g_engine.artifactNoDefinitionCell, 0, noDefinition) || noDefinition == nullptr)
        return false;
    if (!SafeRead(g_engine.artifactPoolCell, 0, pool) || pool == nullptr) return false;
    if (!SafeRead(g_engine.artifactNoObjectCell, 0, noObject) || noObject == nullptr) return false;
    cells.registry = registry;
    cells.noDefinition = noDefinition;
    cells.pool = pool;
    cells.noObject = noObject;
    return true;
}

// The finder call without a C++ object in this frame: the caller owns the key string.
void* CallArtifactFind(void* find, void* hash, void* key) noexcept {
    auto call = reinterpret_cast<void* (__cdecl*)(void*, std::string*)>(find);
    void* found = nullptr;
    __try {
        found = call(hash, static_cast<std::string*>(key));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        found = nullptr;
    }
    return found;
}

// The registry hash finder (FUN_14017C760) on the registry object's +0x18 hash. A miss answers 0;
// the caller substitutes the no-definition sentinel.
void* ArtifactFindDefinition(const ArtifactCells& cells, const char* name) noexcept {
    if (g_engine.artifactFind == nullptr || name == nullptr) return nullptr;
    std::string key(name);
    return CallArtifactFind(
        g_engine.artifactFind,
        static_cast<unsigned char*>(cells.registry) + kArtifactRegistryHashOffset, &key);
}

bool ArtifactDefinitionValid(void* definition) noexcept {
    return definition != nullptr && AskObject(definition, kArtifactIsValidSlot) != 0;
}

// The definition's script name: the MSVC std::string at def+0x368; an empty size is the accessor's
// empty-string fallback. False on an unreadable string.
bool ReadArtifactDefinitionName(const void* definition, std::string& out) noexcept {
    out.clear();
    if (definition == nullptr) return false;
    std::size_t size = 0;
    std::size_t capacity = 0;
    if (!SafeRead(definition, kArtifactDefinitionNameOffset + 0x10, size)) return false;
    if (!SafeRead(definition, kArtifactDefinitionNameOffset + 0x18, capacity)) return false;
    if (size == 0) return true;
    if (size > 4096) return false;
    const char* data = nullptr;
    if (capacity < 16) {
        data = static_cast<const char*>(definition) + kArtifactDefinitionNameOffset;
    } else {
        if (!SafeRead(definition, kArtifactDefinitionNameOffset, data) || data == nullptr)
            return false;
    }
    try {
        out.assign(data, size);
    } catch (...) {
        return false;
    }
    return true;
}

// The pool lookup (FUN_14017C380) plus the instance's own id validity (+0x18 != 0xffffffff) and
// the no-object sentinel: null for a stale id, so a dead list entry is never trusted.
void* ArtifactInstanceForId(const ArtifactCells& cells, std::uint32_t id) noexcept {
    if (g_engine.artifactLookup == nullptr) return nullptr;
    auto lookup = reinterpret_cast<void* (__cdecl*)(std::uint32_t*)>(g_engine.artifactLookup);
    void* instance = nullptr;
    std::uint32_t local = id;
    __try {
        instance = lookup(&local);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        instance = nullptr;
    }
    if (instance == nullptr || instance == cells.noObject) return nullptr;
    std::uint32_t idWord = 0;
    if (!SafeRead(instance, kArtifactIdOffset, idWord)) return nullptr;
    if (idWord == kArtifactNoWorldId) return nullptr;
    return instance;
}

// The engine clock (FUN_140780A60) over the live world: the date word the created date stores.
bool ArtifactNow(int& now) noexcept {
    if (g_engine.currentDate == nullptr) return false;
    const void* world = nullptr;
    if (!CharacterWorld(world) || world == nullptr) return false;
    auto currentDate = reinterpret_cast<int* (__cdecl*)(void*)>(g_engine.currentDate);
    int* word = nullptr;
    __try {
        word = currentDate(const_cast<void*>(world));
        if (word == nullptr) return false;
        now = *word;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return true;
}

// The owned list at record+0xd3c: data at +0xd44, count at +0xd50, re-read on every step.
bool ArtifactListIdAt(const void* record, int index, std::uint32_t& outId) noexcept {
    std::uint32_t* data = nullptr;
    if (!SafeRead(record, kRecordArtifactDataOffset, data) || data == nullptr) return false;
    return SafeRead(data, static_cast<std::size_t>(index) * sizeof(std::uint32_t), outId);
}

int ArtifactListCount(const void* record, bool& readable) noexcept {
    readable = false;
    int count = 0;
    if (!SafeRead(record, kRecordArtifactCountOffset, count)) return -1;
    readable = true;
    return count;
}

bool ArtifactListContainsId(const void* record, std::uint32_t id) noexcept {
    bool readable = false;
    const int count = ArtifactListCount(record, readable);
    if (!readable || count <= 0) return false;
    for (int index = 0; index < count; ++index) {
        std::uint32_t held = 0;
        if (!ArtifactListIdAt(record, index, held)) continue;
        if (held == id) return true;
    }
    return false;
}

// The first owned id whose live instance's definition pointer is `definition`.
bool ArtifactFirstOwned(const void* record, const ArtifactCells& cells, void* definition,
                        std::uint32_t& outId) noexcept {
    bool readable = false;
    const int count = ArtifactListCount(record, readable);
    if (!readable || count <= 0) return false;
    for (int index = 0; index < count; ++index) {
        std::uint32_t id = 0;
        if (!ArtifactListIdAt(record, index, id)) continue;
        void* instance = ArtifactInstanceForId(cells, id);
        if (instance == nullptr) continue;
        void* heldDefinition = nullptr;
        if (!SafeRead(instance, kArtifactDefinitionOffset, heldDefinition)) continue;
        if (heldDefinition == definition) {
            outId = id;
            return true;
        }
    }
    return false;
}

bool WriteArtifactSetEntry(int* outId, char* outName, int nameCapacity, unsigned char* outActive,
                           unsigned char* outEquipped, std::uint32_t id, const char* name,
                           std::size_t nameLength, unsigned char active,
                           unsigned char equipped) noexcept {
    bool written = true;
    __try {
        if (outId != nullptr) *outId = static_cast<int>(id);
        std::memcpy(outName, name, nameLength);
        outName[nameLength] = '\0';
        if (outActive != nullptr) *outActive = active != 0 ? 1 : 0;
        if (outEquipped != nullptr) *outEquipped = equipped != 0 ? 1 : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        written = false;
    }
    return written;
}

void ClearArtifactSetOutputs(int* outId, char* outName, int nameCapacity, unsigned char* outActive,
                             unsigned char* outEquipped) noexcept {
    if (outId != nullptr) {
        __try {
            *outId = -1;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    }
    if (outName != nullptr && nameCapacity > 0) {
        __try {
            outName[0] = '\0';
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    }
    if (outActive != nullptr) {
        __try {
            *outActive = 0;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    }
    if (outEquipped != nullptr) {
        __try {
            *outEquipped = 0;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    }
}

}  // namespace

unsigned char __cdecl CharacterHasArtifact(void* character, const char* name) noexcept {
    if (name == nullptr || name[0] == '\0') return 0;
    if (!Alive(character)) {
        SayArtifact(kArtifactLogWarning, kRefusalDeadHandle, name, "HasArtifact", "answering false");
        return 0;
    }
    void* record = nullptr;
    if (!SafeRead(character, kCharacterRecordOffset, record) || record == nullptr) {
        SayArtifact(kArtifactLogWarning, kRefusalNoRecord, name, "HasArtifact", "answering false");
        return 0;
    }
    ArtifactCells cells{};
    if (!ArtifactCellsReady(cells)) {
        SayArtifact(kArtifactLogError, kRefusalUnwired, name, "HasArtifact", "answering false");
        return 0;
    }
    void* found = ArtifactFindDefinition(cells, name);
    void* definition = found != nullptr ? found : cells.noDefinition;
    if (found == nullptr || !ArtifactDefinitionValid(definition)) {
        SayArtifact(kArtifactLogWarning, kRefusalUnknownName, name, "HasArtifact",
                    "answering false");
        return 0;
    }
    bool readable = false;
    const int count = ArtifactListCount(record, readable);
    if (!readable || count <= 0) return 0;
    for (int index = 0; index < count; ++index) {
        std::uint32_t id = 0;
        if (!ArtifactListIdAt(record, index, id)) continue;
        void* instance = ArtifactInstanceForId(cells, id);
        if (instance == nullptr) continue;
        void* heldDefinition = nullptr;
        if (!SafeRead(instance, kArtifactDefinitionOffset, heldDefinition)) continue;
        if (heldDefinition == definition) return 1;
    }
    return 0;
}

unsigned char __cdecl CharacterAddArtifact(void* character, const char* name) noexcept {
    if (name == nullptr || name[0] == '\0') return 0;
    if (!Alive(character)) {
        SayArtifact(kArtifactLogWarning, kRefusalDeadHandle, name, "AddArtifact", "nothing was added");
        return 0;
    }
    void* record = nullptr;
    if (!SafeRead(character, kCharacterRecordOffset, record) || record == nullptr) {
        SayArtifact(kArtifactLogWarning, kRefusalNoRecord, name, "AddArtifact", "nothing was added");
        return 0;
    }
    ArtifactCells cells{};
    if (!ArtifactCellsReady(cells)) {
        SayArtifact(kArtifactLogError, kRefusalUnwired, name, "AddArtifact", "nothing was added");
        return 0;
    }
    void* found = ArtifactFindDefinition(cells, name);
    void* definition = found != nullptr ? found : cells.noDefinition;
    if (found == nullptr || !ArtifactDefinitionValid(definition)) {
        SayArtifact(kArtifactLogWarning, kRefusalUnknownName, name, "AddArtifact",
                    "nothing was added");
        return 0;
    }
    if (g_engine.artifactCreate == nullptr || g_engine.artifactAdd == nullptr ||
        g_engine.artifactFree == nullptr) {
        SayArtifact(kArtifactLogError, kRefusalUnwired, name, "AddArtifact", "nothing was added");
        return 0;
    }
    const void* world = nullptr;
    if (!CharacterWorld(world) || world == nullptr) {
        SayArtifact(kArtifactLogError, kRefusalFault, name, "AddArtifact",
                    "the world pointer did not resolve - nothing was added");
        return 0;
    }
    auto create = reinterpret_cast<void* (__cdecl*)(void*, void*, char)>(g_engine.artifactCreate);
    auto add = reinterpret_cast<void (__cdecl*)(void*, std::uint32_t*)>(g_engine.artifactAdd);
    void* instance = nullptr;
    __try {
        instance = create(const_cast<void*>(world), definition, 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        instance = nullptr;
    }
    if (instance == nullptr || instance == cells.noObject) {
        SayArtifact(kArtifactLogError, kRefusalFault, name, "AddArtifact",
                    "the engine's create body returned no instance - nothing was added");
        return 0;
    }
    std::uint32_t id = 0;
    if (!SafeRead(instance, kArtifactIdOffset, id)) {
        SayArtifact(kArtifactLogError, kRefusalFault, name, "AddArtifact",
                    "the new instance's id could not be read - nothing was added");
        return 0;
    }
    int created = 0;
    if (!ArtifactNow(created)) {
        SayArtifact(kArtifactLogError, kRefusalFault, name, "AddArtifact",
                    "the current date could not be read - nothing was added");
        if (id != kArtifactNoWorldId) {
            auto free = reinterpret_cast<void (__cdecl*)(void*, std::uint32_t)>(
                g_engine.artifactFree);
            __try {
                free(cells.pool, id);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
            }
        }
        return 0;
    }
    if (!SafeWrite(instance, kArtifactCreatedOffset, created)) {
        SayArtifact(kArtifactLogError, kRefusalFault, name, "AddArtifact",
                    "the created date could not be written - nothing was added");
        return 0;
    }
    std::uint32_t local = id;
    __try {
        add(character, &local);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        SayArtifact(kArtifactLogError, kRefusalFault, name, "AddArtifact",
                    "the engine's add body faulted - nothing was added");
        return 0;
    }
    if (local == kArtifactNoWorldId) {
        SayArtifact(kArtifactLogWarning, kRefusalDuplicate, name, "AddArtifact",
                    "the engine destroyed the new instance and nothing was added");
        return 0;
    }
    if (!ArtifactListContainsId(record, local)) {
        SayArtifact(kArtifactLogError, kRefusalNotListed, name, "AddArtifact",
                    "the new id is not in the owned list - nothing was added");
        return 0;
    }
    return 1;
}

unsigned char __cdecl CharacterDestroyArtifact(void* character, const char* name) noexcept {
    if (name == nullptr || name[0] == '\0') return 0;
    if (!Alive(character)) {
        SayArtifact(kArtifactLogWarning, kRefusalDeadHandle, name, "DestroyArtifact",
                    "nothing was destroyed");
        return 0;
    }
    void* record = nullptr;
    if (!SafeRead(character, kCharacterRecordOffset, record) || record == nullptr) {
        SayArtifact(kArtifactLogWarning, kRefusalNoRecord, name, "DestroyArtifact",
                    "nothing was destroyed");
        return 0;
    }
    ArtifactCells cells{};
    if (!ArtifactCellsReady(cells)) {
        SayArtifact(kArtifactLogError, kRefusalUnwired, name, "DestroyArtifact",
                    "nothing was destroyed");
        return 0;
    }
    void* found = ArtifactFindDefinition(cells, name);
    void* definition = found != nullptr ? found : cells.noDefinition;
    if (found == nullptr || !ArtifactDefinitionValid(definition)) {
        SayArtifact(kArtifactLogWarning, kRefusalUnknownName, name, "DestroyArtifact",
                    "nothing was destroyed");
        return 0;
    }
    unsigned char indestructible = 0;
    if (!SafeRead(definition, kArtifactDefinitionIndestructibleOffset, indestructible)) {
        SayArtifact(kArtifactLogError, kRefusalFault, name, "DestroyArtifact",
                    "the definition's indestructible byte could not be read - nothing was destroyed");
        return 0;
    }
    if (indestructible != 0) {
        SayArtifact(kArtifactLogWarning, kRefusalIndestructible, name, "DestroyArtifact",
                    "nothing was destroyed");
        return 0;
    }
    if (g_engine.artifactRemove == nullptr || g_engine.artifactFree == nullptr) {
        SayArtifact(kArtifactLogError, kRefusalUnwired, name, "DestroyArtifact",
                    "nothing was destroyed");
        return 0;
    }
    std::uint32_t ownedId = 0;
    if (!ArtifactFirstOwned(record, cells, definition, ownedId)) {
        SayArtifact(kArtifactLogWarning, kRefusalNotOwned, name, "DestroyArtifact",
                    "nothing was destroyed");
        return 0;
    }
    auto remove = reinterpret_cast<std::uintptr_t (__cdecl*)(void*, std::uint32_t*)>(
        g_engine.artifactRemove);
    auto free = reinterpret_cast<void (__cdecl*)(void*, std::uint32_t)>(g_engine.artifactFree);
    std::uint32_t local = ownedId;
    std::uintptr_t removed = 0;
    __try {
        removed = remove(character, &local);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        SayArtifact(kArtifactLogError, kRefusalFault, name, "DestroyArtifact",
                    "the engine's remove body faulted - nothing was destroyed");
        return 0;
    }
    if (removed == 0 || ArtifactListContainsId(record, local)) {
        SayArtifact(kArtifactLogWarning, kRefusalNotOwned, name, "DestroyArtifact",
                    "the id is not owned - nothing was destroyed");
        return 0;
    }
    bool freed = false;
    __try {
        free(cells.pool, local);
        freed = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        freed = false;
    }
    if (!freed) {
        SayArtifact(kArtifactLogError, kRefusalFault, name, "DestroyArtifact",
                    "the engine's free body faulted - the object was not freed");
        return 0;
    }
    if (ArtifactInstanceForId(cells, local) != nullptr) {
        SayArtifact(kArtifactLogError, kRefusalFault, name, "DestroyArtifact",
                    "the world object still resolves after the free - the destroy is incomplete");
        return 0;
    }
    return 1;
}

int __cdecl CharacterArtifactSet(void* character, int index, int* outId, char* outName,
                                 int nameCapacity, unsigned char* outActive,
                                 unsigned char* outEquipped) noexcept {
    ClearArtifactSetOutputs(outId, outName, nameCapacity, outActive, outEquipped);
    if (character == nullptr || !Alive(character)) return -1;
    void* record = nullptr;
    if (!SafeRead(character, kCharacterRecordOffset, record) || record == nullptr) return -1;
    ArtifactCells cells{};
    if (!ArtifactCellsReady(cells)) {
        SayArtifact(kArtifactLogError, kRefusalUnwired, nullptr, "ArtifactSet",
                    "answering no set");
        return -1;
    }
    bool readable = false;
    const int count = ArtifactListCount(record, readable);
    if (!readable || count < 0) return -1;
    if (index < 0) return count;
    if (outName == nullptr || nameCapacity <= 0) return -1;
    if (index >= count) return count;
    std::uint32_t id = 0;
    if (!ArtifactListIdAt(record, index, id)) return count;
    void* instance = ArtifactInstanceForId(cells, id);
    if (instance == nullptr) return count;
    void* definition = nullptr;
    if (!SafeRead(instance, kArtifactDefinitionOffset, definition) || definition == nullptr)
        return count;
    std::string type;
    if (!ReadArtifactDefinitionName(definition, type)) return count;
    if (type.size() + 1 > static_cast<std::size_t>(nameCapacity)) {
        ClearArtifactSetOutputs(outId, outName, nameCapacity, outActive, outEquipped);
        return -1;
    }
    unsigned char active = 0;
    unsigned char equipped = 0;
    SafeRead(instance, kArtifactActiveOffset, active);
    SafeRead(instance, kArtifactEquippedOffset, equipped);
    if (!WriteArtifactSetEntry(outId, outName, nameCapacity, outActive, outEquipped, id,
                               type.c_str(), type.size(), active, equipped)) {
        ClearArtifactSetOutputs(outId, outName, nameCapacity, outActive, outEquipped);
        return -1;
    }
    return count;
}

}  // namespace ck2net
