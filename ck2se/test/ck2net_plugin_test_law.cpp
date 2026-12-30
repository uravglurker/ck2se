// The law_group and law content kinds (definition part): descriptor, parent insert,
// scalar fields, refusals and the modify-existing path.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

namespace {

const ck2net::Ck2NetFieldDesc* LawField(const ck2net::Ck2NetKindDesc& kind, const char* script) {
    for (std::uint32_t index = 0; index < kind.fieldCount; ++index) {
        if (std::strcmp(kind.fields[index].script, script) == 0) return &kind.fields[index];
    }
    return nullptr;
}

std::string LawObjectString(void* object, std::size_t offset) {
    return std::string(MsStringText(static_cast<unsigned char*>(object) + offset));
}

int VectorCountAt(void* header) {
    auto* fields = static_cast<void***>(header);
    void** begin = fields[0];
    void** end = fields[1];
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    return static_cast<int>(end - begin);
}

bool VectorHasPointer(void* header, void* value) {
    auto* fields = static_cast<void***>(header);
    void** begin = fields[0];
    void** end = fields[1];
    for (void** entry = begin; begin != nullptr && end != nullptr && entry < end; ++entry) {
        if (*entry == value) return true;
    }
    return false;
}

struct WireFields {
    ck2net::content::DeclaredField fields[32] = {};
    int count = 0;

    void integer(const char* name, long long value,
                 std::uint32_t type = static_cast<std::uint32_t>(ck2net::Ck2NetValueType::Int32)) {
        fields[count].field = name;
        fields[count].type = type;
        fields[count].integer = value;
        ++count;
    }

    void boolean(const char* name, bool value) {
        integer(name, value ? 1 : 0, static_cast<std::uint32_t>(ck2net::Ck2NetValueType::Bool));
    }

    void text(const char* name, const char* value) {
        fields[count].field = name;
        fields[count].type = static_cast<std::uint32_t>(ck2net::Ck2NetValueType::String);
        fields[count].text = value;
        ++count;
    }

    void single(const char* name, float value) {
        std::int32_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        fields[count].field = name;
        fields[count].type = static_cast<std::uint32_t>(ck2net::Ck2NetValueType::Float);
        fields[count].integer = bits;
        ++count;
    }
};

}  // namespace

