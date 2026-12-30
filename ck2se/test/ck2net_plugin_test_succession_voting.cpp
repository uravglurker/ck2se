// The succession_voting content kind: token-keyed descriptor and insert, weighted blocks,
// stance vector, candidate_trigger clause seam and the modify-existing path.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

namespace {

const ck2net::Ck2NetFieldDesc* VotingField(const ck2net::Ck2NetKindDesc& kind,
                                           const char* script) {
    for (std::uint32_t index = 0; index < kind.fieldCount; ++index) {
        if (std::strcmp(kind.fields[index].script, script) == 0) return &kind.fields[index];
    }
    return nullptr;
}

int VotingChildren(void* object, std::size_t containerOffset) {
    if (object == nullptr) return -1;
    auto* container = static_cast<unsigned char*>(object) + containerOffset;
    auto** begin = *reinterpret_cast<void***>(container + 0x10);
    auto** end = *reinterpret_cast<void***>(container + 0x18);
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    return static_cast<int>(end - begin);
}

int VotingBlockChildren(void* object, std::size_t blockOffset) {
    return VotingChildren(object, blockOffset + 0x28);
}

int VotingEntries(void* object, std::size_t blockOffset) {
    if (object == nullptr) return -1;
    auto* block = static_cast<unsigned char*>(object) + blockOffset;
    auto** begin = *reinterpret_cast<void***>(block + 0x10);
    auto** end = *reinterpret_cast<void***>(block + 0x18);
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    return static_cast<int>(end - begin);
}

int VotingEntryFactor(void* object, std::size_t blockOffset, int index) {
    auto* block = static_cast<unsigned char*>(object) + blockOffset;
    auto** begin = *reinterpret_cast<void***>(block + 0x10);
    auto** end = *reinterpret_cast<void***>(block + 0x18);
    if (begin == nullptr || end == nullptr || index < 0 || begin + index >= end) return -1;
    int factor = 0;
    std::memcpy(&factor, static_cast<unsigned char*>(begin[index]) + 0x60, sizeof(factor));
    return factor;
}

int VotingStanceCount(void* object) {
    if (object == nullptr) return -1;
    auto* header = static_cast<unsigned char*>(object) + 0x1d0;
    auto** begin = *reinterpret_cast<void***>(header);
    auto** end = *reinterpret_cast<void***>(header + 8);
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    return static_cast<int>(end - begin);
}

void* VotingStanceAt(void* object, int index) {
    auto* header = static_cast<unsigned char*>(object) + 0x1d0;
    auto** begin = *reinterpret_cast<void***>(header);
    auto** end = *reinterpret_cast<void***>(header + 8);
    if (begin == nullptr || end == nullptr || index < 0 || begin + index >= end) return nullptr;
    return begin[index];
}

std::string VotingStanceName(void* stance) {
    if (stance == nullptr) return "";
    return *reinterpret_cast<std::string*>(static_cast<unsigned char*>(stance) + 0x90);
}

struct Spec {
    int factor;
    int reserved;
    void* body;
    void* state;
};
static_assert(sizeof(Spec) == 24, "the modifier spec is 24 bytes");

struct StanceSpec {
    const char* name;
    int factor;
    int icon;
    void* body;
    void* state;
    const Spec* specs;
    int count;
    int reserved;
};
static_assert(sizeof(StanceSpec) == 48, "the stance spec is 48 bytes");

}  // namespace

