// The clause, tier-2 and effect stand-ins the real engine calls.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

void* __cdecl StandInWrapperDtor(void* self, int flags) {
    auto** begin = *reinterpret_cast<void***>(static_cast<unsigned char*>(self) + 0x10);
    auto** end = *reinterpret_cast<void***>(static_cast<unsigned char*>(self) + 0x18);
    for (auto** child = begin; begin != nullptr && child < end; ++child) {
        if (*child == nullptr) continue;
        auto destroy = reinterpret_cast<void*(__cdecl*)(void*, int)>((*static_cast<void***>(*child))[0]);
        destroy(*child, 1);
    }
    (void)flags;
    return nullptr;
}

std::uintptr_t g_effectVtable[15];
int g_vtableCalls = 0;

void __cdecl StandInVoid(void*) {}
unsigned char __cdecl StandInBool() {
    ++g_vtableCalls;
    return 0;
}
void* __cdecl StandInDestroy(void* self, int) { return self; }

std::uintptr_t g_ctorTrigger = 0;
std::uintptr_t g_ctorEffect = 0;

void* g_ctorSelf = nullptr;
void* g_ctorArg0 = nullptr;
void* g_ctorArg1 = nullptr;
void* g_ctorArg2 = nullptr;

void FillClauseBase(unsigned char* self, std::size_t size) {
    std::memset(self, 0, size);
    *reinterpret_cast<std::uint32_t*>(self + 0x08) = 0x18E;
    *reinterpret_cast<std::uint32_t*>(self + 0x28) = 0xFFFFFFFFu;
    self[0x30] = 0;
    *reinterpret_cast<std::size_t*>(self + 0x40) = 0;
    *reinterpret_cast<std::size_t*>(self + 0x48) = 0xF;
    *reinterpret_cast<std::uint32_t*>(self + 0x50) = 0xFFFFFFFFu;
    *reinterpret_cast<void**>(self + 0x58) =
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(-1));
}

void FillTriggerValue(unsigned char* self) {
    *reinterpret_cast<std::uint32_t*>(self + 0x68) = 0;
    *reinterpret_cast<std::size_t*>(self + 0x78) = 0;
    *reinterpret_cast<std::size_t*>(self + 0x80) = 0xF;
    *reinterpret_cast<std::uint32_t*>(self + 0x88) = 0xFFFFFFFFu;
    self[0xA8] = static_cast<unsigned char>((self[0xA8] & 0xE0) | 0x20);
    self[0xB0] = 1;
}

void __cdecl StandInCtorTrigger(void* self, void* arg0, void* arg1, void* arg2) {
    g_ctorSelf = self;
    g_ctorArg0 = arg0;
    g_ctorArg1 = arg1;
    g_ctorArg2 = arg2;
    FillClauseBase(static_cast<unsigned char*>(self), 0xB8);
    FillTriggerValue(static_cast<unsigned char*>(self));
    ++g_vtableCalls;
}

void __cdecl StandInCtorEffect(void* self, void* arg0, void* arg1, void* arg2) {
    g_ctorSelf = self;
    g_ctorArg0 = arg0;
    g_ctorArg1 = arg1;
    g_ctorArg2 = arg2;
    FillClauseBase(static_cast<unsigned char*>(self), 0x60);
    ++g_vtableCalls;
}

void __cdecl StandInBaseDtor(void* self) {
    auto* bytes = static_cast<unsigned char*>(self);
    const std::size_t capacity = *reinterpret_cast<std::size_t*>(bytes + 0x48);
    if (capacity >= 0x10) {
        void* buffer = *reinterpret_cast<void**>(bytes + 0x30);
        if (buffer != nullptr) ::operator delete(buffer);
    }
    *reinterpret_cast<std::uint32_t*>(bytes + 0x08) = 0x0BADC0DEu;
}

void* __cdecl TestAssignString(void* destination, const void* source, std::size_t length) {
    reinterpret_cast<std::string*>(destination)->assign(static_cast<const char*>(source), length);
    return destination;
}

int g_effectCursor = 0;
int g_effectCursorCalls = 0;
int g_effectValueCalls = 0;
int g_effectParsedChildren = 0;
int g_effectParsedChildRuns = 0;
int g_effectBaseWalkCalls = 0;
void* g_parentEffectVector = nullptr;
int g_effectParentPushed = 0;
int g_effectArmSawParentPush = -1;
int g_effectArmStamp = 0;
std::uintptr_t g_effectChildVtable[15];
EffectChildMarker g_effectChildMarker{};


void ApplyArmStamp(void* self) {
    if (g_effectArmStamp != 0 && self != nullptr) {
        *reinterpret_cast<std::uint32_t*>(static_cast<unsigned char*>(self) + 0x28) =
            static_cast<std::uint32_t>(g_effectArmStamp);
    }
}

