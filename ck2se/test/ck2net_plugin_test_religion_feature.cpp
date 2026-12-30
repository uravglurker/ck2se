// The religion_feature two-level content kinds: the token-keyed feature group (0x48) and its
// nested child feature (0x1e8) with picture, trigger, potential, effect and ai_will_do.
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

int ClauseChildren(void* object, std::size_t offset) {
    if (object == nullptr) return -1;
    auto* container = static_cast<unsigned char*>(object) + offset;
    void** begin = nullptr;
    void** end = nullptr;
    std::memcpy(&begin, container + 0x10, sizeof(begin));
    std::memcpy(&end, container + 0x18, sizeof(end));
    return begin != nullptr ? static_cast<int>(end - begin) : 0;
}

int StringListCount(void* object, std::size_t offset) {
    if (object == nullptr) return -1;
    auto* base = static_cast<unsigned char*>(object) + offset;
    unsigned char* begin = nullptr;
    unsigned char* end = nullptr;
    std::memcpy(&begin, base, sizeof(begin));
    std::memcpy(&end, base + 8, sizeof(end));
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    return static_cast<int>((end - begin) / 0x20);
}

std::string StringListAt(void* object, std::size_t offset, int index) {
    auto* base = static_cast<unsigned char*>(object) + offset;
    unsigned char* begin = nullptr;
    std::memcpy(&begin, base, sizeof(begin));
    if (begin == nullptr || index < 0) return {};
    return TString(begin + static_cast<std::size_t>(index) * 0x20, 0);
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
    void Text(const char* name, const char* value) {
        fields[count].field = name;
        fields[count].type = static_cast<std::uint32_t>(ck2net::Ck2NetValueType::String);
        fields[count].text = value;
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

void RunReligionFeatureTests(HMODULE module) {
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
    auto groupObject = reinterpret_cast<void* (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_ReligionFeatureGroupObject"));
    auto featureObject = reinterpret_cast<void* (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_ReligionFeatureObject"));
    auto setDefinitionClause = reinterpret_cast<int (*)(const char*, const char*, const char*,
                                                        const char*, int, void*, void*)>(
        GetProcAddress(module, "Ck2NetTest_SetDefinitionClause"));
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
              groupObject != nullptr && featureObject != nullptr &&
              setDefinitionClause != nullptr && destroyClauseSlot != nullptr &&
              clauseLive != nullptr && setContentBlock != nullptr &&
              applyPendingBlocks != nullptr,
          "the religion_feature content and clause seams are exported");
    if (declareContent == nullptr || applyContent == nullptr || resetApplied == nullptr ||
        clearPending == nullptr || setContentRegistry == nullptr || groupObject == nullptr ||
        featureObject == nullptr || setDefinitionClause == nullptr ||
        destroyClauseSlot == nullptr || clauseLive == nullptr || setContentBlock == nullptr ||
        applyPendingBlocks == nullptr)
        return;
    const int liveStart = clauseLive();

    // Descriptor and fields.
    {
        const Ck2NetKindDesc& group = ck2net::content::religion_feature_group::kKind;
        Check(group.size == 0x48u && group.ctor == 16771u && group.loader == 16765u &&
                  group.shape == Ck2NetShape::A3 &&
                  group.registry.rva == 0x17742a8u && group.registry.indirect == 1u &&
                  group.registry.begin == 0x40u && group.registry.end == 0x48u &&
                  group.registry.cap == 0x50u && group.idField == 0x10u &&
                  group.insert.kind == Ck2NetInsert::Vector && group.insert.push == 2900u &&
                  group.dirIndex == 0x4au && std::strcmp(group.family, "religion_features") == 0 &&
                  group.fieldCount == 2u,
              "descriptor: religion_feature_group is the 0x48 token-keyed group on DB+0x40, "
              "loader 16765, ctor 16771, push 2900, 2 field rows");
        const Ck2NetFieldDesc* buttons = FieldNamed(group, "buttons");
        const Ck2NetFieldDesc* features = FieldNamed(group, "features");
        Check(buttons != nullptr && buttons->offset == 0x30u && buttons->width == 0x18u &&
                  buttons->type == Ck2NetValueType::StringList &&
                  features != nullptr && features->type == Ck2NetValueType::FeatureList,
              "fields: group buttons (+0x30 string list) and the C# nested feature-list row");
        const Ck2NetKindDesc& child = ck2net::content::religion_feature::kKind;
        Check(child.size == 0x1e8u && child.ctor == 17014u && child.loader == 16765u &&
                  child.shape == Ck2NetShape::D && child.registry.rva == 0x17742a8u &&
                  child.registry.indirect == 1u && child.idField == 0x10u &&
                  child.insert.kind == Ck2NetInsert::Parent && child.insert.push == 2900u &&
                  child.find == Ck2NetFind::TokenHash && child.findId == 16768u &&
                  std::strcmp(child.parent.kind, "religion_feature_group") == 0 &&
                  child.parent.field == 0u && child.dirIndex == 0x4au &&
                  std::strcmp(child.family, "religion_features") == 0 &&
                  std::strcmp(child.requiresKinds, "religion_feature_group") == 0 &&
                  child.fieldCount == 7u,
              "descriptor: religion_feature is the 0x1e8 shape D child of religion_feature_group "
              "with token finder 16768 and requires religion_feature_group");
        const Ck2NetFieldDesc* groupField = FieldNamed(child, "group");
        const Ck2NetFieldDesc* picture = FieldNamed(child, "picture");
        const Ck2NetFieldDesc* trigger = FieldNamed(child, "trigger");
        const Ck2NetFieldDesc* potential = FieldNamed(child, "potential");
        const Ck2NetFieldDesc* effect = FieldNamed(child, "effect");
        const Ck2NetFieldDesc* ai = FieldNamed(child, "ai_will_do");
        const Ck2NetFieldDesc* flag = FieldNamed(child, "flag");
        Check(groupField != nullptr && groupField->type == Ck2NetValueType::ParentName &&
                  picture != nullptr && picture->offset == 0x18u &&
                  picture->width == 0x20u &&
                  trigger != nullptr && trigger->offset == 0x38u &&
                  trigger->type == Ck2NetValueType::ClauseTrigger &&
                  potential != nullptr && potential->offset == 0x98u &&
                  potential->type == Ck2NetValueType::ClauseTrigger &&
                  effect != nullptr && effect->offset == 0xf8u &&
                  effect->type == Ck2NetValueType::ClauseEffect &&
                  ai != nullptr && ai->offset == 0x158u &&
                  ai->type == Ck2NetValueType::WeightedBlock &&
                  flag != nullptr && flag->offset == 0x1e0u && flag->width == 4u,
              "fields: group parent name, picture +0x18, trigger +0x38, potential +0x98, effect "
              "+0xf8, ai_will_do +0x158 and flag +0x1e0");
    }

    // Create: a new group with buttons and two nested children (one with flag, one with
    // ai_will_do); clauses and the weighted block land on the child.
    {
        ResetReligionFeatureStandIn();
        setContentRegistry(ReligionFeatureDbSlot());
        clearPending();
        resetApplied();
        const char* buttons[2] = {"nature", "custom"};
        FieldList groupFields;
        groupFields.List("buttons", buttons, 2);
        FieldList childA;
        childA.Text("group", "religion_my_group");
        childA.Text("picture", "GFX_rf_a");
        childA.Int("flag", 7);
        FieldList childB;
        childB.Text("group", "religion_my_group");
        childB.Text("picture", "GFX_rf_b");
        int triggerBody = 1;
        int state = 2;
        int blockBody = 3;
        int blockState = 4;
        Check(declareContent("religion_feature_group", "testmod", "religion_my_group", 0, 0,
                             groupFields.fields, groupFields.count) == 1 &&
                  declareContent("religion_feature", "testmod", "religion_my_feature_a", 0, 0,
                                 childA.fields, childA.count) == 1 &&
                  declareContent("religion_feature", "testmod", "religion_my_feature_b", 0, 0,
                                 childB.fields, childB.count) == 1 &&
                  setDefinitionClause("religion_feature", "testmod", "religion_my_feature_a",
                                      "trigger", 0, &triggerBody, &state) == 1 &&
                  setDefinitionClause("religion_feature", "testmod", "religion_my_feature_a",
                                      "potential", 0, &triggerBody, &state) == 1 &&
                  setDefinitionClause("religion_feature", "testmod", "religion_my_feature_a",
                                      "effect", 0, &triggerBody, &state) == 1 &&
                  setContentBlock("religion_feature", "testmod", "religion_my_feature_b",
                                  "ai_will_do", 100, nullptr, nullptr, nullptr, 0) == 1,
              "create: the group, two children, three child clauses and the ai_will_do block record");
        applyContent();
        void* group = groupObject("religion_my_group");
        void* featureA = featureObject("religion_my_feature_a");
        void* featureB = featureObject("religion_my_feature_b");
        Check(group != nullptr && featureA != nullptr && featureB != nullptr &&
                  groupObject("missing_group") == nullptr &&
                  featureObject("missing_feature") == nullptr,
              "create: the group and both children answer their token finders and an unknown "
              "name answers null");
        if (group != nullptr) {
            Check(ReligionFeatureGroupChildCount(group) == 2 &&
                      ReligionFeatureGroupChildAt(group, 0) == featureA &&
                      ReligionFeatureGroupChildAt(group, 1) == featureB &&
                      StringListCount(group, 0x30) == 2 &&
                      StringListAt(group, 0x30, 0) == "nature" &&
                      StringListAt(group, 0x30, 1) == "custom" && TWord(group, 0x10) != 0,
                  "create: both children are pushed into group+0x18 and the two buttons sit in "
                  "the +0x30 string list");
        }
        if (featureA != nullptr && featureB != nullptr) {
            Check(TString(featureA, 0x18) == "GFX_rf_a" && TWord(featureA, 0x1e0) == 7 &&
                      ClauseChildren(featureA, 0x38) == 1 &&
                      ClauseChildren(featureA, 0x98) == 1 &&
                      ClauseChildren(featureA, 0xf8) == 1 &&
                      TString(featureB, 0x18) == "GFX_rf_b" &&
                      TWord(featureB, 0x1e0) == 100 && TWord(featureA, 0x10) != 0,
                  "create: picture, flag +0x1e0 and the trigger/potential/effect children land on "
                  "the first child, and the ai_will_do factor 100 lands at +0x1e0 on the second");
            Check(destroyClauseSlot(featureA, 0x38) == 1 &&
                      destroyClauseSlot(featureA, 0x98) == 1 &&
                      destroyClauseSlot(featureA, 0xf8) == 1 && clauseLive() == liveStart,
                  "create: the child clauses tear down cleanly");
        }
        clearPending();
        resetApplied();
    }

    // Modify existing: the shipped group buttons and an existing child write in place; the
    // same group name on the child is accepted and a different one is refused.
    {
        ResetReligionFeatureStandIn();
        setContentRegistry(ReligionFeatureDbSlot());
        SeedReligionFeatureGroupStandIn("religion_doctrine");
        void* group = SeedReligionFeatureGroupStandIn("religion_nature");
        void* child = SeedReligionFeatureChildStandIn(group, "religion_peaceful");
        clearPending();
        resetApplied();
        const char* buttons[2] = {"policy", "custom"};
        FieldList groupFields;
        groupFields.List("buttons", buttons, 2);
        FieldList modify;
        modify.Text("group", "religion_nature");
        modify.Text("picture", "GFX_rf_changed");
        modify.Int("flag", 9);
        int triggerBody = 5;
        int state = 6;
        Check(group != nullptr && child != nullptr &&
                  declareContent("religion_feature_group", "testmod", "religion_nature", 0, 0,
                                 groupFields.fields, groupFields.count) == 1 &&
                  declareContent("religion_feature", "testmod", "religion_peaceful", 0, 0,
                                 modify.fields, modify.count) == 1 &&
                  setDefinitionClause("religion_feature", "testmod", "religion_peaceful",
                                      "trigger", 1, &triggerBody, &state) == 1,
              "modify: the group and child declarations record");
        applyContent();
        void* groupAgain = groupObject("religion_nature");
        void* childAgain = featureObject("religion_peaceful");
        Check(groupAgain == group && childAgain == child &&
                  ReligionFeatureGroupChildCount(group) == 1 &&
                  StringListCount(group, 0x30) == 2 &&
                  StringListAt(group, 0x30, 0) == "policy" &&
                  TString(child, 0x18) == "GFX_rf_changed" && TWord(child, 0x1e0) == 9 &&
                  ClauseChildren(child, 0x38) == 1 &&
                  PluginLogged("written into the object the registry already answers"),
              "modify: the existing group buttons and child picture/flag/trigger write in place "
              "without a new insert");
        destroyClauseSlot(child, 0x38);
        clearPending();
        resetApplied();

        ResetReligionFeatureStandIn();
        setContentRegistry(ReligionFeatureDbSlot());
        SeedReligionFeatureGroupStandIn("religion_doctrine");
        void* groupB = SeedReligionFeatureGroupStandIn("religion_nature");
        void* childB = SeedReligionFeatureChildStandIn(groupB, "religion_peaceful");
        FieldList wrongGroup;
        wrongGroup.Text("group", "religion_doctrine");
        int wrongTriggerBody = 7;
        int wrongTriggerState = 8;
        Check(declareContent("religion_feature", "testmod", "religion_peaceful", 0, 0,
                             wrongGroup.fields, wrongGroup.count) == 1 &&
                  setDefinitionClause("religion_feature", "testmod", "religion_peaceful",
                                      "trigger", 0, &wrongTriggerBody, &wrongTriggerState) == 1,
              "modify wrong group: the declaration and its trigger clause record");
        applyContent();
        Check(childB != nullptr && featureObject("religion_peaceful") == childB &&
                  ClauseChildren(childB, 0x38) == 0 &&
                  PluginLogged("is not in group 'religion_doctrine'") &&
                  PluginLogged("not applied because its declaration was refused"),
              "modify wrong group: a different parent group on an existing child is refused "
              "and its trigger clause is not installed");
        clearPending();
        resetApplied();
    }

    clearPending();
    resetApplied();
    setContentRegistry(nullptr);
    ResetReligionFeatureStandIn();
}

}  // namespace ck2net_test
