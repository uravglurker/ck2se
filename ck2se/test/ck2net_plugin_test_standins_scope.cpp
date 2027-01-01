// The scope stand-in, the stub interface and the id lookup.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

alignas(16) unsigned char g_scopeLive[kScopeContextBytes];
int g_scopeMarker = 0;
alignas(16) unsigned char g_scopeNullCharacter[0x1F0];  // the context's empty character: dead
int g_scopeScopeCharacter = 0;
int g_scopeTargetCharacter = 0;
int g_scopeTargetTitle = 0;
int g_scopeTargetObject = 0;
void* g_scopeVtable[17];
// The session cells the plugin resolves through the address library: the idler cell
// (DAT_141666c08) and the five default slots of a fresh context (202257..202261). The route
// fire reads them at call time, so a test sets the values here.
void* g_idlerCell = nullptr;
void* g_contextField58Cell = &g_scopeMarker;
void* g_contextField20Cell = &g_scopeMarker;
void* g_contextFieldA0Cell = &g_scopeMarker;
void* g_nullCharacterCell = &g_scopeNullCharacter;
void* g_contextField28Cell = &g_scopeMarker;
// The world pointer cell (202250): null, so the recalculation stop flag the source hook
// checks reads as clear if the detour is ever called.
void* g_modifierSourceWorldCell = nullptr;

void* __cdecl StandInCurrentBodyContext() { return g_scopeLive; }

int g_scopeClones = 0;
int g_scopeDestroys = 0;
int g_scopeChainCopies = 0;
int g_scopeResolves = 0;
int g_tier2Clones = 0;
int g_scopeUnexpectedIds = 0;
int g_scopeLastValueId = -1;
int g_scopeLastAllow = -1;
void* g_scopeLastInputCharacter = nullptr;
int g_scopeLastInputResultByte = -1;
int g_scopeFakeKindToken = 0;
bool g_scopeFaultClone = false;
bool g_scopeFaultResolve = false;
bool g_scopeFaultChainCopy = false;

// The chain a fire's FROM copy rebuilds: the nodes and table blocks 0x1406D3F90 would allocate,
// held here so the stand-in owns no memory it cannot free.
constexpr std::size_t kStandInTableOffset = 0xe8;
constexpr std::size_t kStandInTableBytes = 0x40;
constexpr int kStandInChainNodeCount = 32;
constexpr int kStandInChainTableCount = 32;
alignas(16) unsigned char g_scopeChainNodes[kStandInChainNodeCount][kScopeContextBytes];
unsigned char g_scopeChainTables[kStandInChainTableCount][kStandInTableBytes];
int g_scopeChainNodeCount = 0;
int g_scopeChainTableCount = 0;




StandInTarget g_standInTargets[kStandInTargetCount] = {};
int g_standInTargetCount = 0;
int g_eventTargetSaves = 0;
int g_eventTargetResolves = 0;
int g_eventTargetLastIndex = -1;
void* g_eventTargetLastScope = nullptr;
void* g_eventTargetLastContext = nullptr;
void* g_eventTargetLastCharacter = nullptr;
void* g_eventTargetLastTitle = nullptr;
std::uint32_t g_eventTargetLastMarker = 0;
std::uint32_t g_eventTargetLastProvince = 0;
int g_eventTargetArmCalls = 0;
alignas(16) unsigned char g_eventTargetCharacter[0x1F0];
alignas(16) unsigned char g_eventTargetDeadCharacter[0x1F0];
alignas(16) unsigned char g_eventTargetCourtier[0x1F0];

void ResetStandInTargets() {
    g_standInTargetCount = 0;
    g_eventTargetSaves = 0;
    g_eventTargetResolves = 0;
    g_eventTargetLastIndex = -1;
    g_eventTargetLastScope = nullptr;
    g_eventTargetLastContext = nullptr;
    g_eventTargetLastCharacter = nullptr;
    g_eventTargetLastTitle = nullptr;
    g_eventTargetLastMarker = 0;
    g_eventTargetLastProvince = 0;
    std::memset(g_standInTargets, 0, sizeof(g_standInTargets));
    std::memset(g_eventTargetCharacter, 0, sizeof(g_eventTargetCharacter));
    std::memset(g_eventTargetDeadCharacter, 0, sizeof(g_eventTargetDeadCharacter));
    std::memset(g_eventTargetCourtier, 0, sizeof(g_eventTargetCourtier));
    g_eventTargetCharacter[0x1e9] = 2;
    g_eventTargetDeadCharacter[0x1e9] = 0;
    g_eventTargetCourtier[0x1e9] = 2;
}

void __cdecl StandInEventTargetSave(void* context, int nameIndex, void* scope, int /*reserved*/) {
    ++g_eventTargetSaves;
    g_eventTargetLastIndex = nameIndex;
    g_eventTargetLastScope = scope;
    g_eventTargetLastContext = context;
    auto* bytes = static_cast<unsigned char*>(scope);
    g_eventTargetLastMarker = *reinterpret_cast<std::uint32_t*>(bytes + 0x10);
    g_eventTargetLastProvince = *reinterpret_cast<std::uint32_t*>(bytes + 0x14);
    g_eventTargetLastTitle = *reinterpret_cast<void**>(bytes + 0x60);
    void* stored = *reinterpret_cast<void**>(bytes + 0x48);
    g_eventTargetLastCharacter = stored;
    ++g_eventTargetArmCalls;

    // The engine's own order (0x1406D58B0#L68-L103): province id, live character, title vtable +0x40.
    int kind = 0;
    void* object = nullptr;
    std::uint32_t province = 0;
    if (g_eventTargetLastProvince != 0) {
        kind = 3;
        province = g_eventTargetLastProvince;
        object = reinterpret_cast<void*>(static_cast<std::uintptr_t>(province));
    } else if (stored != nullptr && (*(static_cast<unsigned char*>(stored) + 0x1e9) & 2) != 0) {
        kind = 1;
        object = stored;
    } else if (g_eventTargetLastTitle != nullptr) {
        auto** vtable = *reinterpret_cast<void***>(g_eventTargetLastTitle);
        auto valid = reinterpret_cast<unsigned char(__cdecl*)(void*)>(vtable[0x40 / sizeof(void*)]);
        if (valid != nullptr && valid(g_eventTargetLastTitle) != 0) {
            kind = 2;
            object = g_eventTargetLastTitle;
        }
    }

    for (int index = 0; index < g_standInTargetCount; ++index) {
        if (g_standInTargets[index].nameIndex == nameIndex) {
            g_standInTargets[index].character = kind == 1 ? object : nullptr;
            g_standInTargets[index].title = kind == 2 ? object : nullptr;
            g_standInTargets[index].province = province;
            g_standInTargets[index].kind = kind;
            return;
        }
    }
    if (g_standInTargetCount >= kStandInTargetCount) return;
    StandInTarget& entry = g_standInTargets[g_standInTargetCount];
    entry.nameIndex = nameIndex;
    entry.character = kind == 1 ? object : nullptr;
    entry.title = kind == 2 ? object : nullptr;
    entry.province = province;
    entry.kind = kind;
    ++g_standInTargetCount;
}

void __cdecl StandInScopeClear(void* self) {
    auto* bytes = static_cast<unsigned char*>(self);
    *reinterpret_cast<std::int64_t*>(bytes + 0x10) = 0;
    *reinterpret_cast<std::int64_t*>(bytes + 0x18) = -1;
    *reinterpret_cast<std::int64_t*>(bytes + 0x30) = -1;
    *reinterpret_cast<std::int64_t*>(bytes + 0x38) = -1;
    *reinterpret_cast<std::int32_t*>(bytes + 0x40) = -1;
    *reinterpret_cast<void**>(bytes + 0x48) = &g_scopeNullCharacter;
    *reinterpret_cast<void**>(bytes + 0x58) = &g_scopeMarker;
    *reinterpret_cast<void**>(bytes + 0x60) = &g_scopeMarker;
}

