// The culture_group and culture content kinds: shape D parent/child descriptors, the embedded
// culture modifier block at +0x400, the name lists and after-insert alias fan-out, list-node
// linking, create-only create/modify rules and the group/culture finders.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

int g_cultureCtorCalls = 0;
int g_cultureGroupCtorCalls = 0;
std::vector<std::pair<std::string, std::string>> g_cultureAliasCalls;
std::string g_cultureBlockName;
bool g_cultureContentMode = false;

namespace {

constexpr std::size_t kCultureDbSize = 0x98;
constexpr std::size_t kCultureObjectSize = 0x830;
constexpr std::size_t kCultureGroupObjectSize = 0x168;
constexpr int kCultureObjectCount = 8;
constexpr int kCultureGroupObjectCount = 8;
constexpr int kCultureBuckets = 0x1ff;
constexpr int kCultureHashNodeCount = 64;

alignas(16) unsigned char g_cultureDb[kCultureDbSize];
alignas(16) unsigned char g_cultureObjects[kCultureObjectCount][kCultureObjectSize];
alignas(16) unsigned char g_cultureGroups[kCultureGroupObjectCount][kCultureGroupObjectSize];
alignas(16) unsigned char g_cultureGroupSentinel[kCultureGroupObjectSize];
std::unordered_map<std::string, void*> g_graphicalCultureTokens;
int g_graphicalCultureCount = 0;
void* g_cultureBuckets[kCultureBuckets];
struct CultureHashNode {
    void* object;
    void* next;
};
CultureHashNode g_cultureHashNodes[kCultureHashNodeCount];
int g_cultureObjectCount = 0;
int g_cultureGroupCount = 0;
int g_cultureHashNodeCount = 0;
void* g_cultureDbSlot = nullptr;
constexpr std::uint32_t kCultureCtorMarker = 0x18e;

void InitEmptyCultureStringAt(void* object, std::size_t offset) {
    auto* bytes = static_cast<unsigned char*>(object) + offset;
    std::memset(bytes, 0, 0x20);
    const std::size_t capacity = 0xf;
    std::memcpy(bytes + 0x18, &capacity, sizeof(capacity));
}

void WriteCultureStringAt(void* object, std::size_t offset, const char* name) {
    auto* bytes = static_cast<unsigned char*>(object) + offset;
    std::memset(bytes, 0, 0x20);
    const std::size_t nameSize = name != nullptr ? std::strlen(name) : 0;
    if (nameSize < 16) {
        if (nameSize > 0) std::memcpy(bytes, name, nameSize);
        const std::size_t capacity = 0xf;
        std::memcpy(bytes + 0x10, &nameSize, sizeof(nameSize));
        std::memcpy(bytes + 0x18, &capacity, sizeof(capacity));
        return;
    }
    auto* heap = static_cast<char*>(std::malloc(nameSize + 1));
    std::memcpy(heap, name, nameSize);
    heap[nameSize] = '\0';
    const void* pointer = heap;
    std::memcpy(bytes, &pointer, sizeof(pointer));
    const std::size_t capacity = nameSize;
    std::memcpy(bytes + 0x10, &nameSize, sizeof(nameSize));
    std::memcpy(bytes + 0x18, &capacity, sizeof(capacity));
}

std::string CultureStringAt(const void* object, std::size_t offset) {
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

std::uint32_t CultureNameHash(const std::string& text) {
    std::uint32_t hash = 0;
    for (unsigned char c : text)
        hash = static_cast<std::uint32_t>((static_cast<int>(c) + hash) * 0x3d);
    return hash;
}

void ClearCultureVectorAt(void* object, std::size_t offset) {
    auto* bytes = static_cast<unsigned char*>(object) + offset;
    std::memset(bytes, 0, 0x18);
}

void SetCultureVectorEmpty(void* object, std::size_t offset) {
    auto* bytes = static_cast<unsigned char*>(object) + offset;
    void* empty = nullptr;
    std::memcpy(bytes, &empty, sizeof(empty));
    std::memcpy(bytes + 8, &empty, sizeof(empty));
    std::memcpy(bytes + 0x10, &empty, sizeof(empty));
}

void ResetObjectBody(void* object, std::size_t size) {
    std::memset(object, 0, size);
}

void* GraphicalCulturePointer(const std::string& name) {
    auto found = g_graphicalCultureTokens.find(name);
    if (found != g_graphicalCultureTokens.end()) return found->second;
    void* token = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(0x100000 + g_graphicalCultureCount++ * 0x10 + 1));
    g_graphicalCultureTokens.emplace(name, token);
    return token;
}

}  // namespace