void RunLawTests(HMODULE module) {
    std::printf("\n[law_group and law: content kinds, parent insert, scalar fields and modify-existing]\n");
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
    auto setDefinitionClause = reinterpret_cast<int (*)(const char*, const char*, const char*,
                                                        const char*, int, void*, void*)>(
        GetProcAddress(module, "Ck2NetTest_SetDefinitionClause"));
    auto applyPendingClauses = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ApplyPendingDefinitionClauses"));
    auto setLawClause = reinterpret_cast<int (*)(const char*, const char*, int, float, void*,
                                                 void*, const void*, int, int, int)>(
        GetProcAddress(module, "Ck2NetTest_SetLawClause"));
    auto applyPendingLawClauses = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ApplyPendingLawClauses"));
    auto destroyLawClauses = reinterpret_cast<int (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_DestroyLawClauses"));
    auto clauseLive = reinterpret_cast<int (*)()>(GetProcAddress(module, "Ck2NetTest_ClauseLive"));
    auto clauseFrees = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ClauseFrees"));
    Check(declareContent != nullptr && applyContent != nullptr && resetApplied != nullptr &&
              clearPending != nullptr && setContentRegistry != nullptr &&
              setContentRva != nullptr && setDefinitionClause != nullptr &&
              applyPendingClauses != nullptr && setLawClause != nullptr &&
              applyPendingLawClauses != nullptr && destroyLawClauses != nullptr &&
              clauseLive != nullptr && clauseFrees != nullptr,
          "the law content and clause seams are exported");
    if (declareContent == nullptr || applyContent == nullptr || resetApplied == nullptr ||
        clearPending == nullptr || setContentRegistry == nullptr || setContentRva == nullptr ||
        setDefinitionClause == nullptr || applyPendingClauses == nullptr ||
        setLawClause == nullptr || applyPendingLawClauses == nullptr ||
        destroyLawClauses == nullptr || clauseLive == nullptr || clauseFrees == nullptr)
        return;

    auto resetAll = [&]() {
        ResetLawStandIn();
        setContentRegistry(LawManagerSlot());
        setContentRva(0x1665e70u, LawDefaultGroupCell());
        clearPending();
        resetApplied();
    };
    auto findLaw = [&](const char* name) -> void* {
        for (int index = 0; index < LawManagerVectorCount(0x228); ++index) {
            void* object = LawManagerVectorAt(0x228, index);
            if (object != nullptr && LawObjectString(object, 0x368) == name) return object;
        }
        return nullptr;
    };
    auto findGroup = [&](const char* name) -> void* {
        for (int index = 0; index < LawManagerVectorCount(0x278); ++index) {
            void* object = LawManagerVectorAt(0x278, index);
            if (object != nullptr && LawObjectString(object, 0x28) == name) return object;
        }
        return nullptr;
    };

    // Descriptor and fields: shape D pair, parent fields, offsets and the closed field rows.
    {
        const Ck2NetKindDesc& groupKind = law_group::kKind;
        Check(groupKind.size == 0xd8u && groupKind.ctor == 8829u &&
                  groupKind.registry.rva == 0x176dad8u && groupKind.registry.indirect == 1u &&
                  groupKind.registry.add == 0x268u && groupKind.nameOffset == 0x28u &&
                  groupKind.insert.kind == Ck2NetInsert::HashVector &&
                  groupKind.insert.helper == 8896u && groupKind.insert.push == 2900u &&
                  std::strcmp(groupKind.parent.kind, "") == 0,
              "descriptor: law_group is shape D parent, 0xd8, ctor 8829, manager+0x268/+0x278");
        Check(groupKind.fieldCount == 5u &&
                  LawField(groupKind, "law_type") != nullptr &&
                  LawField(groupKind, "law_type")->offset == 0x68u &&
                  LawField(groupKind, "law_type")->type == Ck2NetValueType::Enum &&
                  LawField(groupKind, "allowed_for_councillors") != nullptr &&
                  LawField(groupKind, "allowed_for_councillors")->offset == 0xd0u,
              "descriptor: law_group carries law_type (enum at +0x68) and allowed_for_councillors (+0xd0)");

        const Ck2NetKindDesc& lawKind = law::kKind;
        Check(lawKind.size == 0x940u && lawKind.ctor == 8838u &&
                  lawKind.shape == Ck2NetShape::D && lawKind.insert.kind == Ck2NetInsert::Parent &&
                  lawKind.insert.helper == 4121u && lawKind.insert.push == 2900u &&
                  lawKind.registry.rva == 0x176dad8u && lawKind.registry.add == 0x218u &&
                  lawKind.nameOffset == 0x368u && std::strcmp(lawKind.requiresKinds, "law_group") == 0,
              "descriptor: law is the shape D child, 0x940, ctor 8838, manager+0x218/+0x228, requires law_group");
        Check(std::strcmp(lawKind.parent.kind, "law_group") == 0 &&
                  lawKind.parent.createId == 8884u && lawKind.parent.field == 0x398u &&
                  std::strcmp(lawKind.parent.container, "manager+0x268 hash / manager+0x278 vector") == 0,
              "descriptor: law's parent is law_group linked by 8884 into +0x398");
        const Ck2NetFieldDesc* section = LawField(lawKind, "section");
        const Ck2NetFieldDesc* group = LawField(lawKind, "group");
        const Ck2NetFieldDesc* icon = LawField(lawKind, "icon");
        const Ck2NetFieldDesc* onlyRulers = LawField(lawKind, "only_rulers");
        const Ck2NetFieldDesc* highPrio = LawField(lawKind, "is_high_prio");
        const Ck2NetFieldDesc* vassal = LawField(lawKind, "vassal_opinion");
        const Ck2NetFieldDesc* allow = LawField(lawKind, "allow");
        const Ck2NetFieldDesc* revokeAllowed = LawField(lawKind, "revoke_allowed");
        const Ck2NetFieldDesc* thirdPartyAllow = LawField(lawKind, "third_party_allow");
        const Ck2NetFieldDesc* effect = LawField(lawKind, "effect");
        const Ck2NetFieldDesc* revokeEffect = LawField(lawKind, "revoke_effect");
        const Ck2NetFieldDesc* passEffect = LawField(lawKind, "pass_effect");
        Check(lawKind.fieldCount == 48u && section != nullptr &&
                  section->offset == 0x910u && section->width == 1u &&
                  (section->access & kCtorArg) != 0 &&
                  group != nullptr && group->offset == 0x398u &&
                  group->type == Ck2NetValueType::ParentName &&
                  icon != nullptr && icon->offset == 0x340u &&
                  std::strcmp(icon->defaultValue, "-1") == 0 &&
                  onlyRulers != nullptr && onlyRulers->offset == 0x8b0u &&
                  onlyRulers->width == 0u && std::strcmp(onlyRulers->write, "constant-int32") == 0 &&
                  highPrio != nullptr && highPrio->offset == 0x91du &&
                  vassal != nullptr && vassal->offset == 0x8dcu,
              "descriptor: law carries section (ctor at +0x910), group (parent-name at +0x398), "
              "icon (+0x340 default -1), only_* constants and the opinion fields");
        Check(allow != nullptr && allow->offset == 0x428u &&
                  allow->type == Ck2NetValueType::ClauseTrigger &&
                  revokeAllowed != nullptr && revokeAllowed->offset == 0x488u &&
                  revokeAllowed->type == Ck2NetValueType::ClauseTrigger &&
                  thirdPartyAllow != nullptr && thirdPartyAllow->offset == 0x3c8u &&
                  thirdPartyAllow->type == Ck2NetValueType::ClauseTrigger &&
                  effect != nullptr && effect->offset == 0x4e8u &&
                  effect->type == Ck2NetValueType::ClauseEffect &&
                  revokeEffect != nullptr && revokeEffect->offset == 0x5a8u &&
                  revokeEffect->type == Ck2NetValueType::ClauseEffect &&
                  passEffect != nullptr && passEffect->offset == 0x548u &&
                  passEffect->type == Ck2NetValueType::ClauseEffect &&
                  LawField(lawKind, "potential") == nullptr &&
                  LawField(lawKind, "default_selection") == nullptr,
              "descriptor: law carries its six embedded clause rows at their offsets and keeps the "
              "pointer-stored and weighted keys out of the compound-clause writer");
        KindAudit audit = AuditKind(lawKind);
        KindAudit groupAudit = AuditKind(groupKind);
        Check(!audit.failed && !groupAudit.failed,
              (std::string("descriptor: both law rows pass the layout audit (") + audit.line +
               groupAudit.line + ")").c_str());
        Check(law::kKind.registry.add == 0x218u && law_group::kKind.registry.add == 0x268u,
              "descriptor: the two kinds share DAT_14176DAD8 at +0x218 and +0x268");
    }

    // Create: declare a group and a law with scalars, a modifier key, the parent link and the
    // after-insert lists.
    {
        resetAll();
        WireFields groupFields;
        groupFields.integer("law_type", 11170, static_cast<std::uint32_t>(Ck2NetValueType::Enum));
        groupFields.text("left_value", "PROBE_LEFT");
        groupFields.text("right_value", "PROBE_RIGHT");
        groupFields.text("slider_sprite", "GFX_probe_law");
        groupFields.boolean("allowed_for_councillors", true);
        Check(declareContent("law_group", "testmod", "probe_group", 0, 0, groupFields.fields,
                             groupFields.count) == 1,
              "create: a law_group declaration records");

        WireFields lawFields;
        lawFields.integer("section", 0);
        lawFields.text("group", "probe_group");
        lawFields.integer("icon", 7);
        lawFields.boolean("show_as_title", true);
        lawFields.boolean("major", true);
        lawFields.boolean("default", true);
        lawFields.boolean("is_high_prio", true);
        lawFields.integer("only_rulers", 1);
        lawFields.integer("vassal_opinion", 15);
        lawFields.integer("city_opinion", 12);
        lawFields.integer("demesne_size", 4);
        lawFields.boolean("ai", true);
        lawFields.integer("button_name", 1234);
        lawFields.text("diplomacy_icon", "GFX_diplomacy_probe");
        lawFields.boolean("is_mercenary", true);
        lawFields.single("castle_vassal_min_levy", 0.02f);
        Check(declareContent("law", "testmod", "probe_law", 0, 0, lawFields.fields,
                             lawFields.count) == 1,
              "create: a law declaration with section, group, scalars and a modifier key records");

        applyContent();
        Check(PluginLogged("content append:"), "create: the real applier runs the declarations");
        void* group = findGroup("probe_group");
        void* lawObject = findLaw("probe_law");
        Check(group != nullptr && lawObject != nullptr,
              "create: both the group and the law are in the manager's registry vectors");
        if (group != nullptr) {
            auto* bytes = static_cast<unsigned char*>(group);
            std::int32_t lawType = 0;
            std::memcpy(&lawType, bytes + 0x68, sizeof(lawType));
            Check(lawType == 11170, "create: law_type stores the RHS token id 0x2ba2");
            Check(LawObjectString(group, 0x70) == "PROBE_LEFT" &&
                      LawObjectString(group, 0x90) == "PROBE_RIGHT" &&
                      LawObjectString(group, 0xb0) == "GFX_probe_law",
                  "create: left_value, right_value and slider_sprite land at their offsets");
            Check(bytes[0xd0] == 1, "create: allowed_for_councillors is the byte at +0xd0");
            Check(LawManagerVectorCount(0x290) == 1,
                  "create: the council list vector has one entry");
            void* listed = LawManagerVectorAt(0x290, 0);
            Check(listed == group, "create: the allowed group joins manager+0x290");
        }
        if (lawObject != nullptr) {
            auto* bytes = static_cast<unsigned char*>(lawObject);
            std::int32_t value = 0;
            Check(bytes[0x910] == 1 && bytes[0x911] == 0 && bytes[0x912] == 0 &&
                      bytes[0x913] == 0,
                  "create: section 0 sets the four ctor flags +0x910=1 only");
            std::memcpy(&value, bytes + 0x340, sizeof(value));
            Check(value == 7 && bytes[0x392] == 1 && bytes[0x393] == 1 && bytes[0x921] == 1,
                  "create: icon (+0x340), show_as_title (+0x392), major (+0x393) and default (+0x921) land");
            Check(bytes[0x91d] == 1 && bytes[0x91e] == 1,
                  "create: is_high_prio writes +0x91d and its +0x91e mirror");
            std::memcpy(&value, bytes + 0x8b0, sizeof(value));
            Check(value == 1, "create: only_rulers writes the constant 1 to +0x8b0");
            std::int32_t vassal = 0, city = 0, demesne = 0, button = 0;
            std::memcpy(&vassal, bytes + 0x8dc, sizeof(vassal));
            std::memcpy(&city, bytes + 0x8e8, sizeof(city));
            std::memcpy(&demesne, bytes + 0x908, sizeof(demesne));
            std::memcpy(&button, bytes + 0x930, sizeof(button));
            Check(vassal == 15 && city == 12 && demesne == 4 && button == 1234 && bytes[0x93a] == 1,
                  "create: vassal/city opinion, demesne_size, button_name and ai land");
            Check(LawObjectString(lawObject, 0x890) == "GFX_diplomacy_probe",
                  "create: diplomacy_icon is the string at +0x890");
            void* parent = nullptr;
            std::memcpy(&parent, bytes + 0x398, sizeof(parent));
            Check(parent == group && group != nullptr,
                  "create: the parent link stores the group pointer at +0x398");
            if (group != nullptr)
                Check(VectorCountAt(static_cast<unsigned char*>(group) + 0x10) == 1 &&
                          VectorHasPointer(static_cast<unsigned char*>(group) + 0x10, lawObject),
                      "create: FUN_14046B770's group vector at +0x10 holds the new law");
            std::int32_t levy = 0;
            std::memcpy(&levy, bytes + 0x28 + 4 * 22, sizeof(levy));
            Check(levy == 20 && bytes[0x391] == 0,
                  "create: castle_vassal_min_levy stores x1000 in slot 22 and clears +0x391");
            Check(LawManagerVectorCount(0x2a8) == 1 && LawManagerVectorAt(0x2a8, 0) == lawObject,
                  "create: an is_mercenary law joins the vector at manager+0x2a8");
        }
        clearPending();
        resetApplied();
    }

    // Modify-existing: a shipped name writes its fields into the existing object; section and
    // group changes are refused; the group's councillor flag updates manager+0x290.
    {
        resetAll();
        void* existing = SeedLawStandIn("existing_law", 0);
        void* group = SeedLawGroupStandIn("probe_group");
        Check(existing != nullptr && group != nullptr, "modify: the shipped stand-ins seed");
        clearPending();
        resetApplied();

        WireFields scalars;
        scalars.integer("vassal_opinion", 42);
        scalars.integer("city_opinion", 7);
        Check(declareContent("law", "testmod", "existing_law", 0, 0, scalars.fields,
                             scalars.count) == 1,
              "modify: a declaration naming a shipped law records");
        applyContent();
        void* still = findLaw("existing_law");
        auto* bytes = static_cast<unsigned char*>(existing);
        std::int32_t vassal = 0, city = 0;
        std::memcpy(&vassal, bytes + 0x8dc, sizeof(vassal));
        std::memcpy(&city, bytes + 0x8e8, sizeof(city));
        Check(still == existing && LawManagerVectorCount(0x228) == 1 && vassal == 42 && city == 7,
              "modify: the shipped object is still the only law and its scalar fields changed");
        Check(PluginLogged("written into the object the registry already answers"),
              "modify: the write-into is one line");

        clearPending();
        resetApplied();
        WireFields sectionChange;
        sectionChange.integer("section", 1);
        Check(declareContent("law", "testmod", "existing_law", 0, 0, sectionChange.fields,
                             sectionChange.count) == 1,
              "modify: a section declaration on an existing law records");
        applyContent();
        Check(PluginLogged("field 'section' cannot change on an existing law"),
              "modify: a section change on an existing law is refused with one line");

        clearPending();
        resetApplied();
        WireFields groupChange;
        groupChange.text("group", "probe_group");
        Check(declareContent("law", "testmod", "existing_law", 0, 0, groupChange.fields,
                             groupChange.count) == 1,
              "modify: a group declaration on an existing law records");
        applyContent();
        Check(PluginLogged("field 'group' cannot change on an existing law"),
              "modify: a group change on an existing law is refused with one line");

        clearPending();
        resetApplied();
        WireFields allowGroup;
        allowGroup.boolean("allowed_for_councillors", true);
        Check(declareContent("law_group", "testmod", "probe_group", 0, 0, allowGroup.fields,
                             allowGroup.count) == 1,
              "modify: a law_group declaration naming a shipped group records");
        applyContent();
        Check(LawManagerVectorCount(0x278) == 1 && findGroup("probe_group") == group,
              "modify: the shipped group is the only one under that name");
        Check(LawManagerVectorCount(0x290) == 1 && LawManagerVectorAt(0x290, 0) == group,
              "modify: setting allowed_for_councillors adds the group to manager+0x290");
        clearPending();
        resetApplied();
    }

    // Refusals: missing group, unknown group and the out-of-scope law keys.
    {
        resetAll();
        WireFields noGroup;
        noGroup.integer("section", 0);
        Check(declareContent("law", "testmod", "no_group_law", 0, 0, noGroup.fields,
                             noGroup.count) == 1,
              "refusal: a plain law without a group records");
        applyContent();
        Check(PluginLogged("a new laws law requires a group") &&
                  LawManagerVectorCount(0x228) == 0,
              "refusal: a new laws law without a group is refused before construct");

        clearPending();
        resetApplied();
        WireFields noGroupDejure;
        noGroupDejure.integer("section", 3);
        Check(declareContent("law", "testmod", "no_group_dejure", 0, 0, noGroupDejure.fields,
                             noGroupDejure.count) == 1,
              "refusal: a de_jure law without a group records");
        applyContent();
        Check(PluginLogged("a new de_jure_laws law requires a group") &&
                  LawManagerVectorCount(0x228) == 0,
              "refusal: a new de_jure_laws law without a group is refused");

        clearPending();
        resetApplied();
        WireFields unknownGroup;
        unknownGroup.integer("section", 0);
        unknownGroup.text("group", "missing_group");
        Check(declareContent("law", "testmod", "unknown_group_law", 0, 0, unknownGroup.fields,
                             unknownGroup.count) == 1,
              "refusal: a law naming an unknown group records");
        applyContent();
        Check(PluginLogged("names unknown law_group 'missing_group'") &&
                  LawManagerVectorCount(0x228) == 0,
              "refusal: a new law naming an unknown group is refused");

        for (const char* key : {"default_selection", "ai_will_revoke", "ai_vassal_will_do",
                                "command_modifier"}) {
            clearPending();
            resetApplied();
            WireFields refused;
            refused.integer(key, 0);
            Check(declareContent("law", "testmod", "refused_law", 0, 0, refused.fields,
                                 refused.count) == 0,
                  (std::string("refusal: the key '") + key + "' is refused at the table").c_str());
            const std::string needle = std::string("field '") + key + "'";
            Check(PluginLogged(needle.c_str()),
                  (std::string("refusal: the key '") + key + "' names the field in one line").c_str());
        }
        clearPending();
        resetApplied();
    }

    // Serialized names: a new succession law takes the cached slot, keeps the default group when
    // no group is declared and sets the expected section flags.
    {
        resetAll();
        WireFields succession;
        succession.integer("section", 1);
        Check(declareContent("law", "testmod", "agnatic_succession", 0, 0, succession.fields,
                             succession.count) == 1,
              "cached name: a new succession law records");
        applyContent();
        void* lawObject = findLaw("agnatic_succession");
        Check(lawObject != nullptr, "cached name: the law is appended");
        if (lawObject != nullptr) {
            auto* bytes = static_cast<unsigned char*>(lawObject);
            void* cached = nullptr;
            std::memcpy(&cached, static_cast<unsigned char*>(LawManagerBase()) + 0x2c0,
                        sizeof(cached));
            void* parent = nullptr;
            std::memcpy(&parent, bytes + 0x398, sizeof(parent));
            Check(cached == lawObject,
                  "cached name: agnatic_succession writes the cached pointer at manager+0x2c0");
            Check(parent == LawDefaultGroupObject(),
                  "cached name: a succession law with no group attaches the default group");
            Check(bytes[0x910] == 1 && bytes[0x911] == 1 && bytes[0x912] == 0 &&
                      bytes[0x913] == 0,
                  "cached name: succession_laws sets +0x911 with +0x910");
        }
        clearPending();
        resetApplied();
    }

    // Gender and de_jure sections, plus another cached name and the group link for de_jure.
    {
        resetAll();
        WireFields groupDecl;
        groupDecl.integer("law_type", 11170, static_cast<std::uint32_t>(Ck2NetValueType::Enum));
        Check(declareContent("law_group", "testmod", "probe_group", 0, 0, groupDecl.fields,
                             groupDecl.count) == 1,
              "sections: a group for the de_jure law records");

        WireFields gender;
        gender.integer("section", 2);
        Check(declareContent("law", "testmod", "cognatic_succession", 0, 0, gender.fields,
                             gender.count) == 1,
              "sections: a gender_laws law with no group records");

        WireFields deJure;
        deJure.integer("section", 3);
        deJure.text("group", "probe_group");
        Check(declareContent("law", "testmod", "dejure_probe", 0, 0, deJure.fields,
                             deJure.count) == 1,
              "sections: a de_jure_laws law with a group records");

        WireFields succession;
        succession.integer("section", 1);
        Check(declareContent("law", "testmod", "succ_primogeniture", 0, 0, succession.fields,
                             succession.count) == 1,
              "sections: a second cached succession name records");
        applyContent();

        void* genderLaw = findLaw("cognatic_succession");
        void* deJureLaw = findLaw("dejure_probe");
        void* primogeniture = findLaw("succ_primogeniture");
        void* group = findGroup("probe_group");
        Check(genderLaw != nullptr && deJureLaw != nullptr && primogeniture != nullptr &&
                  group != nullptr,
              "sections: the gender, de_jure and cached succession laws all append");
        if (genderLaw != nullptr) {
            auto* bytes = static_cast<unsigned char*>(genderLaw);
            void* parent = nullptr;
            std::memcpy(&parent, bytes + 0x398, sizeof(parent));
            void* cached = nullptr;
            std::memcpy(&cached, static_cast<unsigned char*>(LawManagerBase()) + 0x2c8,
                        sizeof(cached));
            Check(bytes[0x910] == 1 && bytes[0x911] == 0 && bytes[0x912] == 1 &&
                      bytes[0x913] == 0 && cached == genderLaw &&
                      parent == LawDefaultGroupObject(),
                  "sections: gender_laws sets +0x912 with +0x910, the +0x2c8 cached slot and "
                  "the default group");
        }
        if (deJureLaw != nullptr && group != nullptr) {
            auto* bytes = static_cast<unsigned char*>(deJureLaw);
            void* parent = nullptr;
            std::memcpy(&parent, bytes + 0x398, sizeof(parent));
            Check(bytes[0x910] == 1 && bytes[0x911] == 0 && bytes[0x912] == 0 &&
                      bytes[0x913] == 1 && parent == group &&
                      VectorHasPointer(static_cast<unsigned char*>(group) + 0x10, deJureLaw),
                  "sections: de_jure_laws sets +0x913 with +0x910 and links its explicit group");
        }
        if (primogeniture != nullptr) {
            void* cached = nullptr;
            std::memcpy(&cached, static_cast<unsigned char*>(LawManagerBase()) + 0x2f0,
                        sizeof(cached));
            Check(cached == primogeniture,
                  "sections: succ_primogeniture writes the +0x2f0 cached slot");
        }
        clearPending();
        resetApplied();
    }

    // The other three special group names set their law flags (centralization +0x929,
    // tribal_organization +0x928, administration +0x92a).
    {
        resetAll();
        const char* groupNames[] = {"centralization", "tribal_organization", "administration"};
        for (const char* name : groupNames) {
            WireFields groupDecl;
            groupDecl.integer("law_type", 11170,
                              static_cast<std::uint32_t>(Ck2NetValueType::Enum));
            Check(declareContent("law_group", "testmod", name, 0, 0, groupDecl.fields,
                                 groupDecl.count) == 1,
                  "special names: a declared special law_group records");
        }
        for (const char* name : groupNames) {
            WireFields lawDecl;
            lawDecl.integer("section", 0);
            lawDecl.text("group", name);
            const std::string lawName = std::string("law_") + name;
            Check(declareContent("law", "testmod", lawName.c_str(), 0, 0, lawDecl.fields,
                                 lawDecl.count) == 1,
                  "special names: a law pointing at the special group records");
        }
        applyContent();
        const std::pair<const char*, std::size_t> expected[] = {
            {"centralization", 0x929},
            {"tribal_organization", 0x928},
            {"administration", 0x92a},
        };
        for (const auto& entry : expected) {
            const std::string lawName = std::string("law_") + entry.first;
            void* lawObject = findLaw(lawName.c_str());
            const unsigned char* bytes =
                static_cast<const unsigned char*>(lawObject);
            Check(lawObject != nullptr && bytes[entry.second] == 1,
                  "special names: the law carries the group-name flag at its offset");
        }
        clearPending();
        resetApplied();
    }

    // Special group name crown_authority: the group pointer lands at manager+0x320 and the law
    // carries the +0x927 flag.
    {
        resetAll();
        WireFields groupDecl;
        groupDecl.integer("law_type", 11170, static_cast<std::uint32_t>(Ck2NetValueType::Enum));
        Check(declareContent("law_group", "testmod", "crown_authority", 0, 0, groupDecl.fields,
                             groupDecl.count) == 1,
              "special name: a crown_authority law_group declaration records");
        WireFields lawDecl;
        lawDecl.integer("section", 0);
        lawDecl.text("group", "crown_authority");
        Check(declareContent("law", "testmod", "crown_law", 0, 0, lawDecl.fields,
                             lawDecl.count) == 1,
              "special name: a law pointing at crown_authority records");
        applyContent();
        void* group = findGroup("crown_authority");
        void* lawObject = findLaw("crown_law");
        Check(group != nullptr && lawObject != nullptr,
              "special name: both definitions append");
        if (group != nullptr) {
            void* defaultGroup = nullptr;
            std::memcpy(&defaultGroup, static_cast<unsigned char*>(LawManagerBase()) + 0x320,
                        sizeof(defaultGroup));
            Check(defaultGroup == group,
                  "special name: crown_authority writes the manager+0x320 default group pointer");
        }
        if (lawObject != nullptr)
            Check(static_cast<unsigned char*>(lawObject)[0x927] == 1,
                  "special name: the law carries the crown_authority flag at +0x927");
        clearPending();
        resetApplied();
    }

    // Inline trigger and effect clauses on a newly declared law: the descriptor rows drive the
    // general clause seam (attach keeps children, replace destroys them), and omitted slots are
    // untouched.
    {
        resetAll();
        auto children = [](void* object, std::size_t offset) -> int {
            if (object == nullptr) return -1;
            auto* container = static_cast<unsigned char*>(object) + offset;
            auto** begin = *reinterpret_cast<void***>(container + 0x10);
            auto** end = *reinterpret_cast<void***>(container + 0x18);
            if (begin == nullptr || end == nullptr || end < begin) return 0;
            return static_cast<int>(end - begin);
        };
        WireFields groupDecl;
        groupDecl.integer("law_type", 11170, static_cast<std::uint32_t>(Ck2NetValueType::Enum));
        Check(declareContent("law_group", "testmod", "clause_group", 0, 0, groupDecl.fields,
                             groupDecl.count) == 1,
              "inline: a group for the clause law records");
        WireFields lawFields;
        lawFields.integer("section", 0);
        lawFields.text("group", "clause_group");
        Check(declareContent("law", "testmod", "clause_law", 0, 0, lawFields.fields,
                             lawFields.count) == 1,
              "inline: a new law declaration records");
        int body = 11;
        int state = 12;
        Check(setDefinitionClause("law", "testmod", "clause_law", "allow", 0, &body, &state) == 1,
              "inline: an allow attach records for the new law before the window");
        Check(setDefinitionClause("law", "testmod", "clause_law", "allow", 0, &body, &state) == 0 &&
                  PluginLogged("field 'allow' is already declared by this build"),
              "inline: the same mod and slot twice is one refusal line");
        Check(setDefinitionClause("law", "othermod", "clause_law", "allow", 0, &body, &state) == 1,
              "inline: a second mod can attach to the same slot");
        applyContent();
        void* lawObject = findLaw("clause_law");
        Check(lawObject != nullptr, "inline: the new law is appended before the clause window");
        if (lawObject == nullptr) {
            clearPending();
            resetApplied();
        } else {
            Check(children(lawObject, 0x428) == 2 && clauseLive() == 2,
                  "inline: both allow children land in the embedded block at +0x428");
            int allowFreesBefore = clauseFrees();
            clearPending();
            resetApplied();
            Check(setDefinitionClause("law", "testmod", "clause_law", "allow", 1, &body, &state) ==
                      1,
                  "inline: a Replace install records");
            applyContent();
            Check(children(lawObject, 0x428) == 1 &&
                      clauseFrees() == allowFreesBefore + 2 && clauseLive() == 1,
                  "inline replace: both old allow children are destroyed and one managed child "
                  "remains");

            clearPending();
            resetApplied();
            const char* slots[] = {"revoke_allowed", "third_party_allow", "effect",
                                   "revoke_effect", "pass_effect"};
            bool recorded = true;
            for (const char* slot : slots) {
                if (setDefinitionClause("law", "testmod", "clause_law", slot, 1, &body, &state) !=
                    1)
                    recorded = false;
            }
            Check(recorded, "inline: the other five inline slots record");
            applyContent();
            Check(children(lawObject, 0x488) == 1 && children(lawObject, 0x3c8) == 1 &&
                      children(lawObject, 0x4e8) == 1 && children(lawObject, 0x548) == 1 &&
                      children(lawObject, 0x5a8) == 1,
                  "inline: every embedded trigger and effect block holds its managed child");
            Check(clauseLive() == 6, "inline: six live clauses across the six inline slots");
            clearPending();
            resetApplied();
            Check(setDefinitionClause("law", "testmod", "clause_law", "potential", 0, &body,
                                      &state) == 1,
                  "inline: the pointer stored potential still records for the window");
            Check(applyPendingClauses() == 0 &&
                      PluginLogged("field 'potential' is not a field of the kind's descriptor"),
                  "inline: potential is refused by the compound-clause seam (it is pointer "
                  "stored)");
            clearPending();
            resetApplied();
            int destroyed = destroyLawClauses(lawObject);
            Check(destroyed == 6 && clauseLive() == 0,
                  "inline: the six attached clauses tear down to zero live");
        }
    }

    // Pointer-stored trigger clauses: null creates the handler's 0x60 block, an existing block
    // has its children destroyed and reused; a foreign class word refuses.
    {
        resetAll();
        auto children = [](void* object, std::size_t offset) -> int {
            if (object == nullptr) return -1;
            auto* container = static_cast<unsigned char*>(object) + offset;
            auto** begin = *reinterpret_cast<void***>(container + 0x10);
            auto** end = *reinterpret_cast<void***>(container + 0x18);
            if (begin == nullptr || end == nullptr || end < begin) return 0;
            return static_cast<int>(end - begin);
        };
        void* lawObject = SeedLawStandIn("pointer_law", 0);
        Check(lawObject != nullptr, "pointer: a seeded law stands in");
        if (lawObject != nullptr) {
            int body = 21;
            int state = 22;
            Check(setLawClause("testmod", "pointer_law", 0, 0.0f, &body, &state, nullptr, 0, 0,
                               -1) == 1,
                  "pointer: potential records");
            Check(setLawClause("testmod", "pointer_law", 0, 0.0f, &body, &state, nullptr, 0, 0,
                               -1) == 0 &&
                      PluginLogged("field 'potential' is already declared by this build"),
                  "pointer: the same mod and slot twice is one refusal line");
            Check(setLawClause("testmod", "pointer_law", 1, 0.0f, &body, &state, nullptr, 0, 0,
                               -1) == 1 &&
                      setLawClause("testmod", "pointer_law", 2, 0.0f, &body, &state, nullptr, 0,
                                   0, -1) == 1,
                  "pointer: from_potential and third_party_potential record");
            Check(setLawClause("testmod", "pointer_law", 0, 0.0f, nullptr, nullptr, nullptr, 0, 0,
                               -1) == 0 &&
                      PluginLogged("field 'potential' needs a managed body and its state"),
                  "pointer refusal: a trigger slot needs a body");
            applyContent();
            auto* bytes = static_cast<unsigned char*>(lawObject);
            void* block0 = nullptr;
            void* block1 = nullptr;
            void* block2 = nullptr;
            std::memcpy(&block0, bytes + 0x3b8, sizeof(block0));
            std::memcpy(&block1, bytes + 0x3a8, sizeof(block1));
            std::memcpy(&block2, bytes + 0x3b0, sizeof(block2));
            Check(block0 != nullptr && block1 != nullptr && block2 != nullptr,
                  "pointer: the three null slots each get a created block pointer");
            if (block0 != nullptr && block1 != nullptr && block2 != nullptr) {
                auto stampOf = [](void* block) {
                    std::uint32_t stamp = 0;
                    std::memcpy(&stamp, static_cast<unsigned char*>(block) + 0x08, sizeof(stamp));
                    return stamp;
                };
                Check(stampOf(block0) == 0x18eu && stampOf(block1) == 0x18eu &&
                          stampOf(block2) == 0x18eu &&
                          *reinterpret_cast<void**>(block0) ==
                              reinterpret_cast<void*>(g_allowBlockVtable) &&
                          *reinterpret_cast<void**>(block1) ==
                              reinterpret_cast<void*>(g_allowBlockVtable) &&
                          *reinterpret_cast<void**>(block2) ==
                              reinterpret_cast<void*>(g_allowBlockVtable) &&
                          children(block0, 0) == 1 && children(block1, 0) == 1 &&
                          children(block2, 0) == 1 && clauseLive() == 3,
                      "pointer: each 0x60 block carries the 0x18e word, the resolved trigger "
                      "vtable and one managed child");
                int freesBefore = clauseFrees();
                int body2 = 23;
                clearPending();
                Check(setLawClause("testmod", "pointer_law", 0, 0.0f, &body2, &state, nullptr, 0,
                                   0, -1) == 1,
                      "pointer: a second potential records for replacement");
                Check(applyPendingLawClauses() == 1, "pointer: the replacement applies");
                void* block0Again = nullptr;
                std::memcpy(&block0Again, bytes + 0x3b8, sizeof(block0Again));
                Check(block0Again == block0 && children(block0, 0) == 1 &&
                          clauseFrees() == freesBefore + 1 && clauseLive() == 3,
                      "pointer replace: the existing block is reused, its old child destroyed "
                      "and one managed child installed");
                // A foreign class word on the pointer block is refused without touching it.
                clearPending();
                const std::uint32_t savedStamp =
                    *reinterpret_cast<std::uint32_t*>(static_cast<unsigned char*>(block0) + 0x08);
                *reinterpret_cast<std::uint32_t*>(static_cast<unsigned char*>(block0) + 0x08) = 0;
                Check(setLawClause("testmod", "pointer_law", 0, 0.0f, &body2, &state, nullptr, 0,
                                   0, -1) == 1,
                      "pointer refusal: a pending replacement records");
                Check(applyPendingLawClauses() == 0 &&
                          PluginLogged("the pointer trigger block has no 0x18e class word"),
                      "pointer refusal: a foreign class word is one line and nothing installed");
                *reinterpret_cast<std::uint32_t*>(static_cast<unsigned char*>(block0) + 0x08) =
                    savedStamp;
                // A foreign vtable on the pointer block is refused the same way.
                clearPending();
                void* savedVtable =
                    *reinterpret_cast<void**>(static_cast<unsigned char*>(block0));
                *reinterpret_cast<void**>(static_cast<unsigned char*>(block0)) =
                    reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x1234));
                Check(setLawClause("testmod", "pointer_law", 0, 0.0f, &body2, &state, nullptr, 0,
                                   0, -1) == 1,
                      "pointer refusal: a pending replacement with a foreign vtable records");
                Check(applyPendingLawClauses() == 0 &&
                          PluginLogged("the pointer trigger block has a foreign vtable"),
                      "pointer refusal: a foreign vtable is one line and nothing installed");
                Check(children(block0, 0) == 1 && clauseLive() == 3,
                      "pointer refusal: the existing child survives a foreign vtable refusal");
                *reinterpret_cast<void**>(static_cast<unsigned char*>(block0)) = savedVtable;
                clearPending();
                int dummySpec[6] = {};
                Check(setLawClause("testmod", "pointer_law", 0, 0.0f, &body2, &state, dummySpec,
                                   1, 0, -1) == 0 &&
                          PluginLogged("field 'potential' is a trigger clause and takes no "
                                       "modifier entries"),
                      "pointer refusal: modifier entries on a trigger slot are refused");
                Check(destroyLawClauses(lawObject) == 3 && clauseLive() == 0,
                      "pointer: the three attached clauses tear down to zero live");
            }
        }
        clearPending();
        resetApplied();
    }

    // Weighted blocks: float versus int factors, entries, the DefaultSelection +0x921 side
    // effect and the acceptance threshold/show-maybe fields; replacements clear old trigger
    // children and multiple entries on every weighted slot.
    {
        resetAll();
        void* lawObject = SeedLawStandIn("score_law", 0);
        Check(lawObject != nullptr, "weighted: a seeded law stands in");
        if (lawObject != nullptr) {
            struct Spec {
                int factor;
                int reserved;
                void* body;
                void* state;
            };
            static_assert(sizeof(Spec) == 24, "the modifier spec is 24 bytes");
            int body = 31;
            int state = 32;
            Spec triggered{500, 0, &body, &state};
            Spec plain{600, 0, nullptr, nullptr};
            Spec triggered2{750, 0, &body, &state};
            Spec plain2{800, 0, nullptr, nullptr};
            Spec twoEntries[2] = {triggered, plain};
            Spec initialEntry[1] = {triggered};
            Spec oneEntry[1] = {triggered2};
            Spec onePlain[1] = {plain2};
            Check(setLawClause("testmod", "score_law", 7, 1.0f, nullptr, nullptr, nullptr, 0, 0,
                               -1) == 0 &&
                      PluginLogged("field 'slot-7' is not a law clause slot"),
                  "weighted refusal: an unknown slot is one line");
            Check(setLawClause("testmod", "score_law", 5, 1.0f, &body, &state, nullptr, 0, 5, -1) ==
                      0 &&
                      PluginLogged("field 'third_party_score' carries acceptance fields that belong "
                                   "only to ai_acceptance"),
                  "weighted refusal: acceptance fields on another slot are refused");
            Check(setLawClause("testmod", "score_law", 6, 1.0f, &body, &state, nullptr, 0, 0, 2) ==
                      0 &&
                      PluginLogged("field 'ai_acceptance' has an invalid show_maybe_for_human "
                                   "value"),
                  "weighted refusal: an invalid show_maybe value is one line");
            Check(setLawClause("testmod", "score_law", 3, 2.5f, &body, &state, &triggered, 1, 0,
                               -1) == 1 &&
                      setLawClause("testmod", "score_law", 4, 3.0f, nullptr, nullptr,
                                   twoEntries, 2, 0, -1) == 1 &&
                      setLawClause("testmod", "score_law", 5, 4.0f, &body, &state,
                                   twoEntries, 2, 0, -1) == 1 &&
                      setLawClause("testmod", "score_law", 6, 5.0f, &body, &state, initialEntry,
                                   1, 12, 1) == 1,
                  "weighted: the four weighted slots record with their entries");
            applyContent();
            auto* bytes = static_cast<unsigned char*>(lawObject);
            auto childrenAt = [](void* base, std::size_t offset) {
                auto* container = static_cast<unsigned char*>(base) + offset;
                auto** begin = *reinterpret_cast<void***>(container + 0x10);
                auto** end = *reinterpret_cast<void***>(container + 0x18);
                if (begin == nullptr || end == nullptr || end < begin) return 0;
                return static_cast<int>(end - begin);
            };
            auto entryCountAt = [bytes](std::size_t blockOffset) -> int {
                auto** begin = *reinterpret_cast<void***>(bytes + blockOffset + 0x10);
                auto** end = *reinterpret_cast<void***>(bytes + blockOffset + 0x18);
                if (begin == nullptr || end == nullptr || end < begin) return 0;
                return static_cast<int>(end - begin);
            };
            auto entryFactorAt = [bytes](std::size_t blockOffset, int index) -> int {
                auto** begin = *reinterpret_cast<void***>(bytes + blockOffset + 0x10);
                auto** end = *reinterpret_cast<void***>(bytes + blockOffset + 0x18);
                if (begin == nullptr || end == nullptr || index < 0 || begin + index >= end)
                    return -1;
                int factor = 0;
                std::memcpy(&factor,
                            static_cast<unsigned char*>(begin[index]) + 0x60, sizeof(factor));
                return factor;
            };
            float aiFactor = 0.0f;
            int defaultFactor = 0;
            int scoreFactor = 0;
            int acceptanceFactor = 0;
            int threshold = 0;
            std::memcpy(&aiFactor, bytes + 0x608 + 0x88, sizeof(aiFactor));
            std::memcpy(&defaultFactor, bytes + 0x698 + 0x88, sizeof(defaultFactor));
            std::memcpy(&scoreFactor, bytes + 0x728 + 0x88, sizeof(scoreFactor));
            std::memcpy(&acceptanceFactor, bytes + 0x7b8 + 0x88, sizeof(acceptanceFactor));
            std::memcpy(&threshold, bytes + 0x7b8 + 0x90, sizeof(threshold));
            Check(aiFactor == 2.5f && childrenAt(lawObject, 0x608 + 0x28) == 1 &&
                      entryCountAt(0x608) == 1 && entryFactorAt(0x608, 0) == 500,
                  "weighted: ai_will_do stores the float factor, base trigger and one 0x68 entry");
            Check(defaultFactor == 3 && entryCountAt(0x698) == 2 &&
                      entryFactorAt(0x698, 0) == 500 && entryFactorAt(0x698, 1) == 600 &&
                      childrenAt(lawObject, 0x698 + 0x28) == 0 && bytes[0x921] == 1,
                  "weighted: default_selection stores the int factor, two entries and sets the "
                  "+0x921 byte");
            Check(scoreFactor == 4 && childrenAt(lawObject, 0x728 + 0x28) == 1 &&
                      entryCountAt(0x728) == 2 && entryFactorAt(0x728, 0) == 500 &&
                      entryFactorAt(0x728, 1) == 600,
                  "weighted: third_party_score stores the int factor, base trigger and two entries");
            Check(acceptanceFactor == 5 && threshold == 12 && bytes[0x7b8 + 0x94] == 1 &&
                      childrenAt(lawObject, 0x7b8 + 0x28) == 1 && entryCountAt(0x7b8) == 1 &&
                      entryFactorAt(0x7b8, 0) == 500,
                  "weighted: ai_acceptance stores factor, yes_threshold, show_maybe and its entry");
            Check(clauseLive() == 7, "weighted: seven base/entry trigger clauses are live");
            int liveBefore = clauseLive();
            int freesBefore = clauseFrees();
            clearPending();
            Check(setLawClause("testmod", "score_law", 3, 0.25f, &body, &state, oneEntry, 1, 0,
                               -1) == 1 &&
                      setLawClause("testmod", "score_law", 4, 8.0f, nullptr, nullptr,
                                   oneEntry, 1, 0, -1) == 1 &&
                      setLawClause("testmod", "score_law", 5, 9.0f, &body, &state,
                                   onePlain, 1, 0, -1) == 1 &&
                      setLawClause("testmod", "score_law", 6, 10.0f, &body, &state, nullptr, 0,
                                   20, 0) == 1,
                  "weighted replace: all four weighted slots record replacements");
            Check(applyPendingLawClauses() == 4, "weighted replace: all four replacements apply");
            float replacedAi = 0.0f;
            int replacedDefault = 0;
            int replacedScore = 0;
            int replacedAcceptance = 0;
            int replacedThreshold = 0;
            std::memcpy(&replacedAi, bytes + 0x608 + 0x88, sizeof(replacedAi));
            std::memcpy(&replacedDefault, bytes + 0x698 + 0x88, sizeof(replacedDefault));
            std::memcpy(&replacedScore, bytes + 0x728 + 0x88, sizeof(replacedScore));
            std::memcpy(&replacedAcceptance, bytes + 0x7b8 + 0x88,
                        sizeof(replacedAcceptance));
            std::memcpy(&replacedThreshold, bytes + 0x7b8 + 0x90,
                        sizeof(replacedThreshold));
            Check(replacedAi == 0.25f && childrenAt(lawObject, 0x608 + 0x28) == 1 &&
                      entryCountAt(0x608) == 1 && entryFactorAt(0x608, 0) == 750,
                  "weighted replace: ai_will_do factor and entry are replaced");
            Check(replacedDefault == 8 && entryCountAt(0x698) == 1 &&
                      entryFactorAt(0x698, 0) == 750 && bytes[0x921] == 1,
                  "weighted replace: default_selection clears its two old entries and keeps the "
                  "+0x921 byte");
            Check(replacedScore == 9 && childrenAt(lawObject, 0x728 + 0x28) == 1 &&
                      entryCountAt(0x728) == 1 && entryFactorAt(0x728, 0) == 800,
                  "weighted replace: third_party_score clears both old entries and keeps one");
            Check(replacedAcceptance == 10 && replacedThreshold == 20 &&
                      bytes[0x7b8 + 0x94] == 0 &&
                      childrenAt(lawObject, 0x7b8 + 0x28) == 1 && entryCountAt(0x7b8) == 0,
                  "weighted replace: ai_acceptance clears its entry, writes threshold and resets "
                  "show_maybe");
            Check(clauseFrees() == freesBefore + 7 && clauseLive() == 5 &&
                      clauseLive() < liveBefore,
                  "weighted replace: old trigger children and entries are destroyed, five live "
                  "clauses remain");
            Check(destroyLawClauses(lawObject) == 5 && clauseLive() == 0,
                  "weighted: the attached clauses and entries tear down to zero live");
        }
        clearPending();
        resetApplied();
    }

    // A parsed law weighted block can reference a scripted_score_value: the parser appends the
    // score value's shared entry pointers into block+0x10 and its top-level trigger children into
    // block+0x38 (0x14082DCE0#L95-L141). Law's ClearScoreBlock must drop those pointers without
    // destroying the shared entry or trigger child, while still tearing down plugin-owned clauses.
    {
        resetAll();
        void* lawObject = SeedLawStandIn("shared_score_law", 0);
        Check(lawObject != nullptr, "law parsed layout: a seeded law stands in");
        if (lawObject != nullptr) {
            const int liveStart = clauseLive();
            auto* bytes = static_cast<unsigned char*>(lawObject);
            void* sharedEntry = SeedSuccessionVotingSharedEntry(lawObject, 0x608);
            void* sharedBase = SeedScoreBlockSharedBaseTrigger(lawObject, 0x608);
            auto entryCount = [bytes](std::size_t blockOffset) -> int {
                auto** begin = *reinterpret_cast<void***>(bytes + blockOffset + 0x10);
                auto** end = *reinterpret_cast<void***>(bytes + blockOffset + 0x18);
                if (begin == nullptr || end == nullptr || end < begin) return 0;
                return static_cast<int>(end - begin);
            };
            auto childCount = [bytes](std::size_t blockOffset) -> int {
                auto** begin =
                    *reinterpret_cast<void***>(bytes + blockOffset + 0x28 + 0x10);
                auto** end = *reinterpret_cast<void***>(bytes + blockOffset + 0x28 + 0x18);
                if (begin == nullptr || end == nullptr || end < begin) return 0;
                return static_cast<int>(end - begin);
            };
            void* sharedEntryVtable = nullptr;
            void* sharedBaseVtable = nullptr;
            if (sharedEntry != nullptr)
                std::memcpy(&sharedEntryVtable, sharedEntry, sizeof(sharedEntryVtable));
            if (sharedBase != nullptr)
                std::memcpy(&sharedBaseVtable, sharedBase, sizeof(sharedBaseVtable));
            Check(sharedEntry != nullptr && sharedBase != nullptr &&
                      entryCount(0x608) == 1 &&
                      SuccessionVotingClauseChildCount(sharedEntry) == 1 &&
                      childCount(0x608) == 1 &&
                      sharedEntryVtable == SuccessionVotingSharedVtable() &&
                      sharedBaseVtable == ScoreBlockSharedBaseTriggerVtable(),
                  "law parsed layout: ai_will_do holds one shared scripted_score_value entry and one shared trigger child");
            struct Spec {
                int factor;
                int reserved;
                void* body;
                void* state;
            };
            int body = 51;
            int state = 52;
            Spec replacement{500, 0, &body, &state};
            const int liveBefore = clauseLive();
            Check(setLawClause("testmod", "shared_score_law", 3, 2.5f, &body, &state,
                               &replacement, 1, 0, -1) == 1,
                  "law parsed layout: an ai_will_do replacement records");
            Check(applyPendingLawClauses() == 1, "law parsed layout: the replacement applies");
            float factor = 0.0f;
            std::memcpy(&factor, bytes + 0x608 + 0x88, sizeof(factor));
            auto** triggerBegin =
                *reinterpret_cast<void***>(bytes + 0x608 + 0x28 + 0x10);
            auto** triggerEnd = *reinterpret_cast<void***>(bytes + 0x608 + 0x28 + 0x18);
            void* newBase = triggerBegin != nullptr && triggerEnd != nullptr &&
                                    triggerEnd > triggerBegin
                                ? triggerBegin[0]
                                : nullptr;
            void* newBaseVtable = nullptr;
            if (newBase != nullptr)
                std::memcpy(&newBaseVtable, newBase, sizeof(newBaseVtable));
            auto** entriesBegin = *reinterpret_cast<void***>(bytes + 0x608 + 0x10);
            auto** entriesEnd = *reinterpret_cast<void***>(bytes + 0x608 + 0x18);
            void* newEntry = entriesBegin != nullptr && entriesEnd != nullptr &&
                                     entriesEnd > entriesBegin
                                 ? entriesBegin[0]
                                 : nullptr;
            int newEntryFactor = 0;
            if (newEntry != nullptr)
                std::memcpy(&newEntryFactor, static_cast<unsigned char*>(newEntry) + 0x60,
                            sizeof(newEntryFactor));
            Check(factor == 2.5f && childCount(0x608) == 1 && entryCount(0x608) == 1 &&
                      newEntryFactor == 500 && newBase != nullptr &&
                      newBase != sharedBase &&
                      newBaseVtable != ScoreBlockSharedBaseTriggerVtable() &&
                      newEntry != sharedEntry && clauseLive() == liveBefore + 2,
                  "law parsed layout: ai_will_do is refilled with its own base trigger and one 0x68 entry");
            Check(SuccessionVotingSharedClauseDestroys() == 0 &&
                      SuccessionVotingSharedChildDestroys() == 0 &&
                      ScoreBlockSharedBaseTriggerDestroys() == 0 &&
                      sharedEntryVtable == SuccessionVotingSharedVtable() &&
                      sharedBaseVtable == ScoreBlockSharedBaseTriggerVtable() &&
                      SuccessionVotingClauseChildCount(sharedEntry) == 1,
                  "law parsed layout: the shared entry, its child and the shared trigger child survive the replacement untouched");
            const int liveAfterFirst = clauseLive();
            const int freesAfterFirst = clauseFrees();
            clearPending();
            resetApplied();
            Check(setLawClause("testmod", "shared_score_law", 3, 1.5f, &body, &state, nullptr,
                               0, 0, -1) == 1 &&
                      applyPendingLawClauses() == 1,
                  "law parsed layout: a second ai_will_do replacement applies");
            Check(childCount(0x608) == 1 && entryCount(0x608) == 0 &&
                      clauseFrees() == freesAfterFirst + 2 &&
                      clauseLive() == liveAfterFirst - 1 &&
                      ScoreBlockSharedBaseTriggerDestroys() == 0 &&
                      SuccessionVotingSharedClauseDestroys() == 0,
                  "law parsed layout: the plugin's own base trigger and entry are destroyed while the shared children survive");
            Check(destroyLawClauses(lawObject) == 1 && clauseLive() == liveStart,
                  "law parsed layout: teardown closes the clause balance");
        }
        clearPending();
        resetApplied();
    }

    // Modify-existing: a declaration naming a seeded law writes scalars and replaces only the
    // clause slot it supplies; an omitted slot keeps its original child.
    {
        resetAll();
        void* existing = SeedLawStandIn("shipped_clause_law", 0);
        Check(existing != nullptr, "modify clauses: a seeded law stands in");
        if (existing != nullptr) {
            int body = 41;
            int state = 42;
            Check(setDefinitionClause("law", "oldmod", "shipped_clause_law", "allow", 0, &body,
                                      &state) == 1 &&
                      setDefinitionClause("law", "oldmod", "shipped_clause_law", "effect", 0,
                                          &body, &state) == 1,
                  "modify clauses: two original managed children attach");
            Check(applyPendingClauses() == 2, "modify clauses: both attach");
            auto* bytes = static_cast<unsigned char*>(existing);
            auto** allowBegin = *reinterpret_cast<void***>(bytes + 0x428 + 0x10);
            auto** effectBegin = *reinterpret_cast<void***>(bytes + 0x4e8 + 0x10);
            void* oldAllowChild = allowBegin != nullptr ? allowBegin[0] : nullptr;
            void* oldEffectChild = effectBegin != nullptr ? effectBegin[0] : nullptr;
            int liveBefore = clauseLive();
            int freesBefore = clauseFrees();
            clearPending();
            resetApplied();
            WireFields scalar;
            scalar.integer("vassal_opinion", 17);
            Check(declareContent("law", "testmod", "shipped_clause_law", 0, 0, scalar.fields,
                                 scalar.count) == 1,
                  "modify clauses: a declaration naming the seeded law records");
            int newBody = 43;
            Check(setDefinitionClause("law", "testmod", "shipped_clause_law", "allow", 1,
                                      &newBody, &state) == 1,
                  "modify clauses: the supplied allow replacement records");
            applyContent();
            auto** allowAfter = *reinterpret_cast<void***>(bytes + 0x428 + 0x10);
            auto** effectAfter = *reinterpret_cast<void***>(bytes + 0x4e8 + 0x10);
            int vassal = 0;
            std::memcpy(&vassal, bytes + 0x8dc, sizeof(vassal));
            Check(findLaw("shipped_clause_law") == existing && vassal == 17,
                  "modify clauses: the law is written into, not shadowed, and its scalar lands");
            Check(allowAfter != nullptr && allowAfter[0] != nullptr &&
                      effectAfter != nullptr && effectAfter[0] == oldEffectChild &&
                      clauseFrees() == freesBefore + 1 && clauseLive() == liveBefore,
                  "modify clauses: allow was replaced, the omitted effect child is left alone");
            (void)oldAllowChild;
            Check(destroyLawClauses(existing) == 2 && clauseLive() == 0,
                  "modify clauses: both remaining clauses tear down to zero live");
        }
        clearPending();
        resetApplied();
    }

    // A refused Law declaration's clauses must not apply; an explicit DefinitionClause with
    // no matching Law declaration still installs.
    {
        resetAll();
        void* existing = SeedLawStandIn("refused_clause_law", 0);
        Check(existing != nullptr, "refused declaration: a seeded law stands in");
        if (existing != nullptr) {
            auto* bytes = static_cast<unsigned char*>(existing);
            int body = 51;
            int state = 52;
            Check(setDefinitionClause("law", "oldmod", "refused_clause_law", "allow", 0,
                                      &body, &state) == 1,
                  "refused declaration: an original allow child attaches");
            Check(applyPendingClauses() == 1, "refused declaration: the original child applies");
            auto** allowBefore = *reinterpret_cast<void***>(bytes + 0x428 + 0x10);
            void* originalChild = allowBefore != nullptr ? allowBefore[0] : nullptr;
            int freesBefore = clauseFrees();
            int liveBefore = clauseLive();
            clearPending();
            resetApplied();
            WireFields bad;
            bad.integer("section", 0);
            Check(declareContent("law", "testmod", "refused_clause_law", 0, 0, bad.fields,
                                 bad.count) == 1,
                  "refused declaration: the section declaration records");
            Check(setDefinitionClause("law", "testmod", "refused_clause_law", "allow", 1,
                                      &body, &state) == 1,
                  "refused declaration: a matching allow replacement records");
            applyContent();
            auto** allowAfter = *reinterpret_cast<void***>(bytes + 0x428 + 0x10);
            Check(PluginLogged("field 'section' cannot change on an existing law") &&
                      allowAfter != nullptr && allowAfter[0] == originalChild &&
                      clauseFrees() == freesBefore && clauseLive() == liveBefore,
                  "refused declaration: the matching clause install is skipped and the existing "
                  "allow child is unchanged");
            clearPending();
            resetApplied();
            Check(declareContent("law", "testmod", "refused_clause_law", 0, 0, bad.fields,
                                 bad.count) == 1,
                  "explicit clause: the refused declaration records again");
            Check(setDefinitionClause("law", "explicitmod", "refused_clause_law", "allow", 1,
                                      &body, &state) == 1,
                  "explicit clause: an install with no matching Law declaration records");
            applyContent();
            auto** allowExplicit = *reinterpret_cast<void***>(bytes + 0x428 + 0x10);
            Check(allowExplicit != nullptr && allowExplicit[0] != nullptr &&
                      clauseFrees() == freesBefore + 1 && clauseLive() == liveBefore,
                  "explicit clause: an install without a matching Law declaration still applies");
            Check(destroyLawClauses(existing) == 1 && clauseLive() == 0,
                  "refused declaration: the surviving clause tears down to zero live");
        }
        clearPending();
        resetApplied();
    }

    setContentRegistry(nullptr);
    setContentRva(0, nullptr);
    ResetLawStandIn();
    // The law ctor is the shared 0x940 class; later tests count that stand-in from zero.
    g_decisionCtors = 0;
}

}  // namespace ck2net_test
