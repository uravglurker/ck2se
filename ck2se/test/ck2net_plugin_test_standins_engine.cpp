// The decision, building, religion, culture and title-pool stand-ins.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

void __cdecl PluginLogFn(PluginHandle, std::uint32_t level, const char* format, ...) {
    char text[1024];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    char line[1100];
    std::snprintf(line, sizeof(line), "[%u] %s", level, text);
    g_pluginLog.push_back(line);
}

int __cdecl StandInTrampolineCreator(void* context, char topLevel, void* arg2, void* arg3) {
    (void)context;
    (void)topLevel;
    (void)arg2;
    (void)arg3;
    ++g_trampolineCalls;
    return 0x5A5A;
}

int g_engineClauseMarker = 0x1233;

bool g_stompEventDlc = false;
void* g_eventUnderConstruction = nullptr;

void __cdecl StandInTrampolineEffect(void* block, void* context, int id) {
    (void)context;
    (void)id;
    ++g_effectTrampolineCalls;
    if (block != nullptr) {
        void* value = &g_engineClauseMarker;
        TestPushBack(static_cast<unsigned char*>(block) + 0x10, &value);
    }
}

unsigned long long __cdecl StandInTrampolinePump(void*, void*, void*) {
    ++g_pumpTrampolineCalls;
    return 1;
}

void __cdecl StandInTrampolineWorldCtor() {
    ++g_worldCtorTrampolineCalls;
}

void __cdecl StandInWorldCtor() {
    ++g_worldCtorTrampolineCalls;
}

void __cdecl TestPushBack(void* vector, void** value) {
    if (g_stompEventDlc && g_eventUnderConstruction != nullptr &&
        vector == static_cast<unsigned char*>(g_eventUnderConstruction) + 0x108) {
        *reinterpret_cast<std::uint32_t*>(
            static_cast<unsigned char*>(g_eventUnderConstruction) + 0x2B8) = 0x55555555u;
    }
    auto* fields = static_cast<void***>(vector);
    void** begin = fields[0];
    void** end = fields[1];
    void** cap = fields[2];
    if (end == cap) {
        const std::size_t size = begin != nullptr ? static_cast<std::size_t>(end - begin) : 0;
        void** grown = static_cast<void**>(::operator new(sizeof(void*) * (size + 4)));
        for (std::size_t index = 0; index < size; ++index) grown[index] = begin[index];
        fields[0] = grown;
        end = grown + size;
        fields[2] = grown + size + 4;
    }
    if (end != nullptr && *value != nullptr) *end = *value;
    fields[1] = end + 1;
    if (vector == g_parentEffectVector) g_effectParentPushed = 1;
}


std::uintptr_t g_decisionVtable[33];
std::uintptr_t g_allowBlockVtable[17];
std::uintptr_t g_decisionScoreVtable[24];
alignas(16) unsigned char g_decisionManager[0x328];
void* g_decisionFamilySentinel[4];
void* g_decisionMapItems[16];
int g_decisionMapCount = 0;
int g_decisionAllocations = 0;
int g_decisionFrees = 0;
int g_decisionDestroys = 0;
int g_decisionCtors = 0;

void* __cdecl TestDecisionAlloc(std::size_t size) {
    ++g_decisionAllocations;
    return ::operator new(size);
}

void __cdecl TestDecisionFree(void* block) { ::operator delete(block); }

extern alignas(16) unsigned char g_lawManagerStandIn[0x328];

bool IsOffmapHashRegistry(void* map);
bool IsObjectiveHashRegistry(void* map);
void* __cdecl TestDecisionMapInsert(void* map, void* decision) {
    if (IsOffmapHashRegistry(map) || IsObjectiveHashRegistry(map)) {
        if (map != nullptr) ++*static_cast<std::uint32_t*>(map);
        return decision;
    }
    const std::uintptr_t address = reinterpret_cast<std::uintptr_t>(map);
    const std::uintptr_t lawBegin = reinterpret_cast<std::uintptr_t>(g_lawManagerStandIn);
    const bool lawRegistry = map != nullptr && address >= lawBegin && address < lawBegin + 0x328;
    if (!lawRegistry) {
        if (g_decisionMapCount < 16) g_decisionMapItems[g_decisionMapCount++] = decision;
    }
    if (map != nullptr) ++*static_cast<std::uint32_t*>(map);
    return decision;
}

void __cdecl TestDecisionVectorPush(void* vector, void** value) { TestPushBack(vector, value); }

void* __cdecl StandInDecisionManager(void*, void*, void*, void*) {
    return g_decisionManager;
}

// 0x140469990: the parser's own scope word -> int map, transcribed arm for arm (its default is 1).
// The tokens are the real ones (key-token-map), so `court` (12570) is deliberately absent - the real
// switch has no arm for it and falls through - and `owned` (12639) answers 17.
struct DecisionFilterArm {
    std::int32_t token;
    std::int32_t value;
};
constexpr DecisionFilterArm kDecisionFilterArms[] = {
    {12567, 6},   // sub_realm
    {10994, 13},  // liege
    {10038, 10},  // dynasty
    {10040, 12},  // spouse
    {10042, 15},  // friends
    {10043, 16},  // rivals
    {10140, 22},  // capital
    {11060, 5},   // vassals
    {11170, 8},   // realm
    {11179, 23},  // primary_title
    {11382, 29},  // independent_rulers
    {12142, 14},  // religious_head
    {13439, 25},  // society
    {12640, 18},  // vassal_owned
    {12568, 27},  // all
    {12569, 3},   // home_court
    {12575, 0},   // self
    {12639, 17},  // owned
    {12641, 19},  // sub_realm_owned
    {12642, 20},  // realm_owned
    {12643, 21},  // dynasty_owned
    {13330, 24},  // vassal_wars
    {13755, 2},   // court_including_me
    {13457, 32},  // artifacts
    {13756, 4},   // home_court_including_me
    {13757, 11},  // dynasty_including_me
    {13758, 28},  // all_including_me
    {13759, 26},  // society_including_me
    {13760, 9},   // realm_including_me
    {13761, 7},   // sub_realm_including_me
    {13879, 30},  // independent_rulers_including_me
    {13880, 31},  // close_relatives
};
int g_decisionFilterCalls = 0;
int g_decisionFilterToken = 0;
std::int32_t __cdecl StandInDecisionTargetFilter(std::int32_t token) {
    ++g_decisionFilterCalls;
    g_decisionFilterToken = token;
    for (const DecisionFilterArm& arm : kDecisionFilterArms) {
        if (arm.token == token) return arm.value;
    }
    return 1;  // 0x140469990#L116: the one fall-through value
}

const char* MsStringText(const void* text) {
    const auto* bytes = static_cast<const unsigned char*>(text);
    std::size_t capacity = 0;
    std::memcpy(&capacity, bytes + 0x18, sizeof(capacity));
    if (capacity > 0xf) {
        const char* data = nullptr;
        std::memcpy(&data, bytes, sizeof(data));
        return data;
    }
    return reinterpret_cast<const char*>(bytes);
}

alignas(16) unsigned char g_buildingStandIn[0x20];

extern void* g_plotDefinition;
extern char g_plotDefinitionName[64];

// The law manager stand-in: the 0x328 decision manager with the law pair at +0x218, the group
// pair at +0x268, the council list at +0x290, the is_mercenary vector at +0x2a8, the 12 cached
// law slots +0x2c0..+0x318 and the default-group pointer at +0x320.
alignas(16) unsigned char g_lawManagerStandIn[0x328];
alignas(16) unsigned char g_offmapPolicyRegistry[0x28];
alignas(16) unsigned char g_offmapStatusRegistry[0x28];
// artifact (0x68 bytes: vector +0x00, hash +0x18, slots settings +0x28) and bloodline (0x28).
alignas(16) unsigned char g_artifactRegistry[0x68];
alignas(16) unsigned char g_bloodlineRegistry[0x28];
bool IsOffmapHashRegistry(void* map) {
    return map == g_offmapPolicyRegistry + 0x18 || map == g_offmapStatusRegistry + 0x18 ||
           map == g_artifactRegistry + 0x18 || map == g_bloodlineRegistry + 0x18;
}
void* g_lawManagerSlot = nullptr;
alignas(16) unsigned char g_lawDefaultGroupStandIn[0xd8];
void* g_lawDefaultGroupPointer = g_lawDefaultGroupStandIn;

void* LawManagerSlot() {
    if (g_lawManagerSlot == nullptr) g_lawManagerSlot = g_lawManagerStandIn;
    return &g_lawManagerSlot;
}
void* LawManagerBase() { return g_lawManagerStandIn; }
void* LawDefaultGroupCell() { return &g_lawDefaultGroupPointer; }
void* LawDefaultGroupObject() { return g_lawDefaultGroupStandIn; }

// objective manager (0xa0 bytes: four {hash 0x28, vector 0x18} pairs at +0x00/+0x28/+0x50/+0x78)
alignas(16) unsigned char g_objectiveManager[0xa0];
// execution_method registry (0x1413d6bf8 direct): plain vector at +0x10/+0x18/+0x20
alignas(16) unsigned char g_executionMethodRegistry[0x28];

void* __cdecl StandInLawFind(void* registry, const void* name) {
    if (name == nullptr) return nullptr;
    const char* text = MsStringText(name);
    static constexpr std::size_t kObjectivePairs[4] = {0x00, 0x28, 0x50, 0x78};
    for (std::size_t pair : kObjectivePairs) {
        if (registry == g_objectiveManager + pair) {
            auto** begin = *reinterpret_cast<void***>(g_objectiveManager + pair + 0x10);
            auto** end = *reinterpret_cast<void***>(g_objectiveManager + pair + 0x18);
            for (auto** entry = begin; begin != nullptr && entry < end; ++entry) {
                if (*entry == nullptr) continue;
                if (std::strcmp(MsStringText(static_cast<unsigned char*>(*entry) + 0x368), text) ==
                    0)
                    return *entry;
            }
            return nullptr;
        }
    }
    if (registry == g_offmapPolicyRegistry + 0x18 || registry == g_offmapStatusRegistry + 0x18 ||
        registry == g_artifactRegistry + 0x18 ||
        registry == g_bloodlineRegistry + 0x18) {
        auto* reg = static_cast<unsigned char*>(registry) - 0x18;
        auto** begin = *reinterpret_cast<void***>(reg);
        auto** end = *reinterpret_cast<void***>(reg + 8);
        for (auto** entry = begin; begin != nullptr && entry < end; ++entry) {
            if (*entry == nullptr) continue;
            if (std::strcmp(MsStringText(static_cast<unsigned char*>(*entry) + 0x368), text) == 0)
                return *entry;
        }
        return nullptr;
    }
    if (registry == g_lawManagerStandIn + 0x218) {
        auto** begin = *reinterpret_cast<void***>(g_lawManagerStandIn + 0x228);
        auto** end = *reinterpret_cast<void***>(g_lawManagerStandIn + 0x230);
        for (auto** entry = begin; begin != nullptr && entry < end; ++entry) {
            if (*entry == nullptr) continue;
            const char* objectName = MsStringText(static_cast<unsigned char*>(*entry) + 0x368);
            if (std::strcmp(objectName, text) == 0) return *entry;
        }
        return nullptr;
    }
    if (registry == g_lawManagerStandIn + 0x240) {
        auto** begin = *reinterpret_cast<void***>(g_lawManagerStandIn + 0x250);
        auto** end = *reinterpret_cast<void***>(g_lawManagerStandIn + 0x258);
        for (auto** entry = begin; begin != nullptr && entry < end; ++entry) {
            if (*entry == nullptr) continue;
            const char* objectName = MsStringText(static_cast<unsigned char*>(*entry) + 0x368);
            if (std::strcmp(objectName, text) == 0) return *entry;
        }
        return nullptr;
    }
    if (void* eventModifier = FindEventModifierStandIn(text)) return eventModifier;
    if (g_plotDefinition != nullptr && g_plotDefinitionName[0] != '\0' &&
        std::strcmp(text, g_plotDefinitionName) == 0)
        return g_plotDefinition;
    if (std::strcmp(text, "crown_authority_2") == 0) return g_lawStandIn;
    if (std::strcmp(text, "ca_study") == 0) return g_buildingStandIn;
    return StandInBuildingFind(nullptr, name);
}

void* __cdecl StandInBuildingRegistry() { return g_buildingStandIn; }

void* g_lastBuildingObject = nullptr;
alignas(16) unsigned char g_buildingClauseClassWord[0x10];
alignas(16) unsigned char g_buildingRegistry[0x28];
void* g_buildingRegistrySlot = nullptr;
void* BuildingRegistrySlot() {
    if (g_buildingRegistrySlot == nullptr) g_buildingRegistrySlot = g_buildingRegistry;
    return &g_buildingRegistrySlot;
}
int g_buildingConstructs = 0;
int g_buildingPrepares = 0;
int g_buildingFinalises = 0;
std::vector<std::string> g_buildingNames;

void* __cdecl StandInBuildingCtor(void* self, void* text, unsigned int ordinal,
                                  unsigned int holding) {
    (void)text;
    (void)holding;
    ++g_buildingConstructs;
    auto* bytes = static_cast<unsigned char*>(self);
    std::memset(bytes, 0, kStandInBuildingSize);
    *reinterpret_cast<std::uint32_t*>(bytes + 0x460) = ordinal;
    // The desc string at +0x440 starts empty with the SSO capacity 15, as the engine's ctor
    // leaves it; a later assign (0x140C34030 -> FUN_1400b1240) then has a valid object.
    *reinterpret_cast<std::uint64_t*>(bytes + 0x450) = 0;
    *reinterpret_cast<std::uint64_t*>(bytes + 0x458) = 15;
    bytes[0x440] = 0;
    *reinterpret_cast<void**>(bytes + 0x490) = g_buildingClauseClassWord;
    *reinterpret_cast<std::uint32_t*>(bytes + 0x490 + 0x08) = 0x18eu;
    *reinterpret_cast<void**>(bytes + 0x4F0) = g_buildingClauseClassWord;
    *reinterpret_cast<std::uint32_t*>(bytes + 0x4F0 + 0x08) = 0x18eu;
    *reinterpret_cast<std::uint32_t*>(bytes + 0x390) = 0x100u;
    g_lastBuildingObject = self;
    g_buildingNames.push_back(std::string(static_cast<const char*>(text != nullptr ? text : "")));
    return self;
}

void __cdecl StandInBuildingPrepare(void* self) {
    (void)self;
    ++g_buildingPrepares;
}

void __cdecl StandInBuildingFinalise(void* self) {
    (void)self;
    ++g_buildingFinalises;
}

void* __cdecl StandInBuildingFind(void*, const void* name) {
    if (name == nullptr) return nullptr;
    const char* text = MsStringText(name);
    for (std::size_t index = 0; index < g_buildingNames.size(); ++index) {
        if (g_buildingNames[index] == text) return g_lastBuildingObject;
    }
    return nullptr;
}

int g_eventModifierConstructs = 0;
void* g_lastEventModifierObject = nullptr;

void* __cdecl StandInEventModifierCtor(void* self, void* text, unsigned int ordinal) {
    (void)text;
    (void)ordinal;
    ++g_eventModifierConstructs;
    std::memset(self, 0, kStandInEventModifierSize);
    *reinterpret_cast<std::uint32_t*>(static_cast<unsigned char*>(self) + 0x390) = 0x100u;
    g_lastEventModifierObject = self;
    return self;
}

const ck2net::Ck2NetKindDesc g_standInEventModifierKind = {
    "event_modifier",                    // kind: the wire name EventModifier.cs sends
    "event_modifiers",                   // family
    0,                                   // loader: not modelled here
    ck2net::Ck2NetWrapper::W0,           // wrapper
    0x17,                                // dirIndex: event_modifiers, the census's index
    ck2net::Ck2NetShape::A1,             // shape: one object, no nested kind
    ck2net::Ck2NetNest::Field,           // nest
    static_cast<std::uint32_t>(kStandInEventModifierSize),
    kStandInEventModifierCtorId,         // ctor
    0,                                   // prepare
    0,                                   // finaliser
    ck2net::Ck2NetScope::None,           // finaliserScope
    {ck2net::content::building::kRegistryRva, 1u, 0u, 0u, 0u, 0u, 0x10u, 0x18u, 0x20u},
    {ck2net::Ck2NetInsert::Vector, 0, ck2net::content::building::kPushId},
    ck2net::Ck2NetIdRule::None, 0u, 4u, 0u, ck2net::Ck2NetIdScan::None,
    0x348u,                              // nameOffset: the block's first string
    ck2net::Ck2NetSave::None,            // save
    ck2net::Ck2NetAfterInsert::None,     // afterInsert
    nullptr, 0u,                         // fields, fieldCount: the block is not a field
    "",                                  // requiresKinds
    ck2net::Ck2NetStatus::Proved,        // status
    "",                                  // ctorArgs
};

int g_buildingPotentialCalls = 0;
int g_buildingTriggerCalls = 0;
void* g_buildingPotentialScope = nullptr;
void* g_buildingTriggerScope = nullptr;
void* g_buildingScopeFrom = nullptr;
void* g_buildingScopeFromfrom = nullptr;
int g_buildingScopeFromfromKind = 0;
int g_buildingPotentialAnswer = 1;
int g_buildingTriggerAnswer = 1;

void* (__cdecl* g_seamFrom)(int, void*) = nullptr;
int (__cdecl* g_seamScopeLink)(void*, const char*, void**, int*) = nullptr;
int (*g_seamProvinceTech)(int, const char*) = nullptr;
int g_buildingProvinceTech = -1;
void* g_buildingCapitalHolding = nullptr;
int g_buildingCapitalHoldingKind = 0;

unsigned char __cdecl TestBuildingPotentialBody(void* scope, void*, void* /*state*/) {
    ++g_buildingPotentialCalls;
    g_buildingPotentialScope = scope;
    if (g_seamFrom != nullptr) g_buildingScopeFrom = g_seamFrom(1, scope);

    if (g_seamScopeLink != nullptr) {
        void* object = nullptr;
        int kind = 0;
        g_seamScopeLink(scope, "fromfrom", &object, &kind);
        g_buildingScopeFromfrom = object;
        g_buildingScopeFromfromKind = kind;
        object = nullptr;
        kind = 0;
        g_seamScopeLink(scope, "capital_holding", &object, &kind);
        g_buildingCapitalHolding = object;
        g_buildingCapitalHoldingKind = kind;
    }
    if (g_seamProvinceTech != nullptr)
        g_buildingProvinceTech = g_seamProvinceTech(42, "TECH_CONSTRUCTION");
    return g_buildingPotentialAnswer != 0 ? 1 : 0;
}

unsigned char __cdecl TestBuildingTriggerBody(void* scope, void*, void* /*state*/) {
    ++g_buildingTriggerCalls;
    g_buildingTriggerScope = scope;
    return g_buildingTriggerAnswer != 0 ? 1 : 0;
}

alignas(16) unsigned char g_religionRegistry[0x40];
alignas(16) unsigned char g_religionCatholic[0x300];
alignas(16) unsigned char g_religionOrthodox[0x300];
alignas(16) unsigned char g_religionSunni[0x300];
alignas(16) unsigned char g_religionGroupChristian[0x80];
alignas(16) unsigned char g_religionGroupMuslim[0x80];
alignas(16) unsigned char g_religionVtable[0x100];
alignas(16) unsigned char g_religionInvalidSecret[0x300];
alignas(16) unsigned char g_religionInvalidVtable[0x100];
void* g_religionVector[8] = {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
                             nullptr, nullptr};
void* g_religionGroupVector[2] = {nullptr, nullptr};

unsigned char __cdecl StandInReligionValid(void*) { return 1; }
unsigned char __cdecl StandInReligionInvalid(void*) { return 0; }

void* __cdecl StandInReligionRegistry(void*, void*, void*, void*) { return g_religionRegistry; }

void* __cdecl StandInReligionFind(void*, const void* name) {
    if (name == nullptr) return nullptr;
    if (std::strcmp(MsStringText(name), "catholic") == 0) return g_religionCatholic;
    if (std::strcmp(MsStringText(name), "orthodox") == 0) return g_religionOrthodox;
    if (std::strcmp(MsStringText(name), "sunni") == 0) return g_religionSunni;
    return nullptr;
}

void* __cdecl StandInReligionGroupFind(void*, const void* name) {
    if (name == nullptr) return nullptr;
    if (std::strcmp(MsStringText(name), "christian") == 0) return g_religionGroupChristian;
    if (std::strcmp(MsStringText(name), "muslim") == 0) return g_religionGroupMuslim;
    return nullptr;
}

void PlaceReligionName(unsigned char* object, std::size_t offset, const char* name) {
    const std::size_t length = std::strlen(name);
    std::memcpy(object + offset, name, length + 1);
    const std::uint64_t size = length;
    const std::uint64_t capacity = 0xf;
    std::memcpy(object + offset + 0x10, &size, sizeof(size));
    std::memcpy(object + offset + 0x18, &capacity, sizeof(capacity));
}

void FillReligionFixtures() {
    std::memset(g_religionRegistry, 0, sizeof(g_religionRegistry));
    std::memset(g_religionCatholic, 0, sizeof(g_religionCatholic));
    std::memset(g_religionOrthodox, 0, sizeof(g_religionOrthodox));
    std::memset(g_religionSunni, 0, sizeof(g_religionSunni));
    std::memset(g_religionGroupChristian, 0, sizeof(g_religionGroupChristian));
    std::memset(g_religionGroupMuslim, 0, sizeof(g_religionGroupMuslim));
    std::memset(g_religionVtable, 0, sizeof(g_religionVtable));
    std::memset(g_religionInvalidSecret, 0, sizeof(g_religionInvalidSecret));
    std::memset(g_religionInvalidVtable, 0, sizeof(g_religionInvalidVtable));

    Place(g_religionVtable, ck2net::kReligionIsValidSlot,
          reinterpret_cast<void*>(&StandInReligionValid));
    Place(g_religionInvalidVtable, ck2net::kReligionIsValidSlot,
          reinterpret_cast<void*>(&StandInReligionInvalid));
    Place(g_religionCatholic, 0, static_cast<void*>(g_religionVtable));
    Place(g_religionOrthodox, 0, static_cast<void*>(g_religionVtable));
    Place(g_religionSunni, 0, static_cast<void*>(g_religionVtable));
    Place(g_religionInvalidSecret, 0, static_cast<void*>(g_religionInvalidVtable));
    PlaceReligionName(g_religionCatholic, ck2net::kReligionNameOffset, "catholic");
    PlaceReligionName(g_religionOrthodox, ck2net::kReligionNameOffset, "orthodox");
    PlaceReligionName(g_religionSunni, ck2net::kReligionNameOffset, "sunni");
    PlaceReligionName(g_religionGroupChristian, ck2net::kReligionGroupNameOffset, "christian");
    PlaceReligionName(g_religionGroupMuslim, ck2net::kReligionGroupNameOffset, "muslim");

    const std::int32_t four = 4;
    const std::int32_t seven = 7;
    const std::int32_t five = 5;
    const std::int32_t six = 6;
    Place(g_religionCatholic, ck2net::kReligionOrdinalOffset, four);
    Place(g_religionOrthodox, ck2net::kReligionOrdinalOffset, seven);
    Place(g_religionSunni, ck2net::kReligionOrdinalOffset, five);
    Place(g_religionInvalidSecret, ck2net::kReligionOrdinalOffset, six);
    Place(g_religionCatholic, ck2net::kReligionGroupOffset,
          static_cast<void*>(g_religionGroupChristian));
    Place(g_religionOrthodox, ck2net::kReligionGroupOffset,
          static_cast<void*>(g_religionGroupChristian));
    Place(g_religionSunni, ck2net::kReligionGroupOffset,
          static_cast<void*>(g_religionGroupMuslim));
    Place(g_religionInvalidSecret, ck2net::kReligionGroupOffset,
          static_cast<void*>(g_religionGroupMuslim));

    g_religionVector[4] = g_religionCatholic;
    g_religionVector[5] = g_religionSunni;
    g_religionVector[7] = g_religionOrthodox;
    g_religionGroupVector[0] = g_religionGroupChristian;
    g_religionGroupVector[1] = g_religionGroupMuslim;
    Place(g_religionRegistry, ck2net::kReligionRegistryBeginOffset,
          static_cast<void*>(g_religionVector));
    Place(g_religionRegistry, ck2net::kReligionRegistryEndOffset,
          static_cast<void*>(g_religionVector + 8));
    Place(g_religionRegistry, ck2net::kReligionRegistryGroupBeginOffset,
          static_cast<void*>(g_religionGroupVector));
    Place(g_religionRegistry, ck2net::kReligionRegistryGroupEndOffset,
          static_cast<void*>(g_religionGroupVector + 1));
}

// The heresy links: sunni is catholic's child with no second link, so catholic has one heresy by
// 0x140AD72C0#L69-L70's two compares; a test flips the second link to catholic to prove the exclusion.
void FillHeresyFixtures() {
    FillReligionFixtures();
    Place(g_religionSunni, ck2net::kReligionParentOffset,
          static_cast<void*>(g_religionCatholic));
    Place(g_religionSunni, ck2net::kReligionSecondLinkOffset, nullptr);
}

int g_dlcPresentCalls = 0;
std::string g_dlcPresentName;
int g_dlcPresentAnswer = 0;
std::vector<std::string> g_dlcActiveNames;

unsigned char __cdecl StandInDlcPresent(const void* name) {
    ++g_dlcPresentCalls;
    g_dlcPresentName = name != nullptr ? MsStringText(name) : std::string();
    if (!g_dlcActiveNames.empty()) {
        for (const std::string& active : g_dlcActiveNames)
            if (active == g_dlcPresentName) return 1;
        return 0;
    }
    return g_dlcPresentAnswer != 0 ? 1 : 0;
}

int g_tokenIdCalls = 0;
std::string g_tokenIdName;
int g_nextFreshTokenId = 20000;

int __cdecl StandInTokenId(const void* text) {
    ++g_tokenIdCalls;
    g_tokenIdName = text != nullptr ? MsStringText(text) : std::string();
    if (g_tokenIdName == "childhood_event_targets") return 404;
    if (g_tokenIdName == "realm") return 405;
    if (g_tokenIdName == "all") return 406;
    if (g_tokenIdName == "dynasty") return 407;
    if (g_tokenIdName == "death_battle") return 11868;
    // The two target-filter words the scoped-decision test writes, at the real token ids: `court` is
    // not an arm of the parser's map (it falls through to 1), `owned` is (17).
    if (g_tokenIdName == "court") return 12570;
    if (g_tokenIdName == "owned") return 12639;
    // The scoped-decision test's button_name, so the stored interned id is a known value.
    if (g_tokenIdName == "study_button_key") return 4321;
    // A name interned at load sits above the static table's last id (0x140C37D50#L64-L65); the
    // read checks use this one at the first fresh id, above the stand-in static max (10405).
    if (g_tokenIdName == "dynasty_choice") return 20000;
    // The succession_voting registry is keyed by the interned token id: the same name must intern
    // to the same id across the construct, insert and later find (0x140c37d50 is an interner).
    if (g_tokenIdName == "feudal_elective") return 11013;
    if (g_tokenIdName == "eldership_rules") return 23001;
    // Holding-type and tier names at their real token ids (the government index lists call
    // FUN_1409FA640 / FUN_140A4E9D0 on the interned token).
    if (g_tokenIdName == "castle") return 0x29be;
    if (g_tokenIdName == "city") return 0x281e;
    if (g_tokenIdName == "temple") return 0x29bf;
    if (g_tokenIdName == "trade_post") return 0x29c1;
    if (g_tokenIdName == "family_palace") return 0x2eee;
    if (g_tokenIdName == "tribal") return 0x2955;
    if (g_tokenIdName == "nomad") return 0x31c1;
    if (g_tokenIdName == "fort") return 0x31f8;
    if (g_tokenIdName == "hospital") return 0x33d5;
    if (g_tokenIdName == "baron") return 0x2b9e;
    if (g_tokenIdName == "count") return 0x28e0;
    if (g_tokenIdName == "duke") return 0x2b9f;
    if (g_tokenIdName == "king") return 0x2ba0;
    if (g_tokenIdName == "emperor") return 0x2ba1;
    if (g_tokenIdName == "probe_vote") return 23002;
    if (g_tokenIdName == "probe_vote_two") return 23003;
    if (g_tokenIdName == "probe_vote_three") return 23004;
    static std::vector<std::pair<std::string, int>> interned;
    for (const auto& entry : interned) {
        if (entry.first == g_tokenIdName) return entry.second;
    }
    // The engine's token table is an interner, not a getter: 0x140C37D50#L64-L161 allocates a fresh id
    // for a name it does not hold and returns it, so model that rather than a getter's -1.
    const int fresh = g_nextFreshTokenId++;
    interned.emplace_back(g_tokenIdName, fresh);
    return fresh;
}