void ResetCultureStandIn() {
    std::memset(g_cultureDb, 0, sizeof(g_cultureDb));
    std::memset(g_cultureObjects, 0, sizeof(g_cultureObjects));
    std::memset(g_cultureGroups, 0, sizeof(g_cultureGroups));
    std::memset(g_cultureGroupSentinel, 0, sizeof(g_cultureGroupSentinel));
    WriteCultureStringAt(g_cultureGroupSentinel, 0x58, "noculturegroup");
    g_graphicalCultureTokens.clear();
    g_graphicalCultureCount = 0;
    std::memset(g_cultureBuckets, 0, sizeof(g_cultureBuckets));
    std::memset(g_cultureHashNodes, 0, sizeof(g_cultureHashNodes));
    g_cultureObjectCount = 0;
    g_cultureGroupCount = 0;
    g_cultureHashNodeCount = 0;
    g_cultureCtorCalls = 0;
    g_cultureGroupCtorCalls = 0;
    g_cultureAliasCalls.clear();
    g_cultureBlockName.clear();
    const int buckets = kCultureBuckets;
    std::memcpy(g_cultureDb + 4, &buckets, sizeof(buckets));
    void* bucketArray = g_cultureBuckets;
    std::memcpy(g_cultureDb + 8, &bucketArray, sizeof(bucketArray));
}

void* CultureStandInSlot() {
    if (g_cultureDbSlot == nullptr) g_cultureDbSlot = g_cultureDb;
    return &g_cultureDbSlot;
}

void* SeedCultureGroupStandIn(const char* name) {
    if (name == nullptr || g_cultureGroupCount >= kCultureGroupObjectCount) return nullptr;
    void* object = g_cultureGroups[g_cultureGroupCount++];
    ResetObjectBody(object, kCultureGroupObjectSize);
    WriteCultureStringAt(object, 0x58, name);
    SetCultureVectorEmpty(object, 0x10);
    void* value = object;
    TestPushBack(g_cultureDb + 0x10, &value);
    return object;
}

void* SeedCultureStandIn(const char* name) {
    if (name == nullptr || g_cultureObjectCount >= kCultureObjectCount) return nullptr;
    auto* object = g_cultureObjects[g_cultureObjectCount++];
    ResetObjectBody(object, kCultureObjectSize);
    WriteCultureStringAt(object, 0xc0, name);
    for (std::size_t offset : {std::size_t{0x198}, std::size_t{0x2d0}, std::size_t{0x2f0},
                               std::size_t{0x310}, std::size_t{0x330}, std::size_t{0x350},
                               std::size_t{0x370}})
        InitEmptyCultureStringAt(object, offset);
    static_cast<unsigned char*>(object)[0x400 + 0x391] = 1;
    StandInCultureContentHashInsert(g_cultureDb, object);
    return object;
}

void* FindCultureGroupStandIn(const char* name) {
    if (name == nullptr) return nullptr;
    auto** begin = *reinterpret_cast<void***>(g_cultureDb + 0x10);
    auto** end = *reinterpret_cast<void***>(g_cultureDb + 0x18);
    for (void** cursor = begin; begin != nullptr && cursor != nullptr && cursor < end; ++cursor) {
        void* group = *cursor;
        if (group != nullptr && CultureStringAt(group, 0x58) == name) return group;
    }
    return nullptr;
}

void* FindCultureStandIn(const char* name) {
    if (name == nullptr) return nullptr;
    std::uint32_t bucketCount = 0;
    std::memcpy(&bucketCount, g_cultureDb + 4, sizeof(bucketCount));
    void** buckets = nullptr;
    std::memcpy(&buckets, g_cultureDb + 8, sizeof(buckets));
    if (buckets == nullptr || bucketCount == 0) return nullptr;
    auto* node = static_cast<CultureHashNode*>(buckets[CultureNameHash(name) % bucketCount]);
    while (node != nullptr) {
        if (node->object != nullptr && CultureStringAt(node->object, 0xc0) == name)
            return node->object;
        node = static_cast<CultureHashNode*>(node->next);
    }
    return nullptr;
}

void* __cdecl StandInCultureContentGroupCtor(void* self, void* text, unsigned int) {
    if (self == nullptr) return nullptr;
    ++g_cultureGroupCtorCalls;
    auto* bytes = static_cast<unsigned char*>(self);
    ResetObjectBody(self, kCultureGroupObjectSize);
    const std::uint32_t stamp = kCultureCtorMarker;
    std::memcpy(bytes + 8, &stamp, sizeof(stamp));
    const std::string name = text != nullptr ? std::string(MsStringText(text)) : std::string();
    WriteCultureStringAt(self, 0x58, name.c_str());
    WriteCultureStringAt(self, 0x78, name.c_str());
    WriteCultureStringAt(self, 0x98, name.c_str());
    SetCultureVectorEmpty(self, 0x10);
    SetCultureVectorEmpty(self, 0x28);
    SetCultureVectorEmpty(self, 0x40);
    return self;
}

