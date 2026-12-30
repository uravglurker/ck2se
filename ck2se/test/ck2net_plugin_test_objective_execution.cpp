// The objective and execution_method content kinds: descriptors, fields, the objective category
// fan-out (four category pairs, name prefix, category flag, ordinal save and Order), the
// execution_method nameless A2 vector append, trait lists, int-factor weighted blocks, clauses
// and modify-existing.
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

int TVectorCount(void* object, std::size_t offset) {
    if (object == nullptr) return -1;
    auto* base = static_cast<unsigned char*>(object) + offset;
    unsigned char* begin = nullptr;
    unsigned char* end = nullptr;
    std::memcpy(&begin, base + 0, sizeof(begin));
    std::memcpy(&end, base + 8, sizeof(end));
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    return static_cast<int>((end - begin) / 4);
}

std::int32_t TVectorAt(void* object, std::size_t offset, int index) {
    auto* base = static_cast<unsigned char*>(object) + offset;
    unsigned char* begin = nullptr;
    std::memcpy(&begin, base + 0, sizeof(begin));
    std::int32_t value = 0;
    if (begin == nullptr || index < 0) return 0;
    std::memcpy(&value, begin + static_cast<std::size_t>(index) * 4, 4);
    return value;
}

int ClauseChildren(void* object, std::size_t offset) {
    if (object == nullptr) return -1;
    auto* container = static_cast<unsigned char*>(object) + offset;
    void** begin = nullptr;
    void** end = nullptr;
    std::memcpy(&begin, container + 0x10, sizeof(begin));
    std::memcpy(&end, container + 0x18, sizeof(end));
    return begin != nullptr ? static_cast<int>(end - begin) : 0;
}

struct FieldList {
    ck2net::content::DeclaredField fields[32] = {};
    const char* items[8][4] = {};
    int count = 0;

