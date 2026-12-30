// The council_position content kind: descriptor/fields, the shared manager registry, pointer
// trigger clauses, int- and float-factor weighted blocks, modify-existing safe/refuse rules and
// the carried voting_patterns list and the override-map refusal.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

namespace {

const ck2net::Ck2NetFieldDesc* PositionField(const ck2net::Ck2NetKindDesc& kind,
                                             const char* script) {
    for (std::uint32_t index = 0; index < kind.fieldCount; ++index) {
        if (std::strcmp(kind.fields[index].script, script) == 0) return &kind.fields[index];
    }
    return nullptr;
}

int PositionChildren(void* object, std::size_t containerOffset) {
    if (object == nullptr) return -1;
    auto* container = static_cast<unsigned char*>(object) + containerOffset;
    auto** begin = *reinterpret_cast<void***>(container + 0x10);
    auto** end = *reinterpret_cast<void***>(container + 0x18);
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    return static_cast<int>(end - begin);
}

int PositionBlockChildren(void* object, std::size_t blockOffset) {
    return PositionChildren(object, blockOffset + 0x28);
}

int PositionEntries(void* object, std::size_t blockOffset) {
    if (object == nullptr) return -1;
    auto* block = static_cast<unsigned char*>(object) + blockOffset;
    auto** begin = *reinterpret_cast<void***>(block + 0x10);
    auto** end = *reinterpret_cast<void***>(block + 0x18);
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    return static_cast<int>(end - begin);
}

int PositionEntryFactor(void* object, std::size_t blockOffset, int index) {
    auto* block = static_cast<unsigned char*>(object) + blockOffset;
    auto** begin = *reinterpret_cast<void***>(block + 0x10);
    auto** end = *reinterpret_cast<void***>(block + 0x18);
    if (begin == nullptr || end == nullptr || index < 0 || begin + index >= end) return -1;
    int factor = 0;
    std::memcpy(&factor, static_cast<unsigned char*>(begin[index]) + 0x60, sizeof(factor));
    return factor;
}

int PositionPointerChildren(void* object, std::size_t pointerOffset) {
    if (object == nullptr) return -1;
    void* block = nullptr;
    std::memcpy(&block, static_cast<unsigned char*>(object) + pointerOffset, sizeof(block));
    if (block == nullptr) return 0;
    return PositionChildren(block, 0);
}

struct Spec {
    int factor;
    int reserved;
    void* body;
    void* state;
};
static_assert(sizeof(Spec) == 24, "the modifier spec is 24 bytes");

struct FieldBuilder {
    ck2net::content::DeclaredField fields[8] = {};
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
    void List(const char* name, const char* const* items, std::uint32_t itemCount) {
        fields[count].field = name;
        fields[count].type = static_cast<std::uint32_t>(ck2net::Ck2NetValueType::StringList);
        fields[count].items = items;
        fields[count].itemCount = itemCount;
        ++count;
    }
};

}  // namespace

