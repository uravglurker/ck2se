// The job_action content kind: descriptor/fields, the embedded modifier block at +0x188, the
// two embedded trigger clauses, the finaliser event resolution, modify-existing safe/create-only
// rules and the requires ordering through the manifest family.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

namespace {

const ck2net::Ck2NetFieldDesc* JobActionField(const ck2net::Ck2NetKindDesc& kind,
                                              const char* script) {
    for (std::uint32_t index = 0; index < kind.fieldCount; ++index) {
        if (std::strcmp(kind.fields[index].script, script) == 0) return &kind.fields[index];
    }
    return nullptr;
}

int JobActionChildren(void* object, std::size_t offset) {
    if (object == nullptr) return -1;
    auto* container = static_cast<unsigned char*>(object) + offset;
    auto** begin = *reinterpret_cast<void***>(container + 0x10);
    auto** end = *reinterpret_cast<void***>(container + 0x18);
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    return static_cast<int>(end - begin);
}

std::int32_t ReadSlot(void* object, std::size_t blockOffset, std::size_t slot) {
    std::int32_t value = 0;
    std::memcpy(&value,
                static_cast<unsigned char*>(object) + blockOffset + 0x28 + slot * 4,
                sizeof(value));
    return value;
}

void WriteSlot(void* object, std::size_t blockOffset, std::size_t slot, std::int32_t value) {
    std::memcpy(static_cast<unsigned char*>(object) + blockOffset + 0x28 + slot * 4, &value,
                sizeof(value));
}

struct FieldBuilder {
    ck2net::content::DeclaredField fields[12] = {};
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

void RunJobActionTests(HMODULE module) {
    std::printf("\n[job action: content kind, embedded modifier block, clauses, modify-existing]\n");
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
    auto setContentKinds = reinterpret_cast<int (*)(const Ck2NetKindDesc* const*, int)>(
        GetProcAddress(module, "Ck2NetTest_SetContentKinds"));
    auto jobActionObject = reinterpret_cast<void* (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_JobActionObject"));
    auto buildingObject = reinterpret_cast<void* (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_BuildingObject"));
    auto setDefinitionClause = reinterpret_cast<int (*)(const char*, const char*, const char*,
                                                        const char*, int, void*, void*)>(
        GetProcAddress(module, "Ck2NetTest_SetDefinitionClause"));
    auto applyPendingClauses = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ApplyPendingDefinitionClauses"));
    auto clauseLive = reinterpret_cast<int (*)()>(GetProcAddress(module, "Ck2NetTest_ClauseLive"));
    auto destroyClauseSlot = reinterpret_cast<int (*)(void*, int)>(
        GetProcAddress(module, "Ck2NetTest_DestroyClauseSlot"));
    Check(declareContent != nullptr && applyContent != nullptr && resetApplied != nullptr &&
              clearPending != nullptr && setContentRegistry != nullptr &&
              setContentKinds != nullptr && jobActionObject != nullptr &&
              buildingObject != nullptr && setDefinitionClause != nullptr &&
              applyPendingClauses != nullptr && clauseLive != nullptr &&
              destroyClauseSlot != nullptr,
          "the job_action content seams are exported");
    if (declareContent == nullptr || applyContent == nullptr || resetApplied == nullptr ||
        clearPending == nullptr || setContentRegistry == nullptr || setContentKinds == nullptr ||
        jobActionObject == nullptr || buildingObject == nullptr ||
        setDefinitionClause == nullptr || applyPendingClauses == nullptr ||
        clauseLive == nullptr || destroyClauseSlot == nullptr)
        return;
    clearPending();

    // Descriptor and fields: shape A1, hash+vector, name hash find, object finaliser, the family
    // used by job_title's requires, the embedded block and the seven descriptor rows.
    {
        const Ck2NetKindDesc& kind = job_action::kKind;
        Check(kind.size == 0x5c0u && kind.ctor == 6536u && kind.finaliser == 6543u &&
                  kind.registry.rva == 0x1665dd8u && kind.registry.indirect == 1u &&
                  kind.registry.add == 0u && kind.registry.count == 0u &&
                  kind.nameOffset == 0x10u && kind.shape == Ck2NetShape::A1 &&
                  kind.insert.kind == Ck2NetInsert::HashVector &&
                  kind.insert.helper == 4373u && kind.insert.push == 2710u &&
                  kind.finaliserScope == Ck2NetScope::Object &&
                  kind.save == Ck2NetSave::Name && kind.find == Ck2NetFind::NameHash &&
                  kind.findId == 4374u && std::strcmp(kind.family, "job_actions") == 0 &&
                  kind.requiresKinds[0] == '\0',
              "descriptor: job_action is A1 hash+vector into the registry at 0x1665dd8, size 0x5c0, "
              "ctor 6536, finder 4374, object finaliser 6543, family job_actions");
        Check(kind.fieldCount == 7u, "fields: job_action carries all 7 descriptor rows");
        const Ck2NetFieldDesc* attribute = JobActionField(kind, "attribute");
        const Ck2NetFieldDesc* cap = JobActionField(kind, "attribute_cap");
        const Ck2NetFieldDesc* events = JobActionField(kind, "events");
        const Ck2NetFieldDesc* liege = JobActionField(kind, "liege_modifier");
        const Ck2NetFieldDesc* offmap = JobActionField(kind, "offmap");
        const Ck2NetFieldDesc* trigger = JobActionField(kind, "trigger");
        const Ck2NetFieldDesc* potential = JobActionField(kind, "potential");
        Check(attribute != nullptr && attribute->offset == 0x170 && attribute->width == 4 &&
                  attribute->type == Ck2NetValueType::Enum &&
                  std::strcmp(attribute->defaultValue, "2") == 0 &&
                  cap != nullptr && cap->offset == 0x174 && cap->width == 4 &&
                  cap->type == Ck2NetValueType::Int32 &&
                  std::strcmp(cap->defaultValue, "2147483647") == 0 &&
                  offmap != nullptr && offmap->offset == 0x180 && offmap->width == 1 &&
                  offmap->type == Ck2NetValueType::Bool,
              "fields: attribute/attribute_cap/offmap sit at their offsets with ctor defaults");
        Check(events != nullptr && events->offset == 0x78 && events->width == 0x18 &&
                  events->type == Ck2NetValueType::StringList &&
                  std::strcmp(events->write, "engine-string-list") == 0 &&
                  (events->access & kCreateOnly) != 0 &&
                  liege != nullptr && liege->offset == 0x178 && liege->width == 8 &&
                  liege->type == Ck2NetValueType::EventModifierName &&
                  std::strcmp(liege->write, "event-modifier-name") == 0 &&
                  (liege->access & kCreateOnly) != 0,
              "fields: events and liege_modifier carry their writers and create-only access");
        Check(trigger != nullptr && trigger->offset == 0xb0 && trigger->width == 0 &&
                  trigger->type == Ck2NetValueType::ClauseTrigger &&
                  std::strcmp(trigger->write, "clause-into-compound") == 0 &&
                  potential != nullptr && potential->offset == 0x110 && potential->width == 0 &&
                  potential->type == Ck2NetValueType::ClauseTrigger &&
                  std::strcmp(potential->write, "clause-into-compound") == 0,
              "fields: the two embedded trigger clauses are clause rows");
        const KindAudit audit = AuditKind(kind);
        Check(!audit.failed && audit.fieldCount == 7 && audit.checked == 6 &&
                  audit.unverifiable == 1,
              "self-check: the job_action layout audit passes, with liege_modifier unverifiable "
              "as a pointer field");
        const ShapeInfo liegeShape = ClassifyField(*liege);
        Check(liegeShape.shape == CheckShape::Unverifiable &&
                  std::string(liegeShape.reason).find("pointer") != std::string::npos,
              "self-check: event-modifier-name is an unverifiable pointer field, not a scalar");
    }

    // Create: fields, embedded modifier block at +0x188, two clauses, finaliser event resolution
    // and the hash/vector insert beside the shipped sentinel.
    {
        ResetJobActionStandIn();
        setContentRegistry(JobActionStandInSlot());
        clearPending();
        resetApplied();

        void* sentinel = SeedJobActionStandIn("NO_TITLE");
        void* shipped = SeedJobActionStandIn("action_improve_relations");
        void* fixtureManager = ck2net_test::ModifierFixtureManager();
        auto fixtureFind =
            reinterpret_cast<void* (*)(void*, const void*)>(ck2net_test::ModifierFixtureFind());
        std::string liegeName("student_of_strategy");
        void* expectedLiege = fixtureFind(fixtureManager, &liegeName);

        FieldBuilder fields;
        fields.Int("attribute", 1, Ck2NetValueType::Enum);
        fields.Int("attribute_cap", 1234);
        fields.Bool("offmap", true);
        fields.String("liege_modifier", "student_of_strategy");
        const char* eventItems[2] = {"910.17200", "MNM.70022"};
        fields.List("events", eventItems, 2);
        fields.Float("martial", 1.5f);
        int state = 1;
        int triggerBody = 2;
        int potentialBody = 3;
        Check(declareContent("job_action", "testmod", "probe_action", 0, 0, fields.fields,
                             fields.count) == 1 &&
                  setDefinitionClause("job_action", "testmod", "probe_action", "trigger", 0,
                                      &triggerBody, &state) == 1 &&
                  setDefinitionClause("job_action", "testmod", "probe_action", "potential", 0,
                                      &potentialBody, &state) == 1,
              "create: the declaration and its two clause installs record");
        Check(setDefinitionClause("job_action", "testmod", "probe_action", "trigger", 0,
                                  &triggerBody, &state) == 0 &&
                  PluginLogged("field 'trigger' is already declared by this build"),
              "create: a duplicate explicit clause install is refused");
        applyContent();
        void* object = jobActionObject("probe_action");
        Check(object != nullptr && FindJobActionStandIn("probe_action") == object,
              "create: the new action is in the name hash");
        Check(JobActionStandInVectorCount() == 3 &&
                  JobActionStandInVectorAt(0) == sentinel &&
                  JobActionStandInVectorAt(2) == object &&
                  FindJobActionStandIn("NO_TITLE") == sentinel &&
                  FindJobActionStandIn("action_improve_relations") == shipped,
              "create: append pushes the new object at the vector tail and leaves the sentinel "
              "and shipped action in place");
        if (object != nullptr) {
            auto* bytes = static_cast<unsigned char*>(object);
            std::int32_t attribute = 0, cap = 0, resolvedCount = 0;
            std::memcpy(&attribute, bytes + 0x170, sizeof(attribute));
            std::memcpy(&cap, bytes + 0x174, sizeof(cap));
            std::memcpy(&resolvedCount, bytes + 0xa8, sizeof(resolvedCount));
            void* liege = nullptr;
            std::memcpy(&liege, bytes + 0x178, sizeof(liege));
            Check(attribute == 1 && cap == 1234 && bytes[0x180] == 1,
                  "create: attribute, attribute_cap and offmap land at their offsets");
            Check(expectedLiege != nullptr && liege == expectedLiege,
                  "create: liege_modifier resolved the event_modifier name to the definition pointer");
            Check(g_jobActionFinaliseCalls == 1 && g_jobActionFinaliseEvents.size() == 2 &&
                      g_jobActionFinaliseEvents[0] == "910.17200" &&
                      g_jobActionFinaliseEvents[1] == "MNM.70022" &&
                      resolvedCount == 2,
                  "create: the finaliser resolved both event names, cleared +0x78 and wrote count 2");
            void* eventBegin = nullptr;
            void* eventEnd = nullptr;
            std::memcpy(&eventBegin, bytes + 0x78, sizeof(eventBegin));
            std::memcpy(&eventEnd, bytes + 0x80, sizeof(eventEnd));
            void* resolvedBegin = nullptr;
            std::memcpy(&resolvedBegin, bytes + 0x90, sizeof(resolvedBegin));
            Check(eventBegin == nullptr && eventEnd == nullptr && resolvedBegin != nullptr,
                  "create: the events string list is cleared and the resolved pointer vector filled");
            Check(ReadSlot(object, 0x188, 85) == 1500 && bytes[0x519] == 0 &&
                      ReadSlot(object, 0x0, 85) != 1500,
                  "create: martial lands at block+0x28+85*4 under the +0x188 block and clears the "
                  "has-value byte at +0x519");
            Check(PluginLogged("job_action 'probe_action' (mod 'testmod'): martial written into "
                               "the embedded modifier block"),
                  "create: the block writer logs the job_action slot");
            Check(JobActionChildren(object, 0xb0) == 1 &&
                      JobActionChildren(object, 0x110) == 1 && clauseLive() == 2,
                  "create: the trigger and potential clauses attached into their embedded blocks");
            Check(destroyClauseSlot(object, 0xb0) == 1 &&
                      destroyClauseSlot(object, 0x110) == 1 && clauseLive() == 0,
                  "create: both attached clauses tear down to zero live");
        }
        clearPending();
        resetApplied();
        setContentRegistry(nullptr);
        ResetJobActionStandIn();
    }

    // Modify-existing: safe scalar and modifier-block writes onto the shipped object, a replaced
    // clause, and the create-only refusals for events and liege_modifier.
    {
        ResetJobActionStandIn();
        setContentRegistry(JobActionStandInSlot());
        clearPending();
        resetApplied();
        void* shipped = SeedJobActionStandIn("action_improve_relations");
        const int savedCtorCalls = g_jobActionCtorCalls;
        const int savedVectorCount = JobActionStandInVectorCount();
        if (shipped != nullptr) {
            WriteSlot(shipped, 0x188, 42, 4242);
            WriteSlot(shipped, 0x188, 85, 0);
            static_cast<unsigned char*>(shipped)[0x519] = 1;
        }

        FieldBuilder fields;
        fields.Int("attribute", 2, Ck2NetValueType::Enum);
        fields.Int("attribute_cap", 4321);
        fields.Bool("offmap", true);
        fields.Float("martial", 0.5f);
        int state = 1;
        int triggerBody = 2;
        Check(shipped != nullptr &&
                  declareContent("job_action", "testmod", "action_improve_relations", 0, 0,
                                 fields.fields, fields.count) == 1 &&
                  setDefinitionClause("job_action", "testmod", "action_improve_relations",
                                      "trigger", 1, &triggerBody, &state) == 1,
              "modify: the shipped action declaration and replaced trigger record");
        applyContent();
        Check(FindJobActionStandIn("action_improve_relations") == shipped &&
                  g_jobActionCtorCalls == savedCtorCalls &&
                  JobActionStandInVectorCount() == savedVectorCount,
              "modify: the shipped object is written, nothing constructed or inserted");
        if (shipped != nullptr) {
            auto* bytes = static_cast<unsigned char*>(shipped);
            std::int32_t attribute = 0, cap = 0;
            std::memcpy(&attribute, bytes + 0x170, sizeof(attribute));
            std::memcpy(&cap, bytes + 0x174, sizeof(cap));
            Check(attribute == 2 && cap == 4321 && bytes[0x180] == 1,
                  "modify: attribute, attribute_cap and offmap written onto the shipped object");
            Check(ReadSlot(shipped, 0x188, 85) == 500 &&
                      ReadSlot(shipped, 0x188, 42) == 4242 && bytes[0x519] == 0,
                  "modify: the embedded block slot at +0x188 is written, unsupplied slot kept and "
                  "has-value byte cleared");
            Check(PluginLogged("written into the object the registry already answers"),
                  "modify: the write-into is one line");
            Check(JobActionChildren(shipped, 0xb0) == 1 && clauseLive() == 1,
                  "modify: the replaced trigger installed one managed child on the existing block");
            Check(destroyClauseSlot(shipped, 0xb0) == 1 && clauseLive() == 0,
                  "modify: the replaced clause tears down leaving no live clause");
        }
        Check(g_jobActionFinaliseCalls == 0,
              "modify: the shipped object is not re-finalised");

        // A create-only field on an existing object is refused; the token stays unchanged.
        for (const char* refused : {"events", "liege_modifier"}) {
            clearPending();
            resetApplied();
            DeclaredField value{};
            value.field = refused;
            if (std::strcmp(refused, "events") == 0) {
                const char* items[1] = {"910.17200"};
                value.type = static_cast<std::uint32_t>(Ck2NetValueType::StringList);
                value.items = items;
                value.itemCount = 1;
            } else {
                value.type = static_cast<std::uint32_t>(Ck2NetValueType::String);
                value.text = "student_of_strategy";
            }
            Check(declareContent("job_action", "testmod", "action_improve_relations", 0, 0,
                                 &value, 1) == 1,
                  "modify: a create-only field declaration records");
            applyContent();
            char expected[256] = {};
            std::snprintf(expected, sizeof(expected),
                          "mod 'testmod' kind 'job_action' declaration 'action_improve_relations' "
                          "refused: field '%s' cannot change on an existing definition (create-only)",
                          refused);
            Check(PluginLogged(expected),
                  "modify: the create-only refusal is one line naming mod, kind, name and field");
        }

        // display_on_map is refused at Configure/decare with its reason.
        clearPending();
        resetApplied();
        DeclaredField display{};
        display.field = "display_on_map";
        display.type = static_cast<std::uint32_t>(Ck2NetValueType::StringList);
        const char* mapItems[1] = {"probe_map_item"};
        display.items = mapItems;
        display.itemCount = 1;
        Check(declareContent("job_action", "testmod", "probe_new_action", 0, 0, &display, 1) == 0 &&
                  PluginLogged("field 'display_on_map' is a list of 0xb8-byte items") &&
                  PluginLogged("0x140334360"),
              "refusal: display_on_map is refused with one line naming the missing item parser");
        clearPending();
        resetApplied();
        setContentRegistry(nullptr);
        ResetJobActionStandIn();
    }

    // requires ordering: the manifest family job_actions resolves to the job_action descriptor,
    // so a dependent kind applies after it, and a refused job_action refuses the dependent.
    {
        unsigned char savedBuildingRegistry[0x28] = {};
        std::memcpy(savedBuildingRegistry, g_buildingRegistry, sizeof(savedBuildingRegistry));
        const int savedDecisionCount = g_decisionMapCount;
        void* savedDecisionItems[16] = {};
        std::memcpy(savedDecisionItems, g_decisionMapItems, sizeof(savedDecisionItems));
        auto SaveBuilding = [&]() {
            g_buildingNames.clear();
            g_lastBuildingObject = nullptr;
            g_buildingConstructs = 0;
            g_buildingPrepares = 0;
            g_buildingFinalises = 0;
        };
        SaveBuilding();
        clearPending();
        resetApplied();
        setContentRegistry(BuildingRegistrySlot());
        const Ck2NetFieldDesc* capField = nullptr;
        for (std::uint32_t index = 0; index < job_action::kFieldCount; ++index) {
            if (std::strcmp(job_action::kFields[index].script, "attribute_cap") == 0)
                capField = &job_action::kFields[index];
        }
        Ck2NetKindDesc jobActionKind = building::kKind;
        jobActionKind.kind = "job_action";
        jobActionKind.family = "job_actions";
        jobActionKind.requiresKinds = "";
        jobActionKind.ctorArgs = "$name,$ordinal";
        jobActionKind.save = Ck2NetSave::Name;
        jobActionKind.idRule = Ck2NetIdRule::None;
        jobActionKind.idField = 0;
        jobActionKind.idScan = Ck2NetIdScan::None;
        jobActionKind.finaliser = 0;
        jobActionKind.finaliserScope = Ck2NetScope::None;
        jobActionKind.fields = capField;
        jobActionKind.fieldCount = capField != nullptr ? 1u : 0u;
        jobActionKind.insert.kind = Ck2NetInsert::Vector;
        jobActionKind.insert.helper = 0;
        Ck2NetKindDesc dependentKind = jobActionKind;
        dependentKind.kind = "aaa_dependent";
        dependentKind.family = "aaa_dependents";
        dependentKind.requiresKinds = "job_actions";
        const Ck2NetKindDesc* kinds[2] = {&dependentKind, &jobActionKind};
        DeclaredField buildField{};
        buildField.field = "attribute_cap";
        buildField.type = static_cast<std::uint32_t>(Ck2NetValueType::Int32);
        buildField.integer = 77;
        Check(capField != nullptr && setContentKinds(kinds, 2) == 2 &&
                  declareContent("aaa_dependent", "testmod", "dep_action", 0, 0, &buildField, 1) ==
                      1 &&
                  declareContent("job_action", "testmod", "required_action", 0, 0, &buildField,
                                 1) == 1,
              "requires: the dependent and the required declarations record");
        applyContent();
        Check(g_buildingConstructs == 2 && PluginLogged("content append: 2 kind(s)"),
              "requires: job_actions resolves to the job_action family and applies before the "
              "dependent kind (both constructed)");

        SaveBuilding();
        clearPending();
        resetApplied();
        DeclaredField bogus{};
        bogus.field = "offmap";
        bogus.type = static_cast<std::uint32_t>(Ck2NetValueType::Bool);
        bogus.integer = 1;
        Check(setContentKinds(kinds, 2) == 2 &&
                  declareContent("aaa_dependent", "testmod", "dep_action", 0, 0, &buildField, 1) ==
                      1 &&
                  declareContent("job_action", "testmod", "required_action", 0, 0, &bogus, 1) == 1,
              "requires: a refused job_action declaration and its dependent record");
        applyContent();
        Check(g_buildingConstructs == 0 &&
                  PluginLogged("requires 'job_actions', which was not appended"),
              "requires: when job_action is refused the dependent kind is refused too, with no "
              "construction");
        clearPending();
        resetApplied();
        setContentKinds(nullptr, 0);
        setContentRegistry(nullptr);
        SaveBuilding();
        std::memcpy(g_buildingRegistry, savedBuildingRegistry, sizeof(savedBuildingRegistry));
        g_decisionMapCount = savedDecisionCount;
        std::memcpy(g_decisionMapItems, savedDecisionItems, sizeof(savedDecisionItems));
    }
}

}  // namespace ck2net_test