void __cdecl StandInEffectCursor(void* self, void* /*context*/) {
    ++g_effectCursorCalls;
    g_effectArmSawParentPush = g_effectParentPushed;
    ApplyArmStamp(self);
    if (g_effectCursor == 1) {
        g_effectCursor = 4;
        void* child = &g_effectChildMarker;
        TestPushBack(static_cast<unsigned char*>(self) + 0x10, &child);
        ++g_effectParsedChildren;
    }
}

void __cdecl StandInEffectValue(void* self, void* valueToken) {
    ++g_effectValueCalls;
    g_effectArmSawParentPush = g_effectParentPushed;
    ApplyArmStamp(self);
    (void)valueToken;
    if (g_effectCursor == 1) g_effectCursor = 2;
}

void __cdecl StandInEffectBaseWalker(void* self, void* context) {
    ++g_effectBaseWalkCalls;
    auto** begin = *reinterpret_cast<void***>(static_cast<unsigned char*>(self) + 0x10);
    auto** end = *reinterpret_cast<void***>(static_cast<unsigned char*>(self) + 0x18);
    for (auto** child = begin; begin != nullptr && child < end; ++child) {
        if (*child == nullptr) continue;
        auto slot = reinterpret_cast<void(__cdecl*)(void*, void*)>((*static_cast<void***>(*child))[12]);
        slot(*child, context);
    }
}

void __cdecl StandInParsedChild(void*, void*) { ++g_effectParsedChildRuns; }




std::uintptr_t g_tier2TriggerVtable[17];
std::uintptr_t g_tier2EffectVtable[15];
std::uintptr_t g_tier2TriggerChildVtable[17];
std::uintptr_t g_tier2EffectChildVtable[15];
std::uintptr_t g_tier2NestedVtable[15];
std::uintptr_t g_tier2SentinelVtable[15];


Tier2Character g_tier2CharacterA{50, 0};
Tier2Character g_tier2CharacterB{10, 0};
unsigned char g_tier2Context[0x108];

void* g_tier2TriggerChildren[2];
void* g_tier2EffectChildren[8];
void* g_tier2NestedChildren[2];
void* g_tier2TelemetryChildren[5];

alignas(16) unsigned char g_tier2TriggerChild[0x80];
alignas(16) unsigned char g_tier2EffectLeaf[0x80];
alignas(16) unsigned char g_tier2Sentinel[0x80];
alignas(16) unsigned char g_tier2NestedBlock[0x80];
alignas(16) unsigned char g_tier2NestedLeaf[0x80];
alignas(16) unsigned char g_tier2TelemetryWealth[0x80];
alignas(16) unsigned char g_tier2TelemetryAge[0x80];
alignas(16) unsigned char g_tier2TelemetryUnknown[0x80];
alignas(16) unsigned char g_tier2TelemetryDynamic[0x80];
alignas(16) unsigned char g_tier2TelemetryOutOfSpace[0x80];

std::string g_tier2DynamicName = "interned_key";
std::string g_tier2PietyName = "piety";
std::string g_tier2PrestigeName = "prestige";
std::string g_tier2WealthName = "wealth";
std::string g_tier2AgeName = "age";
std::string g_tier2IfName = "if";
std::string* g_tier2NameArray[kTokenSpaceMaxId + 1] = {};
std::uint32_t g_tier2NameMaxCell = kTier2NameMax;

int g_tier2TriggerParses = 0;
int g_tier2EffectParses = 0;
char g_tier2LastTriggerText[512] = {};
char g_tier2LastEffectText[512] = {};
int g_tier2TriggerOwnerEvals = 0;
int g_tier2EffectWalkerCalls = 0;
int g_tier2NestedWalkerCalls = 0;
int g_tier2EffectRuns = 0;
int g_tier2TriggerChildEvals = 0;
int g_tier2TriggerDestroys = 0;
int g_tier2EffectDestroys = 0;
int g_tier2SetCharCalls = 0;
int g_tier2Threshold = 0;
bool g_tier2VtableOk = false;
bool g_tier2FaultParse = false;
int g_tier2LinkByteSeen = -1;
int g_tier2AbortByteSeen = -1;

void SetTier2Children(unsigned char* object, void** store, int count)
{
    *reinterpret_cast<void***>(object + 0x10) = store;
    *reinterpret_cast<void***>(object + 0x18) = store + count;
    *reinterpret_cast<void***>(object + 0x20) = store + count;
}

void* __cdecl StandInTier2TriggerDestroy(void* self, int flags)
{
    ++g_tier2TriggerDestroys;
    if ((flags & 1) != 0) ::operator delete(self);
    return self;
}

void* __cdecl StandInTier2EffectDestroy(void* self, int flags)
{
    ++g_tier2EffectDestroys;
    if ((flags & 1) != 0) ::operator delete(self);
    return self;
}

