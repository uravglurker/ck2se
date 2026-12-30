// The content self-check and the content applier.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

ck2net::Ck2NetFieldDesc ContentFieldNamed(const ck2net::Ck2NetKindDesc& kind,
                                          const char* script) {
    for (std::uint32_t index = 0; index < kind.fieldCount; ++index) {
        if (std::strcmp(kind.fields[index].script, script) == 0)
            return kind.fields[index];
    }
    return ck2net::Ck2NetFieldDesc{};
}

void RunContentSelfCheckTests() {
    using namespace ck2net;
    using namespace ck2net::content;

    std::printf("\n[content self-check]\n");
    const Ck2NetKindDesc& building = building::kKind;

    // The registry root shape each manifest row must carry: every kind is a lazy pointer cell
    // except game_rule, whose DB is the static object itself (FUN_14072FB30 receives its address).
    Check(building.registry.rva == 0x176b730u && building.registry.indirect == 1u &&
              building.registry.add == 0u,
          "self-check: building's registry root is the pointer cell 0x176b730 dereferenced "
          "(indirect=1), never the cell itself");
    Check(minor_title::kKind.registry.rva == 0x1667508u &&
              minor_title::kKind.registry.indirect == 1u &&
              minor_title::kKind.registry.add == 0x160u,
          "self-check: minor_title's registry root is the pointer cell 0x1667508 dereferenced, "
          "plus 0x160");
    Check(opinion_modifier::kKind.registry.rva == 0x1667390u &&
              opinion_modifier::kKind.registry.indirect == 1u &&
              opinion_modifier::kKind.registry.add == 0x240u,
          "self-check: opinion_modifier's registry root is the pointer cell 0x1667390 "
          "dereferenced, plus 0x240");
    Check(event_modifier::kKind.registry.rva == 0x17726d8u &&
              event_modifier::kKind.registry.indirect == 1u &&
              event_modifier::kKind.registry.add == 0u,
          "self-check: event_modifier's registry root is the pointer cell 0x17726d8 dereferenced");
    Check(game_rule::kKind.registry.rva == 0x13d6c70u &&
              game_rule::kKind.registry.indirect == 0u && game_rule::kKind.registry.add == 0u,
          "self-check: game_rule's registry root is the static DB at 0x13d6c70 (indirect=0)");
    Check(nickname::kKind.registry.rva == 0x1667350u && nickname::kKind.registry.indirect == 1u &&
              nickname::kKind.registry.add == 0u,
          "self-check: nickname's registry root is the pointer cell 0x1667350 dereferenced");
    Check(defined_text::kKind.registry.rva == 0x1665e68u &&
              defined_text::kKind.registry.indirect == 1u &&
              defined_text::kKind.registry.add == 0u,
          "self-check: defined_text's registry root is the pointer cell 0x1665e68 dereferenced");

    auto contains = [](const std::string& text, const char* fragment) {
        return text.find(fragment) != std::string::npos;
    };

    auto seedEngineTruth = [](ContentFixture& fixture) {
        fixture.SetEngineOffset("gold_cost", 0x46c);                   // 0x140189DF0#L125-L129
        fixture.SetEngineOffset("build_time", 0x478);                  // 0x140189DF0#L68-L70
        fixture.SetEngineOffset("holding_type", 0x480);                // 0x140188160#L83
        fixture.SetEngineOffset("extra_tech_building_start", 0x670);   // 0x140189DF0#L180-L182
        fixture.SetEngineOffset("upgrades_from", 0x6d8);               // 0x140189DF0#L98-L110
        fixture.SetEngineOffset("prerequisites", 0x690);               // 0x140189DF0#L28-L30
        fixture.SetEngineOffset("not_if_x_exists", 0x6c0);             // 0x140189DF0#L63-L66
        fixture.SetEngineOffset("add_number_to_name", 0x775);          // 0x140189DF0#L162-L166
        fixture.SetEngineOffset("liege_piety", 0x790);                 // 0x140189DF0#L169-L175
        fixture.SetEngineOffset("liege_prestige", 0x794);              // 0x140189DF0#L177-L179
        fixture.SetEngineOffset("military_techpoints", 0x79c);         // 0x140189DF0#L146-L148
        fixture.SetEngineOffset("economy_techpoints", 0x7a0);          // 0x140189DF0#L149-L151
        fixture.SetEngineOffset("culture_techpoints", 0x7a4);          // 0x140189DF0#L152-L154
        fixture.SetEngineOffset("potential", 0x4f0);                   // 0x140189DF0#L90-L94
        fixture.SetEngineOffset("trigger", 0x490);                     // 0x140189DF0#L21-L25
    };

    {
        KindAudit clean = AuditKind(building);
        Check(!clean.failed && clean.fieldCount == 17 && clean.checked == 16 &&
                  clean.unverifiable == 1,
              "self-check: the generated building row passes the layout audit, with desc "
              "unverifiable as a localisation key");
        const Ck2NetFieldDesc descRow = ContentFieldNamed(building, "desc");
        const ShapeInfo descShape = ClassifyField(descRow);
        Check(descShape.shape == CheckShape::Unverifiable &&
                  contains(descShape.reason, "localisation"),
              "self-check: desc is a localisation key, so no trigger view verifies it");

        Ck2NetFieldDesc twin[2] = {building::kFields[0], building::kFields[0]};
        twin[1].script = "twin";
        Ck2NetKindDesc overlapped = building;
        overlapped.fields = twin;
        overlapped.fieldCount = 2;
        KindAudit overlap = AuditKind(overlapped);
        Check(overlap.failed && contains(overlap.line, "overlap"),
              "self-check: two fields on one offset are a layout defect");

        Ck2NetFieldDesc onName = building::kFields[0];
        onName.offset = building.nameOffset;
        Ck2NetKindDesc named = building;
        named.fields = &onName;
        named.fieldCount = 1;
        KindAudit nameAudit = AuditKind(named);
        Check(nameAudit.failed && contains(nameAudit.line, "object name"),
              "self-check: a field on the object name is a layout defect");

        Ck2NetFieldDesc onOrdinal = building::kFields[0];
        onOrdinal.offset = building.idField;
        Ck2NetKindDesc ordinal = building;
        ordinal.fields = &onOrdinal;
        ordinal.fieldCount = 1;
        KindAudit ordinalAudit = AuditKind(ordinal);
        Check(ordinalAudit.failed && contains(ordinalAudit.line, "ordinal"),
              "self-check: a field on the ordinal is a layout defect");

        Ck2NetFieldDesc outside = building::kFields[0];
        outside.offset = building.size - 2;
        Ck2NetKindDesc overrun = building;
        overrun.fields = &outside;
        overrun.fieldCount = 1;
        KindAudit overrunAudit = AuditKind(overrun);
        Check(overrunAudit.failed && contains(overrunAudit.line, "exceeds size"),
              "self-check: a field that leaves the object is a layout defect");
    }

    {
        ContentFixture fixture;
        Host host = fixture.MakeHost();
        seedEngineTruth(fixture);
        const Engine& engine = host.engine;
        ScriptView view = fixture.MakeView();

        Ck2NetFieldDesc holdingRow = ContentFieldNamed(building, "holding_type");
        void* good = std::calloc(building.size, 1);
        FieldCheckResult ok = CheckField(building, good, holdingRow, engine, view);
        std::free(good);
        Check(ok.verdict == FieldVerdict::Verified,
              "self-check: a scalar field read through the descriptor agrees with the engine");

        Ck2NetFieldDesc wrong = holdingRow;
        wrong.offset += 4;
        void* bad = std::calloc(building.size, 1);
        FieldCheckResult result = CheckField(building, bad, wrong, engine, view);
        std::free(bad);
        Check(result.verdict == FieldVerdict::Mismatch &&
                  contains(result.line, "kind 'building'") &&
                  contains(result.line, "field 'holding_type'") &&
                  contains(result.line, "descriptor 90") &&
                  contains(result.line, "engine 0"),
              "self-check: a scalar offset off by four is detected and named");
        fixture.Reset();
    }

    {
        ContentFixture fixture;
        Host host = fixture.MakeHost();
        seedEngineTruth(fixture);
        const Engine& engine = host.engine;
        ScriptView view = fixture.MakeView();

        Ck2NetFieldDesc row{};
        row.script = "upgrades_from";
        row.name = "UpgradesFrom";
        row.type = Ck2NetValueType::String;
        row.offset = 0x6d8;
        row.width = 0x20;
        row.access = kMod;
        row.status = Ck2NetStatus::Proved;
        row.write = "engine-string";

        void* good = std::calloc(building.size, 1);
        FieldCheckResult ok = CheckField(building, good, row, engine, view);
        std::free(good);
        Check(ok.verdict == FieldVerdict::Verified,
              "self-check: a string field read through the descriptor agrees with the engine");

        Ck2NetFieldDesc wrong = row;
        wrong.offset = 0x6f8;
        void* bad = std::calloc(building.size, 1);
        FieldCheckResult result = CheckField(building, bad, wrong, engine, view);
        std::free(bad);
        Check(result.verdict == FieldVerdict::Mismatch &&
                  contains(result.line, "field 'upgrades_from'") &&
                  contains(result.line, "ck2net_selfcheck") &&
                  contains(result.line, "engine \"\""),
              "self-check: a moved string offset is detected and shows both values");
        fixture.Reset();
    }

    {
        ContentFixture fixture;
        Host host = fixture.MakeHost();
        seedEngineTruth(fixture);
        const Engine& engine = host.engine;
        ScriptView view = fixture.MakeView();

        Ck2NetFieldDesc prerequisitesRow = ContentFieldNamed(building, "prerequisites");
        void* good = std::calloc(building.size, 1);
        FieldCheckResult ok = CheckField(building, good, prerequisitesRow, engine, view);
        std::free(good);
        Check(ok.verdict == FieldVerdict::Verified,
              "self-check: a string list read through the descriptor agrees with the engine");

        Ck2NetFieldDesc wrong = prerequisitesRow;
        wrong.offset = 0x6c0;
        void* bad = std::calloc(building.size, 1);
        FieldCheckResult result = CheckField(building, bad, wrong, engine, view);
        std::free(bad);
        Check(result.verdict == FieldVerdict::Mismatch &&
                  contains(result.line, "field 'prerequisites'") &&
                  contains(result.line, "ck2net_selfcheck_a") &&
                  contains(result.line, "engine []"),
              "self-check: a moved list offset is detected and shows both lists");
        fixture.Reset();
    }

    {
        ContentFixture fixture;
        Host host = fixture.MakeHost();
        seedEngineTruth(fixture);
        const Engine& engine = host.engine;
        ScriptView view = fixture.MakeView();

        Ck2NetFieldDesc row{};
        row.script = "potential";
        row.name = "Potential";
        row.offset = 0x4f0;
        row.width = 0; // as generated: the adapter owns the compound, there is no raw store
        row.type = Ck2NetValueType::ClauseTrigger;
        row.access = kMod;
        row.write = "clause-into-compound";

        void* good = std::calloc(building.size, 1);
        FieldCheckResult ok = CheckField(building, good, row, engine, view);
        std::free(good);
        Check(ok.verdict == FieldVerdict::Verified,
              "self-check: a clause field is proved through the engine's own Check");

        Ck2NetFieldDesc wrong = row;
        wrong.offset = 0x510;
        void* bad = std::calloc(building.size, 1);
        FieldCheckResult result = CheckField(building, bad, wrong, engine, view);
        std::free(bad);
        Check(result.verdict == FieldVerdict::Mismatch &&
                  contains(result.line, "field 'potential'") &&
                  contains(result.line, "engine does not see it"),
              "self-check: a clause written to the wrong offset is detected");

        ScriptView noEvaluator{};
        noEvaluator.read = view.read;
        void* probe = std::calloc(building.size, 1);
        FieldCheckResult bare = CheckField(building, probe, row, engine, noEvaluator);
        std::free(probe);
        Check(bare.verdict == FieldVerdict::Unverifiable &&
                  contains(bare.line, "no clause evaluator"),
              "self-check: a clause with no evaluator is unverifiable, never verified");
        fixture.Reset();
    }

    {
        ContentFixture fixture;
        Host host = fixture.MakeHost();
        seedEngineTruth(fixture);
        const Engine& engine = host.engine;
        ScriptView view = fixture.MakeView();
        fixture.SetUnreadable("prerequisites", "no trigger reads a building's prerequisite list");

        void* probe = std::calloc(building.size, 1);
        FieldCheckResult result = CheckField(
            building, probe, ContentFieldNamed(building, "prerequisites"), engine, view);
        std::free(probe);
        Check(result.verdict == FieldVerdict::Unverifiable &&
                  contains(result.line, "no trigger reads a building's prerequisite list"),
              "self-check: an unread field carries its reason, not a silent pass");
        fixture.Reset();
    }

    {
        ContentFixture fixture;
        Host host = fixture.MakeHost();
        seedEngineTruth(fixture);
        const Engine& engine = host.engine;
        ScriptView view = fixture.MakeView();

        void* probe = std::calloc(building.size, 1);
        KindCheckResult all = CheckProbe(building, probe, engine, view);
        std::free(probe);
        Check(all.verified == 16 && all.mismatched == 0 && all.unverifiable == 1,
              "self-check: every field of the generated building row is verified");

        Ck2NetFieldDesc moved[3] = {ContentFieldNamed(building, "holding_type"),
                                    ContentFieldNamed(building, "prerequisites"),
                                    ContentFieldNamed(building, "not_if_x_exists")};
        moved[1].offset = 0x6c8;
        Ck2NetKindDesc wrongKind = building;
        wrongKind.fields = moved;
        wrongKind.fieldCount = 3;
        void* wrongProbe = std::calloc(building.size, 1);
        KindCheckResult wrongAll = CheckProbe(wrongKind, wrongProbe, engine, view);
        std::free(wrongProbe);
        Check(wrongAll.verified == 2 && wrongAll.mismatched == 1 &&
                  wrongAll.fields[1].verdict == FieldVerdict::Mismatch &&
                  contains(wrongAll.fields[1].line, "prerequisites"),
              "self-check: one wrong row is exactly one mismatch in the kind score");
        fixture.Reset();
    }

    {
        ContentFixture fixture;
        Ck2NetFieldDesc fields[2] = {building::kFields[0], building::kFields[0]};
        fields[1].script = "twin";
        Ck2NetKindDesc kind = building;
        kind.fields = fields;
        kind.fieldCount = 2;
        const Ck2NetKindDesc* kinds[1] = {&kind};

        Host host = fixture.MakeHost();
        host.kinds = kinds;
        host.kindCount = 1;

        Applier applier(host);
        DeclaredField holding{};
        holding.field = "holding_type";
        Declaration declaration{};
        declaration.modId = "orchard";
        declaration.name = "ca_wall_2";
        declaration.fields = &holding;
        declaration.fieldCount = 1;

        Check(applier.Declare("building", declaration) && applier.ApplyAll() == 0,
              "self-check: a defective descriptor appends nothing");
        Check(fixture.HasLog("overlap") && fixture.hashCalls == 0 && fixture.pushCalls == 0,
              "self-check: the layout audit refuses at bind, before the first insert");
    }
}

