// The cb_type content kind: descriptor/fields, the extra is_permanent vector and cached-pointer
// fan-out, embedded trigger/effect clauses, float-factor weighted blocks, modify-existing
// safe/create-only rules and the third_party_portrait refusal.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

namespace {

const ck2net::Ck2NetFieldDesc* CbField(const ck2net::Ck2NetKindDesc& kind, const char* script) {
    for (std::uint32_t index = 0; index < kind.fieldCount; ++index) {
        if (std::strcmp(kind.fields[index].script, script) == 0) return &kind.fields[index];
    }
    return nullptr;
}

int CbChildren(void* object, std::size_t containerOffset) {
    if (object == nullptr) return -1;
    auto* container = static_cast<unsigned char*>(object) + containerOffset;
    auto** begin = *reinterpret_cast<void***>(container + 0x10);
    auto** end = *reinterpret_cast<void***>(container + 0x18);
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    return static_cast<int>(end - begin);
}

std::string CbString(void* object, std::size_t offset) {
    if (object == nullptr) return {};
    auto* at = static_cast<unsigned char*>(object) + offset;
    std::uint64_t size = 0;
    std::uint64_t capacity = 0;
    std::memcpy(&size, at + 0x10, sizeof(size));
    std::memcpy(&capacity, at + 0x18, sizeof(capacity));
    if (size == 0 || size > 4096) return {};
    if (capacity < 16) return std::string(reinterpret_cast<const char*>(at), static_cast<std::size_t>(size));
    const char* heap = nullptr;
    std::memcpy(&heap, at, sizeof(heap));
    return heap != nullptr ? std::string(heap, static_cast<std::size_t>(size)) : std::string();
}

int CbEntryFactor(void* object, std::size_t blockOffset, int index) {
    auto* block = static_cast<unsigned char*>(object) + blockOffset;
    auto** begin = *reinterpret_cast<void***>(block + 0x10);
    auto** end = *reinterpret_cast<void***>(block + 0x18);
    if (begin == nullptr || end == nullptr || index < 0 || begin + index >= end) return -1;
    int factor = 0;
    std::memcpy(&factor, static_cast<unsigned char*>(begin[index]) + 0x60, sizeof(factor));
    return factor;
}

std::uint32_t CbFloatBits(void* object, std::size_t blockOffset) {
    std::uint32_t bits = 0;
    std::memcpy(&bits, static_cast<unsigned char*>(object) + blockOffset + 0x88, sizeof(bits));
    return bits;
}

struct Spec {
    int factor;
    int reserved;
    void* body;
    void* state;
};
static_assert(sizeof(Spec) == 24, "the modifier spec is 24 bytes");

struct FieldBuilder {
    ck2net::content::DeclaredField fields[16] = {};
    int count = 0;

    void Int(const char* name, long long value,
             ck2net::Ck2NetValueType type = ck2net::Ck2NetValueType::Int32) {
        fields[count].field = name;
        fields[count].type = static_cast<std::uint32_t>(type);
        fields[count].integer = value;
        ++count;
    }
    void Bool(const char* name, bool value) { Int(name, value ? 1 : 0, ck2net::Ck2NetValueType::Bool); }
    void Text(const char* name, const char* value) {
        fields[count].field = name;
        fields[count].type = static_cast<std::uint32_t>(ck2net::Ck2NetValueType::LocKey);
        fields[count].text = value;
        ++count;
    }
};

}  // namespace

