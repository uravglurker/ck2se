// The wonder and wonder_upgrade content kinds: shape A3 vector insert, plugin-side linear name
// scan, reversed ctor args, fields, create-only handlers, modifier blocks, clauses, weighted
// block and modify-existing rules.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

namespace {

const ck2net::Ck2NetFieldDesc* WonderField(const ck2net::Ck2NetKindDesc& kind, const char* script) {
    for (std::uint32_t index = 0; index < kind.fieldCount; ++index) {
        if (std::strcmp(kind.fields[index].script, script) == 0) return &kind.fields[index];
    }
    return nullptr;
}

std::string WString(void* object, std::size_t offset) {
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

std::int32_t WWord(void* object, std::size_t offset) {
    std::int32_t value = 0;
    std::memcpy(&value, static_cast<unsigned char*>(object) + offset, sizeof(value));
    return value;
}

unsigned char WByte(void* object, std::size_t offset) {
    return static_cast<unsigned char*>(object)[offset];
}

std::uint32_t WCollectionCount(void* object, std::size_t offset) {
    std::uint32_t count = 0;
    std::memcpy(&count, static_cast<unsigned char*>(object) + offset + 0x14, sizeof(count));
    return count;
}

unsigned char* WCollectionData(void* object, std::size_t offset) {
    unsigned char* data = nullptr;
    std::memcpy(&data, static_cast<unsigned char*>(object) + offset + 0x8, sizeof(data));
    return data;
}

int WChildren(void* object, std::size_t offset) {
    if (object == nullptr) return -1;
    auto* container = static_cast<unsigned char*>(object) + offset;
    auto** begin = *reinterpret_cast<void***>(container + 0x10);
    auto** end = *reinterpret_cast<void***>(container + 0x18);
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    return static_cast<int>(end - begin);
}

struct FieldBuilder {
    ck2net::content::DeclaredField fields[24] = {};
    const char* items[8] = {};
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

void RunWonderTests(HMODULE module) {
    std::printf("\n[wonder / wonder_upgrade: A3 linear scan, fields, modifier blocks, modify-existing]\n");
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
    auto wonderObject = reinterpret_cast<void* (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_WonderObject"));
    auto upgradeObject = reinterpret_cast<void* (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_WonderUpgradeObject"));
    auto setDefinitionClause = reinterpret_cast<int (*)(const char*, const char*, const char*,
                                                        const char*, int, void*, void*)>(
        GetProcAddress(module, "Ck2NetTest_SetDefinitionClause"));
    auto applyPendingClauses = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ApplyPendingDefinitionClauses"));
    auto setContentBlock = reinterpret_cast<int (*)(const char*, const char*, const char*,
                                                    const char*, int, void*, void*, const void*,
                                                    int)>(
        GetProcAddress(module, "Ck2NetTest_SetContentWeightedBlock"));
    auto applyPendingBlocks = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ApplyPendingContentWeightedBlocks"));
    auto destroyWonderClauses = reinterpret_cast<int (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_DestroyWonderClauses"));
    auto destroyUpgradeClauses = reinterpret_cast<int (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_DestroyWonderUpgradeClauses"));
    auto readContentFields = reinterpret_cast<int (*)(const char*, const char*, void*, int, int*)>(
        GetProcAddress(module, "Ck2NetTest_ReadContentFields"));
    Check(declareContent != nullptr && applyContent != nullptr && resetApplied != nullptr &&
              clearPending != nullptr && setContentRegistry != nullptr &&
              setContentRva != nullptr && wonderObject != nullptr && upgradeObject != nullptr &&
              setDefinitionClause != nullptr && applyPendingClauses != nullptr &&
              setContentBlock != nullptr && applyPendingBlocks != nullptr &&
              destroyWonderClauses != nullptr && destroyUpgradeClauses != nullptr &&
              readContentFields != nullptr,
          "the wonder and wonder_upgrade content seams are exported");
    if (declareContent == nullptr || applyContent == nullptr || resetApplied == nullptr ||
        clearPending == nullptr || setContentRegistry == nullptr || setContentRva == nullptr ||
        wonderObject == nullptr || upgradeObject == nullptr || setDefinitionClause == nullptr ||
        applyPendingClauses == nullptr || setContentBlock == nullptr ||
        applyPendingBlocks == nullptr || destroyWonderClauses == nullptr ||
        destroyUpgradeClauses == nullptr || readContentFields == nullptr)
        return;

    auto resetAll = [&]() {
        ResetWonderStandIn();
        setContentRegistry(WonderStandInSlot());
        setContentRva(0x185a708u, WonderUpgradeStandInSlot());
        clearPending();
        resetApplied();
    };

    // Descriptor, fields and self-check audit for both kinds.
    {
        const Ck2NetKindDesc& kind = wonder::kKind;
        Check(kind.size == 0x280u && kind.ctor == 21629u && kind.loader == 21744u &&
                  kind.registry.rva == 0x185a680u && kind.registry.indirect == 1u &&
                  kind.registry.begin == 0x30u && kind.registry.end == 0x38u &&
                  kind.registry.cap == 0x40u && kind.nameOffset == 0x10u &&
                  kind.shape == Ck2NetShape::A3 && kind.insert.kind == Ck2NetInsert::Vector &&
                  kind.insert.push == 2710u && kind.idRule == Ck2NetIdRule::NextOrdinal &&
                  kind.idField == 0x8u && kind.idWidth == 4u &&
                  kind.save == Ck2NetSave::Name && kind.find == Ck2NetFind::LinearScan &&
                  kind.findId == 0u && std::strcmp(kind.requiresKinds, "wonder_upgrades") == 0 &&
                  std::strcmp(kind.ctorArgs, "$ordinal,$name") == 0,
              "descriptor: wonder is A3 vector behind DAT_14185A680 (no hash), size 0x280, ctor "
              "21629 with ($ordinal,$name), linear-scan find, save name, requires wonder_upgrades");
        const Ck2NetFieldDesc* picture = WonderField(kind, "picture");
        const Ck2NetFieldDesc* model = WonderField(kind, "model");
        const Ck2NetFieldDesc* dfl = WonderField(kind, "default_picture_stage");
        const Ck2NetFieldDesc* flags = WonderField(kind, "flags");
        const Ck2NetFieldDesc* upgrades = WonderField(kind, "available_upgrades");
        const Ck2NetFieldDesc* stage = WonderField(kind, "stage");
        const Ck2NetFieldDesc* background = WonderField(kind, "background_overrides");
        Check(kind.fieldCount == 13u && picture != nullptr && picture->offset == 0xd0u &&
                  picture->width == 0x20u && model != nullptr && model->offset == 0xf0u &&
                  model->width == 0x20u && dfl != nullptr && dfl->offset == 0x21cu &&
                  dfl->width == 4u && flags != nullptr && flags->offset == 0x110u &&
                  flags->type == Ck2NetValueType::TokenList &&
                  (flags->access & kCreateOnly) != 0 && upgrades != nullptr &&
                  upgrades->offset == 0xb8u && upgrades->type == Ck2NetValueType::UpgradeRefList &&
                  (upgrades->access & kCreateOnly) != 0 && stage != nullptr &&
                  stage->offset == 0x40u && stage->type == Ck2NetValueType::StageList &&
                  (stage->access & kCreateOnly) != 0 && background != nullptr &&
                  background->offset == 0x220u && background->type == Ck2NetValueType::StringMap,
              "fields: wonder carries 13 rows including the three create-only collection rows and "
              "the default_picture_stage offset row");
        const KindAudit audit = AuditKind(kind);
        Check(!audit.failed && audit.fieldCount == 13u && audit.checked == 9u &&
                  audit.unverifiable == 4u,
              "self-check: the wonder layout audit passes with 9 checked rows and 4 unverifiable "
              "collection rows");

        const Ck2NetKindDesc& upgrade = wonder_upgrade::kKind;
        Check(upgrade.size == 0x970u && upgrade.ctor == 21752u && upgrade.loader == 21791u &&
                  upgrade.registry.rva == 0x185a708u && upgrade.registry.begin == 0x30u &&
                  upgrade.shape == Ck2NetShape::A3 &&
                  upgrade.insert.kind == Ck2NetInsert::Vector && upgrade.idRule == Ck2NetIdRule::NextOrdinal &&
                  upgrade.save == Ck2NetSave::Name && upgrade.find == Ck2NetFind::LinearScan &&
                  upgrade.findId == 0u && std::strcmp(upgrade.requiresKinds, "") == 0 &&
                  std::strcmp(upgrade.ctorArgs, "$ordinal,$name") == 0,
              "descriptor: wonder_upgrade is A3 vector behind DAT_14185A708 (no hash), size 0x970, "
              "ctor 21752 with ($ordinal,$name), linear-scan find, save name");
        const Ck2NetFieldDesc* ai = WonderField(upgrade, "ai_will_do");
        const Ck2NetFieldDesc* uflags = WonderField(upgrade, "flags");
        const Ck2NetFieldDesc* gold = WonderField(upgrade, "gold_cost_flat");
        const Ck2NetFieldDesc* show = WonderField(upgrade, "show_in_history");
        Check(upgrade.fieldCount == 10u && ai != nullptr && ai->offset == 0x170u &&
                  ai->type == Ck2NetValueType::WeightedBlock && uflags != nullptr &&
                  uflags->offset == 0x200u && uflags->type == Ck2NetValueType::TokenList &&
                  (uflags->access & kCreateOnly) != 0 && gold != nullptr &&
                  gold->offset == 0x44u && show != nullptr && show->offset == 0x968u,
              "fields: wonder_upgrade carries 10 rows including ai_will_do (+0x170 weighted block) "
              "and the create-only flags token list (+0x200)");
        const KindAudit upgradeAudit = AuditKind(upgrade);
        Check(!upgradeAudit.failed && upgradeAudit.fieldCount == 10u &&
                  upgradeAudit.checked == 8u && upgradeAudit.unverifiable == 2u,
              "self-check: the wonder_upgrade layout audit passes with 8 checked rows and 2 "
              "unverifiable rows");
    }

    // Create wonder: reversed ctor ordinal/name, default fields, scalar/string writes and
    // default_picture_stage +1.
    {
        resetAll();
        void* shipped = SeedWonderStandIn("shipped_wonder");
        Check(shipped != nullptr, "create: the shipped wonder seeds in the vector");
        FieldBuilder fields;
        fields.Text("picture", "GFX_probe");
        fields.Text("model", "probe_model");
        fields.Int("default_picture_stage", 3);
        fields.Bool("is_in_water", true);
        fields.Bool("allow_coastal", true);
        fields.Bool("allow_construction", false);
        fields.Bool("show_model", false);
        Check(declareContent("wonder", "testmod", "probe_wonder", 0, 0, fields.fields,
                             fields.count) == 1,
              "create: the wonder declaration records");
        applyContent();
        void* object = wonderObject("probe_wonder");
        Check(object != nullptr && WonderStandInVectorCount() == 2 &&
                  WonderStandInVectorAt(0) == shipped && WonderStandInVectorAt(1) == object &&
                  g_wonderCtorCalls == 2 && WWord(object, 0x08) == 1,
              "create: the wonder is appended after the shipped one and the reversed ctor gets "
              "the vector count ordinal (1) and the name");
        if (object != nullptr) {
            Check(WString(object, 0x10) == "probe_wonder" &&
                      WString(object, 0xd0) == "GFX_probe" &&
                      WString(object, 0xf0) == "probe_model" &&
                      WByte(object, 0x219) == 1 && WByte(object, 0x218) == 1 &&
                      WByte(object, 0x21a) == 0 && WByte(object, 0x21b) == 0 &&
                      WWord(object, 0x21c) == 4,
                  "create: name, picture, model, the four flag bytes and default_picture_stage "
                  "stored as script value + 1 (3 -> 4) land at their offsets");
        }
        clearPending();
        resetApplied();
    }

    // Create wonder flags + available_upgrades: interned token list (deduplicated) and the
    // resolved upgrade pointer, in the two create-only collections.
    {
        resetAll();
        void* upgrade = SeedWonderUpgradeStandIn("probe_upgrade");
        const char* flagItems[3] = {"holy_building", "inspires_piety", "holy_building"};
        const char* upgradeItems[1] = {"probe_upgrade"};
        FieldBuilder fields;
        fields.List("flags", flagItems, 3);
        fields.List("available_upgrades", upgradeItems, 1);
        Check(upgrade != nullptr &&
                  declareContent("wonder", "testmod", "collections_wonder", 0, 0, fields.fields,
                                 fields.count) == 1,
              "collections: the wonder with flags and available_upgrades records");
        applyContent();
        void* object = wonderObject("collections_wonder");
        Check(object != nullptr && WCollectionCount(object, 0x110) == 2 &&
                  WCollectionData(object, 0x110) != nullptr,
              "collections: flags stores the two unique token ids (the repeat deduplicates)");
        if (object != nullptr && WCollectionData(object, 0x110) != nullptr) {
            std::uint32_t first = 0;
            std::uint32_t second = 0;
            std::memcpy(&first, WCollectionData(object, 0x110), 4);
            std::memcpy(&second, WCollectionData(object, 0x110) + 4, 4);
            Check(first != 0 && second != 0 && first != second,
                  "collections: the two flag token ids are interned and distinct");
        }
        Check(object != nullptr && WCollectionCount(object, 0xb8) == 1 &&
                  WCollectionData(object, 0xb8) != nullptr,
              "collections: available_upgrades stores one resolved pointer");
        if (object != nullptr && WCollectionData(object, 0xb8) != nullptr) {
            void* stored = nullptr;
            std::memcpy(&stored, WCollectionData(object, 0xb8), sizeof(stored));
            Check(stored == upgrade,
                  "collections: the upgrade name resolves to the seeded wonder_upgrade pointer");
        }
        clearPending();
        resetApplied();
    }

    // Wonder refusals: stage and background_overrides are refused first cut.
    {
        resetAll();
        FieldBuilder stage;
        stage.Int("stage", 1);
        Check(declareContent("wonder", "testmod", "stage_wonder", 0, 0, stage.fields,
                             stage.count) == 0 &&
                  PluginLogged("field 'stage' is a nested 0x7d0 sub-object collection"),
              "refusal: wonder stage is refused one line naming the undecoded handler");
        FieldBuilder background;
        background.Text("background_overrides", "terrain");
        Check(declareContent("wonder", "testmod", "bg_wonder", 0, 0, background.fields,
                             background.count) == 0 &&
                  PluginLogged("field 'background_overrides' is a custom 0x40 map"),
              "refusal: wonder background_overrides is refused one line");
        clearPending();
        resetApplied();
    }

    // Modify existing wonder: safe fields written in place; create-only fields refused.
    {
        resetAll();
        void* shipped = SeedWonderStandIn("shipped_wonder");
        FieldBuilder fields;
        fields.Text("picture", "GFX_modified");
        fields.Int("default_picture_stage", 2);
        fields.Bool("allow_coastal", true);
        Check(shipped != nullptr &&
                  declareContent("wonder", "testmod", "shipped_wonder", 0, 0, fields.fields,
                                 fields.count) == 1,
              "modify: the existing wonder fields record");
        applyContent();
        Check(wonderObject("shipped_wonder") == shipped && WonderStandInVectorCount() == 1 &&
                  g_wonderCtorCalls == 1 &&
                  PluginLogged("written into the object the registry already answers"),
              "modify: the existing wonder is updated in place and nothing is inserted");
        if (shipped != nullptr) {
            Check(WString(shipped, 0xd0) == "GFX_modified" && WWord(shipped, 0x21c) == 3 &&
                      WByte(shipped, 0x218) == 1,
                  "modify: picture, default_picture_stage (2 -> 3 stored) and allow_coastal are "
                  "written onto the shipped wonder");
        }
        clearPending();
        resetApplied();

        resetAll();
        void* shippedAgain = SeedWonderStandIn("shipped_wonder");
        const char* flagItems[1] = {"holy_building"};
        FieldBuilder flags;
        flags.List("flags", flagItems, 1);
        Check(declareContent("wonder", "testmod", "shipped_wonder", 0, 0, flags.fields,
                             flags.count) == 1,
              "create-only: the flags declaration records");
        applyContent();
        Check(PluginLogged("field 'flags' cannot change on an existing definition (create-only)") &&
                  WCollectionCount(shippedAgain, 0x110) == 0,
              "create-only: flags on an existing wonder is refused one line");
        clearPending();
        resetApplied();
    }

    // Wonder clauses: potential +0x58 and active +0x128 take one managed child each.
    {
        resetAll();
        void* object = SeedWonderStandIn("clause_wonder");
        int state = 1;
        int potentialBody = 2;
        int activeBody = 3;
        Check(object != nullptr &&
                  setDefinitionClause("wonder", "testmod", "clause_wonder", "potential", 0,
                                      &potentialBody, &state) == 1 &&
                  setDefinitionClause("wonder", "testmod", "clause_wonder", "active", 0,
                                      &activeBody, &state) == 1,
              "clauses: the wonder potential and active clauses record");
        applyPendingClauses();
        if (object != nullptr) {
            Check(WChildren(object, 0x58) == 1 && WChildren(object, 0x128) == 1,
                  "clauses: potential and active land in their +0x58/+0x128 blocks");
            destroyWonderClauses(object);
        }
        clearPending();
        resetApplied();
    }

    // Create wonder_upgrade: fields, milli costs, show_in_history, flags, the two named
    // modifier blocks and the int-factor ai_will_do weighted block.
    {
        resetAll();
        void* shipped = SeedWonderUpgradeStandIn("shipped_upgrade");
        const char* flagItems[1] = {"is_plural"};
        FieldBuilder fields;
        fields.Text("picture", "GFX_upgrade_probe");
        fields.Int("build_time", 30);
        fields.Int("gold_cost_flat", 450000);     // 450 script units (milli)
        fields.Int("gold_cost_ticking", 1500);    // 1.5 script units
        fields.Bool("show_in_history", false);
        fields.List("flags", flagItems, 1);
        fields.Float("local_modifier.martial", 0.25f);
        fields.Float("owner_modifier.martial", 0.5f);
        int body = 9;
        int state = 10;
        Check(shipped != nullptr &&
                  declareContent("wonder_upgrade", "testmod", "probe_upgrade", 0, 0,
                                 fields.fields, fields.count) == 1 &&
                  setContentBlock("wonder_upgrade", "testmod", "probe_upgrade", "ai_will_do", 4,
                                  &body, &state, nullptr, 0) == 1,
              "create upgrade: the wonder_upgrade declaration and ai_will_do block record");
        applyContent();
        void* object = upgradeObject("probe_upgrade");
        Check(object != nullptr && WonderUpgradeStandInVectorCount() == 2 &&
                  WonderUpgradeStandInVectorAt(1) == object && g_wonderUpgradeCtorCalls == 2 &&
                  WWord(object, 0x08) == 1,
              "create upgrade: the upgrade is appended after the shipped one with the vector "
              "count ordinal");
        if (object != nullptr) {
            Check(WString(object, 0x10) == "probe_upgrade" &&
                      WString(object, 0x948) == "GFX_upgrade_probe" &&
                      WWord(object, 0x40) == 30 && WWord(object, 0x44) == 450000 &&
                      WWord(object, 0x48) == 1500 && WByte(object, 0x968) == 0,
                  "create upgrade: name, picture, build_time, milli gold costs and show_in_history "
                  "land at their offsets");
            Check(WCollectionCount(object, 0x200) == 1,
                  "create upgrade: flags stores one interned token id at +0x200");
            Check(WWord(object, 0x218 + 0x28 + 85 * 4) == 250 &&
                      WByte(object, 0x218 + 0x391) == 0 &&
                      WWord(object, 0x5b0 + 0x28 + 85 * 4) == 500 &&
                      WByte(object, 0x5b0 + 0x391) == 0,
                  "create upgrade: the two named modifier blocks store martial x1000 (0.25/0.5) at "
                  "+0x218/+0x5b0 and clear their has-value bytes");
            Check(WWord(object, 0x170 + 0x88) == 4,
                  "create upgrade: ai_will_do stores the int factor 4 at block+0x88 (+0x1f8)");
            destroyUpgradeClauses(object);
        }
        clearPending();
        resetApplied();
    }

    // Modify existing wonder_upgrade: safe fields written in place; flags create-only refused.
    {
        resetAll();
        void* shipped = SeedWonderUpgradeStandIn("shipped_upgrade");
        FieldBuilder fields;
        fields.Int("build_time", 40);
        fields.Int("gold_cost_flat", 500000);
        fields.Bool("show_in_history", true);
        fields.Float("local_modifier.martial", 0.1f);
        Check(shipped != nullptr &&
                  declareContent("wonder_upgrade", "testmod", "shipped_upgrade", 0, 0,
                                 fields.fields, fields.count) == 1,
              "modify upgrade: the existing upgrade fields record");
        applyContent();
        Check(upgradeObject("shipped_upgrade") == shipped &&
                  WonderUpgradeStandInVectorCount() == 1 && g_wonderUpgradeCtorCalls == 1,
              "modify upgrade: the existing object is updated in place and nothing is inserted");
        if (shipped != nullptr) {
            Check(WWord(shipped, 0x40) == 40 && WWord(shipped, 0x44) == 500000 &&
                      WByte(shipped, 0x968) == 1 &&
                      WWord(shipped, 0x218 + 0x28 + 85 * 4) == 100 &&
                      WByte(shipped, 0x218 + 0x391) == 0 &&
                      WByte(shipped, 0x5b0 + 0x391) == 1,
                  "modify upgrade: build_time, gold_cost_flat, show_in_history and local_modifier "
                  "are written; owner_modifier stays untouched");
        }
        clearPending();
        resetApplied();

        resetAll();
        void* shippedAgain = SeedWonderUpgradeStandIn("shipped_upgrade");
        const char* flagItems[1] = {"is_plural"};
        FieldBuilder flags;
        flags.List("flags", flagItems, 1);
        Check(declareContent("wonder_upgrade", "testmod", "shipped_upgrade", 0, 0,
                             flags.fields, flags.count) == 1,
              "create-only upgrade: the flags declaration records");
        applyContent();
        Check(PluginLogged("field 'flags' cannot change on an existing definition (create-only)") &&
                  WCollectionCount(shippedAgain, 0x200) == 0,
              "create-only upgrade: flags on an existing wonder_upgrade is refused one line");
        clearPending();
        resetApplied();
    }

    // WonderUpgrade clauses: allow +0x50, potential +0xb0 and active +0x110.
    {
        resetAll();
        void* object = SeedWonderUpgradeStandIn("clause_upgrade");
        int state = 1;
        int allowBody = 2;
        int potentialBody = 3;
        int activeBody = 4;
        Check(object != nullptr &&
                  setDefinitionClause("wonder_upgrade", "testmod", "clause_upgrade", "allow", 0,
                                      &allowBody, &state) == 1 &&
                  setDefinitionClause("wonder_upgrade", "testmod", "clause_upgrade", "potential", 0,
                                      &potentialBody, &state) == 1 &&
                  setDefinitionClause("wonder_upgrade", "testmod", "clause_upgrade", "active", 0,
                                      &activeBody, &state) == 1,
              "clauses: the wonder_upgrade allow/potential/active clauses record");
        applyPendingClauses();
        if (object != nullptr) {
            Check(WChildren(object, 0x50) == 1 && WChildren(object, 0xb0) == 1 &&
                      WChildren(object, 0x110) == 1,
                  "clauses: allow, potential and active land in their +0x50/+0xb0/+0x110 blocks");
            destroyUpgradeClauses(object);
        }
        clearPending();
        resetApplied();
    }

    // Generic read: scalar/string rows read back through the linear-scan finder; collection rows
    // and clauses do not.
    {
        resetAll();
        SeedWonderUpgradeStandIn("probe_upgrade");
        const char* upgradeItems[1] = {"probe_upgrade"};
        FieldBuilder fields;
        fields.Text("picture", "GFX_probe");
        fields.Int("default_picture_stage", 2);
        fields.Bool("is_in_water", true);
        fields.List("available_upgrades", upgradeItems, 1);
        Check(declareContent("wonder", "testmod", "read_wonder", 0, 0, fields.fields,
                             fields.count) == 1,
              "read: the wonder declaration records");
        applyContent();
        void* object = wonderObject("read_wonder");
        Check(object != nullptr, "read: the wonder is answerable through the linear scan");
        std::vector<unsigned char> buffer(65536);
        int written = 0;
        Check(readContentFields("wonder", "read_wonder", buffer.data(),
                                static_cast<int>(buffer.size()), &written) == 0 &&
                  written >= 16,
              "read: ReadContentFields answers the wonder object through the linear scan");
        auto fieldAt = [&](const char* name, int& type, long long& integer,
                           std::string* text) -> bool {
            if (written < 16) return false;
            std::int32_t version = 0, header = 0, count = 0;
            std::memcpy(&version, buffer.data(), 4);
            std::memcpy(&header, buffer.data() + 4, 4);
            std::memcpy(&count, buffer.data() + 8, 4);
            if (version != 1 || header < 16 || count < 0) return false;
            auto textAt = [&](std::int32_t at) -> std::string {
                if (at < 0 || static_cast<std::size_t>(at) >= buffer.size()) return {};
                return std::string(reinterpret_cast<const char*>(buffer.data() + at));
            };
            for (int index = 0; index < count; ++index) {
                const std::size_t at = static_cast<std::size_t>(header) + index * 32;
                if (at + 32 > buffer.size()) break;
                std::int32_t nameAt = 0, typeAt = 0, textAtOffset = -1;
                long long integerAt = 0;
                std::memcpy(&nameAt, buffer.data() + at, 4);
                std::memcpy(&typeAt, buffer.data() + at + 4, 4);
                std::memcpy(&integerAt, buffer.data() + at + 8, 8);
                std::memcpy(&textAtOffset, buffer.data() + at + 16, 4);
                if (textAt(nameAt) != name) continue;
                type = typeAt;
                integer = integerAt;
                if (text != nullptr && textAtOffset >= 0) *text = textAt(textAtOffset);
                return true;
            }
            return false;
        };
        int type = -1;
        long long integer = -1;
        std::string text;
        Check(fieldAt("picture", type, integer, &text) &&
                  type == static_cast<int>(Ck2NetValueType::String) && text == "GFX_probe" &&
                  fieldAt("default_picture_stage", type, integer, nullptr) && integer == 3 &&
                  fieldAt("is_in_water", type, integer, nullptr) && integer == 1,
              "read: picture, default_picture_stage (stored 3) and is_in_water read back");
        Check(!fieldAt("flags", type, integer, nullptr) &&
                  !fieldAt("available_upgrades", type, integer, nullptr) &&
                  !fieldAt("stage", type, integer, nullptr),
              "read: the collection rows are not readable");
        clearPending();
        resetApplied();
    }

    setContentRva(0, nullptr);
    setContentRegistry(nullptr);
    ResetWonderStandIn();
}

}  // namespace ck2net_test