// A host that is not the game has no content registry: the descriptor's rva is an offset into
// the game image, which this process's main module is not. Registration must answer 0 with one
// line naming that, and the shared applier must refuse the same way, instead of writing into a
// wild pointer (the 0xC0000005 this check replaced). The log buffer is not cleared here: the
// plugin-load lines later tests assert are still in it.
void RunContentRegistryGuardTests(HMODULE module) {
    using namespace ck2net;
    using namespace ck2net::content;

    std::printf("\n[content guard: a host that is not the game refuses]\n");

    auto RegisterBuilding = reinterpret_cast<int (*)(const char*, const char*, int,
                                                     const DeclaredField*, int, void*, void*,
                                                     void*, void*)>(
        GetProcAddress(module, "Ck2NetTest_RegisterBuilding"));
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
    Check(RegisterBuilding != nullptr && declareContent != nullptr &&
              applyContent != nullptr && resetApplied != nullptr && clearPending != nullptr &&
              setContentRegistry != nullptr,
          "the content guard seams are exported");
    if (RegisterBuilding == nullptr || declareContent == nullptr || applyContent == nullptr ||
        resetApplied == nullptr || clearPending == nullptr || setContentRegistry == nullptr)
        return;

    setContentRegistry(nullptr);
    clearPending();
    resetApplied();
    Check(RegisterBuilding("clause", "guard_from_clause", 0, nullptr, 0, nullptr, nullptr,
                           nullptr, nullptr) == 0,
          "a building registered with the content stand-in absent answers 0, not a fault");
    Check(PluginLogged("the registry rva 0x176b730 is outside this process's main module"),
          "and one line names the rva and the main module as what is missing");
    Check(applyContent() == 0,
          "the refused registration queued nothing, so the append has nothing to build");

    clearPending();
    resetApplied();
    DeclaredField icon{};
    icon.field = "icon";
    icon.type = static_cast<std::uint32_t>(Ck2NetValueType::Int32);
    icon.integer = 7;
    Check(declareContent("event_modifier", "clause", "guard_modifier", 0, 0, &icon, 1) == 1,
          "a generic kind still records its declaration (ABI 44)");
    applyContent();
    Check(PluginLogged("registry rva 0x17726d8 is outside the host module's image (the game's "
                       "registry is not in this process); nothing of this kind is built"),
          "the shared applier refuses the kind with one line naming the registry");
    clearPending();
    resetApplied();
}