void __cdecl StandInScopeSetCharacter(void* context, void* character) {
    ++g_tier2SetCharCalls;
    // 0x1400EBA10#L8: the clear is skipped when the target is already the context's +0x48 and is
    // alive - the reason a read of the body's own scope leaves the rest of the context alone.
    void* current = *reinterpret_cast<void**>(static_cast<unsigned char*>(context) + 0x48);
    if (character != nullptr && character == current &&
        (*(static_cast<unsigned char*>(character) + 0x1e9) & 2) != 0) {
        return;
    }
    StandInScopeClear(context);
    *reinterpret_cast<void**>(static_cast<unsigned char*>(context) + 0x48) =
        character != nullptr ? character : &g_scopeNullCharacter;
}

void __cdecl StandInScopeClone(void* destination, const void* source, char deep) {
    if (g_scopeFaultClone) {
        g_scopeFaultClone = false;
        *reinterpret_cast<volatile int*>(16) = 1;
    }
    ++g_scopeClones;
    void* vtable = *reinterpret_cast<void**>(destination);
    std::memcpy(destination, source, kScopeContextBytes);
    *reinterpret_cast<void**>(destination) = vtable;
    // 0x1406D5510: a clone never carries the source's owned chain (root/from/prev children), and a
    // shallow one drops the target table too (#L111-L112); only a deep clone copies it.
    auto* bytes = static_cast<unsigned char*>(destination);
    *reinterpret_cast<void**>(bytes + 0xf0) = nullptr;
    *reinterpret_cast<void**>(bytes + 0xf8) = nullptr;
    *reinterpret_cast<void**>(bytes + 0x100) = nullptr;
    if (deep == 0) *reinterpret_cast<void**>(bytes + kStandInTableOffset) = nullptr;
}

// 0x1406D3F90: the destination's three chain slots start at itself, the source's own chain is
// rebuilt node by node (that walk stops at depth 6, so a copied chain is at most five nodes), and
// the scope whose FROM is itself hands a copy of its target table to the node that ends the chain
// (#L61-L90). The rebuild counts as a clone, the way the engine's own FUN_1406D5510 call does.
void __cdecl StandInScopeChainCopy(void* destination, const void* source, int depth) {
    ++g_scopeChainCopies;
    if (g_scopeFaultChainCopy) {
        g_scopeFaultChainCopy = false;
        *reinterpret_cast<volatile int*>(16) = 1;
    }
    auto* bytes = static_cast<unsigned char*>(destination);
    *reinterpret_cast<void**>(bytes + 0xb0) = destination;
    *reinterpret_cast<void**>(bytes + 0xb8) = destination;
    *reinterpret_cast<void**>(bytes + 0xc0) = destination;
    auto* from = const_cast<unsigned char*>(static_cast<const unsigned char*>(source));
    void* next = *reinterpret_cast<void**>(from + 0xb8);
    if (next != source && next != nullptr && depth + 1 < 6 &&
        g_scopeChainNodeCount < kStandInChainNodeCount) {
        auto* child = g_scopeChainNodes[g_scopeChainNodeCount++];
        std::memset(child, 0, kScopeContextBytes);
        *reinterpret_cast<void**>(child) = g_scopeVtable;
        StandInScopeClone(child, next, 1);
        *reinterpret_cast<void**>(bytes + 0xf8) = child;
        *reinterpret_cast<void**>(bytes + 0xb8) = child;
        StandInScopeChainCopy(child, next, depth + 1);
        return;
    }
    void* table = *reinterpret_cast<void**>(from + kStandInTableOffset);
    if (table == nullptr || g_scopeChainTableCount >= kStandInChainTableCount) return;
    auto* copy = g_scopeChainTables[g_scopeChainTableCount++];
    std::memcpy(copy, table, kStandInTableBytes);
    *reinterpret_cast<void**>(bytes + kStandInTableOffset) = copy;
}

// 0x1406D3BC0 frees the three chain children a clone owns; the balance line needs the same count.
void __cdecl StandInScopeDestroy(void* context) {
    if (context == nullptr) return;
    ++g_scopeDestroys;
    auto* bytes = static_cast<unsigned char*>(context);
    const std::size_t slots[3] = {0xf0, 0xf8, 0x100};
    for (std::size_t offset : slots) {
        void* child = *reinterpret_cast<void**>(bytes + offset);
        if (child != nullptr && child != context) StandInScopeDestroy(child);
    }
}

void __cdecl StandInScopeResolve(void* value, const void* in, void* out, char allow) {
    ++g_scopeResolves;
    g_scopeLastAllow = allow;
    g_scopeLastValueId = static_cast<const std::int32_t*>(value)[1];
    g_scopeLastInputCharacter =
        *reinterpret_cast<void* const*>(static_cast<const unsigned char*>(in) + 0x48);
    g_scopeLastInputResultByte = static_cast<const unsigned char*>(in)[0xd4];
    auto* bytes = static_cast<unsigned char*>(out);

    if (g_scopeFaultResolve) {
        g_scopeFaultResolve = false;
        *reinterpret_cast<volatile int*>(16) = 1;
    }

    const auto* valueBytes = static_cast<const unsigned char*>(value);
    if ((valueBytes[0x48] & 0x01) != 0) {
        const int targetIndex = *reinterpret_cast<const std::int32_t*>(valueBytes + 0x28);
        ++g_eventTargetResolves;
        const StandInTarget* entry = nullptr;
        for (int index = 0; index < g_standInTargetCount; ++index) {
            if (g_standInTargets[index].nameIndex == targetIndex) {
                entry = &g_standInTargets[index];
                break;
            }
        }
        // The reader's own order (0x1406DB670#L2042-L2124): province slot, character, title.
        if (entry != nullptr && entry->kind == 3) {
            StandInScopeClear(out);
            *reinterpret_cast<std::uint32_t*>(bytes + 0x14) = entry->province;
            *reinterpret_cast<std::uint32_t*>(bytes + 0x10) = 1;
            return;
        }
        if (entry != nullptr && entry->kind == 2) {
            StandInScopeClear(out);
            *reinterpret_cast<void**>(bytes + 0x60) =
                entry->title != nullptr ? entry->title : static_cast<void*>(&g_scopeMarker);
            return;
        }
        if (entry != nullptr && entry->kind == 5) {
            // An unwrapped slot the reader filled: the entry's other object or registry slot.
            StandInScopeClear(out);
            *reinterpret_cast<void**>(bytes + 0x58) = &g_scopeTargetObject;
            return;
        }
        const bool alive = entry != nullptr && entry->character != nullptr &&
                           (*(static_cast<unsigned char*>(entry->character) + 0x1e9) & 2) != 0;
        if (!alive) {
            bytes[0xd4] = 0;
            return;
        }
        if (entry->character != *reinterpret_cast<void**>(bytes + 0x48)) {
            StandInScopeClear(out);
            *reinterpret_cast<void**>(bytes + 0x48) = entry->character;
        }
        return;
    }

    const int id = g_scopeLastValueId;

    if (g_scopeFakeKindToken != 0) {
        *reinterpret_cast<std::int32_t*>(bytes + 0x8) = g_scopeFakeKindToken;
        return;
    }

    switch (id) {
        case 10021:  // father
        case 10426:  // root: a context row, reported as the scope's character
        case 10994:  // liege
            *reinterpret_cast<void**>(bytes + 0x48) = &g_scopeTargetCharacter;
            return;
        case 11179:  // primary_title
            *reinterpret_cast<void**>(bytes + 0x60) = &g_scopeTargetTitle;
            return;
        case 10140:  // capital
            *reinterpret_cast<std::uint32_t*>(bytes + 0x14) = 42;
            *reinterpret_cast<std::uint32_t*>(bytes + 0x10) = 1;
            return;
        case 10528:  // sea_zone: the census slot says "character"; the arm writes a province
            *reinterpret_cast<std::uint32_t*>(bytes + 0x14) = 77;
            *reinterpret_cast<std::uint32_t*>(bytes + 0x10) = 1;
            return;
        case 14189:  // new_bloodline
            *reinterpret_cast<std::uint32_t*>(bytes + 0x34) = 7;
            return;
        case 11170:  // realm
            *reinterpret_cast<void**>(bytes + 0x60) = &g_scopeTargetObject;
            return;
        case 11734: {  // fromfrom
            auto* from = static_cast<unsigned char*>(
                *reinterpret_cast<void**>(static_cast<unsigned char*>(const_cast<void*>(in)) +
                                          0xb8));
            if (from == nullptr) {
                bytes[0xd4] = 0;
                return;
            }
            auto* fromfrom =
                *reinterpret_cast<unsigned char**>(from + 0xb8);
            if (fromfrom == nullptr) {
                bytes[0xd4] = 0;
                return;
            }
            *reinterpret_cast<void**>(bytes + 0x48) =
                *reinterpret_cast<void**>(fromfrom + 0x48);
            return;
        }
        case 10885:  // capital_holding: the title slot, and not the province marker
            *reinterpret_cast<void**>(bytes + 0x60) = &g_scopeTargetTitle;
            *reinterpret_cast<std::uint32_t*>(bytes + 0x10) = 0;
            return;
        case 10736:  // father_even_if_dead: this character has no recorded father
            bytes[0xd4] = 0;
            return;
        default:
            ++g_scopeUnexpectedIds;
            bytes[0xd4] = 0;
            return;
    }
}