    void Int(const char* name, long long value) {
        fields[count].field = name;
        fields[count].type = static_cast<std::uint32_t>(ck2net::Ck2NetValueType::Int32);
        fields[count].integer = value;
        ++count;
    }
    void Bool(const char* name, bool value) {
        fields[count].field = name;
        fields[count].type = static_cast<std::uint32_t>(ck2net::Ck2NetValueType::Bool);
        fields[count].integer = value ? 1 : 0;
        ++count;
    }
    void Text(const char* name, const char* value) {
        fields[count].field = name;
        fields[count].type = static_cast<std::uint32_t>(ck2net::Ck2NetValueType::String);
        fields[count].text = value;
        ++count;
    }
    void Float(const char* name, float value) {
        fields[count].field = name;
        fields[count].type = static_cast<std::uint32_t>(ck2net::Ck2NetValueType::Float);
        std::int32_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        fields[count].integer = bits;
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

void RunObjectiveExecutionTests(HMODULE module) {
    std::printf("\n[objective / execution_method]\n");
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
    auto objectiveObject = reinterpret_cast<void* (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_ObjectiveObject"));
    auto executionMethodObject = reinterpret_cast<void* (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_ExecutionMethodObject"));
    auto setDefinitionClause = reinterpret_cast<int (*)(const char*, const char*, const char*,
                                                        const char*, int, void*, void*)>(
        GetProcAddress(module, "Ck2NetTest_SetDefinitionClause"));
    auto applyPendingClauses = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ApplyPendingDefinitionClauses"));
    auto destroyClauseSlot = reinterpret_cast<int (*)(void*, int)>(
        GetProcAddress(module, "Ck2NetTest_DestroyClauseSlot"));
    auto clauseLive = reinterpret_cast<int (*)()>(GetProcAddress(module, "Ck2NetTest_ClauseLive"));
    auto setContentBlock = reinterpret_cast<int (*)(const char*, const char*, const char*,
                                                    const char*, int, void*, void*, const void*,
                                                    int)>(
        GetProcAddress(module, "Ck2NetTest_SetContentWeightedBlock"));
    auto applyPendingBlocks = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ApplyPendingContentWeightedBlocks"));
    Check(declareContent != nullptr && applyContent != nullptr && resetApplied != nullptr &&
              clearPending != nullptr && setContentRegistry != nullptr &&
              setContentRva != nullptr && objectiveObject != nullptr &&
              executionMethodObject != nullptr &&
              setDefinitionClause != nullptr && applyPendingClauses != nullptr &&
              destroyClauseSlot != nullptr && clauseLive != nullptr &&
              setContentBlock != nullptr && applyPendingBlocks != nullptr,
          "the objective and execution_method content seams are exported");
    if (declareContent == nullptr || applyContent == nullptr || resetApplied == nullptr ||
        clearPending == nullptr || setContentRegistry == nullptr || setContentRva == nullptr ||
        objectiveObject == nullptr || executionMethodObject == nullptr ||
        setDefinitionClause == nullptr ||
        applyPendingClauses == nullptr || destroyClauseSlot == nullptr || clauseLive == nullptr ||
        setContentBlock == nullptr || applyPendingBlocks == nullptr)
        return;

    // Descriptor and fields.
    {
        const Ck2NetKindDesc& objective = ck2net::content::objective::kKind;
        Check(objective.size == 0x8a8u && objective.ctor == 7050u && objective.loader == 7075u &&
                  objective.shape == Ck2NetShape::C &&
                  objective.insert.kind == Ck2NetInsert::HashVector &&
                  objective.insert.helper == 4121u && objective.insert.push == 2710u &&
                  objective.registry.rva == 0x176c2b0u && objective.registry.indirect == 1u &&
                  objective.registry.count == 0u && objective.registry.begin == 0x10u &&
                  objective.dirIndex == 0x1du && objective.nameOffset == 0x368u &&
                  objective.idRule == Ck2NetIdRule::NextOrdinal &&
                  objective.idField == 0x398u && objective.idWidth == 4u &&
                  objective.save == Ck2NetSave::Ordinal &&
                  objective.find == Ck2NetFind::NameHash && objective.findId == 4122u &&
                  std::strcmp(objective.family, "objectives") == 0 &&
                  objective.fieldCount == 32u,
              "descriptor: objective is shape C hash+vector behind DAT_14176C2B0 (pair 0), size "
              "0x8a8, ctor 7050, loader 7075, ordinal at +0x398, save ordinal, find 4122, 32 "
              "field rows");
        const Ck2NetFieldDesc* type = FieldNamed(objective, "type");
        const Ck2NetFieldDesc* warning = FieldNamed(objective, "warning_level");
        const Ck2NetFieldDesc* traits = FieldNamed(objective, "potential_traits");
        const Ck2NetFieldDesc* chance = FieldNamed(objective, "chance");
        const Ck2NetFieldDesc* membership = FieldNamed(objective, "membership");
        const Ck2NetFieldDesc* abortClause = FieldNamed(objective, "abort");
        const Ck2NetFieldDesc* targetPotential = FieldNamed(objective, "target_potential");
        const Ck2NetFieldDesc* allow = FieldNamed(objective, "allow");
        const Ck2NetFieldDesc* society = FieldNamed(objective, "society_plot");
        const Ck2NetFieldDesc* effect = FieldNamed(objective, "effect");
        Check(type != nullptr && type->type == Ck2NetValueType::Enum && type->offset == 0x400u &&
                  warning != nullptr && warning->offset == 0x8a4u &&
                  traits != nullptr && traits->type == Ck2NetValueType::TraitList &&
                  traits->offset == 0x408u && (traits->access & kCreateOnly) != 0 &&
                  FieldNamed(objective, "good_traits") != nullptr &&
                  FieldNamed(objective, "bad_traits") != nullptr &&
                  chance != nullptr && chance->type == Ck2NetValueType::WeightedBlock &&
                  chance->offset == 0x450u && membership != nullptr &&
                  membership->type == Ck2NetValueType::WeightedBlock &&
                  membership->offset == 0x4e0u &&
                  abortClause != nullptr &&
                  abortClause->type == Ck2NetValueType::ClauseTriggerPointer &&
                  abortClause->offset == 0x570u && targetPotential != nullptr &&
                  targetPotential->offset == 0x580u && allow != nullptr &&
                  allow->type == Ck2NetValueType::ClauseTrigger && allow->offset == 0x588u &&
                  society != nullptr && society->offset == 0x708u &&
                  effect != nullptr && effect->type == Ck2NetValueType::ClauseEffect &&
                  effect->offset == 0x768u &&
                  FieldNamed(objective, "creation_effect") != nullptr &&
                  FieldNamed(objective, "exclusive") != nullptr &&
                  FieldNamed(objective, "is_job_ambition") != nullptr,
              "fields: objective carries the type enum, warning_level, three create-only trait "
              "lists, two int-factor weighted blocks, three pointer triggers, five inline "
              "triggers and three else effects");
        const Ck2NetKindDesc& method = ck2net::content::execution_method::kKind;
        Check(method.size == 0x168u && method.ctor == 6923u && method.loader == 6933u &&
                  method.shape == Ck2NetShape::A2 && method.nameOffset == 0u &&
                  method.idRule == Ck2NetIdRule::None && method.save == Ck2NetSave::None &&
                  method.find == Ck2NetFind::None &&
                  method.insert.kind == Ck2NetInsert::Vector &&
                  method.insert.push == 2710u && method.registry.rva == 0x13d6bf8u &&
                  method.registry.indirect == 0u && method.registry.begin == 0x10u &&
                  method.dirIndex == 0x37u && method.ctorArgs[0] == '\0' &&
                  std::strcmp(method.family, "execution_methods") == 0 &&
                  method.fieldCount == 4u,
              "descriptor: execution_method is the nameless shape A2 vector at 0x13d6bf8 +0x10 "
              "(no name, no finder, no save), ctor 6923, loader 6933, 4 field rows");
        Check(FieldNamed(method, "death")->type == Ck2NetValueType::TokenId &&
                  FieldNamed(method, "death")->offset == 0x10u &&
                  FieldNamed(method, "trigger")->type == Ck2NetValueType::ClauseTrigger &&
                  FieldNamed(method, "weight_multiplier")->type ==
                      Ck2NetValueType::WeightedBlock &&
                  FieldNamed(method, "extra_effect")->type == Ck2NetValueType::ClauseEffect,
              "fields: execution_method carries death token, trigger, int-factor weight block and "
              "extra_effect");
    }

    // Objective create in each category: name prefix picks the pair, flag and per-pair ordinal.
    {
        ResetObjectiveStandIn();
        ResetTraitStandIn();
        void* brave = SeedTraitStandIn("brave", 1);
        void* genius = SeedTraitStandIn("genius", 2);
        setContentRegistry(ObjectiveStandInSlot());
        setContentRva(0x1667540u, TraitStandInSlot());
        clearPending();
        resetApplied();
        const char* traitItems[2] = {"brave", "genius"};
        FieldList fields;
        fields.Int("type", 6);
        fields.Int("warning_level", 700);
        fields.Text("modifier_name", "PROBE_OBJ");
        fields.Text("diplomacy_icon", "GFX_probe");
        fields.Bool("intrigue_plot", true);
        fields.Bool("exclusive", true);
        fields.Bool("can_cancel", false);
        fields.Bool("is_job_ambition", true);
        fields.List("potential_traits", traitItems, 2);
        fields.Float("martial", 2.0f);
        Check(declareContent("objective", "testmod", "obj_probe_ambition", 1, 1, fields.fields,
                             fields.count) == 1,
              "objective create: the ambition declaration records");
        applyContent();
        void* object = objectiveObject("obj_probe_ambition");
        Check(object != nullptr && ObjectiveStandInCount(0x00) == 2 &&
                  ObjectiveStandInAt(0x00, 1) == object && ObjectiveStandInCount(0x28) == 1,
              "objective create: an unprefixed/obj_ name appends to the Ambition pair (+0x00) "
              "and not the Plot pair");
        if (object != nullptr) {
            Check(TWord(object, 0x398) == 1 && TByte(object, 0x88b) == 1 &&
                      TByte(object, 0x888) == 0 && TByte(object, 0x889) == 0 &&
                      TByte(object, 0x88a) == 0,
                  "objective create: the Ambition flag +0x88b is set and the per-pair ordinal at "
                  "+0x398 is the vector index (1 after the sentinel)");
            Check(TString(object, 0x368) == "obj_probe_ambition" &&
                      TWord(object, 0x400) == 6 && TWord(object, 0x8a4) == 700 &&
                      TString(object, 0x3a0) == "PROBE_OBJ" &&
                      TString(object, 0x3e0) == "GFX_probe" &&
                      TByte(object, 0x88c) == 1 && TByte(object, 0x892) == 1 &&
                      TByte(object, 0x89c) == 0 && TByte(object, 0x8a0) == 1 &&
                      TVectorCount(object, 0x408) == 2 &&
                      TVectorAt(object, 0x408, 0) == 1 && TVectorAt(object, 0x408, 1) == 2 &&
                      TWord(object, 0x28 + 85 * 4) == 2000 && TByte(object, 0x391) == 0,
                  "objective create: type, warning_level, strings, bools, the trait-id vector "
                  "(brave=1, genius=2) and the +0x420-block martial slot land at their offsets");
        }
        clearPending();
        resetApplied();

        ResetObjectiveStandIn();
        setContentRegistry(ObjectiveStandInSlot());
        setContentRva(0x1667540u, TraitStandInSlot());
        FieldList plain;
        plain.Int("type", 0);
        Check(declareContent("objective", "testmod", "plot_probe_a", 1, 1, plain.fields,
                             plain.count) == 1 &&
                  declareContent("objective", "testmod", "plot_probe_b", 2, 1, plain.fields,
                                 plain.count) == 1 &&
                  declareContent("objective", "testmod", "faction_probe", 3, 1, plain.fields,
                                 plain.count) == 1 &&
                  declareContent("objective", "testmod", "focus_probe", 4, 1, plain.fields,
                                 plain.count) == 1,
              "objective categories: four declarations record");
        applyContent();
        void* plotA = objectiveObject("plot_probe_a");
        void* plotB = objectiveObject("plot_probe_b");
        void* faction = objectiveObject("faction_probe");
        void* focus = objectiveObject("focus_probe");
        Check(plotA != nullptr && plotB != nullptr && faction != nullptr && focus != nullptr &&
                  ObjectiveStandInCount(0x28) == 3 && ObjectiveStandInCount(0x50) == 2 &&
                  ObjectiveStandInCount(0x78) == 2 && ObjectiveStandInCount(0x00) == 1,
              "objective categories: plot/faction/focus names append to their own pairs only");
        if (plotA != nullptr && plotB != nullptr && faction != nullptr && focus != nullptr) {
            Check(TWord(plotA, 0x398) == 1 && TWord(plotB, 0x398) == 2 &&
                      TByte(plotA, 0x888) == 1 &&
                      TWord(faction, 0x398) == 1 && TByte(faction, 0x889) == 1 &&
                      TWord(focus, 0x398) == 1 && TByte(focus, 0x88a) == 1,
                  "objective categories: each pair has its own ordinal index and category flag "
                  "(plot +0x888, faction +0x889, focus +0x88a)");
        }
        clearPending();
        resetApplied();
    }

    // Order is required for the ordinal-saved kind, including a modify-existing declaration.
    {
        ResetObjectiveStandIn();
        setContentRegistry(ObjectiveStandInSlot());
        setContentRva(0x1667540u, TraitStandInSlot());
        clearPending();
        resetApplied();
        FieldList fields;
        fields.Int("type", 0);
        Check(declareContent("objective", "testmod", "plot_no_order", 0, 0, fields.fields,
                             fields.count) == 1,
              "order: a declaration without Order records");
        applyContent();
        Check(PluginLogged("order is required for a kind saved by ordinal") &&
                  objectiveObject("plot_no_order") == nullptr,
              "order: an objective declaration without Order is refused (save is ordinal)");
        clearPending();
        resetApplied();
    }

    // Objective modify existing: safe fields write in place, create-only traits refuse.
    {
        ResetObjectiveStandIn();
        setContentRegistry(ObjectiveStandInSlot());
        setContentRva(0x1667540u, TraitStandInSlot());
        clearPending();
        resetApplied();
        void* existing = SeedObjectiveStandIn("plot_shipped", 0x28);
        FieldList modify;
        modify.Int("type", 3);
        modify.Bool("can_cancel", false);
        Check(declareContent("objective", "testmod", "plot_shipped", 1, 1, modify.fields,
                             modify.count) == 1,
              "modify objective: the declaration records");
        applyContent();
        Check(objectiveObject("plot_shipped") == existing &&
                  ObjectiveStandInCount(0x28) == 2 && TWord(existing, 0x400) == 3 &&
                  TByte(existing, 0x89c) == 0 && TString(existing, 0x368) == "plot_shipped" &&
                  PluginLogged("written into the object the registry already answers"),
              "modify objective: a shipped plot objective is found by its category-prefix pair "
              "and type/can_cancel write in place without a new insert");
        clearPending();
        resetApplied();

        ResetObjectiveStandIn();
        setContentRegistry(ObjectiveStandInSlot());
        setContentRva(0x1667540u, TraitStandInSlot());
        void* seeded = SeedObjectiveStandIn("plot_shipped", 0x28);
        const char* traitItems[1] = {"brave"};
        FieldList createOnly;
        createOnly.List("potential_traits", traitItems, 1);
        Check(declareContent("objective", "testmod", "plot_shipped", 1, 1,
                             createOnly.fields, createOnly.count) == 1,
              "create-only objective: the traits declaration records");
        applyContent();
        Check(seeded != nullptr &&
                  PluginLogged("field 'potential_traits' cannot change on an existing definition "
                               "(create-only)"),
              "create-only objective: trait lists on an existing objective are refused one line");
        clearPending();
        resetApplied();
    }

    // Objective clauses through the seam, and the two int-factor weighted blocks.
    {
        ResetObjectiveStandIn();
        setContentRegistry(ObjectiveStandInSlot());
        setContentRva(0x1667540u, TraitStandInSlot());
        clearPending();
        resetApplied();
        void* object = SeedObjectiveStandIn("allow_probe", 0x00);
        int body = 1;
        int state = 2;
        int liveBefore = clauseLive();
        Check(setDefinitionClause("objective", "testmod", "allow_probe", "allow", 0, &body,
                                  &state) == 1 &&
                  setDefinitionClause("objective", "testmod", "allow_probe", "effect", 0, &body,
                                      &state) == 1,
              "clauses: objective allow trigger and effect records through the seam");
        applyPendingClauses();
        if (object != nullptr) {
            Check(ClauseChildren(object, 0x588) == 1 && ClauseChildren(object, 0x768) == 1 &&
                      clauseLive() == liveBefore + 2,
                  "clauses: allow lands in the +0x588 block and effect in the +0x768 block, one "
                  "managed child each");
            Check(destroyClauseSlot(object, 0x588) == 1 &&
                      destroyClauseSlot(object, 0x768) == 1 && clauseLive() == liveBefore,
                  "clauses: the two objective clauses tear down cleanly");
        }
        clearPending();
        resetApplied();

        ResetObjectiveStandIn();
        setContentRegistry(ObjectiveStandInSlot());
        setContentRva(0x1667540u, TraitStandInSlot());
        FieldList plain;
        plain.Int("type", 0);
        Check(declareContent("objective", "testmod", "chance_probe", 1, 1, plain.fields,
                             plain.count) == 1 &&
                  setContentBlock("objective", "testmod", "chance_probe", "chance", 3,
                                  nullptr, nullptr, nullptr, 0) == 1,
              "weighted block: the objective declaration and chance block record");
        applyContent();
        void* weighted = objectiveObject("chance_probe");
        Check(weighted != nullptr && TWord(weighted, 0x4d8) == 3,
              "weighted block: the int factor 3 lands at chance block+0x88 = +0x4d8");
        clearPending();
        resetApplied();
    }

    // execution_method: nameless A2 append, fields, clause, weighted block, append-only.
    {
        ResetExecutionMethodStandIn();
        ResetObjectiveStandIn();
        setContentRegistry(ExecutionMethodStandInRegistry());
        clearPending();
        resetApplied();
        FieldList fields;
        fields.Text("death", "death_execution_crushing");
        int body = 5;
        int state = 6;
        Check(declareContent("execution_method", "testmod", "probe_method_a", 0, 0, fields.fields,
                             fields.count) == 1 &&
                  setDefinitionClause("execution_method", "testmod", "probe_method_a", "trigger",
                                      0, &body, &state) == 1 &&
                  setDefinitionClause("execution_method", "testmod", "probe_method_a",
                                      "extra_effect", 0, &body, &state) == 1 &&
                  setContentBlock("execution_method", "testmod", "probe_method_a",
                                  "weight_multiplier", 4, nullptr, nullptr, nullptr,
                                  0) == 1,
              "execution_method create: the declaration, both clauses and weight block record");
        int liveBefore = clauseLive();
        applyContent();
        void* method = ExecutionMethodStandInAt(0);
        Check(method != nullptr && ExecutionMethodStandInCount() == 1 &&
                  g_executionMethodCtorCalls == 1,
              "execution_method create: the nameless object is appended to the +0x10 vector once");
        if (method != nullptr) {
            Check(TWord(method, 0x10) != 0x2e5a && TWord(method, 0x10) != 0 &&
                      TWord(method, 0x100) == 4 &&
                      ClauseChildren(method, 0x18) == 1 &&
                      ClauseChildren(method, 0x108) == 1,
                  "execution_method create: the interned death token, int weight factor 4 at "
                  "+0x100 and both managed clauses land at their offsets");
            Check(destroyClauseSlot(method, 0x18) == 1 &&
                      destroyClauseSlot(method, 0x108) == 1 &&
                      clauseLive() == liveBefore,
                  "execution_method create: the two managed clauses tear down cleanly");
        }
        clearPending();
        resetApplied();

        ResetExecutionMethodStandIn();
        setContentRegistry(ExecutionMethodStandInRegistry());
        clearPending();
        resetApplied();
        void* shipped = SeedExecutionMethodStandIn();
        FieldList second;
        second.Text("death", "death_execution_hanging");
        FieldList sameName;
        sameName.Text("death", "death_execution_hanging");
        Check(declareContent("execution_method", "testmod", "probe_method_b", 0, 0,
                             second.fields, second.count) == 1,
              "execution_method append: a second declaration records");
        applyContent();
        Check(shipped != nullptr && ExecutionMethodStandInCount() == 2 &&
                  ExecutionMethodStandInAt(0) == shipped &&
                  ExecutionMethodStandInAt(1) != shipped,
              "execution_method append: a declaration always appends a new vector entry (no "
              "modify-existing by name)");
        clearPending();
        resetApplied();

        ResetExecutionMethodStandIn();
        setContentRegistry(ExecutionMethodStandInRegistry());
        clearPending();
        resetApplied();
        FieldList bogus;
        bogus.Int("martial", 1);
        Check(declareContent("execution_method", "testmod", "probe_bad_field", 0, 0,
                             bogus.fields, bogus.count) == 1,
              "execution_method unknown field: the declaration records");
        applyContent();
        Check(PluginLogged("field 'martial' is not in the descriptor") &&
                  ExecutionMethodStandInCount() == 0,
              "execution_method unknown field: a modifier key is not carried (no modifier block) "
              "and the declaration is refused");
        clearPending();
        resetApplied();
    }

    // Missing trait: the trait-list writer refuses the declaration.
    {
        ResetObjectiveStandIn();
        ResetTraitStandIn();
        setContentRegistry(ObjectiveStandInSlot());
        setContentRva(0x1667540u, TraitStandInSlot());
        clearPending();
        resetApplied();
        const char* traitItems[1] = {"no_such_trait"};
        FieldList fields;
        fields.Int("type", 0);
        fields.List("potential_traits", traitItems, 1);
        Check(declareContent("objective", "testmod", "plot_missing_trait", 1, 1, fields.fields,
                             fields.count) == 1,
              "missing trait: the declaration records");
        applyContent();
        Check(objectiveObject("plot_missing_trait") == nullptr &&
                  ObjectiveStandInCount(0x28) == 1 &&
                  PluginLogged("trait 'no_such_trait' does not resolve"),
              "missing trait: an unresolved trait name refuses the objective declaration and "
              "nothing is appended");
        clearPending();
        resetApplied();
    }

    // A refused declaration leaves its pending clause and weighted block unapplied.
    {
        ResetObjectiveStandIn();
        setContentRegistry(ObjectiveStandInSlot());
        setContentRva(0x1667540u, TraitStandInSlot());
        clearPending();
        resetApplied();
        void* seeded = SeedObjectiveStandIn("plot_refused_gate", 0x28);
        FieldList plain;
        plain.Int("type", 0);
        int body = 11;
        int state = 12;
        Check(declareContent("objective", "testmod", "plot_refused_gate", 0, 0, plain.fields,
                             plain.count) == 1 &&
                  setDefinitionClause("objective", "testmod", "plot_refused_gate", "allow", 0,
                                      &body, &state) == 1 &&
                  setContentBlock("objective", "testmod", "plot_refused_gate", "chance", 5,
                                  nullptr, nullptr, nullptr, 0) == 1,
              "refused declaration gate: the no-Order declaration, clause and block record");
        applyContent();
        Check(seeded != nullptr && ClauseChildren(seeded, 0x588) == 0 &&
                  TWord(seeded, 0x4d8) == 1 &&
                  PluginLogged("clause 'allow' not applied because its declaration was refused"),
              "refused declaration gate: a pending clause and weighted block do not install on "
              "the existing object when the declaration is refused");
        clearPending();
        resetApplied();
    }

    // A reused execution_method declaration name after ResetContentApplied resolves to the
    // new object (the declaration-key map is cleared on reset).
    {
        ResetExecutionMethodStandIn();
        setContentRegistry(ExecutionMethodStandInRegistry());
        clearPending();
        resetApplied();
        FieldList first;
        first.Text("death", "death_execution_crushing");
        Check(declareContent("execution_method", "testmod", "reused_method", 0, 0, first.fields,
                             first.count) == 1,
              "reused method: the first declaration records");
        applyContent();
        void* firstObject = ExecutionMethodStandInAt(0);
        Check(firstObject != nullptr && executionMethodObject("reused_method") == firstObject,
              "reused method: the first object resolves under the declaration key");
        clearPending();
        resetApplied();
        ResetExecutionMethodStandIn();
        setContentRegistry(ExecutionMethodStandInRegistry());
        FieldList second;
        second.Text("death", "death_execution_hanging");
        Check(declareContent("execution_method", "testmod", "reused_method", 0, 0, second.fields,
                             second.count) == 1,
              "reused method: the second declaration records after reset");
        applyContent();
        void* secondObject = ExecutionMethodStandInAt(0);
        Check(secondObject != nullptr && ExecutionMethodStandInCount() == 1 &&
                  executionMethodObject("reused_method") == secondObject,
              "reused method: after ResetContentApplied the reused declaration key resolves to "
              "the new object, not a stale map entry");
        clearPending();
        resetApplied();
    }

    setContentRegistry(nullptr);
    ResetObjectiveStandIn();
    ResetExecutionMethodStandIn();
}

}  // namespace ck2net_test