void* __cdecl StandInCultureContentCtor(void* self, void* parent, void* text) {
    if (self == nullptr) return nullptr;
    ++g_cultureCtorCalls;
    auto* bytes = static_cast<unsigned char*>(self);
    ResetObjectBody(self, kCultureObjectSize);
    const std::uint32_t stamp = kCultureCtorMarker;
    std::memcpy(bytes + 8, &stamp, sizeof(stamp));
    const std::string name = text != nullptr ? std::string(MsStringText(text)) : std::string();
    WriteCultureStringAt(self, 0xc0, name.c_str());
    WriteCultureStringAt(self, 0xe0, name.c_str());
    WriteCultureStringAt(self, 0x100, name.c_str());
    for (std::size_t offset : {std::size_t{0x198}, std::size_t{0x2d0}, std::size_t{0x2f0},
                               std::size_t{0x310}, std::size_t{0x330}, std::size_t{0x350},
                               std::size_t{0x370}})
        InitEmptyCultureStringAt(self, offset);
    std::memcpy(bytes + 0x128, &parent, sizeof(parent));
    const std::int32_t usedForRandom = 1;
    const std::int32_t allowInRulerDesigner = 1;
    const std::int32_t grammarTransform = 4;
    std::memcpy(bytes + 0x2bd, &usedForRandom, 1);
    std::memcpy(bytes + 0x2c3, &allowInRulerDesigner, 1);
    std::memcpy(bytes + 0x2c8, &grammarTransform, sizeof(grammarTransform));
    bytes[0x400 + 0x391] = 1;
    SetCultureVectorEmpty(self, 0x158);
    SetCultureVectorEmpty(self, 0x170);
    SetCultureVectorEmpty(self, 0x1b8);
    SetCultureVectorEmpty(self, 0x1d0);
    SetCultureVectorEmpty(self, 0x1e8);
    SetCultureVectorEmpty(self, 0x208);
    SetCultureVectorEmpty(self, 0x220);
    SetCultureVectorEmpty(self, 0x238);
    return self;
}

void* __cdecl StandInCultureContentGroupFind(void* database, void* nameString) {
    if (database == nullptr || nameString == nullptr) return &g_cultureGroupSentinel;
    const std::string name = MsStringText(nameString);
    auto** begin = *reinterpret_cast<void***>(static_cast<unsigned char*>(database) + 0x10);
    auto** end = *reinterpret_cast<void***>(static_cast<unsigned char*>(database) + 0x18);
    for (void** cursor = begin; begin != nullptr && cursor != nullptr && cursor < end; ++cursor) {
        void* group = *cursor;
        if (group != nullptr && CultureStringAt(group, 0x58) == name) return group;
    }
    // FUN_14045C690 returns DAT_141665e58 (name "noculturegroup") on a miss, not null.
    return &g_cultureGroupSentinel;
}

void* __cdecl StandInCultureContentFind(void* database, void* nameString) {
    if (database == nullptr || nameString == nullptr) return nullptr;
    auto* bytes = static_cast<unsigned char*>(database);
    std::uint32_t bucketCount = 0;
    std::memcpy(&bucketCount, bytes + 4, sizeof(bucketCount));
    void** buckets = nullptr;
    std::memcpy(&buckets, bytes + 8, sizeof(buckets));
    if (buckets == nullptr || bucketCount == 0) return nullptr;
    const std::string name = MsStringText(nameString);
    auto* node = static_cast<CultureHashNode*>(buckets[CultureNameHash(name) % bucketCount]);
    while (node != nullptr) {
        if (node->object != nullptr && CultureStringAt(node->object, 0xc0) == name)
            return node->object;
        node = static_cast<CultureHashNode*>(node->next);
    }
    return nullptr;
}

void* __cdecl StandInCultureContentHashInsert(void* database, void* object) {
    if (database == nullptr || object == nullptr) return nullptr;
    auto* bytes = static_cast<unsigned char*>(database);
    std::uint32_t bucketCount = 0;
    std::memcpy(&bucketCount, bytes + 4, sizeof(bucketCount));
    void** buckets = nullptr;
    std::memcpy(&buckets, bytes + 8, sizeof(buckets));
    if (buckets == nullptr || bucketCount == 0 || g_cultureHashNodeCount >= kCultureHashNodeCount)
        return nullptr;
    const std::string name = CultureStringAt(object, 0xc0);
    const std::uint32_t bucket = CultureNameHash(name) % bucketCount;
    auto* node = &g_cultureHashNodes[g_cultureHashNodeCount++];
    node->object = object;
    node->next = buckets[bucket];
    buckets[bucket] = node;
    std::uint32_t count = 0;
    std::memcpy(&count, bytes, sizeof(count));
    ++count;
    std::memcpy(bytes, &count, sizeof(count));
    return object;
}

void __cdecl StandInCultureContentAliasMap(void* database, void* primary, void* alternate) {
    (void)database;
    if (primary == nullptr || alternate == nullptr) return;
    const auto* first = reinterpret_cast<const std::string*>(primary);
    const auto* second = reinterpret_cast<const std::string*>(alternate);
    g_cultureAliasCalls.emplace_back(*first, *second);
}

