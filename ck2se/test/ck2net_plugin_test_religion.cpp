// The religion_group and religion content kinds: the shape D pair, the source 0x1a50 /
// DB-visible clone 0x1aa0 split of FUN_140991270, the clone finaliser chain (FUN_14099D5C0
// parent/reformed link and FUN_14099EB30 intermarry), the five named modifier blocks, and the
// create-only / modify-existing rules.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

int g_religionCtorCalls = 0;
int g_religionGroupCtorCalls = 0;
int g_religionCloneCalls = 0;
int g_religionLinkerCalls = 0;
int g_religionFinaliserCalls = 0;
bool g_religionContentMode = false;

namespace {

constexpr std::size_t kReligionDbSize = 0xf0;
constexpr std::size_t kReligionGroupObjectSize = 0x1d0;
constexpr std::size_t kReligionSourceSize = 0x1a50;
constexpr std::size_t kReligionCloneSize = 0x1aa0;
constexpr int kReligionGroupCount = 8;
constexpr int kReligionSourceCount = 8;
constexpr int kReligionCloneCount = 8;
constexpr int kReligionBuckets = 64;
constexpr int kReligionHashNodeCount = 64;
constexpr int kReligionOrderNodeCount = 16;

alignas(16) unsigned char g_religionDb[kReligionDbSize];
alignas(16) unsigned char g_religionGroups[kReligionGroupCount][kReligionGroupObjectSize];
alignas(16) unsigned char g_religionSources[kReligionSourceCount][kReligionSourceSize];
alignas(16) unsigned char g_religionClonesArray[kReligionCloneCount][kReligionCloneSize];
alignas(16) unsigned char g_religionGroupSentinel[kReligionGroupObjectSize];
alignas(16) unsigned char g_religionDefaultSentinel[kReligionSourceSize];
alignas(16) unsigned char g_religionCloneLists[kReligionCloneCount][0x20 * 8];
int g_religionGroupCount = 0;
int g_religionSourceCount = 0;
int g_religionCloneCount = 0;
int g_religionHashNodeCount = 0;
int g_religionOrderNodeCount = 0;
void* g_religionDbSlot = nullptr;
void* g_religionBuckets[kReligionBuckets];
struct ReligionHashNode { void* object; void* next; };
ReligionHashNode g_religionHashNodes[kReligionHashNodeCount];
alignas(8) unsigned char g_religionOrderNodes[kReligionOrderNodeCount][0x38];

bool ReligionStringIsHeap(const void* object, std::size_t offset) {
    const auto* bytes = static_cast<const unsigned char*>(object) + offset;
    std::size_t capacity = 0;
    std::memcpy(&capacity, bytes + 0x18, sizeof(capacity));
    return capacity >= 16;
}

void InitEmptyStringAt(void* object, std::size_t offset) {
    auto* bytes = static_cast<unsigned char*>(object) + offset;
    std::memset(bytes, 0, 0x20);
    const std::size_t capacity = 15;
    std::memcpy(bytes + 0x18, &capacity, sizeof(capacity));
}

void AssignStringAt(void* object, std::size_t offset, const std::string& text) {
    InitEmptyStringAt(object, offset);
    TestAssignString(static_cast<unsigned char*>(object) + offset, text.data(), text.size());
}

std::string ReligionStringAt(const void* object, std::size_t offset) {
    if (object == nullptr) return {};
    const auto* bytes = static_cast<const unsigned char*>(object) + offset;
    std::size_t size = 0;
    std::size_t capacity = 0;
    std::memcpy(&size, bytes + 0x10, sizeof(size));
    std::memcpy(&capacity, bytes + 0x18, sizeof(capacity));
    if (size > 4096) return {};
    if (capacity < 16) return std::string(reinterpret_cast<const char*>(bytes), size);
    const char* data = nullptr;
    std::memcpy(&data, bytes, sizeof(data));
    return data != nullptr ? std::string(data, size) : std::string();
}

std::uint32_t ReligionNameHash(const std::string& text) {
    std::uint32_t hash = 0;
    for (unsigned char c : text)
        hash = static_cast<std::uint32_t>((static_cast<int>(c) + hash) * 0x3d);
    return hash;
}

void SetVectorEmpty(void* object, std::size_t offset) {
    auto* bytes = static_cast<unsigned char*>(object) + offset;
    std::memset(bytes, 0, 0x18);
}

void ResetObjectBody(void* object, std::size_t size) {
    std::memset(object, 0, size);
}

void WriteGroupName(void* object, const std::string& name) {
    AssignStringAt(object, 0x28, name);
    AssignStringAt(object, 0x48, name);
    AssignStringAt(object, 0x68, name);
}

void WriteReligionName(void* object, const char* name) {
    AssignStringAt(object, 0x1e8, name != nullptr ? name : "");
}

void InitReligionStrings(void* object) {
    for (std::size_t offset : {std::size_t{0x140}, std::size_t{0x160}, std::size_t{0x180},
                               std::size_t{0x1a0}, std::size_t{0x1c0}, std::size_t{0x208},
                               std::size_t{0x268}, std::size_t{0x2a8}, std::size_t{0x2c8},
                               std::size_t{0x1830}, std::size_t{0x1850}, std::size_t{0x1870},
                               std::size_t{0x1890}, std::size_t{0x18b0}, std::size_t{0x18d0}})
        InitEmptyStringAt(object, offset);
}

void InitReligionVectors(void* object) {
    for (std::size_t offset : {std::size_t{0xb8}, std::size_t{0xd0}, std::size_t{0xe8},
                               std::size_t{0x18f0}, std::size_t{0x1908}, std::size_t{0x1938},
                               std::size_t{0x1998}, std::size_t{0x19b0}, std::size_t{0x19c8},
                               std::size_t{0x19e0}, std::size_t{0x1a30}})
        SetVectorEmpty(object, offset);
}

void DeepCopyStrings(void* clone, const void* source) {
    for (std::size_t offset : {std::size_t{0x140}, std::size_t{0x160}, std::size_t{0x180},
                               std::size_t{0x1a0}, std::size_t{0x1c0}, std::size_t{0x208},
                               std::size_t{0x268}, std::size_t{0x2a8}, std::size_t{0x2c8},
                               std::size_t{0x1e8}, std::size_t{0x1830}, std::size_t{0x1850},
                               std::size_t{0x1870}, std::size_t{0x1890}, std::size_t{0x18b0},
                               std::size_t{0x18d0}}) {
        const std::string value = ReligionStringAt(source, offset);
        AssignStringAt(clone, offset, value);
    }
}

// Copy the intermarry string list (+0xb8) into the clone's own storage; the source keeps its list.
void DeepCopyNameList(void* clone, const void* source, int cloneIndex) {
    auto* sourceHeader = static_cast<unsigned char*>(const_cast<void*>(source)) + 0xb8;
    auto* begin = *reinterpret_cast<unsigned char**>(sourceHeader);
    auto* end = *reinterpret_cast<unsigned char**>(sourceHeader + 8);
    auto* destHeader = static_cast<unsigned char*>(clone) + 0xb8;
    if (begin == nullptr || end == nullptr || end <= begin) return;
    unsigned char* dest = g_religionCloneLists[cloneIndex % kReligionCloneCount];
    std::memset(dest, 0, 0x20 * 8);
    const std::size_t count = static_cast<std::size_t>(end - begin) / 0x20;
    const std::size_t keep = count < 8 ? count : 8;
    for (std::size_t index = 0; index < keep; ++index) {
        unsigned char* slot = dest + index * 0x20;
        InitEmptyStringAt(slot, 0);
        const std::string item = ReligionStringAt(begin + index * 0x20, 0);
        TestAssignString(slot, item.data(), item.size());
    }
    *reinterpret_cast<unsigned char**>(destHeader) = dest;
    *reinterpret_cast<unsigned char**>(destHeader + 8) = dest + keep * 0x20;
    *reinterpret_cast<unsigned char**>(destHeader + 16) = dest + 8 * 0x20;
}

void RegisterClone(void* db, void* clone) {
    auto* bytes = static_cast<unsigned char*>(db);
    const std::string name = ReligionStringAt(clone, 0x1e8);
    const std::uint32_t bucket = ReligionNameHash(name) % kReligionBuckets;
    auto* node = &g_religionHashNodes[g_religionHashNodeCount++];
    node->object = clone;
    node->next = g_religionBuckets[bucket];
    g_religionBuckets[bucket] = node;
    void* value = clone;
    TestPushBack(bytes + 0x28, &value);
    auto* order = g_religionOrderNodes[g_religionOrderNodeCount++];
    std::memset(order, 0, 0x38);
    *reinterpret_cast<unsigned char**>(order) = static_cast<unsigned char*>(clone) + 0x1e8;
    void* tail = nullptr;
    std::memcpy(&tail, bytes + 0x60, sizeof(tail));
    *reinterpret_cast<void**>(order + 0x20) = tail;
    std::memcpy(bytes + 0x60, &order, sizeof(order));
    std::int32_t orderCount = 0;
    std::memcpy(&orderCount, bytes + 0x68, sizeof(orderCount));
    if (orderCount == 0) std::memcpy(bytes + 0x58, &order, sizeof(order));
    else if (tail != nullptr) std::memcpy(static_cast<unsigned char*>(tail) + 0x28, &order, sizeof(order));
    ++orderCount;
    std::memcpy(bytes + 0x68, &orderCount, sizeof(orderCount));
}

void* AllocateClone(int& cloneIndex) {
    if (g_religionCloneCount >= kReligionCloneCount) return nullptr;
    cloneIndex = g_religionCloneCount++;
    return g_religionClonesArray[cloneIndex];
}

}  // namespace