int g_tokenProbeCalls = 0;
int g_tokenProbeMisses = 0;
alignas(16) unsigned char g_tokenNameMapStandIn[0x10];

// 0x1401849A0: the token table's non-inserting lookup. Only a word the table already holds has
// a token id; anything else is -1, which is what lets the decision path tell a scope word the
// engine knows from a typo the interner would happily allocate.
int __cdecl StandInTokenProbe(const void* /*map*/, const char* word) {
    ++g_tokenProbeCalls;
    if (word == nullptr) {
        ++g_tokenProbeMisses;
        return -1;
    }
    if (std::strcmp(word, "court") == 0) return 12570;
    if (std::strcmp(word, "owned") == 0) return 12639;
    if (std::strcmp(word, "realm") == 0) return 405;
    if (std::strcmp(word, "all") == 0) return 406;
    if (std::strcmp(word, "dynasty") == 0) return 407;
    ++g_tokenProbeMisses;
    return -1;
}

int g_gameRuleSelectedCalls = 0;
int g_gameRuleSelectedRule = 0;
int g_gameRuleSelectedAnswer = -1;
void* g_gameRuleSelectedManager = nullptr;
bool g_gameRuleSelectedFromDb = false;

// The rule DB stand-in: the record vector at +0x10 (0x90 stride), the identity u32 vector at
// +0x28, and the state object the world's +0x530 points at (selection pairs at +0x10/+0x18/+0x20,
// the defaults flag at +0x46). 0x14072FB30 builds exactly these three; 0x140730270 searches the
// records by the id at +0x10 and 0x140730F40 reads the pairs.
alignas(16) unsigned char g_gameRuleDb[0x60];
alignas(16) unsigned char g_gameRuleRecords[0x90 * 8];
alignas(16) unsigned char g_gameRuleIds[4 * 8];
alignas(16) unsigned char g_gameRuleOptions[0x60 * 12];
alignas(16) unsigned char g_gameRuleClassWord[0x20];
int g_gameRuleCtorCalls = 0;
int g_gameRuleValueGrows = 0;

void* GameRuleDbSlot() { return g_gameRuleDb; }
void* GameRuleClassWord() { return g_gameRuleClassWord; }

// 0x14016A170: the 0x20-stride std::string vector grows by one element. This stand-in grows the
// empty vector into a static arena; the applier's list adapter fills the slots itself.
constexpr int kContentStringListBlocks = 32;
constexpr int kContentStringListItems = 32;
alignas(16) unsigned char g_contentStringListArena[kContentStringListBlocks][0x20 * kContentStringListItems];
int g_contentStringListUsed = 0;

void ResetContentStringListStandIn() {
    std::memset(g_contentStringListArena, 0, sizeof(g_contentStringListArena));
    g_contentStringListUsed = 0;
}

void __cdecl StandInContentStringListGrow(void* header, std::size_t) {
    auto* words = static_cast<unsigned char**>(header);
    if (words[0] != nullptr) return;
    if (g_contentStringListUsed >= kContentStringListBlocks) return;
    unsigned char* begin = g_contentStringListArena[g_contentStringListUsed++];
    words[0] = begin;
    words[1] = begin;
    words[2] = begin + 0x20 * kContentStringListItems;
}

void ResetGameRuleStandIn() {
    ResetContentStringListStandIn();
    std::memset(g_gameRuleDb, 0, sizeof(g_gameRuleDb));
    std::memset(g_gameRuleRecords, 0, sizeof(g_gameRuleRecords));
    std::memset(g_gameRuleIds, 0, sizeof(g_gameRuleIds));
    std::memset(g_gameRuleOptions, 0, sizeof(g_gameRuleOptions));
    std::memset(g_gameRuleClassWord, 0, sizeof(g_gameRuleClassWord));
    g_gameRuleCtorCalls = 0;
    g_gameRuleValueGrows = 0;
    g_gameRuleSelectedFromDb = false;
    g_gameRuleSelectedAnswer = -1;
    g_gameRuleSelectedCalls = 0;
    g_gameRuleSelectedRule = 0;
    g_gameRuleSelectedManager = nullptr;
    // Both vectors start truly empty (null begin/end/cap), so the first append grows.
}

// The record ctor 0x1407307E0: the class word at +0, 0x18e at +0x08, the id argument at +0x10,
// empty strings at +0x30 and +0x50, the vectors at +0x18 and +0x70, and 0x100 at +0x88 - so
// +0x89 starts set (participating) and +0x88 starts clear (not dlc-gated).
void* __cdecl StandInGameRuleCtor(void* self, unsigned int id) {
    if (self == nullptr) return nullptr;
    ++g_gameRuleCtorCalls;
    std::memset(self, 0, 0x90);
    auto* bytes = static_cast<unsigned char*>(self);
    void* classWord = g_gameRuleClassWord;
    std::memcpy(bytes, &classWord, sizeof(classWord));
    const std::uint32_t stamp = 0x18e;
    std::memcpy(bytes + 0x08, &stamp, sizeof(stamp));
    std::memcpy(bytes + 0x10, &id, sizeof(id));
    const std::uint64_t capacity = 15;
    std::memcpy(bytes + 0x48, &capacity, sizeof(capacity));
    std::memcpy(bytes + 0x68, &capacity, sizeof(capacity));
    bytes[0x89] = 1;
    return self;
}

// 0x140732740: the by-value vector grows by one record; this stand-in only ever grows the empty
// vector, which is the one append the harness makes.
void __cdecl StandInGameRuleValueGrow(void* header) {
    auto* words = static_cast<unsigned char**>(header);
    if (words[0] != nullptr) return;
    unsigned char* begin = g_gameRuleRecords;
    words[0] = begin;
    words[1] = begin;
    words[2] = begin + sizeof(g_gameRuleRecords);
    ++g_gameRuleValueGrows;
}

// 0x1400EB840: the identity u32 vector reallocates to a count of elements.
void __cdecl StandInGameRuleIdGrow(void* header, std::size_t) {
    auto* words = static_cast<unsigned char**>(header);
    if (words[0] != nullptr) return;
    unsigned char* begin = g_gameRuleIds;
    words[0] = begin;
    words[1] = begin;
    words[2] = begin + sizeof(g_gameRuleIds);
}

// 0x140732810: the option vector grows by one 0x60-byte record.
void __cdecl StandInGameRuleOptionGrow(void* header) {
    auto* words = static_cast<unsigned char**>(header);
    if (words[0] != nullptr) return;
    unsigned char* begin = g_gameRuleOptions;
    words[0] = begin;
    words[1] = begin;
    words[2] = begin + sizeof(g_gameRuleOptions);
}

// 0x140730270: the DB's binary search by the id at +0x10, over the records the loader sorted.
void* __cdecl StandInGameRuleFind(void* db, unsigned int id, char participate) {
    if (db == nullptr) return nullptr;
    auto* bytes = static_cast<unsigned char*>(db);
    unsigned char* begin = nullptr;
    unsigned char* end = nullptr;
    std::memcpy(&begin, bytes + 0x10, sizeof(begin));
    std::memcpy(&end, bytes + 0x18, sizeof(end));
    if (begin == nullptr || end == nullptr) return nullptr;
    const std::size_t count = static_cast<std::size_t>(end - begin) / 0x90u;
    std::size_t low = 0;
    std::size_t high = count;
    while (low < high) {
        const std::size_t middle = low + (high - low) / 2;
        std::uint32_t settled = 0;
        std::memcpy(&settled, begin + middle * 0x90u + 0x10, sizeof(settled));
        if (settled < id) low = middle + 1;
        else high = middle;
    }
    if (low >= count) return nullptr;
    unsigned char* record = begin + low * 0x90u;
    std::uint32_t settled = 0;
    std::memcpy(&settled, record + 0x10, sizeof(settled));
    if (settled != id) return nullptr;
    if (participate != 0 && record[0x89] == 0) return nullptr;
    return record;
}

// 0x140730710: the loader's tail sets +0x89 on every record and rebuilds the group list. The
// group list is the UI's index and no test reads it, so only the flag is modelled.
void __cdecl StandInGameRuleFinalise(void* db) {
    if (db == nullptr) return;
    auto* bytes = static_cast<unsigned char*>(db);
    unsigned char* begin = nullptr;
    unsigned char* end = nullptr;
    std::memcpy(&begin, bytes + 0x10, sizeof(begin));
    std::memcpy(&end, bytes + 0x18, sizeof(end));
    for (unsigned char* record = begin; record != nullptr && record < end; record += 0x90u)
        record[0x89] = 1;
}

// 0x140730F40: the selection pairs at state+0x10 win; otherwise the record's default option id at
// +0x14 picks the option (0x140730C60), and index 0 is the fallback. Every option id is the u32 at
// option+0x10 in a 0x60-byte record.
int ReadGameRuleSelectedOption(void* manager, int rule) {
    void* found = StandInGameRuleFind(g_gameRuleDb, static_cast<unsigned int>(rule), 1);
    if (found == nullptr) return -1;
    auto* record = static_cast<unsigned char*>(found);
    unsigned char* options = nullptr;
    unsigned char* optionEnd = nullptr;
    std::memcpy(&options, record + 0x18, sizeof(options));
    std::memcpy(&optionEnd, record + 0x20, sizeof(optionEnd));
    if (options == nullptr || optionEnd == nullptr || optionEnd - options < 0x60) return -1;
    const std::size_t count = static_cast<std::size_t>(optionEnd - options) / 0x60u;

    if (manager != nullptr) {
        auto* state = static_cast<unsigned char*>(manager);
        int* pair = nullptr;
        int* pairEnd = nullptr;
        std::memcpy(&pair, state + 0x10, sizeof(pair));
        std::memcpy(&pairEnd, state + 0x18, sizeof(pairEnd));
        for (; pair != nullptr && pair < pairEnd; pair += 2) {
            if (pair[0] != rule) continue;
            if (pair[1] != -1) return pair[1];
            break;
        }
        std::size_t index = 0;
        if (state[0x46] != 0) {
            std::uint32_t wanted = 0;
            std::memcpy(&wanted, record + 0x14, sizeof(wanted));
            for (std::size_t scan = 0; scan < count; ++scan) {
                std::uint32_t id = 0;
                std::memcpy(&id, options + scan * 0x60u + 0x10, sizeof(id));
                if (id == wanted) {
                    index = scan;
                    break;
                }
            }
        }
        if (index >= count) return -1;
        std::uint32_t chosen = 0;
        std::memcpy(&chosen, options + index * 0x60u + 0x10, sizeof(chosen));
        return static_cast<int>(chosen);
    }
    return -1;
}

int __cdecl StandInGameRuleSelected(void* manager, int rule) {
    ++g_gameRuleSelectedCalls;
    g_gameRuleSelectedRule = rule;
    g_gameRuleSelectedManager = manager;
    if (g_gameRuleSelectedFromDb)
        return ReadGameRuleSelectedOption(manager, rule);
    return g_gameRuleSelectedAnswer;
}

alignas(16) unsigned char g_cultureRegistry[0x40];
alignas(16) unsigned char g_cultureGreek[0x200];
alignas(16) unsigned char g_cultureNorse[0x200];
alignas(16) unsigned char g_cultureNoCulture[0x200];
alignas(16) unsigned char g_cultureVtable[0x100];

unsigned char __cdecl StandInCultureValid(void*) { return 1; }

void* __cdecl StandInCultureRegistry(void*, void*, void*, void*) { return g_cultureRegistry; }

void* __cdecl StandInCultureFind(void*, const void* name) {
    if (name == nullptr) return nullptr;
    if (std::strcmp(MsStringText(name), "greek") == 0) return g_cultureGreek;
    if (std::strcmp(MsStringText(name), "norse") == 0) return g_cultureNorse;
    return nullptr;
}

void FillCultureFixtures() {
    std::memset(g_cultureRegistry, 0, sizeof(g_cultureRegistry));
    std::memset(g_cultureGreek, 0, sizeof(g_cultureGreek));
    std::memset(g_cultureNorse, 0, sizeof(g_cultureNorse));
    std::memset(g_cultureNoCulture, 0, sizeof(g_cultureNoCulture));
    std::memset(g_cultureVtable, 0, sizeof(g_cultureVtable));

    Place(g_cultureVtable, ck2net::kCultureIsValidSlot,
          reinterpret_cast<void*>(&StandInCultureValid));
    Place(g_cultureGreek, 0, static_cast<void*>(g_cultureVtable));
    Place(g_cultureNorse, 0, static_cast<void*>(g_cultureVtable));
    PlaceReligionName(g_cultureGreek, ck2net::kCultureNameOffset, "greek");
    PlaceReligionName(g_cultureNorse, ck2net::kCultureNameOffset, "norse");
}





alignas(16) unsigned char g_titlePool[0x40];          // the pool object
unsigned char* g_titleBlocks = nullptr;               // the 8 blocks, one allocation
unsigned char* g_titleCtitles = nullptr;              // one 0x100-byte CTitle per named id
StandInTitleEntry* g_titleEntries = nullptr;          // 7,483 entries, the pool's entry array
alignas(16) unsigned char g_emptyTitle[kStandInCtitleBytes];  // the empty-title object the cell holds
void* g_titleBlockPointers[kStandInTitleBlocks] = {};

bool g_missingTitleCells = false;       // withhold both globals the entries rest on
bool g_missingEmptyTitleCell = false;   // withhold only the empty-title cell

unsigned char* StandInTitleRecord(std::uint32_t id) {
    const std::size_t blockBytes =
        static_cast<std::size_t>(kStandInTitleBlockSlots) * ck2net::kTitleSlotStride;
    return g_titleBlocks + static_cast<std::size_t>(id >> ck2net::kTitleBlockShift) * blockBytes +
           static_cast<std::size_t>(id & ck2net::kTitleSlotMask) * ck2net::kTitleSlotStride;
}

void PlaceCtitleName(unsigned char* ctitle, const char* bytes, std::size_t length) {
    std::memcpy(ctitle + ck2net::kTitleNameOffset, bytes, length);
    ctitle[ck2net::kTitleNameOffset + length] = '\0';
    const std::uint64_t size = length;
    const std::uint64_t capacity = 0xf;
    std::memcpy(ctitle + ck2net::kTitleNameOffset + 0x10, &size, sizeof(size));
    std::memcpy(ctitle + ck2net::kTitleNameOffset + 0x18, &capacity, sizeof(capacity));
}

void BindStandInCtitle(unsigned char* object, std::uint32_t id) {
    if (object == nullptr || !FillTitleFixtures() || id >= kStandInTitleCount) return;
    const std::uint32_t word = id;
    std::memcpy(object + ck2net::kTitleCtitleIdOffset, &word, sizeof(word));
    char label[32];
    std::snprintf(label, sizeof(label), "Title %u", id);
    PlaceCtitleName(object, label, std::strlen(label));
    unsigned char* record = StandInTitleRecord(id);
    std::memcpy(record + ck2net::kTitleRecordCtitleOffset, &object, sizeof(void*));
}