void __cdecl StandInCultureContentStringVectorPush(void* vector, void* stringPointer) {
    if (vector == nullptr || stringPointer == nullptr) return;
    auto* list = reinterpret_cast<std::vector<std::string>*>(vector);
    const auto* value = reinterpret_cast<const std::string*>(stringPointer);
    list->push_back(*value);
}

void __cdecl StandInCultureContentIntVectorPush(void* vector, int* value) {
    if (vector == nullptr || value == nullptr) return;
    auto* list = reinterpret_cast<std::vector<int>*>(vector);
    list->push_back(*value);
}

void __cdecl StandInCultureContentBlockName(void* block, const char* name) {
    (void)block;
    g_cultureBlockName = name != nullptr ? name : "";
    if (block != nullptr && name != nullptr) {
        WriteCultureStringAt(static_cast<unsigned char*>(block) + 0x368, 0, name);
    }
}

void* StandInCultureContentGraphicalManager() {
    static int marker = 0;
    return &marker;
}

void* __cdecl StandInCultureContentGraphicalLookup(void* manager, void* nameString) {
    (void)manager;
    if (nameString == nullptr) return nullptr;
    const std::string name = MsStringText(nameString);
    if (name.rfind("bad_", 0) == 0) return nullptr;
    return GraphicalCulturePointer(name);
}