void* ReligionStandInSlot() {
    if (g_religionDbSlot == nullptr) g_religionDbSlot = g_religionDb;
    return &g_religionDbSlot;
}

void ResetReligionStandIn() {
    std::memset(g_religionDb, 0, sizeof(g_religionDb));
    std::memset(g_religionGroups, 0, sizeof(g_religionGroups));
    std::memset(g_religionSources, 0, sizeof(g_religionSources));
    std::memset(g_religionClonesArray, 0, sizeof(g_religionClonesArray));
    std::memset(g_religionGroupSentinel, 0, sizeof(g_religionGroupSentinel));
    std::memset(g_religionDefaultSentinel, 0, sizeof(g_religionDefaultSentinel));
    std::memset(g_religionCloneLists, 0, sizeof(g_religionCloneLists));
    std::memset(g_religionBuckets, 0, sizeof(g_religionBuckets));
    std::memset(g_religionHashNodes, 0, sizeof(g_religionHashNodes));
    std::memset(g_religionOrderNodes, 0, sizeof(g_religionOrderNodes));
    g_religionGroupCount = 0;
    g_religionSourceCount = 0;
    g_religionCloneCount = 0;
    g_religionHashNodeCount = 0;
    g_religionOrderNodeCount = 0;
    g_religionCtorCalls = 0;
    g_religionGroupCtorCalls = 0;
    g_religionCloneCalls = 0;
    g_religionLinkerCalls = 0;
    g_religionFinaliserCalls = 0;
    AssignStringAt(g_religionGroupSentinel, 0x28, "noreligiongroup");
    AssignStringAt(g_religionGroupSentinel, 0x48, "noreligiongroup");
    AssignStringAt(g_religionGroupSentinel, 0x68, "noreligiongroup");
    const int buckets = kReligionBuckets;
    std::memcpy(g_religionDb + 4, &buckets, sizeof(buckets));
    void* bucketArray = g_religionBuckets;
    std::memcpy(g_religionDb + 8, &bucketArray, sizeof(bucketArray));
    // The loader sets DB+0x70 = 1 before loading so the first religion gets ordinal 1.
    const std::int32_t nextOrdinal = 1;
    std::memcpy(g_religionDb + 0x70, &nextOrdinal, sizeof(nextOrdinal));
}

void* SeedReligionGroupStandIn(const char* name) {
    if (name == nullptr || g_religionGroupCount >= kReligionGroupCount) return nullptr;
    void* object = g_religionGroups[g_religionGroupCount++];
    ResetObjectBody(object, kReligionGroupObjectSize);
    WriteGroupName(object, name);
    SetVectorEmpty(object, 0x140);
    SetVectorEmpty(object, 0x158);
    SetVectorEmpty(object, 0x1b0);
    void* value = object;
    TestPushBack(g_religionDb + 0x10, &value);
    return object;
}