bool FillTitleFixtures() {
    if (g_titleBlocks != nullptr) {
        char label[32];
        std::snprintf(label, sizeof(label), "Title 3");
        PlaceCtitleName(g_titleCtitles + 3 * kStandInCtitleBytes, label, std::strlen(label));
        return true;
    }

    const std::size_t blockBytes =
        static_cast<std::size_t>(kStandInTitleBlockSlots) * ck2net::kTitleSlotStride;
    g_titleBlocks = static_cast<unsigned char*>(
        VirtualAlloc(nullptr, blockBytes * kStandInTitleBlocks, MEM_COMMIT | MEM_RESERVE,
                     PAGE_READWRITE));
    g_titleCtitles = static_cast<unsigned char*>(
        VirtualAlloc(nullptr, static_cast<std::size_t>(kStandInTitleNamed) * kStandInCtitleBytes,
                     MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    g_titleEntries = static_cast<StandInTitleEntry*>(
        VirtualAlloc(nullptr, static_cast<std::size_t>(kStandInTitleCount) *
                                  sizeof(StandInTitleEntry),
                     MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    if (g_titleBlocks == nullptr || g_titleCtitles == nullptr || g_titleEntries == nullptr) {
        return false;
    }

    g_titleEmptyCell = nullptr;
    std::memset(g_titlePool, 0, sizeof(g_titlePool));
    std::memset(g_emptyTitle, 0, sizeof(g_emptyTitle));
    std::memset(g_titleBlocks, 0, blockBytes * kStandInTitleBlocks);
    std::memset(g_titleCtitles, 0,
                static_cast<std::size_t>(kStandInTitleNamed) * kStandInCtitleBytes);
    std::memset(g_titleEntries, 0, static_cast<std::size_t>(kStandInTitleCount) *
                                      sizeof(StandInTitleEntry));

    g_titleEmptyCell = g_emptyTitle;
    const std::uint32_t noId = ck2net::kTitleMarkerFree;  // the empty CTitle carries no id word
    std::memcpy(g_emptyTitle + ck2net::kTitleCtitleIdOffset, &noId, sizeof(noId));

    for (std::uint32_t id = 0; id < kStandInTitleCount; ++id) {
        unsigned char* record = StandInTitleRecord(id);
        const std::uint32_t word = id;  // the low 24 bits are the slot, as the create path writes
        std::memcpy(record + ck2net::kTitleRecordIdOffset, &word, sizeof(word));

        const void* recordClass = g_titleRecordClass;
        std::memcpy(record, &recordClass, sizeof(recordClass));
        if (id < kStandInTitleNamed) {
            unsigned char* ctitle =
                g_titleCtitles + static_cast<std::size_t>(id) * kStandInCtitleBytes;
            const void* ctitleClass = g_titleVtable;
            std::memcpy(ctitle, &ctitleClass, sizeof(ctitleClass));
            char label[32];
            std::snprintf(label, sizeof(label), "Title %u", id);
            PlaceCtitleName(ctitle, label, std::strlen(label));
            std::memcpy(ctitle + ck2net::kTitleCtitleIdOffset, &word, sizeof(word));
            std::memcpy(record + ck2net::kTitleRecordCtitleOffset, &ctitle, sizeof(void*));
        } else if ((id & 1u) == 0) {
            unsigned char* empty = g_emptyTitle;
            std::memcpy(record + ck2net::kTitleRecordCtitleOffset, &empty, sizeof(void*));
        } else {
            void* none = nullptr;
            std::memcpy(record + ck2net::kTitleRecordCtitleOffset, &none, sizeof(void*));
        }
        g_titleEntries[id].slot = record;
    }

    PlaceCtitleName(g_titleCtitles + 0 * kStandInCtitleBytes, "Mopsouest\xed" "a", 11);
    PlaceCtitleName(g_titleCtitles + 1 * kStandInCtitleBytes, "J\xfclich", 6);

    for (std::uint32_t id = 0; id < 2; ++id) {
        const std::uintptr_t holderValue = id == 0 ? kStandInHolderA : kStandInHolderB;
        std::memcpy(g_titleCtitles + static_cast<std::size_t>(id) * kStandInCtitleBytes +
                        ck2net::kTitleHolderOffset,
                    &holderValue, sizeof(holderValue));
    }

    for (std::uint32_t block = 0; block < kStandInTitleBlocks; ++block) {
        g_titleBlockPointers[block] = g_titleBlocks + static_cast<std::size_t>(block) * blockBytes;
    }
    void* blockArray = g_titleBlockPointers;
    std::memcpy(g_titlePool + ck2net::kTitlePoolBlocks, &blockArray, sizeof(blockArray));
    const std::uint32_t blockCount = kStandInTitleBlocks;
    std::memcpy(g_titlePool + ck2net::kTitlePoolBlockCount, &blockCount, sizeof(blockCount));
    std::memcpy(g_titlePool + ck2net::kTitlePoolEntries, &g_titleEntries, sizeof(void*));
    const std::uint32_t entryCount = kStandInTitleCount;
    std::memcpy(g_titlePool + ck2net::kTitlePoolCount, &entryCount, sizeof(entryCount));
    const std::uint32_t highestId = kStandInTitleCount - 1;
    std::memcpy(g_titlePool + ck2net::kTitlePoolHighestId, &highestId, sizeof(highestId));
    const std::uint32_t usedCount = kStandInTitleCount;
    std::memcpy(g_titlePool + ck2net::kTitlePoolUsed, &usedCount, sizeof(usedCount));
    g_titlePoolCell = g_titlePool;
    return true;
}

unsigned char __cdecl StandInEvaluateChildrenAnd(void* self, void* context) {
    auto** begin = *reinterpret_cast<void***>(static_cast<unsigned char*>(self) + 0x10);
    auto** end = *reinterpret_cast<void***>(static_cast<unsigned char*>(self) + 0x18);
    for (auto** child = begin; begin != nullptr && child < end; ++child) {
        if (*child == nullptr) continue;
        auto slot = reinterpret_cast<unsigned char(__cdecl*)(void*, void*)>(
            (*static_cast<void***>(*child))[6]);
        if (slot(*child, context) == 0) return 0;
    }
    return 1;
}

int g_eventPreTriggerCtors = 0;
int g_optionTriggerWordMode = 0;
void* __cdecl StandInPreTriggerCtor(void* self) {
    ++g_eventPreTriggerCtors;
    std::memset(self, 0, 0x60);
    *static_cast<void**>(self) = g_allowBlockVtable;
    return self;
}

void DestroyBlockChildren(unsigned char* block) {
    auto** begin = *reinterpret_cast<void***>(block + 0x10);
    auto** end = *reinterpret_cast<void***>(block + 0x18);
    for (auto** child = begin; begin != nullptr && child < end; ++child) {
        if (*child == nullptr) continue;
        auto destroy = reinterpret_cast<void* (__cdecl*)(void*, int)>(
            (*static_cast<void***>(*child))[0]);
        destroy(*child, 1);
        *child = nullptr;
    }
    if (begin != nullptr) ::operator delete(begin);
    *reinterpret_cast<void***>(block + 0x10) = nullptr;
    *reinterpret_cast<void***>(block + 0x18) = nullptr;
    *reinterpret_cast<void***>(block + 0x20) = nullptr;
}

void* __cdecl StandInDecisionDestroy(void* self, int flags) {
    ++g_decisionDestroys;
    auto* bytes = static_cast<unsigned char*>(self);
    auto* potential = *reinterpret_cast<void**>(bytes + 0x3B8);
    if (potential != nullptr) {
        auto destroy = reinterpret_cast<void* (__cdecl*)(void*, int)>(
            (*static_cast<void***>(potential))[0]);
        destroy(potential, 1);
        *reinterpret_cast<void**>(bytes + 0x3B8) = nullptr;
    }
    // The target slots: the two pointer clauses, the inline allow block, and the two weighted
    // blocks' base triggers and modifier entries.
    for (std::size_t offset : {std::size_t{0x3A8}, std::size_t{0x3B0}}) {
        auto* clause = *reinterpret_cast<void**>(bytes + offset);
        if (clause == nullptr) continue;
        auto destroy = reinterpret_cast<void* (__cdecl*)(void*, int)>(
            (*static_cast<void***>(clause))[0]);
        destroy(clause, 1);
        *reinterpret_cast<void**>(bytes + offset) = nullptr;
    }
    DestroyBlockChildren(bytes + 0x3C8);
    for (std::size_t blockOffset : {std::size_t{0x728}, std::size_t{0x7B8}}) {
        DestroyBlockChildren(bytes + blockOffset + 0x28);
        auto** entries = *reinterpret_cast<void***>(bytes + blockOffset + 0x10);
        auto** entriesEnd = *reinterpret_cast<void***>(bytes + blockOffset + 0x18);
        for (auto** entry = entries; entries != nullptr && entry < entriesEnd; ++entry) {
            if (*entry == nullptr) continue;
            auto destroy = reinterpret_cast<unsigned char(__cdecl*)(void*, int)>(
                (*static_cast<void***>(*entry))[0]);
            destroy(*entry, 1);
        }
        if (entries != nullptr) ::operator delete(entries);
        *reinterpret_cast<void***>(bytes + blockOffset + 0x10) = nullptr;
        *reinterpret_cast<void***>(bytes + blockOffset + 0x18) = nullptr;
        *reinterpret_cast<void***>(bytes + blockOffset + 0x20) = nullptr;
    }
    DestroyBlockChildren(bytes + 0x428);
    DestroyBlockChildren(bytes + 0x4E8);
    DestroyBlockChildren(bytes + 0x488);
    DestroyBlockChildren(bytes + 0x608 + 0x28);
    auto** scoreEntries = *reinterpret_cast<void***>(bytes + 0x608 + 0x10);
    auto** scoreEntriesEnd = *reinterpret_cast<void***>(bytes + 0x608 + 0x18);
    for (auto** entry = scoreEntries; scoreEntries != nullptr && entry < scoreEntriesEnd;
         ++entry) {
        if (*entry == nullptr) continue;
        auto destroy = reinterpret_cast<unsigned char(__cdecl*)(void*, int)>(
            (*static_cast<void***>(*entry))[0]);
        destroy(*entry, 1);
    }
    if (scoreEntries != nullptr) ::operator delete(scoreEntries);
    *reinterpret_cast<void***>(bytes + 0x608 + 0x10) = nullptr;
    *reinterpret_cast<void***>(bytes + 0x608 + 0x18) = nullptr;
    *reinterpret_cast<void***>(bytes + 0x608 + 0x20) = nullptr;
    reinterpret_cast<std::string*>(bytes + 0x368)->~basic_string();
    if ((flags & 1) != 0) {
        ::operator delete(self);
        ++g_decisionFrees;
    }
    return self;
}

void* __cdecl StandInDecisionCtor(void* self, void* name, unsigned char flag0, unsigned char flag1,
                                  unsigned char flag2, unsigned char flag3, unsigned char flag4,
                                  unsigned char flag5, unsigned char flag6, unsigned char flag7,
                                  unsigned char flag8, unsigned char flag9, unsigned char flag10,
                                  unsigned char flag11, unsigned char flag12) {
    ++g_decisionCtors;
    std::memset(self, 0, 0x940);
    *static_cast<void**>(self) = g_decisionVtable;
    new (static_cast<unsigned char*>(self) + 0x368) std::string(*static_cast<std::string*>(name));
    {
        // The 0x940 class's string fields start empty with capacity 15 (SSO) like the engine's
        // ctor; the law surface writes diplomacy_icon at +0x890 through std::string::assign.
        auto* iconText = static_cast<unsigned char*>(self) + 0x890;
        const std::size_t capacity = 15;
        std::memcpy(iconText + 0x18, &capacity, sizeof(capacity));
    }
    auto* bytes = static_cast<unsigned char*>(self);
    auto initClauseBlock = [bytes](std::size_t offset, void* vtable) {
        std::memset(bytes + offset, 0, 0x60);
        *reinterpret_cast<void**>(bytes + offset) = vtable;
        *reinterpret_cast<std::uint32_t*>(bytes + offset + 0x08) = 0x18eu;
    };
    auto initScoreBlock = [bytes](std::size_t offset, float floatFactor) {
        *reinterpret_cast<void**>(bytes + offset) = g_decisionScoreVtable;
        if (floatFactor != 0.0f) {
            *reinterpret_cast<float*>(bytes + offset + 0x88) = floatFactor;
        } else {
            *reinterpret_cast<std::uint32_t*>(bytes + offset + 0x88) = 1u;
        }
        *reinterpret_cast<void**>(bytes + offset + 0x28) = g_allowBlockVtable;
        *reinterpret_cast<std::uint32_t*>(bytes + offset + 0x30) = 0x18eu;
    };
    initClauseBlock(0x428, g_allowBlockVtable);  // allow (trigger)
    initClauseBlock(0x488, g_allowBlockVtable);  // revoke_allowed (trigger)
    initClauseBlock(0x3c8, g_allowBlockVtable);  // third_party_allow (trigger)
    initClauseBlock(0x4e8, g_effectVtable);      // effect
    initClauseBlock(0x548, g_effectVtable);      // pass_effect
    initClauseBlock(0x5a8, g_effectVtable);      // revoke_effect
    // The four weighted blocks: ai_will_do +0x608 (float factor), default_selection +0x698,
    // third_party_score +0x728 and ai_acceptance +0x7b8 (int factors, vtable 0x141072238-family).
    initScoreBlock(0x608, 1.0f);
    initScoreBlock(0x698, 0.0f);
    initScoreBlock(0x728, 0.0f);
    initScoreBlock(0x7b8, 0.0f);

    // The ctor stores one byte per section at +0x910..+0x91c (0x140464340#L104-L116).
    bytes[0x910] = flag0;
    bytes[0x911] = flag1;
    bytes[0x912] = flag2;
    bytes[0x913] = flag3;
    bytes[0x914] = flag4;
    bytes[0x915] = flag5;
    bytes[0x916] = flag6;
    bytes[0x917] = flag7;
    bytes[0x918] = flag8;
    bytes[0x919] = flag9;
    bytes[0x91a] = flag10;
    bytes[0x91b] = flag11;
    bytes[0x91c] = flag12;
    *reinterpret_cast<std::uint32_t*>(bytes + 0x8b4) = 0x1b;  // the ctor's filter default
    *reinterpret_cast<std::uint32_t*>(bytes + 0x8bc) = 0x21;
    *reinterpret_cast<std::uint32_t*>(bytes + 0x8c0) = 0x21;
    *reinterpret_cast<std::uint32_t*>(bytes + 0x8b8) = 1;
    *reinterpret_cast<std::uint32_t*>(bytes + 0x934) = 1;     // third_party defaults to from
    auto* acceptance = bytes + 0x7b8;
    *reinterpret_cast<std::uint32_t*>(acceptance + 0x90) = 0;
    acceptance[0x94] = 1;
    return self;
}

void BuildStandInDecisionEngine() {
    for (std::uintptr_t& slot : g_decisionVtable)
        slot = reinterpret_cast<std::uintptr_t>(&StandInBool);
    g_decisionVtable[0] = reinterpret_cast<std::uintptr_t>(&StandInDecisionDestroy);
    for (std::uintptr_t& slot : g_allowBlockVtable)
        slot = reinterpret_cast<std::uintptr_t>(&StandInBool);
    g_allowBlockVtable[0] = reinterpret_cast<std::uintptr_t>(&StandInDestroy);
    g_allowBlockVtable[6] = reinterpret_cast<std::uintptr_t>(&StandInEvaluateChildrenAnd);
    for (std::uintptr_t& slot : g_decisionScoreVtable)
        slot = reinterpret_cast<std::uintptr_t>(&StandInBool);
    g_decisionScoreVtable[6] = reinterpret_cast<std::uintptr_t>(&StandInEvaluateChildrenAnd);

    std::memset(g_decisionManager, 0, sizeof(g_decisionManager));
    g_decisionFamilySentinel[0] = reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x5EED));
    auto* fields = reinterpret_cast<void***>(g_decisionManager + 0x20);
    fields[0] = g_decisionFamilySentinel;
    fields[1] = g_decisionFamilySentinel + 1;
    fields[2] = g_decisionFamilySentinel + 4;
}

int DecisionVectorCount() {
    auto** begin = *reinterpret_cast<void***>(g_decisionManager + 0x20);
    auto** end = *reinterpret_cast<void***>(g_decisionManager + 0x28);
    return begin != nullptr ? static_cast<int>(end - begin) : 0;
}

void* DecisionVectorAt(int index) {
    auto** begin = *reinterpret_cast<void***>(g_decisionManager + 0x20);
    auto** end = *reinterpret_cast<void***>(g_decisionManager + 0x28);
    if (begin == nullptr || index < 0 || begin + index >= end) return nullptr;
    return begin[index];
}

// One section pair's listing vector (the pairs are 0x28-byte hash+vector blocks; see
// kDecisionSectionPair* in the plugin).
int DecisionSectionCount(std::size_t pairOffset) {
    auto** begin = *reinterpret_cast<void***>(g_decisionManager + pairOffset + 0x10);
    auto** end = *reinterpret_cast<void***>(g_decisionManager + pairOffset + 0x18);
    return begin != nullptr ? static_cast<int>(end - begin) : 0;
}

void* DecisionSectionAt(std::size_t pairOffset, int index) {
    auto** begin = *reinterpret_cast<void***>(g_decisionManager + pairOffset + 0x10);
    auto** end = *reinterpret_cast<void***>(g_decisionManager + pairOffset + 0x18);
    if (begin == nullptr || index < 0 || begin + index >= end) return nullptr;
    return begin[index];
}

// A decision a .txt would have made: the loader's ctor with the section word's flag, pushed into
// the same pair (0x14046BE80#L703-L705 and #L830-L831), so the test can compare the list the
// registered decision joins with the one the parse built.
void* SeedParsedDecision(std::size_t pairOffset, const char* name, int flagIndex) {
    void* memory = TestDecisionAlloc(0x940);
    std::string text(name);
    unsigned char flags[13] = {};
    if (flagIndex >= 0 && flagIndex < 13) flags[flagIndex] = 1;
    void* object = StandInDecisionCtor(memory, &text, flags[0], flags[1], flags[2], flags[3],
                                       flags[4], flags[5], flags[6], flags[7], flags[8], flags[9],
                                       flags[10], flags[11], flags[12]);
    auto* map = static_cast<unsigned char*>(g_decisionManager) + pairOffset;
    TestDecisionMapInsert(map, object);
    void* value = object;
    TestPushBack(static_cast<unsigned char*>(g_decisionManager) + pairOffset + 0x10, &value);
    return object;
}

void* DecisionMapFind(const char* name) {
    for (int index = 0; index < g_decisionMapCount; ++index) {
        auto* bytes = static_cast<unsigned char*>(g_decisionMapItems[index]);
        const auto* text = reinterpret_cast<const std::string*>(bytes + 0x368);
        if (text->compare(name) == 0) return g_decisionMapItems[index];
    }
    return nullptr;
}

int DecisionBlockChildren(void* decision, std::size_t blockOffset) {
    if (decision == nullptr) return 0;
    auto** begin = *reinterpret_cast<void***>(static_cast<unsigned char*>(decision) + blockOffset +
                                              0x10);
    auto** end = *reinterpret_cast<void***>(static_cast<unsigned char*>(decision) + blockOffset +
                                            0x18);
    return begin != nullptr ? static_cast<int>(end - begin) : 0;
}


std::uintptr_t g_eventVtableStandIn[8];
std::uintptr_t g_eventOptionVtableStandIn[6];
std::uintptr_t g_eventTextVtableStandIn[6];
std::uintptr_t g_eventPickerVtableStandIn[6];

// The minor-title registry: a 0x4b8 definition per title, and a hash object at +0x160 of the
// database holding the vector the attach walks. Only the slots this harness reads are modelled:
// the name at +0x298, the u16 ordinal at +0x2bc, is_voter / is_offmap_holder at +0x2be/+0x2bf,
// and the four 0x60 clause blocks at +0x2f8, +0x358, +0x118 and +0x178.
alignas(16) unsigned char g_minorTitleDatabase[0x200];
alignas(16) unsigned char g_minorTitleObjects[kStandInMinorTitleObjectCount][kStandInMinorTitleSize];
void* g_minorTitleObjectsUsed[kStandInMinorTitleObjectCount] = {};
std::size_t g_minorTitleObjectCount = 0;
alignas(16) unsigned char g_minorTitleBlockClass[0x60];
void* g_minorTitleDatabaseSlot = nullptr;
int g_giveMinorTitleCalls = 0;

constexpr std::size_t kMinorTitleHashOffset = 0x160;
constexpr std::size_t kJobTitleHashOffset = 0x88;
constexpr std::size_t kMinorTitleNameOffset = 0x298;
constexpr std::size_t kMinorTitleOrdinalOffset = 0x2bc;
constexpr std::size_t kMinorTitleChildrenOffset = 0x10;
constexpr std::size_t kMinorTitleClauseOffsets[4] = {0x2f8, 0x358, 0x118, 0x178};
std::uintptr_t g_jobTitleVtable[16];
void* g_plotDefinition = nullptr;
char g_plotDefinitionName[64] = {};
alignas(16) unsigned char g_plotManagerStandIn[0x30];

void* __cdecl StandInPlotManager() { return g_plotManagerStandIn; }

void* MinorTitleStandInSlot() {
    if (g_minorTitleDatabaseSlot == nullptr) g_minorTitleDatabaseSlot = g_minorTitleDatabase;
    return &g_minorTitleDatabaseSlot;
}

int g_jobTitleFinaliseCalls = 0;
std::vector<std::string> g_jobTitleFinaliseNames;
std::vector<std::string> g_jobTitleFinaliseActions;
int g_titleHashInsertCalls = 0;
void* g_titleHashInsertLastHash = nullptr;
void* g_titleHashInsertLastObject = nullptr;

void ResetMinorTitleStandIn() {
    std::memset(g_minorTitleDatabase, 0, sizeof(g_minorTitleDatabase));
    std::memset(g_minorTitleObjects, 0, sizeof(g_minorTitleObjects));
    std::memset(g_minorTitleBlockClass, 0, sizeof(g_minorTitleBlockClass));
    g_minorTitleObjectCount = 0;
    g_plotDefinition = nullptr;
    g_plotDefinitionName[0] = '\0';
    g_jobTitleFinaliseCalls = 0;
    g_jobTitleFinaliseNames.clear();
    g_jobTitleFinaliseActions.clear();
    g_titleHashInsertCalls = 0;
    g_titleHashInsertLastHash = nullptr;
    g_titleHashInsertLastObject = nullptr;
    void* empty = nullptr;
    std::memcpy(g_minorTitleDatabase + kMinorTitleHashOffset + 0x10, &empty, sizeof(empty));
    std::memcpy(g_minorTitleDatabase + kMinorTitleHashOffset + 0x18, &empty, sizeof(empty));
    std::memcpy(g_minorTitleDatabase + kMinorTitleHashOffset + 0x20, &empty, sizeof(empty));
    std::memcpy(g_minorTitleDatabase + kJobTitleHashOffset + 0x10, &empty, sizeof(empty));
    std::memcpy(g_minorTitleDatabase + kJobTitleHashOffset + 0x18, &empty, sizeof(empty));
    std::memcpy(g_minorTitleDatabase + kJobTitleHashOffset + 0x20, &empty, sizeof(empty));
}

void SetMinorTitleStandInBlockClass(void* object) {
    auto* bytes = static_cast<unsigned char*>(object);
    for (std::size_t offset : kMinorTitleClauseOffsets) {
        void* blockClass = g_minorTitleBlockClass;
        std::memcpy(bytes + offset, &blockClass, sizeof(blockClass));
        const std::uint32_t stamp = 0x18e;
        std::memcpy(bytes + offset + 0x08, &stamp, sizeof(stamp));
        void* empty = nullptr;
        std::memcpy(bytes + offset + 0x10, &empty, sizeof(empty));
        std::memcpy(bytes + offset + 0x18, &empty, sizeof(empty));
        std::memcpy(bytes + offset + 0x20, &empty, sizeof(empty));
    }
}

alignas(16) char g_standInTitleNameText[32][64];
std::size_t g_standInTitleNameCursor = 0;

// The name std::string at an offset with the MSVC layout ReadReligionName and the finders read:
// names under 16 bytes are inline with capacity 15; longer ones point at the stable pool.
void WriteStandInStringAt(void* object, std::size_t offset, const char* name) {
    auto* bytes = static_cast<unsigned char*>(object) + offset;
    std::memset(bytes, 0, 0x20);
    const std::size_t nameSize = std::strlen(name);
    if (nameSize < 16) {
        std::memcpy(bytes, name, nameSize + 1);
        const std::size_t capacity = 0xf;
        std::memcpy(bytes + 0x10, &nameSize, sizeof(nameSize));
        std::memcpy(bytes + 0x18, &capacity, sizeof(capacity));
        return;
    }
    char* slot = g_standInTitleNameText[g_standInTitleNameCursor++ % 32];
    std::memset(slot, 0, 64);
    std::memcpy(slot, name, nameSize + 1);
    const void* pointer = slot;
    const std::size_t capacity = 63;
    std::memcpy(bytes, &pointer, sizeof(pointer));
    std::memcpy(bytes + 0x10, &nameSize, sizeof(nameSize));
    std::memcpy(bytes + 0x18, &capacity, sizeof(capacity));
}

void WriteStandInTitleName(void* object, const char* name) {
    WriteStandInStringAt(object, kMinorTitleNameOffset, name);
}

void* SeedTitleObject(const char* name, unsigned int ordinal, unsigned char voter,
                      unsigned char offmap) {
    if (g_minorTitleObjectCount >= kStandInMinorTitleObjectCount || name == nullptr)
        return nullptr;
    auto* object = g_minorTitleObjects[g_minorTitleObjectCount++];
    std::memset(object, 0, kStandInMinorTitleSize);
    WriteStandInTitleName(object, name);
    const unsigned short id = static_cast<unsigned short>(ordinal);
    std::memcpy(object + kMinorTitleOrdinalOffset, &id, sizeof(id));
    object[kMinorTitleOrdinalOffset + 2] = voter;
    object[kMinorTitleOrdinalOffset + 3] = offmap;
    SetMinorTitleStandInBlockClass(object);
    return object;
}

void* AppendTitleStandIn(std::size_t hashOffset, void* object) {
    if (object == nullptr) return nullptr;
    auto* vector = reinterpret_cast<std::uintptr_t*>(
        g_minorTitleDatabase + hashOffset + 0x10);
    if (vector[0] == 0) {
        static void* minorSlots[kStandInMinorTitleObjectCount] = {};
        static void* jobSlots[kStandInMinorTitleObjectCount] = {};
        void** slots = hashOffset == kJobTitleHashOffset ? jobSlots : minorSlots;
        vector[0] = reinterpret_cast<std::uintptr_t>(slots);
        vector[1] = vector[0];
    }
    auto** slot = reinterpret_cast<void**>(vector[1]);
    *slot = object;
    vector[1] += sizeof(void*);
    return object;
}

void* SeedMinorTitleStandIn(const char* name, unsigned int ordinal, unsigned char voter,
                            unsigned char offmap) {
    return AppendTitleStandIn(kMinorTitleHashOffset,
                              SeedTitleObject(name, ordinal, voter, offmap));
}

// A job-title definition is a title object too: the name at +0x298, the u16 at +0x2bc, and a
// vtable whose +0x40 is the IsValid the held object must pass.
unsigned char __cdecl StandInJobTitleValid(void*) { return 1; }

alignas(16) unsigned char g_jobTitleBlockClass[0x60];
constexpr std::size_t kJobTitleClauseOffsets[6] = {0xb8, 0x118, 0x178, 0x1d8, 0x238, 0x2e8};

void InitJobTitleStandInBlocks(void* object) {
    if (object == nullptr) return;
    auto* bytes = static_cast<unsigned char*>(object);
    for (std::size_t stringOffset : {std::size_t{0x58}, std::size_t{0x78}, std::size_t{0x98}}) {
        std::memset(bytes + stringOffset, 0, 0x20);
        const std::size_t capacity = 15;
        std::memcpy(bytes + stringOffset + 0x18, &capacity, sizeof(capacity));
    }
    for (std::size_t offset : kJobTitleClauseOffsets) {
        void* blockClass = g_jobTitleBlockClass;
        std::memcpy(bytes + offset, &blockClass, sizeof(blockClass));
        const std::uint32_t stamp = 0x18e;
        std::memcpy(bytes + offset + 0x08, &stamp, sizeof(stamp));
        void* empty = nullptr;
        std::memcpy(bytes + offset + 0x10, &empty, sizeof(empty));
        std::memcpy(bytes + offset + 0x18, &empty, sizeof(empty));
        std::memcpy(bytes + offset + 0x20, &empty, sizeof(empty));
    }
    bytes[0x2c8] = 1;  // show_in_council_screen default 1
    const std::uint32_t attribute = 5;
    std::memcpy(bytes + 0x360, &attribute, sizeof(attribute));
}

void* SeedJobTitleStandIn(const char* name, unsigned int ordinal) {
    void* object = SeedTitleObject(name, ordinal, 0, 0);
    if (object != nullptr) {
        g_jobTitleVtable[8] = reinterpret_cast<std::uintptr_t>(&StandInJobTitleValid);
        void* vtable = g_jobTitleVtable;
        std::memcpy(object, &vtable, sizeof(vtable));
        InitJobTitleStandInBlocks(object);
    }
    return AppendTitleStandIn(kJobTitleHashOffset, object);
}

// The real job-title ctor (0x140A780B0) sets the defaults above, the name at +0x298 and the u16
// ordinal at +0x2bc; this stand-in writes the same identity and block layout.
void* __cdecl StandInJobTitleCtor(void* self, void* text, unsigned int ordinal) {
    if (self == nullptr) return nullptr;
    std::memset(self, 0, 0x380);
    const char* name = text != nullptr ? MsStringText(text) : "";
    WriteStandInTitleName(self, name);
    const unsigned short id = static_cast<unsigned short>(ordinal);
    std::memcpy(static_cast<unsigned char*>(self) + kMinorTitleOrdinalOffset, &id, sizeof(id));
    InitJobTitleStandInBlocks(self);
    return self;
}

// The object-scope finaliser (0x140A79900) records the title and walks the action-name list at
// +0x368 so the harness can prove the writer built the 0x38-byte node chain in order.
void __cdecl StandInJobTitleFinaliser(void* object) {
    ++g_jobTitleFinaliseCalls;
    if (object == nullptr) return;
    auto* bytes = static_cast<unsigned char*>(object);
    g_jobTitleFinaliseNames.emplace_back(MsStringText(bytes + kMinorTitleNameOffset));
    void* node = nullptr;
    std::memcpy(&node, bytes + 0x368, sizeof(node));
    while (node != nullptr) {
        auto* nodeBytes = static_cast<unsigned char*>(node);
        g_jobTitleFinaliseActions.emplace_back(MsStringText(nodeBytes));
        void* next = nullptr;
        std::memcpy(&next, nodeBytes + 0x28, sizeof(next));
        node = next;
    }
}

void SetPlotDefinitionStandIn(const char* name, void* definition) {
    g_plotDefinition = definition;
    std::snprintf(g_plotDefinitionName, sizeof(g_plotDefinitionName), "%s",
                  name != nullptr ? name : "");
}

int MinorTitleStandInChildren(void* object, std::size_t slotOffset) {
    if (object == nullptr) return -1;
    auto* container = static_cast<unsigned char*>(object) + slotOffset;
    auto** begin = *reinterpret_cast<void***>(container + kMinorTitleChildrenOffset);
    auto** end = *reinterpret_cast<void***>(container + kMinorTitleChildrenOffset + 8);
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    return static_cast<int>(end - begin);
}

// The finder the plugin resolves for id 18147: it walks the hash it is handed and answers the
// definition whose +0x298 string matches.
void* __cdecl StandInMinorTitleFind(void* hash, const void* name) {
    if (hash == nullptr || name == nullptr) return nullptr;
    const char* text = MsStringText(name);
    auto* bytes = static_cast<unsigned char*>(hash);
    auto** begin = *reinterpret_cast<void***>(bytes + 0x10);
    auto** end = *reinterpret_cast<void***>(bytes + 0x18);
    if (begin == nullptr || end == nullptr) return nullptr;
    for (auto** entry = begin; entry < end; ++entry) {
        auto* object = static_cast<unsigned char*>(*entry);
        if (object != nullptr &&
            std::strcmp(MsStringText(object + kMinorTitleNameOffset), text) == 0)
            return *entry;
    }
    return nullptr;
}

// The real ctor assigns the name at +0x298 and stores the short at +0x2bc (0x140A435B0#L86-L87);
// this stand-in writes the same two slots so the applier-built definition is findable and carries
// the ordinal the applier assigned.
void* __cdecl StandInMinorTitleCtor(void* self, void* text, unsigned int ordinal) {
    if (self == nullptr) return nullptr;
    std::memset(self, 0, kStandInMinorTitleSize);
    const char* name = text != nullptr ? MsStringText(text) : "";
    WriteStandInTitleName(self, name);
    const unsigned short id = static_cast<unsigned short>(ordinal);
    std::memcpy(static_cast<unsigned char*>(self) + kMinorTitleOrdinalOffset, &id, sizeof(id));
    SetMinorTitleStandInBlockClass(self);
    return self;
}

void* __cdecl StandInMinorTitleInsert(void* registry, void* object) {
    ++g_titleHashInsertCalls;
    g_titleHashInsertLastHash = registry;
    g_titleHashInsertLastObject = object;
    return object;
}

// The entry ctor's stores the harness reads: the class word at +0, the localisation_key string
// header at +0x10 (size 0, capacity 15), the trigger block class at +0x30 with its empty children
// vector at +0x40, and the weight base the ctor writes as 1 at +0x118 (0x140462AC0#L24-L29).
std::uintptr_t g_definedTextEntryVtable[8];

void* __cdecl StandInDefinedTextEntryCtor(void* object) {
    if (object == nullptr) return nullptr;
    auto* bytes = static_cast<unsigned char*>(object);
    std::memset(bytes, 0, 0x120);
    void* word = g_definedTextEntryVtable;
    std::memcpy(bytes, &word, sizeof(word));
    const std::uint32_t stamp = 0x18e;
    std::memcpy(bytes + 0x08, &stamp, sizeof(stamp));
    const std::size_t capacity = 15;
    std::memcpy(bytes + 0x10 + 0x18, &capacity, sizeof(capacity));
    void* block = g_allowBlockVtable;
    std::memcpy(bytes + 0x30, &block, sizeof(block));
    std::memcpy(bytes + 0x38, &stamp, sizeof(stamp));
    std::memcpy(bytes + 0x90, &block, sizeof(block));
    const std::int32_t base = 1;
    std::memcpy(bytes + 0x118, &base, sizeof(base));
    return object;
}

// The test-side lookup by name, over the same hash the plugin's finder walks.
void* FindMinorTitleStandIn(const char* name) {
    if (name == nullptr) return nullptr;
    std::string key(name);
    return StandInMinorTitleFind(g_minorTitleDatabase + kMinorTitleHashOffset, &key);
}

void* FindJobTitleStandIn(const char* name) {
    if (name == nullptr) return nullptr;
    std::string key(name);
    return StandInMinorTitleFind(g_minorTitleDatabase + kJobTitleHashOffset, &key);
}

// --- law and law_group stand-ins -------------------------------------------------------------

constexpr int kStandInLawObjectMax = 32;
alignas(16) unsigned char g_lawObjectPool[kStandInLawObjectMax][0x940];
int g_lawObjectPoolCount = 0;
alignas(16) unsigned char g_lawGroupObjectPool[kStandInLawObjectMax][0xd8];
int g_lawGroupPoolCount = 0;

void* __cdecl StandInLawGroupCtor(void* self, void* text) {
    if (self == nullptr) return nullptr;
    std::memset(self, 0, 0xd8);
    auto* bytes = static_cast<unsigned char*>(self);
    new (bytes + 0x28) std::string(*static_cast<std::string*>(text));
    const std::size_t capacity = 15;
    for (std::size_t offset : {std::size_t{0x70}, std::size_t{0x90}, std::size_t{0xb0}}) {
        std::memset(bytes + offset, 0, 0x20);
        std::memcpy(bytes + offset + 0x18, &capacity, sizeof(capacity));
    }
    return self;
}

void* __cdecl StandInLawGroupInsert(void*, void* object) { return object; }

void* __cdecl StandInLawGroupFind(void* hash, void* name) {
    if (hash == nullptr || name == nullptr) return nullptr;
    const char* text = MsStringText(name);
    auto** begin = *reinterpret_cast<void***>(static_cast<unsigned char*>(hash) + 0x10);
    auto** end = *reinterpret_cast<void***>(static_cast<unsigned char*>(hash) + 0x18);
    for (auto** entry = begin; begin != nullptr && entry < end; ++entry) {
        if (*entry == nullptr) continue;
        const char* objectName = MsStringText(static_cast<unsigned char*>(*entry) + 0x28);
        if (std::strcmp(objectName, text) == 0) return *entry;
    }
    return nullptr;
}

void __cdecl StandInLawAttachDefault(void* law, void* group) {
    if (law == nullptr || group == nullptr) return;
    std::memcpy(static_cast<unsigned char*>(law) + 0x398, &group, sizeof(group));
}

void __cdecl StandInLawAttachParent(void* manager, void* law, void* nameString) {
    if (manager == nullptr || law == nullptr || nameString == nullptr) return;
    void* group = StandInLawGroupFind(static_cast<unsigned char*>(manager) + 0x268, nameString);
    if (group == nullptr) return;
    std::memcpy(static_cast<unsigned char*>(law) + 0x398, &group, sizeof(group));
    const char* name = MsStringText(nameString);
    auto* lawBytes = static_cast<unsigned char*>(law);
    if (std::strcmp(name, "crown_authority") == 0) lawBytes[0x927] = 1;
    else if (std::strcmp(name, "centralization") == 0) lawBytes[0x929] = 1;
    else if (std::strcmp(name, "tribal_organization") == 0) lawBytes[0x928] = 1;
    else if (std::strcmp(name, "administration") == 0) lawBytes[0x92a] = 1;
    void* value = law;
    TestPushBack(static_cast<unsigned char*>(group) + 0x10, &value);
    if (std::strcmp(name, "crown_authority") == 0)
        std::memcpy(static_cast<unsigned char*>(manager) + 0x320, &group, sizeof(group));
}

void ResetSharedScoreValueStandIn();

void ResetLawStandIn() {
    ResetSharedScoreValueStandIn();
    std::memset(g_lawManagerStandIn, 0, sizeof(g_lawManagerStandIn));
    std::memset(g_lawDefaultGroupStandIn, 0, sizeof(g_lawDefaultGroupStandIn));
    g_lawObjectPoolCount = 0;
    g_lawGroupPoolCount = 0;
}

void* SeedLawGroupStandIn(const char* name) {
    if (name == nullptr || g_lawGroupPoolCount >= kStandInLawObjectMax) return nullptr;
    auto* object = g_lawGroupObjectPool[g_lawGroupPoolCount++];
    std::memset(object, 0, 0xd8);
    new (object + 0x28) std::string(name);
    const std::size_t capacity = 15;
    for (std::size_t offset : {std::size_t{0x70}, std::size_t{0x90}, std::size_t{0xb0}}) {
        std::memcpy(object + offset + 0x18, &capacity, sizeof(capacity));
    }
    void* value = object;
    TestPushBack(g_lawManagerStandIn + 0x278, &value);
    return object;
}

void* SeedLawStandIn(const char* name, int section) {
    if (name == nullptr || g_lawObjectPoolCount >= kStandInLawObjectMax) return nullptr;
    auto* object = g_lawObjectPool[g_lawObjectPoolCount++];
    std::string text(name);
    unsigned char flags[13] = {};
    flags[0] = 1;
    if (section >= 1 && section <= 3) flags[section] = 1;
    StandInDecisionCtor(object, &text, flags[0], flags[1], flags[2], flags[3], flags[4], flags[5],
                        flags[6], flags[7], flags[8], flags[9], flags[10], flags[11], flags[12]);
    void* value = object;
    TestPushBack(g_lawManagerStandIn + 0x228, &value);
    return object;
}

void* LawManagerVectorAt(std::size_t offset, int index) {
    auto** begin = *reinterpret_cast<void***>(g_lawManagerStandIn + offset);
    auto** end = *reinterpret_cast<void***>(g_lawManagerStandIn + offset + 8);
    if (begin == nullptr || end == nullptr || index < 0 || begin + index >= end) return nullptr;
    return begin[index];
}

int LawManagerVectorCount(std::size_t offset) {
    auto** begin = *reinterpret_cast<void***>(g_lawManagerStandIn + offset);
    auto** end = *reinterpret_cast<void***>(g_lawManagerStandIn + offset + 8);
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    return static_cast<int>(end - begin);
}

void* JobTitleStandInDatabase() { return g_minorTitleDatabase; }

// --- government content-kind stand-ins -------------------------------------------------------
// The 0x1978 government object: base 0x940 decision object (FUN_140464340) + the government
// extension. The ctor packs five section booleans into 0x196c bits 0..4, builds the three 0x420
// modifier blocks, the two strings, the ints, the color object and the flag byte defaults
// (0x1407AE330#L13-L161). The shared 0x328 manager uses the government pair at +0x240/+0x250.
constexpr std::size_t kStandInGovernmentSize = 0x1978;
constexpr int kStandInGovernmentMax = 16;
alignas(16) unsigned char g_governmentObjectPool[kStandInGovernmentMax][kStandInGovernmentSize];
int g_governmentObjectPoolCount = 0;
int g_governmentCtorCalls = 0;
int g_governmentLastFlags = 0;

int __cdecl StandInHoldingIndexMap(int token) {
    switch (token) {
    case 0x29c1: return 3;
    case 0x281e: return 1;
    case 0x2955: return 5;
    case 0x29be: return 0;
    case 0x29bf: return 2;
    case 0x2eee: return 4;
    case 0x31c1: return 6;
    case 0x31f8: return 7;
    case 0x33d5: return 8;
    default: return 9;
    }
}

int __cdecl StandInTierMap(int token) {
    switch (token) {
    case 0x28e0: return 2;
    case 0x2b9e: return 1;
    case 0x2b9f: return 3;
    case 0x2ba0: return 4;
    case 0x2ba1: return 5;
    default: return 0;
    }
}

void* __cdecl StandInGovernmentCtor(void* self, void* text, unsigned char feudal,
                                    unsigned char republic, unsigned char theocracy,
                                    unsigned char tribal, unsigned char nomadic) {
    if (self == nullptr) return nullptr;
    ++g_governmentCtorCalls;
    g_governmentLastFlags = (feudal ? 1 : 0) | (republic ? 2 : 0) | (theocracy ? 4 : 0) |
                            (tribal ? 8 : 0) | (nomadic ? 16 : 0);
    std::memset(self, 0, kStandInGovernmentSize);
    StandInDecisionCtor(self, text, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    auto* bytes = static_cast<unsigned char*>(self);
    std::memset(bytes + 0x940, 0, kStandInGovernmentSize - 0x940);
    for (std::size_t offset : {std::size_t{0xc88}, std::size_t{0x10a8}, std::size_t{0x14c8}}) {
        bytes[offset + 0x391] = 1;  // has-value byte; a write clears it
    }
    const std::size_t capacity = 15;
    for (std::size_t offset : {std::size_t{0x18e8}, std::size_t{0x1908}}) {
        std::memcpy(bytes + offset + 0x18, &capacity, sizeof(capacity));
    }
    const std::int32_t aggression = 1000;
    std::memcpy(bytes + 0x193c, &aggression, sizeof(aggression));
    const float one = 1.0f;
    for (std::size_t offset : {std::size_t{0x1950}, std::size_t{0x1954}, std::size_t{0x1958},
                               std::size_t{0x195c}}) {
        std::memcpy(bytes + offset, &one, sizeof(one));
    }
    bytes[0x1960] = 1;
    const std::uint32_t classWord = 0x18e;
    std::memcpy(bytes + 0x1948, &classWord, sizeof(classWord));
    const std::uint32_t offmapDefault = 0x18e;
    std::memcpy(bytes + 0x1968, &offmapDefault, sizeof(offmapDefault));
    bytes[0x196c] = static_cast<unsigned char>(g_governmentLastFlags);
    const std::uint32_t dword = 0xf8bffc64u;
    std::memcpy(bytes + 0x196d, &dword, sizeof(dword));
    bytes[0x1971] = static_cast<unsigned char>((bytes[0x1971] & 0xe9) | 9);
    return self;
}

void ResetGovernmentStandIn() {
    g_governmentObjectPoolCount = 0;
    g_governmentCtorCalls = 0;
    g_governmentLastFlags = 0;
    std::memset(g_governmentObjectPool, 0, sizeof(g_governmentObjectPool));
}

void* SeedGovernmentStandIn(const char* name, int section) {
    if (name == nullptr || g_governmentObjectPoolCount >= kStandInGovernmentMax) return nullptr;
    auto* object = g_governmentObjectPool[g_governmentObjectPoolCount++];
    std::string text(name);
    unsigned char f = section == 0 ? 1 : 0;
    unsigned char r = section == 1 ? 1 : 0;
    unsigned char t = section == 2 ? 1 : 0;
    unsigned char tr = section == 3 ? 1 : 0;
    unsigned char n = section == 4 ? 1 : 0;
    StandInGovernmentCtor(object, &text, f, r, t, tr, n);
    TestDecisionMapInsert(g_lawManagerStandIn + 0x240, object);
    void* value = object;
    TestPushBack(g_lawManagerStandIn + 0x250, &value);
    return object;
}

void* GovernmentManagerVectorAt(int offset, int index) {
    auto** begin = *reinterpret_cast<void***>(g_lawManagerStandIn + offset);
    auto** end = *reinterpret_cast<void***>(g_lawManagerStandIn + offset + 8);
    if (begin == nullptr || end == nullptr || index < 0 || begin + index >= end) return nullptr;
    return begin[index];
}

int GovernmentManagerVectorCount(int offset) {
    auto** begin = *reinterpret_cast<void***>(g_lawManagerStandIn + offset);
    auto** end = *reinterpret_cast<void***>(g_lawManagerStandIn + offset + 8);
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    return static_cast<int>(end - begin);
}

// --- job_action content-kind stand-ins ----------------------------------------------------
extern int g_opinionNodeCount;
// The registry (DAT_141665DD8) is the lazy 0x28 hash+vector object; job_action names are at
// object+0x10, the two embedded trigger clauses at +0xb0/+0x110 and the embedded event_modifier
// at +0x188 (has-value byte +0x519). Only the slots the harness reads are modelled.
constexpr std::size_t kStandInJobActionSize = 0x5c0;
constexpr std::size_t kStandInJobActionCount = 8;
constexpr std::size_t kStandInJobActionNameOffset = 0x10;
constexpr int kStandInJobActionBucketCount = 0x1ff;
alignas(16) unsigned char g_jobActionDatabase[0x28];
alignas(16) unsigned char g_jobActionObjects[kStandInJobActionCount][kStandInJobActionSize];
void* g_jobActionBuckets[kStandInJobActionBucketCount];
std::size_t g_jobActionObjectCount = 0;
void* g_jobActionDatabaseSlot = nullptr;
std::uintptr_t g_jobActionVtable[16];
alignas(16) unsigned char g_jobActionBlockClass[0x60];
int g_jobActionFinaliseCalls = 0;
std::vector<std::string> g_jobActionFinaliseEvents;
int g_jobActionCtorCalls = 0;
static std::uintptr_t g_jobActionResolvedEvents[8];

unsigned char __cdecl StandInJobActionValid(void*) { return 1; }

void* JobActionStandInSlot() {
    if (g_jobActionDatabaseSlot == nullptr) g_jobActionDatabaseSlot = g_jobActionDatabase;
    return &g_jobActionDatabaseSlot;
}

void ResetJobActionStandIn() {
    std::memset(g_jobActionDatabase, 0, sizeof(g_jobActionDatabase));
    std::memset(g_jobActionObjects, 0, sizeof(g_jobActionObjects));
    std::memset(g_jobActionBuckets, 0, sizeof(g_jobActionBuckets));
    std::memset(g_jobActionBlockClass, 0, sizeof(g_jobActionBlockClass));
    std::memset(g_jobActionVtable, 0, sizeof(g_jobActionVtable));
    g_jobActionObjectCount = 0;
    g_jobActionFinaliseCalls = 0;
    g_jobActionFinaliseEvents.clear();
    g_jobActionCtorCalls = 0;
    g_opinionNodeCount = 0;
    const int buckets = kStandInJobActionBucketCount;
    std::memcpy(g_jobActionDatabase + 4, &buckets, sizeof(buckets));
    void* bucketArray = g_jobActionBuckets;
    std::memcpy(g_jobActionDatabase + 8, &bucketArray, sizeof(bucketArray));
}

void InitJobActionStandInBlocks(void* object) {
    if (object == nullptr) return;
    auto* bytes = static_cast<unsigned char*>(object);
    void* block = g_jobActionBlockClass;
    for (std::size_t offset : {std::size_t{0xb0}, std::size_t{0x110}}) {
        std::memcpy(bytes + offset, &block, sizeof(block));
        const std::uint32_t stamp = 0x18e;
        std::memcpy(bytes + offset + 0x08, &stamp, sizeof(stamp));
        void* empty = nullptr;
        std::memcpy(bytes + offset + 0x10, &empty, sizeof(empty));
        std::memcpy(bytes + offset + 0x18, &empty, sizeof(empty));
        std::memcpy(bytes + offset + 0x20, &empty, sizeof(empty));
    }
    // The embedded event_modifier's has-value byte starts 1, like the 0x420 definition ctor.
    bytes[0x188 + 0x391] = 1;
}

void* __cdecl StandInJobActionCtor(void* self, void* text, unsigned int ordinal) {
    if (self == nullptr) return nullptr;
    ++g_jobActionCtorCalls;
    std::memset(self, 0, kStandInJobActionSize);
    auto* bytes = static_cast<unsigned char*>(self);
    g_jobActionVtable[6] = reinterpret_cast<std::uintptr_t>(&StandInJobActionValid);
    void* vtable = g_jobActionVtable;
    std::memcpy(bytes, &vtable, sizeof(vtable));
    const std::uint32_t stamp = 0x18e;
    std::memcpy(bytes + 0x08, &stamp, sizeof(stamp));
    const char* name = text != nullptr ? MsStringText(text) : "";
    WriteStandInStringAt(self, 0x10, name);
    std::memcpy(bytes + 0x30, &ordinal, sizeof(ordinal));
    WriteStandInStringAt(self, 0x38, name);
    std::string description = std::string(name) + "_desc";
    WriteStandInStringAt(self, 0x58, description.c_str());
    const std::int32_t attribute = 2;
    const std::int32_t cap = 0x7fffffff;
    std::memcpy(bytes + 0x170, &attribute, sizeof(attribute));
    std::memcpy(bytes + 0x174, &cap, sizeof(cap));
    InitJobActionStandInBlocks(self);
    return self;
}

// The object finaliser (0x140332A30): reads the events string vector at +0x78, resolves the names
// into the pointer vector at +0x90, clears the string list and writes the count at +0xa8.
void __cdecl StandInJobActionFinaliser(void* object) {
    ++g_jobActionFinaliseCalls;
    if (object == nullptr) return;
    auto* bytes = static_cast<unsigned char*>(object);
    auto* begin = *reinterpret_cast<unsigned char**>(bytes + 0x78);
    auto* end = *reinterpret_cast<unsigned char**>(bytes + 0x80);
    std::size_t count = 0;
    for (unsigned char* cursor = begin; begin != nullptr && end != nullptr && cursor < end &&
                                     count < 8;
         cursor += 0x20) {
        g_jobActionFinaliseEvents.emplace_back(MsStringText(cursor));
        g_jobActionResolvedEvents[count] = 0x100000 + count;
        ++count;
    }
    void* resolvedBegin = count > 0 ? g_jobActionResolvedEvents : nullptr;
    void* resolvedEnd = count > 0 ? g_jobActionResolvedEvents + count : nullptr;
    void* resolvedCap = resolvedEnd;
    std::memcpy(bytes + 0x90, &resolvedBegin, sizeof(resolvedBegin));
    std::memcpy(bytes + 0x98, &resolvedEnd, sizeof(resolvedEnd));
    std::memcpy(bytes + 0xa0, &resolvedCap, sizeof(resolvedCap));
    void* empty = nullptr;
    std::memcpy(bytes + 0x78, &empty, sizeof(empty));
    std::memcpy(bytes + 0x80, &empty, sizeof(empty));
    std::memcpy(bytes + 0x88, &empty, sizeof(empty));
    const std::int32_t resolvedCount = static_cast<std::int32_t>(count);
    std::memcpy(bytes + 0xa8, &resolvedCount, sizeof(resolvedCount));
}

void* SeedJobActionStandIn(const char* name) {
    if (name == nullptr || g_jobActionObjectCount >= kStandInJobActionCount) return nullptr;
    auto* object = g_jobActionObjects[g_jobActionObjectCount++];
    std::string storage(name);
    StandInJobActionCtor(object, &storage, 0);
    void* element = object;
    TestPushBack(g_jobActionDatabase + 0x10, &element);
    StandInOpinionModifierInsert(g_jobActionDatabase, object);
    return object;
}

void* FindJobActionStandIn(const char* name) {
    if (name == nullptr) return nullptr;
    std::string key(name);
    return StandInOpinionModifierFind(g_jobActionDatabase, &key);
}

void* JobActionStandInVectorAt(int index) {
    auto** begin = *reinterpret_cast<void***>(g_jobActionDatabase + 0x10);
    auto** end = *reinterpret_cast<void***>(g_jobActionDatabase + 0x18);
    if (begin == nullptr || end == nullptr || index < 0 || begin + index >= end) return nullptr;
    return begin[index];
}

int JobActionStandInVectorCount() {
    auto** begin = *reinterpret_cast<void***>(g_jobActionDatabase + 0x10);
    auto** end = *reinterpret_cast<void***>(g_jobActionDatabase + 0x18);
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    return static_cast<int>(end - begin);
}

// --- council_position content-kind stand-ins -----------------------------------------------
// The shared 0x50 manager (DAT_141665E38): positions hash at +0 (count +0, 0x1ff bucket count
// +4, buckets +8, vector +0x10/+0x18/+0x20) and the second council_voting hash at +0x28. The
// object is 0x1b8: name std::string at +0x10, display string at +0x30, icon +0x50 default 1,
// may_request_law_change +0x54 default 1, pointer clauses +0x58/+0x180, 0x90 weighted blocks
// +0x60/+0xf0, empty voting_patterns vector +0x188 and override map +0x1a0.
constexpr std::size_t kStandInCouncilPositionSize = 0x1b8;
constexpr std::size_t kStandInCouncilPositionCount = 8;
constexpr int kStandInCouncilPositionBucketCount = 0x1ff;
alignas(16) unsigned char g_councilPositionManager[0x50];
alignas(16) unsigned char
    g_councilPositionObjects[kStandInCouncilPositionCount][kStandInCouncilPositionSize];
void* g_councilPositionBuckets[kStandInCouncilPositionBucketCount];
void* g_councilVotingBuckets[kStandInCouncilPositionBucketCount];
constexpr std::size_t kStandInCouncilVotingSize = 0x60;
constexpr std::size_t kStandInCouncilVotingCount = 16;
alignas(16) unsigned char g_councilVotingObjects[kStandInCouncilVotingCount][kStandInCouncilVotingSize];
std::size_t g_councilVotingObjectCount = 0;
std::size_t g_councilPositionObjectCount = 0;
void* g_councilPositionManagerSlot = nullptr;
std::uintptr_t g_councilPositionVtable[16];
std::uintptr_t g_councilPositionBlockVtable[24];
int g_councilPositionCtorCalls = 0;

unsigned char __cdecl StandInCouncilPositionValid(void*) { return 1; }

void* CouncilPositionStandInSlot() {
    if (g_councilPositionManagerSlot == nullptr)
        g_councilPositionManagerSlot = g_councilPositionManager;
    return &g_councilPositionManagerSlot;
}

void ResetCouncilPositionStandIn() {
    std::memset(g_councilPositionManager, 0, sizeof(g_councilPositionManager));
    std::memset(g_councilPositionObjects, 0, sizeof(g_councilPositionObjects));
    std::memset(g_councilPositionBuckets, 0, sizeof(g_councilPositionBuckets));
    std::memset(g_councilVotingBuckets, 0, sizeof(g_councilVotingBuckets));
    std::memset(g_councilVotingObjects, 0, sizeof(g_councilVotingObjects));
    std::memset(g_councilPositionVtable, 0, sizeof(g_councilPositionVtable));
    std::memset(g_councilPositionBlockVtable, 0, sizeof(g_councilPositionBlockVtable));
    g_councilPositionObjectCount = 0;
    g_councilVotingObjectCount = 0;
    g_councilPositionCtorCalls = 0;
    const int buckets = kStandInCouncilPositionBucketCount;
    std::memcpy(g_councilPositionManager + 4, &buckets, sizeof(buckets));
    void* bucketArray = g_councilPositionBuckets;
    std::memcpy(g_councilPositionManager + 8, &bucketArray, sizeof(bucketArray));
    // second pair (council_voting hash at +0x28, buckets 0x1ff at +0x2c, array at +0x30,
    // vector +0x38/+0x40/+0x48).
    std::memcpy(g_councilPositionManager + 0x2c, &buckets, sizeof(buckets));
    void* votingBuckets = g_councilVotingBuckets;
    std::memcpy(g_councilPositionManager + 0x30, &votingBuckets, sizeof(votingBuckets));
    g_councilPositionVtable[6] = reinterpret_cast<std::uintptr_t>(&StandInCouncilPositionValid);
}

void* __cdecl StandInCouncilPositionCtor(void* self, void* text, unsigned int /*ordinal*/) {
    if (self == nullptr) return nullptr;
    ++g_councilPositionCtorCalls;
    std::memset(self, 0, kStandInCouncilPositionSize);
    auto* bytes = static_cast<unsigned char*>(self);
    void* vtable = g_councilPositionVtable;
    std::memcpy(bytes, &vtable, sizeof(vtable));
    const std::uint32_t stamp = 0x18e;
    std::memcpy(bytes + 0x08, &stamp, sizeof(stamp));
    const char* name = text != nullptr ? MsStringText(text) : "";
    WriteStandInStringAt(self, 0x10, name);
    WriteStandInStringAt(self, 0x30, name);
    const std::int32_t icon = 1;
    std::memcpy(bytes + 0x50, &icon, sizeof(icon));
    bytes[0x54] = 1;
    auto initBlock = [bytes](std::size_t offset) {
        void* blockVtable = g_councilPositionBlockVtable;
        std::memcpy(bytes + offset, &blockVtable, sizeof(blockVtable));
        const std::uint32_t blockStamp = 0x18e;
        std::memcpy(bytes + offset + 0x08, &blockStamp, sizeof(blockStamp));
        void* trigger = g_allowBlockVtable;
        std::memcpy(bytes + offset + 0x28, &trigger, sizeof(trigger));
        std::memcpy(bytes + offset + 0x30, &blockStamp, sizeof(blockStamp));
        const std::int32_t factor = 1;
        std::memcpy(bytes + offset + 0x88, &factor, sizeof(factor));
    };
    initBlock(0x60);
    initBlock(0xf0);
    return self;
}

void* SeedCouncilPositionStandIn(const char* name) {
    if (name == nullptr || g_councilPositionObjectCount >= kStandInCouncilPositionCount)
        return nullptr;
    auto* object = g_councilPositionObjects[g_councilPositionObjectCount++];
    std::string storage(name);
    StandInCouncilPositionCtor(object, &storage, 0);
    void* element = object;
    TestPushBack(g_councilPositionManager + 0x10, &element);
    StandInOpinionModifierInsert(g_councilPositionManager, object);
    return object;
}

void* FindCouncilPositionStandIn(const char* name) {
    if (name == nullptr) return nullptr;
    std::string key(name);
    return StandInOpinionModifierFind(g_councilPositionManager, &key);
}

void* CouncilPositionStandInVectorAt(int index) {
    auto** begin = *reinterpret_cast<void***>(g_councilPositionManager + 0x10);
    auto** end = *reinterpret_cast<void***>(g_councilPositionManager + 0x18);
    if (begin == nullptr || end == nullptr || index < 0 || begin + index >= end) return nullptr;
    return begin[index];
}

int CouncilPositionStandInVectorCount() {
    auto** begin = *reinterpret_cast<void***>(g_councilPositionManager + 0x10);
    auto** end = *reinterpret_cast<void***>(g_councilPositionManager + 0x18);
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    return static_cast<int>(end - begin);
}

void* CouncilVotingStandInSlot() { return CouncilPositionStandInSlot(); }
void* SeedCouncilVotingStandIn(const char* name) {
    if (name == nullptr || g_councilVotingObjectCount >= kStandInCouncilVotingCount)
        return nullptr;
    auto* object = g_councilVotingObjects[g_councilVotingObjectCount++];
    std::memset(object, 0, kStandInCouncilVotingSize);
    const std::uint32_t stamp = 0x18e;
    std::memcpy(object + 0x08, &stamp, sizeof(stamp));
    WriteStandInStringAt(object, 0x10, name);
    const std::int32_t icon = 1;
    const std::int32_t patternType = 3;
    std::memcpy(object + 0x30, &icon, sizeof(icon));
    std::memcpy(object + 0x34, &patternType, sizeof(patternType));
    StandInOpinionModifierInsert(g_councilPositionManager + 0x28, object);
    void* element = object;
    TestPushBack(g_councilPositionManager + 0x38, &element);
    return object;
}
void* FindCouncilVotingStandIn(const char* name) {
    if (name == nullptr) return nullptr;
    std::string key(name);
    return StandInOpinionModifierFind(g_councilPositionManager + 0x28, &key);
}
int CouncilVotingStandInVectorCount() {
    auto** begin = *reinterpret_cast<void***>(g_councilPositionManager + 0x38);
    auto** end = *reinterpret_cast<void***>(g_councilPositionManager + 0x40);
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    return static_cast<int>(end - begin);
}
void* CouncilVotingStandInVectorAt(int index) {
    auto** begin = *reinterpret_cast<void***>(g_councilPositionManager + 0x38);
    auto** end = *reinterpret_cast<void***>(g_councilPositionManager + 0x40);
    if (begin == nullptr || end == nullptr || index < 0 || begin + index >= end) return nullptr;
    return begin[index];
}

// --- cb_type content-kind stand-ins -------------------------------------------------------
// The cb_type registry is the 0xb0-byte manager behind DAT_141665D90: name hash count at +0,
// 0x1ff bucket count at +4, bucket table at +8, main vector at +0x10/+0x18/+0x20, the extra
// is_permanent vector at +0x28/+0x30/+0x38 and 14 cached pointers at +0x40..+0xa8. The object
// is 0xcd8 bytes (ctor 0x1401A9DE0): name std::string at +0x10, 5 trigger clauses at 0x80..,
// 18 effect clauses at 0x260.., 5 float-factor weighted blocks at 0x920.. and the scalar/bool
// block at +0xbb0..+0xcd4.
constexpr std::size_t kStandInCbTypeSize = 0xcd8;
constexpr std::size_t kStandInCbTypeCount = 8;
constexpr int kStandInCbTypeBucketCount = 0x1ff;
alignas(16) unsigned char g_cbTypeManager[0xb0];
alignas(16) unsigned char g_cbTypeObjects[kStandInCbTypeCount][kStandInCbTypeSize];
void* g_cbTypeBuckets[kStandInCbTypeBucketCount];
std::size_t g_cbTypeObjectCount = 0;
void* g_cbTypeManagerSlot = nullptr;
std::uintptr_t g_cbTypeVtable[16];
std::uintptr_t g_cbTypeTriggerVtable[16];
std::uintptr_t g_cbTypeEffectVtable[16];
std::uintptr_t g_cbTypeBlockVtable[24];
int g_cbTypeCtorCalls = 0;

unsigned char __cdecl StandInCbTypeValid(void*) { return 1; }

void* CbTypeStandInSlot() {
    if (g_cbTypeManagerSlot == nullptr)
        g_cbTypeManagerSlot = g_cbTypeManager;
    return &g_cbTypeManagerSlot;
}

void ResetCbTypeStandIn() {
    std::memset(g_cbTypeManager, 0, sizeof(g_cbTypeManager));
    std::memset(g_cbTypeObjects, 0, sizeof(g_cbTypeObjects));
    std::memset(g_cbTypeBuckets, 0, sizeof(g_cbTypeBuckets));
    std::memset(g_cbTypeVtable, 0, sizeof(g_cbTypeVtable));
    std::memset(g_cbTypeTriggerVtable, 0, sizeof(g_cbTypeTriggerVtable));
    std::memset(g_cbTypeEffectVtable, 0, sizeof(g_cbTypeEffectVtable));
    std::memset(g_cbTypeBlockVtable, 0, sizeof(g_cbTypeBlockVtable));
    g_cbTypeObjectCount = 0;
    g_cbTypeCtorCalls = 0;
    const int buckets = kStandInCbTypeBucketCount;
    std::memcpy(g_cbTypeManager + 4, &buckets, sizeof(buckets));
    void* bucketArray = g_cbTypeBuckets;
    std::memcpy(g_cbTypeManager + 8, &bucketArray, sizeof(bucketArray));
    g_cbTypeVtable[6] = reinterpret_cast<std::uintptr_t>(&StandInCbTypeValid);
}

void* __cdecl StandInCbTypeCtor(void* self, void* text, unsigned int param3) {
    if (self == nullptr) return nullptr;
    ++g_cbTypeCtorCalls;
    std::memset(self, 0, kStandInCbTypeSize);
    auto* bytes = static_cast<unsigned char*>(self);
    void* vtable = g_cbTypeVtable;
    std::memcpy(bytes, &vtable, sizeof(vtable));
    const std::uint32_t stamp = 0x18e;
    std::memcpy(bytes + 0x08, &stamp, sizeof(stamp));
    const char* name = text != nullptr ? MsStringText(text) : "";
    WriteStandInStringAt(self, 0x10, name);
    std::uint32_t arg = param3;
    std::memcpy(bytes + 0x34, &arg, sizeof(arg));
    bytes[0xbb8] = 1;
    bytes[0xbc9] = 1;
    bytes[0xbca] = 1;
    bytes[0xbcb] = 1;
    bytes[0xbcc] = 1;
    bytes[0xbe1] = 1;
    bytes[0xbe2] = 1;
    bytes[0xbe5] = 1;
    bytes[0xbe6] = 1;
    bytes[0xbe7] = 1;
    bytes[0xbe8] = 1;
    bytes[0xbe9] = 1;
    const std::int32_t thousand = 1000;
    std::memcpy(bytes + 0xbf4, &thousand, sizeof(thousand));
    std::memcpy(bytes + 0xbf8, &thousand, sizeof(thousand));
    std::memcpy(bytes + 0xbfc, &thousand, sizeof(thousand));
    const std::int32_t hundred = 100;
    std::memcpy(bytes + 0xc00, &hundred, sizeof(hundred));
    std::memcpy(bytes + 0xc04, &hundred, sizeof(hundred));
    const std::int32_t minusOne = -1;
    std::memcpy(bytes + 0xc08, &minusOne, sizeof(minusOne));
    std::memcpy(bytes + 0xc0c, &minusOne, sizeof(minusOne));
    std::memcpy(bytes + 0xc38, &thousand, sizeof(thousand));
    const std::int32_t unset = 2;
    std::memcpy(bytes + 0xcd0, &unset, sizeof(unset));
    std::memcpy(bytes + 0xcd4, &unset, sizeof(unset));
    auto flag = [&](const char* expected, std::size_t offset) {
        if (std::strcmp(name, expected) == 0) bytes[offset] = 1;
    };
    flag("bid_for_independence", 0xbb2);
    flag("cb_faction_independence", 0xbb3);
    flag("claim", 0xbbc);
    flag("other_claim", 0xbbd);
    flag("claim_on_liege", 0xbbe);
    flag("other_claim_on_liege", 0xbbf);
    flag("invasion", 0xbce);
    flag("tribal_invasion", 0xbcf);
    flag("depose_liege", 0xbd3);
    flag("embargo_cb", 0xbd6);
    flag("viking_invasion", 0xbda);
    flag("cb_install_khan", 0xbdf);
    for (std::size_t index = 0; index < 5; ++index) {
        const std::size_t offset = 0x80 + index * 0x60;
        void* triggerVtable = g_cbTypeTriggerVtable;
        std::memcpy(bytes + offset, &triggerVtable, sizeof(triggerVtable));
        std::memcpy(bytes + offset + 0x08, &stamp, sizeof(stamp));
    }
    for (std::size_t index = 0; index < 18; ++index) {
        const std::size_t offset = 0x260 + index * 0x60;
        void* effectVtable = g_cbTypeEffectVtable;
        std::memcpy(bytes + offset, &effectVtable, sizeof(effectVtable));
        std::memcpy(bytes + offset + 0x08, &stamp, sizeof(stamp));
    }
    const std::size_t blockOffsets[5] = {0x920, 0x9b0, 0xa40, 0xad0, 0xc40};
    for (std::size_t offset : blockOffsets) {
        void* blockVtable = g_cbTypeBlockVtable;
        std::memcpy(bytes + offset, &blockVtable, sizeof(blockVtable));
        std::memcpy(bytes + offset + 0x08, &stamp, sizeof(stamp));
        void* triggerVtable = g_allowBlockVtable;
        std::memcpy(bytes + offset + 0x28, &triggerVtable, sizeof(triggerVtable));
        std::memcpy(bytes + offset + 0x30, &stamp, sizeof(stamp));
        const float factor = 1.0f;
        std::memcpy(bytes + offset + 0x88, &factor, sizeof(factor));
    }
    return self;
}

void* SeedCbTypeStandIn(const char* name) {
    if (name == nullptr || g_cbTypeObjectCount >= kStandInCbTypeCount) return nullptr;
    auto* object = g_cbTypeObjects[g_cbTypeObjectCount++];
    std::string storage(name);
    StandInCbTypeCtor(object, &storage, 0);
    void* element = object;
    TestPushBack(g_cbTypeManager + 0x10, &element);
    StandInOpinionModifierInsert(g_cbTypeManager, object);
    return object;
}

void* FindCbTypeStandIn(const char* name) {
    if (name == nullptr) return nullptr;
    std::string key(name);
    return StandInOpinionModifierFind(g_cbTypeManager, &key);
}

void* CbTypeStandInVectorAt(int index) {
    auto** begin = *reinterpret_cast<void***>(g_cbTypeManager + 0x10);
    auto** end = *reinterpret_cast<void***>(g_cbTypeManager + 0x18);
    if (begin == nullptr || end == nullptr || index < 0 || begin + index >= end) return nullptr;
    return begin[index];
}

int CbTypeStandInVectorCount() {
    auto** begin = *reinterpret_cast<void***>(g_cbTypeManager + 0x10);
    auto** end = *reinterpret_cast<void***>(g_cbTypeManager + 0x18);
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    return static_cast<int>(end - begin);
}

void* CbTypeStandInPermanentAt(int index) {
    auto** begin = *reinterpret_cast<void***>(g_cbTypeManager + 0x28);
    auto** end = *reinterpret_cast<void***>(g_cbTypeManager + 0x30);
    if (begin == nullptr || end == nullptr || index < 0 || begin + index >= end) return nullptr;
    return begin[index];
}

int CbTypeStandInPermanentCount() {
    auto** begin = *reinterpret_cast<void***>(g_cbTypeManager + 0x28);
    auto** end = *reinterpret_cast<void***>(g_cbTypeManager + 0x30);
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    return static_cast<int>(end - begin);
}

void* CbTypeStandInCached(std::size_t offset) {
    void* value = nullptr;
    std::memcpy(&value, g_cbTypeManager + offset, sizeof(value));
    return value;
}

// --- mercenary content-kind stand-ins -----------------------------------------------------
// The mercenary registry is the 0x28-byte manager behind DAT_141666D38: name hash count at +0,
// 0x1ff bucket count at +4, bucket table at +8 and the vector at +0x10/+0x18/+0x20. The object
// is 0x80 bytes (ctor 0x14082F990): name std::string at +0x10, u16 tag at +0x34, levy_size +0x38,
// unit counts +0x3c..+0x58, num_subunits +0x5c (ctor default 3), special-troop pointer +0x60
// (sentinel default), runtime links +0x68..+0x78.
constexpr std::size_t kStandInMercenarySize = 0x80;
constexpr std::size_t kStandInMercenaryCount = 8;
constexpr int kStandInMercenaryBucketCount = 0x1ff;
alignas(16) unsigned char g_mercenaryManager[0x28];
alignas(16) unsigned char g_mercenaryObjects[kStandInMercenaryCount][kStandInMercenarySize];
void* g_mercenaryBuckets[kStandInMercenaryBucketCount];
std::size_t g_mercenaryObjectCount = 0;
void* g_mercenaryManagerSlot = nullptr;
alignas(16) unsigned char g_mercenaryLinkStandIn[0x20];
alignas(16) unsigned char g_mercenaryRuntimeStandIn[0x20];
int g_mercenaryCtorCalls = 0;

// The special_troops registry (DAT_1416674C0) and its sentinel (DAT_1416674B8): the same 0x28
// A1 layout; the mercenary special-troop writer resolves a name through finder 4374.
alignas(16) unsigned char g_specialTroopManager[0x28];
void* g_specialTroopBuckets[kStandInMercenaryBucketCount];
alignas(16) unsigned char g_specialTroopSentinel[0x20];
void* g_specialTroopSlot = nullptr;
constexpr std::size_t kStandInSpecialTroopSize = 0x70;
constexpr std::size_t kStandInSpecialTroopCount = 8;
alignas(16) unsigned char g_specialTroopObjects[kStandInSpecialTroopCount][kStandInSpecialTroopSize];
std::size_t g_specialTroopObjectCount = 0;

void ResetSpecialTroopStandIn() {
    std::memset(g_specialTroopManager, 0, sizeof(g_specialTroopManager));
    std::memset(g_specialTroopBuckets, 0, sizeof(g_specialTroopBuckets));
    std::memset(g_specialTroopSentinel, 0, sizeof(g_specialTroopSentinel));
    std::memset(g_specialTroopObjects, 0, sizeof(g_specialTroopObjects));
    g_specialTroopObjectCount = 0;
    const int buckets = kStandInMercenaryBucketCount;
    std::memcpy(g_specialTroopManager + 4, &buckets, sizeof(buckets));
    void* bucketArray = g_specialTroopBuckets;
    std::memcpy(g_specialTroopManager + 8, &bucketArray, sizeof(bucketArray));
    g_specialTroopSlot = g_specialTroopManager;
}

void* SpecialTroopStandInSlot() { return &g_specialTroopSlot; }

void* SpecialTroopSentinelStandIn() { return g_specialTroopSentinel; }

void* SeedSpecialTroopStandIn(const char* name) {
    if (name == nullptr || g_specialTroopObjectCount >= kStandInSpecialTroopCount) return nullptr;
    auto* object = g_specialTroopObjects[g_specialTroopObjectCount++];
    std::memset(object, 0, kStandInSpecialTroopSize);
    WriteStandInStringAt(object, 0x10, name);
    StandInOpinionModifierInsert(g_specialTroopManager, object);
    return object;
}

void* MercenaryStandInSlot() {
    if (g_mercenaryManagerSlot == nullptr) g_mercenaryManagerSlot = g_mercenaryManager;
    return &g_mercenaryManagerSlot;
}

void ResetMercenaryStandIn() {
    std::memset(g_mercenaryManager, 0, sizeof(g_mercenaryManager));
    std::memset(g_mercenaryObjects, 0, sizeof(g_mercenaryObjects));
    std::memset(g_mercenaryBuckets, 0, sizeof(g_mercenaryBuckets));
    std::memset(g_mercenaryLinkStandIn, 0, sizeof(g_mercenaryLinkStandIn));
    std::memset(g_mercenaryRuntimeStandIn, 0, sizeof(g_mercenaryRuntimeStandIn));
    g_mercenaryObjectCount = 0;
    g_mercenaryCtorCalls = 0;
    const int buckets = kStandInMercenaryBucketCount;
    std::memcpy(g_mercenaryManager + 4, &buckets, sizeof(buckets));
    void* bucketArray = g_mercenaryBuckets;
    std::memcpy(g_mercenaryManager + 8, &bucketArray, sizeof(bucketArray));
    const int linkWord0 = 7;
    const int linkWord1 = 9;
    std::memcpy(g_mercenaryLinkStandIn + 0x10, &linkWord0, sizeof(linkWord0));
    std::memcpy(g_mercenaryLinkStandIn + 0x14, &linkWord1, sizeof(linkWord1));
    ResetSpecialTroopStandIn();
}

void* __cdecl StandInMercenaryCtor(void* self, void* text, unsigned int param3) {
    if (self == nullptr) return nullptr;
    ++g_mercenaryCtorCalls;
    std::memset(self, 0, kStandInMercenarySize);
    auto* bytes = static_cast<unsigned char*>(self);
    const char* name = text != nullptr ? MsStringText(text) : "";
    WriteStandInStringAt(self, 0x10, name);
    const std::uint16_t tag = static_cast<std::uint16_t>(param3);
    std::memcpy(bytes + 0x34, &tag, sizeof(tag));
    const std::int32_t subunits = 3;
    std::memcpy(bytes + 0x5c, &subunits, sizeof(subunits));
    void* special = g_specialTroopSentinel;
    std::memcpy(bytes + 0x60, &special, sizeof(special));
    void* link = g_mercenaryLinkStandIn;
    std::memcpy(bytes + 0x68, &link, sizeof(link));
    const std::int32_t word0 = 7;
    const std::int32_t word1 = 9;
    std::memcpy(bytes + 0x70, &word0, sizeof(word0));
    std::memcpy(bytes + 0x74, &word1, sizeof(word1));
    void* runtime = g_mercenaryRuntimeStandIn;
    std::memcpy(bytes + 0x78, &runtime, sizeof(runtime));
    return self;
}

void* SeedMercenaryStandIn(const char* name) {
    if (name == nullptr || g_mercenaryObjectCount >= kStandInMercenaryCount) return nullptr;
    auto* object = g_mercenaryObjects[g_mercenaryObjectCount++];
    std::string storage(name);
    StandInMercenaryCtor(object, &storage, 0);
    void* element = object;
    TestPushBack(g_mercenaryManager + 0x10, &element);
    StandInOpinionModifierInsert(g_mercenaryManager, object);
    return object;
}

void* MercenaryStandInVectorAt(int index) {
    auto** begin = *reinterpret_cast<void***>(g_mercenaryManager + 0x10);
    auto** end = *reinterpret_cast<void***>(g_mercenaryManager + 0x18);
    if (begin == nullptr || end == nullptr || index < 0 || begin + index >= end) return nullptr;
    return begin[index];
}

int MercenaryStandInVectorCount() {
    auto** begin = *reinterpret_cast<void***>(g_mercenaryManager + 0x10);
    auto** end = *reinterpret_cast<void***>(g_mercenaryManager + 0x18);
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    return static_cast<int>(end - begin);
}

// --- retinue_subunit content-kind stand-ins -----------------------------------------------
// Shape A2: the heap std::vector<RetinueSubunit*> lives behind DAT_141667448 (0x18 bytes:
// begin at +0, end at +8, cap at +0x10), no name hash. The 0x4e0 object (ctor 0x1409D1AE0) has
// the name at +0x10, the unit types/amounts at +0x30..+0x3c, the special-troop pointer at +0x40
// (sentinel default), the embedded event_modifier at +0x48, the embedded trigger clause at
// +0x468, hire_cost +0x4c8, maintenance_multiplier +0x4d0 and the cost enum +0x4d8. The finder
// 0x1409D2EB0 (id 17108) compares the name at +0x10 and answers the sentinel on a miss.
constexpr std::size_t kStandInRetinueSize = 0x4e0;
constexpr std::size_t kStandInRetinueCount = 16;
alignas(16) unsigned char g_retinueVector[0x18];
void* g_retinueSlot = nullptr;
alignas(16) unsigned char g_retinueObjects[kStandInRetinueCount][kStandInRetinueSize];
alignas(16) unsigned char g_retinueSentinel[kStandInRetinueSize];
std::size_t g_retinueObjectCount = 0;
int g_retinueCtorCalls = 0;
alignas(16) unsigned char g_retinueBlockClass[0x60];
alignas(16) unsigned char g_retinueClauseClass[0x60];

void ResetRetinueStandIn() {
    std::memset(g_retinueVector, 0, sizeof(g_retinueVector));
    std::memset(g_retinueObjects, 0, sizeof(g_retinueObjects));
    std::memset(g_retinueSentinel, 0, sizeof(g_retinueSentinel));
    std::memset(g_retinueBlockClass, 0, sizeof(g_retinueBlockClass));
    std::memset(g_retinueClauseClass, 0, sizeof(g_retinueClauseClass));
    g_retinueObjectCount = 0;
    g_retinueCtorCalls = 0;
    g_retinueSlot = g_retinueVector;
    WriteStandInStringAt(g_retinueSentinel, 0x10, "");
    const std::size_t capacity = 15;
    std::memcpy(g_retinueSentinel + 0x10 + 0x18, &capacity, sizeof(capacity));
    ResetSpecialTroopStandIn();
}

void* RetinueStandInSlot() { return &g_retinueSlot; }

void* __cdecl StandInRetinueCtor(void* self, void* text, unsigned int ordinal) {
    (void)ordinal;
    if (self == nullptr) return nullptr;
    ++g_retinueCtorCalls;
    std::memset(self, 0, kStandInRetinueSize);
    auto* bytes = static_cast<unsigned char*>(self);
    const std::uint32_t stamp = 0x18e;
    std::memcpy(bytes + 0x08, &stamp, sizeof(stamp));
    const char* name = text != nullptr ? MsStringText(text) : "";
    WriteStandInStringAt(self, 0x10, name);
    void* special = g_specialTroopSentinel;
    std::memcpy(bytes + 0x40, &special, sizeof(special));
    // The embedded 0x420 event_modifier at +0x48 (has-value byte at 0x48+0x391 = 0x3d9).
    void* block = g_retinueBlockClass;
    std::memcpy(bytes + 0x48, &block, sizeof(block));
    std::memcpy(bytes + 0x48 + 0x08, &stamp, sizeof(stamp));
    bytes[0x48 + 0x391] = 1;
    // The embedded 0x60 trigger clause at +0x468.
    void* clause = g_retinueClauseClass;
    std::memcpy(bytes + 0x468, &clause, sizeof(clause));
    std::memcpy(bytes + 0x468 + 0x08, &stamp, sizeof(stamp));
    return self;
}

void* SeedRetinueStandIn(const char* name) {
    if (name == nullptr || g_retinueObjectCount >= kStandInRetinueCount) return nullptr;
    auto* object = g_retinueObjects[g_retinueObjectCount++];
    std::string storage(name);
    StandInRetinueCtor(object, &storage, 0);
    void* element = object;
    TestPushBack(g_retinueVector, &element);
    return object;
}

void* RetinueStandInVectorAt(int index) {
    auto** begin = *reinterpret_cast<void***>(g_retinueVector);
    auto** end = *reinterpret_cast<void***>(g_retinueVector + 8);
    if (begin == nullptr || end == nullptr || index < 0 || begin + index >= end) return nullptr;
    return begin[index];
}

int RetinueStandInVectorCount() {
    auto** begin = *reinterpret_cast<void***>(g_retinueVector);
    auto** end = *reinterpret_cast<void***>(g_retinueVector + 8);
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    return static_cast<int>(end - begin);
}

// The linear scan (0x1409D2EB0, id 17108): compare each object's name std::string at +0x10;
// a miss returns the sentinel, whose short empty name the plugin's name check rejects.
void* __cdecl StandInRetinueFind(void* vector, void* nameString) {
    if (vector == nullptr || nameString == nullptr) return g_retinueSentinel;
    const char* key = MsStringText(nameString);
    auto** begin = *reinterpret_cast<void***>(vector);
    auto** end = *reinterpret_cast<void***>(static_cast<unsigned char*>(vector) + 8);
    for (auto** cursor = begin; cursor != nullptr && cursor < end; ++cursor) {
        if (*cursor == nullptr) continue;
        if (std::strcmp(MsStringText(static_cast<unsigned char*>(*cursor) + 0x10), key) == 0)
            return *cursor;
    }
    return g_retinueSentinel;
}

// --- holding_type modify-only stand-in -----------------------------------------------------
// The fixed 9-slot pointer array behind DAT_1416674A0 (allocated once by FUN_1409FFD70; the
// cell holds the array pointer, so the registry root is indirect=1). The nine 0x78 objects are
// built before parsing: vtable +0, class word 0x18E at +8, embedded 0x60 trigger clause at
// +0x10 (class word 0x18E at +0x18, vtable at +0x10), slot index at +0x70.
constexpr std::size_t kStandInHoldingSize = 0x78;
constexpr int kStandInHoldingCount = 9;
alignas(16) unsigned char g_holdingObjects[kStandInHoldingCount][kStandInHoldingSize];
void* g_holdingArray[kStandInHoldingCount] = {};
void* g_holdingArrayCell = nullptr;
alignas(16) unsigned char g_holdingObjectVtable[0x10];
alignas(16) unsigned char g_holdingClauseVtable[0x10];

void ResetHoldingTypeStandIn() {
    std::memset(g_holdingObjects, 0, sizeof(g_holdingObjects));
    std::memset(g_holdingObjectVtable, 0, sizeof(g_holdingObjectVtable));
    std::memset(g_holdingClauseVtable, 0, sizeof(g_holdingClauseVtable));
    for (int slot = 0; slot < kStandInHoldingCount; ++slot) {
        auto* object = g_holdingObjects[slot];
        void* objectVtable = g_holdingObjectVtable;
        std::memcpy(object, &objectVtable, sizeof(objectVtable));
        const std::uint32_t stamp = 0x18e;
        std::memcpy(object + 0x08, &stamp, sizeof(stamp));
        void* clauseVtable = g_holdingClauseVtable;
        std::memcpy(object + 0x10, &clauseVtable, sizeof(clauseVtable));
        std::memcpy(object + 0x10 + 0x08, &stamp, sizeof(stamp));
        std::memcpy(object + 0x70, &slot, sizeof(slot));
        g_holdingArray[slot] = object;
    }
    g_holdingArrayCell = g_holdingArray;
}

void* HoldingTypeStandInSlot() { return &g_holdingArrayCell; }

void* HoldingTypeStandInObject(int slot) {
    return slot >= 0 && slot < kStandInHoldingCount ? g_holdingArray[slot] : nullptr;
}

// --- wonder / wonder_upgrade content-kind stand-ins ----------------------------------------
// Shape A3: two database objects (0x48 bytes, vector header at +0x30/+0x38/+0x40), no hash.
// The 0x280 wonder (ctor 0x140BF7C20) has the name at +0x10, clauses at +0x58/+0x128, the
// token-list collection at +0x110 and the upgrade-pointer collection at +0xB8. The 0x970
// wonder_upgrade (ctor 0x140C0AA60) has clauses at +0x50/+0xB0/+0x110, weighted block at +0x170,
// token-list at +0x200 and the two modifier blocks at +0x218/+0x5b0.
constexpr std::size_t kStandInWonderSize = 0x280;
constexpr std::size_t kStandInWonderUpgradeSize = 0x970;
constexpr std::size_t kStandInWonderCount = 16;
alignas(16) unsigned char g_wonderDb[0x48];
alignas(16) unsigned char g_wonderUpgradeDb[0x48];
void* g_wonderDbSlot = nullptr;
void* g_wonderUpgradeDbSlot = nullptr;
alignas(16) unsigned char g_wonderObjects[kStandInWonderCount][kStandInWonderSize];
alignas(16) unsigned char g_wonderUpgradeObjects[kStandInWonderCount][kStandInWonderUpgradeSize];
std::size_t g_wonderObjectCount = 0;
std::size_t g_wonderUpgradeObjectCount = 0;
int g_wonderCtorCalls = 0;
int g_wonderUpgradeCtorCalls = 0;
alignas(16) unsigned char g_wonderClauseStub[0x10];

void ResetWonderStandIn() {
    std::memset(g_wonderDb, 0, sizeof(g_wonderDb));
    std::memset(g_wonderUpgradeDb, 0, sizeof(g_wonderUpgradeDb));
    std::memset(g_wonderObjects, 0, sizeof(g_wonderObjects));
    std::memset(g_wonderUpgradeObjects, 0, sizeof(g_wonderUpgradeObjects));
    std::memset(g_wonderClauseStub, 0, sizeof(g_wonderClauseStub));
    g_wonderObjectCount = 0;
    g_wonderUpgradeObjectCount = 0;
    g_wonderCtorCalls = 0;
    g_wonderUpgradeCtorCalls = 0;
    g_wonderDbSlot = g_wonderDb;
    g_wonderUpgradeDbSlot = g_wonderUpgradeDb;
}

void* WonderStandInSlot() { return &g_wonderDbSlot; }
void* WonderUpgradeStandInSlot() { return &g_wonderUpgradeDbSlot; }

void* __cdecl StandInWonderCtor(void* self, unsigned int ordinal, void* text) {
    if (self == nullptr) return nullptr;
    ++g_wonderCtorCalls;
    std::memset(self, 0, kStandInWonderSize);
    auto* bytes = static_cast<unsigned char*>(self);
    std::memcpy(bytes + 0x08, &ordinal, sizeof(ordinal));
    const char* name = text != nullptr ? MsStringText(text) : "";
    WriteStandInStringAt(self, 0x10, name);
    WriteStandInStringAt(self, 0xd0, "");
    WriteStandInStringAt(self, 0xf0, "wonder_generic");
    WriteStandInStringAt(self, 0x260, "");
    const std::uint32_t stamp = 0x18e;
    std::memcpy(bytes + 0x38, &stamp, sizeof(stamp));
    // Embedded 0x60 trigger clauses at +0x58 (potential) and +0x128 (active).
    void* clause = g_wonderClauseStub;
    for (std::size_t offset : {std::size_t{0x58}, std::size_t{0x128}}) {
        std::memcpy(bytes + offset, &clause, sizeof(clause));
        std::memcpy(bytes + offset + 0x08, &stamp, sizeof(stamp));
    }
    bytes[0x21a] = 1;  // allow_construction default 1
    bytes[0x21b] = 1;  // show_model default 1
    const std::int32_t pictureStage = 4;
    std::memcpy(bytes + 0x21c, &pictureStage, sizeof(pictureStage));
    return self;
}

void* __cdecl StandInWonderUpgradeCtor(void* self, unsigned int ordinal, void* text) {
    if (self == nullptr) return nullptr;
    ++g_wonderUpgradeCtorCalls;
    std::memset(self, 0, kStandInWonderUpgradeSize);
    auto* bytes = static_cast<unsigned char*>(self);
    std::memcpy(bytes + 0x08, &ordinal, sizeof(ordinal));
    const char* name = text != nullptr ? MsStringText(text) : "";
    WriteStandInStringAt(self, 0x10, name);
    WriteStandInStringAt(self, 0x948, "");
    const std::uint32_t stamp = 0x18e;
    std::memcpy(bytes + 0x38, &stamp, sizeof(stamp));
    void* clause = g_wonderClauseStub;
    for (std::size_t offset : {std::size_t{0x50}, std::size_t{0xb0}, std::size_t{0x110}}) {
        std::memcpy(bytes + offset, &clause, sizeof(clause));
        std::memcpy(bytes + offset + 0x08, &stamp, sizeof(stamp));
    }
    const std::int32_t factor = 1;
    std::memcpy(bytes + 0x170 + 0x88, &factor, sizeof(factor));
    bytes[0x218 + 0x391] = 1;
    bytes[0x5b0 + 0x391] = 1;
    bytes[0x968] = 1;  // show_in_history default 1
    return self;
}

void* SeedWonderStandIn(const char* name) {
    if (name == nullptr || g_wonderObjectCount >= kStandInWonderCount) return nullptr;
    auto* object = g_wonderObjects[g_wonderObjectCount++];
    std::string storage(name);
    StandInWonderCtor(object, static_cast<unsigned int>(g_wonderObjectCount - 1), &storage);
    void* element = object;
    TestPushBack(g_wonderDb + 0x30, &element);
    return object;
}

void* SeedWonderUpgradeStandIn(const char* name) {
    if (name == nullptr || g_wonderUpgradeObjectCount >= kStandInWonderCount) return nullptr;
    auto* object = g_wonderUpgradeObjects[g_wonderUpgradeObjectCount++];
    std::string storage(name);
    StandInWonderUpgradeCtor(object, static_cast<unsigned int>(g_wonderUpgradeObjectCount - 1),
                             &storage);
    void* element = object;
    TestPushBack(g_wonderUpgradeDb + 0x30, &element);
    return object;
}

void* WonderStandInVectorAt(int index) {
    auto** begin = *reinterpret_cast<void***>(g_wonderDb + 0x30);
    auto** end = *reinterpret_cast<void***>(g_wonderDb + 0x38);
    if (begin == nullptr || end == nullptr || index < 0 || begin + index >= end) return nullptr;
    return begin[index];
}

int WonderStandInVectorCount() {
    auto** begin = *reinterpret_cast<void***>(g_wonderDb + 0x30);
    auto** end = *reinterpret_cast<void***>(g_wonderDb + 0x38);
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    return static_cast<int>(end - begin);
}

void* WonderUpgradeStandInVectorAt(int index) {
    auto** begin = *reinterpret_cast<void***>(g_wonderUpgradeDb + 0x30);
    auto** end = *reinterpret_cast<void***>(g_wonderUpgradeDb + 0x38);
    if (begin == nullptr || end == nullptr || index < 0 || begin + index >= end) return nullptr;
    return begin[index];
}

int WonderUpgradeStandInVectorCount() {
    auto** begin = *reinterpret_cast<void***>(g_wonderUpgradeDb + 0x30);
    auto** end = *reinterpret_cast<void***>(g_wonderUpgradeDb + 0x38);
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    return static_cast<int>(end - begin);
}

// The flags/upgrade-ref collection append helpers (FUN_140C09450 id 21734, FUN_14026F4F0 id
// 5289): grow a 0x18 collection header {vtable, data +8, cap +0x10, count +0x14}, write the
// value into every slot from the old count up to param_2-1, and set count = param_2.
void* __cdecl StandInTokenListAppend(void* collection, unsigned int target, const void* value) {
    if (collection == nullptr || value == nullptr) return nullptr;
    auto* bytes = static_cast<unsigned char*>(collection);
    unsigned char* data = nullptr;
    std::uint32_t cap = 0;
    std::uint32_t count = 0;
    std::memcpy(&data, bytes + 0x8, sizeof(data));
    std::memcpy(&cap, bytes + 0x10, sizeof(cap));
    std::memcpy(&count, bytes + 0x14, sizeof(count));
    if (cap < target) {
        const std::uint32_t nextCap = cap * 2 < target ? target : cap * 2;
        auto* grown = static_cast<unsigned char*>(std::calloc(nextCap, 4));
        if (grown == nullptr) return nullptr;
        if (data != nullptr && count > 0) std::memcpy(grown, data, count * 4);
        std::free(data);
        data = grown;
        cap = nextCap;
        std::memcpy(bytes + 0x8, &data, sizeof(data));
        std::memcpy(bytes + 0x10, &cap, sizeof(cap));
    }
    const std::uint32_t* cell = static_cast<const std::uint32_t*>(value);
    for (std::uint32_t slot = count; slot < target; ++slot)
        std::memcpy(data + slot * 4, cell, 4);
    std::memcpy(bytes + 0x14, &target, sizeof(target));
    return collection;
}

void* __cdecl StandInUpgradeRefAppend(void* collection, unsigned int target, const void* value) {
    if (collection == nullptr || value == nullptr) return nullptr;
    auto* bytes = static_cast<unsigned char*>(collection);
    unsigned char* data = nullptr;
    std::uint32_t cap = 0;
    std::uint32_t count = 0;
    std::memcpy(&data, bytes + 0x8, sizeof(data));
    std::memcpy(&cap, bytes + 0x10, sizeof(cap));
    std::memcpy(&count, bytes + 0x14, sizeof(count));
    if (cap < target) {
        const std::uint32_t nextCap = cap * 2 < target ? target : cap * 2;
        auto* grown = static_cast<unsigned char*>(std::calloc(nextCap, 8));
        if (grown == nullptr) return nullptr;
        if (data != nullptr && count > 0) std::memcpy(grown, data, count * 8);
        std::free(data);
        data = grown;
        cap = nextCap;
        std::memcpy(bytes + 0x8, &data, sizeof(data));
        std::memcpy(bytes + 0x10, &cap, sizeof(cap));
    }
    const void* const* cell = static_cast<const void* const*>(value);
    for (std::uint32_t slot = count; slot < target; ++slot)
        std::memcpy(data + slot * 8, cell, 8);
    std::memcpy(bytes + 0x14, &target, sizeof(target));
    return collection;
}

// --- trait content-kind stand-ins ---------------------------------------------------------
// The trait registry is the 0x258-byte object (0x140AA9690#L12-L94): name hash count at +0,
// 0x1ff bucket count at +4, bucket table at +8, the 18 category vectors at +0x10..+0x1a8 and 19
// cached trait pointers at +0x1c0..+0x250. The object is 0xfb0 bytes (0x140AA4300); its script
// name is the std::string at +0x368 and the ordinal the u32 at +0xe8c. The harness models the
// slots the content applier, finder, fan-out, finaliser and tests read.
constexpr std::size_t kTraitStandInSize = 0xfb0;
constexpr std::size_t kTraitStandInObjectCount = 24;
constexpr std::size_t kTraitStandInDbSize = 0x258;
constexpr std::size_t kTraitStandInNameOffset = 0x368;
constexpr std::size_t kTraitStandInOrdinalOffset = 0xe8c;
alignas(16) unsigned char g_traitDatabase[kTraitStandInDbSize];
alignas(16) unsigned char g_traitObjectPool[kTraitStandInObjectCount][kTraitStandInSize];
void* g_traitDatabaseSlot = nullptr;
std::size_t g_traitObjectPoolUsed = 0;
void* g_traitBuckets[0x1ff];
alignas(16) unsigned char g_traitClauseBlockClass[0x60];
int g_traitHashInsertCalls = 0;
void* g_traitHashInsertLastHash = nullptr;
void* g_traitHashInsertLastObject = nullptr;
int g_traitFinaliseCalls = 0;
std::vector<std::string> g_traitFinaliseNames;
std::vector<std::string> g_traitFinaliseOpposites;

std::uint32_t TraitStandInHashOf(const char* name) {
    std::uint32_t sum = 0;
    if (name != nullptr) {
        for (const unsigned char* cursor = reinterpret_cast<const unsigned char*>(name);
             *cursor != 0; ++cursor) {
            sum = static_cast<std::uint32_t>((sum + *cursor) * 0x3d);
        }
    }
    return sum;
}

void InsertTraitHashNode(void* database, void* object) {
    if (database == nullptr || object == nullptr) return;
    auto* bytes = static_cast<unsigned char*>(database);
    std::uint32_t bucketCount = 0;
    std::memcpy(&bucketCount, bytes + 4, sizeof(bucketCount));
    void** buckets = nullptr;
    std::memcpy(&buckets, bytes + 8, sizeof(buckets));
    if (bucketCount == 0 || buckets == nullptr) return;
    const char* name = MsStringText(static_cast<unsigned char*>(object) + kTraitStandInNameOffset);
    auto* node = static_cast<void**>(::operator new(2 * sizeof(void*)));
    node[0] = object;
    node[1] = buckets[TraitStandInHashOf(name) % bucketCount];
    buckets[TraitStandInHashOf(name) % bucketCount] = node;
    std::uint32_t count = 0;
    std::memcpy(&count, bytes, sizeof(count));
    ++count;
    std::memcpy(bytes, &count, sizeof(count));
}

void InitTraitStandInObject(void* object, const char* name, unsigned int ordinal) {
    std::memset(object, 0, kTraitStandInSize);
    auto* bytes = static_cast<unsigned char*>(object);
    const std::size_t stringOffsets[] = {0x348, 0x368, 0x398, 0x420, 0x440, 0x460, 0x480,
                                         0x4a0, 0x4c0, 0x4e0, 0x500, 0x520, 0x540, 0x560,
                                         0x580, 0x5a0, 0xe68};
    for (std::size_t offset : stringOffsets) {
        const std::size_t capacity = 15;
        std::memcpy(bytes + offset + 0x18, &capacity, sizeof(capacity));
    }
    WriteStandInStringAt(object, kTraitStandInNameOffset, name != nullptr ? name : "");
    std::memcpy(bytes + kTraitStandInOrdinalOffset, &ordinal, sizeof(ordinal));
    bytes[0x391] = 1;  // the stat modifier block has no value (0x14086D300#L6-L10)
    const std::int32_t combat = 5;
    std::memcpy(bytes + 0xe00, &combat, sizeof(combat));
    bytes[0xeec] = 1;  // customizer
    bytes[0xf2e] = 1;  // can_hold_titles
    if (std::strcmp(name, "lunatic") == 0) bytes[0xf0e] = 1;
    if (std::strcmp(name, "decadent") == 0) bytes[0xf19] = 1;
    if (std::strcmp(name, "reincarnation") == 0) bytes[0xf2c] = 1;
    void* clauseWord = g_traitClauseBlockClass;
    std::memcpy(bytes + 0xf38, &clauseWord, sizeof(clauseWord));
    const std::uint32_t stamp = 0x18e;
    std::memcpy(bytes + 0xf38 + 0x08, &stamp, sizeof(stamp));
}

void* CreateTraitStandInObject(const char* name, unsigned int ordinal) {
    if (g_traitObjectPoolUsed >= kTraitStandInObjectCount) return nullptr;
    void* object = g_traitObjectPool[g_traitObjectPoolUsed++];
    InitTraitStandInObject(object, name, ordinal);
    return object;
}

void* TraitStandInSlot() {
    if (g_traitDatabaseSlot == nullptr) g_traitDatabaseSlot = g_traitDatabase;
    return &g_traitDatabaseSlot;
}

void* TraitStandInDatabase() { return g_traitDatabase; }

void ResetTraitStandIn() {
    std::memset(g_traitDatabase, 0, sizeof(g_traitDatabase));
    std::memset(g_traitObjectPool, 0, sizeof(g_traitObjectPool));
    std::memset(g_traitBuckets, 0, sizeof(g_traitBuckets));
    std::memset(g_traitClauseBlockClass, 0, sizeof(g_traitClauseBlockClass));
    g_traitObjectPoolUsed = 0;
    g_traitHashInsertCalls = 0;
    g_traitHashInsertLastHash = nullptr;
    g_traitHashInsertLastObject = nullptr;
    g_traitFinaliseCalls = 0;
    g_traitFinaliseNames.clear();
    g_traitFinaliseOpposites.clear();
    std::uint32_t bucketCount = 0x1ff;
    std::memcpy(g_traitDatabase + 4, &bucketCount, sizeof(bucketCount));
    void** buckets = g_traitBuckets;
    std::memcpy(g_traitDatabase + 8, &buckets, sizeof(buckets));
    g_traitDatabaseSlot = g_traitDatabase;
    // The loader seeds the `none` sentinel at vector index 0 with ordinal 0 (0x140AAA0C0#L84-L107).
    void* sentinel = CreateTraitStandInObject("", 0);
    if (sentinel != nullptr) TestPushBack(g_traitDatabase + 0x10, &sentinel);
}

void* SeedTraitStandIn(const char* name, unsigned int ordinal) {
    void* object = CreateTraitStandInObject(name, ordinal);
    if (object == nullptr) return nullptr;
    TestPushBack(g_traitDatabase + 0x10, &object);
    InsertTraitHashNode(g_traitDatabase, object);
    return object;
}

void* __cdecl StandInTraitCtor(void* self, void* text, unsigned int ordinal) {
    if (self == nullptr) return nullptr;
    const char* name = text != nullptr ? MsStringText(text) : "";
    InitTraitStandInObject(self, name, ordinal);
    return self;
}

void* __cdecl StandInTraitHashInsert(void* hashHeader, void* object) {
    ++g_traitHashInsertCalls;
    g_traitHashInsertLastHash = hashHeader;
    g_traitHashInsertLastObject = object;
    InsertTraitHashNode(hashHeader, object);
    return object;
}

void* __cdecl StandInTraitFind(void* database, void* nameString) {
    if (database == nullptr || nameString == nullptr) return nullptr;
    auto* bytes = static_cast<unsigned char*>(database);
    std::uint32_t bucketCount = 0;
    std::memcpy(&bucketCount, bytes + 4, sizeof(bucketCount));
    void** buckets = nullptr;
    std::memcpy(&buckets, bytes + 8, sizeof(buckets));
    if (bucketCount == 0 || buckets == nullptr) return nullptr;
    const char* name = MsStringText(nameString);
    auto* node = static_cast<void**>(buckets[TraitStandInHashOf(name) % bucketCount]);
    while (node != nullptr) {
        void* object = node[0];
        if (object != nullptr &&
            std::strcmp(MsStringText(static_cast<unsigned char*>(object) +
                                     kTraitStandInNameOffset),
                        name) == 0)
            return object;
        node = static_cast<void**>(node[1]);
    }
    return nullptr;
}

void* FindTraitStandIn(const char* name) {
    if (name == nullptr) return nullptr;
    std::string key(name);
    return StandInTraitFind(g_traitDatabase, &key);
}

// The loader's object finaliser (0x140AA7550): records the trait, walks and frees the 0x38-byte
// opposites list, and adds the computed cost to +0xee8 when +0xee4 is clear (the non-idempotent
// side effect the caller must never run twice).
void __cdecl StandInTraitFinaliser(void* object) {
    ++g_traitFinaliseCalls;
    if (object == nullptr) return;
    auto* bytes = static_cast<unsigned char*>(object);
    const std::string traitName = MsStringText(bytes + kTraitStandInNameOffset);
    g_traitFinaliseNames.push_back(traitName);
    void* node = nullptr;
    std::memcpy(&node, bytes + 0xe08, sizeof(node));
    while (node != nullptr) {
        auto* nodeBytes = static_cast<unsigned char*>(node);
        g_traitFinaliseOpposites.push_back(traitName + ":" + MsStringText(nodeBytes));
        void* next = nullptr;
        std::memcpy(&next, nodeBytes + 0x28, sizeof(next));
        ::operator delete(node);
        node = next;
    }
    void* empty = nullptr;
    std::int32_t zero = 0;
    std::memcpy(bytes + 0xe08, &empty, sizeof(empty));
    std::memcpy(bytes + 0xe10, &empty, sizeof(empty));
    std::memcpy(bytes + 0xe18, &zero, sizeof(zero));
    if (bytes[0xee4] == 0) {
        std::int32_t cost = 0;
        std::memcpy(&cost, bytes + 0xee8, sizeof(cost));
        cost += 100;
        std::memcpy(bytes + 0xee8, &cost, sizeof(cost));
    }
}

void* TraitStandInVectorAt(std::size_t vectorOffset, int index) {
    auto** begin = *reinterpret_cast<void***>(g_traitDatabase + vectorOffset);
    auto** end = *reinterpret_cast<void***>(g_traitDatabase + vectorOffset + 8);
    if (begin == nullptr || end == nullptr || index < 0 || begin + index >= end) return nullptr;
    return begin[index];
}

int TraitStandInVectorCount(std::size_t vectorOffset) {
    auto** begin = *reinterpret_cast<void***>(g_traitDatabase + vectorOffset);
    auto** end = *reinterpret_cast<void***>(g_traitDatabase + vectorOffset + 8);
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    return static_cast<int>(end - begin);
}

// The two stores the give path's Execute makes (0x1401E9FF0#L148-L149 and #L182): the ordinal
// indexes the record's byte array and the byte becomes 1. The held-titles vector push is not
// modelled, because has_minor_title reads only the byte.
void __cdecl StandInGiveMinorTitle(void* character, void* definition, int mode, int flag) {
    (void)mode;
    (void)flag;
    if (character == nullptr || definition == nullptr) return;
    void* record = nullptr;
    std::memcpy(&record, static_cast<unsigned char*>(character) + 0x28, sizeof(record));
    if (record == nullptr) return;
    unsigned char* array = nullptr;
    std::memcpy(&array, static_cast<unsigned char*>(record) + 0xd0, sizeof(array));
    unsigned short ordinal = 0;
    std::memcpy(&ordinal, static_cast<unsigned char*>(definition) + kMinorTitleOrdinalOffset,
                sizeof(ordinal));
    if (array != nullptr) array[ordinal] = 1;
    ++g_giveMinorTitleCalls;
}

// The revoke writer (0x1401EAAB0): the same ordinal byte cleared to 0.
void __cdecl StandInRevokeMinorTitle(void* character, void* definition, int kind) {
    (void)kind;
    if (character == nullptr || definition == nullptr) return;
    void* record = nullptr;
    std::memcpy(&record, static_cast<unsigned char*>(character) + 0x28, sizeof(record));
    if (record == nullptr) return;
    unsigned char* array = nullptr;
    std::memcpy(&array, static_cast<unsigned char*>(record) + 0xd0, sizeof(array));
    unsigned short ordinal = 0;
    std::memcpy(&ordinal, static_cast<unsigned char*>(definition) + kMinorTitleOrdinalOffset,
                sizeof(ordinal));
    if (array != nullptr) array[ordinal] = 0;
}

// The opinion-modifier manager: the 0x290 lazy singleton behind DAT_141667390, with the name
// hash and vector at +0x240. Only the slots the kind reads are modelled: count +0x240, 0x1ff
// buckets +0x244/+0x248, vector +0x250/+0x258/+0x260, and each object's name at +0x10, loader
// ordinal at +0x50 and opinion at +0x54 (0x1408B1C90#L86-L97, 0x1408B0CB0#L20/#L43/#L53,
// 0x1408B1130#L31-L33).
constexpr std::size_t kOpinionManagerSize = 0x290;
constexpr std::size_t kOpinionHashOffset = 0x240;
constexpr int kOpinionBucketCount = 0x1ff;
constexpr std::size_t kOpinionNameOffset = 0x10;
constexpr std::size_t kOpinionOrdinalOffset = 0x50;
constexpr std::size_t kOpinionValueOffset = 0x54;
// The religion-modifier registry is the same 0x290 manager's second hash+vector at +0x268:
// count +0x268, 0x1ff buckets +0x26c/+0x270, vector +0x278/+0x280/+0x288.
constexpr std::size_t kReligionHashOffset = 0x268;

alignas(16) unsigned char g_opinionManager[kOpinionManagerSize];
alignas(16) unsigned char
    g_opinionObjects[kStandInOpinionModifierCount][kStandInOpinionModifierSize];
void* g_opinionBuckets[kOpinionBucketCount];
struct OpinionNode {
    void* object;
    OpinionNode* next;
};
OpinionNode g_opinionNodes[kStandInOpinionModifierCount];
int g_opinionNodeCount = 0;
std::size_t g_opinionObjectCount = 0;
void* g_opinionManagerSlot = nullptr;
int g_opinionInserts = 0;
alignas(16) unsigned char
    g_religionModifierObjects[kStandInOpinionModifierCount][kStandInOpinionModifierSize];
void* g_religionModifierBuckets[kOpinionBucketCount];
OpinionNode g_religionModifierNodes[kStandInOpinionModifierCount];
int g_religionModifierNodeCount = 0;
std::size_t g_religionModifierObjectCount = 0;
int g_religionModifierInserts = 0;

std::uint32_t OpinionNameHash(const char* text) {
    std::uint32_t hash = 0;
    for (const char* cursor = text; cursor != nullptr && *cursor != '\0'; ++cursor)
        hash = (static_cast<std::uint32_t>(static_cast<unsigned char>(*cursor)) + hash) * 0x3du;
    return hash;
}

// The std::string at +0x10 of an object, as MSVC lays it out: data inline up to 15 bytes, size at
// +0x20, capacity at +0x28.
const char* OpinionObjectName(const void* object) {
    const auto* bytes = static_cast<const unsigned char*>(object);
    std::uint64_t capacity = 0;
    std::memcpy(&capacity, bytes + 0x28, sizeof(capacity));
    if (capacity < 16) return reinterpret_cast<const char*>(bytes + 0x10);
    const char* data = nullptr;
    std::memcpy(&data, bytes + 0x10, sizeof(data));
    return data;
}

bool OpinionNameMatches(const void* object, const char* text) {
    if (object == nullptr || text == nullptr) return false;
    const char* name = OpinionObjectName(object);
    if (name == nullptr) return false;
    std::uint64_t length = 0;
    std::memcpy(&length, static_cast<const unsigned char*>(object) + 0x20, sizeof(length));
    return std::strlen(text) == length &&
           std::memcmp(name, text, static_cast<std::size_t>(length)) == 0;
}

void* OpinionModifierStandInSlot() {
    if (g_opinionManagerSlot == nullptr) g_opinionManagerSlot = g_opinionManager;
    return &g_opinionManagerSlot;
}

void ResetOpinionModifierStandIn() {
    std::memset(g_opinionManager, 0, sizeof(g_opinionManager));
    std::memset(g_opinionObjects, 0, sizeof(g_opinionObjects));
    std::memset(g_opinionBuckets, 0, sizeof(g_opinionBuckets));
    std::memset(g_opinionNodes, 0, sizeof(g_opinionNodes));
    g_opinionNodeCount = 0;
    g_opinionObjectCount = 0;
    g_opinionInserts = 0;
    const int buckets = kOpinionBucketCount;
    std::memcpy(g_opinionManager + kOpinionHashOffset + 4, &buckets, sizeof(buckets));
    void* bucketArray = g_opinionBuckets;
    std::memcpy(g_opinionManager + kOpinionHashOffset + 8, &bucketArray, sizeof(bucketArray));
}

// The real insert (FUN_1401AC860) hashes the name at +0x10 and prepends a node to the bucket.
// The same helper serves the opinion registry (+0x240) and the religion-modifier registry
// (+0x268); the registry pointer it receives is the hash header itself.
void* __cdecl StandInOpinionModifierInsert(void* registry, void* object) {
    if (registry == nullptr || object == nullptr) return nullptr;
    const bool religion = registry == g_opinionManager + kReligionHashOffset;
    if (religion)
        ++g_religionModifierInserts;
    else
        ++g_opinionInserts;
    auto* bytes = static_cast<unsigned char*>(registry);
    int bucketCount = 0;
    void** buckets = nullptr;
    std::memcpy(&bucketCount, bytes + 4, sizeof(bucketCount));
    std::memcpy(&buckets, bytes + 8, sizeof(buckets));
    if (buckets == nullptr || bucketCount <= 0) return object;
    const char* name = OpinionObjectName(object);
    const std::size_t index =
        static_cast<std::size_t>(OpinionNameHash(name) % static_cast<std::uint32_t>(bucketCount));
    OpinionNode* node = nullptr;
    if (religion) {
        if (g_religionModifierNodeCount < kStandInOpinionModifierCount)
            node = &g_religionModifierNodes[g_religionModifierNodeCount++];
    } else {
        if (g_opinionNodeCount < kStandInOpinionModifierCount)
            node = &g_opinionNodes[g_opinionNodeCount++];
    }
    if (node == nullptr) return object;
    node->object = object;
    node->next = static_cast<OpinionNode*>(buckets[index]);
    buckets[index] = node;
    return object;
}

// The real finder (FUN_1401AC900, id 4374) walks the same bucket and compares the name at +0x10.
void* __cdecl StandInOpinionModifierFind(void* hash, const void* name) {
    if (hash == nullptr || name == nullptr) return nullptr;
    auto* bytes = static_cast<unsigned char*>(hash);
    int bucketCount = 0;
    void** buckets = nullptr;
    std::memcpy(&bucketCount, bytes + 4, sizeof(bucketCount));
    std::memcpy(&buckets, bytes + 8, sizeof(buckets));
    if (buckets == nullptr || bucketCount <= 0) return nullptr;
    const std::size_t index = static_cast<std::size_t>(
        OpinionNameHash(MsStringText(name)) % static_cast<std::uint32_t>(bucketCount));
    auto* node = static_cast<OpinionNode*>(buckets[index]);
    while (node != nullptr) {
        if (OpinionNameMatches(node->object, MsStringText(name))) return node->object;
        node = node->next;
    }
    return nullptr;
}

// The real ctor (0x1408B0CB0) assigns the name std::string at +0x10 and stores the third argument,
// the loader's running index, at +0x50; the opinion at +0x54 starts 0 (#L54), months at +0x58
// starts -1 (#L50) and the dword at +0x6c is 0x100, so stacking at +0x6d starts 1 (#L51).
void* __cdecl StandInOpinionModifierCtor(void* self, void* text, unsigned int ordinal) {
    if (self == nullptr) return nullptr;
    std::memset(self, 0, kStandInOpinionModifierSize);
    if (text != nullptr)
        std::memcpy(static_cast<unsigned char*>(self) + kOpinionNameOffset, text, 0x20);
    std::memcpy(static_cast<unsigned char*>(self) + kOpinionOrdinalOffset, &ordinal,
                sizeof(ordinal));
    const int months = -1;
    std::memcpy(static_cast<unsigned char*>(self) + 0x58, &months, sizeof(months));
    static_cast<unsigned char*>(self)[0x6d] = 1;
    return self;
}

void* SeedOpinionModifierStandIn(const char* name, unsigned int ordinal, int opinion) {
    if (name == nullptr || g_opinionObjectCount >= kStandInOpinionModifierCount) return nullptr;
    auto* object = g_opinionObjects[g_opinionObjectCount++];
    std::memset(object, 0, kStandInOpinionModifierSize);
    std::memset(object + kOpinionNameOffset, 0, 0x20);
    const std::size_t length = std::strlen(name);
    std::memcpy(object + kOpinionNameOffset, name, length);
    const std::uint64_t size = length;
    const std::uint64_t capacity = 15;
    std::memcpy(object + kOpinionNameOffset + 0x10, &size, sizeof(size));
    std::memcpy(object + kOpinionNameOffset + 0x18, &capacity, sizeof(capacity));
    std::memcpy(object + kOpinionOrdinalOffset, &ordinal, sizeof(ordinal));
    std::memcpy(object + kOpinionValueOffset, &opinion, sizeof(opinion));
    void* element = object;
    TestPushBack(g_opinionManager + kOpinionHashOffset + 0x10, &element);
    StandInOpinionModifierInsert(g_opinionManager + kOpinionHashOffset, object);
    return object;
}

void* FindOpinionModifierStandIn(const char* name) {
    if (name == nullptr) return nullptr;
    std::string key(name);
    return StandInOpinionModifierFind(g_opinionManager + kOpinionHashOffset, &key);
}

int OpinionModifierStandInInserts() { return g_opinionInserts; }

// The religion-modifier registry at the same manager's +0x268. The object is the same 0x70-byte
// class: name std::string at +0x10, running ordinal at +0x50, authority/opinion at +0x54 and
// months at +0x58 (0x1408B35E0#L333, 0x1408B0CB0#L43-L53, 0x1408B1130#L21/L27/L32).
void ResetReligionModifierStandIn() {
    std::memset(g_opinionManager + kReligionHashOffset, 0,
                sizeof(g_opinionManager) - kReligionHashOffset);
    std::memset(g_religionModifierObjects, 0, sizeof(g_religionModifierObjects));
    std::memset(g_religionModifierBuckets, 0, sizeof(g_religionModifierBuckets));
    std::memset(g_religionModifierNodes, 0, sizeof(g_religionModifierNodes));
    g_religionModifierNodeCount = 0;
    g_religionModifierObjectCount = 0;
    g_religionModifierInserts = 0;
    const int buckets = kOpinionBucketCount;
    std::memcpy(g_opinionManager + kReligionHashOffset + 4, &buckets, sizeof(buckets));
    void* bucketArray = g_religionModifierBuckets;
    std::memcpy(g_opinionManager + kReligionHashOffset + 8, &bucketArray, sizeof(bucketArray));
}

void* SeedReligionModifierStandIn(const char* name, unsigned int ordinal, int opinion) {
    if (name == nullptr ||
        g_religionModifierObjectCount >= kStandInOpinionModifierCount)
        return nullptr;
    auto* object = g_religionModifierObjects[g_religionModifierObjectCount++];
    std::memset(object, 0, kStandInOpinionModifierSize);
    std::memset(object + kOpinionNameOffset, 0, 0x20);
    const std::size_t length = std::strlen(name);
    std::memcpy(object + kOpinionNameOffset, name, length);
    const std::uint64_t size = length;
    const std::uint64_t capacity = 15;
    std::memcpy(object + kOpinionNameOffset + 0x10, &size, sizeof(size));
    std::memcpy(object + kOpinionNameOffset + 0x18, &capacity, sizeof(capacity));
    std::memcpy(object + kOpinionOrdinalOffset, &ordinal, sizeof(ordinal));
    std::memcpy(object + kOpinionValueOffset, &opinion, sizeof(opinion));
    void* element = object;
    TestPushBack(g_opinionManager + kReligionHashOffset + 0x10, &element);
    StandInOpinionModifierInsert(g_opinionManager + kReligionHashOffset, object);
    return object;
}

void* FindReligionModifierStandIn(const char* name) {
    if (name == nullptr) return nullptr;
    std::string key(name);
    return StandInOpinionModifierFind(g_opinionManager + kReligionHashOffset, &key);
}

int ReligionModifierStandInInserts() { return g_religionModifierInserts; }

// The nickname DB on DAT_141667350: a 0x38-byte object of its own shape - 0x18e stamp at +0x08,
// the definition vector at +0x10, and the name hash at +0x28 (count +0x28, 0x1ff buckets +0x2c,
// bucket array +0x30). The hash is 0x28 bytes in, which is why this kind's registry.count is 0x28
// while the insert still takes a hash header (0x140876820#L14-L27, 0x140876A10#L381-L388).
constexpr std::size_t kNicknameDbSize = 0x38;
constexpr std::size_t kNicknameNameOffset = 0x10;
constexpr std::size_t kNicknameFlagOffset = 0x50;
constexpr std::size_t kNicknameFactorOffset = 0x140;
constexpr int kNicknameBucketCount = 0x1ff;
constexpr int kStandInNicknameCount = 8;
constexpr std::size_t kStandInNicknameSize = 0x148;

alignas(16) unsigned char g_nicknameDb[kNicknameDbSize];
alignas(16) unsigned char g_nicknameObjects[kStandInNicknameCount][kStandInNicknameSize];
void* g_nicknameBuckets[kNicknameBucketCount];
int g_nicknameObjectCount = 0;
void* g_nicknameDbSlot = nullptr;
int g_nicknameCtorCalls = 0;
// The names are up to 15 bytes inline in the object; the harness's are longer ("nick_the_cuckoo"
// is 16), so the stand-in keeps its own arena for the out-of-line case.
alignas(16) char g_nicknameNameArena[0x100];
std::size_t g_nicknameNameUsed = 0;

void* NicknameDbSlot() { return &g_nicknameDbSlot; }
int NicknameCtorCalls() { return g_nicknameCtorCalls; }
std::size_t NicknameVectorCount() {
    void** begin = nullptr;
    void** end = nullptr;
    std::memcpy(&begin, g_nicknameDb + 0x10, sizeof(begin));
    std::memcpy(&end, g_nicknameDb + 0x18, sizeof(end));
    if (begin == nullptr || end == nullptr) return 0;
    return static_cast<std::size_t>(end - begin);
}

void ResetNicknameStandIn() {
    std::memset(g_nicknameDb, 0, sizeof(g_nicknameDb));
    std::memset(g_nicknameObjects, 0, sizeof(g_nicknameObjects));
    std::memset(g_nicknameBuckets, 0, sizeof(g_nicknameBuckets));
    std::memset(g_nicknameNameArena, 0, sizeof(g_nicknameNameArena));
    g_nicknameObjectCount = 0;
    g_nicknameCtorCalls = 0;
    g_nicknameNameUsed = 0;
    g_nicknameDbSlot = g_nicknameDb;
    const int buckets = kNicknameBucketCount;
    std::memcpy(g_nicknameDb + 0x2c, &buckets, sizeof(buckets));
    void* bucketArray = g_nicknameBuckets;
    std::memcpy(g_nicknameDb + 0x30, &bucketArray, sizeof(bucketArray));
}

// The name std::string at +0x10 in MSVC's layout: inline up to 15 bytes, otherwise a pointer with
// the size at +0x20 and the capacity at +0x28.
void SetNicknameName(void* object, const char* name) {
    auto* bytes = static_cast<unsigned char*>(object);
    const std::size_t length = std::strlen(name);
    std::uint64_t size = length;
    std::uint64_t capacity = 15;
    if (length < 16) {
        std::memcpy(bytes + kNicknameNameOffset, name, length);
    } else {
        char* copy = g_nicknameNameArena + g_nicknameNameUsed;
        g_nicknameNameUsed += ((length + 16) / 16) * 16;
        std::memcpy(copy, name, length);
        void* pointer = copy;
        std::memcpy(bytes + kNicknameNameOffset, &pointer, sizeof(pointer));
        capacity = length;
    }
    std::memcpy(bytes + kNicknameNameOffset + 0x10, &size, sizeof(size));
    std::memcpy(bytes + kNicknameNameOffset + 0x18, &capacity, sizeof(capacity));
}

// 0x140875F70: the 0x148-byte definition, the 0x18e stamp at +0x08, the name at +0x10, the
// no-chance flag at +0x50 (1 from the ctor, cleared when `chance` is parsed at 0x140876150#L10-L12),
// is_prefix clear at +0x51 and the factor 1 at +0x140 (#L38).
void* __cdecl StandInNicknameCtor(void* self, const void* text) {
    if (self == nullptr) return nullptr;
    ++g_nicknameCtorCalls;
    std::memset(self, 0, kStandInNicknameSize);
    auto* bytes = static_cast<unsigned char*>(self);
    const std::uint32_t stamp = 0x18e;
    std::memcpy(bytes + 0x08, &stamp, sizeof(stamp));
    const char* name = text != nullptr ? MsStringText(text) : "";
    SetNicknameName(self, name);
    bytes[kNicknameFlagOffset] = 1;
    const std::uint32_t factor = 1;
    std::memcpy(bytes + kNicknameFactorOffset, &factor, sizeof(factor));
    return self;
}

// A definition the registry already holds, built the way the loader builds one: the name at +0x10,
// pushed into the vector at +0x10 and hashed into the buckets at +0x28 (0x140876A10#L381-L388).
void* SeedNicknameStandIn(const char* name) {
    if (name == nullptr || g_nicknameObjectCount >= kStandInNicknameCount) return nullptr;
    auto* object = g_nicknameObjects[g_nicknameObjectCount++];
    auto* bytes = static_cast<unsigned char*>(object);
    std::memset(object, 0, kStandInNicknameSize);
    const std::uint32_t stamp = 0x18e;
    std::memcpy(bytes + 0x08, &stamp, sizeof(stamp));
    SetNicknameName(object, name);
    bytes[kNicknameFlagOffset] = 1;
    void* element = object;
    TestPushBack(g_nicknameDb + 0x10, &element);
    StandInOpinionModifierInsert(g_nicknameDb + 0x28, object);
    return object;
}

// The event-modifier manager behind DAT_1417726D8 (0xc78 bytes, 0x140870E00): the name hash and
// vector at +0, and the 0x420 definition entry the loader builds (0x1408700E0). Only the slots
// this harness reads are modelled: the name at +0x368, the icon at +0x340, and the shared block
// at +0 (slots at +0x28+4*slot, has-value +0x391).
constexpr std::size_t kEventModifierManagerSize = 0xc78;
constexpr std::size_t kEventModifierNameOffset = 0x368;
constexpr std::size_t kEventModifierIconOffset = 0x340;
constexpr std::size_t kEventModifierBlockOffset = 0x28;
constexpr std::size_t kEventModifierValueOffset = 0x391;
constexpr std::size_t kEventModifierSlotCount = 191;
constexpr int kEventModifierBucketCount = 0x1ff;

alignas(16) unsigned char g_eventModifierManager[kEventModifierManagerSize];
alignas(16) unsigned char g_eventModifierObjects[kStandInEventModifierObjectCount]
                                              [kStandInEventModifierObjectSize];
void* g_eventModifierBuckets[kEventModifierBucketCount];
struct EventModifierNode {
    void* object;
    EventModifierNode* next;
};
EventModifierNode g_eventModifierNodes[kStandInEventModifierObjectCount];
int g_eventModifierNodeCount = 0;
std::size_t g_eventModifierObjectCount = 0;
void* g_eventModifierManagerSlot = nullptr;
int g_eventModifierInserts = 0;

// The std::string at +0x368 of a definition: data inline up to 15 bytes, size at +0x378,
// capacity at +0x380.
const char* EventModifierObjectName(const void* object) {
    const auto* bytes = static_cast<const unsigned char*>(object);
    std::uint64_t capacity = 0;
    std::memcpy(&capacity, bytes + 0x380, sizeof(capacity));
    if (capacity < 16) return reinterpret_cast<const char*>(bytes + kEventModifierNameOffset);
    const char* data = nullptr;
    std::memcpy(&data, bytes + kEventModifierNameOffset, sizeof(data));
    return data;
}

bool EventModifierNameMatches(const void* object, const char* text) {
    if (object == nullptr || text == nullptr) return false;
    const char* name = EventModifierObjectName(object);
    if (name == nullptr) return false;
    std::uint64_t length = 0;
    std::memcpy(&length, static_cast<const unsigned char*>(object) + 0x378, sizeof(length));
    return std::strlen(text) == length &&
           std::memcmp(name, text, static_cast<std::size_t>(length)) == 0;
}

void* EventModifierStandInSlot() {
    if (g_eventModifierManagerSlot == nullptr)
        g_eventModifierManagerSlot = g_eventModifierManager;
    return &g_eventModifierManagerSlot;
}

void ResetEventModifierStandIn() {
    std::memset(g_eventModifierManager, 0, sizeof(g_eventModifierManager));
    std::memset(g_eventModifierObjects, 0, sizeof(g_eventModifierObjects));
    std::memset(g_eventModifierBuckets, 0, sizeof(g_eventModifierBuckets));
    std::memset(g_eventModifierNodes, 0, sizeof(g_eventModifierNodes));
    g_eventModifierNodeCount = 0;
    g_eventModifierObjectCount = 0;
    g_eventModifierInserts = 0;
    const int buckets = kEventModifierBucketCount;
    std::memcpy(g_eventModifierManager + 4, &buckets, sizeof(buckets));
    void* bucketArray = g_eventModifierBuckets;
    std::memcpy(g_eventModifierManager + 8, &bucketArray, sizeof(bucketArray));
}

// The engine's in-place definition ctor (0x1408700E0): the block starts at +0 with the has-value
// byte 1 (0x14086CD20#L157), the icon starts -1 (#L59), and the name is the std::string at
// +0x368 (0x140870910#L58).
void* __cdecl StandInEventModifierDefinitionCtor(void* self, void* text, unsigned int ordinal) {
    (void)ordinal;
    if (self == nullptr) return nullptr;
    std::memset(self, 0, kStandInEventModifierObjectSize);
    if (text != nullptr)
        std::memcpy(static_cast<unsigned char*>(self) + kEventModifierNameOffset, text, 0x20);
    const std::int32_t icon = -1;
    std::memcpy(static_cast<unsigned char*>(self) + kEventModifierIconOffset, &icon,
                sizeof(icon));
    static_cast<unsigned char*>(self)[kEventModifierValueOffset] = 1;
    const std::int32_t cap = -1;
    std::memcpy(static_cast<unsigned char*>(self) + 0x418, &cap, sizeof(cap));
    return self;
}

// The real insert (0x140874C60): hash the name vtable+0x38 returns (+0x368) and prepend a node.
void* __cdecl StandInEventModifierDefinitionInsert(void* registry, void* object) {
    if (registry == nullptr || object == nullptr) return nullptr;
    ++g_eventModifierInserts;
    auto* bytes = static_cast<unsigned char*>(registry);
    int bucketCount = 0;
    void** buckets = nullptr;
    std::memcpy(&bucketCount, bytes + 4, sizeof(bucketCount));
    std::memcpy(&buckets, bytes + 8, sizeof(buckets));
    if (buckets == nullptr || bucketCount <= 0) return object;
    const std::size_t index = static_cast<std::size_t>(
        OpinionNameHash(EventModifierObjectName(object)) %
        static_cast<std::uint32_t>(bucketCount));
    EventModifierNode* node = nullptr;
    if (g_eventModifierNodeCount < kStandInEventModifierObjectCount)
        node = &g_eventModifierNodes[g_eventModifierNodeCount++];
    if (node == nullptr) return object;
    node->object = object;
    node->next = static_cast<EventModifierNode*>(buckets[index]);
    buckets[index] = node;
    return object;
}

void* FindEventModifierStandIn(const char* name) {
    if (name == nullptr) return nullptr;
    const std::size_t index = static_cast<std::size_t>(
        OpinionNameHash(name) % static_cast<std::uint32_t>(kEventModifierBucketCount));
    auto* node = static_cast<EventModifierNode*>(g_eventModifierBuckets[index]);
    while (node != nullptr) {
        if (EventModifierNameMatches(node->object, name)) return node->object;
        node = node->next;
    }
    return nullptr;
}

int EventModifierStandInInserts() { return g_eventModifierInserts; }


// --- succession_voting registry stand-in ------------------------------------------------------
// The token-keyed registry (0x28 bytes plus the 0x1ff-entry bucket array): vector at +0x00/+0x08/
// +0x10, hash count +0x18, bucket count +0x1c, bucket array pointer +0x20. The object ctor
// FUN_140a2dbe0 lays out the five slots; finder FUN_140a2e3a0 walks the buckets comparing the u32
// token id at object+0x10.
constexpr std::size_t kStandInVotingBucketCount = 0x1ff;
constexpr std::size_t kStandInVotingObjectCount = 16;
alignas(16) unsigned char g_successionVotingRegistry[0x40];
alignas(16) unsigned char g_successionVotingPool[kStandInVotingObjectCount][0x248];
int g_successionVotingPoolCount = 0;
void* g_successionVotingBuckets[kStandInVotingBucketCount];
void* g_successionVotingNodes[kStandInVotingBucketCount][2];
int g_successionVotingNodeCount = 0;
void* g_successionVotingCell = nullptr;
int g_successionVotingStanceDestroys = 0;
int g_successionVotingStanceCtors = 0;
std::uintptr_t g_successionVotingObjectVtable[8];
std::uintptr_t g_successionVotingBlockVtable[24];
std::uintptr_t g_successionVotingSelectionVtable[24];
std::uintptr_t g_successionVotingStanceVtable[24];
// A compiled scripted-trigger clause as the weighted-block parser pushes it into block+0x10: a
// shared clause (not a modifier entry) with its own child trigger, owned by the trigger definition.
std::uintptr_t g_successionVotingSharedVtable[24];
std::uintptr_t g_successionVotingSharedChildVtable[24];
alignas(16) unsigned char g_successionVotingSharedEntries[8][0x90];
alignas(16) unsigned char g_successionVotingSharedChildren[8][0x70];
int g_successionVotingSharedEntryCount = 0;
int g_successionVotingSharedChildCount = 0;
int g_successionVotingSharedClauseDestroys = 0;
int g_successionVotingSharedChildDestroys = 0;
// A compiled scripted-trigger child as the weighted-block parser pushes a scripted_score_value's
// top-level trigger children straight into block+0x38: owned by the score value, shared by every
// block that references it.
std::uintptr_t g_sharedBaseTriggerVtable[24];
alignas(16) unsigned char g_sharedBaseTriggerChildren[8][0x70];
int g_sharedBaseTriggerCount = 0;
int g_sharedBaseTriggerDestroys = 0;

unsigned char __cdecl StandInSuccessionVotingSharedDestroy(void* self, int) {
    ++g_successionVotingSharedClauseDestroys;
    void* reset = g_successionVotingObjectVtable;  // a marker no live vtable carries
    std::memcpy(self, &reset, sizeof(reset));
    return 0;
}

unsigned char __cdecl StandInSuccessionVotingSharedChildDestroy(void* self, int) {
    (void)self;
    ++g_successionVotingSharedChildDestroys;
    return 0;
}

unsigned char __cdecl StandInSharedBaseTriggerDestroy(void* self, int) {
    ++g_sharedBaseTriggerDestroys;
    void* reset = g_successionVotingObjectVtable;  // a marker no live vtable carries
    std::memcpy(self, &reset, sizeof(reset));
    return 0;
}

void ResetSharedScoreValueStandIn() {
    g_successionVotingSharedEntryCount = 0;
    g_successionVotingSharedChildCount = 0;
    g_successionVotingSharedClauseDestroys = 0;
    g_successionVotingSharedChildDestroys = 0;
    for (std::uintptr_t& slot : g_successionVotingSharedVtable)
        slot = reinterpret_cast<std::uintptr_t>(&StandInBool);
    g_successionVotingSharedVtable[0] =
        reinterpret_cast<std::uintptr_t>(&StandInSuccessionVotingSharedDestroy);
    g_successionVotingSharedVtable[6] =
        reinterpret_cast<std::uintptr_t>(&StandInEvaluateChildrenAnd);
    for (std::uintptr_t& slot : g_successionVotingSharedChildVtable)
        slot = reinterpret_cast<std::uintptr_t>(&StandInBool);
    g_successionVotingSharedChildVtable[0] =
        reinterpret_cast<std::uintptr_t>(&StandInSuccessionVotingSharedChildDestroy);
    g_sharedBaseTriggerCount = 0;
    g_sharedBaseTriggerDestroys = 0;
    for (std::uintptr_t& slot : g_sharedBaseTriggerVtable)
        slot = reinterpret_cast<std::uintptr_t>(&StandInBool);
    g_sharedBaseTriggerVtable[0] =
        reinterpret_cast<std::uintptr_t>(&StandInSharedBaseTriggerDestroy);
}

void ResetSuccessionVotingStandIn() {
    ResetSharedScoreValueStandIn();
    std::memset(g_successionVotingRegistry, 0, sizeof(g_successionVotingRegistry));
    std::memset(g_successionVotingPool, 0, sizeof(g_successionVotingPool));
    std::memset(g_successionVotingBuckets, 0, sizeof(g_successionVotingBuckets));
    std::memset(g_successionVotingNodes, 0, sizeof(g_successionVotingNodes));
    g_successionVotingPoolCount = 0;
    g_successionVotingNodeCount = 0;
    g_successionVotingStanceDestroys = 0;
    g_successionVotingStanceCtors = 0;
    g_successionVotingStanceVtable[0] =
        reinterpret_cast<std::uintptr_t>(&StandInSuccessionVotingStanceDestroy);
    auto* words = reinterpret_cast<std::uint32_t*>(g_successionVotingRegistry);
    words[0x18 / 4] = 0;                 // count
    words[0x1c / 4] = 0x1ff;             // bucket count
    void* buckets = g_successionVotingBuckets;
    std::memcpy(g_successionVotingRegistry + 0x20, &buckets, sizeof(buckets));
    g_successionVotingCell = g_successionVotingRegistry;
}

void* SuccessionVotingRegistry() { return g_successionVotingRegistry; }
void* SuccessionVotingCell() { return &g_successionVotingCell; }

void* __cdecl StandInSuccessionVotingCtor(void* self, unsigned int id) {
    if (self == nullptr) return nullptr;
    std::memset(self, 0, 0x248);
    auto* bytes = static_cast<unsigned char*>(self);
    void* objectVtable = g_successionVotingObjectVtable;
    std::memcpy(bytes, &objectVtable, sizeof(objectVtable));
    const std::uint32_t stamp = 0x18e;
    std::memcpy(bytes + 0x08, &stamp, sizeof(stamp));
    std::memcpy(bytes + 0x10, &id, sizeof(id));
    auto initBlock = [bytes](std::size_t offset, void* vtable) {
        void* word = vtable;
        std::memcpy(bytes + offset, &word, sizeof(word));
        const std::uint32_t blockStamp = 0x18e;
        std::memcpy(bytes + offset + 0x08, &blockStamp, sizeof(blockStamp));
        const std::int32_t factor = 1;
        std::memcpy(bytes + offset + 0x88, &factor, sizeof(factor));
        void* trigger = g_allowBlockVtable;
        std::memcpy(bytes + offset + 0x28, &trigger, sizeof(trigger));
        std::memcpy(bytes + offset + 0x30, &blockStamp, sizeof(blockStamp));
    };
    initBlock(0x18, g_successionVotingBlockVtable);
    initBlock(0xa8, g_successionVotingSelectionVtable);
    initBlock(0x140, g_successionVotingBlockVtable);
    const std::int32_t maxAmount = 0x7fffffff;
    std::memcpy(bytes + 0xa8 + 0x90, &maxAmount, sizeof(maxAmount));
    void* trigger = g_allowBlockVtable;
    std::memcpy(bytes + 0x1e8, &trigger, sizeof(trigger));
    std::memcpy(bytes + 0x1f0, &stamp, sizeof(stamp));
    return self;
}

void* __cdecl StandInSuccessionVotingStanceCtor(void* self, void* nameText) {
    if (self == nullptr) return nullptr;
    ++g_successionVotingStanceCtors;
    std::memset(self, 0, 0xb8);
    auto* bytes = static_cast<unsigned char*>(self);
    void* vtable = g_successionVotingStanceVtable;
    std::memcpy(bytes, &vtable, sizeof(vtable));
    const std::uint32_t stamp = 0x18e;
    std::memcpy(bytes + 0x08, &stamp, sizeof(stamp));
    const std::int32_t factor = 1;
    std::memcpy(bytes + 0x88, &factor, sizeof(factor));
    void* trigger = g_allowBlockVtable;
    std::memcpy(bytes + 0x28, &trigger, sizeof(trigger));
    std::memcpy(bytes + 0x30, &stamp, sizeof(stamp));
    std::size_t capacity = 15;
    std::memcpy(bytes + 0x90 + 0x18, &capacity, sizeof(capacity));
    if (nameText != nullptr) {
        auto* source = static_cast<std::string*>(nameText);
        auto* destination = reinterpret_cast<std::string*>(bytes + 0x90);
        *destination = *source;
        source->clear();
    }
    const std::int32_t icon = 0;
    std::memcpy(bytes + 0xb0, &icon, sizeof(icon));
    return self;
}

unsigned char __cdecl StandInSuccessionVotingStanceDestroy(void* self, int flags) {
    if (self == nullptr) return 0;
    auto* bytes = static_cast<unsigned char*>(self);
    DestroyBlockChildren(bytes + 0x28);
    auto** begin = *reinterpret_cast<void***>(bytes + 0x10);
    auto** end = *reinterpret_cast<void***>(bytes + 0x18);
    if (begin != nullptr && end != nullptr && end >= begin) {
        for (auto** entry = begin; entry < end; ++entry) {
            if (*entry == nullptr) continue;
            void** vtable = *reinterpret_cast<void***>(*entry);
            if (vtable != nullptr && vtable[0] != nullptr)
                reinterpret_cast<void(__cdecl*)(void*, int)>(vtable[0])(*entry, 1);
        }
    }
    ++g_successionVotingStanceDestroys;
    if ((flags & 1) != 0) ::operator delete(self);
    return 0;
}

void* __cdecl StandInSuccessionVotingFind(void* registry, unsigned int id) {
    if (registry == nullptr) return nullptr;
    auto* bytes = static_cast<unsigned char*>(registry);
    std::uint32_t bucketCount = 0;
    std::memcpy(&bucketCount, bytes + 0x1c, sizeof(bucketCount));
    void** buckets = nullptr;
    std::memcpy(&buckets, bytes + 0x20, sizeof(buckets));
    if (buckets == nullptr || bucketCount == 0) return nullptr;
    auto* node = static_cast<void**>(buckets[id % bucketCount]);
    while (node != nullptr) {
        void* object = node[0];
        std::uint32_t objectId = 0;
        if (object != nullptr)
            std::memcpy(&objectId, static_cast<unsigned char*>(object) + 0x10, sizeof(objectId));
        if (objectId == id) return object;
        node = static_cast<void**>(node[1]);
    }
    return nullptr;
}

void* SeedSuccessionVotingStandIn(const char* name) {
    if (g_successionVotingCell == nullptr) ResetSuccessionVotingStandIn();
    if (name == nullptr || g_successionVotingPoolCount >= kStandInVotingObjectCount) return nullptr;
    std::string key(name);
    const unsigned id = static_cast<unsigned>(StandInTokenId(&key));
    auto* object = g_successionVotingPool[g_successionVotingPoolCount++];
    StandInSuccessionVotingCtor(object, id);
    if (g_successionVotingNodeCount >= static_cast<int>(kStandInVotingBucketCount)) return nullptr;
    void** node = g_successionVotingNodes[g_successionVotingNodeCount++];
    const std::size_t bucket = id % kStandInVotingBucketCount;
    node[0] = object;
    node[1] = g_successionVotingBuckets[bucket];
    g_successionVotingBuckets[bucket] = node;
    auto* words = reinterpret_cast<std::uint32_t*>(g_successionVotingRegistry);
    ++words[0x18 / 4];
    void* value = object;
    TestPushBack(g_successionVotingRegistry, &value);
    return object;
}

void* FindSuccessionVotingStandIn(const char* name) {
    if (name == nullptr) return nullptr;
    std::string key(name);
    return StandInSuccessionVotingFind(g_successionVotingRegistry,
                                       static_cast<unsigned>(StandInTokenId(&key)));
}

int SuccessionVotingStanceDestroys() { return g_successionVotingStanceDestroys; }

// Puts one shared scripted-trigger clause (with one child trigger) into a block's entries vector,
// the way a parsed weighted block carries a scripted trigger named directly in the block body.
void* SeedSuccessionVotingSharedEntry(void* object, std::size_t blockOffset) {
    if (object == nullptr || g_successionVotingSharedEntryCount >= 8 ||
        g_successionVotingSharedChildCount >= 8)
        return nullptr;
    auto* block = static_cast<unsigned char*>(object) + blockOffset;
    auto* entry = g_successionVotingSharedEntries[g_successionVotingSharedEntryCount++];
    std::memset(entry, 0, 0x90);
    void* vtable = g_successionVotingSharedVtable;
    std::memcpy(entry, &vtable, sizeof(vtable));
    const std::uint32_t stamp = 0x18e;
    std::memcpy(entry + 0x08, &stamp, sizeof(stamp));
    auto* child = g_successionVotingSharedChildren[g_successionVotingSharedChildCount++];
    std::memset(child, 0, 0x70);
    void* childVtable = g_successionVotingSharedChildVtable;
    std::memcpy(child, &childVtable, sizeof(childVtable));
    std::memcpy(child + 0x08, &stamp, sizeof(stamp));
    void* value = child;
    TestPushBack(entry + 0x10, &value);
    value = entry;
    TestPushBack(block + 0x10, &value);
    return entry;
}

// Puts one shared scripted_score_value trigger child into a block's base trigger children vector
// (block+0x38), the way the weighted-block parser appends the score value's top-level trigger
// children for every block that references it.
void* SeedScoreBlockSharedBaseTrigger(void* object, std::size_t blockOffset) {
    if (object == nullptr || g_sharedBaseTriggerCount >= 8) return nullptr;
    auto* block = static_cast<unsigned char*>(object) + blockOffset;
    auto* child = g_sharedBaseTriggerChildren[g_sharedBaseTriggerCount++];
    std::memset(child, 0, 0x70);
    void* vtable = g_sharedBaseTriggerVtable;
    std::memcpy(child, &vtable, sizeof(vtable));
    const std::uint32_t stamp = 0x18e;
    std::memcpy(child + 0x08, &stamp, sizeof(stamp));
    void* value = child;
    TestPushBack(block + 0x28 + 0x10, &value);
    return child;
}

int SuccessionVotingSharedClauseDestroys() { return g_successionVotingSharedClauseDestroys; }
int SuccessionVotingSharedChildDestroys() { return g_successionVotingSharedChildDestroys; }
void* SuccessionVotingSharedVtable() { return g_successionVotingSharedVtable; }
int ScoreBlockSharedBaseTriggerDestroys() { return g_sharedBaseTriggerDestroys; }
void* ScoreBlockSharedBaseTriggerVtable() { return g_sharedBaseTriggerVtable; }

int SuccessionVotingClauseChildCount(void* clause) {
    if (clause == nullptr) return -1;
    auto** begin = *reinterpret_cast<void***>(static_cast<unsigned char*>(clause) + 0x10);
    auto** end = *reinterpret_cast<void***>(static_cast<unsigned char*>(clause) + 0x18);
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    return static_cast<int>(end - begin);
}

// --- trade_route / offmap_power / offmap_policy / offmap_status content-kind stand-ins ------
constexpr std::size_t kStandInTradeRouteSize = 0x880;
constexpr std::size_t kStandInOffmapPowerSize = 0x508;
constexpr std::size_t kStandInOffmapKindSize = 0x440;
constexpr std::size_t kStandInOffmapCount = 16;
alignas(16) unsigned char g_tradeRouteRegistry[0x38];
alignas(16) unsigned char g_offmapPowerRegistry[0x18];
alignas(16) unsigned char g_tradeRouteObjects[kStandInOffmapCount][kStandInTradeRouteSize];
alignas(16) unsigned char g_offmapPowerObjects[kStandInOffmapCount][kStandInOffmapPowerSize];
alignas(16) unsigned char g_offmapPolicyObjects[kStandInOffmapCount][kStandInOffmapKindSize];
alignas(16) unsigned char g_offmapStatusObjects[kStandInOffmapCount][kStandInOffmapKindSize];
void* g_tradeRouteRegistrySlot = nullptr;
void* g_offmapPowerRegistrySlot = nullptr;
void* g_offmapPolicyRegistrySlot = nullptr;
void* g_offmapStatusRegistrySlot = nullptr;
std::size_t g_tradeRouteObjectCount = 0;
std::size_t g_offmapPowerObjectCount = 0;
std::size_t g_offmapPolicyObjectCount = 0;
std::size_t g_offmapStatusObjectCount = 0;
int g_tradeRouteCtorCalls = 0;
int g_offmapPowerCtorCalls = 0;

void ResetTradeOffmapStandIn() {
    std::memset(g_tradeRouteRegistry, 0, sizeof(g_tradeRouteRegistry));
    std::memset(g_offmapPolicyRegistry, 0, sizeof(g_offmapPolicyRegistry));
    std::memset(g_offmapStatusRegistry, 0, sizeof(g_offmapStatusRegistry));
    std::memset(g_offmapPowerRegistry, 0, sizeof(g_offmapPowerRegistry));
    std::memset(g_tradeRouteObjects, 0, sizeof(g_tradeRouteObjects));
    std::memset(g_offmapPowerObjects, 0, sizeof(g_offmapPowerObjects));
    std::memset(g_offmapPolicyObjects, 0, sizeof(g_offmapPolicyObjects));
    std::memset(g_offmapStatusObjects, 0, sizeof(g_offmapStatusObjects));
    g_tradeRouteObjectCount = 0;
    g_offmapPowerObjectCount = 0;
    g_offmapPolicyObjectCount = 0;
    g_offmapStatusObjectCount = 0;
    g_tradeRouteCtorCalls = 0;
    g_offmapPowerCtorCalls = 0;
    g_tradeRouteRegistrySlot = g_tradeRouteRegistry;
    g_offmapPowerRegistrySlot = g_offmapPowerRegistry;
    g_offmapPolicyRegistrySlot = g_offmapPolicyRegistry;
    g_offmapStatusRegistrySlot = g_offmapStatusRegistry;
}

void* TradeRouteStandInSlot() { return &g_tradeRouteRegistrySlot; }
void* OffmapPowerStandInSlot() { return &g_offmapPowerRegistrySlot; }
void* OffmapPolicyStandInSlot() { return &g_offmapPolicyRegistrySlot; }
void* OffmapStatusStandInSlot() { return &g_offmapStatusRegistrySlot; }

void* __cdecl StandInTradeRouteCtor(void* self, void* text, unsigned int ordinal) {
    if (self == nullptr) return nullptr;
    ++g_tradeRouteCtorCalls;
    std::memset(self, 0, kStandInTradeRouteSize);
    auto* bytes = static_cast<unsigned char*>(self);
    const char* name = text != nullptr ? MsStringText(text) : "";
    WriteStandInStringAt(self, 0x18, name);
    const std::uint16_t word = static_cast<std::uint16_t>(ordinal);
    std::memcpy(bytes + 0x3c, &word, sizeof(word));
    const std::int32_t multiplier = 1000;
    std::memcpy(bytes + 0x4c, &multiplier, sizeof(multiplier));
    bytes[0x878] = 1;
    return self;
}

void* __cdecl StandInTradeRouteHashInsert(void* hashHeader, void* object) {
    (void)hashHeader;
    return object;
}

void* __cdecl StandInTradeRouteFind(void* hashHeader, const void* name) {
    if (hashHeader == nullptr || name == nullptr) return nullptr;
    auto* reg = static_cast<unsigned char*>(hashHeader) - 0x10;
    const char* text = MsStringText(name);
    auto** begin = *reinterpret_cast<void***>(reg + 0x20);
    auto** end = *reinterpret_cast<void***>(reg + 0x28);
    for (auto** entry = begin; begin != nullptr && entry < end; ++entry) {
        if (*entry == nullptr) continue;
        if (std::strcmp(MsStringText(static_cast<unsigned char*>(*entry) + 0x18), text) == 0)
            return *entry;
    }
    return nullptr;
}

void* SeedTradeRouteStandIn(const char* name) {
    if (name == nullptr || g_tradeRouteObjectCount >= kStandInOffmapCount) return nullptr;
    auto* object = g_tradeRouteObjects[g_tradeRouteObjectCount++];
    std::string storage(name);
    StandInTradeRouteCtor(object, &storage, static_cast<unsigned int>(g_tradeRouteObjectCount - 1));
    void* element = object;
    TestPushBack(g_tradeRouteRegistry + 0x20, &element);
    return object;
}

int TradeRouteStandInVectorCount() {
    auto** begin = *reinterpret_cast<void***>(g_tradeRouteRegistry + 0x20);
    auto** end = *reinterpret_cast<void***>(g_tradeRouteRegistry + 0x28);
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    return static_cast<int>(end - begin);
}

void* TradeRouteStandInVectorAt(int index) {
    auto** begin = *reinterpret_cast<void***>(g_tradeRouteRegistry + 0x20);
    auto** end = *reinterpret_cast<void***>(g_tradeRouteRegistry + 0x28);
    if (begin == nullptr || end == nullptr || index < 0 || begin + index >= end) return nullptr;
    return begin[index];
}

void* __cdecl StandInOffmapPowerCtor(void* self, unsigned int token) {
    if (self == nullptr) return nullptr;
    ++g_offmapPowerCtorCalls;
    std::memset(self, 0, kStandInOffmapPowerSize);
    auto* bytes = static_cast<unsigned char*>(self);
    std::memcpy(bytes + 0x20, &token, sizeof(token));
    for (std::size_t offset : {std::size_t{0x28}, std::size_t{0x48}, std::size_t{0x68},
                               std::size_t{0x88}, std::size_t{0xa8}, std::size_t{0xc8},
                               std::size_t{0xe8}, std::size_t{0x108}})
        WriteStandInStringAt(self, offset, "");
    const std::uint32_t day = 0x29c77f8u;
    std::memcpy(bytes + 0x4a8, &day, sizeof(day));
    const std::int32_t tier = 5;
    std::memcpy(bytes + 0x500, &tier, sizeof(tier));
    const std::uint32_t defaultToken = 0x18eu;
    std::memcpy(bytes + 0x4f8, &defaultToken, sizeof(defaultToken));
    std::memcpy(bytes + 0x4fc, &defaultToken, sizeof(defaultToken));
    return self;
}

alignas(16) unsigned char g_offmapPowerSentinel[0x10];
void* g_offmapPowerSentinelCell = g_offmapPowerSentinel;
void* OffmapPowerStandInSentinelCell() { return &g_offmapPowerSentinelCell; }
void* OffmapPowerStandInSentinel() { return g_offmapPowerSentinel; }

void* __cdecl StandInOffmapPowerFind(void* vector, unsigned int token) {
    if (vector == nullptr) return g_offmapPowerSentinel;
    auto** begin = *reinterpret_cast<void***>(vector);
    auto** end = *reinterpret_cast<void***>(static_cast<unsigned char*>(vector) + 8);
    for (auto** entry = begin; begin != nullptr && entry < end; ++entry) {
        if (*entry == nullptr) continue;
        std::uint32_t stored = 0;
        std::memcpy(&stored, static_cast<unsigned char*>(*entry) + 0x20, sizeof(stored));
        if (stored == token) return *entry;
    }
    return g_offmapPowerSentinel;
}

void* OffmapPowerStandInFindRaw(const char* name) {
    if (name == nullptr) return g_offmapPowerSentinel;
    std::string storage(name);
    return StandInOffmapPowerFind(g_offmapPowerRegistry,
                                  static_cast<unsigned int>(StandInTokenId(&storage)));
}

void* SeedOffmapPowerStandIn(const char* name) {
    if (name == nullptr || g_offmapPowerObjectCount >= kStandInOffmapCount) return nullptr;
    auto* object = g_offmapPowerObjects[g_offmapPowerObjectCount++];
    std::string storage(name);
    auto token = static_cast<unsigned int>(StandInTokenId(&storage));
    StandInOffmapPowerCtor(object, token);
    void* element = object;
    TestPushBack(g_offmapPowerRegistry, &element);
    return object;
}

int OffmapPowerStandInVectorCount() {
    auto** begin = *reinterpret_cast<void***>(g_offmapPowerRegistry);
    auto** end = *reinterpret_cast<void***>(g_offmapPowerRegistry + 8);
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    return static_cast<int>(end - begin);
}

void* OffmapPowerStandInVectorAt(int index) {
    auto** begin = *reinterpret_cast<void***>(g_offmapPowerRegistry);
    auto** end = *reinterpret_cast<void***>(g_offmapPowerRegistry + 8);
    if (begin == nullptr || end == nullptr || index < 0 || begin + index >= end) return nullptr;
    return begin[index];
}

// A policy/status stand-in object through the shared event-modifier ctor (id 15264): the name
// string at +0x368 comes from the ctor's raw 0x20-byte copy; the loader tail (flags zero, frame 1)
// is written by ContentConstruct.
void* SeedOffmapPolicyKindStandIn(unsigned char (*objects)[kStandInOffmapKindSize],
                                  std::size_t& count, unsigned char* registry, const char* name) {
    if (name == nullptr || count >= kStandInOffmapCount) return nullptr;
    auto* object = objects[count++];
    std::string storage(name);
    StandInEventModifierDefinitionCtor(object, &storage, 0);
    void* element = object;
    TestPushBack(registry, &element);
    return object;
}

void* SeedOffmapPolicyStandIn(const char* name) {
    return SeedOffmapPolicyKindStandIn(g_offmapPolicyObjects, g_offmapPolicyObjectCount,
                                       g_offmapPolicyRegistry, name);
}
void* SeedOffmapStatusStandIn(const char* name) {
    return SeedOffmapPolicyKindStandIn(g_offmapStatusObjects, g_offmapStatusObjectCount,
                                       g_offmapStatusRegistry, name);
}

int OffmapKindStandInVectorCount(unsigned char* registry) {
    auto** begin = *reinterpret_cast<void***>(registry);
    auto** end = *reinterpret_cast<void***>(registry + 8);
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    return static_cast<int>(end - begin);
}
void* OffmapKindStandInVectorAt(unsigned char* registry, int index) {
    auto** begin = *reinterpret_cast<void***>(registry);
    auto** end = *reinterpret_cast<void***>(registry + 8);
    if (begin == nullptr || end == nullptr || index < 0 || begin + index >= end) return nullptr;
    return begin[index];
}
int OffmapPolicyStandInVectorCount() { return OffmapKindStandInVectorCount(g_offmapPolicyRegistry); }
void* OffmapPolicyStandInVectorAt(int index) { return OffmapKindStandInVectorAt(g_offmapPolicyRegistry, index); }
int OffmapStatusStandInVectorCount() { return OffmapKindStandInVectorCount(g_offmapStatusRegistry); }
void* OffmapStatusStandInVectorAt(int index) { return OffmapKindStandInVectorAt(g_offmapStatusRegistry, index); }

// --- artifact / bloodline content-kind stand-ins -------------------------------------------
constexpr std::size_t kStandInArtifactSize = 0x480;
constexpr std::size_t kStandInBloodlineSize = 0x4c0;
constexpr std::size_t kStandInArtifactCount = 16;
alignas(16) unsigned char g_artifactObjects[kStandInArtifactCount][kStandInArtifactSize];
alignas(16) unsigned char g_bloodlineObjects[kStandInArtifactCount][kStandInBloodlineSize];
void* g_artifactRegistrySlot = nullptr;
void* g_bloodlineRegistrySlot = nullptr;
std::size_t g_artifactObjectCount = 0;
std::size_t g_bloodlineObjectCount = 0;

void ResetArtifactBloodlineStandIn() {
    std::memset(g_artifactRegistry, 0, sizeof(g_artifactRegistry));
    std::memset(g_bloodlineRegistry, 0, sizeof(g_bloodlineRegistry));
    std::memset(g_artifactObjects, 0, sizeof(g_artifactObjects));
    std::memset(g_bloodlineObjects, 0, sizeof(g_bloodlineObjects));
    g_artifactObjectCount = 0;
    g_bloodlineObjectCount = 0;
    g_artifactRegistrySlot = g_artifactRegistry;
    g_bloodlineRegistrySlot = g_bloodlineRegistry;
}
void* ArtifactStandInSlot() { return &g_artifactRegistrySlot; }
void* BloodlineStandInSlot() { return &g_bloodlineRegistrySlot; }

void* SeedArtifactKindStandIn(unsigned char* objects, std::size_t stride, std::size_t& count,
                              unsigned char* registry, const char* name, std::size_t size) {
    if (name == nullptr || count >= kStandInArtifactCount) return nullptr;
    auto* object = objects + count * stride;
    ++count;
    std::memset(object, 0, size);
    WriteStandInStringAt(object, 0x368, name);
    WriteStandInStringAt(object, size == kStandInArtifactSize ? 0x458 : 0x438, "");
    void* element = object;
    TestPushBack(registry, &element);
    return object;
}
void* SeedArtifactStandIn(const char* name) {
    return SeedArtifactKindStandIn(&g_artifactObjects[0][0], kStandInArtifactSize,
                                   g_artifactObjectCount, g_artifactRegistry, name,
                                   kStandInArtifactSize);
}
void* SeedBloodlineStandIn(const char* name) {
    return SeedArtifactKindStandIn(&g_bloodlineObjects[0][0], kStandInBloodlineSize,
                                   g_bloodlineObjectCount, g_bloodlineRegistry, name,
                                   kStandInBloodlineSize);
}
int ArtifactStandInVectorCount() { return OffmapKindStandInVectorCount(g_artifactRegistry); }
void* ArtifactStandInVectorAt(int index) {
    return OffmapKindStandInVectorAt(g_artifactRegistry, index);
}
bool IsObjectiveHashRegistry(void* map) {
    const auto address = reinterpret_cast<std::uintptr_t>(map);
    const auto begin = reinterpret_cast<std::uintptr_t>(g_objectiveManager);
    return map != nullptr && address >= begin && address < begin + sizeof(g_objectiveManager);
}
int BloodlineStandInVectorCount() { return OffmapKindStandInVectorCount(g_bloodlineRegistry); }
void* BloodlineStandInVectorAt(int index) {
    return OffmapKindStandInVectorAt(g_bloodlineRegistry, index);
}

// --- objective / execution_method content-kind stand-ins -----------------------------------
constexpr std::size_t kStandInObjectiveSize = 0x8a8;
constexpr std::size_t kStandInObjectiveCount = 24;
alignas(16) unsigned char g_objectiveObjects[kStandInObjectiveCount][kStandInObjectiveSize];
alignas(16) unsigned char g_objectiveSentinel[kStandInObjectiveSize];
alignas(16) unsigned char g_objectiveClauseClass[0x60];
alignas(16) unsigned char g_objectiveBlockClass[0x90];
void* g_objectiveManagerSlot = nullptr;
std::size_t g_objectiveObjectCount = 0;
int g_objectiveCtorCalls = 0;

void* ObjectiveStandInSlot() { return &g_objectiveManagerSlot; }
void* ObjectiveStandInManager() { return g_objectiveManager; }

void ResetObjectiveStandIn() {
    std::memset(g_objectiveManager, 0, sizeof(g_objectiveManager));
    std::memset(g_objectiveObjects, 0, sizeof(g_objectiveObjects));
    std::memset(g_objectiveSentinel, 0, sizeof(g_objectiveSentinel));
    std::memset(g_objectiveClauseClass, 0, sizeof(g_objectiveClauseClass));
    std::memset(g_objectiveBlockClass, 0, sizeof(g_objectiveBlockClass));
    g_objectiveObjectCount = 0;
    g_objectiveCtorCalls = 0;
    g_objectiveManagerSlot = g_objectiveManager;
    const std::size_t capacity = 15;
    std::memcpy(g_objectiveSentinel + 0x348 + 0x18, &capacity, sizeof(capacity));
    std::memcpy(g_objectiveSentinel + 0x368 + 0x18, &capacity, sizeof(capacity));
    std::memcpy(g_objectiveSentinel + 0x398 + 0x18, &capacity, sizeof(capacity));
    g_objectiveSentinel[0x391] = 1;
    static constexpr std::size_t kPairs[4] = {0x00, 0x28, 0x50, 0x78};
    for (std::size_t pair : kPairs) {
        void* sentinel = g_objectiveSentinel;
        TestPushBack(g_objectiveManager + pair + 0x10, &sentinel);
    }
}

void* __cdecl StandInObjectiveCtor(void* self, void* text, unsigned int ordinal) {
    (void)ordinal;
    if (self == nullptr) return nullptr;
    ++g_objectiveCtorCalls;
    std::memset(self, 0, kStandInObjectiveSize);
    auto* bytes = static_cast<unsigned char*>(self);
    const std::uint32_t stamp = 0x18e;
    auto* vtable = g_objectiveClauseClass;
    std::memcpy(bytes, &vtable, sizeof(vtable));
    std::memcpy(bytes + 0x08, &stamp, sizeof(stamp));
    const char* name = text != nullptr ? MsStringText(text) : "";
    WriteStandInStringAt(self, 0x348, "");
    WriteStandInStringAt(self, 0x368, name);
    WriteStandInStringAt(self, 0x398, "");
    WriteStandInStringAt(self, 0x3a0, "");
    WriteStandInStringAt(self, 0x3c0, "");
    WriteStandInStringAt(self, 0x3e0, "");
    bytes[0x391] = 1;
    bytes[0x89c] = 1;
    static constexpr std::size_t kClauses[8] = {0x588, 0x5e8, 0x648, 0x6a8,
                                                0x708, 0x768, 0x7c8, 0x828};
    for (std::size_t offset : kClauses) {
        void* clause = g_objectiveClauseClass;
        std::memcpy(bytes + offset, &clause, sizeof(clause));
        std::memcpy(bytes + offset + 0x08, &stamp, sizeof(stamp));
    }
    static constexpr std::size_t kBlocks[2] = {0x450, 0x4e0};
    for (std::size_t offset : kBlocks) {
        void* block = g_objectiveBlockClass;
        std::memcpy(bytes + offset, &block, sizeof(block));
        std::memcpy(bytes + offset + 0x08, &stamp, sizeof(stamp));
        const std::int32_t factor = 1;
        std::memcpy(bytes + offset + 0x88, &factor, sizeof(factor));
    }
    return self;
}

int ObjectiveStandInCount(std::size_t pairOffset);
void* SeedObjectiveStandIn(const char* name, std::size_t pairOffset) {
    if (name == nullptr || g_objectiveObjectCount >= kStandInObjectiveCount) return nullptr;
    auto* object = g_objectiveObjects[g_objectiveObjectCount++];
    std::string storage(name);
    StandInObjectiveCtor(object, &storage, 0);
    void* element = object;
    TestPushBack(g_objectiveManager + pairOffset + 0x10, &element);
    const int count = ObjectiveStandInCount(pairOffset);
    const std::int32_t ordinal = count - 1;
    std::memcpy(object + 0x398, &ordinal, sizeof(ordinal));
    return object;
}

int ObjectiveStandInCount(std::size_t pairOffset) {
    auto** begin = *reinterpret_cast<void***>(g_objectiveManager + pairOffset + 0x10);
    auto** end = *reinterpret_cast<void***>(g_objectiveManager + pairOffset + 0x18);
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    return static_cast<int>(end - begin);
}
void* ObjectiveStandInAt(std::size_t pairOffset, int index) {
    auto** begin = *reinterpret_cast<void***>(g_objectiveManager + pairOffset + 0x10);
    auto** end = *reinterpret_cast<void***>(g_objectiveManager + pairOffset + 0x18);
    if (begin == nullptr || end == nullptr || index < 0 || begin + index >= end) return nullptr;
    return begin[index];
}

// execution_method: the fixed 0x13d6bf8 object with a plain vector at +0x10/+0x18/+0x20.
constexpr std::size_t kStandInExecutionMethodSize = 0x168;
constexpr std::size_t kStandInExecutionMethodCount = 8;
alignas(16) unsigned char g_executionMethodObjects[kStandInExecutionMethodCount]
                                                   [kStandInExecutionMethodSize];
alignas(16) unsigned char g_executionMethodClauseClass[0x60];
alignas(16) unsigned char g_executionMethodBlockClass[0x90];
std::size_t g_executionMethodObjectCount = 0;
int g_executionMethodCtorCalls = 0;

void ResetExecutionMethodStandIn() {
    std::memset(g_executionMethodRegistry, 0, sizeof(g_executionMethodRegistry));
    std::memset(g_executionMethodObjects, 0, sizeof(g_executionMethodObjects));
    std::memset(g_executionMethodClauseClass, 0, sizeof(g_executionMethodClauseClass));
    std::memset(g_executionMethodBlockClass, 0, sizeof(g_executionMethodBlockClass));
    g_executionMethodObjectCount = 0;
    g_executionMethodCtorCalls = 0;
}
void* ExecutionMethodStandInRegistry() { return g_executionMethodRegistry; }
int ExecutionMethodStandInCount() {
    auto** begin = *reinterpret_cast<void***>(g_executionMethodRegistry + 0x10);
    auto** end = *reinterpret_cast<void***>(g_executionMethodRegistry + 0x18);
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    return static_cast<int>(end - begin);
}
void* ExecutionMethodStandInAt(int index) {
    auto** begin = *reinterpret_cast<void***>(g_executionMethodRegistry + 0x10);
    auto** end = *reinterpret_cast<void***>(g_executionMethodRegistry + 0x18);
    if (begin == nullptr || end == nullptr || index < 0 || begin + index >= end) return nullptr;
    return begin[index];
}
void* __cdecl StandInExecutionMethodCtor(void* self) {
    if (self == nullptr) return nullptr;
    ++g_executionMethodCtorCalls;
    std::memset(self, 0, kStandInExecutionMethodSize);
    auto* bytes = static_cast<unsigned char*>(self);
    const std::uint32_t stamp = 0x18e;
    auto* vtable = g_executionMethodClauseClass;
    std::memcpy(bytes, &vtable, sizeof(vtable));
    std::memcpy(bytes + 0x08, &stamp, sizeof(stamp));
    const std::uint32_t death = 0x2e5au;
    std::memcpy(bytes + 0x10, &death, sizeof(death));
    void* clause = g_executionMethodClauseClass;
    std::memcpy(bytes + 0x18, &clause, sizeof(clause));
    std::memcpy(bytes + 0x18 + 0x08, &stamp, sizeof(stamp));
    void* block = g_executionMethodBlockClass;
    std::memcpy(bytes + 0x78, &block, sizeof(block));
    std::memcpy(bytes + 0x78 + 0x08, &stamp, sizeof(stamp));
    const std::int32_t factor = 1;
    std::memcpy(bytes + 0x78 + 0x88, &factor, sizeof(factor));
    void* effect = g_executionMethodClauseClass;
    std::memcpy(bytes + 0x108, &effect, sizeof(effect));
    std::memcpy(bytes + 0x108 + 0x08, &stamp, sizeof(stamp));
    return self;
}
void* SeedExecutionMethodStandIn() {
    if (g_executionMethodObjectCount >= kStandInExecutionMethodCount) return nullptr;
    auto* object = g_executionMethodObjects[g_executionMethodObjectCount++];
    StandInExecutionMethodCtor(object);
    void* element = object;
    TestPushBack(g_executionMethodRegistry + 0x10, &element);
    return object;
}

// The plain std::vector<int> grow (FUN_1400EB7B0, id 3100): reserve size+count elements (4 bytes
// each), keep existing content, update begin/end/cap.
void __cdecl StandInIntTokenGrow(void* header, std::size_t count) {
    if (header == nullptr) return;
    auto* h = static_cast<unsigned char*>(header);
    unsigned char* begin = nullptr;
    unsigned char* end = nullptr;
    unsigned char* cap = nullptr;
    std::memcpy(&begin, h + 0, sizeof(begin));
    std::memcpy(&end, h + 8, sizeof(end));
    std::memcpy(&cap, h + 16, sizeof(cap));
    const std::size_t size = begin != nullptr && end >= begin ? (end - begin) / 4 : 0;
    const std::size_t capacity = begin != nullptr && cap >= begin ? (cap - begin) / 4 : 0;
    const std::size_t needed = size + count;
    if (needed <= capacity) return;
    std::size_t next = capacity == 0 ? 1 : capacity * 2;
    if (next < needed) next = needed;
    auto* grown = static_cast<unsigned char*>(std::malloc(next * 4));
    if (grown == nullptr) return;
    if (begin != nullptr && size > 0) std::memcpy(grown, begin, size * 4);
    std::free(begin);
    begin = grown;
    end = grown + size * 4;
    cap = grown + next * 4;
    std::memcpy(h + 0, &begin, sizeof(begin));
    std::memcpy(h + 8, &end, sizeof(end));
    std::memcpy(h + 16, &cap, sizeof(cap));
}

// --- religion_feature two-level registry stand-in -----------------------------------------
// The religion DB stand-in: a 0x90 object whose +0x40/+0x48/+0x50 vector holds 0x48 feature
// groups; each group's +0x18/+0x20/+0x28 vector holds 0x1e8 child features. Finder FUN_1409927F0
// walks every group's children comparing child+0x10 token.
alignas(16) unsigned char g_religionFeatureDb[0x90];
void* g_religionFeatureDbSlot = nullptr;
constexpr std::size_t kStandInRFGroupSize = 0x48;
constexpr std::size_t kStandInRFGroupCount = 8;
constexpr std::size_t kStandInRFChildSize = 0x1e8;
constexpr std::size_t kStandInRFChildCount = 16;
alignas(16) unsigned char g_rfGroups[kStandInRFGroupCount][kStandInRFGroupSize];
alignas(16) unsigned char g_rfChildren[kStandInRFChildCount][kStandInRFChildSize];
std::size_t g_rfGroupCount = 0;
std::size_t g_rfChildCount = 0;
alignas(16) unsigned char g_rfBlockClass[0x90];
alignas(16) unsigned char g_rfClauseClass[0x60];

void ResetReligionFeatureStandIn() {
    std::memset(g_religionFeatureDb, 0, sizeof(g_religionFeatureDb));
    std::memset(g_rfGroups, 0, sizeof(g_rfGroups));
    std::memset(g_rfChildren, 0, sizeof(g_rfChildren));
    std::memset(g_rfBlockClass, 0, sizeof(g_rfBlockClass));
    std::memset(g_rfClauseClass, 0, sizeof(g_rfClauseClass));
    g_rfGroupCount = 0;
    g_rfChildCount = 0;
    g_religionFeatureDbSlot = g_religionFeatureDb;
}
void* ReligionFeatureDbSlot() { return &g_religionFeatureDbSlot; }
void* ReligionFeatureDb() { return g_religionFeatureDb; }

void* SeedReligionFeatureGroupStandIn(const char* name) {
    if (name == nullptr || g_rfGroupCount >= kStandInRFGroupCount) return nullptr;
    auto* group = g_rfGroups[g_rfGroupCount++];
    std::memset(group, 0, kStandInRFGroupSize);
    const std::uint32_t stamp = 0x18e;
    std::memcpy(group + 0x08, &stamp, sizeof(stamp));
    std::string key(name);
    const std::uint32_t token = static_cast<std::uint32_t>(StandInTokenId(&key));
    std::memcpy(group + 0x10, &token, sizeof(token));
    void* element = group;
    TestPushBack(g_religionFeatureDb + 0x40, &element);
    return group;
}
void* SeedReligionFeatureChildStandIn(void* group, const char* name) {
    if (group == nullptr || name == nullptr || g_rfChildCount >= kStandInRFChildCount)
        return nullptr;
    auto* child = g_rfChildren[g_rfChildCount++];
    std::string key(name);
    const std::uint32_t token = static_cast<std::uint32_t>(StandInTokenId(&key));
    StandInReligionFeatureChildCtor(child, token);
    void* element = child;
    TestPushBack(static_cast<unsigned char*>(group) + 0x18, &element);
    return child;
}
void* __cdecl StandInReligionFeatureGroupCtor(void* self, std::uint32_t token) {
    if (self == nullptr) return nullptr;
    std::memset(self, 0, kStandInRFGroupSize);
    auto* bytes = static_cast<unsigned char*>(self);
    const std::uint32_t stamp = 0x18e;
    std::memcpy(bytes + 0x08, &stamp, sizeof(stamp));
    std::memcpy(bytes + 0x10, &token, sizeof(token));
    return self;
}
void* __cdecl StandInReligionFeatureChildCtor(void* self, std::uint32_t token) {
    if (self == nullptr) return nullptr;
    std::memset(self, 0, kStandInRFChildSize);
    auto* bytes = static_cast<unsigned char*>(self);
    const std::uint32_t stamp = 0x18e;
    void* vtable = g_rfClauseClass;
    std::memcpy(bytes, &vtable, sizeof(vtable));
    std::memcpy(bytes + 0x08, &stamp, sizeof(stamp));
    std::memcpy(bytes + 0x10, &token, sizeof(token));
    const std::size_t capacity = 15;
    std::memcpy(bytes + 0x18 + 0x18, &capacity, sizeof(capacity));
    void* clause = g_rfClauseClass;
    std::memcpy(bytes + 0x38, &clause, sizeof(clause));
    std::memcpy(bytes + 0x38 + 0x08, &stamp, sizeof(stamp));
    std::memcpy(bytes + 0x98, &clause, sizeof(clause));
    std::memcpy(bytes + 0x98 + 0x08, &stamp, sizeof(stamp));
    std::memcpy(bytes + 0xf8, &clause, sizeof(clause));
    std::memcpy(bytes + 0xf8 + 0x08, &stamp, sizeof(stamp));
    void* block = g_rfBlockClass;
    std::memcpy(bytes + 0x158, &block, sizeof(block));
    std::memcpy(bytes + 0x158 + 0x08, &stamp, sizeof(stamp));
    void* trigger = g_allowBlockVtable;
    std::memcpy(bytes + 0x180, &trigger, sizeof(trigger));
    std::memcpy(bytes + 0x188, &stamp, sizeof(stamp));
    const std::int32_t factor = 1;
    std::memcpy(bytes + 0x1e0, &factor, sizeof(factor));
    return self;
}
void* __cdecl StandInReligionFeatureFind(void* db, std::uint32_t token) {
    if (db == nullptr) return nullptr;
    auto* base = static_cast<unsigned char*>(db);
    void** groupBegin = nullptr;
    void** groupEnd = nullptr;
    std::memcpy(&groupBegin, base + 0x40, sizeof(groupBegin));
    std::memcpy(&groupEnd, base + 0x48, sizeof(groupEnd));
    for (void** groupCursor = groupBegin; groupBegin != nullptr && groupCursor < groupEnd;
         ++groupCursor) {
        void* group = *groupCursor;
        if (group == nullptr) continue;
        auto* groupBytes = static_cast<unsigned char*>(group);
        void** childBegin = nullptr;
        void** childEnd = nullptr;
        std::memcpy(&childBegin, groupBytes + 0x18, sizeof(childBegin));
        std::memcpy(&childEnd, groupBytes + 0x20, sizeof(childEnd));
        for (void** childCursor = childBegin; childBegin != nullptr && childCursor < childEnd;
             ++childCursor) {
            void* child = *childCursor;
            if (child == nullptr) continue;
            std::uint32_t childToken = 0;
            std::memcpy(&childToken, static_cast<unsigned char*>(child) + 0x10,
                        sizeof(childToken));
            if (childToken == token) return child;
        }
    }
    return nullptr;
}
int ReligionFeatureGroupChildCount(void* group) {
    if (group == nullptr) return -1;
    auto* base = static_cast<unsigned char*>(group) + 0x18;
    void** begin = nullptr;
    void** end = nullptr;
    std::memcpy(&begin, base, sizeof(begin));
    std::memcpy(&end, base + 8, sizeof(end));
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    return static_cast<int>(end - begin);
}
void* ReligionFeatureGroupChildAt(void* group, int index) {
    if (group == nullptr || index < 0) return nullptr;
    auto* base = static_cast<unsigned char*>(group) + 0x18;
    void** begin = nullptr;
    void** end = nullptr;
    std::memcpy(&begin, base, sizeof(begin));
    std::memcpy(&end, base + 8, sizeof(end));
    if (begin == nullptr || end == nullptr || begin + index >= end) return nullptr;
    return begin[index];
}

}  // namespace ck2net_test