void RunContentTests() {
    using namespace ck2net;
    using namespace ck2net::content;

    std::printf("\n[content applier]\n");

    RunContentSelfCheckTests();

    const Ck2NetKindDesc& building = building::kKind;

    {
        ContentFixture fixture;
        Host host = fixture.MakeHost();
        host.kinds = kKinds;
        host.kindCount = kKindCount;

        Applier applier(host);
        DeclaredField holding{};
        holding.field = "holding_type";
        holding.type = static_cast<std::uint32_t>(Ck2NetValueType::Enum);
        holding.integer = 1;

        Declaration declaration{};
        declaration.modId = "orchard";
        declaration.name = "ca_wall_2";
        declaration.order = 100;
        declaration.hasOrder = 1;
        declaration.fields = &holding;
        declaration.fieldCount = 1;

        const bool recorded = applier.Declare("building", declaration);
        const std::size_t appliedFirst = applier.ApplyAll();
        Check(recorded, "content: one building declaration records");
        Check(appliedFirst == 1, "content: the building kind appends");
        Check(applier.StateOf("building") == KindState::Appended,
              "content: the kind is marked appended");
        Check(fixture.constructCalls == 1 && fixture.prepareCalls == 1,
              "content: one object built and prepared");
        Check(fixture.hashCalls == 1 && fixture.pushCalls == 1,
              "content: A1 inserted through the hash and the vector push");
        Check(fixture.finaliseCalls == 1, "content: the finaliser ran once");

        void* found = fixture.Find("ca_wall_2");
        Check(found != nullptr, "content: the object is found by name");
        Check(fixture.registry.listed.size() == 1 && fixture.registry.listed[0] == found,
              "content: the same object is present in the vector");

        std::uint32_t stored = 0;
        std::memcpy(&stored, static_cast<unsigned char*>(found) + building.idField,
                    sizeof(stored));
        Check(stored == 1 && fixture.MaxOrdinal(building) == 1,
              "content: the ordinal read sees the object at max + 1");

        Check(fixture.calls.size() == 6 && fixture.calls[0] == "construct:ca_wall_2" &&
                  fixture.calls[1] == "prepare" && fixture.calls[2] == "write:holding_type" &&
                  fixture.calls[3] == "hash:ca_wall_2" && fixture.calls[4] == "push:ca_wall_2" &&
                  fixture.calls[5] == "finalise:ca_wall_2",
              "content: build, prepare, fields, insert, finalise is the order");
        Check(fixture.writeExistingCalls == 0,
              "content: the construct path never calls the existing-object block seam");
    }

    {
        // desc is a std::string at +0x440, so the row is the single-string writer. A value longer
        // than the 15-byte SSO buffer exercises the heap path the engine's own assign takes.
        ContentFixture fixture;
        Host host = fixture.MakeHost();
        host.kinds = kKinds;
        host.kindCount = kKindCount;
        Applier applier(host);
        const char* longDesc = "ca_library_description_longer_than_15_bytes";
        DeclaredField fields[2] = {};
        fields[0].field = "holding_type";
        fields[0].type = static_cast<std::uint32_t>(Ck2NetValueType::Enum);
        fields[0].integer = 1;
        fields[1].field = "desc";
        fields[1].type = static_cast<std::uint32_t>(Ck2NetValueType::String);
        fields[1].text = longDesc;
        Declaration declaration{};
        declaration.modId = "testmod";
        declaration.name = "ca_long_desc";
        declaration.order = 100;
        declaration.hasOrder = 1;
        declaration.fields = fields;
        declaration.fieldCount = 2;
        const bool declaredDesc = applier.Declare("building", declaration);
        const std::size_t appliedDesc = applier.ApplyAll();
        if (!(declaredDesc && appliedDesc == 1)) {
            for (const std::string& line : fixture.logs)
                std::printf("  (desc log) %s\n", line.c_str());
        }
        Check(declaredDesc && appliedDesc == 1,
              "content: a building with a desc declaration appends");
        void* found = fixture.Find("ca_long_desc");
        std::string text;
        const bool read = found != nullptr &&
                          ck2net::content::selfcheck_detail::ReadStringAt(
                              found, building.size, 0x440, text);
        Check(read && std::strlen(longDesc) > 15 && text == longDesc &&
                  text.size() == std::strlen(longDesc),
              "content: the desc at +0x440 reads back the full string and its size, past SSO");
    }

    {
        // A name the registry already answers is the parsed definition's object, and the
        // declaration writes into it - no second object, so no shadowing and no ambiguous attach.
        ContentFixture fixture;
        Host host = fixture.MakeHost();
        host.kinds = kKinds;
        host.kindCount = kKindCount;

        auto* parsed = new unsigned char[building.size]();
        fixture.registry.byName["ca_wall_2"] = parsed;
        fixture.registry.listed.push_back(parsed);

        Applier applier(host);
        DeclaredField holding{};
        holding.field = "holding_type";
        holding.type = static_cast<std::uint32_t>(Ck2NetValueType::Enum);
        holding.integer = 1;
        Declaration declaration{};
        declaration.modId = "orchard";
        declaration.name = "ca_wall_2";
        declaration.order = 100;
        declaration.hasOrder = 1;
        declaration.fields = &holding;
        declaration.fieldCount = 1;

        Check(applier.Declare("building", declaration) && applier.ApplyAll() == 1,
              "content: a name the registry already answers still applies");
        Check(fixture.constructCalls == 0 && fixture.hashCalls == 0 && fixture.pushCalls == 0,
              "content: nothing is constructed or inserted over a parsed object");
        Check(fixture.writeCalls == 1 && fixture.calls.size() == 1 &&
                  fixture.calls[0] == "write:holding_type",
              "content: the declared field is written onto the parsed object");
        Check(fixture.writeExistingCalls == 1 && fixture.writeExistingKind == "building" &&
                  fixture.writeExistingName == "ca_wall_2",
              "content: the existing-object block seam runs once with the kind and name");
        Check(fixture.Find("ca_wall_2") == parsed && fixture.registry.listed.size() == 1,
              "content: the registry still answers one object, and it is the parsed one");
        Check(fixture.finaliseCalls == 0,
              "content: the parsed object keeps the finalised state it had at load");
        Check(fixture.HasLog("written into the object the registry already answers"),
              "content: the write-into is one line");

        fixture.registry.byName.clear();
        fixture.registry.listed.clear();
        delete[] parsed;
    }

    {
        ContentFixture fixture;
        Host host = fixture.MakeHost();
        host.kinds = kKinds;
        host.kindCount = kKindCount;

        Applier applier(host);
        DeclaredField holding{};
        holding.field = "holding_type";
        Declaration declaration{};
        declaration.modId = "orchard";
        declaration.name = "ca_wall_2";
        declaration.fields = &holding;
        declaration.fieldCount = 1;

        Check(applier.Declare("not_a_kind", declaration),
              "content: an unknown kind still records");
        Check(applier.ApplyAll() == 0, "content: an unknown kind appends nothing");
        Check(fixture.logs.size() == 1 && fixture.HasLog("kind is not in this build") &&
                  fixture.HasLog("mod 'orchard'") && fixture.HasLog("kind 'not_a_kind'"),
              "content: an unknown kind is one line naming mod and kind");
    }

    {
        ContentFixture fixture;
        Ck2NetFieldDesc fields[1] = {ContentFieldNamed(building, "holding_type")};
        fields[0].status = Ck2NetStatus::Inferred;
        Ck2NetKindDesc kind = building;
        kind.fields = fields;
        kind.fieldCount = 1;
        const Ck2NetKindDesc* kinds[1] = {&kind};

        Host host = fixture.MakeHost();
        host.kinds = kinds;
        host.kindCount = 1;

        Applier applier(host);
        DeclaredField holding{};
        holding.field = "holding_type";
        Declaration declaration{};
        declaration.modId = "orchard";
        declaration.name = "ca_wall_2";
        declaration.order = 100;
        declaration.hasOrder = 1;
        declaration.fields = &holding;
        declaration.fieldCount = 1;

        Check(applier.Declare("building", declaration) && applier.ApplyAll() == 0,
              "content: an inferred field appends nothing");
        Check(fixture.logs.size() == 1 && fixture.HasLog("field 'holding_type'") &&
                  fixture.HasLog("status inferred"),
              "content: an inferred field is one line naming mod, kind and field");
    }

    {
        ContentFixture fixture;
        fixture.missingFinaliser = true;
        Host host = fixture.MakeHost();
        host.kinds = kKinds;
        host.kindCount = kKindCount;

        Applier applier(host);
        DeclaredField holding{};
        holding.field = "holding_type";
        Declaration declaration{};
        declaration.modId = "orchard";
        declaration.name = "ca_wall_2";
        declaration.order = 100;
        declaration.hasOrder = 1;
        declaration.fields = &holding;
        declaration.fieldCount = 1;

        Check(applier.Declare("building", declaration) && applier.ApplyAll() == 0,
              "content: a missing id appends nothing");
        Check(fixture.logs.size() == 1 && fixture.HasLog("finaliser id 4266 unresolved"),
              "content: a missing id is one line naming the id");
        Check(fixture.hashCalls == 0 && fixture.pushCalls == 0,
              "content: a bind refusal inserts nothing");
    }

    {
        ContentFixture fixture;
        Host host = fixture.MakeHost();
        host.kinds = kKinds;
        host.kindCount = kKindCount;

        Applier applier(host);
        DeclaredField holding{};
        holding.field = "holding_type";
        Declaration first{};
        first.modId = "orchard";
        first.name = "ca_wall_2";
        first.order = 100;
        first.hasOrder = 1;
        first.fields = &holding;
        first.fieldCount = 1;
        Declaration second = first;
        second.modId = "other";

        Check(applier.Declare("building", first) && applier.Declare("building", second),
              "content: two declarations with one name record");
        Check(applier.ApplyAll() == 0, "content: a duplicate name appends nothing");
        Check(fixture.logs.size() == 1 && fixture.HasLog("name already declared by 'orchard'"),
              "content: a duplicate name is one line naming the earlier mod");
    }

    {
        ContentFixture fixture;
        Host host = fixture.MakeHost();
        host.kinds = kKinds;
        host.kindCount = kKindCount;

        Applier applier(host);
        DeclaredField base[1] = {};
        base[0].field = "holding_type";
        base[0].type = static_cast<std::uint32_t>(Ck2NetValueType::Enum);
        base[0].integer = 0;
        Declaration first{};
        first.modId = "testmod";
        first.name = "ca_library";
        first.order = 1;
        first.hasOrder = 1;
        first.fields = base;
        first.fieldCount = 1;

        DeclaredField upgrade[2] = {};
        upgrade[0] = base[0];
        upgrade[1].field = "upgrades_from";
        upgrade[1].type = static_cast<std::uint32_t>(Ck2NetValueType::String);
        upgrade[1].text = "ca_library";
        Declaration second{};
        second.modId = "testmod";
        second.name = "ca_library_2";
        second.order = 2;
        second.hasOrder = 1;
        second.fields = upgrade;
        second.fieldCount = 2;

        Check(applier.Declare("building", first) && applier.Declare("building", second),
              "content: an upgrade declaration records beside its base");
        Check(applier.ApplyAll() == 1, "content: both append as one kind");
        bool wroteUpgrade = false;
        for (const std::string& call : fixture.calls) {
            if (call == "write:upgrades_from") wroteUpgrade = true;
        }
        Check(wroteUpgrade,
              "content: the row drives upgrades_from into the object (0x140189DF0#L98-L110)");
        void* upgraded = fixture.Find("ca_library_2");
        const Ck2NetFieldDesc upgradeRow = ContentFieldNamed(building, "upgrades_from");
        std::string upgradeText;
        const bool upgradeRead =
            upgraded != nullptr &&
            ck2net::content::selfcheck_detail::ReadStringAt(upgraded, building.size,
                                                            upgradeRow.offset, upgradeText);
        Check(upgradeRead && upgradeText == "ca_library" &&
                  upgradeRow.offset + 0x20 <= building.size,
              "content: upgrades_from round-trips through the fixture reader with the engine's "
              "std::string layout");
        if (upgraded != nullptr) {
            unsigned char* raw = static_cast<unsigned char*>(upgraded) + upgradeRow.offset;
            std::uint64_t storedSize = 0;
            std::uint64_t storedCapacity = 0;
            std::memcpy(&storedSize, raw + 0x10, sizeof(storedSize));
            std::memcpy(&storedCapacity, raw + 0x18, sizeof(storedCapacity));
            Check(storedSize == std::strlen("ca_library") &&
                      storedCapacity >= storedSize,
                  "content: the string row stores its size at +0x10 and capacity at +0x18");
        }
    }

    {
        ContentFixture fixture;
        Host host = fixture.MakeHost();
        host.kinds = kKinds;
        host.kindCount = kKindCount;

        Applier applier(host);
        DeclaredField fields[2] = {};
        fields[0].field = "holding_type";
        fields[0].type = static_cast<std::uint32_t>(Ck2NetValueType::Enum);
        fields[0].integer = 0;
        fields[1].field = "upgrades_from";
        fields[1].type = static_cast<std::uint32_t>(Ck2NetValueType::String);
        fields[1].text = "no_such_building";
        Declaration declaration{};
        declaration.modId = "testmod";
        declaration.name = "ca_missing_base";
        declaration.order = 1;
        declaration.hasOrder = 1;
        declaration.fields = fields;
        declaration.fieldCount = 2;

        Check(applier.Declare("building", declaration) && applier.ApplyAll() == 0,
              "content: an upgrades_from naming no building appends nothing");
        Check(fixture.logs.size() == 1 &&
                  fixture.HasLog("prerequisite 'no_such_building' does not resolve"),
              "content: the missing reference is one line naming the definition and the name");
        Check(fixture.constructCalls == 0,
              "content: nothing is constructed for the refused declaration");
    }

    {
        ContentFixture fixture;
        Host host = fixture.MakeHost();
        host.kinds = kKinds;
        host.kindCount = kKindCount;

        Applier applier(host);
        const char* prerequisites[] = {"ca_wall_2"};
        DeclaredField fields[2] = {};
        fields[0].field = "holding_type";
        fields[1].field = "prerequisites";
        fields[1].type = static_cast<std::uint32_t>(Ck2NetValueType::StringList);
        fields[1].items = prerequisites;
        fields[1].itemCount = 1;

        Declaration declaration{};
        declaration.modId = "orchard";
        declaration.name = "ca_wall_2";
        declaration.order = 100;
        declaration.hasOrder = 1;
        declaration.fields = fields;
        declaration.fieldCount = 2;

        Check(applier.Declare("building", declaration) && applier.ApplyAll() == 0,
              "content: a self prerequisite appends nothing");
        Check(fixture.logs.size() == 1 && fixture.HasLog("prerequisite names itself"),
              "content: a self prerequisite is one line");
    }

    {
        ContentFixture fixture;
        Host host = fixture.MakeHost();
        host.kinds = kKinds;
        host.kindCount = kKindCount;

        Applier applier(host);
        DeclaredField field{};
        field.field = "not_a_field";
        Declaration declaration{};
        declaration.modId = "orchard";
        declaration.name = "ca_wall_2";
        declaration.order = 100;
        declaration.hasOrder = 1;
        declaration.fields = &field;
        declaration.fieldCount = 1;

        Check(applier.Declare("building", declaration) && applier.ApplyAll() == 0,
              "content: an unknown field appends nothing");
        Check(fixture.logs.size() == 1 && fixture.HasLog("field 'not_a_field'") &&
                  fixture.HasLog("is not in the descriptor"),
              "content: an unknown field is one line naming mod, kind and field");
    }

    {
        ContentFixture fixture;
        fixture.missingCtor = true;
        Host host = fixture.MakeHost();
        host.kinds = kKinds;
        host.kindCount = kKindCount;

        Applier applier(host);
        DeclaredField holding{};
        holding.field = "holding_type";
        Declaration declaration{};
        declaration.modId = "orchard";
        declaration.name = "ca_wall_2";
        declaration.order = 100;
        declaration.hasOrder = 1;
        declaration.fields = &holding;
        declaration.fieldCount = 1;

        Check(applier.Declare("building", declaration) && applier.ApplyAll() == 0,
              "content: a missing ctor id appends nothing");
        Check(fixture.logs.size() == 1 && fixture.HasLog("ctor id 4253 unresolved"),
              "content: a missing ctor id is one line naming the id");
    }
    {
        ContentFixture fixture;
        fixture.missingPrepare = true;
        Host host = fixture.MakeHost();
        host.kinds = kKinds;
        host.kindCount = kKindCount;

        Applier applier(host);
        DeclaredField holding{};
        holding.field = "holding_type";
        Declaration declaration{};
        declaration.modId = "orchard";
        declaration.name = "ca_wall_2";
        declaration.order = 100;
        declaration.hasOrder = 1;
        declaration.fields = &holding;
        declaration.fieldCount = 1;

        Check(applier.Declare("building", declaration) && applier.ApplyAll() == 0,
              "content: a missing prepare id appends nothing");
        Check(fixture.logs.size() == 1 && fixture.HasLog("prepare id 4257 unresolved"),
              "content: a missing prepare id is one line naming the id");
    }
    {
        ContentFixture fixture;
        fixture.missingInsert = true;
        Host host = fixture.MakeHost();
        host.kinds = kKinds;
        host.kindCount = kKindCount;

        Applier applier(host);
        DeclaredField holding{};
        holding.field = "holding_type";
        Declaration declaration{};
        declaration.modId = "orchard";
        declaration.name = "ca_wall_2";
        declaration.order = 100;
        declaration.hasOrder = 1;
        declaration.fields = &holding;
        declaration.fieldCount = 1;

        Check(applier.Declare("building", declaration) && applier.ApplyAll() == 0,
              "content: a missing insert id appends nothing");
        Check(fixture.logs.size() == 1 && fixture.HasLog("insert id 4121 unresolved"),
              "content: a missing insert id is one line naming the id");
    }
    {
        ContentFixture fixture;
        fixture.missingPush = true;
        Host host = fixture.MakeHost();
        host.kinds = kKinds;
        host.kindCount = kKindCount;

        Applier applier(host);
        DeclaredField holding{};
        holding.field = "holding_type";
        Declaration declaration{};
        declaration.modId = "orchard";
        declaration.name = "ca_wall_2";
        declaration.order = 100;
        declaration.hasOrder = 1;
        declaration.fields = &holding;
        declaration.fieldCount = 1;

        Check(applier.Declare("building", declaration) && applier.ApplyAll() == 0,
              "content: a missing push id appends nothing");
        Check(fixture.logs.size() == 1 && fixture.HasLog("push id 2710 unresolved"),
              "content: a missing push id is one line naming the id");
    }

    {
        ContentFixture fixture;
        Ck2NetKindDesc kind = building;
        kind.insert.kind = Ck2NetInsert::Slot;
        const Ck2NetKindDesc* kinds[1] = {&kind};

        Host host = fixture.MakeHost();
        host.kinds = kinds;
        host.kindCount = 1;

        Applier applier(host);
        DeclaredField holding{};
        holding.field = "holding_type";
        Declaration declaration{};
        declaration.modId = "orchard";
        declaration.name = "ca_wall_2";
        declaration.order = 100;
        declaration.hasOrder = 1;
        declaration.fields = &holding;
        declaration.fieldCount = 1;

        Check(applier.Declare("building", declaration) && applier.ApplyAll() == 0,
              "content: a slot insert appends nothing");
        Check(fixture.logs.size() == 1 && fixture.HasLog("slot insert is not implemented"),
              "content: a slot insert is one line, never a silent push");
        Check(fixture.pushCalls == 0, "content: a slot refusal never pushes");
    }

    {
        ContentFixture fixture;
        Ck2NetKindDesc kind = building;
        kind.finaliserScope = Ck2NetScope::Collection;
        const Ck2NetKindDesc* kinds[1] = {&kind};

        Host host = fixture.MakeHost();
        host.kinds = kinds;
        host.kindCount = 1;

        Applier applier(host);
        DeclaredField holding{};
        holding.field = "holding_type";
        Declaration declaration{};
        declaration.modId = "orchard";
        declaration.name = "ca_wall_2";
        declaration.order = 100;
        declaration.hasOrder = 1;
        declaration.fields = &holding;
        declaration.fieldCount = 1;

        Check(applier.Declare("building", declaration) && applier.ApplyAll() == 1,
              "content: a collection-scoped kind appends");
        Check(fixture.finaliseCalls == 1 && !fixture.calls.empty() &&
                  fixture.calls.back() == "finalise:collection",
              "content: a collection finaliser runs once with the registry");
    }

    {
        ContentFixture fixture;
        fixture.finaliserFails = true;
        Host host = fixture.MakeHost();
        host.kinds = kKinds;
        host.kindCount = kKindCount;

        Applier applier(host);
        DeclaredField holding{};
        holding.field = "holding_type";
        Declaration declaration{};
        declaration.modId = "orchard";
        declaration.name = "ca_wall_2";
        declaration.order = 100;
        declaration.hasOrder = 1;
        declaration.fields = &holding;
        declaration.fieldCount = 1;

        Check(applier.Declare("building", declaration) && applier.ApplyAll() == 1 &&
                  applier.StateOf("building") == KindState::Partial,
              "content: a failed finaliser marks the kind partial");
        Check(fixture.finaliseCalls == 1 && fixture.resetCalls == 1 &&
                  fixture.HasLog("finaliser failed"),
              "content: a failed finaliser is one line and resets that kind");
    }

    {
        ContentFixture fixture;
        Host host = fixture.MakeHost();
        host.kinds = kKinds;
        host.kindCount = kKindCount;

        Applier applier(host);
        DeclaredField holding{};
        holding.field = "holding_type";
        Declaration first{};
        first.modId = "orchard";
        first.name = "ca_wall_1";
        first.order = 100;
        first.hasOrder = 1;
        first.fields = &holding;
        first.fieldCount = 1;
        Declaration second = first;
        second.name = "ca_wall_2";

        Check(applier.Declare("building", first) && applier.Declare("building", second),
              "content: two declarations with one order record");
        Check(applier.ApplyAll() == 0, "content: a duplicate order appends nothing");
        Check(fixture.logs.size() == 1 &&
                  fixture.HasLog("order 100 already used by 'ca_wall_1'"),
              "content: a duplicate order is one line naming the earlier name");
    }

    {
        ContentFixture fixture;
        Host host = fixture.MakeHost();
        host.kinds = kKinds;
        host.kindCount = kKindCount;
        fixture.Seed(building, "ca_wall_0", 41);

        Applier applier(host);
        DeclaredField holding{};
        holding.field = "holding_type";
        Declaration declaration{};
        declaration.modId = "orchard";
        declaration.name = "ca_wall_2";
        declaration.order = 100;
        declaration.hasOrder = 1;
        declaration.fields = &holding;
        declaration.fieldCount = 1;

        Check(applier.Declare("building", declaration) && applier.ApplyAll() == 1,
              "content: a kind with a non-empty registry appends");
        void* found = fixture.Find("ca_wall_2");
        std::uint32_t stored = 0;
        if (found != nullptr)
            std::memcpy(&stored, static_cast<unsigned char*>(found) + building.idField,
                        sizeof(stored));
        Check(found != nullptr && stored == 42 && fixture.MaxOrdinal(building) == 42,
              "content: an ordinal read on a non-empty registry takes max + 1");
    }

    {
        // The minor-title id is the u16 at +0x2bc (ctor store 0x140A435B0#L87), and the two bytes
        // beside it are is_voter / is_offmap_holder (0x140A439F0#L70-L77, #L82-L89), set by shipped
        // titles. Read 4 bytes wide, the scan carries 0x800000 into max and next_ordinal is then
        // truncated by the ctor's short store into the shipped range.
        const Ck2NetKindDesc& minorTitle = minor_title::kKind;
        const std::size_t flagOffset = minorTitle.idField + 2;
        ContentFixture fixture;
        Host host = fixture.MakeHost();
        host.kinds = kKinds;
        host.kindCount = kKindCount;

        fixture.Seed(minorTitle, "title_regent", 24);          // is_voter=yes
        fixture.Seed(minorTitle, "title_china_emperor", 61);   // is_offmap_holder=yes
        auto plantFlags = [&fixture, flagOffset](const char* name, unsigned char voter,
                                                 unsigned char offmap) {
            auto found = fixture.registry.byName.find(name);
            if (found == fixture.registry.byName.end()) return;
            auto* bytes = static_cast<unsigned char*>(found->second) + flagOffset;
            bytes[0] = voter;
            bytes[1] = offmap;
        };
        plantFlags("title_regent", 1, 0);
        plantFlags("title_china_emperor", 0, 1);

        Check(fixture.MaxOrdinal(minorTitle) == 61,
              "content: the minor-title ordinal scan reads the u16 at +0x2bc, not the "
              "is_voter/is_offmap_holder bytes beside it");

        Applier applier(host);
        DeclaredField opinion{};
        opinion.field = "opinion_effect";
        opinion.type = static_cast<std::uint32_t>(Ck2NetValueType::Int32);
        opinion.integer = 20;
        Declaration declaration{};
        declaration.modId = "testmod";
        declaration.name = "title_court_healer";
        declaration.fields = &opinion;
        declaration.fieldCount = 1;

        const bool declared = applier.Declare("minor_title", declaration);
        const std::size_t applied = applier.ApplyAll();
        if (!(declared && applied == 1)) {
            for (const std::string& line : fixture.logs)
                std::printf("  (log) %s\n", line.c_str());
        }
        Check(declared && applied == 1,
              "content: a minor title appends above the shipped ordinals");
        void* found = fixture.Find("title_court_healer");
        std::uint32_t stored = 0;
        if (found != nullptr)
            std::memcpy(&stored, static_cast<unsigned char*>(found) + minorTitle.idField,
                        minorTitle.idWidth);
        Check(found != nullptr && stored == 62,
              "content: the new title's ordinal is 62 - above every shipped title and not "
              "truncated to 1 by a 0x800000 flag");
    }

    {
        // opinion_modifier: the loader's registry is the manager's hash+vector at +0x240, the
        // object is 0x70 bytes, the name the std::string at +0x10, the ordinal at +0x50 and the
        // one carried field is opinion at +0x54.
        const Ck2NetKindDesc& opinion = opinion_modifier::kKind;
        Check(opinion.fieldCount == 1 && opinion.fields[0].offset == 0x54 &&
                  opinion.fields[0].width == 4 &&
                  std::strcmp(opinion.fields[0].script, "opinion") == 0,
              "content: the opinion-modifier row carries only opinion at +0x54, unbounded above "
              "by a descriptor field");

        ContentFixture fixture;
        Host host = fixture.MakeHost();
        host.kinds = kKinds;
        host.kindCount = kKindCount;
        fixture.Seed(opinion, "opinion_friend", 1034);

        Applier applier(host);
        DeclaredField positive{};
        positive.field = "opinion";
        positive.type = static_cast<std::uint32_t>(Ck2NetValueType::Int32);
        positive.integer = 5;
        Declaration library{};
        library.modId = "testmod";
        library.name = "library_pos";
        library.fields = &positive;
        library.fieldCount = 1;
        DeclaredField negative = positive;
        negative.integer = -50;
        Declaration throwBook{};
        throwBook.modId = "testmod";
        throwBook.name = "throw_book_neg";
        throwBook.fields = &negative;
        throwBook.fieldCount = 1;

        Check(applier.Declare("opinion_modifier", library) &&
                  applier.Declare("opinion_modifier", throwBook) &&
                  applier.ApplyAll() == 1,
              "content: two opinion modifiers append as one kind");
        void* found = fixture.Find("library_pos");
        void* second = fixture.Find("throw_book_neg");
        int value = 0;
        std::uint32_t ordinal = 0;
        if (found != nullptr) {
            std::memcpy(&value, static_cast<unsigned char*>(found) + 0x54, sizeof(value));
            std::memcpy(&ordinal, static_cast<unsigned char*>(found) + 0x50, sizeof(ordinal));
        }
        Check(found != nullptr && value == 5 && ordinal == 1035,
              "content: library_pos reads back opinion 5 at +0x54 and ordinal 1035");
        value = 0;
        ordinal = 0;
        if (second != nullptr) {
            std::memcpy(&value, static_cast<unsigned char*>(second) + 0x54, sizeof(value));
            std::memcpy(&ordinal, static_cast<unsigned char*>(second) + 0x50, sizeof(ordinal));
        }
        Check(second != nullptr && value == -50 && ordinal == 1036,
              "content: throw_book_neg reads back opinion -50 at +0x54 and ordinal 1036");

        ContentFixture rejected;
        Host rejectedHost = rejected.MakeHost();
        rejectedHost.kinds = kKinds;
        rejectedHost.kindCount = kKindCount;
        Applier refusing(rejectedHost);
        DeclaredField icon{};
        icon.field = "icon";
        icon.type = static_cast<std::uint32_t>(Ck2NetValueType::Int32);
        icon.integer = 45;
        Declaration bogus{};
        bogus.modId = "testmod";
        bogus.name = "not_a_modifier";
        bogus.fields = &icon;
        bogus.fieldCount = 1;
        Check(refusing.Declare("opinion_modifier", bogus) && refusing.ApplyAll() == 0,
              "content: a field the object does not carry appends nothing");
        Check(rejected.logs.size() == 1 && rejected.HasLog("field 'icon'") &&
                  rejected.HasLog("is not in the descriptor"),
              "content: the unknown field is one line naming 'icon'");
    }

    {
        // event_modifier: the engine's 0x420 in-place definition entry, its name at +0x368, the
        // icon field at +0x340 and the shared block. The applier fixture proves the field and the
        // two refusals; the block itself is proved through the real host in the event-modifier
        // test.
        const Ck2NetKindDesc& event = event_modifier::kKind;
        Check(event.fieldCount == 1 && event.fields[0].offset == 0x340 &&
                  event.fields[0].width == 4 &&
                  std::strcmp(event.fields[0].script, "icon") == 0 &&
                  event.nameOffset == 0x368 && event.size == 0x420 &&
                  event.ctor == 15264 && event.insert.helper == 15289 &&
                  event.insert.kind == Ck2NetInsert::HashVector,
              "content: the event-modifier row is the 0x420 entry with icon at +0x340");

        ContentFixture fixture;
        Host host = fixture.MakeHost();
        host.kinds = kKinds;
        host.kindCount = kKindCount;
        Applier applier(host);
        DeclaredField iconField{};
        iconField.field = "icon";
        iconField.type = static_cast<std::uint32_t>(Ck2NetValueType::Int32);
        iconField.integer = 45;
        Declaration dog{};
        dog.modId = "testmod";
        dog.name = "child_dog";
        dog.fields = &iconField;
        dog.fieldCount = 1;
        Check(applier.Declare("event_modifier", dog) && applier.ApplyAll() == 1,
              "content: an event modifier appends through the 0x17 registry");
        void* found = fixture.Find("child_dog");
        int stored = 0;
        if (found != nullptr)
            std::memcpy(&stored, static_cast<unsigned char*>(found) + 0x340, sizeof(stored));
        Check(found != nullptr && stored == 45 && fixture.hashCalls == 1 &&
                  fixture.pushCalls == 1,
              "content: child_dog reads back icon 45 through the hash and the vector");

        ContentFixture noCtor;
        noCtor.missingCtor = true;
        Host noCtorHost = noCtor.MakeHost();
        noCtorHost.kinds = kKinds;
        noCtorHost.kindCount = kKindCount;
        Applier refusesCtor(noCtorHost);
        Check(refusesCtor.Declare("event_modifier", dog) && refusesCtor.ApplyAll() == 0,
              "content: an event modifier with no ctor appends nothing");
        Check(noCtor.HasLog("ctor id 15264 unresolved"),
              "content: the missing event-modifier ctor is one line naming id 15264");

        ContentFixture duplicate;
        Host duplicateHost = duplicate.MakeHost();
        duplicateHost.kinds = kKinds;
        duplicateHost.kindCount = kKindCount;
        Applier refusesDuplicate(duplicateHost);
        Declaration second = dog;
        second.modId = "other";
        Check(refusesDuplicate.Declare("event_modifier", dog) &&
                  refusesDuplicate.Declare("event_modifier", second) &&
                  refusesDuplicate.ApplyAll() == 0,
              "content: a duplicate event-modifier name appends nothing");
        Check(duplicate.HasLog("name already declared by 'testmod'"),
              "content: the duplicate name is one line naming the earlier mod");
    }

    {
        // A defined_text has no standalone ctor (the loader builds its 0x58 object
        // inline at 0x140463530#L208-L216), so the descriptor carries ctor 0 and the applier must
        // refuse the whole kind with one line rather than allocate an unconstructed object.
        ContentFixture fixture;
        Host host = fixture.MakeHost();
        host.kinds = kKinds;
        host.kindCount = kKindCount;
        Applier applier(host);
        Declaration declaration{};
        declaration.modId = "testmod";
        declaration.name = "GetSocietyCurrency";
        const bool recorded = applier.Declare("defined_text", declaration);
        const std::size_t applied = applier.ApplyAll();
        Check(recorded && applied == 0 && applier.StateOf("defined_text") == KindState::Refused,
              "content: the generic applier refuses a defined_text declaration, which needs the "
              "bespoke builder");
        Check(fixture.HasLog("kind 'defined_text' skipped: the descriptor names no in-place constructor"),
              "content: the defined_text refusal is one line naming the inlined constructor");
        Check(fixture.constructCalls == 0 && fixture.pushCalls == 0,
              "content: the generic seam constructs and inserts no defined_text object");
    }
}