void RunSuccessionVotingTests(HMODULE module) {
    std::printf("\n[succession_voting: token key, weighted blocks, stances and clauses]\n");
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
    auto setVotingBlock = reinterpret_cast<int (*)(const char*, const char*, int, int, int, int,
                                                   void*, void*, const void*, int)>(
        GetProcAddress(module, "Ck2NetTest_SetSuccessionVotingBlock"));
    auto setVotingStances = reinterpret_cast<int (*)(const char*, const char*, const void*, int)>(
        GetProcAddress(module, "Ck2NetTest_SetSuccessionVotingStances"));
    auto applyPendingBlocks = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ApplyPendingSuccessionVotingBlocks"));
    auto applyPendingStances = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ApplyPendingSuccessionVotingStances"));
    auto destroyClauses = reinterpret_cast<int (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_DestroySuccessionVotingClauses"));
    auto clauseLive = reinterpret_cast<int (*)()>(GetProcAddress(module, "Ck2NetTest_ClauseLive"));
    auto clauseFrees = reinterpret_cast<int (*)()>(GetProcAddress(module, "Ck2NetTest_ClauseFrees"));
    Check(declareContent != nullptr && applyContent != nullptr && resetApplied != nullptr &&
              clearPending != nullptr && setContentRegistry != nullptr &&
              setDefinitionClause != nullptr && applyPendingClauses != nullptr &&
              setVotingBlock != nullptr && setVotingStances != nullptr &&
              applyPendingBlocks != nullptr && applyPendingStances != nullptr &&
              destroyClauses != nullptr && clauseLive != nullptr && clauseFrees != nullptr,
          "the succession_voting content and clause seams are exported");
    if (declareContent == nullptr || applyContent == nullptr || resetApplied == nullptr ||
        clearPending == nullptr || setContentRegistry == nullptr ||
        setDefinitionClause == nullptr || applyPendingClauses == nullptr ||
        setVotingBlock == nullptr || setVotingStances == nullptr ||
        applyPendingBlocks == nullptr || applyPendingStances == nullptr ||
        destroyClauses == nullptr || clauseLive == nullptr || clauseFrees == nullptr)
        return;

    auto resetAll = [&]() {
        ResetSuccessionVotingStandIn();
        setContentRegistry(SuccessionVotingCell());
        clearPending();
        resetApplied();
    };
    const int liveStart = clauseLive();

    // Descriptor and field rows: the token-keyed A1 row and its two descriptor fields.
    {
        const Ck2NetKindDesc& kind = succession_voting::kKind;
        Check(kind.size == 0x248u && kind.ctor == 17703u && kind.loader == 17708u &&
                  kind.registry.rva == 0x16674f0u && kind.registry.indirect == 1u &&
                  kind.registry.add == 0u && kind.registry.count == 0x18u &&
                  kind.registry.bucket == 0x1cu && kind.registry.buckets == 0x20u &&
                  kind.registry.begin == 0x0u && kind.registry.end == 0x8u &&
                  kind.registry.cap == 0x10u && kind.idField == 0x10u && kind.idWidth == 4u &&
                  kind.nameOffset == 0u && kind.insert.kind == Ck2NetInsert::TokenHashVector &&
                  kind.insert.helper == 0u && kind.insert.push == 2710u &&
                  std::strcmp(kind.ctorArgs, "$id") == 0 && kind.save == Ck2NetSave::None &&
                  kind.finaliser == 0u && kind.afterInsert == Ck2NetAfterInsert::None,
              "descriptor: succession_voting is A1 token-hash+vector into DAT_1416674f0, size 0x248, "
              "ctor $id, no name offset, no finaliser, save none");
        Check(kind.fieldCount == 2u, "fields: succession_voting carries two descriptor rows");
        const Ck2NetFieldDesc* trigger = VotingField(kind, "candidate_trigger");
        const Ck2NetFieldDesc* maxAmount = VotingField(kind, "max_amount");
        Check(trigger != nullptr && trigger->offset == 0x1e8u &&
                  trigger->width == 0u &&
                  trigger->type == Ck2NetValueType::ClauseTrigger &&
                  std::strcmp(trigger->write, "clause-into-compound") == 0 &&
                  maxAmount != nullptr && maxAmount->offset == 0x138u &&
                  maxAmount->width == 4u && maxAmount->type == Ck2NetValueType::Int32 &&
                  std::strcmp(maxAmount->write, "raw") == 0 &&
                  std::strcmp(maxAmount->defaultValue, "0x7fffffff") == 0,
              "fields: candidate_trigger is the +0x1e8 clause row and max_amount the +0x138 int32 "
              "row with default 0x7fffffff");
    }

    // Token-keyed create, token finder and insert: a new definition is built with the ctor's
    // interned id and inserted into both the vector and the bucket chain; a second declaration of
    // the same name writes into that object and inserts nothing.
    {
        resetAll();
        Check(declareContent("succession_voting", "testmod", "probe_vote", 0, 0, nullptr, 0) == 1,
              "create: a zero-field succession_voting declaration records");
        applyContent();
        void* object = FindSuccessionVotingStandIn("probe_vote");
        auto* registry = static_cast<unsigned char*>(SuccessionVotingRegistry());
        auto** vectorBegin = *reinterpret_cast<void***>(registry);
        auto** vectorEnd = *reinterpret_cast<void***>(registry + 8);
        const int vectorCount = vectorBegin != nullptr
                                    ? static_cast<int>(vectorEnd - vectorBegin)
                                    : 0;
        std::uint32_t hashCount = 0;
        std::memcpy(&hashCount, registry + 0x18, sizeof(hashCount));
        auto** buckets = *reinterpret_cast<void***>(registry + 0x20);
        const unsigned id = 23002u;
        void* head = buckets != nullptr ? buckets[id % 0x1ffu] : nullptr;
        void* nodeObject = nullptr;
        if (head != nullptr) std::memcpy(&nodeObject, head, sizeof(nodeObject));
        std::uint32_t objectId = 0;
        if (object != nullptr)
            std::memcpy(&objectId, static_cast<unsigned char*>(object) + 0x10, sizeof(objectId));
        Check(object != nullptr && objectId == id && vectorCount == 1 && vectorBegin != nullptr &&
                  vectorBegin[0] == object && hashCount == 1 && nodeObject == object,
              "create: the object is keyed by the interned name token 23002 at +0x10, pushed into "
              "the vector at +0x00 and prepended into bucket[id % 0x1ff]");
        if (object != nullptr) {
            auto* bytes = static_cast<unsigned char*>(object);
            auto readInt = [bytes](std::size_t offset) {
                int value = 0;
                std::memcpy(&value, bytes + offset, sizeof(value));
                return value;
            };
            std::uint32_t stamp = 0;
            std::memcpy(&stamp, bytes + 0x1f0, sizeof(stamp));
            Check(readInt(0x18 + 0x88) == 1 && readInt(0xa8 + 0x88) == 1 &&
                      readInt(0x140 + 0x88) == 1 && readInt(0x138) == 0x7fffffff &&
                      stamp == 0x18eu && VotingBlockChildren(object, 0x18) == 0 &&
                      VotingBlockChildren(object, 0xa8) == 0 &&
                      VotingBlockChildren(object, 0x140) == 0 &&
                      VotingChildren(object, 0x1e8) == 0 && VotingStanceCount(object) == 0,
                  "create: the ctor defaults hold (three factors 1, max_amount 0x7fffffff, empty "
                  "trigger/entry/stance slots)");
        }

        // Same name, one max_amount field: the token finder answers the existing object.
        clearPending();
        resetApplied();
        DeclaredField maxField{};
        maxField.field = "max_amount";
        maxField.type = static_cast<std::uint32_t>(Ck2NetValueType::Int32);
        maxField.integer = 42;
        Check(declareContent("succession_voting", "testmod", "probe_vote", 0, 0, &maxField, 1) == 1,
              "modify: a declaration naming the existing definition records");
        applyContent();
        auto* bytes = static_cast<unsigned char*>(object);
        int maxAmount = 0;
        if (bytes != nullptr) std::memcpy(&maxAmount, bytes + 0x138, sizeof(maxAmount));
        auto** vectorBeginAfter = *reinterpret_cast<void***>(
            static_cast<unsigned char*>(SuccessionVotingRegistry()));
        std::uint32_t hashCountAfter = 0;
        std::memcpy(&hashCountAfter,
                    static_cast<unsigned char*>(SuccessionVotingRegistry()) + 0x18, 4);
        Check(FindSuccessionVotingStandIn("probe_vote") == object && maxAmount == 42 &&
                  vectorBeginAfter == vectorBegin && hashCountAfter == 1 &&
                  PluginLogged("written into the object the registry already answers"),
              "modify: max_amount is written at +0x138 onto the shipped object, no second object "
              "is inserted and the finder resolved the token");
        clearPending();
        resetApplied();
    }

    // Weighted blocks: int factor, base trigger, two entries, elector_selection max_amount and
    // its subclass vtable; a replacement clears the old entries and trigger errors.
    {
        resetAll();
        void* object = SeedSuccessionVotingStandIn("feudal_elective");
        Check(object != nullptr, "weighted: the shipped feudal_elective seeds");
        auto* bytes = static_cast<unsigned char*>(object);
        void* blockVtableBefore = nullptr;
        void* selectionVtableBefore = nullptr;
        std::memcpy(&blockVtableBefore, bytes + 0x18, sizeof(blockVtableBefore));
        std::memcpy(&selectionVtableBefore, bytes + 0xa8, sizeof(selectionVtableBefore));
        int body = 1;
        int state = 2;
        Spec triggered{500, 0, &body, &state};
        Spec plain{700, 0, nullptr, nullptr};
        Spec twoEntries[2] = {triggered, plain};
        Spec oneEntry[1] = {plain};
        Check(setVotingBlock("testmod", "feudal_elective", 3, 1, 0, 0, nullptr, nullptr, nullptr,
                             0) == 0 &&
                  PluginLogged("field 'slot-3' is not a succession_voting weighted-block slot"),
              "weighted refusal: an unknown slot is one line");
        Check(setVotingBlock("testmod", "feudal_elective", 0, 1, 1, 5, nullptr, nullptr, nullptr,
                             0) == 0 &&
                  PluginLogged("field 'candidate_vote_score' carries max_amount, which belongs "
                               "only to elector_selection"),
              "weighted refusal: max_amount on a non-selection slot is refused");
        Check(setVotingBlock("testmod", "feudal_elective", 0, 1, 0, 0, &body, nullptr, nullptr,
                             0) == 0 &&
                  PluginLogged("field 'candidate_vote_score' needs both a body and its state"),
              "weighted refusal: a base trigger body without state is refused");
        Spec badEntry{700, 0, &body, nullptr};
        Check(setVotingBlock("testmod", "feudal_elective", 0, 1, 0, 0, nullptr, nullptr,
                             &badEntry, 1) == 0 &&
                  PluginLogged("has a modifier entry with a body but no state"),
              "weighted refusal: an entry body without state is one line");
        Check(setVotingBlock("testmod", "feudal_elective", 0, 3, 0, 0, &body, &state,
                             twoEntries, 2) == 1,
              "weighted: slot 0 records with a base trigger and two entries");
        Check(setVotingBlock("testmod", "feudal_elective", 0, 3, 0, 0, &body, &state, nullptr,
                             0) == 0 &&
                  PluginLogged("field 'candidate_vote_score' is already declared by this build"),
              "weighted refusal: the same mod and slot twice is one refusal line");
        Check(setVotingBlock("testmod", "feudal_elective", 1, 4, 1, 9, &body, &state, oneEntry,
                             1) == 1 &&
                  setVotingBlock("testmod", "feudal_elective", 2, 5, 0, 0, nullptr, nullptr,
                                 nullptr, 0) == 1,
              "weighted: slots 1 and 2 record");
        applyContent();
        auto factorAt = [bytes](std::size_t blockOffset) {
            int factor = 0;
            std::memcpy(&factor, bytes + blockOffset + 0x88, sizeof(factor));
            return factor;
        };
        int maxAmount = 0;
        std::memcpy(&maxAmount, bytes + 0x138, sizeof(maxAmount));
        void* blockVtableAfter = nullptr;
        void* selectionVtableAfter = nullptr;
        std::memcpy(&blockVtableAfter, bytes + 0x18, sizeof(blockVtableAfter));
        std::memcpy(&selectionVtableAfter, bytes + 0xa8, sizeof(selectionVtableAfter));
        Check(factorAt(0x18) == 3 && VotingBlockChildren(object, 0x18) == 1 &&
                  VotingEntries(object, 0x18) == 2 &&
                  VotingEntryFactor(object, 0x18, 0) == 500 &&
                  VotingEntryFactor(object, 0x18, 1) == 700,
              "weighted: candidate_vote_score stores int factor 3, base trigger and two entries");
        Check(factorAt(0xa8) == 4 && maxAmount == 9 && VotingBlockChildren(object, 0xa8) == 1 &&
                  VotingEntries(object, 0xa8) == 1 &&
                  VotingEntryFactor(object, 0xa8, 0) == 700 &&
                  selectionVtableAfter == selectionVtableBefore &&
                  selectionVtableAfter != blockVtableBefore &&
                  blockVtableAfter == blockVtableBefore,
              "weighted: elector_selection stores factor 4, max_amount 9 and keeps its subclass "
              "vtable");
        Check(factorAt(0x140) == 5 && VotingBlockChildren(object, 0x140) == 0 &&
                  VotingEntries(object, 0x140) == 0,
              "weighted: elector_vote_strength stores factor 5 with no trigger or entries");
        Check(clauseLive() == liveStart + 3, "weighted: three base/entry trigger clauses are live");
        const int liveBeforeReplace = clauseLive();
        const int freesBeforeReplace = clauseFrees();
        clearPending();
        resetApplied();
        Spec replacement[1] = {{850, 0, nullptr, nullptr}};
        Check(setVotingBlock("testmod", "feudal_elective", 0, 8, 0, 0, &body, &state,
                             replacement, 1) == 1,
              "weighted replace: a replacement block records");
        applyContent();
        Check(factorAt(0x18) == 8 && VotingBlockChildren(object, 0x18) == 1 &&
                  VotingEntries(object, 0x18) == 1 &&
                  VotingEntryFactor(object, 0x18, 0) == 850 &&
                  VotingEntryFactor(object, 0x18, 1) == -1 &&
                  clauseFrees() == freesBeforeReplace + 2 &&
                  clauseLive() == liveBeforeReplace - 1,
              "weighted replace: the old base trigger and two entries are destroyed and the block "
              "holds the new factor, one trigger and one entry");
        Check(factorAt(0xa8) == 4 && maxAmount == 9 && VotingEntries(object, 0xa8) == 1,
              "weighted replace: an unsupplied slot keeps its block, entries and max_amount");
        Check(destroyClauses(object) == 2 && clauseLive() == liveStart,
              "weighted: the remaining blocks tear down to the starting clause balance");
        clearPending();
        resetApplied();
    }

    // A parsed block's entries vector can also carry entries owned by a scripted_score_value:
    // the weighted-block parser pushes those shared entry pointers (0x14082DCE0#L95-L117) straight
    // into block+0x10. They have the same weighted-entry layout as the block's own modifier
    // entries, so replacement must drop the pointers without destroying the shared entry or its
    // child, tearing down only entries the plugin itself built.
    {
        resetAll();
        void* object = SeedSuccessionVotingStandIn("feudal_elective");
        Check(object != nullptr, "parsed layout: the shipped feudal_elective seeds");
        auto* bytes = static_cast<unsigned char*>(object);
        void* selectionVtable = nullptr;
        void* blockVtable = nullptr;
        std::memcpy(&selectionVtable, bytes + 0xa8, sizeof(selectionVtable));
        std::memcpy(&blockVtable, bytes + 0x18, sizeof(blockVtable));
        void* shared = SeedSuccessionVotingSharedEntry(object, 0xa8);
        Check(shared != nullptr && VotingEntries(object, 0xa8) == 1 &&
                  VotingChildren(shared, 0) == 1 &&
                  SuccessionVotingClauseChildCount(shared) == 1,
              "parsed layout: elector_selection holds one shared scripted_score_value entry with its child");
        int body = 21;
        int state = 22;
        Spec plain{600, 0, nullptr, nullptr};
        Spec entries[1] = {plain};
        Check(setVotingBlock("testmod", "feudal_elective", 1, 5, 1, 4, &body, &state, entries,
                             1) == 1,
              "parsed layout: an elector_selection replacement records");
        applyContent();
        int factor = 0;
        int maxAmount = 0;
        std::memcpy(&factor, bytes + 0xa8 + 0x88, sizeof(factor));
        std::memcpy(&maxAmount, bytes + 0x138, sizeof(maxAmount));
        void* selectionAfter = nullptr;
        std::memcpy(&selectionAfter, bytes + 0xa8, sizeof(selectionAfter));
        Check(factor == 5 && maxAmount == 4 && selectionAfter == selectionVtable &&
                  selectionAfter != blockVtable && VotingBlockChildren(object, 0xa8) == 1 &&
                  VotingEntries(object, 0xa8) == 1 &&
                  VotingEntryFactor(object, 0xa8, 0) == 600,
              "parsed layout: the subclass block is refilled with the new factor, trigger and entry and keeps its vtable");
        void* sharedVtable = nullptr;
        std::memcpy(&sharedVtable, shared, sizeof(sharedVtable));
        Check(SuccessionVotingSharedClauseDestroys() == 0 &&
                  SuccessionVotingSharedChildDestroys() == 0 &&
                  sharedVtable == SuccessionVotingSharedVtable() &&
                  SuccessionVotingClauseChildCount(shared) == 1,
              "parsed layout: the shared scripted_score_value entry and its child survive the replacement untouched");
        Check(clauseLive() == liveStart + 1,
              "parsed layout: the base trigger's managed clause is live");
        clearPending();
        resetApplied();
        Check(destroyClauses(object) >= 0 && clauseLive() == liveStart,
              "parsed layout: teardown closes the clause balance");
    }

    // A parsed block's base trigger children vector (block+0x38) can also hold the shared
    // top-level trigger children of a scripted_score_value referenced by the block: the parser
    // appends those child pointers (0x14082DCE0#L106-L141) just as it pushes the shared entries.
    // Replacement must drop the pointers without destroying the shared children, while the
    // plugin's own base trigger child stays owned and is torn down on the next replacement.
    {
        resetAll();
        void* object = SeedSuccessionVotingStandIn("feudal_elective");
        Check(object != nullptr, "parsed base trigger: the shipped feudal_elective seeds");
        auto* bytes = static_cast<unsigned char*>(object);
        void* selectionVtable = nullptr;
        std::memcpy(&selectionVtable, bytes + 0xa8, sizeof(selectionVtable));
        void* shared = SeedScoreBlockSharedBaseTrigger(object, 0xa8);
        void* sharedVtable = nullptr;
        if (shared != nullptr) std::memcpy(&sharedVtable, shared, sizeof(sharedVtable));
        Check(shared != nullptr && VotingBlockChildren(object, 0xa8) == 1 &&
                  sharedVtable == ScoreBlockSharedBaseTriggerVtable(),
              "parsed base trigger: elector_selection holds one shared scripted_score_value trigger child");
        int body = 41;
        int state = 42;
        Spec plain{600, 0, nullptr, nullptr};
        Spec entries[1] = {plain};
        const int liveBefore = clauseLive();
        Check(setVotingBlock("testmod", "feudal_elective", 1, 5, 1, 4, &body, &state, entries,
                             1) == 1,
              "parsed base trigger: an elector_selection replacement records");
        applyContent();
        int factor = 0;
        int maxAmount = 0;
        std::memcpy(&factor, bytes + 0xa8 + 0x88, sizeof(factor));
        std::memcpy(&maxAmount, bytes + 0x138, sizeof(maxAmount));
        void* selectionAfter = nullptr;
        std::memcpy(&selectionAfter, bytes + 0xa8, sizeof(selectionAfter));
        auto** triggerBegin =
            *reinterpret_cast<void***>(bytes + 0xa8 + 0x28 + 0x10);
        auto** triggerEnd = *reinterpret_cast<void***>(bytes + 0xa8 + 0x28 + 0x18);
        void* newBase = triggerBegin != nullptr && triggerEnd != nullptr &&
                                triggerEnd > triggerBegin
                            ? triggerBegin[0]
                            : nullptr;
        void* newBaseVtable = nullptr;
        if (newBase != nullptr) std::memcpy(&newBaseVtable, newBase, sizeof(newBaseVtable));
        Check(factor == 5 && maxAmount == 4 && selectionAfter == selectionVtable &&
                  VotingBlockChildren(object, 0xa8) == 1 &&
                  VotingEntries(object, 0xa8) == 1 &&
                  VotingEntryFactor(object, 0xa8, 0) == 600 && newBase != nullptr &&
                  newBase != shared &&
                  newBaseVtable != ScoreBlockSharedBaseTriggerVtable() &&
                  clauseLive() == liveBefore + 1,
              "parsed base trigger: the block is refilled with its own managed base trigger and entry");
        Check(ScoreBlockSharedBaseTriggerDestroys() == 0 &&
                  sharedVtable == ScoreBlockSharedBaseTriggerVtable() &&
                  *reinterpret_cast<std::uint32_t*>(static_cast<unsigned char*>(shared) + 0x08) ==
                      0x18eu,
              "parsed base trigger: the shared trigger child survives the replacement untouched");
        const int liveAfterFirst = clauseLive();
        const int freesAfterFirst = clauseFrees();
        clearPending();
        resetApplied();
        Check(setVotingBlock("testmod", "feudal_elective", 1, 6, 0, 0, nullptr, nullptr,
                             nullptr, 0) == 1,
              "parsed base trigger: a triggerless replacement records");
        applyContent();
        Check(VotingBlockChildren(object, 0xa8) == 0 && VotingEntries(object, 0xa8) == 0 &&
                  clauseFrees() == freesAfterFirst + 1 &&
                  clauseLive() == liveAfterFirst - 1 &&
                  ScoreBlockSharedBaseTriggerDestroys() == 0 &&
                  sharedVtable == ScoreBlockSharedBaseTriggerVtable(),
              "parsed base trigger: the plugin's own base trigger is destroyed and the shared child still survives");
        clearPending();
        resetApplied();
        Check(destroyClauses(object) >= 0 && clauseLive() == liveStart,
              "parsed base trigger: teardown closes the clause balance");
    }

    // Stances: the owned 0xb8 list is replaced wholesale, destroying the old objects first.
    {
        resetAll();
        void* object = SeedSuccessionVotingStandIn("eldership_rules");
        Check(object != nullptr, "stances: the shipped eldership_rules seeds");
        // One existing stance in the vector, built by the same stand-in ctor.
        void* oldStance = TestDecisionAlloc(0xb8);
        std::string oldName("old_stance");
        StandInSuccessionVotingStanceCtor(oldStance, &oldName);
        void* value = oldStance;
        TestPushBack(static_cast<unsigned char*>(object) + 0x1d0, &value);
        Check(VotingStanceCount(object) == 1 && VotingStanceName(oldStance) == "old_stance",
              "stances: one pre-existing stance is in the vector");

        int body = 31;
        int state = 32;
        Spec plain{800, 0, nullptr, nullptr};
        Spec triggered{900, 0, &body, &state};
        StanceSpec list[2] = {};
        list[0].name = "elder_plain";
        list[0].factor = 6;
        list[0].icon = 2;
        list[0].specs = &plain;
        list[0].count = 1;
        list[1].name = "elder_triggered";
        list[1].factor = 7;
        list[1].icon = 3;
        list[1].body = &body;
        list[1].state = &state;
        list[1].specs = &triggered;
        list[1].count = 1;
        StanceSpec bad = list[0];
        bad.name = "";
        Check(setVotingStances("testmod", "eldership_rules", &bad, 1) == 0 &&
                  PluginLogged("field 'elector_stances' has a stance with no name"),
              "stance refusal: a stance with no name is one line");
        bad = list[1];
        bad.state = nullptr;
        Check(setVotingStances("testmod", "eldership_rules", &bad, 1) == 0 &&
                  PluginLogged("has a stance with a base trigger body but no state"),
              "stance refusal: a stance base trigger body without state is refused");
        Check(setVotingStances("testmod", "eldership_rules", list, 2) == 1,
              "stances: a two-stance list records");
        Check(setVotingStances("testmod", "eldership_rules", list, 2) == 0 &&
                  PluginLogged("field 'elector_stances' is already declared by this build"),
              "stance refusal: the same mod and definition twice is one line");
        const int destroysBefore = SuccessionVotingStanceDestroys();
        applyContent();
        Check(SuccessionVotingStanceDestroys() == destroysBefore + 1 &&
                  VotingStanceCount(object) == 2,
              "stances: the old owned stance was destroyed through vtable slot 0 and two new "
              "stances replace it");
        void* first = VotingStanceAt(object, 0);
        void* second = VotingStanceAt(object, 1);
        auto stanceFactor = [](void* stance) {
            int factor = 0;
            if (stance != nullptr)
                std::memcpy(&factor, static_cast<unsigned char*>(stance) + 0x88, sizeof(factor));
            return factor;
        };
        auto stanceIcon = [](void* stance) {
            int icon = 0;
            if (stance != nullptr)
                std::memcpy(&icon, static_cast<unsigned char*>(stance) + 0xb0, sizeof(icon));
            return icon;
        };
        Check(first != nullptr && second != nullptr && VotingStanceName(first) == "elder_plain" &&
                  VotingStanceName(second) == "elder_triggered" &&
                  stanceFactor(first) == 6 && stanceIcon(first) == 2 &&
                  stanceFactor(second) == 7 && stanceIcon(second) == 3,
              "stances: the new objects carry their names at +0x90, factors at +0x88 and icons at "
              "+0xb0");
        Check(VotingEntries(first, 0) == 1 && VotingBlockChildren(first, 0) == 0 &&
                  VotingEntries(second, 0) == 1 && VotingBlockChildren(second, 0) == 1,
              "stances: the stance weighted block carries its entries and base trigger");
        Check(clauseLive() == liveStart + 2,
              "stances: the triggered stance contributes two live clauses");
        const int freesBefore = clauseFrees();
        clearPending();
        resetApplied();
        StanceSpec single = {};
        single.name = "elder_third";
        single.factor = 1;
        single.icon = 4;
        Check(setVotingStances("testmod", "eldership_rules", &single, 1) == 1,
              "stances replace: a replacement list records");
        applyContent();
        Check(SuccessionVotingStanceDestroys() == destroysBefore + 3 &&
                  VotingStanceCount(object) == 1 &&
                  VotingStanceName(VotingStanceAt(object, 0)) == "elder_third" &&
                  clauseFrees() == freesBefore + 2 && clauseLive() == liveStart,
              "stances replace: both old stance objects are destroyed, their clauses freed and one "
              "new stance installed");
        Check(destroyClauses(object) == 0 && clauseLive() == liveStart,
              "stances: the stance list leaves no managed clause behind");
        clearPending();
        resetApplied();
    }

    // candidate_trigger through the clause seam: Attach keeps the existing children, Replace
    // destroys them; a refused declaration suppresses its own block change but not an explicit
    // block entry from another mod.
    {
        resetAll();
        void* object = SeedSuccessionVotingStandIn("eldership_rules");
        Check(object != nullptr, "clause: the shipped eldership_rules seeds");
        int body = 41;
        int state = 42;
        Check(setDefinitionClause("succession_voting", "testmod", "eldership_rules",
                                  "candidate_trigger", 0, &body, &state) == 1 &&
                  setDefinitionClause("succession_voting", "othermod", "eldership_rules",
                                      "candidate_trigger", 0, &body, &state) == 1,
              "clause: two explicit Attach installs record");
        Check(applyPendingClauses() == 2 && VotingChildren(object, 0x1e8) == 2 &&
                  clauseLive() == liveStart + 2,
              "clause attach: both bodies land in the embedded +0x1e8 trigger block");
        clearPending();
        const int freesBefore = clauseFrees();
        Check(setDefinitionClause("succession_voting", "testmod", "eldership_rules",
                                  "candidate_trigger", 1, &body, &state) == 1,
              "clause replace: one Replace install records");
        Check(applyPendingClauses() == 1 && VotingChildren(object, 0x1e8) == 1 &&
                  clauseFrees() == freesBefore + 2 && clauseLive() == liveStart + 1,
              "clause replace: the two original children are destroyed and one managed child "
              "installed");
        Check(destroyClauses(object) == 1 && clauseLive() == liveStart,
              "clause: the remaining candidate_trigger child tears down to the starting balance");

        // Refused declaration: its block change is skipped; an explicit block from another mod
        // still applies.
        clearPending();
        resetApplied();
        DeclaredField bogus{};
        bogus.field = "not_a_field";
        Check(declareContent("succession_voting", "testmod", "eldership_rules", 0, 0, &bogus,
                             1) == 1,
              "refused declaration: a bogus field declaration records");
        Check(setVotingBlock("testmod", "eldership_rules", 2, 55, 0, 0, nullptr, nullptr,
                             nullptr, 0) == 1,
              "refused declaration: its block change records");
        applyContent();
        auto* bytes = static_cast<unsigned char*>(object);
        int factor = 0;
        std::memcpy(&factor, bytes + 0x140 + 0x88, sizeof(factor));
        Check(PluginLogged("not applied because its declaration was refused") && factor == 1,
              "refused declaration: the block change is skipped and the shipped factor stays 1");
        clearPending();
        resetApplied();
        Check(setVotingBlock("othermod", "eldership_rules", 2, 77, 0, 0, nullptr, nullptr,
                             nullptr, 0) == 1,
              "explicit block: a block entry with no matching declaration records");
        Check(applyPendingBlocks() == 1, "explicit block: it applies");
        std::memcpy(&factor, bytes + 0x140 + 0x88, sizeof(factor));
        Check(factor == 77, "explicit block: the int factor is written at block+0x88");
        clearPending();
        resetApplied();
    }

    setContentRegistry(nullptr);
    ResetSuccessionVotingStandIn();
    Check(clauseLive() == liveStart, "succession_voting: the clause balance closed");
}

}  // namespace ck2net_test