void BuildScopeStandIn() {
    for (int slot = 0; slot < 17; ++slot) {
        g_scopeVtable[slot] = static_cast<void*>(&g_scopeMarker);
    }
    g_scopeVtable[7] = reinterpret_cast<void*>(&StandInScopeClear);

    std::memset(g_scopeLive, 0, sizeof(g_scopeLive));
    *reinterpret_cast<void**>(g_scopeLive) = g_scopeVtable;
    *reinterpret_cast<void**>(g_scopeLive + 0x48) = &g_scopeTargetCharacter;
    *reinterpret_cast<void**>(g_scopeLive + 0x50) = &g_scopeTargetCharacter;
    *reinterpret_cast<void**>(g_scopeLive + 0x58) = &g_scopeMarker;
    *reinterpret_cast<void**>(g_scopeLive + 0x60) = &g_scopeMarker;
    *reinterpret_cast<void**>(g_scopeLive + 0xb0) = g_scopeLive;
    *reinterpret_cast<void**>(g_scopeLive + 0xb8) = g_scopeLive;
    *reinterpret_cast<void**>(g_scopeLive + 0xc0) = g_scopeLive;
    g_scopeLive[0xd4] = 0;
    g_scopeChainNodeCount = 0;
    g_scopeChainTableCount = 0;
    g_scopeFaultChainCopy = false;
}

bool g_missingCharacterIds = false;         // withhold the proving bodies
bool g_missingCharacterEntryPoints = false; // withhold the engine calls they make
bool g_missingArtifactIds = false;          // withhold the artifact bodies and the finder
bool g_missingConsoleExecute = false;       // withhold the console executor (POST /game/console)
bool g_missingWorldCtor = false;
bool g_missingDailyUpdate = false;            // withhold the world ctor (the load epoch)
bool g_missingByIdContext = false;          // withhold ById's context clone/set/vtable
bool g_missingVariableResolver = false;     // withhold only the variable store resolver
bool g_missingDecisionCtor = false;          // withhold one address the decision rests on
bool g_missingEventCtor = false;             // withhold one address the event rests on
bool g_missingTier2Parse = false;            // withhold the trigger parse entry
bool g_missingScriptedRows = false;          // withhold the named-path rows


int g_witnessResolutions = 0;

// A stand-in world for the province technology read: the world cell at +0x278 holds the
// province pointer table, province 42 is this record, and +0x110 points at its level array.
alignas(16) unsigned char g_provinceWorld[0x288];
alignas(16) unsigned char g_provinceTable[43 * sizeof(void*)];
alignas(16) unsigned char g_provinceRecord[0x140];
alignas(16) int g_provinceTechLevels[8];
alignas(16) unsigned char g_provinceTechRecord[0x478];
bool g_provinceTechMode = false;

int __cdecl StandInTechCount() { return 1; }
void* __cdecl StandInTechRecord(unsigned int index) {
    return index == 0 ? g_provinceTechRecord : nullptr;
}

void BuildProvinceTechStandIn() {
    std::memset(g_provinceWorld, 0, sizeof(g_provinceWorld));
    std::memset(g_provinceTable, 0, sizeof(g_provinceTable));
    std::memset(g_provinceRecord, 0, sizeof(g_provinceRecord));
    std::memset(g_provinceTechLevels, 0, sizeof(g_provinceTechLevels));
    std::memset(g_provinceTechRecord, 0, sizeof(g_provinceTechRecord));
    g_provinceTechLevels[0] = 3000;  // level 3 in the x1000 store
    void* levels = g_provinceTechLevels;
    std::memcpy(g_provinceRecord + 0x110, &levels, sizeof(levels));
    void* record = g_provinceRecord;
    std::memcpy(g_provinceTable + 42 * sizeof(void*), &record, sizeof(record));
    void* table = g_provinceTable;
    std::memcpy(g_provinceWorld + 0x278, &table, sizeof(table));
    void* tableEnd = g_provinceTable + sizeof(g_provinceTable);
    std::memcpy(g_provinceWorld + 0x280, &tableEnd, sizeof(tableEnd));
    g_worldCell = g_provinceWorld;
    g_provinceTechMode = true;
    const char* name = "TECH_CONSTRUCTION";
    const std::uint64_t size = std::strlen(name);
    const std::uint64_t capacity = 31;
    std::memcpy(g_provinceTechRecord + 0x450, &name, sizeof(name));
    std::memcpy(g_provinceTechRecord + 0x460, &size, sizeof(size));
    std::memcpy(g_provinceTechRecord + 0x468, &capacity, sizeof(capacity));
}

// The settlement writer the add/remove_building effects call: it appends to the caller's +0x50
// vector. The stand-in keeps the storage, so the record the plugin passes is the one whose vector
// ends up holding the building - pass the CTitle and the record's vector stays as the test set it.
void* g_holdingStore[16] = {};
int g_holdingCount = 0;
int g_holdingWrites = 0;

void HoldingVectorWrite(void* title) {
    auto* at = static_cast<unsigned char*>(title);
    void* begin = g_holdingStore;
    void* end = g_holdingStore + g_holdingCount;
    std::memcpy(at + 0x50, &begin, sizeof(begin));
    std::memcpy(at + 0x58, &end, sizeof(end));
}

// The add writer: (record, building, ...) appends the building to the record's +0x50 vector.
int __cdecl StandInHoldingAddBuilding(void* title, void* building, char, char) {
    if (title == nullptr || building == nullptr) return 0;
    ++g_holdingWrites;
    for (int index = 0; index < g_holdingCount; ++index) {
        if (g_holdingStore[index] == building) return 1;
    }
    if (g_holdingCount < 16) g_holdingStore[g_holdingCount++] = building;
    HoldingVectorWrite(title);
    return 1;
}

// The remove writer: (record, building, ...) takes it out.
int __cdecl StandInHoldingRemoveBuilding(void* title, void* building, char) {
    if (title == nullptr || building == nullptr) return 0;
    for (int index = 0; index < g_holdingCount; ++index) {
        if (g_holdingStore[index] != building) continue;
        for (int move = index; move + 1 < g_holdingCount; ++move)
            g_holdingStore[move] = g_holdingStore[move + 1];
        --g_holdingCount;
        break;
    }
    HoldingVectorWrite(title);
    return 1;
}

// Bulk override-class stand-ins: class ids mapped by a test to its own vtables, checked before
// the manifest.
constexpr int kStubOverrideClassMax = 128;
struct StubOverrideClass {
    std::uint64_t id;
    std::uintptr_t address;
};
StubOverrideClass g_stubOverrideClasses[kStubOverrideClassMax];
int g_stubOverrideClassCount = 0;