void FillTier2Base(unsigned char* self, int id)
{
    std::memset(self, 0, 0x60);
    *reinterpret_cast<std::uint32_t*>(self + 0x08) = 0x18E;
    *reinterpret_cast<std::uint32_t*>(self + 0x28) = static_cast<std::uint32_t>(id);
    *reinterpret_cast<std::size_t*>(self + 0x40) = 0;
    *reinterpret_cast<std::size_t*>(self + 0x48) = 0xF;
    *reinterpret_cast<std::uint32_t*>(self + 0x50) = 0xFFFFFFFFu;
    *reinterpret_cast<void**>(self + 0x58) = reinterpret_cast<void*>(static_cast<std::uintptr_t>(-1));
}

void* __cdecl StandInTier2TriggerCtor(void* self, int id)
{
    FillTier2Base(static_cast<unsigned char*>(self), id);
    return self;
}

void __cdecl StandInTier2EffectCtor(void* self, void*, void*, void*)
{
    FillTier2Base(static_cast<unsigned char*>(self), 0);
}

unsigned char __cdecl StandInTier2TriggerChildEval(void* self, void* context)
{
    ++g_tier2TriggerChildEvals;
    void* character = context != nullptr
                          ? *reinterpret_cast<void**>(static_cast<unsigned char*>(context) + 0x48)
                          : nullptr;
    const int piety =
        character != nullptr ? static_cast<Tier2Character*>(character)->piety : 0;
    const int threshold = *reinterpret_cast<int*>(static_cast<unsigned char*>(self) + 0x2c);
    g_tier2LinkByteSeen = context != nullptr
                              ? *reinterpret_cast<unsigned char*>(
                                    static_cast<unsigned char*>(context) + 0xd4)
                              : -1;
    if (g_tier2LinkByteSeen == 0)
        return 0;
    return piety >= threshold ? 1 : 0;
}

unsigned char __cdecl StandInTier2TriggerEvaluate(void* self, void* context)
{
    ++g_tier2TriggerOwnerEvals;
    unsigned char answer = 0;
    auto** begin = *reinterpret_cast<void***>(static_cast<unsigned char*>(self) + 0x10);
    auto** end = *reinterpret_cast<void***>(static_cast<unsigned char*>(self) + 0x18);
    for (auto** child = begin; begin != nullptr && child < end; ++child)
    {
        if (*child == nullptr)
            continue;
        auto slot = reinterpret_cast<unsigned char(__cdecl*)(void*, void*)>(
            (*static_cast<void***>(*child))[6]);
        answer = static_cast<unsigned char>(answer | slot(*child, context));
    }
    return answer;
}

unsigned char __cdecl StandInTier2SentinelEval(void*, void*) { return 0; }
void __cdecl StandInTier2SentinelRun(void*, void*) {}

void __cdecl StandInTier2ParseTrigger(void* owner)
{
    ++g_tier2TriggerParses;
    auto* bytes = static_cast<unsigned char*>(owner);
    g_tier2VtableOk =
        *reinterpret_cast<void***>(bytes) == reinterpret_cast<void**>(g_tier2TriggerVtable) &&
        *reinterpret_cast<std::uint32_t*>(bytes + 0x28) == 0x34c8;
    const auto* text = reinterpret_cast<const std::string*>(bytes + 0x60);
    std::snprintf(g_tier2LastTriggerText, sizeof(g_tier2LastTriggerText), "%s", text->c_str());

    if (g_tier2FaultParse)
    {
        g_tier2FaultParse = false;
        *reinterpret_cast<volatile int*>(16) = 1;
    }

    SetTier2Children(bytes, g_tier2TriggerChildren, 0);
    const char* prefix = "piety >= ";
    const std::size_t prefixLength = std::strlen(prefix);
    if (std::strncmp(g_tier2LastTriggerText, prefix, prefixLength) == 0)
    {
        const char* number = g_tier2LastTriggerText + prefixLength;
        if (number[0] >= '0' && number[0] <= '9')
        {
            g_tier2Threshold = std::atoi(number);
            *reinterpret_cast<int*>(g_tier2TriggerChild + 0x2c) = g_tier2Threshold;
            g_tier2TriggerChildren[0] = g_tier2TriggerChild;
            SetTier2Children(bytes, g_tier2TriggerChildren, 1);
        }
    }
    else if (std::strstr(g_tier2LastTriggerText, "telemetry_keys") != nullptr)
    {
        g_tier2TelemetryChildren[0] = g_tier2TelemetryWealth;
        g_tier2TelemetryChildren[1] = g_tier2TelemetryAge;
        g_tier2TelemetryChildren[2] = g_tier2TelemetryUnknown;
        g_tier2TelemetryChildren[3] = g_tier2TelemetryDynamic;
        g_tier2TelemetryChildren[4] = g_tier2TelemetryOutOfSpace;
        SetTier2Children(bytes, g_tier2TelemetryChildren, 5);
    }
}