// The bespoke defined_text builder over a stand-in registry: the loader's provider layout, the
// entry ctor's 0x120 layout, the trigger clause in the trigger block's children, the fallback
// entry and Random's inversion at +0x50. The engine's 0x140462F60 stays the only evaluator; this
// reads the object it will walk.
// Mirrors ck2net_internal::DefinedTextEntrySpec: the key, trigger body/state and weight factor.
struct DefinedTextEntrySpec
{
    const char* localisationKey;
    void* triggerBody;
    void* triggerState;
    std::int32_t weight;
    std::int32_t reserved;
};
static_assert(sizeof(DefinedTextEntrySpec) == 32, "the defined_text entry is 32 bytes");

// Mirrors ck2net::DefinedTextEntrySpecV2: static text or a scope -> string callback.
struct DefinedTextEntrySpecV2
{
    const char* text;
    void* triggerBody;
    void* triggerState;
    std::int32_t weight;
    std::int32_t reserved;
    void* textBody;
    void* textState;
};
static_assert(sizeof(DefinedTextEntrySpecV2) == 48, "the defined_text V2 entry is 48 bytes");

unsigned char __cdecl DefinedTextTestTrigger(void*, void*, void*) { return 1; }

struct DefinedTextCallbackProbe {
    int calls = 0;
    void* character = nullptr;
    void* state = nullptr;
    const char* answer = "CALLBACK ANSWER";
    int fail = 0;
};
DefinedTextCallbackProbe g_definedTextCallbackProbe;
DefinedTextCallbackProbe g_definedTextFallbackProbe;

const char* __cdecl DefinedTextCallbackAnswer(void* character, void* state) {
    ++g_definedTextCallbackProbe.calls;
    g_definedTextCallbackProbe.character = character;
    g_definedTextCallbackProbe.state = state;
    return g_definedTextCallbackProbe.fail != 0 ? nullptr : g_definedTextCallbackProbe.answer;
}

const char* __cdecl DefinedTextFallbackAnswer(void* character, void* state) {
    ++g_definedTextFallbackProbe.calls;
    g_definedTextFallbackProbe.character = character;
    g_definedTextFallbackProbe.state = state;
    return g_definedTextFallbackProbe.fail != 0 ? nullptr
                                                : g_definedTextFallbackProbe.answer;
}

