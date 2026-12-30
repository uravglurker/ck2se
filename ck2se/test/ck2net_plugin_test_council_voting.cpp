// The council_voting content kind: descriptor, fields, inline creation, the second pair of the
// shared manager (hash +0x28 / vector +0x38), the keyed trigger map (default at +0x50, other
// keys in the 0x38 vector), modify-existing and the council_position voting_patterns lift.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

namespace {

const ck2net::Ck2NetFieldDesc* FieldNamed(const ck2net::Ck2NetKindDesc& kind, const char* script) {
    for (std::uint32_t index = 0; index < kind.fieldCount; ++index) {
        if (std::strcmp(kind.fields[index].script, script) == 0) return &kind.fields[index];
    }
    return nullptr;
}

std::string TString(void* object, std::size_t offset) {
    if (object == nullptr) return {};
    auto* at = static_cast<unsigned char*>(object) + offset;
    std::uint64_t size = 0;
    std::uint64_t capacity = 0;
    std::memcpy(&size, at + 0x10, sizeof(size));
    std::memcpy(&capacity, at + 0x18, sizeof(capacity));
    if (size == 0 || size > 4096) return {};
    if (capacity < 16)
        return std::string(reinterpret_cast<const char*>(at), static_cast<std::size_t>(size));
    const char* heap = nullptr;
    std::memcpy(&heap, at, sizeof(heap));
    return heap != nullptr ? std::string(heap, static_cast<std::size_t>(size)) : std::string();
}

std::int32_t TWord(void* object, std::size_t offset) {
    std::int32_t value = 0;
    std::memcpy(&value, static_cast<unsigned char*>(object) + offset, sizeof(value));
    return value;
}

unsigned char TByte(void* object, std::size_t offset) {
    return static_cast<unsigned char*>(object)[offset];
}

int PtrCount(void* object, std::size_t offset) {
    if (object == nullptr) return -1;
    auto* base = static_cast<unsigned char*>(object) + offset;
    unsigned char* begin = nullptr;
    unsigned char* end = nullptr;
    std::memcpy(&begin, base + 0, sizeof(begin));
    std::memcpy(&end, base + 8, sizeof(end));
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    return static_cast<int>((end - begin) / 8);
}

void* FirstChild(void* wrapper) {
    if (wrapper == nullptr) return nullptr;
    auto* counter = static_cast<unsigned char*>(wrapper) + 0x20;
    void** begin = nullptr;
    std::memcpy(&begin, counter, sizeof(begin));
    void* child = nullptr;
    if (begin != nullptr) std::memcpy(&child, begin, sizeof(child));
    return child;
}

void* PtrAt(void* object, std::size_t offset, int index) {
    auto* base = static_cast<unsigned char*>(object) + offset;
    unsigned char* begin = nullptr;
    std::memcpy(&begin, base + 0, sizeof(begin));
    void* value = nullptr;
    if (begin == nullptr || index < 0) return nullptr;
    std::memcpy(&value, begin + static_cast<std::size_t>(index) * 8, 8);
    return value;
}

// A council_voting trigger wrapper is a 0x70 object: vtable +0x00, key token +0x08, inline
// trigger at +0x10 (0x60); the trigger's managed children are at trigger+0x10 = wrapper+0x20.
int WrapperChildren(void* wrapper) {
    if (wrapper == nullptr) return -1;
    auto* counter = static_cast<unsigned char*>(wrapper) + 0x20;
    void** begin = nullptr;
    void** end = nullptr;
    std::memcpy(&begin, counter + 0, sizeof(begin));
    std::memcpy(&end, counter + 8, sizeof(end));
    return begin != nullptr ? static_cast<int>(end - begin) : 0;
}

std::uint32_t WrapperKey(void* wrapper) {
    std::uint32_t key = 0;
    if (wrapper != nullptr)
        std::memcpy(&key, static_cast<unsigned char*>(wrapper) + 0x08, sizeof(key));
    return key;
}

struct FieldList {
    ck2net::content::DeclaredField fields[16] = {};
    const char* items[4][4] = {};
    int count = 0;