void RunCbTypeTests(HMODULE module) {
    std::printf("\n[cb_type: descriptor, fan-out, float weighted blocks, modify-existing]\n");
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
    auto setContentBlockFloat = reinterpret_cast<int (*)(const char*, const char*, const char*,
                                                         const char*, float, void*, void*,
                                                         const void*, int)>(
        GetProcAddress(module, "Ck2NetTest_SetContentWeightedBlockFloat"));
    auto applyPendingBlocks = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ApplyPendingContentWeightedBlocks"));
    auto cbObject = reinterpret_cast<void* (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_CbTypeObject"));
    auto destroyClauses = reinterpret_cast<int (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_DestroyCbTypeClauses"));
    auto clauseLive = reinterpret_cast<int (*)()>(GetProcAddress(module, "Ck2NetTest_ClauseLive"));
    Check(declareContent != nullptr && applyContent != nullptr && resetApplied != nullptr &&
              clearPending != nullptr && setContentRegistry != nullptr &&
              setDefinitionClause != nullptr && applyPendingClauses != nullptr &&
              setContentBlockFloat != nullptr && applyPendingBlocks != nullptr &&
              cbObject != nullptr && destroyClauses != nullptr && clauseLive != nullptr,
          "the cb_type content seams are exported");
    if (declareContent == nullptr || applyContent == nullptr || resetApplied == nullptr ||
        clearPending == nullptr || setContentRegistry == nullptr ||
        setDefinitionClause == nullptr || applyPendingClauses == nullptr ||
        setContentBlockFloat == nullptr || applyPendingBlocks == nullptr ||
        cbObject == nullptr || destroyClauses == nullptr || clauseLive == nullptr)
        return;

    auto resetAll = [&]() {
        ResetCbTypeStandIn();
        setContentRegistry(CbTypeStandInSlot());
        clearPending();
        resetApplied();
    };
    const int liveStart = clauseLive();

    // Descriptor and fields: shape A1 on the 0xb0 manager behind DAT_141665D90, extra
    // is_permanent vector +0x28, cached pointers +0x40..+0xa8, no finaliser, save none, 79 rows.
    {
        const Ck2NetKindDesc& kind = cb_type::kKind;
        Check(kind.size == 0xcd8u && kind.ctor == 4361u && kind.loader == 4370u &&
                  kind.registry.rva == 0x1665d90u && kind.registry.indirect == 1u &&
                  kind.registry.add == 0u && kind.registry.count == 0u &&
                  kind.registry.bucket == 4u && kind.registry.buckets == 8u &&
                  kind.registry.begin == 0x10u && kind.registry.end == 0x18u &&
                  kind.registry.cap == 0x20u && kind.nameOffset == 0x10u &&
                  kind.shape == Ck2NetShape::A1 &&
                  kind.insert.kind == Ck2NetInsert::HashVector &&
                  kind.insert.helper == 4373u && kind.insert.push == 2710u &&
                  kind.finaliser == 0u && kind.finaliserScope == Ck2NetScope::None &&
                  kind.save == Ck2NetSave::None && kind.find == Ck2NetFind::NameHash &&
                  kind.findId == 4374u && std::strcmp(kind.family, "cb_types") == 0 &&
                  kind.requiresKinds[0] == '\0',
              "descriptor: cb_type is A1 hash+vector into manager 0x1665d90, size 0xcd8, ctor "
              "4361, finder 4374, no finaliser, save none, family cb_types");
        Check(kind.fieldCount == 79u, "fields: cb_type carries all 79 descriptor rows");
        const Ck2NetFieldDesc* titleKey = CbField(kind, "name");
        const Ck2NetFieldDesc* sprite = CbField(kind, "sprite");
        const Ck2NetFieldDesc* permanent = CbField(kind, "is_permanent");
        const Ck2NetFieldDesc* revolt = CbField(kind, "is_revolt_cb");
        const Ck2NetFieldDesc* tier = CbField(kind, "check_de_jure_tier");
        const Ck2NetFieldDesc* isValid = CbField(kind, "is_valid");
        const Ck2NetFieldDesc* onAdd = CbField(kind, "on_add");
        const Ck2NetFieldDesc* worth = CbField(kind, "attacker_ai_victory_worth");
        const Ck2NetFieldDesc* willDo = CbField(kind, "ai_will_do");
        Check(titleKey != nullptr && titleKey->offset == 0x60u && titleKey->width == 0x20u &&
                  titleKey->type == Ck2NetValueType::LocKey &&
                  sprite != nullptr && sprite->offset == 0x38u && sprite->width == 4u &&
                  sprite->type == Ck2NetValueType::Int32 &&
                  tier != nullptr && tier->offset == 0xbc4u && tier->width == 4u &&
                  tier->type == Ck2NetValueType::Enum,
              "fields: name (+0x60 loc-key), sprite (+0x38 int32) and check_de_jure_tier "
              "(+0xbc4 cb_de_jure_tier enum)");
        Check(permanent != nullptr && permanent->offset == 0xbb0u &&
                  (permanent->access & kCreateOnly) != 0 && revolt != nullptr &&
                  revolt->offset == 0xbb4u && (revolt->access & kCreateOnly) != 0 &&
                  CbField(kind, "can_call_vassals") != nullptr &&
                  (CbField(kind, "can_call_vassals")->access & kCreateOnly) != 0 &&
                  CbField(kind, "truce_days") != nullptr &&
                  (CbField(kind, "truce_days")->access & kCreateOnly) == 0,
              "fields: is_permanent, is_revolt_cb and can_call_vassals are create-only; safe "
              "scalars stay mod");
        Check(isValid != nullptr && isValid->offset == 0x80u && isValid->width == 0u &&
                  isValid->type == Ck2NetValueType::ClauseTrigger &&
                  std::strcmp(isValid->write, "clause-into-compound") == 0 &&
                  onAdd != nullptr && onAdd->offset == 0x260u && onAdd->width == 0u &&
                  onAdd->type == Ck2NetValueType::ClauseEffect &&
                  worth != nullptr && worth->offset == 0x920u && worth->width == 0u &&
                  worth->type == Ck2NetValueType::WeightedBlock &&
                  std::strcmp(worth->write, "weighted-block") == 0 &&
                  willDo != nullptr && willDo->offset == 0xc40u &&
                  willDo->type == Ck2NetValueType::WeightedBlock,
              "fields: is_valid (+0x80) and on_add (+0x260) are embedded clause rows; "
              "attacker_ai_victory_worth (+0x920) and ai_will_do (+0xc40) are weighted blocks");
        Check(CbField(kind, "third_party_portrait") == nullptr &&
                  CbField(kind, "threatening") == nullptr &&
                  CbField(kind, "attacker_can_call_allies") == nullptr,
              "fields: third_party_portrait, threatening and the attacker_can_call_allies alias "
              "are not carried fields");
        const KindAudit audit = AuditKind(kind);
        Check(!audit.failed && audit.fieldCount == 79 && audit.checked == 71 &&
                  audit.unverifiable == 8,
              "self-check: the cb_type layout audit passes with 71 scalar/clause rows checked and "
              "8 weighted-block/loc-key rows unverifiable");
    }

    // Create: scalars, embedded clauses, two float-factor weighted blocks, is_permanent pushes
    // into the +0x28 vector, is_revolt_cb writes the +0x48 cached pointer and the ctor's
    // other_claim name flag writes the +0x70 cached pointer.
    {
        resetAll();
        void* shipped = SeedCbTypeStandIn("claim");
        FieldBuilder fields;
        fields.Text("name", "CB_NAME_OTHER_CLAIM");
        fields.Text("war_name", "WAR_NAME_OTHER_CLAIM");
        fields.Int("sprite", 3);
        fields.Int("truce_days", 30);
        fields.Int("check_de_jure_tier", 3);
        fields.Int("infamy_modifier", 850);
        fields.Bool("is_permanent", true);
        fields.Bool("is_revolt_cb", true);
        fields.Bool("can_call_vassals", false);
        fields.Bool("display_on_map", false);
        int state = 1;
        int triggerBody = 2;
        int effectBody = 3;
        int blockBody = 4;
        int entryBody = 5;
        Spec entries[1] = {{500, 0, &entryBody, &state}};
        Check(declareContent("cb_type", "testmod", "other_claim", 0, 0, fields.fields,
                             fields.count) == 1 &&
                  setDefinitionClause("cb_type", "testmod", "other_claim", "is_valid", 1,
                                      &triggerBody, &state) == 1 &&
                  setDefinitionClause("cb_type", "testmod", "other_claim", "can_use", 1,
                                      &triggerBody, &state) == 1 &&
                  setDefinitionClause("cb_type", "testmod", "other_claim", "on_add", 1,
                                      &effectBody, &state) == 1 &&
                  setDefinitionClause("cb_type", "testmod", "other_claim", "on_invalidation", 1,
                                      &effectBody, &state) == 1 &&
                  setContentBlockFloat("cb_type", "testmod", "other_claim",
                                       "attacker_ai_victory_worth", 1.5f, &blockBody, &state,
                                       entries, 1) == 1 &&
                  setContentBlockFloat("cb_type", "testmod", "other_claim", "ai_will_do", 2.0f,
                                       nullptr, nullptr, nullptr, 0) == 1,
              "create: the declaration, four clauses and two float weighted blocks record");
        Check(setContentBlockFloat("cb_type", "testmod", "other_claim", "ai_will_do", 3.0f,
                                   nullptr, nullptr, nullptr, 0) == 0 &&
                  PluginLogged("field 'ai_will_do' is already declared by this build"),
              "create: a duplicate float weighted block is refused");
        applyContent();
        void* object = cbObject("other_claim");
        Check(object != nullptr && FindCbTypeStandIn("other_claim") == object &&
                  CbTypeStandInVectorCount() == 2 && CbTypeStandInVectorAt(0) == shipped &&
                  CbTypeStandInVectorAt(1) == object,
              "create: the new cb_type is inserted in the name hash and appended after the "
              "shipped one");
        Check(object != nullptr && CbTypeStandInPermanentCount() == 1 &&
                  CbTypeStandInPermanentAt(0) == object,
              "fan-out: is_permanent pushes the new object into the manager +0x28 vector");
        Check(CbTypeStandInCached(0x48) == object && CbTypeStandInCached(0x40) == nullptr &&
                  CbTypeStandInCached(0x70) == object,
              "fan-out: is_revolt_cb with can_call_vassals false sets +0x48, leaves +0x40 and "
              "the ctor's other_claim name flag sets +0x70");
        if (object != nullptr) {
            auto* bytes = static_cast<unsigned char*>(object);
            int spriteValue = 0;
            int truce = 0;
            int infamy = 0;
            int deJureTier = 0;
            std::memcpy(&spriteValue, bytes + 0x38, sizeof(spriteValue));
            std::memcpy(&truce, bytes + 0x3c, sizeof(truce));
            std::memcpy(&infamy, bytes + 0xc38, sizeof(infamy));
            std::memcpy(&deJureTier, bytes + 0xbc4, sizeof(deJureTier));
            Check(CbString(object, 0x10) == "other_claim" &&
                      CbString(object, 0x60) == "CB_NAME_OTHER_CLAIM" &&
                      CbString(object, 0x40) == "WAR_NAME_OTHER_CLAIM" &&
                      spriteValue == 3 && truce == 30 && infamy == 850 && deJureTier == 3 &&
                      bytes[0xbb0] == 1 && bytes[0xbb4] == 1 && bytes[0xbc8] == 0 &&
                      bytes[0xbe5] == 0,
                  "create: name key, war_name, sprite, truce_days, enum, milli value and bools "
                  "land at their offsets");
            Check(CbChildren(object, 0x80) == 1 && CbChildren(object, 0x140) == 1 &&
                      CbChildren(object, 0x260) == 1 && CbChildren(object, 0x800) == 1 &&
                      CbChildren(object, 0xe0) == 0 && CbChildren(object, 0x380) == 0,
                  "create: the four supplied clauses install one managed child in their embedded "
                  "blocks and omitted clauses stay empty");
            Check(CbFloatBits(object, 0x920) == 0x3fc00000u &&
                      CbChildren(object, 0x920 + 0x28) == 1 &&
                      CbEntryFactor(object, 0x920, 0) == 500 &&
                      CbFloatBits(object, 0xc40) == 0x40000000u &&
                      CbChildren(object, 0xc40 + 0x28) == 0,
                  "create: attacker_ai_victory_worth stores float 1.5f (0x3fc00000), a base "
                  "trigger and one entry; ai_will_do stores float 2.0f (0x40000000)");
            Check(clauseLive() == liveStart + 6,
                  "create: four clause children, one base trigger and one entry trigger are live");
        }
        Check(destroyClauses(object) == 6 && clauseLive() == liveStart,
              "create: the six managed clauses tear down to the starting clause balance");
        clearPending();
        resetApplied();
    }

    // Modify existing: a shipped cb is written in place, no new object, no fan-out rerun; a
    // supplied clause replaces its embedded children and a float weighted block is refilled.
    {
        resetAll();
        void* shipped = SeedCbTypeStandIn("claim");
        Check(shipped != nullptr, "modify: the shipped claim cb seeds");
        if (shipped != nullptr) {
            FieldBuilder fields;
            fields.Int("truce_days", 1095);
            fields.Int("sprite", 2);
            fields.Int("sort_priority", 5);
            fields.Bool("display_on_map", false);
            fields.Bool("allowed_to_target_tributaries", false);
            int state = 1;
            int body = 2;
            int blockBody = 4;
            Spec entries[1] = {{700, 0, nullptr, nullptr}};
            Check(declareContent("cb_type", "testmod", "claim", 0, 0, fields.fields,
                                 fields.count) == 1 &&
                      setDefinitionClause("cb_type", "testmod", "claim", "is_valid", 1, &body,
                                          &state) == 1 &&
                      setContentBlockFloat("cb_type", "testmod", "claim", "ai_will_do", 1.25f,
                                           &blockBody, &state, entries, 1) == 1,
                  "modify: the existing cb_type fields, clause and weighted block record");
            applyContent();
            auto* bytes = static_cast<unsigned char*>(shipped);
            int truce = 0;
            int spriteValue = 0;
            int priority = 0;
            std::memcpy(&truce, bytes + 0x3c, sizeof(truce));
            std::memcpy(&spriteValue, bytes + 0x38, sizeof(spriteValue));
            std::memcpy(&priority, bytes + 0xc10, sizeof(priority));
            Check(cbObject("claim") == shipped && CbTypeStandInVectorCount() == 1 &&
                      CbTypeStandInPermanentCount() == 0 &&
                      PluginLogged("written into the object the registry already answers"),
                  "modify: the existing object is updated in place and nothing is inserted");
            Check(truce == 1095 && spriteValue == 2 && priority == 5 &&
                      bytes[0xbe5] == 0 && bytes[0xbe6] == 0,
                  "modify: truce_days, sprite, sort_priority and the bools are written onto the "
                  "shipped object");
            Check(CbChildren(shipped, 0x80) == 1 &&
                      CbFloatBits(shipped, 0xc40) == 0x3fa00000u &&
                      CbChildren(shipped, 0xc40 + 0x28) == 1 &&
                      CbEntryFactor(shipped, 0xc40, 0) == 700,
                  "modify: is_valid is replaced and ai_will_do stores float 1.25f (0x3fa00000) "
                  "with its base trigger and entry");
            Check(destroyClauses(shipped) == 2 && clauseLive() == liveStart,
                  "modify: the two managed clauses tear down to the starting clause balance");
        }
        clearPending();
        resetApplied();
    }

    // Refusals: create-only fields on an existing cb, and third_party_portrait is not a field.
    {
        resetAll();
        void* shipped = SeedCbTypeStandIn("claim");
        if (shipped != nullptr) {
            FieldBuilder permanent;
            permanent.Bool("is_permanent", true);
            Check(declareContent("cb_type", "testmod", "claim", 0, 0, permanent.fields,
                                 permanent.count) == 1,
                  "create-only: the is_permanent declaration records");
            applyContent();
            Check(PluginLogged("mod 'testmod' kind 'cb_type' declaration 'claim' refused: field "
                               "'is_permanent' cannot change on an existing definition "
                               "(create-only)"),
                  "create-only: is_permanent on an existing cb is refused one line");
        }
        clearPending();
        resetApplied();
        void* shippedAgain = SeedCbTypeStandIn("claim");
        if (shippedAgain != nullptr) {
            FieldBuilder revolt;
            revolt.Bool("can_call_vassals", true);
            Check(declareContent("cb_type", "testmod", "claim", 0, 0, revolt.fields, revolt.count) == 1,
                  "create-only: the can_call_vassals declaration records");
            applyContent();
            Check(PluginLogged("field 'can_call_vassals' cannot change on an existing "
                               "definition (create-only)"),
                  "create-only: can_call_vassals on an existing cb is refused one line");
        }
        clearPending();
        resetApplied();
        FieldBuilder portrait;
        portrait.Text("third_party_portrait", "event_target:invasion_of_china_claimant");
        Check(declareContent("cb_type", "testmod", "portrait_cb", 0, 0, portrait.fields,
                             portrait.count) == 1,
              "refusal: the third_party_portrait declaration records");
        applyContent();
        Check(PluginLogged("field 'third_party_portrait' is not in the descriptor"),
              "refusal: third_party_portrait is not a field and is refused one line");
        clearPending();
        resetApplied();
    }

    setContentRegistry(nullptr);
    ResetCbTypeStandIn();
}

}  // namespace ck2net_test
