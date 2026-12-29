// The job_title content kind, the modify-existing path and the clause install seam.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

namespace {

const ck2net::Ck2NetFieldDesc* JobTitleField(const ck2net::Ck2NetKindDesc& kind,
                                             const char* script) {
    for (std::uint32_t index = 0; index < kind.fieldCount; ++index) {
        if (std::strcmp(kind.fields[index].script, script) == 0) return &kind.fields[index];
    }
    return nullptr;
}

std::string JobTitleString(void* object, std::size_t offset) {
    return *reinterpret_cast<std::string*>(static_cast<unsigned char*>(object) + offset);
}

int JobTitleChildren(void* object, std::size_t offset) {
    if (object == nullptr) return -1;
    auto* container = static_cast<unsigned char*>(object) + offset;
    auto** begin = *reinterpret_cast<void***>(container + 0x10);
    auto** end = *reinterpret_cast<void***>(container + 0x18);
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    return static_cast<int>(end - begin);
}

}  // namespace

void RunJobTitleTests(HMODULE module) {
    std::printf("\n[job title: content kind, modify-existing and the clause seam]\n");
    using namespace ck2net;
    using namespace ck2net::content;

    auto registerJobTitle = reinterpret_cast<int (*)(const char*, const char*, int,
                                                      const DeclaredField*, int, void*, void*,
                                                      void*, void*, void*, void*, void*, void*,
                                                      void*, void*, void*, void*)>(
        GetProcAddress(module, "Ck2NetTest_RegisterJobTitle"));
    auto applyContent = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ApplyContent"));
    auto resetApplied = reinterpret_cast<void (*)()>(
        GetProcAddress(module, "Ck2NetTest_ResetContentApplied"));
    auto clearPending = reinterpret_cast<void (*)()>(
        GetProcAddress(module, "Ck2NetTest_ClearPendingContent"));
    auto setContentRegistry = reinterpret_cast<void (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_SetContentRegistry"));
    auto clauseLive = reinterpret_cast<int (*)()>(GetProcAddress(module, "Ck2NetTest_ClauseLive"));
    auto clauseFrees = reinterpret_cast<int (*)()>(GetProcAddress(module, "Ck2NetTest_ClauseFrees"));
    auto destroyClauses = reinterpret_cast<int (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_DestroyJobTitleClauses"));
    auto setDefinitionClause = reinterpret_cast<int (*)(const char*, const char*, const char*,
                                                        const char*, int, void*, void*)>(
        GetProcAddress(module, "Ck2NetTest_SetDefinitionClause"));
    auto applyPendingClauses = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ApplyPendingDefinitionClauses"));
    Check(registerJobTitle != nullptr && applyContent != nullptr && resetApplied != nullptr &&
              clearPending != nullptr && setContentRegistry != nullptr && clauseLive != nullptr &&
              clauseFrees != nullptr && destroyClauses != nullptr &&
              setDefinitionClause != nullptr && applyPendingClauses != nullptr,
          "the job-title and clause seams are exported");
    if (registerJobTitle == nullptr || applyContent == nullptr || resetApplied == nullptr ||
        clearPending == nullptr || setContentRegistry == nullptr || clauseLive == nullptr ||
        clauseFrees == nullptr || destroyClauses == nullptr || setDefinitionClause == nullptr ||
        applyPendingClauses == nullptr)
        return;
    clearPending();

    // Descriptor and fields: the row, the offsets, the clause rows and the create-only flags.
    {
        const Ck2NetKindDesc& kind = job_title::kKind;
        Check(kind.size == 0x380u && kind.ctor == 18048u && kind.finaliser == 18057u &&
                  kind.registry.rva == 0x1667508u && kind.registry.indirect == 1u &&
                  kind.registry.add == 0x88u && kind.idField == 0x2bc && kind.idWidth == 2 &&
                  kind.nameOffset == 0x298 && kind.finaliserScope == Ck2NetScope::Object &&
                  kind.save == Ck2NetSave::Name && std::strcmp(kind.requiresKinds, "job_actions") == 0,
              "descriptor: job_title is A1 hash+vector into the title DB +0x88, size 0x380, "
              "object finaliser 18057, save by name, requires job_actions");
        Check(kind.fieldCount == 27u, "fields: job_title carries all 27 descriptor rows");
        const Ck2NetFieldDesc* opinion = JobTitleField(kind, "opinion_effect");
        const Ck2NetFieldDesc* salary = JobTitleField(kind, "monthly_salary");
        const Ck2NetFieldDesc* prestige = JobTitleField(kind, "monthly_prestige");
        const Ck2NetFieldDesc* dignity = JobTitleField(kind, "dignity");
        const Ck2NetFieldDesc* allow = JobTitleField(kind, "allow");
        const Ck2NetFieldDesc* action = JobTitleField(kind, "action");
        const Ck2NetFieldDesc* attribute = JobTitleField(kind, "attribute");
        const Ck2NetFieldDesc* voter = JobTitleField(kind, "is_voter");
        Check(opinion != nullptr && opinion->offset == 0x2e0 && opinion->width == 4 &&
                  opinion->type == Ck2NetValueType::Int32 &&
                  salary != nullptr && salary->offset == 0x2d0 && salary->width == 8 &&
                  prestige != nullptr && prestige->offset == 0x2d8 &&
                  dignity != nullptr && dignity->offset == 0x50 &&
                  attribute != nullptr && attribute->offset == 0x360 &&
                  attribute->type == Ck2NetValueType::Enum &&
                  std::strcmp(attribute->defaultValue, "5") == 0,
              "fields: salary/prestige/dignity/opinion and the attribute enum sit at their offsets");
        Check(allow != nullptr && allow->offset == 0xb8 && allow->type == Ck2NetValueType::ClauseTrigger &&
                  std::strcmp(allow->write, "clause-into-compound") == 0 &&
                  action != nullptr && action->offset == 0x368 &&
                  action->type == Ck2NetValueType::ActionList &&
                  std::strcmp(action->write, "job-title-action-list") == 0 &&
                  (action->access & kCreateOnly) != 0 &&
                  voter != nullptr && voter->offset == 0x2be && (voter->access & kCreateOnly) != 0,
              "fields: the clause row, the action-list row and the cached flags carry their writers "
              "and create-only access");
    }

    // Create: declare one job title with fields, an action list, two clauses and the cached flags.
    {
        ResetMinorTitleStandIn();
        void* chancellor = SeedJobTitleStandIn("job_chancellor", 1);
        void* spiritual = SeedJobTitleStandIn("job_spiritual", 5);
        Check(chancellor != nullptr && spiritual != nullptr, "create: shipped titles seed");
        setContentRegistry(MinorTitleStandInSlot());

        DeclaredField fields[12] = {};
        int count = 0;
        auto addInt = [&](const char* name, long long value) {
            fields[count].field = name;
            fields[count].type = static_cast<std::uint32_t>(Ck2NetValueType::Int32);
            fields[count].integer = value;
            ++count;
        };
        addInt("opinion_effect", 10);
        fields[count].field = "monthly_salary";
        fields[count].type = static_cast<std::uint32_t>(Ck2NetValueType::Int64);
        fields[count].integer = 1638;
        ++count;
        addInt("monthly_prestige", 750);
        addInt("monthly_piety", 250);
        addInt("dignity", 330);
        addInt("attribute", 1);
        fields[count].field = "is_chancellor";
        fields[count].type = static_cast<std::uint32_t>(Ck2NetValueType::Bool);
        fields[count].integer = 1;
        ++count;
        fields[count].field = "is_voter";
        fields[count].type = static_cast<std::uint32_t>(Ck2NetValueType::Bool);
        fields[count].integer = 1;
        ++count;
        fields[count].field = "show_in_council_screen";
        fields[count].type = static_cast<std::uint32_t>(Ck2NetValueType::Bool);
        fields[count].integer = 1;
        ++count;
        fields[count].field = "title";
        fields[count].type = static_cast<std::uint32_t>(Ck2NetValueType::String);
        fields[count].text = "ck2net_probe_job";
        ++count;
        const char* actionItems[1] = {"action_improve_relations"};
        fields[count].field = "action";
        fields[count].type = static_cast<std::uint32_t>(Ck2NetValueType::StringList);
        fields[count].items = actionItems;
        fields[count].itemCount = 1;
        ++count;

        int state = 1;
        int allowBody = 2;
        int gainBody = 3;
        Check(registerJobTitle("testmod", "job_probe_healer", 100, fields, count, &allowBody,
                               &state, nullptr, nullptr, &gainBody, &state, nullptr, nullptr,
                               nullptr, nullptr, nullptr, nullptr) == 1,
              "create: a job title with fields and two bodies records");
        Check(PluginLogged("recorded for the append window") &&
                  PluginLogged("allow yes, dismiss_trigger no, gain_effect yes"),
              "create: the record line names the clauses it was handed");

        // Duplicate declaration: one refusal line, no second pending.
        Check(registerJobTitle("testmod", "job_probe_healer", 100, fields, count, nullptr, nullptr,
                               nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
                               nullptr, nullptr, nullptr) == 0,
              "create: a second declaration of the same name is refused");

        // Unknown field and a clause passed as a bag field: refused one line naming mod/kind/name/field.
        DeclaredField bogus{};
        bogus.field = "not_a_field";
        Check(registerJobTitle("testmod", "job_bad", 101, &bogus, 1, nullptr, nullptr, nullptr,
                               nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
                               nullptr, nullptr) == 0 &&
                  PluginLogged("mod 'testmod' kind 'job_title' declaration 'job_bad' refused: field "
                               "'not_a_field'"),
              "refusal: an unknown field is one line naming mod, kind, name and field");
        bogus.field = "allow";
        Check(registerJobTitle("testmod", "job_bad_clause", 101, &bogus, 1, nullptr, nullptr,
                               nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
                               nullptr, nullptr, nullptr) == 0 &&
                  PluginLogged("field 'allow' is a clause slot"),
              "refusal: a clause field in the bag is one line naming mod, kind, name and field");

        applyContent();
        Check(PluginLogged("content append:"), "create: the real applier runs the declaration");
        void* object = FindJobTitleStandIn("job_probe_healer");
        unsigned short ordinal = 0;
        if (object != nullptr) {
            std::memcpy(&ordinal, static_cast<unsigned char*>(object) + 0x2bc, sizeof(ordinal));
        }
        Check(object != nullptr && ordinal == 6,
              "create: the new definition is in the job-title hash at DB+0x88 with ordinal 6 "
              "(above the shipped 1 and 5)");
        if (object != nullptr) {
            auto* bytes = static_cast<unsigned char*>(object);
            std::int32_t opinion = 0, prestige = 0, piety = 0, dignity = 0, attribute = 0;
            std::int64_t salary = 0;
            std::memcpy(&opinion, bytes + 0x2e0, sizeof(opinion));
            std::memcpy(&salary, bytes + 0x2d0, sizeof(salary));
            std::memcpy(&prestige, bytes + 0x2d8, sizeof(prestige));
            std::memcpy(&piety, bytes + 0x2dc, sizeof(piety));
            std::memcpy(&dignity, bytes + 0x50, sizeof(dignity));
            std::memcpy(&attribute, bytes + 0x360, sizeof(attribute));
            Check(opinion == 10 && salary == 1638 && prestige == 750 && piety == 250 &&
                      dignity == 330 && attribute == 1 && bytes[0x2c1] == 1 &&
                      bytes[0x2be] == 1 && bytes[0x2c8] == 1,
                  "create: the scalar, Q15/milli and flag fields land at their offsets");
            Check(JobTitleString(object, 0x58) == "ck2net_probe_job",
                  "create: the title string is written at +0x58");
            Check(g_jobTitleFinaliseCalls == 1 &&
                      !g_jobTitleFinaliseActions.empty() &&
                      g_jobTitleFinaliseActions[0] == "action_improve_relations",
                  "create: the object finaliser ran after the insert and resolved the action list");
            std::int32_t actionCount = 0;
            void* head = nullptr;
            void* tail = nullptr;
            std::memcpy(&actionCount, bytes + 0x378, sizeof(actionCount));
            std::memcpy(&head, bytes + 0x368, sizeof(head));
            std::memcpy(&tail, bytes + 0x370, sizeof(tail));
            Check(actionCount == 1 && head != nullptr && tail == head,
                  "create: the action writer built one 0x38-byte node at head/tail with count 1");
            if (head != nullptr)
                Check(*reinterpret_cast<std::string*>(head) == "action_improve_relations",
                      "create: the node carries the action name string");

            auto* database = static_cast<unsigned char*>(JobTitleStandInDatabase());
            void* cached = nullptr;
            std::memcpy(&cached, database + 0x130 + 1 * sizeof(void*), sizeof(cached));
            Check(cached == object,
                  "create: the loader flag fan-out stores is_chancellor into DB+0x138");
            Check(g_titleHashInsertCalls == 2 && g_titleHashInsertLastHash == database + 0xb0 &&
                      g_titleHashInsertLastObject == object,
                  "create: the voter flag inserts into the voter hash at DB+0xb0");
            auto** voterBegin = *reinterpret_cast<void***>(database + 0xc0);
            auto** voterEnd = *reinterpret_cast<void***>(database + 0xc8);
            bool inVoterVector = false;
            for (auto** entry = voterBegin; voterBegin != nullptr && entry < voterEnd; ++entry) {
                if (*entry == object) inVoterVector = true;
            }
            Check(inVoterVector, "create: the voter flag also pushes the object into DB+0xc0");

            Check(JobTitleChildren(object, 0xb8) == 1 && JobTitleChildren(object, 0x118) == 1 &&
                      JobTitleChildren(object, 0x178) == 0 && JobTitleChildren(object, 0x2e8) == 0,
                  "create: the two declared clauses attached into their embedded blocks");
            Check(clauseLive() == 2, "create: the two bodies are two live clauses");
            Check(destroyClauses(object) == 2 && clauseLive() == 0,
                  "create: the two attached clauses tear down to zero live");
        }
        clearPending();
        resetApplied();
        setContentRegistry(nullptr);
        ResetMinorTitleStandIn();
    }

    // Modify-existing: a shipped name writes its fields into that object, no second insert; a
    // create-only field is refused with one line naming mod, kind, name and field.
    {
        ResetMinorTitleStandIn();
        void* shipped = SeedJobTitleStandIn("job_chancellor", 1);
        Check(shipped != nullptr, "modify: the shipped title seeds");
        if (shipped != nullptr)
            static_cast<unsigned char*>(shipped)[0x2be] = 1;  // is_voter: the fan-out is not idempotent
        setContentRegistry(MinorTitleStandInSlot());

        DeclaredField fields[2] = {};
        fields[0].field = "opinion_effect";
        fields[0].type = static_cast<std::uint32_t>(Ck2NetValueType::Int32);
        fields[0].integer = 42;
        fields[1].field = "monthly_prestige";
        fields[1].type = static_cast<std::uint32_t>(Ck2NetValueType::Int32);
        fields[1].integer = 500;
        Check(registerJobTitle("testmod", "job_chancellor", 100, fields, 2, nullptr, nullptr, nullptr,
                               nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
                               nullptr, nullptr) == 1,
              "modify: a declaration naming a shipped title records");
        applyContent();
        Check(FindJobTitleStandIn("job_chancellor") == shipped && g_titleHashInsertCalls == 0,
              "modify: the shipped object is still the only title under that name, nothing inserted "
              "(a voter title keeps its voter registration: the modify path skips the fan-out)");
        auto* bytes = static_cast<unsigned char*>(shipped);
        std::int32_t opinion = 0, prestige = 0;
        std::memcpy(&opinion, bytes + 0x2e0, sizeof(opinion));
        std::memcpy(&prestige, bytes + 0x2d8, sizeof(prestige));
        Check(opinion == 42 && prestige == 500,
              "modify: the declared scalar fields are written onto the shipped object");
        Check(PluginLogged("written into the object the registry already answers"),
              "modify: the write-into is one line");
        Check(g_jobTitleFinaliseCalls == 0,
              "modify: the shipped object keeps the finalised state it had at load");

        // A create-only field on an existing object is refused.
        clearPending();
        resetApplied();
        DeclaredField cached{};
        cached.field = "is_chancellor";
        cached.type = static_cast<std::uint32_t>(Ck2NetValueType::Bool);
        cached.integer = 1;
        Check(registerJobTitle("testmod", "job_chancellor", 100, &cached, 1, nullptr, nullptr,
                               nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
                               nullptr, nullptr, nullptr) == 1,
              "modify: a create-only field declaration records");
        applyContent();
        Check(PluginLogged("mod 'testmod' kind 'job_title' declaration 'job_chancellor' refused: "
                           "field 'is_chancellor' cannot change on an existing definition"),
              "modify: the create-only refusal is one line naming mod, kind, name and field");
        Check(bytes[0x2c1] == 0, "modify: the refused flag write changed nothing");
        clearPending();
        resetApplied();
        setContentRegistry(nullptr);
        ResetMinorTitleStandIn();
    }

    // Clause install on a shipped job title: Attach keeps the original children, Replace destroys
    // them through vtable slot 0, and bad targets refuse one line each.
    {
        ResetMinorTitleStandIn();
        void* shipped = SeedJobTitleStandIn("job_chancellor", 1);
        setContentRegistry(MinorTitleStandInSlot());
        Check(shipped != nullptr, "clause: the shipped title seeds");
        int state = 7;
        int body = 8;
        const int liveBefore = clauseLive();

        Check(setDefinitionClause("job_title", "testmod", "job_chancellor", "allow", 0, &body,
                                  &state) == 1,
              "clause: an explicit install records");
        Check(setDefinitionClause("job_title", "testmod", "job_chancellor", "allow", 0, &body,
                                  &state) == 0 &&
                  PluginLogged("field 'allow' is already declared by this build"),
              "clause: the same mod and slot twice is one refusal line");
        Check(setDefinitionClause("job_title", "othermod", "job_chancellor", "allow", 0, &body,
                                  &state) == 1,
              "clause: a second mod can attach to the same slot");
        Check(applyPendingClauses() == 2 && JobTitleChildren(shipped, 0xb8) == 2 &&
                  clauseLive() == liveBefore + 2,
              "clause attach: both bodies land in the block, keeping the existing children");
        void* first = nullptr;
        void* second = nullptr;
        {
            auto** begin = *reinterpret_cast<void***>(static_cast<unsigned char*>(shipped) + 0xb8 + 0x10);
            if (begin != nullptr) {
                first = begin[0];
                second = begin[1];
            }
        }
        Check(first != nullptr && second != nullptr && first != second,
              "clause attach: two distinct children are in the vector in order");

        // Replace: destroys both existing children and installs one managed child.
        clearPending();
        bool appliedCleared = applyPendingClauses() == 0;
        Check(appliedCleared, "clause: clearing pending resets the applied count");
        int body2 = 9;
        const int freesBeforeReplace = clauseFrees();
        Check(setDefinitionClause("job_title", "testmod", "job_chancellor", "allow", 1, &body2,
                                  &state) == 1,
              "clause: a Replace install records");
        Check(applyPendingClauses() == 1 && JobTitleChildren(shipped, 0xb8) == 1,
              "clause replace: the block is emptied and holds one managed child");
        Check(clauseFrees() == freesBeforeReplace + 2,
              "clause replace: both original children were destroyed through vtable slot 0");
        Check(clauseLive() == liveBefore + 1,
              "clause replace: two children destroyed and one created leaves one live clause");

        // Bad targets: unknown field, foreign class word, missing definition and bad mode.
        clearPending();
        int appliedBad = applyPendingClauses();
        Check(appliedBad == 0, "clause: no pending after clearing");
        Check(setDefinitionClause("job_title", "testmod", "job_chancellor", "not_a_field", 0,
                                  &body, &state) == 1,
              "clause: an unknown field still records for the window");
        Check(applyPendingClauses() == 0 &&
                  PluginLogged("field 'not_a_field' is not a field of the kind's descriptor"),
              "clause refusal: an unknown field is one line naming mod, kind, name and field");
        clearPending();
        Check(setDefinitionClause("job_title", "testmod", "job_chancellor", "dismiss_trigger", 0,
                                  &body, &state) == 1,
              "clause: a trigger slot that is empty records");
        auto* dismissBlock = static_cast<unsigned char*>(shipped) + 0x2e8;
        const std::uint32_t savedStamp = *reinterpret_cast<std::uint32_t*>(dismissBlock + 0x08);
        *reinterpret_cast<std::uint32_t*>(dismissBlock + 0x08) = 0;
        Check(applyPendingClauses() == 0 &&
                  PluginLogged("field 'dismiss_trigger' the clause block at +0x2e8 has class word "
                               "0x0, not 0x18e"),
              "clause refusal: a foreign class word is one line naming mod, kind, name and field");
        *reinterpret_cast<std::uint32_t*>(dismissBlock + 0x08) = savedStamp;
        clearPending();
        Check(setDefinitionClause("job_title", "testmod", "no_such_job", "allow", 0, &body,
                                  &state) == 1,
              "clause: a missing definition name records");
        Check(applyPendingClauses() == 0 &&
                  PluginLogged("declaration 'no_such_job' refused: field 'allow' target definition "
                               "is not in the registry"),
              "clause refusal: a missing target is one line naming mod, kind, name and field");
        clearPending();
        Check(setDefinitionClause("job_title", "testmod", "job_chancellor", "allow", 2, &body,
                                  &state) == 0 &&
                  PluginLogged("field 'allow' has an unknown clause install mode"),
              "clause refusal: an unknown mode is one line naming mod, kind, name and field");
        Check(setDefinitionClause("not_a_kind", "testmod", "job_chancellor", "allow", 0, &body,
                                  &state) == 1 &&
                  applyPendingClauses() == 0 &&
                  PluginLogged("mod 'testmod' kind 'not_a_kind' declaration 'job_chancellor' "
                               "refused: field 'allow' names a kind that is not in this build"),
              "clause refusal: an unknown kind is one line naming mod, kind, name and field");

        // A clause-only declaration goes through the content window itself, not only the seam.
        clearPending();
        resetApplied();
        Check(setDefinitionClause("job_title", "testmod", "job_chancellor", "dismiss_trigger", 0,
                                  &body, &state) == 1,
              "clause window: a pending clause with no field declarations records");
        applyContent();
        Check(JobTitleChildren(shipped, 0x2e8) == 1 &&
                  PluginLogged("dismiss_trigger trigger clause installed"),
              "clause window: ApplyContent runs the pending clause install with no content declarations");
        resetApplied();

        const int destroyed = destroyClauses(shipped);
        Check(destroyed == 2 && clauseLive() == liveBefore,
              "clause: the remaining attached clauses tear down leaving the balance closed");
        clearPending();
        resetApplied();
        setContentRegistry(nullptr);
        ResetMinorTitleStandIn();
    }

    // A host that is not the game refuses to register a job title with one line, not a crash.
    {
        clearPending();
        setContentRegistry(nullptr);
        int state = 1;
        int body = 2;
        Check(registerJobTitle("testmod", "job_guard", 100, nullptr, 0, &body, &state, nullptr,
                               nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
                               nullptr, nullptr) == 0 &&
                  PluginLogged("title database rva 0x1667508 is outside this process's main module"),
              "refusal: a host without the game's title database refuses the registration");
        clearPending();
    }
}

}  // namespace ck2net_test