void RunDefinedTextTests(HMODULE module) {
    using namespace ck2net;
    std::printf("\n[defined_text: the provider and its trigger-bearing entries]\n");

    auto setSeam = reinterpret_cast<void (*)(void*, void*, void*)>(
        GetProcAddress(module, "Ck2NetTest_SetDefinedTextSeam"));
    auto registerText = reinterpret_cast<int (*)(const char*, const char*, const DefinedTextEntrySpec*,
                                                 int, const char*, int)>(
        GetProcAddress(module, "Ck2NetTest_RegisterDefinedText"));
    auto buildText = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_BuildDefinedTexts"));
    auto clearPending = reinterpret_cast<void (*)()>(
        GetProcAddress(module, "Ck2NetTest_ClearPendingContent"));
    auto destroyClauses = reinterpret_cast<int (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_DestroyDefinedTextClauses"));
    auto clauseLive = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ClauseLive"));
    Check(setSeam != nullptr && registerText != nullptr && buildText != nullptr &&
              clearPending != nullptr && destroyClauses != nullptr && clauseLive != nullptr,
          "the defined_text seams are exported");
    if (setSeam == nullptr || registerText == nullptr || buildText == nullptr ||
        clearPending == nullptr || destroyClauses == nullptr || clauseLive == nullptr)
        return;

    clearPending();
    struct Vector {
        void* begin;
        void* end;
        void* cap;
    } registry{};
    std::uintptr_t providerClass[8] = {};
    setSeam(&registry, providerClass, g_definedTextEntryVtable);

    int state = 1;
    DefinedTextEntrySpec entries[2] = {};
    entries[0].localisationKey = "good_text_triggered";
    entries[0].triggerBody = reinterpret_cast<void*>(&DefinedTextTestTrigger);
    entries[0].triggerState = &state;
    entries[0].weight = 1;
    entries[1].localisationKey = "good_text_unconditional";
    entries[1].weight = 5;
    DefinedTextEntrySpec randomOnEntries[2];
    std::memcpy(randomOnEntries, entries, sizeof(entries));

    Check(registerText("testmod", "defined_text_fixture", entries, 2, "fallback_key", 0) == 1,
          "a provider with two entries, a fallback and Random = false records through the entry");
    Check(registerText("testmod", "defined_text_random_on", randomOnEntries, 2, nullptr, 1) ==
              1,
          "the same entries with Random = true record as a second provider");
    const int clausesBefore = clauseLive();
    Check(buildText() == 2, "the builder consumes both recorded providers");
    Check(registry.begin != nullptr && registry.end != nullptr &&
              static_cast<char*>(registry.end) - static_cast<char*>(registry.begin) ==
                  static_cast<std::ptrdiff_t>(sizeof(void*) * 2),
          "both providers are appended to the registry vector, in declaration order");
    void* provider = registry.begin != nullptr ? *static_cast<void**>(registry.begin) : nullptr;
    Check(provider != nullptr, "the registry holds the built provider");
    if (provider == nullptr) {
        clearPending();
        setSeam(nullptr, nullptr, nullptr);
        return;
    }
    auto* bytes = static_cast<unsigned char*>(provider);
    Check(*reinterpret_cast<void**>(bytes) == providerClass &&
              *reinterpret_cast<std::uint32_t*>(bytes + 0x08) == 0x18e,
          "the provider carries the loader's class word and vtable at +0 and 0x18e at +8");
    Check(*reinterpret_cast<std::string*>(bytes + 0x10) == "defined_text_fixture",
          "the provider's name is the std::string at +0x10");

    auto** entryBegin = *reinterpret_cast<void***>(bytes + 0x30);
    auto** entryEnd = *reinterpret_cast<void***>(bytes + 0x38);
    Check(entryEnd - entryBegin == 2, "the provider holds both entries in source order");
    void* first = entryBegin[0];
    void* second = entryBegin[1];
    Check(*reinterpret_cast<std::string*>(static_cast<unsigned char*>(first) + 0x10) ==
                  "good_text_triggered" &&
              *reinterpret_cast<std::string*>(static_cast<unsigned char*>(second) + 0x10) ==
                  "good_text_unconditional",
          "each entry carries its localisation key at +0x10 in source order");

    auto* firstBytes = static_cast<unsigned char*>(first);
    auto* secondBytes = static_cast<unsigned char*>(second);
    auto** triggerBegin = *reinterpret_cast<void***>(firstBytes + 0x40);
    auto** triggerEnd = *reinterpret_cast<void***>(firstBytes + 0x48);
    auto** emptyBegin = *reinterpret_cast<void***>(secondBytes + 0x40);
    auto** emptyEnd = *reinterpret_cast<void***>(secondBytes + 0x48);
    Check(triggerEnd - triggerBegin == 1 && *triggerBegin != nullptr,
          "the trigger-bearing entry has one clause in the trigger block's children at +0x40");
    Check(emptyBegin == emptyEnd, "the unconditional entry's trigger vector is empty");
    std::int32_t weight = 0;
    std::memcpy(&weight, firstBytes + 0x118, sizeof(weight));
    std::int32_t secondWeight = 0;
    std::memcpy(&secondWeight, secondBytes + 0x118, sizeof(secondWeight));
    Check(weight == 1 && secondWeight == 5,
          "the weight factor is at +0x118 (the first qualifying entry carries 1, the later 5)");

    void* fallback = *reinterpret_cast<void**>(bytes + 0x48);
    Check(fallback != nullptr &&
              *reinterpret_cast<std::string*>(static_cast<unsigned char*>(fallback) + 0x10) ==
                  "fallback_key",
          "the fallback key is one more entry at +0x48");
    void* randomOnProvider = *static_cast<void**>(static_cast<void**>(registry.begin) + 1);
    auto* randomOnBytes = static_cast<unsigned char*>(randomOnProvider);
    Check(bytes[0x50] == 1,
          "Random = false is written as the engine's use_first_valid = 1 at +0x50");
    Check(randomOnBytes != nullptr && randomOnBytes[0x50] == 0,
          "Random = true (the default) is written as use_first_valid = 0 at +0x50");
    Check(clauseLive() == clausesBefore + 2,
          "one trigger clause was built for each provider's triggered entry");
    Check(destroyClauses(provider) == 1 && destroyClauses(randomOnProvider) == 1,
          "both providers' trigger clauses are torn down");

    // A host that is not the game has no localisation registry: the builder refuses with one line.
    clearPending();
    setSeam(nullptr, nullptr, nullptr);
    Check(registerText("testmod", "defined_text_guard", entries, 1, nullptr, 0) == 1,
          "a provider still records without a stand-in registry");
    buildText();
    Check(PluginLogged("the provider vector is not in this process"),
          "the builder refuses when the game's provider vector is absent, one line naming it");
    clearPending();

    // The text forms: literal text carried as the entry key, a Func<Character,string> callback
    // whose answer replaces the key, a localisation key unchanged, and static/callback fallbacks.
    auto registerTextV2 =
        reinterpret_cast<int (*)(const char*, const char*, const DefinedTextEntrySpecV2*, int,
                                 const char*, void*, void*, int)>(
            GetProcAddress(module, "Ck2NetTest_RegisterDefinedTextV2"));
    auto evaluateText = reinterpret_cast<void* (*)(void*, void*, void*)>(
        GetProcAddress(module, "Ck2NetTest_EvaluateDefinedText"));
    Check(registerTextV2 != nullptr && evaluateText != nullptr,
          "the defined_text V2 and evaluator seams are exported");
    if (registerTextV2 != nullptr && evaluateText != nullptr) {
        clearPending();
        struct V2Vector {
            void* begin;
            void* end;
            void* cap;
        } v2Registry{};
        std::uintptr_t v2ProviderClass[8] = {};
        setSeam(&v2Registry, v2ProviderClass, g_definedTextEntryVtable);
        Check(g_definedTextEvaluateInstalledId == 8825 && g_definedTextEvaluateDetour != nullptr,
              "Load installed the defined_text evaluator detour at CK2AL id 8825");

        int callbackState = 7;
        int fallbackState = 9;
        DefinedTextEntrySpecV2 forms[3] = {};
        forms[0].text = "A kind guest.";
        forms[0].weight = 2;
        forms[1].textBody = reinterpret_cast<void*>(&DefinedTextCallbackAnswer);
        forms[1].textState = &callbackState;
        forms[1].weight = 1;
        forms[2].text = "hearthlight_loc_key";
        forms[2].weight = 3;
        Check(registerTextV2("testmod", "defined_text_forms", forms, 3, "A stranger.", nullptr,
                             nullptr, 0) == 1,
              "a V2 provider with a literal, a callback and a localisation-key entry records");
        DefinedTextEntrySpecV2 fallbackForms[2] = {};
        fallbackForms[0].text = "only_entry";
        fallbackForms[0].weight = 1;
        fallbackForms[1].textBody = reinterpret_cast<void*>(&DefinedTextFallbackAnswer);
        fallbackForms[1].textState = &fallbackState;
        fallbackForms[1].weight = 1;
        Check(registerTextV2("testmod", "defined_text_callback_fallback", fallbackForms, 1,
                             nullptr, reinterpret_cast<void*>(&DefinedTextFallbackAnswer),
                             &fallbackState, 0) == 1,
              "a V2 provider with a callback fallback records");
        Check(registerTextV2("testmod", "defined_text_forms", forms, 3, nullptr, nullptr, nullptr,
                             0) == 0 &&
                  PluginLogged("already declared by this build"),
              "a second declaration of the same provider name still refuses");
        DefinedTextEntrySpecV2 both[1] = {};
        both[0].text = "text";
        both[0].textBody = reinterpret_cast<void*>(&DefinedTextCallbackAnswer);
        both[0].textState = &callbackState;
        Check(registerTextV2("testmod", "defined_text_both", both, 1, nullptr, nullptr, nullptr,
                             0) == 0 &&
                  PluginLogged("names both text and a text callback"),
              "an entry naming both static text and a callback refuses");
        DefinedTextEntrySpecV2 neither[1] = {};
        Check(registerTextV2("testmod", "defined_text_neither", neither, 1, nullptr, nullptr,
                             nullptr, 0) == 0 &&
                  PluginLogged("has neither text nor a text callback"),
              "an entry with neither text nor a callback refuses");

        const int v2Build = buildText();
        Check(v2Build == 2, "the builder consumes both V2 providers");
        Check(v2Registry.begin != nullptr &&
                  static_cast<char*>(v2Registry.end) - static_cast<char*>(v2Registry.begin) ==
                      static_cast<std::ptrdiff_t>(sizeof(void*) * 2),
              "both V2 providers are appended to the registry vector");
        void* formsProvider =
            v2Registry.begin != nullptr ? *static_cast<void**>(v2Registry.begin) : nullptr;
        void* fallbackProvider = v2Registry.begin != nullptr
                                     ? static_cast<void**>(v2Registry.begin)[1]
                                     : nullptr;
        Check(formsProvider != nullptr && fallbackProvider != nullptr,
              "the registry holds both V2 providers");
        if (formsProvider != nullptr && fallbackProvider != nullptr) {
            auto* formsBytes = static_cast<unsigned char*>(formsProvider);
            auto** formEntries = *reinterpret_cast<void***>(formsBytes + 0x30);
            auto** formEntriesEnd = *reinterpret_cast<void***>(formsBytes + 0x38);
            Check(formEntriesEnd - formEntries == 3,
                  "the literal/callback/loc-key provider holds all three entries");
            const std::string firstKey =
                MsStringText(static_cast<unsigned char*>(formEntries[0]) + 0x10);
            const std::string secondKey =
                MsStringText(static_cast<unsigned char*>(formEntries[1]) + 0x10);
            const std::string thirdKey =
                MsStringText(static_cast<unsigned char*>(formEntries[2]) + 0x10);
            Check(firstKey == "A kind guest.",
                  "a literal entry carries its text to the engine entry key");
            Check(secondKey.rfind("__ck2net_defined_text_cb_", 0) == 0,
                  "a callback entry carries a unique marker key for the detour");
            Check(thirdKey == "hearthlight_loc_key",
                  "a localisation-key entry still carries its key unchanged");
            void* fallbackEntry = *reinterpret_cast<void**>(formsBytes + 0x48);
            const std::string staticFallbackKey =
                fallbackEntry != nullptr
                    ? std::string(MsStringText(static_cast<unsigned char*>(fallbackEntry) + 0x10))
                    : std::string();
            Check(staticFallbackKey == "A stranger.",
                  "a static fallback string is the fallback entry's key");
            auto* fallbackBytes = static_cast<unsigned char*>(fallbackProvider);
            void* callbackFallback = *reinterpret_cast<void**>(fallbackBytes + 0x48);
            const std::string fallbackMarkerKey =
                callbackFallback != nullptr
                    ? std::string(MsStringText(static_cast<unsigned char*>(callbackFallback) +
                                               0x10))
                    : std::string();
            Check(fallbackMarkerKey.rfind("__ck2net_defined_text_cb_", 0) == 0,
                  "a callback fallback carries a unique marker key");

            alignas(16) unsigned char context[0x108] = {};
            alignas(16) unsigned char characterBytes[0x1F0] = {};
            void* character = &characterBytes;
            std::memcpy(context + 0x48, &character, sizeof(character));
            std::string out = "stale";
            g_definedTextEvaluateCalls = 0;
            g_definedTextTrampolineIndex = 0;
            evaluateText(formsProvider, &out, context);
            Check(g_definedTextEvaluateCalls == 1 && out == "A kind guest.",
                  "the detour calls the trampoline first and leaves a literal entry's key alone");

            g_definedTextTrampolineIndex = 2;
            out = "stale";
            evaluateText(formsProvider, &out, context);
            Check(out == "hearthlight_loc_key",
                  "a localisation-key entry's key passes through unchanged for the CSV resolver");

            g_definedTextCallbackProbe = DefinedTextCallbackProbe{};
            g_definedTextTrampolineIndex = 1;
            out = "stale";
            evaluateText(formsProvider, &out, context);
            Check(g_definedTextCallbackProbe.calls == 1 &&
                      g_definedTextCallbackProbe.character == character &&
                      g_definedTextCallbackProbe.state == &callbackState &&
                      out == "CALLBACK ANSWER",
                  "the callback entry runs with the entry's scope and its answer replaces the key");

            void* nullCharacter = &g_scopeNullCharacter;
            std::memcpy(context + 0x48, &nullCharacter, sizeof(nullCharacter));
            g_definedTextCallbackProbe = DefinedTextCallbackProbe{};
            out = "stale";
            evaluateText(formsProvider, &out, context);
            Check(g_definedTextCallbackProbe.calls == 1 &&
                      g_definedTextCallbackProbe.character == nullptr &&
                      out == "CALLBACK ANSWER",
                  "the null-character scope is passed to the callback as an empty handle");
            std::memcpy(context + 0x48, &character, sizeof(character));

            g_definedTextCallbackProbe = DefinedTextCallbackProbe{};
            g_definedTextCallbackProbe.fail = 1;
            g_definedTextTrampolineIndex = 1;
            out = "stale";
            evaluateText(formsProvider, &out, context);
            Check(g_definedTextCallbackProbe.calls == 1 && out == "A stranger.",
                  "a failed callback falls back to the provider's static fallback text");
            g_definedTextCallbackProbe = DefinedTextCallbackProbe{};

            g_definedTextFallbackProbe = DefinedTextCallbackProbe{};
            g_definedTextFallbackProbe.answer = "FALLBACK ANSWER";
            g_definedTextTrampolineIndex = -1;
            out = "stale";
            evaluateText(fallbackProvider, &out, context);
            Check(g_definedTextFallbackProbe.calls == 1 &&
                      g_definedTextFallbackProbe.character == character &&
                      out == "FALLBACK ANSWER",
                  "a callback fallback runs with the scope and its answer replaces the key");

            g_definedTextFallbackProbe = DefinedTextCallbackProbe{};
            g_definedTextFallbackProbe.fail = 1;
            out = "stale";
            evaluateText(fallbackProvider, &out, context);
            Check(g_definedTextFallbackProbe.calls == 1 && out.empty(),
                  "a failed callback fallback empties the text without crashing");

            g_definedTextCallbackProbe = DefinedTextCallbackProbe{};
            g_definedTextCallbackProbe.answer = "";
            g_definedTextFallbackProbe = DefinedTextCallbackProbe{};
            g_definedTextFallbackProbe.fail = 1;
            g_definedTextTrampolineIndex = 1;
            out = "stale";
            evaluateText(formsProvider, &out, context);
            Check(g_definedTextCallbackProbe.calls == 1 && out.empty(),
                  "an empty callback answer is carried as empty text rather than a failure");
        }

        // A provider name a shipped provider already holds is refused at build time.
        clearPending();
        struct CollisionVector {
            void* begin;
            void* end;
            void* cap;
        } collisionRegistry{};
        alignas(16) unsigned char shippedProvider[0x58] = {};
        auto setName = [](void* object, const char* name) {
            auto* bytes = static_cast<unsigned char*>(object) + 0x10;
            std::memset(bytes, 0, 0x20);
            const std::size_t size = std::strlen(name);
            std::memcpy(bytes, name, size + 1);
            const std::size_t capacity = 15;
            std::memcpy(bytes + 0x10, &size, sizeof(size));
            std::memcpy(bytes + 0x18, &capacity, sizeof(capacity));
        };
        setName(shippedProvider, "shipped_text");
        void* collisionItem = shippedProvider;
        collisionRegistry.begin = &collisionItem;
        collisionRegistry.end = &collisionItem + 1;
        collisionRegistry.cap = &collisionItem + 1;
        setSeam(&collisionRegistry, v2ProviderClass, g_definedTextEntryVtable);
        DefinedTextEntrySpecV2 collisionEntry[1] = {};
        collisionEntry[0].text = "entry_text";
        Check(registerTextV2("testmod", "shipped_text", collisionEntry, 1, nullptr,
                             nullptr, nullptr, 0) == 1,
              "a provider whose name a shipped provider holds still records");
        buildText();
        Check(collisionRegistry.end == &collisionItem + 1 &&
                  PluginLogged("is already in the localisation registry - refused"),
              "the builder refuses a mod provider that collides with a shipped provider");

        clearPending();
        setSeam(nullptr, nullptr, nullptr);
    }
}

void RunContentManifestTests(HMODULE module) {
    std::printf("\n[content manifest: declared/recorded/applied per kind]\n");
    using namespace ck2net;
    using namespace ck2net::content;

    auto readContent = reinterpret_cast<unsigned char (*)(const char*, void*, int, int*)>(
        GetProcAddress(module, "Ck2NetTest_ReadContent"));
    auto declareContent = reinterpret_cast<int (*)(const char*, const char*, const char*, int,
                                                    int, const DeclaredField*, int)>(
        GetProcAddress(module, "Ck2NetTest_DeclareContent"));
    auto registerBuilding = reinterpret_cast<int (*)(const char*, const char*, int,
                                                     const DeclaredField*, int, void*, void*,
                                                     void*, void*)>(
        GetProcAddress(module, "Ck2NetTest_RegisterBuilding"));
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
    auto traitObject = reinterpret_cast<void* (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_TraitObject"));
    auto contentLookup = reinterpret_cast<int (*)(const char*, const char*, int*)>(
        GetProcAddress(module, "Ck2NetTest_ContentLookup"));
    Check(readContent != nullptr && declareContent != nullptr &&
              registerBuilding != nullptr && applyContent != nullptr &&
              resetApplied != nullptr && clearPending != nullptr &&
              setContentRegistry != nullptr && setContentRva != nullptr &&
              objectiveObject != nullptr && traitObject != nullptr &&
              contentLookup != nullptr,
          "the content manifest seams are exported");
    if (readContent == nullptr || declareContent == nullptr || registerBuilding == nullptr ||
        applyContent == nullptr || resetApplied == nullptr || clearPending == nullptr ||
        setContentRegistry == nullptr || setContentRva == nullptr ||
        objectiveObject == nullptr || traitObject == nullptr || contentLookup == nullptr)
        return;

    clearPending();
    resetApplied();
    setContentRegistry(nullptr);

    int written = 0;
    auto loadManifest = [&](const char* kind, std::vector<unsigned char>& bytes) -> unsigned char {
        bytes.clear();
        int required = 0;
        unsigned char status = readContent(kind, nullptr, 0, &required);
        if (status != 4 || required <= 0) return status;
        bytes.assign(static_cast<std::size_t>(required), 0);
        int got = 0;
        status = readContent(kind, bytes.data(), required, &got);
        if (got != required) return 5;
        return status;
    };
    auto intAt = [](const std::vector<unsigned char>& bytes, std::size_t at) {
        int value = 0;
        if (at + 4 <= bytes.size()) std::memcpy(&value, bytes.data() + at, sizeof(value));
        return value;
    };
    auto stringAt = [](const std::vector<unsigned char>& bytes, int offset) {
        if (offset < 0 || static_cast<std::size_t>(offset) >= bytes.size()) return std::string();
        return std::string(reinterpret_cast<const char*>(bytes.data() + offset));
    };
    struct KindRow {
        int declared = -1;
        int recorded = -1;
        int applied = -1;
        int itemCount = -1;
        int itemsOffset = -1;
        int appendState = -1;
        bool found = false;
    };
    auto findKind = [&](const std::vector<unsigned char>& bytes, const char* canonical,
                        KindRow& row) {
        row = KindRow{};
        if (bytes.size() < 32 || intAt(bytes, 0) != 1 || intAt(bytes, 4) != 32) return;
        const int modCount = intAt(bytes, 8);
        const int modsOffset = intAt(bytes, 12);
        for (int modIndex = 0; modIndex < modCount; ++modIndex) {
            const int modAt = modsOffset + modIndex * 24;
            const int kindCount = intAt(bytes, modAt + 4);
            const int kindsOffset = intAt(bytes, modAt + 8);
            for (int kindIndex = 0; kindIndex < kindCount; ++kindIndex) {
                const int kindAt = kindsOffset + kindIndex * 32;
                if (stringAt(bytes, intAt(bytes, kindAt)) != canonical) continue;
                row.found = true;
                row.declared = intAt(bytes, kindAt + 4);
                row.recorded = intAt(bytes, kindAt + 8);
                row.applied = intAt(bytes, kindAt + 12);
                row.itemCount = intAt(bytes, kindAt + 16);
                row.itemsOffset = intAt(bytes, kindAt + 20);
                row.appendState = intAt(bytes, kindAt + 24);
                return;
            }
        }
    };
    auto firstItem = [&](const std::vector<unsigned char>& bytes, const KindRow& row,
                         std::string& name, int& id, int& stage) {
        name.clear();
        id = -2;
        stage = -1;
        if (!row.found || row.itemCount <= 0) return;
        name = stringAt(bytes, intAt(bytes, static_cast<std::size_t>(row.itemsOffset)));
        id = intAt(bytes, static_cast<std::size_t>(row.itemsOffset) + 4);
        stage = intAt(bytes, static_cast<std::size_t>(row.itemsOffset) + 8);
    };

    {
        std::vector<unsigned char> bytes;
        Check(loadManifest(nullptr, bytes) == 0,
              "an empty manifest answers 0 after the buffer-too-small probe");
        Check(intAt(bytes, 0) == 1 && intAt(bytes, 4) == 32 && intAt(bytes, 8) == 0,
              "the header is version 1, 32 bytes, zero mods");
        Check(intAt(bytes, 20) == 0,
              "appendRan is false before the applier pass has run");
    }

    DeclaredField icon{};
    icon.field = "icon";
    icon.type = static_cast<std::uint32_t>(Ck2NetValueType::Int32);
    icon.integer = 7;
    Check(declareContent("event_modifier", "testmod", "manifest_modifier", 0, 0, &icon, 1) == 1,
          "a declaration is accepted for the append window");
    {
        std::vector<unsigned char> bytes;
        Check(loadManifest(nullptr, bytes) == 0, "the manifest reads after one declaration");
        Check(intAt(bytes, 8) == 1 && intAt(bytes, 20) == 0,
              "one mod is listed and appendRan is still false");
        const int modsOffset = intAt(bytes, 12);
        Check(stringAt(bytes, intAt(bytes, modsOffset)) == "testmod",
              "the mod is named testmod");
        Check(intAt(bytes, modsOffset + 4) == 41,
              "the unfiltered manifest lists all forty-one content kinds");
        KindRow row;
        findKind(bytes, "event_modifiers", row);
        Check(row.found && row.declared == 1 && row.recorded == 1 && row.applied == 0,
              "before the append the kind is declared=1 recorded=1 applied=0");
        Check(row.appendState == 1, "its append state is not_run (1)");
        std::string name;
        int id = 0;
        int stage = 0;
        firstItem(bytes, row, name, id, stage);
        Check(name == "manifest_modifier" && id == -1 && stage == 2,
              "its item carries the name, id -1 and stage recorded (2)");
    }

    // The append runs without a game registry: the kind is refused, so applied stays 0 while
    // recorded is 1 and appendRan is true - the honest recorded != applied case.
    applyContent();
    {
        std::vector<unsigned char> bytes;
        Check(loadManifest(nullptr, bytes) == 0, "the manifest reads after a refused append");
        Check(intAt(bytes, 20) == 1, "appendRan is true after ApplyAll ran");
        KindRow row;
        findKind(bytes, "event_modifiers", row);
        Check(row.found && row.declared == 1 && row.recorded == 1 && row.applied == 0,
              "a refused kind keeps recorded=1 and applied=0");
        Check(row.appendState == 3, "its append state is refused (3)");
        std::string name;
        int id = 0;
        int stage = 0;
        firstItem(bytes, row, name, id, stage);
        Check(stage == 2, "the item stays at stage recorded (2), never applied");
    }

    // The real applier with the modifier stand-in: applied becomes 1 and the item stage 3.
    ResetEventModifierStandIn();
    setContentRegistry(EventModifierStandInSlot());
    clearPending();
    resetApplied();
    Check(declareContent("event_modifier", "testmod", "manifest_applied", 0, 0, &icon, 1) == 1,
          "a declaration for the successful append is accepted");
    applyContent();
    {
        std::vector<unsigned char> bytes;
        Check(loadManifest(nullptr, bytes) == 0, "the manifest reads after an applied append");
        KindRow row;
        findKind(bytes, "event_modifiers", row);
        Check(row.found && row.declared == 1 && row.recorded == 1 && row.applied == 1,
              "an appended kind reports declared=recorded=applied=1");
        Check(row.appendState == 2, "its append state is appended (2)");
        std::string name;
        int id = 0;
        int stage = 0;
        firstItem(bytes, row, name, id, stage);
        Check(name == "manifest_applied" && stage == 3,
              "the item carries stage applied (3)");
    }
    {
        std::vector<unsigned char> bytes;
        Check(loadManifest("events", bytes) == 0, "a kind filter answers 0");
        Check(intAt(bytes, 8) == 1, "the filtered manifest still lists the mod");
        const int modsOffset = intAt(bytes, 12);
        Check(intAt(bytes, modsOffset + 4) == 1, "the kind filter keeps exactly one kind row");
        KindRow row;
        findKind(bytes, "events", row);
        Check(row.found && row.declared == 0 && row.recorded == 0 && row.applied == 0 &&
                  row.appendState == 0,
              "an unfilled direct kind row is zero with append state not_applicable (0)");
        Check(loadManifest("event_modifier", bytes) == 0, "the singular alias is accepted");
        findKind(bytes, "event_modifiers", row);
        Check(row.found && row.declared == 1 && row.applied == 1,
              "the alias filters to the canonical event_modifiers row");
        Check(loadManifest("bogus_kind", bytes) == 6, "an unknown kind answers 6");
    }

    // A declaration refused at registration is declared only: recorded and applied stay 0.
    clearPending();
    resetApplied();
    setContentRegistry(nullptr);
    Check(registerBuilding("guard_mod", "manifest_bldg", 0, nullptr, 0, nullptr, nullptr, nullptr,
                           nullptr) == 0,
          "a building declaration outside the game image is refused");
    {
        std::vector<unsigned char> bytes;
        Check(loadManifest("buildings", bytes) == 0, "the manifest reads after a refused "
                                                     "declaration");
        KindRow row;
        findKind(bytes, "buildings", row);
        Check(row.found && row.declared == 1 && row.recorded == 0 && row.applied == 0,
              "a refused registration is declared=1 recorded=0 applied=0");
        Check(row.appendState == 1, "and its append state is not_run (1)");
        std::string name;
        int id = 0;
        int stage = 0;
        firstItem(bytes, row, name, id, stage);
        Check(name == "manifest_bldg" && stage == 1,
              "its item carries the name and stage declared (1)");
    }

    // A job_action declaration is in the content manifest under the job_actions family and
    // answers both the canonical family filter and its singular alias.
    clearPending();
    resetApplied();
    setContentRegistry(nullptr);
    Check(declareContent("job_action", "testmod", "manifest_action", 0, 0, nullptr, 0) == 1,
          "a job_action declaration is accepted for the append window");
    {
        std::vector<unsigned char> bytes;
        Check(loadManifest("job_actions", bytes) == 0 &&
                  loadManifest("job_action", bytes) == 0,
              "the job_actions canonical name and job_action alias both filter");
        KindRow row;
        findKind(bytes, "job_actions", row);
        Check(row.found && row.declared == 1 && row.recorded == 1 && row.applied == 0,
              "the manifest lists job_actions with the declared and recorded declaration");
        std::string name;
        int id = 0;
        int stage = 0;
        firstItem(bytes, row, name, id, stage);
        Check(name == "manifest_action" && stage == 2,
              "the job_action item carries its name and stage recorded (2)");
    }

    // A council_position declaration is in the content manifest under council_positions and
    // answers both the canonical family filter and its singular alias.
    clearPending();
    resetApplied();
    setContentRegistry(nullptr);
    Check(declareContent("council_position", "testmod", "manifest_position", 0, 0, nullptr, 0) ==
              1,
          "a council_position declaration is accepted for the append window");
    {
        std::vector<unsigned char> bytes;
        Check(loadManifest("council_positions", bytes) == 0 &&
                  loadManifest("council_position", bytes) == 0,
              "the council_positions canonical name and council_position alias both filter");
        KindRow row;
        findKind(bytes, "council_positions", row);
        Check(row.found && row.declared == 1 && row.recorded == 1 && row.applied == 0,
              "the manifest lists council_positions with the declared and recorded declaration");
        std::string name;
        int id = 0;
        int stage = 0;
        firstItem(bytes, row, name, id, stage);
        Check(name == "manifest_position" && stage == 2,
              "the council_position item carries its name and stage recorded (2)");
    }

    // A mercenary declaration is in the content manifest under mercenaries and answers both the
    // canonical family filter and its singular alias.
    clearPending();
    resetApplied();
    setContentRegistry(nullptr);
    Check(declareContent("mercenary", "testmod", "manifest_merc", 0, 0, nullptr, 0) == 1,
          "a mercenary declaration is accepted for the append window");
    {
        std::vector<unsigned char> bytes;
        Check(loadManifest("mercenaries", bytes) == 0 &&
                  loadManifest("mercenary", bytes) == 0,
              "the mercenaries canonical name and mercenary alias both filter");
        KindRow row;
        findKind(bytes, "mercenaries", row);
        Check(row.found && row.declared == 1 && row.recorded == 1 && row.applied == 0,
              "the manifest lists mercenaries with the declared and recorded declaration");
        std::string name;
        int id = 0;
        int stage = 0;
        firstItem(bytes, row, name, id, stage);
        Check(name == "manifest_merc" && stage == 2,
              "the mercenary item carries its name and stage recorded (2)");
    }

    // A government declaration is in the content manifest under governments and answers both the
    // canonical family filter and its singular alias; the descriptor row makes a refused append
    // report appendState refused (3) instead of the 0 a descriptor-less row answers.
    clearPending();
    resetApplied();
    setContentRegistry(nullptr);
    Check(declareContent("government", "testmod", "manifest_gov", 0, 0, nullptr, 0) == 1,
          "a government declaration is accepted for the append window");
    {
        std::vector<unsigned char> bytes;
        Check(loadManifest("governments", bytes) == 0 &&
                  loadManifest("government", bytes) == 0,
              "the governments canonical name and government alias both filter");
        KindRow row;
        findKind(bytes, "governments", row);
        Check(row.found && row.declared == 1 && row.recorded == 1 && row.applied == 0,
              "the manifest lists governments with the declared and recorded declaration");
        std::string name;
        int id = 0;
        int stage = 0;
        firstItem(bytes, row, name, id, stage);
        Check(name == "manifest_gov" && stage == 2,
              "the government item carries its name and stage recorded (2)");
    }
    applyContent();
    {
        std::vector<unsigned char> bytes;
        Check(loadManifest("governments", bytes) == 0, "the government manifest reads after apply");
        KindRow row;
        findKind(bytes, "governments", row);
        Check(row.found && row.appendState == 3,
              "the governments row is backed by the government descriptor (a refused append "
              "reports refused state 3)");
    }

    // The culture_group, culture, religion_group, religion and religion_modifier declarations
    // each land in the manifest under their own canonical family and answer their singular alias.
    clearPending();
    resetApplied();
    setContentRegistry(nullptr);
    Check(declareContent("culture_group", "testmod", "manifest_culture_group", 0, 0, nullptr, 0) ==
                  1 &&
              declareContent("culture", "testmod", "manifest_culture", 0, 0, nullptr, 0) == 1 &&
              declareContent("religion_group", "testmod", "manifest_religion_group", 0, 0,
                             nullptr, 0) == 1 &&
              declareContent("religion", "testmod", "manifest_religion", 0, 0, nullptr, 0) == 1 &&
              declareContent("religion_modifier", "testmod", "manifest_religion_modifier", 0, 0,
                             nullptr, 0) == 1,
          "the culture and religion declarations are accepted for the append window");
    {
        std::vector<unsigned char> bytes;
        Check(loadManifest(nullptr, bytes) == 0, "the manifest reads after culture/religion");
        const char* const canonicals[] = {"culture_groups", "cultures", "religion_groups",
                                          "religions", "religion_modifiers"};
        const char* const aliases[] = {"culture_group", "culture", "religion_group",
                                       "religion", "religion_modifier"};
        const char* const names[] = {"manifest_culture_group", "manifest_culture",
                                     "manifest_religion_group", "manifest_religion",
                                     "manifest_religion_modifier"};
        for (int index = 0; index < 5; ++index) {
            Check(loadManifest(canonicals[index], bytes) == 0 &&
                      loadManifest(aliases[index], bytes) == 0,
                  "the canonical culture/religion name and its singular alias both filter");
            KindRow row;
            findKind(bytes, canonicals[index], row);
            Check(row.found && row.declared == 1 && row.recorded == 1 && row.applied == 0,
                  "the manifest lists the culture/religion kind with its declaration");
            std::string name;
            int id = 0;
            int stage = 0;
            firstItem(bytes, row, name, id, stage);
            Check(name == names[index] && stage == 2,
                  "the culture/religion item carries its name and stage recorded (2)");
        }
    }

    // A content reference by (kind, name): a trait declaration records its assigned ordinal in
    // the ledger and ContentLookup answers it only after the content window; a refused
    // declaration leaves the reference unresolved.
    {
        ResetTraitStandIn();
        void* brave = SeedTraitStandIn("brave", 1);
        Check(brave != nullptr, "reference: the shipped trait seeds");
        setContentRegistry(TraitStandInSlot());
        clearPending();
        resetApplied();
        int outId = 0;
        Check(declareContent("trait", "testmod", "reference_trait", 5, 1, nullptr, 0) == 1,
              "reference: a trait declaration records for the window");
        Check(contentLookup("trait", "reference_trait", &outId) == 0 && outId == -1,
              "reference: before the content window the reference answers pending with id -1");
        applyContent();
        void* declared = FindTraitStandIn("reference_trait");
        Check(declared != nullptr, "reference: the trait was appended at the window");
        outId = 0;
        Check(contentLookup("trait", "reference_trait", &outId) == 1 && outId == 2,
              "reference: after the window the reference answers the trait's assigned ordinal 2");
        {
            std::vector<unsigned char> bytes;
            Check(loadManifest("traits", bytes) == 0, "reference: the trait manifest reads");
            KindRow row;
            findKind(bytes, "traits", row);
            Check(row.found && row.declared == 1 && row.recorded == 1 && row.applied == 1,
                  "reference: the traits row reports declared=recorded=applied=1");
            std::string name;
            int id = -1;
            int stage = 0;
            firstItem(bytes, row, name, id, stage);
            Check(name == "reference_trait" && id == 2 && stage == 3,
                  "reference: the manifest item carries the assigned trait ordinal 2 at stage "
                  "applied");
        }
        outId = 0;
        Check(contentLookup("trait", "brave", &outId) == 1 && outId == 1,
              "reference: a shipped trait resolves by name after the window with its id");
        Check(contentLookup("trait", "no_such_trait", &outId) == 2,
              "reference: an unknown name answers unresolved after the window");
        Check(contentLookup("bogus_kind", "brave", &outId) == 6 &&
                  contentLookup("trait", nullptr, &outId) == 6 &&
                  contentLookup("trait", "brave", nullptr) == 6,
              "reference: an unknown kind or missing argument answers 6");

        // A later refused duplicate declaration leaves a declared/recorded row under the same
        // name; it must not shadow the earlier applied row.
        resetApplied();
        Check(declareContent("trait", "othermod", "reference_trait", 7, 1, nullptr, 0) == 1,
              "reference: a duplicate declaration by another mod records for the window");
        applyContent();
        outId = 0;
        Check(contentLookup("trait", "reference_trait", &outId) == 1 && outId == 2,
              "reference: a later refused duplicate does not shadow the applied declaration");

        clearPending();
        resetApplied();
        Check(declareContent("trait", "testmod", "refused_reference", 6, 0, nullptr, 0) == 1,
              "reference: a trait declaration without Order records");
        applyContent();
        outId = 0;
        Check(contentLookup("trait", "refused_reference", &outId) == 2 && outId == -1,
              "reference: a refused declaration leaves the reference unresolved");
        {
            std::vector<unsigned char> bytes;
            Check(loadManifest("traits", bytes) == 0,
                  "reference: the manifest reads after the refused declaration");
            KindRow row;
            findKind(bytes, "traits", row);
            std::string name;
            int id = 0;
            int stage = 0;
            firstItem(bytes, row, name, id, stage);
            Check(name == "refused_reference" && id == -1 && stage == 2,
                  "reference: the refused item stays at stage recorded with id -1");
        }
        clearPending();
        resetApplied();
        setContentRegistry(nullptr);
        ResetTraitStandIn();
    }

    // Same-window references: an objective lists a trait declared in the same window. The
    // objective kind appends before the trait kind in kKinds order, so the trait-list write is
    // deferred until every kind has appended and then resolves the trait's assigned ordinal.
    {
        ResetObjectiveStandIn();
        ResetTraitStandIn();
        SeedTraitStandIn("brave", 1);
        setContentRegistry(ObjectiveStandInSlot());
        setContentRva(0x1667540u, TraitStandInSlot());
        clearPending();
        resetApplied();
        const std::size_t logMark = g_pluginLog.size();

        const char* traitItems[2] = {"window_trait", "brave"};
        DeclaredField objectiveFields[2] = {};
        objectiveFields[0].field = "type";
        objectiveFields[0].type = static_cast<std::uint32_t>(Ck2NetValueType::Int32);
        objectiveFields[0].integer = 0;
        objectiveFields[1].field = "potential_traits";
        objectiveFields[1].type = static_cast<std::uint32_t>(Ck2NetValueType::StringList);
        objectiveFields[1].items = traitItems;
        objectiveFields[1].itemCount = 2;
        Check(declareContent("objective", "testmod", "obj_window_refs", 1, 1, objectiveFields,
                             2) == 1,
              "same-window: the objective declaration records in the same window");
        Check(declareContent("trait", "testmod", "window_trait", 5, 1, nullptr, 0) == 1,
              "same-window: the trait declaration records in the same window");
        applyContent();

        void* objective = objectiveObject("obj_window_refs");
        void* declaredTrait = traitObject("window_trait");
        int outId = 0;
        Check(declaredTrait != nullptr &&
                  contentLookup("trait", "window_trait", &outId) == 1 && outId == 2,
              "same-window: the trait appended with ordinal 2 after the seeded trait");
        auto vectorCount = [](void* object, std::size_t offset) {
            if (object == nullptr) return -1;
            auto* base = static_cast<unsigned char*>(object) + offset;
            unsigned char* begin = nullptr;
            unsigned char* end = nullptr;
            std::memcpy(&begin, base + 0, sizeof(begin));
            std::memcpy(&end, base + 8, sizeof(end));
            if (begin == nullptr || end == nullptr || end < begin) return 0;
            return static_cast<int>((end - begin) / 4);
        };
        auto vectorAt = [](void* object, std::size_t offset, int index) {
            auto* base = static_cast<unsigned char*>(object) + offset;
            unsigned char* begin = nullptr;
            std::memcpy(&begin, base + 0, sizeof(begin));
            std::int32_t value = 0;
            if (begin == nullptr || index < 0) return value;
            std::memcpy(&value, begin + static_cast<std::size_t>(index) * 4, 4);
            return value;
        };
        Check(objective != nullptr && ObjectiveStandInCount(0x00) == 2 &&
                  vectorCount(objective, 0x408) == 2 && vectorAt(objective, 0x408, 0) == 2 &&
                  vectorAt(objective, 0x408, 1) == 1,
              "same-window: the objective's trait vector holds the declared trait's ordinal 2 "
              "and the shipped trait's ordinal 1");
        bool refusalLine = false;
        for (std::size_t index = logMark; index < g_pluginLog.size(); ++index) {
            const std::string& line = g_pluginLog[index];
            if (line.find("does not resolve") != std::string::npos ||
                line.find("refused") != std::string::npos ||
                line.find("skipped") != std::string::npos ||
                line.find("could not") != std::string::npos)
                refusalLine = true;
        }
        Check(!refusalLine,
              "same-window: no refusal line for a trait declared in the same window");

        clearPending();
        resetApplied();
        setContentRegistry(nullptr);
        ResetObjectiveStandIn();
        ResetTraitStandIn();
    }

    clearPending();
    resetApplied();
    setContentRegistry(nullptr);
    ResetEventModifierStandIn();
}


namespace {

struct ReadProbeField {
    std::string name;
    int type = 0;
    long long integer = 0;
    bool hasText = false;
    std::string text;
    std::vector<std::string> items;
};

std::string ReadProbeText(const std::vector<unsigned char>& buffer, std::int32_t offset) {
    if (offset < 0 || static_cast<std::size_t>(offset) >= buffer.size()) return "";
    const char* text = reinterpret_cast<const char*>(buffer.data() + offset);
    return std::string(text);
}

std::vector<ReadProbeField> ParseReadProbeFields(const void* data, int size) {
    std::vector<ReadProbeField> fields;
    if (data == nullptr || size < 16) return fields;
    const unsigned char* bytes = static_cast<const unsigned char*>(data);
    const std::vector<unsigned char> buffer(bytes, bytes + size);
    std::int32_t version = 0, headerSize = 0, fieldCount = 0;
    std::memcpy(&version, bytes + 0, 4);
    std::memcpy(&headerSize, bytes + 4, 4);
    std::memcpy(&fieldCount, bytes + 8, 4);
    if (version != 1 || headerSize != 16 || fieldCount < 0) return fields;
    for (int index = 0; index < fieldCount; ++index) {
        const std::size_t record = 16 + static_cast<std::size_t>(index) * 32;
        if (record + 32 > buffer.size()) break;
        ReadProbeField field;
        std::int32_t nameOffset = 0, type = 0, textOffset = -1, itemsOffset = -1, itemCount = 0;
        std::memcpy(&nameOffset, bytes + record + 0, 4);
        std::memcpy(&type, bytes + record + 4, 4);
        std::memcpy(&field.integer, bytes + record + 8, 8);
        std::memcpy(&textOffset, bytes + record + 16, 4);
        std::memcpy(&itemsOffset, bytes + record + 20, 4);
        std::memcpy(&itemCount, bytes + record + 24, 4);
        field.name = ReadProbeText(buffer, nameOffset);
        field.type = type;
        if (textOffset >= 0) {
            field.hasText = true;
            field.text = ReadProbeText(buffer, textOffset);
        }
        for (int item = 0; item < itemCount; ++item) {
            const std::size_t cell = static_cast<std::size_t>(itemsOffset) +
                                     static_cast<std::size_t>(item) * 4;
            if (itemsOffset < 0 || cell + 4 > buffer.size()) break;
            std::int32_t at = 0;
            std::memcpy(&at, bytes + cell, 4);
            field.items.push_back(ReadProbeText(buffer, at));
        }
        fields.push_back(std::move(field));
    }
    return fields;
}

const ReadProbeField* ProbeFieldNamed(const std::vector<ReadProbeField>& fields,
                                      const char* name) {
    for (const ReadProbeField& field : fields) {
        if (field.name == name) return &field;
    }
    return nullptr;
}

template <typename T>
T ProbeRead(const void* object, std::size_t offset) {
    T value{};
    std::memcpy(&value, static_cast<const unsigned char*>(object) + offset, sizeof(T));
    return value;
}

}  // namespace

void RunContentOverrideTests(HMODULE module) {
    using namespace ck2net;
    using namespace ck2net::content;
    std::printf("\n[content override: generic read, prefill values and list replace]\n");

    auto readContentFields = reinterpret_cast<int (*)(const char*, const char*, void*, int, int*)>(
        GetProcAddress(module, "Ck2NetTest_ReadContentFields"));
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
    auto buildingObject = reinterpret_cast<void* (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_BuildingObject"));
    auto traitObject = reinterpret_cast<void* (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_TraitObject"));
    Check(readContentFields != nullptr && declareContent != nullptr &&
              applyContent != nullptr && resetApplied != nullptr &&
              clearPending != nullptr && setContentRegistry != nullptr &&
              buildingObject != nullptr && traitObject != nullptr,
          "the content override seams are exported");
    if (readContentFields == nullptr || declareContent == nullptr || applyContent == nullptr ||
        resetApplied == nullptr || clearPending == nullptr || setContentRegistry == nullptr ||
        buildingObject == nullptr || traitObject == nullptr)
        return;

    // The descriptor predicate: which field rows the generic read returns.
    {
        const Ck2NetFieldDesc* prerequisites = nullptr;
        const Ck2NetFieldDesc* traitPotential = nullptr;
        for (std::uint32_t index = 0; index < building::kKind.fieldCount; ++index) {
            const Ck2NetFieldDesc& field = building::kKind.fields[index];
            if (std::strcmp(field.script, "prerequisites") == 0) prerequisites = &field;
        }
        for (std::uint32_t index = 0; index < trait::kKind.fieldCount; ++index) {
            const Ck2NetFieldDesc& field = trait::kKind.fields[index];
            if (std::strcmp(field.script, "potential") == 0) traitPotential = &field;
        }
        std::uint32_t width = 0;
        Check(prerequisites != nullptr &&
                  FieldReadable(building::kKind, *prerequisites, width) && width == 0x18u,
              "read predicate: a string-list field is readable with its 0x18 header width");
        Check(traitPotential != nullptr &&
                  !FieldReadable(trait::kKind, *traitPotential, width),
              "read predicate: a clause field is not readable");
        const Ck2NetFieldDesc* onlyRulers = nullptr;
        const Ck2NetFieldDesc* vassalOpinion = nullptr;
        for (std::uint32_t index = 0; index < law::kKind.fieldCount; ++index) {
            const Ck2NetFieldDesc& field = law::kKind.fields[index];
            if (std::strcmp(field.script, "only_rulers") == 0) onlyRulers = &field;
            if (std::strcmp(field.script, "vassal_opinion") == 0) vassalOpinion = &field;
        }
        Check(onlyRulers != nullptr && !FieldReadable(law::kKind, *onlyRulers, width) &&
                  vassalOpinion != nullptr && FieldReadable(law::kKind, *vassalOpinion, width) &&
                  width == 4u,
              "read predicate: a constant-int32 mode word is not readable, a plain int field is");
        const Ck2NetFieldDesc* hiddenFromOthers = nullptr;
        const Ck2NetFieldDesc* childAlias = nullptr;
        const Ck2NetFieldDesc* opposites = nullptr;
        for (std::uint32_t index = 0; index < trait::kKind.fieldCount; ++index) {
            const Ck2NetFieldDesc& field = trait::kKind.fields[index];
            if (std::strcmp(field.script, "hidden_from_others") == 0)
                hiddenFromOthers = &field;
            if (std::strcmp(field.script, "child_compliment_adj") == 0) childAlias = &field;
            if (std::strcmp(field.script, "opposites") == 0) opposites = &field;
        }
        Check(hiddenFromOthers != nullptr &&
                  FieldReadable(trait::kKind, *hiddenFromOthers, width) && width == 4u &&
                  childAlias != nullptr && FieldReadable(trait::kKind, *childAlias, width) &&
                  width == 0x20u &&
                  opposites != nullptr && !FieldReadable(trait::kKind, *opposites, width),
              "read predicate: width-0 visibility and string aliases are readable at their slot, "
              "an action list is not");
    }

    // Building: read the seeded object's fields; scalar RMW writes, prerequisite list changes
    // are refused on an existing building (the resolved pointer vector would go stale).
    {
        const std::size_t savedNames = g_buildingNames.size();
        const int savedConstructs = g_buildingConstructs;
        const int savedPrepares = g_buildingPrepares;
        const int savedFinalises = g_buildingFinalises;
        void* savedLast = g_lastBuildingObject;
        setContentRegistry(BuildingRegistrySlot());
        ResetContentStringListStandIn();
        clearPending();
        resetApplied();

        alignas(16) unsigned char existing[0x7a8] = {};
        std::string name("override_wall");
        StandInBuildingCtor(existing, &name, 7, 1);
        g_buildingNames.push_back("ca_wall_1");
        g_buildingNames.push_back("ca_wall_2");
        g_buildingNames.push_back("ca_wall_3");
        const int constructsAfterSeed = g_buildingConstructs;
        std::int32_t gold = 5000;
        std::int32_t buildTime = 77;
        std::memcpy(existing + 0x46c, &gold, sizeof(gold));
        std::memcpy(existing + 0x478, &buildTime, sizeof(buildTime));
        new (existing + 0x440) std::string("OLD_DESC");
        alignas(16) unsigned char listStorage[0x20 * 4] = {};
        new (listStorage) std::string("ca_wall_1");
        new (listStorage + 0x20) std::string("ca_wall_2");
        void* listBegin = listStorage;
        void* listEnd = listStorage + 0x40;
        void* listCap = listStorage + 0x80;
        std::memcpy(existing + 0x690, &listBegin, sizeof(listBegin));
        std::memcpy(existing + 0x698, &listEnd, sizeof(listEnd));
        std::memcpy(existing + 0x6a0, &listCap, sizeof(listCap));

        int required = 0;
        unsigned char small[4] = {};
        unsigned char* smallPtr = small;
        Check(readContentFields("building", "override_wall", smallPtr, 4, &required) == 4 &&
                  required > 16,
              "read: a buffer too small answers 4 with the required byte count");
        std::vector<unsigned char> buffer(static_cast<std::size_t>(required));
        Check(readContentFields("building", "override_wall", buffer.data(), required,
                                &required) == 0,
              "read: the seeded building reads into the buffer");
        const std::vector<ReadProbeField> fields = ParseReadProbeFields(buffer.data(), required);
        const ReadProbeField* goldField = ProbeFieldNamed(fields, "gold_cost");
        const ReadProbeField* timeField = ProbeFieldNamed(fields, "build_time");
        const ReadProbeField* descField = ProbeFieldNamed(fields, "desc");
        const ReadProbeField* listField = ProbeFieldNamed(fields, "prerequisites");
        Check(goldField != nullptr && goldField->type == 1 && goldField->integer == 5000 &&
                  timeField != nullptr && timeField->integer == 77 &&
                  descField != nullptr && descField->type == 10 && descField->hasText &&
                  descField->text == "OLD_DESC" &&
                  listField != nullptr && listField->type == 6 &&
                  listField->items.size() == 2 && listField->items[0] == "ca_wall_1" &&
                  listField->items[1] == "ca_wall_2",
              "read: scalar, string and string-list values come back at their declared offsets");
        Check(ProbeFieldNamed(fields, "potential") == nullptr &&
                  ProbeFieldNamed(fields, "upgrades_from") != nullptr,
              "read: the clause field is absent and the plain-string field is present");
        Check(readContentFields("building", "not_seeded", buffer.data(), required, &required) == 1,
              "read: a name with no existing definition answers 1");
        Check(readContentFields("not_a_kind", "override_wall", buffer.data(), required,
                                &required) == 6 &&
                  readContentFields("building", nullptr, buffer.data(), required, &required) == 6,
              "read: an unknown kind or missing name answers 6");

        // Scalar read-modify-write: gold_cost changes, build_time and the list stay.
        DeclaredField scalarFields[2] = {};
        scalarFields[0].field = "holding_type";
        scalarFields[0].type = static_cast<std::uint32_t>(Ck2NetValueType::Enum);
        scalarFields[0].integer = ProbeRead<std::int32_t>(existing, 0x480);
        scalarFields[1].field = "gold_cost";
        scalarFields[1].type = static_cast<std::uint32_t>(Ck2NetValueType::Int32);
        scalarFields[1].integer = 5500;
        Check(declareContent("building", "testmod", "override_wall", 100, 1, scalarFields, 2) == 1,
              "override: a declaration with the scalar read-modify-write fields records");
        applyContent();
        std::int32_t dropped = 0;
        std::memcpy(&dropped, existing + 0x46c, sizeof(dropped));
        std::memcpy(&buildTime, existing + 0x478, sizeof(buildTime));
        void* endAfterScalar = nullptr;
        std::memcpy(&endAfterScalar, existing + 0x698, sizeof(endAfterScalar));
        Check(dropped == 5500 && buildTime == 77 && endAfterScalar == listEnd &&
                  std::string(MsStringText(listStorage)) == "ca_wall_1",
              "override: gold_cost lands, untouched build_time and the list stay");
        Check(g_buildingConstructs == constructsAfterSeed &&
                  buildingObject("override_wall") == existing &&
                  g_buildingPrepares == savedPrepares && g_buildingFinalises == savedFinalises,
              "override: the existing building is written, nothing constructed or finalised");

        // A prerequisite list change on an existing building is refused before the write.
        clearPending();
        resetApplied();
        const char* changed[1] = {"ca_wall_3"};
        DeclaredField listFields[2] = {};
        listFields[0] = scalarFields[0];
        listFields[1].field = "prerequisites";
        listFields[1].type = static_cast<std::uint32_t>(Ck2NetValueType::StringList);
        listFields[1].items = changed;
        listFields[1].itemCount = 1;
        Check(declareContent("building", "testmod", "override_wall", 101, 1, listFields, 2) == 1,
              "override: a prerequisite change on an existing building records");
        applyContent();
        std::memcpy(&endAfterScalar, existing + 0x698, sizeof(endAfterScalar));
        Check(PluginLogged("field 'prerequisites' cannot change on an existing building") &&
                  endAfterScalar == listEnd && std::string(MsStringText(listStorage)) == "ca_wall_1",
              "override: changing prerequisites on an existing building is one refusal line and "
              "leaves the list untouched");

        clearPending();
        resetApplied();
        DeclaredField notIfFields[2] = {};
        notIfFields[0] = scalarFields[0];
        notIfFields[1] = listFields[1];
        notIfFields[1].field = "not_if_x_exists";
        Check(declareContent("building", "testmod", "override_wall", 102, 1, notIfFields, 2) == 1,
              "override: a not_if_x_exists change on an existing building records");
        applyContent();
        Check(PluginLogged("field 'not_if_x_exists' cannot change on an existing building"),
              "override: changing not_if_x_exists on an existing building is one refusal line");

        clearPending();
        resetApplied();
        setContentRegistry(nullptr);
        ResetContentStringListStandIn();
        g_buildingNames.resize(savedNames);
        g_lastBuildingObject = savedLast;
        g_buildingConstructs = savedConstructs;
        g_buildingPrepares = savedPrepares;
        g_buildingFinalises = savedFinalises;
    }

    // String-list replace on an existing object through a synthetic descriptor: the building kind
    // refuses its own prerequisite lists, so probe the generic list writer with that same field row.
    {
        auto setContentKinds = reinterpret_cast<int (*)(const Ck2NetKindDesc* const*, int)>(
            GetProcAddress(module, "Ck2NetTest_SetContentKinds"));
        Check(setContentKinds != nullptr, "the synthetic content-kind seam is exported");
        if (setContentKinds != nullptr) {
            const Ck2NetFieldDesc* prereqRow = nullptr;
            for (std::uint32_t index = 0; index < building::kKind.fieldCount; ++index) {
                if (std::strcmp(building::kKind.fields[index].script, "prerequisites") == 0)
                    prereqRow = &building::kKind.fields[index];
            }
            Ck2NetFieldDesc listField = prereqRow != nullptr ? *prereqRow : Ck2NetFieldDesc{};
            Ck2NetKindDesc listKind = building::kKind;
            listKind.kind = "probe_list";
            listKind.ctorArgs = "$name,$ordinal";
            listKind.fields = &listField;
            listKind.fieldCount = 1;
            const Ck2NetKindDesc* kinds[1] = {&listKind};

            const std::size_t savedNames = g_buildingNames.size();
            const int savedConstructs = g_buildingConstructs;
            const int savedPrepares = g_buildingPrepares;
            const int savedFinalises = g_buildingFinalises;
            void* savedLast = g_lastBuildingObject;
            setContentRegistry(BuildingRegistrySlot());
            ResetContentStringListStandIn();
            clearPending();
            resetApplied();
            setContentKinds(kinds, 1);

            alignas(16) unsigned char existing[0x7a8] = {};
            std::string name("override_list");
            StandInBuildingCtor(existing, &name, 7, 1);
            g_buildingNames.push_back("changed_first");
            g_buildingNames.push_back("attempted_new_value");
            const int constructsAfterSeed = g_buildingConstructs;
            alignas(16) unsigned char listStorage[0x20 * 4] = {};
            new (listStorage) std::string("keep_short");
            new (listStorage + 0x20) std::string("long_heap_allocated_tail_one");
            new (listStorage + 0x40) std::string("long_heap_allocated_tail_two");
            void* listBegin = listStorage;
            void* listEnd = listStorage + 0x60;
            void* listCap = listStorage + 0x80;
            std::memcpy(existing + 0x690, &listBegin, sizeof(listBegin));
            std::memcpy(existing + 0x698, &listEnd, sizeof(listEnd));
            std::memcpy(existing + 0x6a0, &listCap, sizeof(listCap));
            g_missingEngineStringDestroy = false;
            g_engineStringDestroyCalls = 0;

            const char* shrunk[1] = {"changed_first"};
            DeclaredField shrink[1] = {};
            shrink[0].field = "prerequisites";
            shrink[0].type = static_cast<std::uint32_t>(Ck2NetValueType::StringList);
            shrink[0].items = shrunk;
            shrink[0].itemCount = 1;
            Check(declareContent("probe_list", "testmod", "override_list", 10, 1, shrink, 1) == 1,
                  "list probe: a shrink declaration on an existing object records");
            applyContent();
            void* newEnd = nullptr;
            std::memcpy(&newEnd, existing + 0x698, sizeof(newEnd));
            const std::size_t countAfter =
                static_cast<std::size_t>(static_cast<unsigned char*>(newEnd) - listStorage) / 0x20;
            Check(countAfter == 1 && std::string(MsStringText(listStorage)) == "changed_first" &&
                      g_engineStringDestroyCalls == 2,
                  "list probe: shrink updates the kept element, drops two tail elements and "
                  "calls the destructor once per dropped element");
            Check(g_buildingConstructs == constructsAfterSeed &&
                      buildingObject("override_list") == existing,
                  "list probe: the existing object is written, nothing constructed");

            // Unresolved destructor: refusal comes before the kept element is touched.
            clearPending();
            resetApplied();
            alignas(16) unsigned char existing2[0x7a8] = {};
            std::string name2("override_miss");
            StandInBuildingCtor(existing2, &name2, 8, 1);
            alignas(16) unsigned char listStorage2[0x20 * 4] = {};
            new (listStorage2) std::string("KEPT_LONG_VALUE_BEFORE");
            new (listStorage2 + 0x20) std::string("TAIL_LONG_VALUE_DROP");
            void* begin2 = listStorage2;
            void* end2 = listStorage2 + 0x40;
            void* cap2 = listStorage2 + 0x80;
            std::memcpy(existing2 + 0x690, &begin2, sizeof(begin2));
            std::memcpy(existing2 + 0x698, &end2, sizeof(end2));
            std::memcpy(existing2 + 0x6a0, &cap2, sizeof(cap2));
            g_engineStringDestroyCalls = 0;
            g_missingEngineStringDestroy = true;
            const char* attempted[1] = {"attempted_new_value"};
            DeclaredField attempt[1] = {};
            attempt[0].field = "prerequisites";
            attempt[0].type = static_cast<std::uint32_t>(Ck2NetValueType::StringList);
            attempt[0].items = attempted;
            attempt[0].itemCount = 1;
            Check(declareContent("probe_list", "testmod", "override_miss", 11, 1,
                                 attempt, 1) == 1,
                  "list probe: a shrink declaration with the destructor unresolved records");
            applyContent();
            void* endAfter = nullptr;
            std::memcpy(&endAfter, existing2 + 0x698, sizeof(endAfter));
            const std::size_t countStill =
                static_cast<std::size_t>(static_cast<unsigned char*>(endAfter) - listStorage2) / 0x20;
            Check(countStill == 2 &&
                      std::string(MsStringText(listStorage2)) == "KEPT_LONG_VALUE_BEFORE" &&
                      g_engineStringDestroyCalls == 0 &&
                      PluginLogged("the engine string destructor is not resolved"),
                  "list probe: an unresolved string destructor refuses a shrink with one line "
                  "before the kept element is changed");
            g_missingEngineStringDestroy = false;

            clearPending();
            resetApplied();
            setContentKinds(nullptr, 0);
            setContentRegistry(nullptr);
            ResetContentStringListStandIn();
            g_buildingNames.resize(savedNames);
            g_lastBuildingObject = savedLast;
            g_buildingConstructs = savedConstructs;
            g_buildingPrepares = savedPrepares;
            g_buildingFinalises = savedFinalises;
        }
    }

    // Trait: readable create-only fields are prefilled, untouched fields stay on write.
    {
        ResetTraitStandIn();
        void* brave = SeedTraitStandIn("brave", 1);
        Check(brave != nullptr, "read trait: the shipped trait seeds");
        setContentRegistry(TraitStandInSlot());
        clearPending();
        resetApplied();
        if (brave != nullptr) {
            const std::int32_t aiHonor = 10;
            const unsigned char personality = 1;
            const std::int32_t attribute = 2;
            const unsigned char randomByte = 1;
            const std::int32_t hidden = 3;
            std::memcpy(static_cast<unsigned char*>(brave) + 0xe90, &aiHonor, sizeof(aiHonor));
            static_cast<unsigned char*>(brave)[0xf15] = personality;
            std::memcpy(static_cast<unsigned char*>(brave) + 0xf10, &attribute, sizeof(attribute));
            static_cast<unsigned char*>(brave)[0xf17] = randomByte;
            std::memcpy(static_cast<unsigned char*>(brave) + 0xe88, &hidden, sizeof(hidden));
            new (static_cast<unsigned char*>(brave) + 0x440) std::string("M_INSULT");

            std::vector<unsigned char> buffer(8192);
            int written = 0;
            Check(readContentFields("trait", "brave", buffer.data(),
                                    static_cast<int>(buffer.size()), &written) == 0,
                  "read trait: the seeded trait reads");
            const std::vector<ReadProbeField> fields =
                ParseReadProbeFields(buffer.data(), written);
            const ReadProbeField* honor = ProbeFieldNamed(fields, "ai_honor");
            const ReadProbeField* flag = ProbeFieldNamed(fields, "personality");
            const ReadProbeField* attr = ProbeFieldNamed(fields, "attribute");
            const ReadProbeField* randomField = ProbeFieldNamed(fields, "random");
            const ReadProbeField* hiddenField = ProbeFieldNamed(fields, "hidden");
            const ReadProbeField* alias = ProbeFieldNamed(fields, "hidden_from_others");
            const ReadProbeField* insult = ProbeFieldNamed(fields, "male_insult");
            Check(honor != nullptr && honor->integer == 10 &&
                      flag != nullptr && flag->type == 3 && flag->integer == 1 &&
                      attr != nullptr && attr->type == 7 && attr->integer == 2 &&
                      randomField != nullptr && randomField->type == 0 && randomField->integer == 1 &&
                      hiddenField != nullptr && hiddenField->integer == 3 &&
                      alias != nullptr && alias->integer == 3 &&
                      insult != nullptr && insult->text == "M_INSULT",
                  "read trait: create-only/derived flags and the visibility alias are readable");
            Check(ProbeFieldNamed(fields, "potential") == nullptr &&
                      ProbeFieldNamed(fields, "opposites") == nullptr,
                  "read trait: the clause and the action list are not readable");

            // A read-modify-write write lands only the named field; prefilled fields left alone stay.
            DeclaredField write[1] = {};
            write[0].field = "ai_honor";
            write[0].type = static_cast<std::uint32_t>(Ck2NetValueType::Int32);
            write[0].integer = 15;
            Check(declareContent("trait", "testmod", "brave", 200, 1, write, 1) == 1,
                  "override trait: a declaration naming the existing trait records");
            applyContent();
            Check(ProbeRead<std::int32_t>(brave, 0xe90) == 15 &&
                      ProbeRead<unsigned char>(brave, 0xf15) == 1 &&
                      ProbeRead<std::int32_t>(brave, 0xf10) == 2 &&
                      ProbeRead<std::int32_t>(brave, 0xe88) == 3 &&
                      std::string(MsStringText(static_cast<unsigned char*>(brave) + 0x440)) ==
                          "M_INSULT",
                  "override trait: ai_honor lands and untouched fields keep their values");

            // Writing a prefilled create-only field after the prefill is still refused.
            clearPending();
            resetApplied();
            DeclaredField refused[1] = {};
            refused[0].field = "personality";
            refused[0].type = static_cast<std::uint32_t>(Ck2NetValueType::Bool);
            refused[0].integer = 0;
            Check(declareContent("trait", "testmod", "brave", 201, 1, refused, 1) == 1,
                  "override trait: a create-only field declaration records");
            applyContent();
            Check(ProbeRead<unsigned char>(brave, 0xf15) == 1 &&
                      PluginLogged("field 'personality' cannot change on an existing definition"),
                  "override trait: the create-only refusal still names the field");
        }
        clearPending();
        resetApplied();
        setContentRegistry(nullptr);
        ResetTraitStandIn();
    }

    // A new declaration has no existing object: the read answers 1 and construct/insert still run.
    {
        setContentRegistry(BuildingRegistrySlot());
        clearPending();
        resetApplied();
        int required = 0;
        Check(readContentFields("building", "brand_new_wall", nullptr, 0, &required) == 1,
              "new: the read answers 1 when no object holds the name");
        clearPending();
        resetApplied();
        setContentRegistry(nullptr);
    }
}

}  // namespace ck2net_test