    void Int(const char* name, long long value) {
        fields[count].field = name;
        fields[count].type = static_cast<std::uint32_t>(ck2net::Ck2NetValueType::Int32);
        fields[count].integer = value;
        ++count;
    }
    void List(const char* name, const char* const* values, std::uint32_t itemCount) {
        fields[count].field = name;
        fields[count].type = static_cast<std::uint32_t>(ck2net::Ck2NetValueType::StringList);
        fields[count].items = values;
        fields[count].itemCount = itemCount;
        ++count;
    }
};

}  // namespace

void RunCouncilVotingTests(HMODULE module) {
    std::printf("\n[council_voting: shared manager +0x28, inline creation, trigger map, voting_patterns]\n");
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
    auto setContentRva = reinterpret_cast<void (*)(std::uint32_t, void*)>(
        GetProcAddress(module, "Ck2NetTest_SetContentRva"));
    auto votingObject = reinterpret_cast<void* (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_CouncilVotingObject"));
    auto positionObject = reinterpret_cast<void* (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_CouncilPositionObject"));
    auto setDefinitionClause = reinterpret_cast<int (*)(const char*, const char*, const char*,
                                                        const char*, int, void*, void*)>(
        GetProcAddress(module, "Ck2NetTest_SetDefinitionClause"));
    auto applyPendingClauses = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ApplyPendingDefinitionClauses"));
    auto destroyClauseSlot = reinterpret_cast<int (*)(void*, int)>(
        GetProcAddress(module, "Ck2NetTest_DestroyClauseSlot"));
    auto clauseLive = reinterpret_cast<int (*)()>(GetProcAddress(module, "Ck2NetTest_ClauseLive"));
    auto clauseFrees = reinterpret_cast<int (*)()>(GetProcAddress(module, "Ck2NetTest_ClauseFrees"));
    auto clauseAllocations = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ClauseAllocations"));
    Check(declareContent != nullptr && applyContent != nullptr && resetApplied != nullptr &&
              clearPending != nullptr && setContentRegistry != nullptr &&
              setContentRva != nullptr && votingObject != nullptr && positionObject != nullptr &&
              setDefinitionClause != nullptr && applyPendingClauses != nullptr &&
              destroyClauseSlot != nullptr && clauseLive != nullptr && clauseFrees != nullptr &&
              clauseAllocations != nullptr,
          "the council_voting content and clause seams are exported");
    if (declareContent == nullptr || applyContent == nullptr || resetApplied == nullptr ||
        clearPending == nullptr || setContentRegistry == nullptr || setContentRva == nullptr ||
        votingObject == nullptr || positionObject == nullptr ||
        setDefinitionClause == nullptr || applyPendingClauses == nullptr ||
        destroyClauseSlot == nullptr || clauseLive == nullptr || clauseFrees == nullptr ||
        clauseAllocations == nullptr)
        return;
    const int liveStart = clauseLive();

    // Descriptor and fields: A1 on the second pair of the shared manager, inline ctor (0),
    // 0x60 object, 3 field rows.
    {
        const Ck2NetKindDesc& kind = ck2net::content::council_voting::kKind;
        Check(kind.size == 0x60u && kind.ctor == 0u && kind.loader == 8247u &&
                  kind.shape == Ck2NetShape::A1 &&
                  kind.registry.rva == 0x1665e38u && kind.registry.indirect == 1u &&
                  kind.registry.add == 0x28u && kind.registry.count == 0u &&
                  kind.registry.bucket == 4u && kind.registry.buckets == 8u &&
                  kind.registry.begin == 0x10u && kind.registry.end == 0x18u &&
                  kind.registry.cap == 0x20u && kind.nameOffset == 0x10u &&
                  kind.dirIndex == 0x33u &&
                  kind.insert.kind == Ck2NetInsert::HashVector &&
                  kind.insert.helper == 4373u && kind.insert.push == 2710u &&
                  kind.find == Ck2NetFind::NameHash && kind.findId == 4374u &&
                  kind.finaliser == 0u && kind.finaliserScope == Ck2NetScope::None &&
                  kind.save == Ck2NetSave::None &&
                  std::strcmp(kind.family, "council_voting") == 0 &&
                  std::strcmp(kind.ctorArgs, "$name") == 0 && kind.fieldCount == 3u,
              "descriptor: council_voting is A1 hash+vector on manager 0x1665e38 +0x28 (hash at "
              "+0x28, vector at +0x38), size 0x60, inline ctor 0, loader 8247, finder 4374, "
              "insert 4373/2710, no finaliser, save none, 3 field rows");
        const Ck2NetFieldDesc* icon = FieldNamed(kind, "icon");
        const Ck2NetFieldDesc* pattern = FieldNamed(kind, "pattern_type");
        const Ck2NetFieldDesc* triggers = FieldNamed(kind, "triggers");
        Check(icon != nullptr && icon->offset == 0x30u && icon->width == 4u &&
                  icon->type == Ck2NetValueType::Int32 &&
                  std::strcmp(icon->defaultValue, "1") == 0 &&
                  pattern != nullptr && pattern->offset == 0x34u && pattern->width == 4u &&
                  pattern->type == Ck2NetValueType::Enum &&
                  std::strcmp(pattern->defaultValue, "3") == 0 &&
                  triggers != nullptr && triggers->offset == 0x38u && triggers->width == 0x18u &&
                  triggers->type == Ck2NetValueType::TriggerMap &&
                  std::strcmp(triggers->write, "trigger-map") == 0,
              "fields: icon (+0x30 int32 default 1), pattern_type (+0x34 enum default 3) and "
              "triggers (+0x38 trigger-map)");
        const KindAudit audit = AuditKind(kind);
        Check(!audit.failed && audit.fieldCount == 3u && audit.checked == 2u &&
                  audit.unverifiable == 1u,
              "self-check: the council_voting layout audit passes with the two scalar rows "
              "checked and the trigger-map row unverifiable");
    }

    // Create: inline creation, fields, hash + vector at manager+0x28/+0x38, keyed trigger map
    // (default at +0x50, other key in the vector) through the definition clause seam.
    {
        ResetCouncilPositionStandIn();
        setContentRegistry(CouncilVotingStandInSlot());
        clearPending();
        resetApplied();
        void* shipped = SeedCouncilVotingStandIn("loyalist_pattern_for");
        FieldList fields;
        fields.Int("icon", 4);
        fields.Int("pattern_type", 1);
        int body = 1;
        int state = 2;
        Check(shipped != nullptr &&
                  declareContent("council_voting", "testmod", "probe_pattern_for", 0, 0,
                                 fields.fields, fields.count) == 1 &&
                  setDefinitionClause("council_voting", "testmod", "probe_pattern_for",
                                      "triggers.default", 0, &body, &state) == 1 &&
                  setDefinitionClause("council_voting", "testmod", "probe_pattern_for",
                                      "triggers.declare_war_interaction", 0, &body, &state) == 1,
              "create: the council_voting declaration, default trigger and named trigger record");
        applyContent();
        void* object = votingObject("probe_pattern_for");
        Check(object != nullptr && CouncilVotingStandInVectorCount() == 2 &&
                  CouncilVotingStandInVectorAt(1) == object &&
                  FindCouncilVotingStandIn("probe_pattern_for") == object,
              "create: the inline-built object is appended to the +0x38 vector and answers the "
              "name finder on manager+0x28");
        void* defaultWrapper = nullptr;
        if (object != nullptr) {
            std::memcpy(&defaultWrapper, static_cast<unsigned char*>(object) + 0x50,
                        sizeof(defaultWrapper));
            Check(TString(object, 0x10) == "probe_pattern_for" && TWord(object, 0x30) == 4 &&
                      TWord(object, 0x34) == 1 && TByte(object, 0x08) == 0x8e &&
                      defaultWrapper != nullptr && WrapperKey(defaultWrapper) != 0 &&
                      WrapperChildren(defaultWrapper) == 1 &&
                      PtrCount(object, 0x38) == 1 &&
                      WrapperChildren(PtrAt(object, 0x38, 0)) == 1,
                  "create: name, icon, pattern_type and the default wrapper at +0x50 / named "
                  "wrapper in the +0x38 vector each carry one managed trigger");
            if (defaultWrapper != nullptr) {
                Check(destroyClauseSlot(defaultWrapper, 0x10) == 1 &&
                          destroyClauseSlot(PtrAt(object, 0x38, 0), 0x10) == 1 &&
                          clauseLive() == liveStart,
                      "create: both installed trigger clauses tear down cleanly");
            }
        }
        clearPending();
        resetApplied();
    }

    // Modify existing: the shipped pattern is found by name, icon/pattern_type write in place
    // and a new trigger joins the vector without a new insert.
    {
        ResetCouncilPositionStandIn();
        setContentRegistry(CouncilVotingStandInSlot());
        clearPending();
        resetApplied();
        void* existing = SeedCouncilVotingStandIn("loyalist_pattern_for");
        FieldList fields;
        fields.Int("icon", 7);
        fields.Int("pattern_type", 2);
        int body = 3;
        int state = 4;
        Check(existing != nullptr &&
                  declareContent("council_voting", "testmod", "loyalist_pattern_for", 0, 0,
                                 fields.fields, fields.count) == 1 &&
                  setDefinitionClause("council_voting", "testmod", "loyalist_pattern_for",
                                      "triggers.war_target_key", 0, &body, &state) == 1,
              "modify: the declaration and trigger record");
        applyContent();
        Check(votingObject("loyalist_pattern_for") == existing &&
                  CouncilVotingStandInVectorCount() == 1 && TWord(existing, 0x30) == 7 &&
                  TWord(existing, 0x34) == 2 && TString(existing, 0x10) == "loyalist_pattern_for" &&
                  PtrCount(existing, 0x38) == 1 &&
                  WrapperChildren(PtrAt(existing, 0x38, 0)) == 1 &&
                  PluginLogged("written into the object the registry already answers"),
              "modify: icon, pattern_type and the new trigger write onto the shipped pattern "
              "found on manager+0x28; nothing inserted");
        if (existing != nullptr) destroyClauseSlot(PtrAt(existing, 0x38, 0), 0x10);
        clearPending();
        resetApplied();
    }

    // council_position.voting_patterns now resolves names through manager+0x28; a missing name
    // stores the sentinel DAT_141665E40.
    {
        ResetCouncilPositionStandIn();
        setContentRegistry(CouncilPositionStandInSlot());
        void* pattern = SeedCouncilVotingStandIn("loyalist_pattern_for");
        void* position = SeedCouncilPositionStandIn("loyalist");
        static int sentinelObject = 0;
        void* sentinelCell = &sentinelObject;
        setContentRva(0x1665e40u, &sentinelCell);
        clearPending();
        resetApplied();
        const char* names[2] = {"loyalist_pattern_for", "missing_pattern"};
        FieldList fields;
        fields.List("voting_patterns", names, 2);
        Check(pattern != nullptr && position != nullptr &&
                  declareContent("council_position", "testmod", "loyalist", 0, 0, fields.fields,
                                 fields.count) == 1,
              "voting_patterns: the declaration with two names records");
        applyContent();
        void* obj = positionObject("loyalist");
        Check(obj == position && PtrCount(obj, 0x188) == 2 &&
                  PtrAt(obj, 0x188, 0) == pattern &&
                  PtrAt(obj, 0x188, 1) == &sentinelObject,
              "voting_patterns: the name resolves to the seeded council_voting object and the "
              "missing name stores the sentinel DAT_141665E40");
        clearPending();
        resetApplied();
        setContentRva(0x1665e40u, nullptr);
    }

    // requires: a council_position named in the same build as a new council_voting pattern
    // resolves the new pattern (requires=council_voting applies the pattern kind first).
    {
        ResetCouncilPositionStandIn();
        setContentRegistry(CouncilPositionStandInSlot());
        void* position = SeedCouncilPositionStandIn("loyalist");
        clearPending();
        resetApplied();
        FieldList patternFields;
        patternFields.Int("icon", 2);
        const char* names[1] = {"new_pattern"};
        FieldList positionFields;
        positionFields.List("voting_patterns", names, 1);
        Check(position != nullptr &&
                  declareContent("council_voting", "testmod", "new_pattern", 0, 0,
                                 patternFields.fields, patternFields.count) == 1 &&
                  declareContent("council_position", "testmod", "loyalist", 0, 0,
                                 positionFields.fields, positionFields.count) == 1,
              "requires: a new council_voting pattern and a council_position naming it record in "
              "one build");
        applyContent();
        void* pattern = votingObject("new_pattern");
        void* obj = positionObject("loyalist");
        Check(pattern != nullptr && obj == position && PtrCount(obj, 0x188) == 1 &&
                  PtrAt(obj, 0x188, 0) == pattern,
              "requires: council_position waits for council_voting, so voting_patterns resolves "
              "to the same-build pattern object and not the sentinel");
        clearPending();
        resetApplied();
    }

    // Wrapper reuse/replace: the same named key in the +0x38 vector and the same default key
    // at +0x50 reuse their wrapper (no duplicate vector entry) and replace the old child.
    {
        ResetCouncilPositionStandIn();
        setContentRegistry(CouncilVotingStandInSlot());
        clearPending();
        resetApplied();
        FieldList fields;
        fields.Int("icon", 1);
        int body = 1;
        int state = 2;
        Check(declareContent("council_voting", "testmod", "reuse_pattern", 0, 0, fields.fields,
                             fields.count) == 1 &&
                  setDefinitionClause("council_voting", "testmod", "reuse_pattern",
                                      "triggers.default", 0, &body, &state) == 1 &&
                  setDefinitionClause("council_voting", "testmod", "reuse_pattern",
                                      "triggers.key_x", 0, &body, &state) == 1,
              "reuse: the pattern with default and named triggers records");
        applyContent();
        void* object = votingObject("reuse_pattern");
        void* defaultWrapper = nullptr;
        if (object != nullptr)
            std::memcpy(&defaultWrapper, static_cast<unsigned char*>(object) + 0x50,
                        sizeof(defaultWrapper));
        void* namedWrapper = PtrAt(object, 0x38, 0);
        Check(object != nullptr && defaultWrapper != nullptr && namedWrapper != nullptr &&
                  PtrCount(object, 0x38) == 1 && WrapperChildren(defaultWrapper) == 1 &&
                  WrapperChildren(namedWrapper) == 1,
              "reuse: the first build created one default wrapper and one named wrapper");
        clearPending();
        resetApplied();
        const int freesBefore = clauseFrees();
        const int allocationsBefore = clauseAllocations();
        Check(declareContent("council_voting", "testmod", "reuse_pattern", 0, 0, fields.fields,
                             fields.count) == 1 &&
                  setDefinitionClause("council_voting", "testmod", "reuse_pattern",
                                      "triggers.default", 1, &body, &state) == 1 &&
                  setDefinitionClause("council_voting", "testmod", "reuse_pattern",
                                      "triggers.key_x", 1, &body, &state) == 1,
              "reuse: the replace declaration with the same two keys records");
        applyContent();
        void* replacedDefault = nullptr;
        if (object != nullptr)
            std::memcpy(&replacedDefault, static_cast<unsigned char*>(object) + 0x50,
                        sizeof(replacedDefault));
        Check(votingObject("reuse_pattern") == object && PtrCount(object, 0x38) == 1 &&
                  PtrAt(object, 0x38, 0) == namedWrapper &&
                  replacedDefault == defaultWrapper &&
                  WrapperChildren(defaultWrapper) == 1 && WrapperChildren(namedWrapper) == 1 &&
                  clauseFrees() == freesBefore + 2 &&
                  clauseAllocations() == allocationsBefore + 2 &&
                  FirstChild(defaultWrapper) != nullptr && FirstChild(namedWrapper) != nullptr,
              "reuse: Replace finds the existing named wrapper in +0x38 and the default wrapper "
              "at +0x50 (same pointers, no duplicate entry), destroys both old children and "
              "installs one new child in each");
        if (object != nullptr) {
            Check(destroyClauseSlot(defaultWrapper, 0x10) == 1 &&
                      destroyClauseSlot(namedWrapper, 0x10) == 1 &&
                      clauseLive() == liveStart,
                  "reuse: the replaced trigger clauses tear down cleanly");
        }
        clearPending();
        resetApplied();
    }

    clearPending();
    resetApplied();
    setContentRegistry(nullptr);
    ResetCouncilPositionStandIn();
}

}  // namespace ck2net_test