void __cdecl StandInTier2EffectLeafRun(void* self, void* context)
{
    ++g_tier2EffectRuns;
    void* character = context != nullptr
                          ? *reinterpret_cast<void**>(static_cast<unsigned char*>(context) + 0x48)
                          : nullptr;
    if (character != nullptr)
        static_cast<Tier2Character*>(character)->prestige =
            *reinterpret_cast<int*>(static_cast<unsigned char*>(self) + 0x2c);
}

void WalkTier2Children(void* self, void* context, int& counter)
{
    g_tier2AbortByteSeen = context != nullptr
                               ? *reinterpret_cast<unsigned char*>(
                                     static_cast<unsigned char*>(context) + 0xd5)
                               : -1;
    if (g_tier2AbortByteSeen != 0)
        return;
    ++counter;
    auto** begin = *reinterpret_cast<void***>(static_cast<unsigned char*>(self) + 0x10);
    auto** end = *reinterpret_cast<void***>(static_cast<unsigned char*>(self) + 0x18);
    for (auto** child = begin; begin != nullptr && child < end; ++child)
    {
        if (*child == nullptr)
            continue;
        auto slot = reinterpret_cast<void(__cdecl*)(void*, void*)>(
            (*static_cast<void***>(*child))[12]);
        slot(*child, context);
    }
}

void __cdecl StandInTier2Walker(void* self, void* context)
{
    WalkTier2Children(self, context, g_tier2EffectWalkerCalls);
}

void __cdecl StandInTier2NestedWalker(void* self, void* context)
{
    WalkTier2Children(self, context, g_tier2NestedWalkerCalls);
}

void SetTier2EffectOwnerChildren(void* block, int count)
{
    SetTier2Children(static_cast<unsigned char*>(block), g_tier2EffectChildren, count);
}

void __cdecl StandInTier2ParseEffect(void* block)
{
    ++g_tier2EffectParses;
    auto* bytes = static_cast<unsigned char*>(block);
    g_tier2VtableOk =
        *reinterpret_cast<void***>(bytes) == reinterpret_cast<void**>(g_tier2EffectVtable);
    const auto* text = reinterpret_cast<const std::string*>(bytes + 0x60);
    std::snprintf(g_tier2LastEffectText, sizeof(g_tier2LastEffectText), "%s", text->c_str());

    if (g_tier2FaultParse)
    {
        g_tier2FaultParse = false;
        *reinterpret_cast<volatile int*>(16) = 1;
    }

    for (void*& child : g_tier2EffectChildren) child = nullptr;
    for (void*& child : g_tier2NestedChildren) child = nullptr;
    SetTier2EffectOwnerChildren(block, 0);

    int count = 0;
    const char* script = g_tier2LastEffectText;
    const char* prestige = std::strstr(script, "prestige = ");
    if (std::strstr(script, "null_child") != nullptr)
    {
        *reinterpret_cast<int*>(g_tier2EffectLeaf + 0x2c) = 9;
        g_tier2EffectChildren[count++] = nullptr;
        g_tier2EffectChildren[count++] = g_tier2EffectLeaf;
    }
    else if (std::strstr(script, "unknown_effect") != nullptr)
    {
        if (prestige != nullptr)
        {
            *reinterpret_cast<int*>(g_tier2EffectLeaf + 0x2c) = std::atoi(prestige + 11);
            g_tier2EffectChildren[count++] = g_tier2EffectLeaf;
        }
        g_tier2EffectChildren[count++] = g_tier2Sentinel;
    }
    else if (std::strstr(script, "if = {") != nullptr)
    {
        *reinterpret_cast<int*>(g_tier2NestedLeaf + 0x2c) = 7;
        g_tier2NestedChildren[0] = g_tier2NestedLeaf;
        SetTier2Children(g_tier2NestedBlock, g_tier2NestedChildren, 1);
        g_tier2EffectChildren[count++] = g_tier2NestedBlock;
    }
    else if (prestige != nullptr)
    {
        *reinterpret_cast<int*>(g_tier2EffectLeaf + 0x2c) = std::atoi(prestige + 11);
        g_tier2EffectChildren[count++] = g_tier2EffectLeaf;
    }
    SetTier2EffectOwnerChildren(block, count);
}

std::uintptr_t g_tier2ScriptedTriggerVtable[18];
std::uintptr_t g_tier2ScriptedEffectVtable[16];
alignas(16) unsigned char g_tier2ScriptedTrue[0x88];
alignas(16) unsigned char g_tier2ScriptedFalse[0x88];
alignas(16) unsigned char g_tier2ScriptedEffectDef[0x80];
alignas(16) unsigned char g_tier2ScriptedForeign[0x80];
alignas(16) unsigned char g_tier2ScriptedFalseChild[0x80];
void* g_tier2ScriptedTrueChildren[1];
void* g_tier2ScriptedFalseChildren[1];
void* g_tier2ScriptedEffectChildren[1];
char g_tier2LastScriptedName[128] = {};
int g_tier2ScriptedLookups = 0;
bool g_tier2FaultScriptedLookup = false;
bool g_tier2FaultScriptedEvaluate = false;