void StubAddOverrideClass(std::uint64_t id, void* vtable) {
    for (int index = 0; index < g_stubOverrideClassCount; ++index) {
        if (g_stubOverrideClasses[index].id == id) {
            g_stubOverrideClasses[index].address = reinterpret_cast<std::uintptr_t>(vtable);
            return;
        }
    }
    if (g_stubOverrideClassCount < kStubOverrideClassMax) {
        g_stubOverrideClasses[g_stubOverrideClassCount++] =
            StubOverrideClass{id, reinterpret_cast<std::uintptr_t>(vtable)};
    }
}

void StubClearOverrideClasses() { g_stubOverrideClassCount = 0; }

// The engine string destructor (id 2640 / 0x1400AF430) the content string-list writer calls when a
// shorter list drops trailing elements on an existing definition.
bool g_missingEngineStringDestroy = false;
int g_engineStringDestroyCalls = 0;

void __cdecl StandInEngineStringDestroy(void* at) {
    ++g_engineStringDestroyCalls;
    if (at == nullptr) return;
    reinterpret_cast<std::string*>(at)->~basic_string();
    std::memset(at, 0, 0x20);
}

std::uintptr_t __cdecl StubLookup(std::uint64_t id) {
    if (id == 17276) return reinterpret_cast<std::uintptr_t>(&StandInHoldingAddBuilding);
    for (int index = 0; index < g_stubOverrideClassCount; ++index) {
        if (g_stubOverrideClasses[index].id == id) return g_stubOverrideClasses[index].address;
    }
    if (id == 17277) return reinterpret_cast<std::uintptr_t>(&StandInHoldingRemoveBuilding);
    if (g_provinceTechMode && id == 17769)
        return reinterpret_cast<std::uintptr_t>(&StandInTechCount);
    if (g_provinceTechMode && id == 17774)
        return reinterpret_cast<std::uintptr_t>(&StandInTechRecord);
    const std::uintptr_t address = ManifestAddress(id);

    const std::uintptr_t emptyTitleCellAddress = ManifestAddressNamed("empty_title_cell");
    if (address != 0 && address == emptyTitleCellAddress) {
        return g_missingTitleCells || g_missingEmptyTitleCell
                   ? 0
                   : reinterpret_cast<std::uintptr_t>(&g_titleEmptyCell);
    }
    const std::uintptr_t titlePoolCellAddress = ManifestAddressNamed("title_pool");
    if (address != 0 && address == titlePoolCellAddress) {
        return g_missingTitleCells ? 0
                                   : reinterpret_cast<std::uintptr_t>(&g_titlePoolCell);
    }
    const std::uintptr_t worldPointerCellAddress = ManifestAddressNamed("world_pointer");
    if (address != 0 && address == worldPointerCellAddress) {
        return g_missingWorldPointerCell ? 0
                                         : reinterpret_cast<std::uintptr_t>(&g_worldCell);
    }
    if (address == 0x141666C08) return reinterpret_cast<std::uintptr_t>(&g_idlerCell);
    if (address == 0x141666C68) return reinterpret_cast<std::uintptr_t>(&g_contextField58Cell);
    if (address == 0x141666C70) return reinterpret_cast<std::uintptr_t>(&g_contextField20Cell);
    if (address == 0x141666C78) return reinterpret_cast<std::uintptr_t>(&g_contextFieldA0Cell);
    if (address == 0x141666C80) return reinterpret_cast<std::uintptr_t>(&g_nullCharacterCell);
    if (address == 0x141666C90) return reinterpret_cast<std::uintptr_t>(&g_contextField28Cell);
    if (address == 0x141666CA0) {
        return reinterpret_cast<std::uintptr_t>(&g_modifierSourceWorldCell);
    }
    if (address == 0x141089CF0) {
        return reinterpret_cast<std::uintptr_t>(g_titleRecordClass);
    }
    if (address == 0x14108FA18) {
        return reinterpret_cast<std::uintptr_t>(g_titleVtable);
    }
    // 18147 -> 0x140A87680: the title DB's own name finder. 18148 is 0x140A87780, a vector
    // walker with no stand-in, which is how a finder resolved by the wrong id fails here.
    if (address == 0x140A87680) {
        return reinterpret_cast<std::uintptr_t>(&StandInMinorTitleFind);
    }
    // defined_text's 0x120 entry ctor (id 8820 -> 0x140462AC0). The harness builds the provider
    // through the bespoke builder and reads the entry layout back. Its evaluator (id 8825 ->
    // 0x140462F60) resolves so the callback detour installs; the trampoline is the stand-in.
    if (address == 0x140462AC0) {
        return reinterpret_cast<std::uintptr_t>(&StandInDefinedTextEntryCtor);
    }
    if (address == 0x140462F60) {
        return address;
    }
    // The minor-title ctor and hash insert: resolved so the registration's wiring check passes,
    // never called (this harness does not run the applier for a minor title).
    if (address == 0x140A7A340) {
        return reinterpret_cast<std::uintptr_t>(&StandInMinorTitleCtor);
    }
    // religion_feature child ctor (id 17014) and token finder (id 16768).
    if (address == 0x140992B70) {
        return reinterpret_cast<std::uintptr_t>(&StandInReligionFeatureGroupCtor);
    }
    if (address == 0x1409C4570) {
        return reinterpret_cast<std::uintptr_t>(&StandInReligionFeatureChildCtor);
    }
    if (address == 0x1409927F0) {
        return reinterpret_cast<std::uintptr_t>(&StandInReligionFeatureFind);
    }
    // objective and execution_method content-kind ctors (ids 7050 and 6923).
    if (address == 0x140367250) {
        return reinterpret_cast<std::uintptr_t>(&StandInObjectiveCtor);
    }
    if (address == 0x140354810) {
        return reinterpret_cast<std::uintptr_t>(&StandInExecutionMethodCtor);
    }
    if (address == 0x140A874E0) {
        return reinterpret_cast<std::uintptr_t>(&StandInMinorTitleInsert);
    }
    // The job-title ctor and object finaliser (ids 18048 and 18057).
    if (address == 0x140A780B0) {
        return reinterpret_cast<std::uintptr_t>(&StandInJobTitleCtor);
    }
    if (address == 0x140A79900) {
        return reinterpret_cast<std::uintptr_t>(&StandInJobTitleFinaliser);
    }
    // The culture/culture_group content kinds: group ctor/finder, culture ctor/hash insert/find,
    // the alias map, the name-list vector pushes and the embedded block namer.
    // The religion/religion_group content kinds: group ctor/find, religion ctor, the clone
    // insert FUN_140991270, the linker FUN_14099D5C0, the finaliser FUN_14099EB30 and the
    // clone finder FUN_1409A6760 (which the runtime tests use too).
    if (address == 0x140992C90) {
        return reinterpret_cast<std::uintptr_t>(&StandInReligionContentGroupCtor);
    }
    if (address == 0x140992720) {
        if (g_religionContentMode)
            return reinterpret_cast<std::uintptr_t>(&StandInReligionContentGroupFind);
        return g_missingCharacterEntryPoints
                   ? 0
                   : reinterpret_cast<std::uintptr_t>(&StandInReligionGroupFind);
    }
    if (address == 0x1409940E0) {
        return reinterpret_cast<std::uintptr_t>(&StandInReligionContentCtor);
    }
    if (address == 0x140991270) {
        return reinterpret_cast<std::uintptr_t>(&StandInReligionContentClone);
    }
    if (address == 0x14099D5C0) {
        return reinterpret_cast<std::uintptr_t>(&StandInReligionContentLinker);
    }
    if (address == 0x14099EB30) {
        return reinterpret_cast<std::uintptr_t>(&StandInReligionContentFinaliser);
    }
    if (address == 0x1409A6760) {
        if (g_religionContentMode)
            return reinterpret_cast<std::uintptr_t>(&StandInReligionContentFind);
        return g_missingCharacterEntryPoints
                   ? 0
                   : reinterpret_cast<std::uintptr_t>(&StandInReligionFind);
    }
    // The culture/culture_group content kinds: group ctor/finder, culture ctor/hash insert/find,
    // the alias map, the name-list vector pushes and the embedded block namer.
    if (address == 0x14045C850) {
        return reinterpret_cast<std::uintptr_t>(&StandInCultureContentGroupCtor);
    }
    if (address == 0x14045C690) {
        return reinterpret_cast<std::uintptr_t>(&StandInCultureContentGroupFind);
    }
    if (address == 0x14045C770) {
        return reinterpret_cast<std::uintptr_t>(&StandInCultureContentAliasMap);
    }
    if (address == 0x14045DD90) {
        if (g_cultureContentMode)
            return reinterpret_cast<std::uintptr_t>(&StandInCultureContentCtor);
        if (g_missingCharacterIds) return 0;
        ++g_witnessResolutions;
        return address;
    }
    if (address == 0x140461EE0) {
        return reinterpret_cast<std::uintptr_t>(&StandInCultureContentHashInsert);
    }
    if (address == 0x140461F80) {
        if (g_cultureContentMode)
            return reinterpret_cast<std::uintptr_t>(&StandInCultureContentFind);
        return g_missingCharacterEntryPoints
                   ? 0
                   : reinterpret_cast<std::uintptr_t>(&StandInCultureFind);
    }
    if (address == 0x140169E00) {
        return reinterpret_cast<std::uintptr_t>(&StandInCultureContentStringVectorPush);
    }
    if (address == 0x1400EB720) {
        return reinterpret_cast<std::uintptr_t>(&StandInCultureContentIntVectorPush);
    }
    if (address == 0x140870910) {
        return reinterpret_cast<std::uintptr_t>(&StandInCultureContentBlockName);
    }
    if (address == 0x1407B9820) {
        return reinterpret_cast<std::uintptr_t>(&StandInCultureContentGraphicalManager);
    }
    if (address == 0x1407BA2E0) {
        return reinterpret_cast<std::uintptr_t>(&StandInCultureContentGraphicalLookup);
    }
    // The job_action ctor and object finaliser (ids 6536 and 6543).
    if (address == 0x140332120) {
        return reinterpret_cast<std::uintptr_t>(&StandInJobActionCtor);
    }
    if (address == 0x140332A30) {
        return reinterpret_cast<std::uintptr_t>(&StandInJobActionFinaliser);
    }
    // The council_position object ctor (id 8232).
    if (address == 0x140407FD0) {
        return reinterpret_cast<std::uintptr_t>(&StandInCouncilPositionCtor);
    }
    // The cb_type object ctor (id 4361).
    if (address == 0x1401A9DE0) {
        return reinterpret_cast<std::uintptr_t>(&StandInCbTypeCtor);
    }
    // The mercenary object ctor (id 14899), bespoke hash insert (id 14912) and name finder
    // (id 8446): the harness drives the real content applier over the mercenary stand-in.
    if (address == 0x14082F990) {
        return reinterpret_cast<std::uintptr_t>(&StandInMercenaryCtor);
    }
    // The retinue_subunit object ctor (id 17095) and linear-scan finder (id 17108).
    if (address == 0x1409D1AE0) {
        return reinterpret_cast<std::uintptr_t>(&StandInRetinueCtor);
    }
    if (address == 0x1409D2EB0) {
        return reinterpret_cast<std::uintptr_t>(&StandInRetinueFind);
    }
    // The wonder / wonder_upgrade ctors (ids 21629/21752) and the two collection append helpers
    // (FUN_140C09450 id 21734, FUN_14026F4F0 id 5289).
    if (address == 0x140BF7C20) {
        return reinterpret_cast<std::uintptr_t>(&StandInWonderCtor);
    }
    if (address == 0x140C0AA60) {
        return reinterpret_cast<std::uintptr_t>(&StandInWonderUpgradeCtor);
    }
    if (address == 0x140C09450) {
        return reinterpret_cast<std::uintptr_t>(&StandInTokenListAppend);
    }
    if (address == 0x14026F4F0) {
        return reinterpret_cast<std::uintptr_t>(&StandInUpgradeRefAppend);
    }
    // trade_route / offmap_power / offmap_policy / offmap_status content kinds.
    if (address == 0x140A9ECE0) {
        return reinterpret_cast<std::uintptr_t>(&StandInTradeRouteCtor);
    }
    if (address == 0x140AA1A60) {
        return reinterpret_cast<std::uintptr_t>(&StandInTradeRouteHashInsert);
    }
    if (address == 0x140AA1B20) {
        return reinterpret_cast<std::uintptr_t>(&StandInTradeRouteFind);
    }
    if (address == 0x1408A06C0) {
        return reinterpret_cast<std::uintptr_t>(&StandInOffmapPowerCtor);
    }
    if (address == 0x1408A2500) {
        return reinterpret_cast<std::uintptr_t>(&StandInOffmapPowerFind);
    }
    if (address == 0x1400EB7B0) {
        return reinterpret_cast<std::uintptr_t>(&StandInIntTokenGrow);
    }
    // The government object ctor (id 14070), its holding/tier index maps (ids 17322/17933).
    if (address == 0x1407AE330) {
        return reinterpret_cast<std::uintptr_t>(&StandInGovernmentCtor);
    }
    if (address == 0x1409FA640) {
        return reinterpret_cast<std::uintptr_t>(&StandInHoldingIndexMap);
    }
    if (address == 0x140A4E9D0) {
        return reinterpret_cast<std::uintptr_t>(&StandInTierMap);
    }
    if (address == 0x140831770) {
        return reinterpret_cast<std::uintptr_t>(&StandInOpinionModifierInsert);
    }
    if (address == 0x140431CC0) {
        return reinterpret_cast<std::uintptr_t>(&StandInOpinionModifierFind);
    }
    // The trait ctor, hash insert, name finder and object finaliser (ids 18399, 18443, 18444
    // and 18424): the harness drives the real content applier and fan-out over this registry.
    if (address == 0x140AA4300) {
        return reinterpret_cast<std::uintptr_t>(&StandInTraitCtor);
    }
    if (address == 0x140AAB140) {
        return reinterpret_cast<std::uintptr_t>(&StandInTraitHashInsert);
    }
    if (address == 0x140AAB200) {
        return reinterpret_cast<std::uintptr_t>(&StandInTraitFind);
    }
    if (address == 0x140AA7550) {
        return reinterpret_cast<std::uintptr_t>(&StandInTraitFinaliser);
    }
    // The succession_voting object ctor (id 17703), stance ctor (17701) and token finder (17709).
    if (address == 0x140A2DBE0) {
        return reinterpret_cast<std::uintptr_t>(&StandInSuccessionVotingCtor);
    }
    if (address == 0x140A2DA60) {
        return reinterpret_cast<std::uintptr_t>(&StandInSuccessionVotingStanceCtor);
    }
    if (address == 0x140A2E3A0) {
        return reinterpret_cast<std::uintptr_t>(&StandInSuccessionVotingFind);
    }
    // The opinion-modifier ctor, hash insert and name-hash finder (ids 15649, 4373 and 4374):
    // the harness drives the real content applier over this registry.
    if (address == 0x1408B0CB0) {
        return reinterpret_cast<std::uintptr_t>(&StandInOpinionModifierCtor);
    }
    if (address == 0x1401AC860) {
        return reinterpret_cast<std::uintptr_t>(&StandInOpinionModifierInsert);
    }
    if (address == 0x1401AC900) {
        return reinterpret_cast<std::uintptr_t>(&StandInActionAwareFind);
    }
    // The nickname ctor (15308, 0x140875F70): the 0x148-byte definition the loaders build. Its
    // hash insert and name finder are the two ids above, which take a hash header - the nickname
    // DB's sits at +0x28, and registry.count is what points the applier there.
    if (address == 0x140875F70) {
        return reinterpret_cast<std::uintptr_t>(&StandInNicknameCtor);
    }
    // The event-modifier in-place definition ctor and its name-hash insert (ids 15264 and 15289).
    if (address == 0x1408700E0) {
        return reinterpret_cast<std::uintptr_t>(&StandInEventModifierDefinitionCtor);
    }
    if (address == 0x140874C60) {
        return reinterpret_cast<std::uintptr_t>(&StandInEventModifierDefinitionInsert);
    }
    // The decision filter path's token-table probe (id 4204) and its map global (id 202246).
    if (address == 0x1401849A0) {
        return g_missingCharacterEntryPoints
                   ? 0
                   : reinterpret_cast<std::uintptr_t>(&StandInTokenProbe);
    }
    if (address == 0x14165CBC8) {
        return reinterpret_cast<std::uintptr_t>(&g_tokenNameMapStandIn);
    }
    // The game-rule DB: the record ctor (13348), the by-id binary search (13345), the two vector
    // grows (13371 for the records, 13372 for the options), the u32 growth (3101) and the loader's
    // tail (13347). The token table (0x140C37D50) is already the interner above.
    if (address == 0x1407307E0) {
        return reinterpret_cast<std::uintptr_t>(&StandInGameRuleCtor);
    }
    if (address == 0x140730270) {
        return reinterpret_cast<std::uintptr_t>(&StandInGameRuleFind);
    }
    if (address == 0x140732740) {
        return reinterpret_cast<std::uintptr_t>(&StandInGameRuleValueGrow);
    }
    if (address == 0x140732810) {
        return reinterpret_cast<std::uintptr_t>(&StandInGameRuleOptionGrow);
    }
    if (address == 0x1400EB840) {
        return reinterpret_cast<std::uintptr_t>(&StandInGameRuleIdGrow);
    }
    if (address == 0x140730710) {
        return reinterpret_cast<std::uintptr_t>(&StandInGameRuleFinalise);
    }
    // The content list adapter's 0x20-stride std::string vector growth.
    if (address == 0x14016A170) {
        return reinterpret_cast<std::uintptr_t>(&StandInContentStringListGrow);
    }
    // The give path's grant call, the revoke writer and the plot manager: the read tests' engine
    // dependencies.
    if (address == 0x1401E9FF0) {
        return reinterpret_cast<std::uintptr_t>(&StandInGiveMinorTitle);
    }
    if (address == 0x1401EAAB0) {
        return reinterpret_cast<std::uintptr_t>(&StandInRevokeMinorTitle);
    }
    if (address == 0x1403699B0) {
        return reinterpret_cast<std::uintptr_t>(&StandInPlotManager);
    }

    switch (address) {
        case 0x140ACB4A0: return address;  // the creator: present, but never called here
        case 0x140544C50: return address;  // the effect factory: present, never called here
        case 0x14022E720: return address;
        case 0x1408AD280: return address;  // the on_action fire: the hook binds it, no fire here
        case 0x1408AEF00:
            return reinterpret_cast<std::uintptr_t>(&StandInManagedActionManager);
        case 0x1400B21E0: return reinterpret_cast<std::uintptr_t>(&TestPushBack);
        case 0x140ACD980: return g_ctorTrigger;
        case 0x140544A10: return g_ctorEffect;
        case 0x140AB6430: return reinterpret_cast<std::uintptr_t>(&StandInBaseDtor);
        case 0x140544AF0: return reinterpret_cast<std::uintptr_t>(&StandInBaseDtor);
        case 0x1406DB210: return reinterpret_cast<std::uintptr_t>(&StandInVoid);
        case 0x1400B1240: return reinterpret_cast<std::uintptr_t>(&TestAssignString);
        case 0x1410B89F0: return reinterpret_cast<std::uintptr_t>(g_triggerVtable);
        case 0x14103E330: return reinterpret_cast<std::uintptr_t>(g_effectVtable);
        // Override class stand-ins: is_landed and is_female map to one shared trigger class so
        // the per-key name compare inside one patched class copy is exercised.
        case 0x1410B9CB0: return reinterpret_cast<std::uintptr_t>(g_overrideTriggerClassVtable);
        case 0x1410B6F88: return reinterpret_cast<std::uintptr_t>(g_overrideTriggerClassVtable);
        case 0x1410B1510: return reinterpret_cast<std::uintptr_t>(g_overrideTriggerClassVtable);
        case 0x1410AD3D8:
            return reinterpret_cast<std::uintptr_t>(g_overrideScriptedTriggerClassVtable);
        case 0x14104EAB8: return reinterpret_cast<std::uintptr_t>(g_overrideEffectClassVtable);
        case 0x140464340:
            return g_missingDecisionCtor
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInDecisionCtor);
        case 0x140463BD0:
            return reinterpret_cast<std::uintptr_t>(&StandInLawGroupCtor);
        case 0x14046DA30:
            return reinterpret_cast<std::uintptr_t>(&StandInLawGroupInsert);
        case 0x14046DAD0:
            return reinterpret_cast<std::uintptr_t>(&StandInLawGroupFind);
        case 0x14046B770:
            return reinterpret_cast<std::uintptr_t>(&StandInLawAttachParent);
        case 0x1404650A0:
            return reinterpret_cast<std::uintptr_t>(&StandInLawAttachDefault);
        case 0x14102C7D8: return reinterpret_cast<std::uintptr_t>(g_decisionVtable);
        case 0x14017C680: return reinterpret_cast<std::uintptr_t>(&TestDecisionMapInsert);
        case 0x1400CEFF0: return reinterpret_cast<std::uintptr_t>(&TestDecisionVectorPush);
        case 0x14046AB90: return reinterpret_cast<std::uintptr_t>(&StandInDecisionManager);
        case 0x140469990:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInDecisionTargetFilter);
        case 0x140DC423C: return reinterpret_cast<std::uintptr_t>(&TestDecisionAlloc);
        case 0x140DC4520: return reinterpret_cast<std::uintptr_t>(&TestDecisionFree);
        // The decision row tooltip bodies (ids 8849, 8850, 15240, 12405): resolved so the tooltip
        // wiring line passes at plugin load; the tooltip core tests drive their own stand-ins,
        // so these addresses are never called here. The engine string destructor (2640) is the
        // content writer's list-shrink helper in the harness.
        case 0x1404654C0:
        case 0x140465890:
        case 0x14086DF90:
        case 0x14086CD20:  // the modifier block ctor: the recalc hook's wiring check only
        case 0x1406996A0:
            return address;
        case 0x1400AF430:
            return g_missingEngineStringDestroy
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInEngineStringDestroy);
        case 0x1406CC120: return reinterpret_cast<std::uintptr_t>(&StandInEventManager);
        case 0x1406C6610:
            return g_missingEventCtor
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInEventCtor);
        case 0x141062080: return reinterpret_cast<std::uintptr_t>(g_eventVtableStandIn);
        case 0x1406CF1B0: return reinterpret_cast<std::uintptr_t>(&StandInEventLookup);
        case 0x1406CD890:
            return reinterpret_cast<std::uintptr_t>(&StandInEventCopyOver);
        case 0x1406CE130: return reinterpret_cast<std::uintptr_t>(&StandInEventFire);
        case 0x14025F090: return reinterpret_cast<std::uintptr_t>(&StandInEventSchedule);
        case 0x1406CF630: return reinterpret_cast<std::uintptr_t>(&StandInEventIndexBuild);
        case 0x1406CAA70: return reinterpret_cast<std::uintptr_t>(&StandInEventAvailable);
        case 0x14166601C: return reinterpret_cast<std::uintptr_t>(&g_testCourtiersMtthEvents);
        // The weighted-block modifier entry classes the replacement path owns and destroys. Each
        // class id maps to its own stand-in entry table so a wrong per-class id is distinguishable.
        case 0x141072330: return reinterpret_cast<std::uintptr_t>(g_mtthEntryVtable);
        case 0x141072180: return reinterpret_cast<std::uintptr_t>(g_scoreValueEntryVtables[0]);
        case 0x1410723E8: return reinterpret_cast<std::uintptr_t>(g_scoreValueEntryVtables[1]);
        case 0x1410724A8: return reinterpret_cast<std::uintptr_t>(g_scoreValueEntryVtables[2]);
        case 0x141072560: return reinterpret_cast<std::uintptr_t>(g_scoreValueEntryVtables[3]);
        case 0x141072620: return reinterpret_cast<std::uintptr_t>(g_scoreValueEntryVtables[4]);
        case 0x1410726E0: return reinterpret_cast<std::uintptr_t>(g_scoreValueEntryVtables[5]);
        case 0x140ACC080: return reinterpret_cast<std::uintptr_t>(&StandInMtthEntryTrigger);
        case 0x14082C720: return reinterpret_cast<std::uintptr_t>(&StandInMtthEntryApply);
        case 0x14082E850: return reinterpret_cast<std::uintptr_t>(&StandInMtthEvaluate);
        case 0x1406CFB10: return reinterpret_cast<std::uintptr_t>(&TestNamespaceFind);
        case 0x1406CFA70: return reinterpret_cast<std::uintptr_t>(&TestNamespaceInsert);
        case 0x1406C5140: return reinterpret_cast<std::uintptr_t>(&StandInOptionCtor);
        case 0x141062050: return reinterpret_cast<std::uintptr_t>(g_eventOptionVtableStandIn);
        case 0x1406D0980: return reinterpret_cast<std::uintptr_t>(&StandInTextCtor);
        case 0x141062468: return reinterpret_cast<std::uintptr_t>(g_eventTextVtableStandIn);
        case 0x1406C53D0: return reinterpret_cast<std::uintptr_t>(&StandInPickerCtor);
        case 0x141062020: return reinterpret_cast<std::uintptr_t>(g_eventPickerVtableStandIn);
        case 0x1400AF5D0: return reinterpret_cast<std::uintptr_t>(&StandInPreTriggerCtor);
        case 0x140FF2D40: return reinterpret_cast<std::uintptr_t>(g_allowBlockVtable);
        case 0x1406DB5B0: return reinterpret_cast<std::uintptr_t>(&StandInScopeResolve);
        case 0x1406D58B0: return reinterpret_cast<std::uintptr_t>(&StandInEventTargetSave);
        case 0x1406D5510:
            return g_missingByIdContext ? 0
                                        : reinterpret_cast<std::uintptr_t>(&StandInScopeClone);
        case 0x1406D3F90:
            return g_missingByIdContext ? 0
                                        : reinterpret_cast<std::uintptr_t>(&StandInScopeChainCopy);
        case 0x1406D3BC0:
            return g_missingByIdContext ? 0
                                        : reinterpret_cast<std::uintptr_t>(&StandInScopeDestroy);
        case 0x1400EBA10:
            return g_missingByIdContext
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInScopeSetCharacter);
        case 0x140FF6C78:
            return g_missingByIdContext ? 0
                                        : reinterpret_cast<std::uintptr_t>(g_scopeVtable);
        case 0x1410ABF00: return reinterpret_cast<std::uintptr_t>(g_tier2TriggerVtable);
        case 0x141047498: return reinterpret_cast<std::uintptr_t>(g_tier2EffectVtable);
        case 0x140AB6390:
            return g_missingTier2Parse
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInTier2TriggerCtor);
        case 0x140ACECB0:
            return g_missingTier2Parse
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInTier2ParseTrigger);
        case 0x140557830:
            return g_missingTier2Parse
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInTier2ParseEffect);
        case 0x141667590: return reinterpret_cast<std::uintptr_t>(g_tier2NameArray);
        case 0x141667588: return reinterpret_cast<std::uintptr_t>(&g_tier2NameMaxCell);
        case 0x1409E3E10: return g_missingScriptedRows ? 0 : reinterpret_cast<std::uintptr_t>(&StandInScriptedTriggerTable);
        case 0x1409E4930: return g_missingScriptedRows ? 0 : reinterpret_cast<std::uintptr_t>(&StandInScriptedTriggerByName);
        case 0x141089A18: return g_missingScriptedRows ? 0 : reinterpret_cast<std::uintptr_t>(g_tier2ScriptedTriggerVtable);
        case 0x1409E17D0: return g_missingScriptedRows ? 0 : reinterpret_cast<std::uintptr_t>(&StandInScriptedEffectTable);
        case 0x1409E22A0: return g_missingScriptedRows ? 0 : reinterpret_cast<std::uintptr_t>(&StandInScriptedEffectByName);
        case 0x141089768: return g_missingScriptedRows ? 0 : reinterpret_cast<std::uintptr_t>(g_tier2ScriptedEffectVtable);
        case 0x1405546D0: return g_missingScriptedRows ? 0 : reinterpret_cast<std::uintptr_t>(&StandInTier2Walker);
        case 0x140A37070: return g_missingScriptedRows ? 0 : reinterpret_cast<std::uintptr_t>(&StandInTier2TechCount);
        case 0x140A37480: return g_missingScriptedRows ? 0 : reinterpret_cast<std::uintptr_t>(&StandInTier2TechRecord);
        case 0x1400B2750: return g_missingScriptedRows ? 0 : reinterpret_cast<std::uintptr_t>(&StandInTier2NameEquals);
        case 0x140AAAF50: return g_missingScriptedRows ? 0 : reinterpret_cast<std::uintptr_t>(&StandInTier2TraitFind);
        case 0x141667540: return g_missingScriptedRows ? 0 : reinterpret_cast<std::uintptr_t>(&g_tier2TraitRegistryCell);
        case 0x140870CB0:
            return ck2net_test::ModifierFixtureManagerMissing()
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(ck2net_test::ModifierFixtureManager());
        case 0x140874D00:
            return ck2net_test::ModifierFixtureManagerMissing()
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(ck2net_test::ModifierFixtureFind());
        case 0x1401B8160:
            return ck2net_test::ModifierFixtureManagerMissing()
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(ck2net_test::ModifierFixtureAdd());
        case 0x1401B8410:
            return ck2net_test::ModifierFixtureManagerMissing()
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(ck2net_test::ModifierFixtureRemove());
        case 0x1401B8100:
            return ck2net_test::ModifierFixtureFlushMissing()
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(ck2net_test::ModifierFixtureFlush());
        case 0x141042838:
            return reinterpret_cast<std::uintptr_t>(ck2net_test::ModifierFixtureAddVtable());
        case 0x14104D0C0:
            return reinterpret_cast<std::uintptr_t>(ck2net_test::ModifierFixtureRemoveVtable());
        case 0x140566A10:
        case 0x140568BB0:
            if (g_missingCharacterIds) return 0;
            ++g_witnessResolutions;
            return address;
        case 0x140200870:
            return g_missingCharacterEntryPoints ? 0
                                                 : reinterpret_cast<std::uintptr_t>(&StandInPrimaryTitle);
        case 0x1406E8480:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInCharacterById);
        case 0x14077D110:
            return g_missingWorldCtor
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInWorldCtor);
        // The menu's save load entries: resolved so the wiring check passes; the character harness
        // drives LoadSave through its own CharacterEngine, never this stand-in table.
        case 0x14077E900:
        case 0x14078AD20:
        case 0x14078F5D0:
            return address;
        case 0x1406E9390:
            return g_missingCharacterEntryPoints ? 0
                                                 : reinterpret_cast<std::uintptr_t>(&StandInResolveNamed);
        case 0x1401E8E50:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInTraitInsert);
        case 0x1401E93B0:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInTraitErase);
        case 0x14024BAA0:
            return g_missingCharacterEntryPoints ? 0
                                                 : reinterpret_cast<std::uintptr_t>(&StandInAddWealth);
        case 0x1401EF760:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInFertilitySet);
        case 0x1401BD640:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInNicknameSet);
        case 0x140927FD0:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInProvinceModifierAdd);
        case 0x140927BD0:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInProvinceModifierRemove);
        case 0x1404124C0:
            return g_missingCharacterEntryPoints ? 0
                                                 : reinterpret_cast<std::uintptr_t>(&StandInOpinion);
        case 0x1405A13E0:
            if (g_missingCharacterIds || g_missingVariableResolver) return 0;
            ++g_witnessResolutions;
            return address;
        case 0x140462070:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInVariableFind);
        case 0x140BD6690:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInVariableSet);
        case 0x140701770:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInFlagProbe);
        case 0x1407016E0:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInFlagIntern);
        case 0x140700D00:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInFlagSet);
        case 0x140700E70:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInFlagClear);
        case 0x140701980:
            if (g_missingCharacterIds) return 0;
            ++g_witnessResolutions;
            return address;
        case 0x140B1C040:
        case 0x140B132B0:
        case 0x14055E6A0:
        case 0x140B0FCF0:
        case 0x140B0F8A0:
        case 0x140B1D1A0:
        case 0x140B0E450:
        case 0x14059D810:
        case 0x140232600:
        case 0x1405A3FC0:
        case 0x140B36E80:
        case 0x140AEA7E0:
        case 0x140B210E0:
        case 0x140AF68B0:
        case 0x140B22820:
        case 0x140AE8FD0:
        case 0x140AE88F0:
        case 0x140AF6FB0:
        case 0x140B1E770:
        case 0x140B49B40:
        case 0x140B4C270:
        case 0x140B26090:
        case 0x140B0B9D0:
        case 0x140B0B0E0:
        case 0x140B0C2B0:
        case 0x140B0D490:
        case 0x140B0CBA0:
        case 0x140B2D550:
        case 0x140B32DE0:
            if (g_missingCharacterIds) return 0;
            ++g_witnessResolutions;
            return address;
        case 0x14017C760:
            if (g_missingArtifactIds) return 0;
            return reinterpret_cast<std::uintptr_t>(&StandInLawFind);
        // The artifact runtime entries: resolved so the wiring check passes; the artifact runtime
        // test drives its own CharacterEngine, so none of these is called through this stand-in.
        case 0x14017C380:
        case 0x140269670:
        case 0x14037C110:
        case 0x14037C8D0:
        case 0x14037CDA0:
        case 0x14079D710:
            return g_missingArtifactIds ? 0 : address;
        case 0x14104CFD0:
            return reinterpret_cast<std::uintptr_t>(g_customTooltipVtable);
        case 0x141040880:
            return reinterpret_cast<std::uintptr_t>(g_hiddenTooltipVtable);
        case 0x1410B7350:
            return reinterpret_cast<std::uintptr_t>(g_triggerCustomTooltipVtable);
        case 0x14018B690:
            return reinterpret_cast<std::uintptr_t>(&StandInBuildingRegistry);
        case 0x140188160:
            return reinterpret_cast<std::uintptr_t>(&StandInBuildingCtor);
        case 0x140188D80:
            return reinterpret_cast<std::uintptr_t>(&StandInBuildingPrepare);
        case 0x14018A4D0:
            return reinterpret_cast<std::uintptr_t>(&StandInBuildingFinalise);
        case 0x140866A00:
            return reinterpret_cast<std::uintptr_t>(&StandInEventModifierCtor);
        case 0x140990F20:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInReligionRegistry);
        case 0x1408E4A20:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInDlcPresent);
        case 0x140C37D50:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInTokenId);
        case 0x140730F40:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInGameRuleSelected);
        case 0x140249F70:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInPairFriend);
        case 0x14024A320:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInPairRival);
        case 0x1402026F0:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInLocationProvince);
        case 0x140780A60:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInCurrentDate);
        case 0x140788A10:
            return g_missingDailyUpdate ? 0 : address;
        case 0x140421BD0:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInPowerfulVassal);
        case 0x1401AE040:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInInCommand);
        case 0x1401524D0:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInSocietyById);
        case 0x140A0B7C0:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInSocietyMember);
        case 0x140A08CD0:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInSocietyMemberAt);
        case 0x140930E70:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInProvinceCulture);
        case 0x140931360:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInProvinceReligion);
        case 0x1401FA4A0:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInCharacterSetCulture);
        case 0x1401F90F0:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInCharacterSetReligion);
        case 0x1404A53C0:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInRealmCulture);
        case 0x1405B07A0:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInAbdicateBody);
        case 0x140592660:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInBanishBody);

        case 0x1400B2CC0:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInFamilyPalace);
        case 0x1402099B0:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInRelationKind);
        case 0x1409A6760:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInReligionFind);
        case 0x140992720:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInReligionGroupFind);
        case 0x1401F8E40:
        case 0x140ADF290:
        case 0x140ADF930:
        case 0x1406E8990:
        case 0x140991880:
            if (g_missingCharacterIds) return 0;
            ++g_witnessResolutions;
            return address;
        case 0x14045BB80:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInCultureRegistry);
        case 0x140461F80:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInCultureFind);
        case 0x140ADDD20:
        case 0x14045DD90:
            if (g_missingCharacterIds) return 0;
            ++g_witnessResolutions;
            return address;
        // create_character's bodies: resolved so the wiring check passes; the creator test uses
        // its own CharacterEngine, so none of these is called through this stand-in.
        case 0x1403629B0:
        case 0x14020D440:
        case 0x1401B9300:
        case 0x140906AE0:
        case 0x140232250:
            return g_missingCharacterEntryPoints ? 0 : address;
        // The string buffer free the play and console routes call for a heap result.
        case 0x1400B1800:
            return g_missingCharacterEntryPoints
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInStringFree);
        // The local human record the console command context slots carry.
        case 0x14078E890:
            return reinterpret_cast<std::uintptr_t>(&StandInConsoleRecordLocal);
        // The engine console executor (ConsoleCmdManager.cpp, CK2AL 8061).
        case 0x1403F1050:
            return g_missingConsoleExecute
                       ? 0
                       : reinterpret_cast<std::uintptr_t>(&StandInConsoleExecute);
        default: return 0;
    }
}