namespace {

const ck2net::Ck2NetFieldDesc* CultureField(const ck2net::Ck2NetKindDesc& kind,
                                            const char* script) {
    for (std::uint32_t index = 0; index < kind.fieldCount; ++index) {
        if (std::strcmp(kind.fields[index].script, script) == 0) return &kind.fields[index];
    }
    return nullptr;
}

std::vector<std::string> ReadStringVectorAt(void* object, std::size_t offset) {
    std::vector<std::string> out;
    if (object == nullptr) return out;
    auto* header = static_cast<unsigned char*>(object) + offset;
    auto* begin = *reinterpret_cast<unsigned char**>(header);
    auto* end = *reinterpret_cast<unsigned char**>(header + 8);
    if (begin == nullptr || end == nullptr || end < begin) return out;
    for (auto* cursor = begin; cursor < end; cursor += 0x20)
        out.emplace_back(MsStringText(cursor));
    return out;
}

std::vector<void*> ReadPointerVectorAt(void* object, std::size_t offset) {
    std::vector<void*> out;
    if (object == nullptr) return out;
    auto* header = static_cast<unsigned char*>(object) + offset;
    auto* begin = *reinterpret_cast<void***>(header);
    auto* end = *reinterpret_cast<void***>(header + 8);
    if (begin == nullptr || end == nullptr || end < begin) return out;
    return std::vector<void*>(begin, end);
}

std::vector<int> ReadIntVectorAt(void* object, std::size_t offset) {
    std::vector<int> out;
    if (object == nullptr) return out;
    auto* header = static_cast<unsigned char*>(object) + offset;
    auto* begin = *reinterpret_cast<int**>(header);
    auto* end = *reinterpret_cast<int**>(header + 8);
    if (begin == nullptr || end == nullptr || end < begin) return out;
    return std::vector<int>(begin, end);
}

std::int32_t ReadCultureSlot(void* object, std::size_t blockOffset, std::size_t slot) {
    std::int32_t value = 0;
    std::memcpy(&value,
                static_cast<unsigned char*>(object) + blockOffset + 0x28 + slot * 4,
                sizeof(value));
    return value;
}

struct CultureFieldBuilder {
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

void RunCultureTests(HMODULE module) {
    std::printf("\n[culture: content kinds, modifier block, aliases, modify-existing]\n");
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
    auto cultureObject = reinterpret_cast<void* (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_CultureObject"));
    auto cultureGroupObject = reinterpret_cast<void* (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_CultureGroupObject"));
    Check(declareContent != nullptr && applyContent != nullptr && resetApplied != nullptr &&
              clearPending != nullptr && setContentRegistry != nullptr &&
              cultureObject != nullptr && cultureGroupObject != nullptr,
          "the culture content seams are exported");
    if (declareContent == nullptr || applyContent == nullptr || resetApplied == nullptr ||
        clearPending == nullptr || setContentRegistry == nullptr || cultureObject == nullptr ||
        cultureGroupObject == nullptr)
        return;
    g_cultureContentMode = true;
    clearPending();

    {
        const Ck2NetKindDesc& group = ck2net::content::culture_group::kKind;
        const Ck2NetKindDesc& culture = ck2net::content::culture::kKind;
        Check(group.size == 0x168u && group.ctor == 8772u && group.shape == Ck2NetShape::D &&
                  group.nest == Ck2NetNest::None && group.nameOffset == 0x58u &&
                  group.insert.kind == Ck2NetInsert::Vector && group.insert.push == 2900u &&
                  group.find == Ck2NetFind::NameScan && group.findId == 8770u &&
                  group.requiresKinds[0] == '\0' && group.fieldCount == 6u,
              "descriptor: culture_group is shape D parent, vector insert, name-scan finder 8770, "
              "6 fields");
        Check(culture.size == 0x830u && culture.ctor == 8779u && culture.shape == Ck2NetShape::D &&
                  culture.nest == Ck2NetNest::Object && culture.nameOffset == 0xc0u &&
                  culture.insert.kind == Ck2NetInsert::Parent &&
                  culture.insert.helper == 8808u && culture.insert.push == 2900u &&
                  culture.find == Ck2NetFind::NameHash && culture.findId == 8809u &&
                  std::strcmp(culture.requiresKinds, "culture_group") == 0 &&
                  std::strcmp(culture.parent.kind, "culture_group") == 0 &&
                  culture.parent.field == 0x128u &&
                  culture.afterInsert == Ck2NetAfterInsert::CultureAliasMaps &&
                  culture.fieldCount == 42u,
              "descriptor: culture is shape D child under culture_group, name hash insert 8808, "
              "find 8809, requires culture_group, alias after-insert, 42 fields");
        const Ck2NetFieldDesc* male = CultureField(culture, "male_names");
        const Ck2NetFieldDesc* female = CultureField(culture, "female_names");
        const Ck2NetFieldDesc* parent = CultureField(culture, "parent");
        const Ck2NetFieldDesc* groupField = CultureField(culture, "group");
        const Ck2NetFieldDesc* grammar = CultureField(culture, "grammar_transform");
        const Ck2NetFieldDesc* modifier = CultureField(culture, "modifier");
        const Ck2NetFieldDesc* graphical = CultureField(group, "graphical_cultures");
        Check(male != nullptr && male->offset == 0x1b8u && male->type == Ck2NetValueType::NameList &&
                  std::strcmp(male->write, "culture-name-list") == 0 &&
                  (male->access & kCreateOnly) != 0 &&
                  female != nullptr && female->offset == 0x208u &&
                  female->type == Ck2NetValueType::NameList &&
                  (female->access & kCreateOnly) != 0,
              "fields: male_names/female_names are create-only name lists with their writer");
        Check(parent != nullptr && parent->offset == 0x3f8u && parent->type == Ck2NetValueType::CultureRef &&
                  (parent->access & kCreateOnly) != 0 &&
                  groupField != nullptr && groupField->type == Ck2NetValueType::ParentName &&
                  (groupField->access & kCreateOnly) != 0 &&
                  grammar != nullptr && grammar->offset == 0x2c8u &&
                  grammar->type == Ck2NetValueType::Enum &&
                  std::strcmp(grammar->defaultValue, "4") == 0 &&
                  modifier != nullptr && modifier->offset == 0x188u &&
                  modifier->type == Ck2NetValueType::EventModifierName &&
                  std::strcmp(modifier->write, "event-modifier-name") == 0 &&
                  graphical != nullptr && graphical->offset == 0x28u &&
                  graphical->type == Ck2NetValueType::GraphicalCultureList,
              "fields: parent/group create-only, grammar enum default 4, modifier pointer, "
              "graphical list");
        const KindAudit groupAudit = AuditKind(group);
        const KindAudit cultureAudit = AuditKind(culture);
        Check(!groupAudit.failed && groupAudit.fieldCount == 6 &&
                  !cultureAudit.failed && cultureAudit.fieldCount == 42,
              "self-check: both culture layouts pass the no-game audit");
        Check(std::strcmp(culture_group::kKind.family, "cultures") == 0 &&
                  std::strcmp(culture::kKind.family, "cultures") == 0,
              "descriptor: both rows keep the shared cultures family while culture requires the "
              "culture_group kind name");
    }

    // Create: group, then culture with parent link, name lists and alias fan-out, embedded block.
    {
        ResetCultureStandIn();
        setContentRegistry(CultureStandInSlot());
        clearPending();
        resetApplied();
        void* shippedGroup = SeedCultureGroupStandIn("shipped_group");
        void* shippedCulture = SeedCultureStandIn("shipped_culture");
        Check(shippedGroup != nullptr && shippedCulture != nullptr,
              "create: shipped group and culture seeded");

        const char* maleItems[3] = {"Alfr_Alf", "Bori", "A_B:25"};
        const char* femaleItems[1] = {"Asa_Osa"};
        int declaredGroup = declareContent("culture_group", "testmod", "probe_group", 0, 0,
                                           nullptr, 0);
        CultureFieldBuilder cultureFields;
        cultureFields.String("group", "probe_group");
        cultureFields.String("parent", "shipped_culture");
        cultureFields.String("secondary_event_pictures", "probe_picture");
        cultureFields.String("male_patronym", "son of ");
        cultureFields.Bool("horde", true);
        cultureFields.Int("grammar_transform", 2, Ck2NetValueType::Enum);
        cultureFields.List("male_names", maleItems, 3);
        cultureFields.List("female_names", femaleItems, 1);
        cultureFields.Float("martial", 1.5f);
        int declaredCulture = declareContent("culture", "testmod", "probe_culture", 0, 0,
                                             cultureFields.fields, cultureFields.count);
        Check(declaredGroup == 1 && declaredCulture == 1,
              "create: the group and culture declarations record");
        applyContent();
        void* group = cultureGroupObject("probe_group");
        void* object = cultureObject("probe_culture");
        Check(group != nullptr && object != nullptr && group != shippedGroup &&
                  object != shippedCulture,
              "create: the new group and culture are found by the two finders");
        Check(g_cultureGroupCtorCalls == 1 && g_cultureCtorCalls == 1,
              "create: each object was constructed once");
        Check(FindCultureStandIn("probe_culture") == object &&
                  FindCultureGroupStandIn("probe_group") == group,
              "create: both are in the registry the finders walk");
        if (group != nullptr && object != nullptr) {
            auto* groupBytes = static_cast<unsigned char*>(group);
            auto* bytes = static_cast<unsigned char*>(object);
            void* first = nullptr;
            void* last = nullptr;
            void* parentPointer = nullptr;
            std::int32_t count = 0;
            std::memcpy(&first, groupBytes + 0x10, sizeof(first));
            std::memcpy(&last, groupBytes + 0x18, sizeof(last));
            std::memcpy(&count, groupBytes + 0x20, sizeof(count));
            std::memcpy(&parentPointer, bytes + 0x128, sizeof(parentPointer));
            void* firstObject = nullptr;
            if (first != nullptr) std::memcpy(&firstObject, first, sizeof(firstObject));
            Check(first == last && first != nullptr && count == 1 && firstObject == object &&
                      parentPointer == group,
                  "create: the culture parent pointer and group list node link the child");
            void* parentCulture = nullptr;
            std::memcpy(&parentCulture, bytes + 0x3f8, sizeof(parentCulture));
            Check(parentCulture == shippedCulture,
                  "create: the parent culture name resolved to the shipped culture pointer at +0x3f8");
            Check(CultureStringAt(bytes, 0xc0) == "probe_culture" &&
                      CultureStringAt(bytes, 0xe0) == "probe_culture" &&
                      CultureStringAt(bytes, 0x100) == "probe_culture",
                  "create: the name and the ctor-derived loc strings are set");
            Check(bytes[0x2b9] == 1 && CultureStringAt(bytes, 0x198) == "probe_picture" &&
                      CultureStringAt(bytes, 0x2d0) == "son of " &&
                      bytes[0x2c8] == 2,
                  "create: horde, secondary_event_pictures, free-text patronym and grammar enum land");
            const std::vector<std::string> male = ReadStringVectorAt(object, 0x1b8);
            const std::vector<std::string> maleAlt = ReadStringVectorAt(object, 0x1e8);
            const std::vector<int> maleWeights = ReadIntVectorAt(object, 0x1d0);
            const std::vector<std::string> female = ReadStringVectorAt(object, 0x208);
            const std::vector<std::string> femaleAlt = ReadStringVectorAt(object, 0x220);
            const std::vector<int> femaleWeights = ReadIntVectorAt(object, 0x238);
            std::int32_t maleTotal = 0;
            std::int32_t femaleTotal = 0;
            std::memcpy(&maleTotal, bytes + 0x200, sizeof(maleTotal));
            std::memcpy(&femaleTotal, bytes + 0x250, sizeof(femaleTotal));
            Check(male == std::vector<std::string>{"Alfr", "Bori", "A"} &&
                      maleAlt == std::vector<std::string>{"Alf", "", "B"} &&
                      maleWeights == std::vector<int>{100, 100, 25} && maleTotal == 225,
                  "create: male_names fills the three vectors and the weight total");
            Check(female == std::vector<std::string>{"Asa"} &&
                      femaleAlt == std::vector<std::string>{"Osa"} &&
                      femaleWeights == std::vector<int>{100} && femaleTotal == 100,
                  "create: female_names fills its three vectors and the weight total");
            Check(g_cultureAliasCalls.size() == 3 &&
                      g_cultureAliasCalls[0] == std::make_pair(std::string("Alfr"), std::string("Alf")) &&
                      g_cultureAliasCalls[1] == std::make_pair(std::string("A"), std::string("B")) &&
                      g_cultureAliasCalls[2] == std::make_pair(std::string("Asa"), std::string("Osa")),
                  "create: the after-insert fan-out pushed both male and female A_B aliases into the "
                  "DB map");
            Check(ReadCultureSlot(object, 0x400, 85) == 1500 && bytes[0x400 + 0x391] == 0 &&
                      ReadCultureSlot(object, 0x400, 42) == 0,
                  "create: the modifier block at +0x400 took martial x1000 and cleared the "
                  "has-value byte");
            Check(g_cultureBlockName == "probe_culture",
                  "create: the embedded block was named from the culture name");
            Check(PluginLogged("culture 'probe_culture' (mod 'testmod'): martial written into the "
                               "embedded modifier block"),
                  "create: the base-offset block writer logs the culture slot");
        }
        clearPending();
        resetApplied();
        setContentRegistry(nullptr);
        ResetCultureStandIn();
    }

    // Culture_group graphical culture fields: list replace, append, single replace and the
    // unresolved-name refusal; a modify-existing group rewrites the lists in place.
    {
        ResetCultureStandIn();
        setContentRegistry(CultureStandInSlot());
        clearPending();
        resetApplied();
        const char* graphicalItems[2] = {"northerngfx", "easterngfx"};
        const char* unitItems[1] = {"westerngfx"};
        CultureFieldBuilder groupFields;
        groupFields.List("graphical_cultures", graphicalItems, 2);
        groupFields.String("second_graphical_culture", "muslimgfx");
        groupFields.List("unit_graphical_cultures", unitItems, 1);
        Check(declareContent("culture_group", "testmod", "gfx_group", 0, 0,
                             groupFields.fields, groupFields.count) == 1,
              "graphical: the group declaration records");
        applyContent();
        void* group = cultureGroupObject("gfx_group");
        Check(group != nullptr && g_cultureGroupCtorCalls == 1,
              "graphical: the group was constructed once and is found by the group scan");
        if (group != nullptr) {
            const std::vector<void*> graphical = ReadPointerVectorAt(group, 0x28);
            const std::vector<void*> unit = ReadPointerVectorAt(group, 0x40);
            Check(graphical == std::vector<void*>{GraphicalCulturePointer("northerngfx"),
                                                  GraphicalCulturePointer("easterngfx"),
                                                  GraphicalCulturePointer("muslimgfx")},
                  "graphical: graphical_cultures replaced the list and second_graphical_culture appended");
            Check(unit == std::vector<void*>{GraphicalCulturePointer("westerngfx")},
                  "graphical: unit_graphical_cultures filled the unit pointer vector");
        }

        clearPending();
        resetApplied();
        CultureFieldBuilder modify;
        modify.String("graphical_culture", "muslimgfx");
        modify.String("unit_graphical_culture", "easterngfx");
        Check(declareContent("culture_group", "testmod", "gfx_group", 0, 0,
                             modify.fields, modify.count) == 1,
              "graphical: the modify-existing group declaration records");
        applyContent();
        Check(cultureGroupObject("gfx_group") == group && g_cultureGroupCtorCalls == 1,
              "graphical: the existing group is written in place, nothing constructed");
        if (group != nullptr) {
            Check(ReadPointerVectorAt(group, 0x28) ==
                      std::vector<void*>{GraphicalCulturePointer("muslimgfx")} &&
                      ReadPointerVectorAt(group, 0x40) ==
                          std::vector<void*>{GraphicalCulturePointer("easterngfx")},
                  "graphical: graphical_culture and unit_graphical_culture replace each existing list with one");
        }

        clearPending();
        resetApplied();
        const char* badItems[1] = {"bad_gfx"};
        CultureFieldBuilder bad;
        bad.List("graphical_cultures", badItems, 1);
        Check(declareContent("culture_group", "testmod", "bad_gfx_group", 0, 0,
                             bad.fields, bad.count) == 1,
              "graphical: the unresolved-name declaration records");
        applyContent();
        Check(PluginLogged("graphical culture 'bad_gfx' did not resolve") &&
                  cultureGroupObject("bad_gfx_group") == nullptr,
              "graphical: an unresolved graphical culture name refuses the declaration");
        clearPending();
        resetApplied();
        setContentRegistry(nullptr);
        ResetCultureStandIn();
    }

    // Modify-existing: safe fields and embedded block write on the shipped culture, no construct
    // or insert; create-only fields are refused.
    {
        ResetCultureStandIn();
        setContentRegistry(CultureStandInSlot());
        clearPending();
        resetApplied();
        void* group = SeedCultureGroupStandIn("shipped_group");
        void* shipped = SeedCultureStandIn("shipped_culture");
        if (shipped != nullptr) {
            auto* bytes = static_cast<unsigned char*>(shipped);
            bytes[0x2b9] = 0;
            const std::int32_t kept = 4242;
            std::memcpy(bytes + 0x400 + 0x28 + 42 * 4, &kept, sizeof(kept));
            bytes[0x400 + 0x391] = 1;
        }
        const int savedCtors = g_cultureCtorCalls;
        CultureFieldBuilder fields;
        fields.String("secondary_event_pictures", "changed_picture");
        fields.Bool("horde", true);
        fields.Float("martial", 0.5f);
        Check(shipped != nullptr &&
                  declareContent("culture", "testmod", "shipped_culture", 0, 0,
                                 fields.fields, fields.count) == 1,
              "modify: the shipped culture declaration records");
        applyContent();
        Check(FindCultureStandIn("shipped_culture") == shipped &&
                  g_cultureCtorCalls == savedCtors,
              "modify: the shipped object is written in place, nothing constructed");
        if (shipped != nullptr) {
            auto* bytes = static_cast<unsigned char*>(shipped);
            Check(bytes[0x2b9] == 1 &&
                      CultureStringAt(bytes, 0x198) == "changed_picture",
                  "modify: horde and secondary_event_pictures written onto the shipped culture");
            Check(ReadCultureSlot(shipped, 0x400, 85) == 500 &&
                      ReadCultureSlot(shipped, 0x400, 42) == 4242 &&
                      bytes[0x400 + 0x391] == 0,
                  "modify: the +0x400 block slot 85 is written, slot 42 kept and the byte cleared");
            Check(PluginLogged("written into the object the registry already answers"),
                  "modify: the write-into is one log line");
        }
        // A create-only field on an existing culture is refused.
        struct Refused {
            const char* field;
            const char* value;
            bool isList;
        };
        const Refused refused[] = {
            {"group", "shipped_group", false},
            {"parent", "shipped_culture", false},
            {"male_names", nullptr, true},
            {"female_names", nullptr, true},
        };
        for (const Refused& entry : refused) {
            clearPending();
            resetApplied();
            DeclaredField value{};
            value.field = entry.field;
            if (entry.isList) {
                const char* items[1] = {"A_B"};
                value.type = static_cast<std::uint32_t>(Ck2NetValueType::StringList);
                value.items = items;
                value.itemCount = 1;
            } else {
                value.type = static_cast<std::uint32_t>(Ck2NetValueType::String);
                value.text = entry.value;
            }
            Check(declareContent("culture", "testmod", "shipped_culture", 0, 0, &value, 1) == 1,
                  "modify: the create-only declaration records");
            applyContent();
            char expected[256] = {};
            std::snprintf(expected, sizeof(expected),
                          "mod 'testmod' kind 'culture' declaration 'shipped_culture' refused: "
                          "field '%s' cannot change on an existing definition (create-only)",
                          entry.field);
            Check(PluginLogged(expected),
                  "modify: the create-only refusal names mod, kind, name and field");
        }
        clearPending();
        resetApplied();
        setContentRegistry(nullptr);
        ResetCultureStandIn();
        (void)group;
    }

    // Refusals: unknown parent group, missing parent group, unknown field, bad modifier-by-name
    // culture parent, and the requires ordering when culture_group is refused.
    {
        ResetCultureStandIn();
        setContentRegistry(CultureStandInSlot());
        clearPending();
        resetApplied();
        CultureFieldBuilder fields;
        fields.String("group", "missing_group");
        Check(declareContent("culture", "testmod", "orphan", 0, 0, fields.fields, fields.count) == 1,
              "refusal: the unknown-parent declaration records");
        applyContent();
        Check(PluginLogged("names unknown culture_group 'missing_group'") &&
                  cultureGroupObject("missing_group") == nullptr,
              "refusal: an unknown parent group refuses the declaration even though the group "
              "finder returns the noculturegroup sentinel on a miss");

        clearPending();
        resetApplied();
        CultureFieldBuilder noGroup;
        noGroup.Bool("horde", true);
        Check(declareContent("culture", "testmod", "parentless", 0, 0, noGroup.fields,
                             noGroup.count) == 1,
              "refusal: the group-less declaration records");
        applyContent();
        Check(PluginLogged("could not attach the default parent of kind 'culture_group'"),
              "refusal: a culture declaration with no Group cannot link and is refused");

        clearPending();
        resetApplied();
        CultureFieldBuilder color;
        color.Int("color", 1);
        Check(declareContent("culture_group", "testmod", "colored_group", 0, 0, color.fields,
                             color.count) == 1,
              "refusal: the unknown-field declaration records");
        applyContent();
        Check(PluginLogged("field 'color' is not in the descriptor"),
              "refusal: an unlisted key on a kind without a modifier block (color) refuses the declaration");

        clearPending();
        resetApplied();
        void* group = SeedCultureGroupStandIn("seed_group");
        CultureFieldBuilder badParent;
        badParent.String("group", "seed_group");
        badParent.String("parent", "no_such_culture");
        Check(declareContent("culture", "testmod", "bad_parent", 0, 0, badParent.fields,
                             badParent.count) == 1,
              "refusal: the unknown parent-culture declaration records");
        applyContent();
        Check(group != nullptr && PluginLogged("culture 'no_such_culture' does not resolve"),
              "refusal: an unresolved parent culture is refused by the writer");

        clearPending();
        resetApplied();
        CultureFieldBuilder badGroup;
        badGroup.Int("not_a_field", 1);
        Check(declareContent("culture_group", "testmod", "bad_group", 0, 0, badGroup.fields,
                             badGroup.count) == 1 &&
                  declareContent("culture", "testmod", "dependent_culture", 0, 0,
                                 badParent.fields, 0) == 1,
              "refusal: the refused group and its dependent culture record");
        applyContent();
        Check(PluginLogged("requires 'culture_group', which was not appended"),
              "refusal: a refused culture_group refuses the culture that requires it");

        clearPending();
        resetApplied();
        setContentRegistry(nullptr);
        ResetCultureStandIn();
    }
    g_cultureContentMode = false;
}

}  // namespace ck2net_test