const char* Tier2MsStringText(const void* text) {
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

std::uintptr_t g_tier2TraitVtable[32];
alignas(16) unsigned char g_tier2TraitRecord[0x80];
alignas(16) unsigned char g_tier2TechRecord[0x478];
void* g_tier2TraitRegistryObject = nullptr;
void* g_tier2TraitRegistryCell = &g_tier2TraitRegistryObject;
unsigned char g_tier2TraitHit = 0;
unsigned int g_tier2TechCount = 0;
char g_tier2TraitName[64] = "standin_trait_name";
char g_tier2TechName[64] = "standin_tech";

void PlaceTier2String(unsigned char* object, std::size_t offset, const char* text) {
    const std::size_t length = std::strlen(text);
    std::memcpy(object + offset, text, length + 1);
    const std::uint64_t size = length;
    const std::uint64_t capacity = 0xf;
    std::memcpy(object + offset + 0x10, &size, sizeof(size));
    std::memcpy(object + offset + 0x18, &capacity, sizeof(capacity));
}

unsigned char __cdecl StandInTier2TraitFound(void*) { return g_tier2TraitHit; }

void* __cdecl StandInTier2TraitFind(void*, void* nameString) {
    const char* name = nameString != nullptr ? Tier2MsStringText(nameString) : "";
    g_tier2TraitHit =
        g_tier2TraitName[0] != '\0' && std::strcmp(name, g_tier2TraitName) == 0 ? 1 : 0;
    return g_tier2TraitRecord;
}

unsigned int __cdecl StandInTier2TechCount() { return g_tier2TechCount; }

void* __cdecl StandInTier2TechRecord(unsigned int index) {
    return index == 0 && g_tier2TechCount > 0 ? g_tier2TechRecord : nullptr;
}

unsigned char __cdecl StandInTier2NameEquals(void* field, const char* text) {
    if (field == nullptr || text == nullptr) return 0;
    return std::strcmp(Tier2MsStringText(field), text) == 0 ? 1 : 0;
}

void __cdecl StandInTier2Log(int, const char*) {}

void* __cdecl StandInScriptedTriggerTable() { return &g_tier2ScriptedTrue; }

void* __cdecl StandInScriptedTriggerByName(void*, void* nameString) {
    ++g_tier2ScriptedLookups;
    if (g_tier2FaultScriptedLookup) {
        g_tier2FaultScriptedLookup = false;
        *reinterpret_cast<volatile int*>(16) = 1;
    }
    const char* name = nameString != nullptr ? Tier2MsStringText(nameString) : "";
    std::snprintf(g_tier2LastScriptedName, sizeof(g_tier2LastScriptedName), "%s", name);
    if (std::strcmp(name, "standin_true_trigger") == 0) return g_tier2ScriptedTrue;
    if (std::strcmp(name, "standin_false_trigger") == 0) return g_tier2ScriptedFalse;
    if (std::strcmp(name, "standin_wrong_class") == 0) return g_tier2ScriptedForeign;
    if (std::strcmp(name, "piety") == 0) return g_tier2ScriptedTrue;
    if (std::strcmp(name, "standin_trait_name") == 0) return g_tier2ScriptedTrue;
    if (std::strcmp(name, "standin_tech") == 0) return g_tier2ScriptedTrue;
    if (std::strncmp(name, "standin_bulk_trigger_", 21) == 0) return g_tier2ScriptedTrue;
    return g_tier2ScriptedForeign;
}

void* __cdecl StandInScriptedEffectTable() { return &g_tier2ScriptedEffectDef; }

void* __cdecl StandInScriptedEffectByName(void*, void* nameString) {
    ++g_tier2ScriptedLookups;
    if (g_tier2FaultScriptedLookup) {
        g_tier2FaultScriptedLookup = false;
        *reinterpret_cast<volatile int*>(16) = 1;
    }
    const char* name = nameString != nullptr ? Tier2MsStringText(nameString) : "";
    std::snprintf(g_tier2LastScriptedName, sizeof(g_tier2LastScriptedName), "%s", name);
    if (std::strcmp(name, "standin_effect") == 0) return g_tier2ScriptedEffectDef;
    return g_tier2ScriptedForeign;
}

void BuildStandInTier2()
{
    BuildScopeStandIn();

    for (std::uintptr_t& slot : g_tier2TriggerVtable)
        slot = reinterpret_cast<std::uintptr_t>(&StandInBool);
    for (std::uintptr_t& slot : g_tier2EffectVtable)
        slot = reinterpret_cast<std::uintptr_t>(&StandInBool);
    for (std::uintptr_t& slot : g_tier2TriggerChildVtable)
        slot = reinterpret_cast<std::uintptr_t>(&StandInBool);
    for (std::uintptr_t& slot : g_tier2EffectChildVtable)
        slot = reinterpret_cast<std::uintptr_t>(&StandInBool);
    for (std::uintptr_t& slot : g_tier2NestedVtable)
        slot = reinterpret_cast<std::uintptr_t>(&StandInBool);
    for (std::uintptr_t& slot : g_tier2SentinelVtable)
        slot = reinterpret_cast<std::uintptr_t>(&StandInBool);

    g_tier2TriggerVtable[0] = reinterpret_cast<std::uintptr_t>(&StandInTier2TriggerDestroy);
    g_tier2TriggerVtable[6] = reinterpret_cast<std::uintptr_t>(&StandInTier2TriggerEvaluate);
    g_tier2TriggerVtable[7] = reinterpret_cast<std::uintptr_t>(&StandInTier2ParseTrigger);

    g_tier2EffectVtable[0] = reinterpret_cast<std::uintptr_t>(&StandInTier2EffectDestroy);
    g_tier2EffectVtable[6] = reinterpret_cast<std::uintptr_t>(&StandInTier2ParseEffect);
    g_tier2EffectVtable[12] = reinterpret_cast<std::uintptr_t>(&StandInTier2Walker);

    g_tier2TriggerChildVtable[0] = reinterpret_cast<std::uintptr_t>(&StandInTier2TriggerDestroy);
    g_tier2TriggerChildVtable[6] = reinterpret_cast<std::uintptr_t>(&StandInTier2TriggerChildEval);

    g_tier2EffectChildVtable[0] = reinterpret_cast<std::uintptr_t>(&StandInTier2EffectDestroy);
    g_tier2EffectChildVtable[12] = reinterpret_cast<std::uintptr_t>(&StandInTier2EffectLeafRun);

    g_tier2NestedVtable[0] = reinterpret_cast<std::uintptr_t>(&StandInTier2EffectDestroy);
    g_tier2NestedVtable[12] = reinterpret_cast<std::uintptr_t>(&StandInTier2NestedWalker);

    g_tier2SentinelVtable[0] = reinterpret_cast<std::uintptr_t>(&StandInTier2EffectDestroy);
    g_tier2SentinelVtable[6] = reinterpret_cast<std::uintptr_t>(&StandInTier2SentinelEval);
    g_tier2SentinelVtable[12] = reinterpret_cast<std::uintptr_t>(&StandInTier2SentinelRun);

    std::memset(g_tier2TriggerChild, 0, sizeof(g_tier2TriggerChild));
    std::memset(g_tier2EffectLeaf, 0, sizeof(g_tier2EffectLeaf));
    std::memset(g_tier2Sentinel, 0, sizeof(g_tier2Sentinel));
    std::memset(g_tier2NestedBlock, 0, sizeof(g_tier2NestedBlock));
    std::memset(g_tier2NestedLeaf, 0, sizeof(g_tier2NestedLeaf));

    *reinterpret_cast<void**>(g_tier2TriggerChild) = g_tier2TriggerChildVtable;
    *reinterpret_cast<void**>(g_tier2EffectLeaf) = g_tier2EffectChildVtable;
    *reinterpret_cast<void**>(g_tier2Sentinel) = g_tier2SentinelVtable;
    *reinterpret_cast<void**>(g_tier2NestedBlock) = g_tier2NestedVtable;
    *reinterpret_cast<void**>(g_tier2NestedLeaf) = g_tier2EffectChildVtable;

    std::memset(g_tier2ScriptedTriggerVtable, 0, sizeof(g_tier2ScriptedTriggerVtable));
    std::memset(g_tier2ScriptedEffectVtable, 0, sizeof(g_tier2ScriptedEffectVtable));
    g_tier2ScriptedTriggerVtable[0] =
        reinterpret_cast<std::uintptr_t>(&StandInTier2TriggerDestroy);
    g_tier2ScriptedTriggerVtable[6] = reinterpret_cast<std::uintptr_t>(&StandInMtthEntryTrigger);
    g_tier2ScriptedEffectVtable[0] =
        reinterpret_cast<std::uintptr_t>(&StandInTier2EffectDestroy);
    g_tier2ScriptedEffectVtable[12] = reinterpret_cast<std::uintptr_t>(&StandInTier2Walker);

    std::memset(g_tier2ScriptedTrue, 0, sizeof(g_tier2ScriptedTrue));
    std::memset(g_tier2ScriptedFalse, 0, sizeof(g_tier2ScriptedFalse));
    std::memset(g_tier2ScriptedEffectDef, 0, sizeof(g_tier2ScriptedEffectDef));
    std::memset(g_tier2ScriptedForeign, 0, sizeof(g_tier2ScriptedForeign));
    std::memset(g_tier2ScriptedFalseChild, 0, sizeof(g_tier2ScriptedFalseChild));

    *reinterpret_cast<void**>(g_tier2ScriptedTrue) = g_tier2ScriptedTriggerVtable;
    *reinterpret_cast<void**>(g_tier2ScriptedFalse) = g_tier2ScriptedTriggerVtable;
    *reinterpret_cast<void**>(g_tier2ScriptedEffectDef) = g_tier2ScriptedEffectVtable;
    *reinterpret_cast<void**>(g_tier2ScriptedForeign) = g_tier2SentinelVtable;
    *reinterpret_cast<void**>(g_tier2ScriptedFalseChild) = g_tier2TriggerChildVtable;
    *reinterpret_cast<std::uint32_t*>(g_tier2ScriptedFalseChild + 0x28) = 10062;  // piety
    *reinterpret_cast<int*>(g_tier2ScriptedFalseChild + 0x2c) = 100;

    g_tier2ScriptedTrueChildren[0] = g_tier2TriggerChild;
    g_tier2ScriptedFalseChildren[0] = g_tier2ScriptedFalseChild;
    g_tier2ScriptedEffectChildren[0] = g_tier2EffectLeaf;
    SetTier2Children(g_tier2ScriptedTrue, g_tier2ScriptedTrueChildren, 1);
    SetTier2Children(g_tier2ScriptedFalse, g_tier2ScriptedFalseChildren, 1);
    SetTier2Children(g_tier2ScriptedEffectDef, g_tier2ScriptedEffectChildren, 1);

    std::memset(g_tier2TraitVtable, 0, sizeof(g_tier2TraitVtable));
    for (std::uintptr_t& slot : g_tier2TraitVtable)
        slot = reinterpret_cast<std::uintptr_t>(&StandInBool);
    g_tier2TraitVtable[0xE8 / sizeof(void*)] =
        reinterpret_cast<std::uintptr_t>(&StandInTier2TraitFound);
    std::memset(g_tier2TraitRecord, 0, sizeof(g_tier2TraitRecord));
    *reinterpret_cast<void**>(g_tier2TraitRecord) = g_tier2TraitVtable;
    g_tier2TraitRegistryObject = g_tier2TraitRecord;
    g_tier2TraitHit = 0;
    std::memset(g_tier2TechRecord, 0, sizeof(g_tier2TechRecord));
    PlaceTier2String(g_tier2TechRecord, 0x450, g_tier2TechName);
    g_tier2TechCount = 0;

    *reinterpret_cast<std::uint32_t*>(g_tier2TriggerChild + 0x28) = 10062;  // piety
    *reinterpret_cast<std::uint32_t*>(g_tier2EffectLeaf + 0x28) = 10405;     // prestige
    *reinterpret_cast<std::uint32_t*>(g_tier2NestedLeaf + 0x28) = 10405;
    *reinterpret_cast<std::uint32_t*>(g_tier2NestedBlock + 0x28) = 10005;    // if
    *reinterpret_cast<std::uint32_t*>(g_tier2Sentinel + 0x28) = 0x363f;      // unknown effect

    std::memset(g_tier2TelemetryWealth, 0, sizeof(g_tier2TelemetryWealth));
    std::memset(g_tier2TelemetryAge, 0, sizeof(g_tier2TelemetryAge));
    std::memset(g_tier2TelemetryUnknown, 0, sizeof(g_tier2TelemetryUnknown));
    std::memset(g_tier2TelemetryDynamic, 0, sizeof(g_tier2TelemetryDynamic));
    std::memset(g_tier2TelemetryOutOfSpace, 0, sizeof(g_tier2TelemetryOutOfSpace));
    *reinterpret_cast<void**>(g_tier2TelemetryWealth) = g_tier2TriggerChildVtable;
    *reinterpret_cast<void**>(g_tier2TelemetryAge) = g_tier2TriggerChildVtable;
    *reinterpret_cast<void**>(g_tier2TelemetryUnknown) = g_tier2TriggerChildVtable;
    *reinterpret_cast<void**>(g_tier2TelemetryDynamic) = g_tier2TriggerChildVtable;
    *reinterpret_cast<void**>(g_tier2TelemetryOutOfSpace) = g_tier2TriggerChildVtable;
    *reinterpret_cast<std::uint32_t*>(g_tier2TelemetryWealth + 0x28) = 10070;  // wealth
    *reinterpret_cast<std::uint32_t*>(g_tier2TelemetryAge + 0x28) = 10071;     // age
    *reinterpret_cast<std::uint32_t*>(g_tier2TelemetryUnknown + 0x28) = 40000; // unnamed
    *reinterpret_cast<std::uint32_t*>(g_tier2TelemetryDynamic + 0x28) = 20000; // interned above
    *reinterpret_cast<std::uint32_t*>(g_tier2TelemetryOutOfSpace + 0x28) =
        kTokenSpaceMaxId + 1;

    std::memset(g_tier2NameArray, 0, sizeof(g_tier2NameArray));
    g_tier2NameArray[10005] = &g_tier2IfName;
    g_tier2NameArray[10062] = &g_tier2PietyName;
    g_tier2NameArray[10070] = &g_tier2WealthName;
    g_tier2NameArray[10071] = &g_tier2AgeName;
    g_tier2NameArray[10405] = &g_tier2PrestigeName;
    g_tier2NameArray[20000] = &g_tier2DynamicName;

    std::memset(g_tier2Context, 0, sizeof(g_tier2Context));
    *reinterpret_cast<void**>(g_tier2Context) = g_scopeVtable;
    *reinterpret_cast<void**>(g_tier2Context + 0x48) = &g_tier2CharacterA;
    *reinterpret_cast<void**>(g_tier2Context + 0x50) = &g_tier2CharacterA;
    *reinterpret_cast<void**>(g_tier2Context + 0xb0) = g_tier2Context;
    *reinterpret_cast<void**>(g_tier2Context + 0xb8) = g_tier2Context;
    *reinterpret_cast<void**>(g_tier2Context + 0xc0) = g_tier2Context;
    g_tier2Context[0xd4] = 0;
    g_tier2Context[0xd5] = 1;
}

void BuildStandInEngine() {
    for (std::uintptr_t& slot : g_triggerVtable) slot = reinterpret_cast<std::uintptr_t>(&StandInBool);
    for (std::uintptr_t& slot : g_effectVtable) slot = reinterpret_cast<std::uintptr_t>(&StandInBool);
    g_triggerVtable[0] = reinterpret_cast<std::uintptr_t>(&StandInDestroy);
    g_effectVtable[0] = reinterpret_cast<std::uintptr_t>(&StandInDestroy);
    g_effectVtable[3] = reinterpret_cast<std::uintptr_t>(&StandInEffectCursor);
    g_effectVtable[7] = reinterpret_cast<std::uintptr_t>(&StandInEffectValue);
    g_effectVtable[12] = reinterpret_cast<std::uintptr_t>(&StandInEffectBaseWalker);
    for (std::uintptr_t& slot : g_effectChildVtable) slot = reinterpret_cast<std::uintptr_t>(&StandInBool);
    g_effectChildVtable[0] = reinterpret_cast<std::uintptr_t>(&StandInDestroy);
    g_effectChildVtable[12] = reinterpret_cast<std::uintptr_t>(&StandInParsedChild);
    for (std::uintptr_t& slot : g_customTooltipVtable)
        slot = reinterpret_cast<std::uintptr_t>(&StandInBool);
    for (std::uintptr_t& slot : g_hiddenTooltipVtable)
        slot = reinterpret_cast<std::uintptr_t>(&StandInBool);
    g_customTooltipVtable[0] = reinterpret_cast<std::uintptr_t>(&StandInWrapperDtor);
    g_hiddenTooltipVtable[0] = reinterpret_cast<std::uintptr_t>(&StandInWrapperDtor);
    g_customTooltipVtable[12] = reinterpret_cast<std::uintptr_t>(&StandInEffectBaseWalker);
    g_hiddenTooltipVtable[12] = reinterpret_cast<std::uintptr_t>(&StandInEffectBaseWalker);
    g_customTooltipVtable[8] = reinterpret_cast<std::uintptr_t>(&StandInBool);
    g_hiddenTooltipVtable[8] = reinterpret_cast<std::uintptr_t>(&StandInBool);
    for (std::uintptr_t& slot : g_triggerCustomTooltipVtable)
        slot = reinterpret_cast<std::uintptr_t>(&StandInBool);
    g_triggerCustomTooltipVtable[0] = reinterpret_cast<std::uintptr_t>(&StandInWrapperDtor);
    g_triggerCustomTooltipVtable[6] = reinterpret_cast<std::uintptr_t>(&StandInEvaluateChildrenAnd);
    g_effectChildMarker.vtable = g_effectChildVtable;
    g_ctorTrigger = reinterpret_cast<std::uintptr_t>(&StandInCtorTrigger);
    g_ctorEffect = reinterpret_cast<std::uintptr_t>(&StandInCtorEffect);
}

std::vector<std::string> g_pluginLog;
bool g_loggingProvided = false;
bool g_addressLibraryProvided = false;
bool g_trampolineProvided = false;
bool g_userDirectoryProvided = false;
int g_installedId = -1;
int g_creatorInstalledId = -1;
int g_effectInstalledId = -1;
int g_pumpInstalledId = -1;
void* g_creatorDetour = nullptr;
void* g_effectDetour = nullptr;
void* g_pumpDetour = nullptr;
void* g_worldCtorDetour = nullptr;
int g_worldCtorInstalledId = -1;
int g_worldCtorTrampolineCalls = 0;
int g_dailyUpdateInstalledId = -1;
void* g_dailyUpdateDetour = nullptr;
int g_dailyUpdateTrampolineCalls = 0;
void* g_dailyUpdateTrampolineWorld = nullptr;
int g_dailyTrampolineFlagCount = -1;
void* g_sweepMonitorStore = nullptr;
bool g_refuseDailyUpdate = false;
int g_trampolineCalls = 0;
int g_effectTrampolineCalls = 0;
int g_pumpTrampolineCalls = 0;

}  // namespace ck2net_test