void RunCouncilPositionTests(HMODULE module) {
    std::printf("\n[council_position: descriptor, pointer clauses, weighted blocks, modify-existing]\n");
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
    auto setDefinitionClause = reinterpret_cast<int (*)(const char*, const char*, const char*,
                                                        const char*, int, void*, void*)>(
        GetProcAddress(module, "Ck2NetTest_SetDefinitionClause"));
    auto applyPendingClauses = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ApplyPendingDefinitionClauses"));
    auto setContentBlock = reinterpret_cast<int (*)(const char*, const char*, const char*,
                                                    const char*, int, void*, void*, const void*,
                                                    int)>(
        GetProcAddress(module, "Ck2NetTest_SetContentWeightedBlock"));
    auto setContentBlockFloat = reinterpret_cast<int (*)(const char*, const char*, const char*,
                                                         const char*, float, void*, void*,
                                                         const void*, int)>(
        GetProcAddress(module, "Ck2NetTest_SetContentWeightedBlockFloat"));
    auto applyPendingBlocks = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ApplyPendingContentWeightedBlocks"));
    auto positionObject = reinterpret_cast<void* (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_CouncilPositionObject"));
    auto destroyClauses = reinterpret_cast<int (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_DestroyCouncilPositionClauses"));
    auto clauseLive = reinterpret_cast<int (*)()>(GetProcAddress(module, "Ck2NetTest_ClauseLive"));
    auto clauseFrees = reinterpret_cast<int (*)()>(GetProcAddress(module, "Ck2NetTest_ClauseFrees"));
    Check(declareContent != nullptr && applyContent != nullptr && resetApplied != nullptr &&
              clearPending != nullptr && setContentRegistry != nullptr &&
              setDefinitionClause != nullptr && applyPendingClauses != nullptr &&
              setContentBlock != nullptr && setContentBlockFloat != nullptr &&
              applyPendingBlocks != nullptr && positionObject != nullptr &&
              destroyClauses != nullptr && clauseLive != nullptr && clauseFrees != nullptr,
          "the council_position content seams are exported");
    if (declareContent == nullptr || applyContent == nullptr || resetApplied == nullptr ||
        clearPending == nullptr || setContentRegistry == nullptr ||
        setDefinitionClause == nullptr || applyPendingClauses == nullptr ||
        setContentBlock == nullptr || setContentBlockFloat == nullptr ||
        applyPendingBlocks == nullptr || positionObject == nullptr ||
        destroyClauses == nullptr || clauseLive == nullptr || clauseFrees == nullptr)
        return;

    auto resetAll = [&]() {
        ResetCouncilPositionStandIn();
        setContentRegistry(CouncilPositionStandInSlot());
        clearPending();
        resetApplied();
    };
    const int liveStart = clauseLive();

    // Descriptor and fields: shape A1 on the shared 0x50 manager, no finaliser, no save, seven
    // descriptor rows including the two pointer clauses and two weighted blocks.
    {
        const Ck2NetKindDesc& kind = council_position::kKind;
        Check(kind.size == 0x1b8u && kind.ctor == 8232u && kind.loader == 8246u &&
                  kind.registry.rva == 0x1665e38u && kind.registry.indirect == 1u &&
                  kind.registry.add == 0u && kind.registry.count == 0u &&
                  kind.registry.bucket == 4u && kind.registry.buckets == 8u &&
                  kind.registry.begin == 0x10u && kind.registry.end == 0x18u &&
                  kind.registry.cap == 0x20u && kind.nameOffset == 0x10u &&
                  kind.shape == Ck2NetShape::A1 &&
                  kind.insert.kind == Ck2NetInsert::HashVector &&
                  kind.insert.helper == 4373u && kind.insert.push == 2710u &&
                  kind.finaliser == 0u && kind.finaliserScope == Ck2NetScope::None &&
                  kind.save == Ck2NetSave::None && kind.find == Ck2NetFind::NameHash &&
                  kind.findId == 4374u && std::strcmp(kind.family, "council_positions") == 0 &&
                  std::strcmp(kind.requiresKinds, "council_voting") == 0,
              "descriptor: council_position is A1 hash+vector into the shared manager at 0x1665e38 "
              "and requires council_voting (voting_patterns resolve same-build patterns), "
              "size 0x1b8, ctor 8232, finder 4374, no finaliser, save none, family council_positions");
        Check(kind.fieldCount == 7u, "fields: council_position carries all 7 descriptor rows");
        const Ck2NetFieldDesc* icon = PositionField(kind, "icon");
        const Ck2NetFieldDesc* may = PositionField(kind, "may_request_law_change");
        const Ck2NetFieldDesc* potential = PositionField(kind, "potential");
        const Ck2NetFieldDesc* warTarget = PositionField(kind, "war_target");
        const Ck2NetFieldDesc* selection = PositionField(kind, "selection");
        const Ck2NetFieldDesc* defaultSelection = PositionField(kind, "default_selection");
        const Ck2NetFieldDesc* voting = PositionField(kind, "voting_patterns");
        Check(icon != nullptr && icon->offset == 0x50u && icon->width == 4u &&
                  icon->type == Ck2NetValueType::Int32 &&
                  std::strcmp(icon->defaultValue, "1") == 0 &&
                  may != nullptr && may->offset == 0x54u && may->width == 1u &&
                  may->type == Ck2NetValueType::Bool &&
                  std::strcmp(may->defaultValue, "1") == 0,
              "fields: icon (+0x50 int32 default 1) and may_request_law_change (+0x54 bool default 1)");
        Check(potential != nullptr && potential->offset == 0x58u && potential->width == 8u &&
                  potential->type == Ck2NetValueType::ClauseTriggerPointer &&
                  std::strcmp(potential->write, "pointer-trigger") == 0 &&
                  warTarget != nullptr && warTarget->offset == 0x180u &&
                  warTarget->width == 8u &&
                  warTarget->type == Ck2NetValueType::ClauseTriggerPointer &&
                  std::strcmp(warTarget->write, "pointer-trigger") == 0,
              "fields: potential (+0x58) and war_target (+0x180) are pointer-trigger clause rows");
        Check(selection != nullptr && selection->offset == 0x60u && selection->width == 0u &&
                  selection->type == Ck2NetValueType::WeightedBlock &&
                  std::strcmp(selection->write, "weighted-block") == 0 &&
                  defaultSelection != nullptr && defaultSelection->offset == 0xf0u &&
                  defaultSelection->width == 0u &&
                  defaultSelection->type == Ck2NetValueType::WeightedBlock &&
                  std::strcmp(defaultSelection->write, "weighted-block") == 0 &&
                  voting != nullptr && voting->offset == 0x188u && voting->width == 0x18u &&
                  voting->type == Ck2NetValueType::CouncilVotingList &&
                  std::strcmp(voting->write, "council-voting-list") == 0,
              "fields: selection (+0x60) and default_selection (+0xf0) are weighted blocks and "
              "voting_patterns (+0x188) is the carried council-voting list row");
        const KindAudit audit = AuditKind(kind);
        Check(!audit.failed && audit.fieldCount == 7 && audit.checked == 2 &&
                  audit.unverifiable == 5,
              "self-check: the council_position layout audit passes with the two scalar rows "
              "checked and the five pointer/block/list rows unverifiable");
    }

    // Create: scalar fields, two pointer trigger blocks created at +0x58/+0x180, two weighted
    // blocks with int factor/trigger/entries, and the hash/vector insert beside a shipped row.
    {
        resetAll();
        void* shipped = SeedCouncilPositionStandIn("loyalist");
        FieldBuilder fields;
        fields.Int("icon", 7);
        fields.Bool("may_request_law_change", false);
        int state = 1;
        int potentialBody = 2;
        int warBody = 3;
        int blockBody = 4;
        int entryBody = 5;
        Spec triggered{500, 0, &entryBody, &state};
        Spec plain{700, 0, nullptr, nullptr};
        Spec entries[2] = {triggered, plain};
        Check(declareContent("council_position", "testmod", "probe_position", 0, 0, fields.fields,
                             fields.count) == 1 &&
                  setDefinitionClause("council_position", "testmod", "probe_position",
                                      "potential", 1, &potentialBody, &state) == 1 &&
                  setDefinitionClause("council_position", "testmod", "probe_position",
                                      "war_target", 1, &warBody, &state) == 1 &&
                  setContentBlock("council_position", "testmod", "probe_position", "selection",
                                  3, &blockBody, &state, entries, 2) == 1 &&
                  setContentBlock("council_position", "testmod", "probe_position",
                                  "default_selection", 4, nullptr, nullptr, nullptr, 0) == 1,
              "create: the declaration, two pointer clauses and two weighted blocks record");
        Check(setDefinitionClause("council_position", "testmod", "probe_position", "potential",
                                  1, &potentialBody, &state) == 0 &&
                  PluginLogged("field 'potential' is already declared by this build"),
              "create: a duplicate pointer clause install is refused");
        Check(setContentBlock("council_position", "testmod", "probe_position", "selection", 1,
                              nullptr, nullptr, nullptr, 0) == 0 &&
                  PluginLogged("field 'selection' is already declared by this build"),
              "create: a duplicate weighted block is refused");
        Check(setContentBlock("council_position", "testmod", "probe_position", "icon", 1,
                              nullptr, nullptr, nullptr, 0) == 0 &&
                  PluginLogged("is not a weighted-block field of the kind's descriptor"),
              "weighted refusal: a non-block field is one line");
        Check(setContentBlock("council_position", "testmod", "probe_position", "selection", 1,
                              &blockBody, nullptr, nullptr, 0) == 0 &&
                  PluginLogged("needs both a body and its state"),
              "weighted refusal: a base trigger body without state is one line");
        Spec badEntry{600, 0, &entryBody, nullptr};
        Check(setContentBlock("council_position", "testmod", "probe_position", "selection", 1,
                              nullptr, nullptr, &badEntry, 1) == 0 &&
                  PluginLogged("has a modifier entry with a body but no state"),
              "weighted refusal: an entry body without state is one line");
        applyContent();
        void* object = positionObject("probe_position");
        Check(object != nullptr && FindCouncilPositionStandIn("probe_position") == object,
              "create: the new position is in the manager's name hash");
        Check(CouncilPositionStandInVectorCount() == 2 &&
                  CouncilPositionStandInVectorAt(0) == shipped &&
                  CouncilPositionStandInVectorAt(1) == object,
              "create: the new object is appended after the shipped position");
        if (object != nullptr) {
            auto* bytes = static_cast<unsigned char*>(object);
            int icon = 0;
            std::memcpy(&icon, bytes + 0x50, sizeof(icon));
            Check(icon == 7 && bytes[0x54] == 0,
                  "create: icon and may_request_law_change land at their offsets");
            for (std::size_t pointerOffset : {std::size_t{0x58}, std::size_t{0x180}}) {
                void* block = nullptr;
                std::memcpy(&block, bytes + pointerOffset, sizeof(block));
                std::uint32_t stamp = 0;
                void* vtable = nullptr;
                if (block != nullptr) {
                    std::memcpy(&stamp, static_cast<unsigned char*>(block) + 0x08, sizeof(stamp));
                    std::memcpy(&vtable, block, sizeof(vtable));
                }
                Check(block != nullptr && stamp == 0x18eu &&
                          vtable == reinterpret_cast<void*>(g_allowBlockVtable) &&
                          PositionPointerChildren(object, pointerOffset) == 1,
                      "create: the pointer trigger slot holds a 0x60 block with the 0x18e word, "
                      "the trigger vtable and one managed child");
            }
            auto factorAt = [bytes](std::size_t blockOffset) {
                int factor = 0;
                std::memcpy(&factor, bytes + blockOffset + 0x88, sizeof(factor));
                return factor;
            };
            void* blockVtable = nullptr;
            std::memcpy(&blockVtable, bytes + 0x60, sizeof(blockVtable));
            void* triggerVtable = nullptr;
            std::memcpy(&triggerVtable, bytes + 0x60 + 0x28, sizeof(triggerVtable));
            Check(factorAt(0x60) == 3 && PositionBlockChildren(object, 0x60) == 1 &&
                      PositionEntries(object, 0x60) == 2 &&
                      PositionEntryFactor(object, 0x60, 0) == 500 &&
                      PositionEntryFactor(object, 0x60, 1) == 700 &&
                      factorAt(0xf0) == 4 && PositionBlockChildren(object, 0xf0) == 0 &&
                      PositionEntries(object, 0xf0) == 0 &&
                      blockVtable == reinterpret_cast<void*>(g_councilPositionBlockVtable) &&
                      triggerVtable == reinterpret_cast<void*>(g_allowBlockVtable),
                  "create: selection stores int factor 3, base trigger and two entries; "
                  "default_selection stores factor 4; the block vtables are preserved");
            Check(clauseLive() == liveStart + 4,
                  "create: two pointer children, one base trigger and one entry trigger are live");
        }
        Check(destroyClauses(object) == 4 && clauseLive() == liveStart,
              "create: the four managed clauses tear down to the starting clause balance");
        clearPending();
        resetApplied();
    }

    // Float-factor path: SetContentWeightedBlockFloat writes the 32-bit float factor at
    // block+0x88 without truncation, while the int entry keeps writing a fixed-point int there.
    {
        resetAll();
        void* shipped = SeedCouncilPositionStandIn("loyalist");
        int state = 1;
        int blockBody = 4;
        Check(shipped != nullptr &&
                  declareContent("council_position", "testmod", "float_position", 0, 0, nullptr,
                                 0) == 1 &&
                  setContentBlock("council_position", "testmod", "float_position", "selection",
                                  1500, &blockBody, &state, nullptr, 0) == 1 &&
                  setContentBlockFloat("council_position", "testmod", "float_position",
                                       "default_selection", 1.5f, nullptr, nullptr, nullptr,
                                       0) == 1,
              "float path: an int-factor block and a float-factor block record in one window");
        Check(setContentBlockFloat("council_position", "testmod", "float_position",
                                   "default_selection", 2.5f, nullptr, nullptr, nullptr, 0) == 0 &&
                  PluginLogged("field 'default_selection' is already declared by this build"),
              "float path: a duplicate float weighted block is refused");
        applyContent();
        void* object = positionObject("float_position");
        if (object != nullptr) {
            auto* bytes = static_cast<unsigned char*>(object);
            int intFactor = 0;
            std::memcpy(&intFactor, bytes + 0x60 + 0x88, sizeof(intFactor));
            std::uint32_t floatBits = 0;
            std::memcpy(&floatBits, bytes + 0xf0 + 0x88, sizeof(floatBits));
            float floatFactor = 0.0f;
            std::memcpy(&floatFactor, bytes + 0xf0 + 0x88, sizeof(floatFactor));
            Check(intFactor == 1500,
                  "float path: the int entry still writes int 1500 at selection +0x88");
            Check(floatFactor == 1.5f && floatBits == 0x3fc00000u,
                  "float path: the float entry writes 1.5f (0x3fc00000) at default_selection "
                  "+0x88");
        }
        Check(object != nullptr && PositionBlockChildren(object, 0x60) == 1 &&
                  PositionBlockChildren(object, 0xf0) == 0,
              "float path: the base trigger is attached and the block has no stored entries");
        Check(destroyClauses(object) == 1 && clauseLive() == liveStart,
              "float path: the managed base trigger tears down to the starting clause balance");
        clearPending();
        resetApplied();
    }

    // Modify existing: a shipped position's icon/law-change byte are written into the existing
    // object, no second object is inserted; omitted blocks stay parsed; a supplied pointer clause
    // reuses the existing block and destroys its old child; a supplied weighted block replaces
    // the old entries and keeps the block vtable.
    {
        resetAll();
        void* shipped = SeedCouncilPositionStandIn("loyalist");
        Check(shipped != nullptr, "modify: the shipped loyalist position seeds");
        if (shipped != nullptr) {
            auto* bytes = static_cast<unsigned char*>(shipped);
            FieldBuilder fields;
            fields.Int("icon", 5);
            fields.Bool("may_request_law_change", false);
            int state = 1;
            int body = 2;
            int entryBody = 3;
            Spec entries[1] = {{800, 0, &entryBody, &state}};
            Check(declareContent("council_position", "testmod", "loyalist", 0, 0, fields.fields,
                                 fields.count) == 1 &&
                      setDefinitionClause("council_position", "testmod", "loyalist", "potential",
                                          1, &body, &state) == 1 &&
                      setContentBlock("council_position", "testmod", "loyalist", "selection", 2,
                                      &body, &state, entries, 1) == 1,
                  "modify: the existing position's fields, clause and block record");
            applyContent();
            Check(positionObject("loyalist") == shipped &&
                      CouncilPositionStandInVectorCount() == 1 &&
                      PluginLogged("written into the object the registry already answers"),
                  "modify: the existing object is updated in place and nothing is inserted");
            int icon = 0;
            std::memcpy(&icon, bytes + 0x50, sizeof(icon));
            int factor = 0;
            std::memcpy(&factor, bytes + 0x60 + 0x88, sizeof(factor));
            void* blockVtable = nullptr;
            std::memcpy(&blockVtable, bytes + 0x60, sizeof(blockVtable));
            void* pointerBlock = nullptr;
            std::memcpy(&pointerBlock, bytes + 0x58, sizeof(pointerBlock));
            Check(icon == 5 && bytes[0x54] == 0,
                  "modify: icon and may_request_law_change are written onto the shipped object");
            Check(factor == 2 && PositionBlockChildren(shipped, 0x60) == 1 &&
                      PositionEntries(shipped, 0x60) == 1 &&
                      PositionEntryFactor(shipped, 0x60, 0) == 800 &&
                      blockVtable == reinterpret_cast<void*>(g_councilPositionBlockVtable),
                  "modify: selection is replaced at +0x60 and keeps its block vtable");
            Check(pointerBlock != nullptr && PositionPointerChildren(shipped, 0x58) == 1 &&
                      PositionPointerChildren(shipped, 0x180) == 0,
                  "modify: potential creates the pointer block at +0x58; the omitted war_target "
                  "stays null");
            const int liveAfterFirst = clauseLive();
            const int pointerBlockChildrenBefore = PositionPointerChildren(shipped, 0x58);
            const int freesBefore = clauseFrees();
            clearPending();
            resetApplied();
            int body2 = 7;
            Spec replacement[1] = {{900, 0, nullptr, nullptr}};
            Check(declareContent("council_position", "testmod", "loyalist", 0, 0, nullptr, 0) ==
                      1 &&
                      setDefinitionClause("council_position", "testmod", "loyalist", "potential",
                                          1, &body2, &state) == 1 &&
                      setContentBlock("council_position", "testmod", "loyalist", "selection", 6,
                                      nullptr, nullptr, replacement, 1) == 1,
                  "modify replace: a second declaration records the pointer clause and block");
            applyContent();
            void* pointerBlockAgain = nullptr;
            std::memcpy(&pointerBlockAgain, bytes + 0x58, sizeof(pointerBlockAgain));
            std::memcpy(&factor, bytes + 0x60 + 0x88, sizeof(factor));
            Check(pointerBlockAgain == pointerBlock &&
                      pointerBlockChildrenBefore == 1 &&
                      PositionPointerChildren(shipped, 0x58) == 1 &&
                      factor == 6 && PositionEntries(shipped, 0x60) == 1 &&
                      PositionEntryFactor(shipped, 0x60, 0) == 900 &&
                      clauseFrees() == freesBefore + 3 &&
                      clauseLive() == liveAfterFirst - 2,
                  "modify replace: the existing pointer block is reused with its old child "
                  "destroyed; the weighted block's old base and entry triggers are destroyed");
            Check(destroyClauses(shipped) == 1 && clauseLive() == liveStart,
                  "modify: the remaining managed clauses tear down to the starting balance");
        }
        clearPending();
        resetApplied();
    }

    // Refusals: the override map is refused one line; a raw scalar field bag cannot carry a
    // pointer clause or a weighted block. voting_patterns is carried now (see the
    // council_voting suite for the name resolution).
    {
        resetAll();
        const char* emptyList[1] = {nullptr};
        FieldBuilder voting;
        voting.List("voting_patterns", emptyList, 0);
        Check(declareContent("council_position", "testmod", "accepted_voting", 0, 0,
                             voting.fields, voting.count) == 1,
              "voting_patterns: the declaration records (carried now council_voting exists)");
        clearPending();
        resetApplied();
        FieldBuilder overrideMap;
        overrideMap.List("some_topic_key", emptyList, 0);
        Check(declareContent("council_position", "testmod", "refused_override", 0, 0,
                             overrideMap.fields, overrideMap.count) == 0 &&
                  PluginLogged("keyed voting-pattern override map") &&
                  PluginLogged("is not carried in this build"),
              "refusal: an override-map key is refused one line naming the map");

        DeclaredField potential{};
        potential.field = "potential";
        potential.type = static_cast<std::uint32_t>(Ck2NetValueType::ClauseTriggerPointer);
        potential.integer = 1;
        Check(declareContent("council_position", "testmod", "bag_pointer", 0, 0, &potential, 1) ==
                  1,
              "refusal: a field-bag potential declaration records (checked by the writer)");
        applyContent();
        Check(PluginLogged("is a pointer-stored trigger clause; install it through the clause "
                           "seam"),
              "refusal: a field-bag pointer clause is refused by the writer");
        clearPending();
        resetApplied();

        DeclaredField selection{};
        selection.field = "selection";
        selection.type = static_cast<std::uint32_t>(Ck2NetValueType::WeightedBlock);
        Check(declareContent("council_position", "testmod", "bag_block", 0, 0, &selection, 1) == 1,
              "refusal: a field-bag selection declaration records (checked by the writer)");
        applyContent();
        Check(PluginLogged("is a weighted block; set it through the weighted-block entry"),
              "refusal: a field-bag weighted block is refused by the writer");
        clearPending();
        resetApplied();
        setContentRegistry(nullptr);
        ResetCouncilPositionStandIn();
    }
}

}  // namespace ck2net_test