Ck2seLoggingInterface g_loggingInterface{};
Ck2seTrampolineInterface g_trampolineInterface{};
Ck2seAddressLibraryInterface g_addressLibraryInterface{};
Ck2seUserDirectoryInterface g_userDirectoryInterface{};
Ck2seInterface g_interface{};
PluginHandle g_pluginHandle = 7;

namespace {
constexpr char kStubUserDirectory[] = "C:\\fixture-user";
}  // namespace

std::string g_stubActiveUserDirectory = "C:\\fixture-user\\ModdedUser";

std::uint32_t StubGetUserDirectory(char* buffer, std::uint32_t capacity) {
    const std::uint32_t length = static_cast<std::uint32_t>(sizeof(kStubUserDirectory) - 1);
    if (buffer == nullptr || capacity <= length) return 0;
    std::memcpy(buffer, kStubUserDirectory, length);
    buffer[length] = '\0';
    return length;
}

std::uint32_t StubGetActiveUserDirectory(char* buffer, std::uint32_t capacity) {
    const std::uint32_t length = static_cast<std::uint32_t>(g_stubActiveUserDirectory.size());
    if (buffer == nullptr || capacity <= length) return 0;
    std::memcpy(buffer, g_stubActiveUserDirectory.data(), length);
    buffer[length] = '\0';
    return length;
}

void* StubQueryInterface(std::uint32_t id) {
    switch (id) {
        case kInterface_Logging: return g_loggingProvided ? &g_loggingInterface : nullptr;
        case kInterface_Trampoline: return g_trampolineProvided ? &g_trampolineInterface : nullptr;
        case kInterface_AddressLibrary:
            return g_addressLibraryProvided ? &g_addressLibraryInterface : nullptr;
        case kInterface_UserDirectory:
            return g_userDirectoryProvided ? &g_userDirectoryInterface : nullptr;
        default: return nullptr;
    }
}

PluginHandle StubGetPluginHandle() { return g_pluginHandle; }

bool PluginLogged(const char* needle) {
    for (const std::string& line : g_pluginLog) {
        if (line.find(needle) != std::string::npos) return true;
    }
    return false;
}

}  // namespace ck2net_test
