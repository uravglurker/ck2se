// The trait content kind: descriptor/layout, create with ordinal continuation and the loader
// fan-out, the u16 ordinal cap, modify-existing safe fields and the create-only/derived refusals.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

namespace {

const ck2net::Ck2NetFieldDesc* TraitField(const ck2net::Ck2NetKindDesc& kind, const char* script) {
    if (kind.fields == nullptr || script == nullptr) return nullptr;
    for (std::uint32_t index = 0; index < kind.fieldCount; ++index) {
        if (std::strcmp(kind.fields[index].script, script) == 0) return &kind.fields[index];
    }
    return nullptr;
}

std::string TraitString(void* object, std::size_t offset) {
    return std::string(MsStringText(static_cast<unsigned char*>(object) + offset));
}

bool TraitVectorHas(std::size_t vectorOffset, void* object) {
    const int count = TraitStandInVectorCount(vectorOffset);
    for (int index = 0; index < count; ++index) {
        if (TraitStandInVectorAt(vectorOffset, index) == object) return true;
    }
    return false;
}

template <typename T>
T ReadAt(const void* object, std::size_t offset) {
    T value{};
    std::memcpy(&value, static_cast<const unsigned char*>(object) + offset, sizeof(T));
    return value;
}

struct FieldBuilder {
    ck2net::content::DeclaredField fields[48] = {};
    int count = 0;