void* SeedReligionStandIn(const char* name) {
    if (name == nullptr || g_religionSourceCount >= kReligionSourceCount) return nullptr;
    void* source = g_religionSources[g_religionSourceCount++];
    ResetObjectBody(source, kReligionSourceSize);
    StandInReligionContentCtor(source, nullptr, nullptr);
    WriteReligionName(source, name);
    int cloneIndex = 0;
    void* clone = AllocateClone(cloneIndex);
    if (clone == nullptr) return nullptr;
    std::memset(clone, 0, kReligionCloneSize);
    std::memcpy(clone, source, kReligionSourceSize);
    DeepCopyStrings(clone, source);
    const void* sourcePtr = source;
    std::memcpy(static_cast<unsigned char*>(clone) + 0x1a50, &sourcePtr, sizeof(sourcePtr));
    std::int32_t ordinal = 0;
    std::memcpy(&ordinal, g_religionDb + 0x70, sizeof(ordinal));
    const std::int32_t next = ordinal + 1;
    std::memcpy(g_religionDb + 0x70, &next, sizeof(next));
    std::memcpy(static_cast<unsigned char*>(source) + 0x100, &ordinal, sizeof(ordinal));
    std::memcpy(static_cast<unsigned char*>(clone) + 0x100, &ordinal, sizeof(ordinal));
    RegisterClone(g_religionDb, clone);
    return clone;
}

void* FindReligionGroupStandIn(const char* name) {
    if (name == nullptr) return nullptr;
    auto** begin = *reinterpret_cast<void***>(g_religionDb + 0x10);
    auto** end = *reinterpret_cast<void***>(g_religionDb + 0x18);
    for (void** cursor = begin; begin != nullptr && cursor != nullptr && cursor < end; ++cursor) {
        void* group = *cursor;
        if (group != nullptr && ReligionStringAt(group, 0x28) == name) return group;
    }
    return nullptr;
}

void* FindReligionStandIn(const char* name) {
    if (name == nullptr) return nullptr;
    const std::uint32_t bucket = ReligionNameHash(name) % kReligionBuckets;
    auto* node = static_cast<ReligionHashNode*>(g_religionBuckets[bucket]);
    while (node != nullptr) {
        if (node->object != nullptr && ReligionStringAt(node->object, 0x1e8) == name)
            return node->object;
        node = static_cast<ReligionHashNode*>(node->next);
    }
    return nullptr;
}

void* ReligionSourceForClone(void* clone) {
    if (clone == nullptr) return nullptr;
    void* source = nullptr;
    std::memcpy(&source, static_cast<unsigned char*>(clone) + 0x1a50, sizeof(source));
    return source;
}

void* ReligionCloneForSource(void* source) {
    if (source == nullptr) return nullptr;
    auto** begin = *reinterpret_cast<void***>(g_religionDb + 0x28);
    auto** end = *reinterpret_cast<void***>(g_religionDb + 0x30);
    for (void** cursor = begin; begin != nullptr && cursor != nullptr && cursor < end; ++cursor) {
        if (*cursor != nullptr && ReligionSourceForClone(*cursor) == source) return *cursor;
    }
    return nullptr;
}

void* __cdecl StandInReligionContentGroupCtor(void* self, void* text, unsigned int) {
    if (self == nullptr) return nullptr;
    ++g_religionGroupCtorCalls;
    ResetObjectBody(self, kReligionGroupObjectSize);
    const std::string name = text != nullptr ? std::string(MsStringText(text)) : std::string();
    WriteGroupName(self, name);
    InitEmptyStringAt(self, 0x88);
    InitEmptyStringAt(self, 0xa8);
    AssignStringAt(self, 0xa8, "PIETY");
    for (std::size_t offset : {std::size_t{0x140}, std::size_t{0x158}, std::size_t{0x1b0}})
        SetVectorEmpty(self, offset);
    const std::int32_t three = 3;
    std::memcpy(static_cast<unsigned char*>(self) + 0x1a0, &three, sizeof(three));
    std::memcpy(static_cast<unsigned char*>(self) + 0x1a4, &three, sizeof(three));
    return self;
}

void* __cdecl StandInReligionContentCtor(void* self, void* parent, void* text) {
    if (self == nullptr) return nullptr;
    ++g_religionCtorCalls;
    ResetObjectBody(self, kReligionSourceSize);
    const std::string name = text != nullptr ? std::string(MsStringText(text)) : std::string();
    WriteReligionName(self, name.c_str());
    InitReligionStrings(self);
    InitReligionVectors(self);
    std::memcpy(static_cast<unsigned char*>(self) + 0x2f8, &parent, sizeof(parent));
    auto* bytes = static_cast<unsigned char*>(self);
    const std::int32_t icon = 1;
    std::memcpy(bytes + 0x104, &icon, sizeof(icon));
    const std::int32_t defaultThree = 3;
    const std::int32_t defaultTwo = 2;
    const std::int32_t one = 1;
    std::memcpy(bytes + 0x1a24, &defaultThree, sizeof(defaultThree));
    std::memcpy(bytes + 0x1a28, &defaultTwo, sizeof(defaultTwo));
    std::memcpy(bytes + 0x181c, &one, sizeof(one));
    std::memcpy(bytes + 0x1820, &one, sizeof(one));
    std::memcpy(bytes + 0x1a18, &one, sizeof(one));
    std::memcpy(bytes + 0x1a19, &one, sizeof(one));
    std::memcpy(bytes + 0x1a2c, &defaultTwo, sizeof(defaultTwo));
    return self;
}

void* __cdecl StandInReligionContentGroupFind(void* database, void* nameString) {
    if (database == nullptr || nameString == nullptr) return &g_religionGroupSentinel;
    const std::string name = MsStringText(nameString);
    auto** begin = *reinterpret_cast<void***>(static_cast<unsigned char*>(database) + 0x10);
    auto** end = *reinterpret_cast<void***>(static_cast<unsigned char*>(database) + 0x18);
    for (void** cursor = begin; begin != nullptr && cursor != nullptr && cursor < end; ++cursor) {
        void* group = *cursor;
        if (group != nullptr && ReligionStringAt(group, 0x28) == name) return group;
    }
    return &g_religionGroupSentinel;
}

void* __cdecl StandInReligionContentFind(void* database, void* nameString) {
    if (database == nullptr || nameString == nullptr) return nullptr;
    const std::string name = MsStringText(nameString);
    const std::uint32_t bucket = ReligionNameHash(name) % kReligionBuckets;
    auto* node = static_cast<ReligionHashNode*>(g_religionBuckets[bucket]);
    while (node != nullptr) {
        if (node->object != nullptr && ReligionStringAt(node->object, 0x1e8) == name)
            return node->object;
        node = static_cast<ReligionHashNode*>(node->next);
    }
    return nullptr;
}

// FUN_140991270: assign the ordinal to the source, clone it into a 0x1aa0 object (source pointer
// at clone+0x1a50), and register the clone in the hash, the DB+0x28 vector and the order list.
void __cdecl StandInReligionContentClone(void* database, void* source) {
    if (database == nullptr || source == nullptr) return;
    ++g_religionCloneCalls;
    auto* db = static_cast<unsigned char*>(database);
    std::int32_t ordinal = 0;
    std::memcpy(&ordinal, db + 0x70, sizeof(ordinal));
    const std::int32_t next = ordinal + 1;
    std::memcpy(db + 0x70, &next, sizeof(next));
    std::memcpy(static_cast<unsigned char*>(source) + 0x100, &ordinal, sizeof(ordinal));
    int cloneIndex = 0;
    void* clone = AllocateClone(cloneIndex);
    if (clone == nullptr) return;
    std::memset(clone, 0, kReligionCloneSize);
    std::memcpy(clone, source, kReligionSourceSize);
    DeepCopyStrings(clone, source);
    DeepCopyNameList(clone, source, cloneIndex);
    std::memcpy(static_cast<unsigned char*>(clone) + 0x1a50, &source, sizeof(source));
    RegisterClone(database, clone);
}

// FUN_14099D5C0: resolve the five single-name slots into pointer caches and inherit the parent's
// empty text fields.
void __cdecl StandInReligionContentLinker(void* clone) {
    if (clone == nullptr) return;
    ++g_religionLinkerCalls;
    auto* bytes = static_cast<unsigned char*>(clone);
    auto resolve = [](const std::string& name) -> void* {
        if (name.empty()) return nullptr;
        return FindReligionStandIn(name.c_str());
    };
    auto valid = [](void* object) {
        return object != nullptr && object != g_religionDefaultSentinel;
    };
    auto slot = [&](std::size_t stringOffset, std::size_t pointerOffset) {
        void* resolved = resolve(ReligionStringAt(clone, stringOffset));
        void* stored = valid(resolved) ? resolved : static_cast<void*>(g_religionDefaultSentinel);
        std::memcpy(bytes + pointerOffset, &stored, sizeof(stored));
    };
    slot(0x140, 0x110);
    slot(0x160, 0x118);
    slot(0x180, 0x120);
    slot(0x1a0, 0x128);
    slot(0x1c0, 0x130);
    void* originalParent = nullptr;
    void* parent = nullptr;
    std::memcpy(&originalParent, bytes + 0x118, sizeof(originalParent));
    std::memcpy(&parent, bytes + 0x110, sizeof(parent));
    if (!valid(originalParent)) std::memcpy(bytes + 0x118, &parent, sizeof(parent));
    void* originalReformed = nullptr;
    std::memcpy(&originalReformed, bytes + 0x128, sizeof(originalReformed));
    void* reformed = nullptr;
    std::memcpy(&reformed, bytes + 0x120, sizeof(reformed));
    if (!valid(originalReformed)) std::memcpy(bytes + 0x128, &reformed, sizeof(reformed));
    if (valid(parent)) {
        for (std::size_t offset : {std::size_t{0x1850}, std::size_t{0x1870}, std::size_t{0x1890},
                                   std::size_t{0x18b0}}) {
            if (!ReligionStringAt(clone, offset).empty()) continue;
            const std::string inherited = ReligionStringAt(parent, offset);
            if (!inherited.empty()) AssignStringAt(clone, offset, inherited);
        }
    }
}

// FUN_14099EB30: resolve the intermarry names into the clone's +0xd0 (religions) and +0xe8
// (groups) pointer vectors, then clear the name list.
void __cdecl StandInReligionContentFinaliser(void* clone) {
    if (clone == nullptr) return;
    ++g_religionFinaliserCalls;
    auto* bytes = static_cast<unsigned char*>(clone);
    auto* header = bytes + 0xb8;
    auto* begin = *reinterpret_cast<unsigned char**>(header);
    auto* end = *reinterpret_cast<unsigned char**>(header + 8);
    if (begin != nullptr && end != nullptr && end > begin) {
        const std::size_t count = static_cast<std::size_t>(end - begin) / 0x20;
        for (std::size_t index = 0; index < count; ++index) {
            const std::string name = ReligionStringAt(begin + index * 0x20, 0);
            void* religion = FindReligionStandIn(name.c_str());
            void* value = nullptr;
            if (religion != nullptr) {
                value = religion;
                TestPushBack(bytes + 0xd0, &value);
            } else {
                void* group = FindReligionGroupStandIn(name.c_str());
                if (group != nullptr) {
                    value = group;
                    TestPushBack(bytes + 0xe8, &value);
                }
            }
        }
    }
    std::memset(header, 0, 0x18);
}

namespace {

const ck2net::Ck2NetFieldDesc* ReligionField(const ck2net::Ck2NetKindDesc& kind,
                                             const char* script) {
    for (std::uint32_t index = 0; index < kind.fieldCount; ++index) {
        if (std::strcmp(kind.fields[index].script, script) == 0) return &kind.fields[index];
    }
    return nullptr;
}

std::vector<std::string> ReadStringVectorAt(void* object, std::size_t offset) {
    std::vector<std::string> out;
    auto* header = static_cast<unsigned char*>(object) + offset;
    auto* begin = *reinterpret_cast<unsigned char**>(header);
    auto* end = *reinterpret_cast<unsigned char**>(header + 8);
    if (begin == nullptr || end == nullptr || end < begin) return out;
    for (auto* cursor = begin; cursor < end; cursor += 0x20)
        out.push_back(ReligionStringAt(cursor, 0));
    return out;
}

std::vector<void*> ReadPointerVectorAt(void* object, std::size_t offset) {
    std::vector<void*> out;
    auto* header = static_cast<unsigned char*>(object) + offset;
    auto* begin = *reinterpret_cast<void***>(header);
    auto* end = *reinterpret_cast<void***>(header + 8);
    if (begin == nullptr || end == nullptr || end < begin) return out;
    return std::vector<void*>(begin, end);
}

std::int32_t ReligionSlot(void* object, std::size_t blockOffset, std::size_t slot) {
    std::int32_t value = 0;
    std::memcpy(&value, static_cast<unsigned char*>(object) + blockOffset + 0x28 + slot * 4,
                sizeof(value));
    return value;
}

struct ReligionFieldBuilder {
    ck2net::content::DeclaredField fields[16] = {};
    int count = 0;