    void Int(const char* name, long long value, ck2net::Ck2NetValueType type = ck2net::Ck2NetValueType::Int32) {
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

void RunTraitTests(HMODULE module) {
    std::printf("\n[trait: content kind, create fan-out, u16 cap, modify-existing]\n");
    using namespace ck2net;
    using namespace ck2net::content;

    auto declareContent = reinterpret_cast<int (*)(const char*, const char*, const char*, int, int,
                                                   const DeclaredField*, int)>(
        GetProcAddress(module, "Ck2NetTest_DeclareContent"));
    auto applyContent = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ApplyContent"));
    auto resetApplied = reinterpret_cast<void (*)()>(
        GetProcAddress(module, "Ck2NetTest_ResetContentApplied"));
    auto clearPending = reinterpret_cast<void (*)()>(
        GetProcAddress(module, "Ck2NetTest_ClearPendingContent"));
    auto setContentRegistry = reinterpret_cast<void (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_SetContentRegistry"));
    auto traitObject = reinterpret_cast<void* (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_TraitObject"));
    auto setDefinitionClause = reinterpret_cast<int (*)(const char*, const char*, const char*,
                                                        const char*, int, void*, void*)>(
        GetProcAddress(module, "Ck2NetTest_SetDefinitionClause"));
    auto applyPendingClauses = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ApplyPendingDefinitionClauses"));
    auto destroyClauseSlot = reinterpret_cast<int (*)(void*, int)>(
        GetProcAddress(module, "Ck2NetTest_DestroyClauseSlot"));
    auto clauseLive = reinterpret_cast<int (*)()>(GetProcAddress(module, "Ck2NetTest_ClauseLive"));
    Check(declareContent != nullptr && applyContent != nullptr && resetApplied != nullptr &&
              clearPending != nullptr && setContentRegistry != nullptr &&
              traitObject != nullptr && setDefinitionClause != nullptr &&
              applyPendingClauses != nullptr && destroyClauseSlot != nullptr &&
              clauseLive != nullptr,
          "the trait content seams are exported");
    if (declareContent == nullptr || applyContent == nullptr || resetApplied == nullptr ||
        clearPending == nullptr || setContentRegistry == nullptr || traitObject == nullptr ||
        setDefinitionClause == nullptr || applyPendingClauses == nullptr ||
        destroyClauseSlot == nullptr || clauseLive == nullptr)
        return;
    clearPending();

    // Descriptor and fields: shape C, hash+vector insert, ordinal saved, 74 rows, one width>0
    // row per engine slot with width-0 aliases, the potential clause and the create-only flags.
    {
        const Ck2NetKindDesc& kind = trait::kKind;
        Check(kind.size == 0xfb0u && kind.ctor == 18399u && kind.finaliser == 18424u &&
                  kind.registry.rva == 0x1667540u && kind.registry.indirect == 1u &&
                  kind.registry.add == 0u && kind.idField == 0xe8c && kind.idWidth == 4 &&
                  kind.nameOffset == 0x368 && kind.shape == Ck2NetShape::C &&
                  kind.insert.kind == Ck2NetInsert::HashVector && kind.insert.helper == 18443u &&
                  kind.insert.push == 2900u && kind.finaliserScope == Ck2NetScope::Object &&
                  kind.save == Ck2NetSave::Ordinal && kind.idRule == Ck2NetIdRule::NextOrdinal,
              "descriptor: trait is shape C hash+vector into DB rva 0x1667540, size 0xfb0, "
              "ordinal at +0xe8c, object finaliser 18424, saved by ordinal");
        Check(kind.fieldCount == 74u, "fields: trait carries all 74 descriptor rows");
        const Ck2NetFieldDesc* hidden = TraitField(kind, "hidden");
        const Ck2NetFieldDesc* hiddenFromOthers = TraitField(kind, "hidden_from_others");
        const Ck2NetFieldDesc* sameTrait = TraitField(kind, "same_trait_visibility");
        const Ck2NetFieldDesc* childAlias = TraitField(kind, "child_compliment_adj");
        const Ck2NetFieldDesc* attribute = TraitField(kind, "attribute");
        const Ck2NetFieldDesc* combat = TraitField(kind, "combat");
        const Ck2NetFieldDesc* potential = TraitField(kind, "potential");
        const Ck2NetFieldDesc* opposites = TraitField(kind, "opposites");
        const Ck2NetFieldDesc* education = TraitField(kind, "education");
        const Ck2NetFieldDesc* rulerCost = TraitField(kind, "ruler_designer_cost");
        Check(hidden != nullptr && hidden->offset == 0xe88 && hidden->width == 4 &&
                  hidden->type == Ck2NetValueType::Int32 &&
                  hiddenFromOthers != nullptr && hiddenFromOthers->offset == 0xe88 &&
                  hiddenFromOthers->width == 0 &&
                  std::strcmp(hiddenFromOthers->write, "trait-visibility") == 0 &&
                  sameTrait != nullptr && sameTrait->offset == 0xe88 && sameTrait->width == 0 &&
                  std::strcmp(sameTrait->write, "trait-visibility") == 0,
              "fields: one width>0 visibility row at +0xe88 and two width-0 alias rows");
        Check(childAlias != nullptr && childAlias->offset == 0x520 && childAlias->width == 0 &&
                  childAlias->type == Ck2NetValueType::LocKey &&
                  std::strcmp(childAlias->write, "trait-string-alias") == 0,
              "fields: child_compliment_adj is a width-0 alias at +0x520, not a second 0x20 row");
        Check(attribute != nullptr && attribute->offset == 0xf10 &&
                  attribute->type == Ck2NetValueType::Enum &&
                  (attribute->access & kCreateOnly) != 0 && std::strcmp(attribute->defaultValue, "0") == 0 &&
                  combat != nullptr && combat->offset == 0xe00 &&
                  combat->type == Ck2NetValueType::Enum &&
                  std::strcmp(combat->defaultValue, "5") == 0,
              "fields: attribute and combat are enums with defaults 0 and 5, attribute create-only");
        Check(potential != nullptr && potential->offset == 0xf38 &&
                  potential->type == Ck2NetValueType::ClauseTrigger &&
                  std::strcmp(potential->write, "clause-into-compound") == 0 &&
                  opposites != nullptr && opposites->offset == 0xe08 &&
                  opposites->type == Ck2NetValueType::ActionList &&
                  std::strcmp(opposites->write, "job-title-action-list") == 0 &&
                  (opposites->access & kCreateOnly) != 0,
              "fields: potential is the +0xf38 clause slot and opposites is the create-only "
              "action list at +0xe08");
        Check(education != nullptr && (education->access & kCreateOnly) != 0 &&
                  rulerCost != nullptr && (rulerCost->access & kCreateOnly) == 0,
              "fields: category flags are create-only and ruler_designer_cost stays mod-writable");
    }

    // Create: ordinal continuation, hash+vector insert, the category/cached/name fan-out, the
    // modifier block, the opposites list and the finaliser run once on new traits only.
    {
        ResetTraitStandIn();
        void* brave = SeedTraitStandIn("brave", 1);
        void* genius = SeedTraitStandIn("genius", 2);
        Check(brave != nullptr && genius != nullptr, "create: shipped traits seed");
        setContentRegistry(TraitStandInSlot());

        FieldBuilder first;
        first.Bool("personality", true);
        first.Int("inherit_chance", 5);
        first.Bool("education", true);
        first.Int("attribute", 1);
        first.Bool("is_health", true);
        first.Bool("lifestyle", true);
        first.Bool("is_epidemic", true);
        first.Bool("leader", true);
        first.Int("caste_tier", 2);
        first.String("religious_branch", "catholic");
        first.Bool("childhood", true);
        first.Bool("is_symptom", true);
        first.Int("hidden", 3);
        first.String("male_insult", "PROBE_MALE");
        const char* oppositesItems[2] = {"brave", "genius"};
        first.List("opposites", oppositesItems, 2);
        first.Float("martial", 2.0f);
        Check(declareContent("trait", "testmod", "ck2net_probe_trait", 10, 1, first.fields,
                             first.count) == 1,
              "create: a trait declaration with category flags, fields and modifiers records");

        FieldBuilder second;
        second.Int("ruler_designer_cost", 77);
        Check(declareContent("trait", "testmod", "twin", 11, 1, second.fields, second.count) == 1,
              "create: a second new trait named twin records");

        applyContent();
        void* firstObject = FindTraitStandIn("ck2net_probe_trait");
        void* secondObject = FindTraitStandIn("twin");
        Check(firstObject != nullptr && secondObject != nullptr &&
                  traitObject("ck2net_probe_trait") == firstObject &&
                  traitObject("twin") == secondObject,
              "create: both traits resolve by name through the DB's own trait finder");
        Check(ReadAt<std::uint32_t>(firstObject, 0xe8c) == 3u &&
                  ReadAt<std::uint32_t>(secondObject, 0xe8c) == 4u,
              "create: ordinals continue above the shipped max (3 and 4)");
        Check(TraitStandInVectorAt(0x10, 0) != nullptr &&
                  TraitStandInVectorAt(0x10, 3) == firstObject &&
                  TraitStandInVectorAt(0x10, 4) == secondObject &&
                  g_traitHashInsertCalls == 2,
              "create: each new trait is pushed at the ordinal index of DB+0x10 and hash-inserted");
        Check(g_traitFinaliseCalls == 2 && g_traitFinaliseNames.size() == 2 &&
                  g_traitFinaliseNames[0] == "ck2net_probe_trait" &&
                  g_traitFinaliseNames[1] == "twin",
              "create: the object finaliser ran once per new trait");
        Check(g_traitFinaliseOpposites.size() == 2 &&
                  g_traitFinaliseOpposites[0] == "ck2net_probe_trait:brave" &&
                  g_traitFinaliseOpposites[1] == "ck2net_probe_trait:genius",
              "create: the finaliser saw the opposites list in order");

        Check(TraitVectorHas(0xd0, firstObject) && TraitVectorHas(0xe8, firstObject) &&
                  TraitVectorHas(0x100, firstObject) && TraitVectorHas(0x118, firstObject) &&
                  TraitVectorHas(0x130, firstObject) && TraitVectorHas(0x148, firstObject) &&
                  TraitVectorHas(0x160, firstObject) && TraitVectorHas(0x178, firstObject) &&
                  TraitVectorHas(0x190, firstObject) && TraitVectorHas(0x1a8, firstObject),
              "create: the loader category fan-out fills every vector the flags drive");
        Check(TraitVectorHas(0xa0, firstObject) && TraitVectorHas(0x70, firstObject) &&
                  !TraitVectorHas(0xb8, firstObject) && TraitVectorHas(0xb8, secondObject),
              "create: an education trait joins +0xa0 and its attribute vector, an ordinary one "
              "joins +0xb8");
        auto* database = static_cast<unsigned char*>(TraitStandInDatabase());
        void* tier2 = nullptr;
        void* tier1 = nullptr;
        void* twinCached = nullptr;
        std::memcpy(&tier2, database + 0x250, sizeof(tier2));
        std::memcpy(&tier1, database + 0x240, sizeof(tier1));
        std::memcpy(&twinCached, database + 0x200, sizeof(twinCached));
        Check(tier2 == firstObject && tier1 == nullptr && twinCached == secondObject &&
                  ReadAt<unsigned char>(secondObject, 0xf21) == 1,
              "create: cached trait pointers follow caste_tier and the special name table");
        Check(ReadAt<unsigned char>(firstObject, 0xe88) == 3 &&
                  TraitString(firstObject, 0x440) == "PROBE_MALE" &&
                  TraitString(firstObject, 0xe68) == "catholic",
              "create: the visibility code, loc-key text and religious_branch string land");
        Check(ReadAt<std::int32_t>(firstObject, 0x28 + 85 * 4) == 2000 &&
                  ReadAt<unsigned char>(firstObject, 0x391) == 0 &&
                  ReadAt<std::int32_t>(secondObject, 0x28 + 85 * 4) == 0 &&
                  ReadAt<unsigned char>(secondObject, 0x391) == 1,
              "create: the modifier block writer stores martial x1000 into slot 85 and clears +0x391");
        Check(ReadAt<std::int32_t>(firstObject, 0xee8) == 100 &&
                  ReadAt<std::int32_t>(secondObject, 0xee8) == 77 &&
                  ReadAt<unsigned char>(secondObject, 0xee4) == 1,
              "create: the finaliser adds its computed cost only when ruler_designer_cost was not "
              "given; an explicit cost sets +0xee4 and stays 77");
        Check(ReadAt<std::int32_t>(secondObject, 0xe00) == 5 &&
                  ReadAt<unsigned char>(secondObject, 0xeec) == 1 &&
                  ReadAt<unsigned char>(secondObject, 0xf2e) == 1,
              "create: the ctor defaults combat 5, customizer 1 and can_hold_titles 1 survive");

        const int liveBefore = clauseLive();
        int state = 3;
        int body = 4;
        Check(setDefinitionClause("trait", "testmod", "ck2net_probe_trait", "potential", 0, &body,
                                  &state) == 1 &&
                  applyPendingClauses() == 1,
              "clause: the trait potential slot installs through the definition clause seam");
        auto** begin = *reinterpret_cast<void***>(static_cast<unsigned char*>(firstObject) + 0xf38 + 0x10);
        auto** end = *reinterpret_cast<void***>(static_cast<unsigned char*>(firstObject) + 0xf38 + 0x18);
        Check(begin != nullptr && end == begin + 1 && *begin != nullptr &&
                  clauseLive() == liveBefore + 1,
              "clause: the installed managed child is the one child of the +0xf38 block");
        Check(destroyClauseSlot(firstObject, 0xf38) == 1 && clauseLive() == liveBefore,
              "clause: the potential child tears down cleanly");

        clearPending();
        resetApplied();
        setContentRegistry(nullptr);
        ResetTraitStandIn();
    }

    // Fan-out corner cases: legit_bastard sets both the cached pointer +0x1d8 and the bastard
    // byte +0xf1a, and an education trait whose attribute is outside 0..4 joins only +0xa0 (no
    // attribute vector), matching the loader.
    {
        ResetTraitStandIn();
        setContentRegistry(TraitStandInSlot());
        FieldBuilder legit;
        Check(declareContent("trait", "testmod", "legit_bastard", 1, 1, legit.fields, 0) == 1,
              "fan-out: the legit_bastard declaration records");
        FieldBuilder badEducation;
        badEducation.Bool("education", true);
        badEducation.Int("attribute", 9);
        Check(declareContent("trait", "testmod", "ck2net_probe_bad_edu", 2, 1,
                             badEducation.fields, badEducation.count) == 1,
              "fan-out: the out-of-range education trait declaration records");
        applyContent();
        void* legitObject = FindTraitStandIn("legit_bastard");
        void* badEducationObject = FindTraitStandIn("ck2net_probe_bad_edu");
        void* cachedLegit = nullptr;
        if (legitObject != nullptr) {
            auto* database = static_cast<unsigned char*>(TraitStandInDatabase());
            std::memcpy(&cachedLegit, database + 0x1d8, sizeof(cachedLegit));
        }
        Check(legitObject != nullptr && cachedLegit == legitObject &&
                  ReadAt<unsigned char>(legitObject, 0xf1a) == 1,
              "fan-out: legit_bastard writes cached pointer +0x1d8 and the +0xf1a bastard flag");
        Check(badEducationObject != nullptr && TraitVectorHas(0xa0, badEducationObject) &&
                  !TraitVectorHas(0x28, badEducationObject) &&
                  !TraitVectorHas(0x40, badEducationObject) &&
                  !TraitVectorHas(0x58, badEducationObject) &&
                  !TraitVectorHas(0x70, badEducationObject) &&
                  !TraitVectorHas(0x88, badEducationObject),
              "fan-out: an out-of-range education attribute pushes no attribute vector and stays "
              "in +0xa0");
        clearPending();
        resetApplied();
        setContentRegistry(nullptr);
        ResetTraitStandIn();
    }

    // Modify-existing: a shipped name writes its safe fields and modifier block onto the existing
    // object with no construct/insert/finalise; a new declaration in the same batch still takes
    // the next ordinal (the existing declaration does not consume one).
    {
        ResetTraitStandIn();
        void* brave = SeedTraitStandIn("brave", 1);
        Check(brave != nullptr, "modify: the shipped trait seeds");
        setContentRegistry(TraitStandInSlot());

        FieldBuilder modify;
        modify.Int("ai_honor", 12);
        modify.Int("church_opinion", 4);
        modify.Int("birth", 3);
        modify.Int("leadership_traits", 1);
        modify.Int("both_parent_has_trait_inherit_chance", 7);
        modify.Int("combat", 2);
        modify.Bool("blinding", true);
        modify.Bool("cannot_marry", true);
        modify.Bool("rebel_inherited", true);
        modify.Bool("religious", true);
        modify.Bool("prevent_decadence", true);
        modify.Bool("succession_gfx", true);
        modify.Bool("vice", true);
        modify.Bool("virtue", true);
        modify.Bool("is_illness", true);
        modify.Bool("customizer", true);
        modify.Int("same_trait_visibility", 1);
        modify.String("male_insult", "NEWKEY");
        modify.String("child_compliment_adj", "CHILD_ALIAS");
        modify.Int("ruler_designer_cost", 42);
        modify.Float("martial", 3.0f);
        Check(declareContent("trait", "testmod", "brave", 1, 1, modify.fields, modify.count) == 1,
              "modify: a shipped trait declaration records");

        FieldBuilder created;
        created.Bool("personality", true);
        Check(declareContent("trait", "testmod", "ck2net_probe_new", 2, 1, created.fields,
                             created.count) == 1,
              "modify: a new trait in the same batch records");
        applyContent();

        void* newTrait = FindTraitStandIn("ck2net_probe_new");
        Check(FindTraitStandIn("brave") == brave && newTrait != nullptr,
              "modify: the shipped trait stays the only object under its name and the new one exists");
        Check(g_traitHashInsertCalls == 1 && g_traitFinaliseCalls == 1 &&
                  g_traitFinaliseNames.size() == 1 &&
                  g_traitFinaliseNames[0] == "ck2net_probe_new",
              "modify: nothing was inserted or finalised for the existing trait");
        Check(ReadAt<std::uint32_t>(newTrait, 0xe8c) == 2u &&
                  TraitStandInVectorAt(0x10, 2) == newTrait,
              "modify: the new trait takes ordinal 2 - the existing declaration consumed none");
        Check(ReadAt<std::int32_t>(brave, 0xe90) == 12 &&
                  ReadAt<std::int32_t>(brave, 0xea4) == 4 &&
                  ReadAt<std::int32_t>(brave, 0xef4) == 3 &&
                  ReadAt<std::int32_t>(brave, 0xef0) == 1 &&
                  ReadAt<std::int32_t>(brave, 0xee0) == 7 &&
                  ReadAt<std::int32_t>(brave, 0xe00) == 2,
              "modify: AI, opinion, birth, leadership, inherit-chance and combat fields are written");
        Check(ReadAt<unsigned char>(brave, 0xf27) == 1 &&
                  ReadAt<unsigned char>(brave, 0xf26) == 1 &&
                  ReadAt<unsigned char>(brave, 0xf29) == 1 &&
                  ReadAt<unsigned char>(brave, 0xf2a) == 1 &&
                  ReadAt<unsigned char>(brave, 0xf2b) == 1 &&
                  ReadAt<unsigned char>(brave, 0xf33) == 1 &&
                  ReadAt<unsigned char>(brave, 0xf31) == 1 &&
                  ReadAt<unsigned char>(brave, 0xf32) == 1 &&
                  ReadAt<unsigned char>(brave, 0xf07) == 1 &&
                  ReadAt<unsigned char>(brave, 0xeec) == 1,
              "modify: the plain flags are written onto the shipped object");
        Check(ReadAt<unsigned char>(brave, 0xe88) == 1 &&
                  TraitString(brave, 0x440) == "NEWKEY" &&
                  TraitString(brave, 0x520) == "CHILD_ALIAS",
              "modify: the visibility alias writes code 1 and the text keys (including the "
              "child_compliment_adj alias at +0x520) are written");
        Check(ReadAt<std::int32_t>(brave, 0x28 + 85 * 4) == 3000 &&
                  ReadAt<unsigned char>(brave, 0x391) == 0,
              "modify: the modifier block values are written onto the existing trait");
        Check(ReadAt<std::int32_t>(brave, 0xee8) == 42 &&
                  ReadAt<unsigned char>(brave, 0xee4) == 1,
              "modify: ruler_designer_cost writes 42 and mirrors +0xee4 so the finaliser stays out");

        clearPending();
        resetApplied();
        FieldBuilder hiddenAlias;
        hiddenAlias.Int("hidden_from_others", 1);
        Check(declareContent("trait", "testmod", "brave", 1, 1, hiddenAlias.fields,
                             hiddenAlias.count) == 1,
              "modify: the hidden_from_others alias declaration records");
        applyContent();
        Check(ReadAt<unsigned char>(brave, 0xe88) == 2,
              "modify: the hidden_from_others alias writer stores visibility code 2");

        clearPending();
        resetApplied();
        setContentRegistry(nullptr);
        ResetTraitStandIn();
    }

    // Create-only and derived refusals, and the Order rules.
    {
        ResetTraitStandIn();
        void* brave = SeedTraitStandIn("brave", 1);
        setContentRegistry(TraitStandInSlot());
        {
            clearPending();
            resetApplied();
            FieldBuilder education;
            education.Bool("education", true);
            declareContent("trait", "testmod", "brave", 1, 1, education.fields, education.count);
            applyContent();
            Check(PluginLogged("mod 'testmod' kind 'trait' declaration 'brave' refused: field "
                               "'education' cannot change on an existing definition (create-only)") &&
                      ReadAt<unsigned char>(brave, 0xf14) == 0,
                  "refusal: education is create-only on an existing trait, one line, nothing written");
        }
        {
            clearPending();
            resetApplied();
            FieldBuilder attribute;
            attribute.Int("attribute", 3);
            declareContent("trait", "testmod", "brave", 1, 1, attribute.fields, attribute.count);
            applyContent();
            Check(PluginLogged("field 'attribute' cannot change on an existing definition "
                               "(create-only)") &&
                      ReadAt<std::int32_t>(brave, 0xf10) == 0,
                  "refusal: attribute is create-only on an existing trait");
        }
        {
            clearPending();
            resetApplied();
            FieldBuilder opposites;
            const char* items[1] = {"craven"};
            opposites.List("opposites", items, 1);
            declareContent("trait", "testmod", "brave", 1, 1, opposites.fields, opposites.count);
            applyContent();
            Check(PluginLogged("field 'opposites' cannot change on an existing definition "
                               "(create-only)") &&
                      ReadAt<void*>(brave, 0xe08) == nullptr,
                  "refusal: opposites is create-only on an existing trait and the list stays empty");
        }
        {
            clearPending();
            resetApplied();
            FieldBuilder derived;
            derived.Int("opinions", 1);
            Check(declareContent("trait", "testmod", "brave", 1, 1, derived.fields, derived.count) == 0 &&
                      PluginLogged("field 'opinions' is the deprecated opinions list this build "
                                   "does not carry"),
                  "refusal: an omitted/derived engine key is refused with one line");
        }
        {
            clearPending();
            resetApplied();
            FieldBuilder tolerates;
            tolerates.Int("tolerates_catholic", 1);
            Check(declareContent("trait", "testmod", "brave", 1, 1, tolerates.fields,
                                 tolerates.count) == 0 &&
                      PluginLogged("field 'tolerates_catholic' is a dynamic religion prefix this "
                                   "build does not carry"),
                  "refusal: an omitted dynamic trait prefix is refused with one line");
        }
        {
            clearPending();
            resetApplied();
            FieldBuilder noOrder;
            noOrder.Bool("personality", true);
            Check(declareContent("trait", "testmod", "ck2net_probe_no_order", 0, 0, noOrder.fields,
                                 noOrder.count) == 1,
                  "order: a declaration without $order records");
            applyContent();
            Check(PluginLogged("order is required for a kind saved by ordinal") &&
                      FindTraitStandIn("ck2net_probe_no_order") == nullptr,
                  "order: a trait declaration without Order is refused with one line");
        }
        {
            clearPending();
            resetApplied();
            FieldBuilder explicitCost;
            explicitCost.Int("ruler_designer_cost", 8);
            Check(declareContent("trait", "testmod", "brave", 0, 0, explicitCost.fields,
                                 explicitCost.count) == 1,
                  "order: a modify-existing declaration without $order records");
            applyContent();
            Check(PluginLogged("order is required for a kind saved by ordinal") &&
                      ReadAt<std::int32_t>(brave, 0xee8) == 0,
                  "order: Order is required on an existing trait too, and its cost stays unwritten");
        }
        {
            clearPending();
            resetApplied();
            FieldBuilder one;
            FieldBuilder two;
            Check(declareContent("trait", "testmod", "ck2net_probe_dup_a", 5, 1, one.fields, 0) == 1 &&
                      declareContent("trait", "testmod", "ck2net_probe_dup_b", 5, 1, two.fields, 0) == 1,
                  "order: two declarations with the same order record");
            applyContent();
            Check(PluginLogged("order 5 already used by 'ck2net_probe_dup_a'") &&
                      FindTraitStandIn("ck2net_probe_dup_a") == nullptr &&
                      FindTraitStandIn("ck2net_probe_dup_b") == nullptr,
                  "order: a duplicate order refuses the kind and builds nothing");
        }
        clearPending();
        resetApplied();
        setContentRegistry(nullptr);
        ResetTraitStandIn();
    }

    // The u16 ordinal cap: an id above 0xffff aliases when the engine truncates it to short.
    {
        ResetTraitStandIn();
        SeedTraitStandIn("at_cap", 0xffffu);
        setContentRegistry(TraitStandInSlot());
        clearPending();
        resetApplied();
        Check(declareContent("trait", "testmod", "ck2net_probe_over", 1, 1, nullptr, 0) == 1,
              "cap: a declaration over the full u16 space records");
        applyContent();
        Check(PluginLogged("holds no room past 65535") &&
                  FindTraitStandIn("ck2net_probe_over") == nullptr,
              "cap: an ordinal above 0xffff is refused with one line and nothing is built");
        clearPending();
        resetApplied();
        setContentRegistry(nullptr);
        ResetTraitStandIn();
    }
    {
        ResetTraitStandIn();
        SeedTraitStandIn("near_cap", 0xfffeu);
        setContentRegistry(TraitStandInSlot());
        clearPending();
        resetApplied();
        Check(declareContent("trait", "testmod", "ck2net_probe_cap", 1, 1, nullptr, 0) == 1,
              "cap: a declaration with id 0xffff available records");
        applyContent();
        void* object = FindTraitStandIn("ck2net_probe_cap");
        Check(object != nullptr && ReadAt<std::uint32_t>(object, 0xe8c) == 0xffffu,
              "cap: 0xffff itself is still a valid u16 ordinal");
        clearPending();
        resetApplied();
        setContentRegistry(nullptr);
        ResetTraitStandIn();
    }
}

}  // namespace ck2net_test