    void Int(const char* name, long long value,
             ck2net::Ck2NetValueType type = ck2net::Ck2NetValueType::Int32) {
        fields[count].field = name;
        fields[count].type = static_cast<std::uint32_t>(type);
        fields[count].integer = value;
        ++count;
    }
    void Bool(const char* name, bool value) {
        Int(name, value ? 1 : 0, ck2net::Ck2NetValueType::Bool);
    }
    void Float(const char* name, float value) {
        std::int32_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        Int(name, bits, ck2net::Ck2NetValueType::Float);
    }
    void String(const char* name, const char* value) {
        fields[count].field = name;
        fields[count].type = static_cast<std::uint32_t>(ck2net::Ck2NetValueType::String);
        fields[count].text = value;
        ++count;
    }
    void List(const char* name, const char* const* items, std::uint32_t itemCount) {
        fields[count].field = name;
        fields[count].type = static_cast<std::uint32_t>(ck2net::Ck2NetValueType::StringList);
        fields[count].items = items;
        fields[count].itemCount = itemCount;
        ++count;
    }
};

}  // namespace

void RunReligionTests(HMODULE module) {
    std::printf("\n[religion: content kinds, source/clone flow, finaliser, blocks, modify-existing]\n");
    using namespace ck2net;
    using namespace ck2net::content;

    auto declareContent = reinterpret_cast<int (*)(const char*, const char*, const char*, int,
                                                    int, const DeclaredField*, int)>(
        GetProcAddress(module, "Ck2NetTest_DeclareContent"));
    auto applyContent = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ApplyContent"));
    auto resetApplied = reinterpret_cast<void (*)()>(
        GetProcAddress(module, "Ck2NetTest_ResetContentApplied"));
    auto clearPending = reinterpret_cast<void (*)()>(
        GetProcAddress(module, "Ck2NetTest_ClearPendingContent"));
    auto setContentRegistry = reinterpret_cast<void (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_SetContentRegistry"));
    auto religionObject = reinterpret_cast<void* (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_ReligionObject"));
    auto religionGroupObject = reinterpret_cast<void* (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_ReligionGroupObject"));
    Check(declareContent != nullptr && applyContent != nullptr && resetApplied != nullptr &&
              clearPending != nullptr && setContentRegistry != nullptr &&
              religionObject != nullptr && religionGroupObject != nullptr,
          "the religion content seams are exported");
    if (declareContent == nullptr || applyContent == nullptr || resetApplied == nullptr ||
        clearPending == nullptr || setContentRegistry == nullptr || religionObject == nullptr ||
        religionGroupObject == nullptr)
        return;
    g_religionContentMode = true;
    clearPending();

    {
        const Ck2NetKindDesc& group = ck2net::content::religion_group::kKind;
        const Ck2NetKindDesc& religion = ck2net::content::religion::kKind;
        Check(group.size == 0x1d0u && group.ctor == 16772u && group.shape == Ck2NetShape::D &&
                  group.nest == Ck2NetNest::None && group.nameOffset == 0x28u &&
                  group.insert.kind == Ck2NetInsert::Vector && group.insert.push == 2900u &&
                  group.find == Ck2NetFind::NameScan && group.findId == 16767u &&
                  group.requiresKinds[0] == '\0' && group.fieldCount == 18u,
              "descriptor: religion_group is shape D parent, vector insert, name-scan finder 16767, "
              "18 fields");
        Check(religion.size == 0x1a50u && religion.ctor == 16782u &&
                  religion.shape == Ck2NetShape::D && religion.nest == Ck2NetNest::Object &&
                  religion.nameOffset == 0x1e8u && religion.idRule == Ck2NetIdRule::NextOrdinal &&
                  religion.idField == 0x100u &&
                  religion.insert.kind == Ck2NetInsert::Parent &&
                  religion.insert.helper == 16760u && religion.insert.push == 2900u &&
                  religion.finaliser == 16819u &&
                  religion.finaliserScope == Ck2NetScope::Object &&
                  religion.find == Ck2NetFind::NameHash && religion.findId == 16866u &&
                  std::strcmp(religion.requiresKinds, "religion_group") == 0 &&
                  std::strcmp(religion.parent.kind, "religion_group") == 0 &&
                  religion.parent.field == 0x2f8u && religion.fieldCount == 96u,
              "descriptor: religion is shape D child under religion_group, clone insert 16760, "
              "finaliser 16819, find 16866, requires religion_group, 96 fields");
        const Ck2NetFieldDesc* intermarry = ReligionField(religion, "intermarry");
        const Ck2NetFieldDesc* parent = ReligionField(religion, "parent");
        const Ck2NetFieldDesc* originalParent = ReligionField(religion, "original_parent");
        const Ck2NetFieldDesc* reformed = ReligionField(religion, "reformed");
        const Ck2NetFieldDesc* originalReformed = ReligionField(religion, "original_reformed");
        const Ck2NetFieldDesc* groupField = ReligionField(religion, "group");
        const Ck2NetFieldDesc* aggression = ReligionField(religion, "aggression");
        const Ck2NetFieldDesc* crosses = ReligionField(religion, "can_excommunicate");
        const Ck2NetFieldDesc* graphical = ReligionField(religion, "graphical_culture");
        Check(intermarry != nullptr && intermarry->offset == 0xb8u &&
                  intermarry->type == Ck2NetValueType::StringList &&
                  (intermarry->access & kCreateOnly) != 0 &&
                  parent != nullptr && parent->offset == 0x140u &&
                  parent->type == Ck2NetValueType::String &&
                  (parent->access & kCreateOnly) != 0 &&
                  originalParent != nullptr && originalParent->offset == 0x160u &&
                  originalParent->type == Ck2NetValueType::String &&
                  (originalParent->access & kCreateOnly) != 0 &&
                  reformed != nullptr && reformed->offset == 0x180u &&
                  (reformed->access & kCreateOnly) != 0 &&
                  originalReformed != nullptr && originalReformed->offset == 0x1a0u &&
                  originalReformed->type == Ck2NetValueType::String &&
                  (originalReformed->access & kCreateOnly) != 0 &&
                  groupField != nullptr && groupField->type == Ck2NetValueType::ParentName &&
                  (groupField->access & kCreateOnly) != 0 &&
                  aggression != nullptr && aggression->offset == 0xb78u &&
                  crosses != nullptr && crosses->offset == 0xb91u &&
                  graphical != nullptr && graphical->type == Ck2NetValueType::GraphicalCultureRef,
              "fields: intermarry/parent/original_parent/reformed/original_reformed/group create-only, "
              "aggression and flags at their offsets, graphical culture ref");
        const KindAudit groupAudit = AuditKind(group);
        const KindAudit religionAudit = AuditKind(religion);
        Check(!groupAudit.failed && groupAudit.fieldCount == 18 &&
                  !religionAudit.failed && religionAudit.fieldCount == 96,
              "self-check: both religion layouts pass the no-game audit");
        Check(std::strcmp(religion_group::kKind.family, "religions") == 0 &&
                  std::strcmp(religion::kKind.family, "religions") == 0,
              "descriptor: both rows keep the shared religions family while religion requires the "
              "religion_group kind name");
    }

    // Create: clone flow, parent/group link, fields on the source before the clone, finaliser and
    // linker on the clone, five named modifier blocks, intermarry pointers, mirror keys.
    {
        ResetReligionStandIn();
        ResetContentStringListStandIn();
        setContentRegistry(ReligionStandInSlot());
        clearPending();
        resetApplied();
        void* shippedGroup = SeedReligionGroupStandIn("shipped_group");
        void* shippedReligion = SeedReligionStandIn("shipped_religion");
        AssignStringAt(shippedReligion, 0x18b0, "Shipped High God");
        Check(shippedGroup != nullptr && shippedReligion != nullptr,
              "create: shipped group and religion seeded");
        g_religionCtorCalls = 0;
        g_religionGroupCtorCalls = 0;

        int declaredGroup = declareContent("religion_group", "testmod", "probe_group", 0, 0,
                                           nullptr, 0);
        const char* intermarryItems[2] = {"shipped_religion", "shipped_group"};
        ReligionFieldBuilder fields;
        fields.String("group", "probe_group");
        fields.String("parent", "shipped_religion");
        fields.String("desc", "probe_desc");
        fields.Bool("can_excommunicate", true);
        fields.Bool("can_demand_religious_conversion", true);
        fields.Bool("pentarchy", true);
        fields.Bool("allow_viking_invasion", true);
        fields.Int("icon", 7);
        fields.Int("ai_convert_other_group", 5);
        fields.Int("aggression", 1250);
        fields.List("intermarry", intermarryItems, 2);
        fields.Float("province.martial", 1.5f);
        fields.Float("character.martial", 0.75f);
        fields.Float("unit_modifier.martial", 0.25f);
        fields.Float("unit_home_modifier.martial", 0.5f);
        fields.Float("character_modifier.martial", 0.25f);
        int declaredReligion = declareContent("religion", "testmod", "probe_religion", 0, 0,
                                              fields.fields, fields.count);
        Check(declaredGroup == 1 && declaredReligion == 1,
              "create: the group and religion declarations record");
        applyContent();
        void* group = religionGroupObject("probe_group");
        void* clone = religionObject("probe_religion");
        void* source = ReligionSourceForClone(clone);
        Check(group != nullptr && clone != nullptr && source != nullptr &&
                  group != shippedGroup && clone != shippedReligion && clone != source,
              "create: the group and the DB-visible clone are found; the source is a separate object");
        Check(g_religionGroupCtorCalls == 1 && g_religionCtorCalls == 1 &&
                  g_religionCloneCalls == 1 && g_religionLinkerCalls == 1 &&
                  g_religionFinaliserCalls == 1,
              "create: one group ctor, one source ctor, one clone insert, one linker and one finaliser");
        Check(FindReligionStandIn("probe_religion") == clone &&
                  FindReligionGroupStandIn("probe_group") == group,
              "create: the clone is what the finder answers and the group scan walks the group DB");
        if (group != nullptr && clone != nullptr && source != nullptr) {
            auto* groupBytes = static_cast<unsigned char*>(group);
            auto* cloneBytes = static_cast<unsigned char*>(clone);
            auto* sourceBytes = static_cast<unsigned char*>(source);
            void* firstNode = nullptr;
            std::memcpy(&firstNode, groupBytes + 0x10, sizeof(firstNode));
            std::int32_t groupCount = 0;
            std::memcpy(&groupCount, groupBytes + 0x20, sizeof(groupCount));
            void* nodeObject = nullptr;
            if (firstNode != nullptr) std::memcpy(&nodeObject, firstNode, sizeof(nodeObject));
            void* parentPointer = nullptr;
            std::memcpy(&parentPointer, sourceBytes + 0x2f8, sizeof(parentPointer));
            void* cloneSource = nullptr;
            std::memcpy(&cloneSource, cloneBytes + 0x1a50, sizeof(cloneSource));
            Check(groupCount == 1 && nodeObject == source && parentPointer == group &&
                      cloneSource == source,
                  "create: the group list holds the source (not the clone), the source's +0x2f8 "
                  "points at the group and the clone's +0x1a50 points at the source");
            std::int32_t sourceOrdinal = 0, cloneOrdinal = 0;
            std::memcpy(&sourceOrdinal, sourceBytes + 0x100, sizeof(sourceOrdinal));
            std::memcpy(&cloneOrdinal, cloneBytes + 0x100, sizeof(cloneOrdinal));
            Check(sourceOrdinal == 2 && cloneOrdinal == 2,
                  "create: FUN_140991270 gave the source and its clone the same next ordinal (2)");
            std::vector<void*> religionVector = ReadPointerVectorAt(g_religionDb, 0x28);
            Check(religionVector.size() == 2 && religionVector[0] == shippedReligion &&
                      religionVector[1] == clone,
                  "create: the DB +0x28 vector holds the shipped clone and the new clone, no source");
            std::int32_t orderCount = 0;
            std::memcpy(&orderCount, g_religionDb + 0x68, sizeof(orderCount));
            Check(orderCount == 2, "create: the DB +0x58 order list gained the clone's node");
            Check(ReligionStringAt(clone, 0x1e8) == "probe_religion" &&
                      ReligionStringAt(clone, 0x2a8) == "probe_desc" &&
                      cloneBytes[0xb91] == 1 && *reinterpret_cast<std::int32_t*>(cloneBytes + 0x104) == 7 &&
                      *reinterpret_cast<std::int32_t*>(cloneBytes + 0x1a28) == 5 &&
                      ReligionStringAt(clone, 0x140) == "shipped_religion",
                  "create: the clone carries the source fields (name, desc, flags, ints, parent string)");
            std::int32_t aggression = 0;
            std::memcpy(&aggression, cloneBytes + 0xb78, sizeof(aggression));
            Check(aggression == 1250,
                  "create: aggression is stored x1000 (1.25 -> 1250)");
            Check(cloneBytes[0xba5] == 1 && cloneBytes[0xb9b] == 1 && cloneBytes[0xb9c] == 1 &&
                      cloneBytes[0xb9e] == 1,
                  "create: the parser mirrors land (can_demand -> +0xba5, pentarchy OR, viking copy)");
            Check(ReligionSlot(clone, 0x338, 85) == 1500 && ReligionSlot(clone, 0x758, 85) == 750 &&
                      ReligionSlot(clone, 0xbb8, 85) == 250 &&
                      ReligionSlot(clone, 0xfd8, 85) == 500 &&
                      ReligionSlot(clone, 0x13f8, 85) == 250,
                  "create: all five embedded blocks took their named martial slot");
            Check(PluginLogged("written into the embedded modifier block at +0x4b4") &&
                      PluginLogged("written into the embedded modifier block at +0x8d4") &&
                      PluginLogged("written into the embedded modifier block at +0xd34") &&
                      PluginLogged("written into the embedded modifier block at +0x1154") &&
                      PluginLogged("written into the embedded modifier block at +0x1574"),
                  "create: the base-aware block writer logs all five block offsets");
            std::vector<void*> marriedReligions = ReadPointerVectorAt(clone, 0xd0);
            std::vector<void*> marriedGroups = ReadPointerVectorAt(clone, 0xe8);
            Check(marriedReligions == std::vector<void*>{shippedReligion} &&
                      marriedGroups == std::vector<void*>{shippedGroup},
                  "create: FUN_14099EB30 on the clone resolved intermarry into +0xd0 religion and "
                  "+0xe8 group pointers");
            Check(ReadStringVectorAt(clone, 0xb8).empty() &&
                      ReadStringVectorAt(source, 0xb8) ==
                          std::vector<std::string>{"shipped_religion", "shipped_group"},
                  "create: the clone's intermarry name list is consumed; the source keeps its copy");
            void* parentCache = nullptr;
            std::memcpy(&parentCache, cloneBytes + 0x110, sizeof(parentCache));
            Check(parentCache == shippedReligion &&
                      ReligionStringAt(clone, 0x18b0) == "Shipped High God",
                  "create: FUN_14099D5C0 on the clone resolved parent into +0x110 and inherited "
                  "high_god_name from it");
        }
        clearPending();
        resetApplied();
        setContentRegistry(nullptr);
        ResetReligionStandIn();
    }

    // Modify-existing: the finder answers the clone, safe fields and named blocks write the clone
    // only (not the source), and create-only fields are refused.
    {
        ResetReligionStandIn();
        ResetContentStringListStandIn();
        setContentRegistry(ReligionStandInSlot());
        clearPending();
        resetApplied();
        void* shippedGroup = SeedReligionGroupStandIn("shipped_group");
        void* shippedOther = SeedReligionStandIn("other_religion");
        void* shipped = SeedReligionStandIn("shipped_religion");
        void* source = ReligionSourceForClone(shipped);
        Check(shipped != nullptr && source != nullptr && shippedOther != nullptr,
              "modify: shipped religion seeded with a source");
        if (shipped != nullptr && source != nullptr) {
            static_cast<unsigned char*>(shipped)[0xb91] = 0;
            const std::int32_t kept = 4242;
            std::memcpy(static_cast<unsigned char*>(shipped) + 0x338 + 0x28 + 42 * 4, &kept,
                        sizeof(kept));
        }
        const int savedCtors = g_religionCtorCalls;
        const int savedClones = g_religionCloneCalls;
        const int savedLinkers = g_religionLinkerCalls;
        const int savedFinalisers = g_religionFinaliserCalls;
        ReligionFieldBuilder fields;
        fields.Bool("can_excommunicate", true);
        fields.String("desc", "changed_desc");
        fields.Float("province.martial", 0.5f);
        Check(declareContent("religion", "testmod", "shipped_religion", 0, 0, fields.fields,
                             fields.count) == 1,
              "modify: the shipped religion declaration records");
        applyContent();
        Check(religionObject("shipped_religion") == shipped &&
                  g_religionCtorCalls == savedCtors && g_religionCloneCalls == savedClones &&
                  g_religionLinkerCalls == savedLinkers &&
                  g_religionFinaliserCalls == savedFinalisers,
              "modify: the clone is written in place; no construct, clone, link or finalise");
        if (shipped != nullptr && source != nullptr) {
            auto* cloneBytes = static_cast<unsigned char*>(shipped);
            Check(cloneBytes[0xb91] == 1 && ReligionStringAt(shipped, 0x2a8) == "changed_desc",
                  "modify: can_excommunicate and desc land on the clone");
            Check(ReligionSlot(shipped, 0x338, 85) == 500 &&
                      ReligionSlot(shipped, 0x338, 42) == 4242,
                  "modify: the province block slot 85 is written and slot 42 kept");
            Check(static_cast<unsigned char*>(source)[0xb91] == 0 &&
                      ReligionSlot(source, 0x338, 85) == 0,
                  "modify: the source is not updated by a clone write");
            Check(PluginLogged("written into the object the registry already answers"),
                  "modify: the write-into is one log line");
        }
        struct Refused { const char* field; const char* value; bool isList; };
        const Refused refused[] = {
            {"group", "shipped_group", false},
            {"parent", "other_religion", false},
            {"original_parent", "other_religion", false},
            {"reformed", "other_religion", false},
            {"original_reformed", "other_religion", false},
            {"intermarry", nullptr, true},
        };
        for (const Refused& entry : refused) {
            clearPending();
            resetApplied();
            DeclaredField value{};
            value.field = entry.field;
            if (entry.isList) {
                const char* items[1] = {"other_religion"};
                value.type = static_cast<std::uint32_t>(Ck2NetValueType::StringList);
                value.items = items;
                value.itemCount = 1;
            } else {
                value.type = static_cast<std::uint32_t>(Ck2NetValueType::String);
                value.text = entry.value;
            }
            Check(declareContent("religion", "testmod", "shipped_religion", 0, 0, &value, 1) == 1,
                  "modify: the create-only declaration records");
            applyContent();
            char expected[256] = {};
            std::snprintf(expected, sizeof(expected),
                          "mod 'testmod' kind 'religion' declaration 'shipped_religion' refused: "
                          "field '%s' cannot change on an existing definition (create-only)",
                          entry.field);
            Check(PluginLogged(expected),
                  "modify: the create-only refusal names mod, kind, name and field");
        }
        clearPending();
        resetApplied();
        setContentRegistry(nullptr);
        ResetReligionStandIn();
        (void)shippedGroup;
    }

    // Refusals: unknown parent group, missing group, unknown color/key, unknown parent religion,
    // and the requires ordering when religion_group is refused. A religion_group modify-existing
    // writes the group in place.
    {
        ResetReligionStandIn();
        ResetContentStringListStandIn();
        setContentRegistry(ReligionStandInSlot());
        clearPending();
        resetApplied();
        ReligionFieldBuilder fields;
        fields.String("group", "missing_group");
        Check(declareContent("religion", "testmod", "orphan", 0, 0, fields.fields, fields.count) == 1,
              "refusal: the unknown-parent declaration records");
        applyContent();
        Check(PluginLogged("names unknown religion_group 'missing_group'") &&
                  religionObject("missing_group") == nullptr,
              "refusal: an unknown religion_group refuses the declaration even though the group "
              "finder returns the noreligiongroup sentinel on a miss");

        clearPending();
        resetApplied();
        ReligionFieldBuilder noGroup;
        noGroup.Bool("can_excommunicate", true);
        Check(declareContent("religion", "testmod", "parentless", 0, 0, noGroup.fields,
                             noGroup.count) == 1,
              "refusal: the group-less declaration records");
        applyContent();
        Check(PluginLogged("could not attach the default parent of kind 'religion_group'"),
              "refusal: a religion declaration with no Group cannot link and is refused");

        clearPending();
        resetApplied();
        ReligionFieldBuilder color;
        color.Int("color", 1);
        Check(declareContent("religion_group", "testmod", "colored_group", 0, 0, color.fields,
                             color.count) == 1,
              "refusal: the unknown-field declaration records");
        applyContent();
        Check(PluginLogged("field 'color' is not in the descriptor"),
              "refusal: color is not a field of religion_group");

        clearPending();
        resetApplied();
        ReligionFieldBuilder blockKey;
        blockKey.Int("province", 1);
        Check(declareContent("religion", "testmod", "blockless", 0, 0, blockKey.fields,
                             blockKey.count) == 1,
              "refusal: the bare block key declaration records");
        applyContent();
        Check(PluginLogged("field 'province' is not in the descriptor"),
              "refusal: a bare named block key is not a flat field (keys use province.<modifier>)");

        clearPending();
        resetApplied();
        void* group = SeedReligionGroupStandIn("seed_group");
        ReligionFieldBuilder badParent;
        badParent.String("group", "seed_group");
        badParent.String("parent", "no_such_religion");
        Check(declareContent("religion", "testmod", "bad_parent", 0, 0, badParent.fields,
                             badParent.count) == 1,
              "refusal: the unknown parent-religion declaration records");
        applyContent();
        Check(group != nullptr &&
                  PluginLogged("prerequisite 'no_such_religion' does not resolve"),
              "refusal: an unresolved parent religion name is refused before construct");

        clearPending();
        resetApplied();
        ReligionFieldBuilder badGroup;
        badGroup.Int("not_a_field", 1);
        Check(declareContent("religion_group", "testmod", "bad_group", 0, 0, badGroup.fields,
                             badGroup.count) == 1 &&
                  declareContent("religion", "testmod", "dependent_religion", 0, 0,
                                 badParent.fields, 0) == 1,
              "refusal: the refused group and its dependent religion record");
        applyContent();
        Check(PluginLogged("requires 'religion_group', which was not appended"),
              "refusal: a refused religion_group refuses the religion that requires it");

        // religion_group modify-existing: fields written in place, nothing constructed.
        ResetReligionStandIn();
        ResetContentStringListStandIn();
        clearPending();
        resetApplied();
        void* seededGroup = SeedReligionGroupStandIn("seeded_group");
        const int savedGroupCtors = g_religionGroupCtorCalls;
        ReligionFieldBuilder groupFields;
        groupFields.Bool("playable", true);
        groupFields.Int("ai_convert_other_group", 9);
        Check(declareContent("religion_group", "testmod", "seeded_group", 0, 0,
                             groupFields.fields, groupFields.count) == 1,
              "modify: the existing religion_group declaration records");
        applyContent();
        Check(religionGroupObject("seeded_group") == seededGroup &&
                  g_religionGroupCtorCalls == savedGroupCtors &&
                  static_cast<unsigned char*>(seededGroup)[0x12e] == 1 &&
                  *reinterpret_cast<std::int32_t*>(static_cast<unsigned char*>(seededGroup) + 0x1a4) == 9,
              "modify: the existing group is written in place, nothing constructed");
        Check(PluginLogged("written into the object the registry already answers"),
              "modify: the group write-into is one log line");

        clearPending();
        resetApplied();
        setContentRegistry(nullptr);
        ResetReligionStandIn();
    }
    g_religionContentMode = false;
}

}  // namespace ck2net_test
