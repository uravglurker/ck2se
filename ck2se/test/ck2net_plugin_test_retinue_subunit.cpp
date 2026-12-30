// The retinue_subunit content kind: descriptor/fields (shape A2 vector, linear-scan finder),
// create defaults, unit types/amounts, Q15 costs, the shared cost enum, the special-troop name
// resolver, the embedded modifier block at +0x48, the potential clause at +0x468, modify-existing
// safe fields and the create-only/refused fields.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

namespace {

const ck2net::Ck2NetFieldDesc* RetField(const ck2net::Ck2NetKindDesc& kind, const char* script) {
    for (std::uint32_t index = 0; index < kind.fieldCount; ++index) {
        if (std::strcmp(kind.fields[index].script, script) == 0) return &kind.fields[index];
    }
    return nullptr;
}

std::string RetString(void* object, std::size_t offset) {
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

std::int32_t RetWord(void* object, std::size_t offset) {
    std::int32_t value = 0;
    std::memcpy(&value, static_cast<unsigned char*>(object) + offset, sizeof(value));
    return value;
}

std::int64_t RetWide(void* object, std::size_t offset) {
    std::int64_t value = 0;
    std::memcpy(&value, static_cast<unsigned char*>(object) + offset, sizeof(value));
    return value;
}

void* RetPointer(void* object, std::size_t offset) {
    void* value = nullptr;
    std::memcpy(&value, static_cast<unsigned char*>(object) + offset, sizeof(value));
    return value;
}

unsigned char RetByte(void* object, std::size_t offset) {
    return static_cast<unsigned char*>(object)[offset];
}

int RetChildren(void* object, std::size_t offset) {
    if (object == nullptr) return -1;
    auto* container = static_cast<unsigned char*>(object) + offset;
    auto** begin = *reinterpret_cast<void***>(container + 0x10);
    auto** end = *reinterpret_cast<void***>(container + 0x18);
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    return static_cast<int>(end - begin);
}

struct FieldBuilder {
    ck2net::content::DeclaredField fields[32] = {};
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
};

}  // namespace

void RunRetinueSubunitTests(HMODULE module) {
    std::printf("\n[retinue_subunit: descriptor, A2 vector, fields, modifier block, clause, modify-existing]\n");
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
    auto retinueObject = reinterpret_cast<void* (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_RetinueSubunitObject"));
    auto setDefinitionClause = reinterpret_cast<int (*)(const char*, const char*, const char*,
                                                        const char*, int, void*, void*)>(
        GetProcAddress(module, "Ck2NetTest_SetDefinitionClause"));
    auto applyPendingClauses = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ApplyPendingDefinitionClauses"));
    auto destroyRetinueClauses = reinterpret_cast<int (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_DestroyRetinueSubunitClauses"));
    auto readContentFields = reinterpret_cast<int (*)(const char*, const char*, void*, int, int*)>(
        GetProcAddress(module, "Ck2NetTest_ReadContentFields"));
    Check(declareContent != nullptr && applyContent != nullptr && resetApplied != nullptr &&
              clearPending != nullptr && setContentRegistry != nullptr &&
              setContentRva != nullptr && retinueObject != nullptr &&
              setDefinitionClause != nullptr && applyPendingClauses != nullptr &&
              destroyRetinueClauses != nullptr && readContentFields != nullptr,
          "the retinue_subunit content, read and clause seams are exported");
    if (declareContent == nullptr || applyContent == nullptr || resetApplied == nullptr ||
        clearPending == nullptr || setContentRegistry == nullptr || setContentRva == nullptr ||
        retinueObject == nullptr || setDefinitionClause == nullptr ||
        applyPendingClauses == nullptr || destroyRetinueClauses == nullptr ||
        readContentFields == nullptr)
        return;

    auto resetAll = [&]() {
        ResetRetinueStandIn();
        setContentRegistry(RetinueStandInSlot());
        setContentRva(0x16674c0u, SpecialTroopStandInSlot());
        clearPending();
        resetApplied();
    };

    // Descriptor and fields: shape A2 vector behind DAT_141667448, linear-scan finder 17108,
    // 0x4e0 object, ctor 17095, insert vector push 2710, save name, 10 rows.
    {
        const Ck2NetKindDesc& kind = retinue_subunit::kKind;
        Check(kind.size == 0x4e0u && kind.ctor == 17095u && kind.loader == 17107u &&
                  kind.registry.rva == 0x1667448u && kind.registry.indirect == 1u &&
                  kind.registry.add == 0u && kind.registry.count == 0u &&
                  kind.registry.bucket == 0u && kind.registry.buckets == 0u &&
                  kind.registry.begin == 0u && kind.registry.end == 8u &&
                  kind.registry.cap == 0x10u && kind.nameOffset == 0x10u &&
                  kind.shape == Ck2NetShape::A2 &&
                  kind.insert.kind == Ck2NetInsert::Vector &&
                  kind.insert.push == 2710u &&
                  kind.finaliser == 0u && kind.finaliserScope == Ck2NetScope::None &&
                  kind.save == Ck2NetSave::Name && kind.find == Ck2NetFind::NameScan &&
                  kind.findId == 17108u && std::strcmp(kind.family, "retinue_subunits") == 0 &&
                  kind.afterInsert == Ck2NetAfterInsert::ParseVtable3 &&
                  kind.requiresKinds[0] == '\0',
              "descriptor: retinue_subunit is A2 vector behind DAT_141667448 (no hash), size 0x4e0, "
              "ctor 17095, insert vector push 2710, finder 17108 name-scan, save name, family "
              "retinue_subunits");
        Check(kind.fieldCount == 10u, "fields: retinue_subunit carries all 10 descriptor rows");
        const Ck2NetFieldDesc* firstType = RetField(kind, "first_type");
        const Ck2NetFieldDesc* secondType = RetField(kind, "second_type");
        const Ck2NetFieldDesc* firstAmount = RetField(kind, "first_amount");
        const Ck2NetFieldDesc* secondAmount = RetField(kind, "second_amount");
        const Ck2NetFieldDesc* special = RetField(kind, "special_troops");
        const Ck2NetFieldDesc* hire = RetField(kind, "hire_cost");
        const Ck2NetFieldDesc* maintenance = RetField(kind, "maintenance_multiplier");
        const Ck2NetFieldDesc* prestige = RetField(kind, "costs_prestige");
        const Ck2NetFieldDesc* piety = RetField(kind, "costs_piety");
        const Ck2NetFieldDesc* potential = RetField(kind, "potential");
        Check(firstType != nullptr && firstType->offset == 0x30u && firstType->width == 4u &&
                  secondType != nullptr && secondType->offset == 0x34u &&
                  firstAmount != nullptr && firstAmount->offset == 0x38u &&
                  secondAmount != nullptr && secondAmount->offset == 0x3cu &&
                  firstAmount->type == Ck2NetValueType::Int32 &&
                  secondAmount->type == Ck2NetValueType::Int32,
              "fields: first_type +0x30, second_type +0x34, first_amount +0x38 and second_amount "
              "+0x3c land at their offsets");
        Check(special != nullptr && special->offset == 0x40u && special->width == 8u &&
                  special->type == Ck2NetValueType::SpecialTroopName &&
                  std::strcmp(special->write, "special-troop-name") == 0 &&
                  (special->access & kCreateOnly) != 0 &&
                  hire != nullptr && hire->offset == 0x4c8u && hire->width == 8u &&
                  hire->type == Ck2NetValueType::Int64 &&
                  maintenance != nullptr && maintenance->offset == 0x4d0u &&
                  maintenance->width == 8u && maintenance->type == Ck2NetValueType::Int64,
              "fields: special_troops (+0x40, resolver writer, create-only) and the two int64 "
              "costs (+0x4c8/+0x4d0) land at their offsets");
        Check(prestige != nullptr && prestige->offset == 0x4d8u && prestige->width == 0u &&
                  prestige->type == Ck2NetValueType::Bool &&
                  std::strcmp(prestige->write, "cost-flag") == 0 &&
                  (prestige->access & kCreateOnly) == 0 &&
                  piety != nullptr && piety->offset == 0x4d8u && piety->width == 0u &&
                  std::strcmp(piety->write, "cost-flag") == 0,
              "fields: costs_prestige and costs_piety share +0x4d8 through the cost-flag writer "
              "(width 0, one enum slot)");
        Check(potential != nullptr && potential->offset == 0x468u && potential->width == 0u &&
                  potential->type == Ck2NetValueType::ClauseTrigger &&
                  std::strcmp(potential->write, "clause-into-compound") == 0 &&
                  RetField(kind, "modifier") == nullptr,
              "fields: potential at +0x468 is in the descriptor for the clause seam; the modifier "
              "block at +0x48 is a modifier kind, not a scalar row");
        const KindAudit audit = AuditKind(kind);
        Check(!audit.failed && audit.fieldCount == 10u && audit.checked == 7u &&
                  audit.unverifiable == 3u,
              "self-check: the retinue layout audit passes with 7 checked rows and 3 unverifiable "
              "rows (special-troop name and the two width-0 cost flags)");
    }

    // Create default: the ctor defaults and an A2 vector append (no hash).
    {
        resetAll();
        Check(declareContent("retinue_subunit", "testmod", "default_ret", 0, 0, nullptr, 0) == 1,
              "create default: the empty retinue declaration records");
        applyContent();
        void* object = retinueObject("default_ret");
        Check(object != nullptr && RetinueStandInVectorCount() == 1 &&
                  RetinueStandInVectorAt(0) == object && g_retinueCtorCalls == 1,
              "create default: the new retinue is appended to the heap vector (no hash)");
        if (object != nullptr) {
            Check(RetString(object, 0x10) == "default_ret" &&
                      RetWord(object, 0x30) == 0 && RetWord(object, 0x34) == 0 &&
                      RetWord(object, 0x38) == 0 && RetWord(object, 0x3c) == 0 &&
                      RetPointer(object, 0x40) == SpecialTroopSentinelStandIn() &&
                      RetWide(object, 0x4c8) == 0 && RetWide(object, 0x4d0) == 0 &&
                      RetWord(object, 0x4d8) == 0 &&
                      RetByte(object, 0x48 + 0x391) == 1,
                  "create default: name, zero types/amounts, the special-troop sentinel, zero "
                  "costs and the modifier block has-value byte start at their ctor defaults");
        }
        clearPending();
        resetApplied();
    }

    // Create fields: types/amounts, Q15 costs, the prestige enum, the special-troop resolver and
    // the embedded modifier block at +0x48.
    {
        resetAll();
        void* shipped = SeedRetinueStandIn("TRIBAL_RET_1");
        void* special = SeedSpecialTroopStandIn("horse_archers");
        Check(shipped != nullptr && special != nullptr, "create: the shipped retinue and special troop seed");
        FieldBuilder fields;
        fields.Int("first_type", 1);       // heavy infantry
        fields.Int("first_amount", 150);
        fields.Int("second_type", 5);      // archers
        fields.Int("second_amount", 50);
        fields.Int("hire_cost", 75LL * 0x8000);
        fields.Int("maintenance_multiplier", 0x8000LL * 3 / 4);
        fields.Bool("costs_prestige", true);
        fields.Text("special_troops", "horse_archers");
        fields.Float("martial", 0.25f);
        Check(declareContent("retinue_subunit", "testmod", "probe_ret", 0, 0, fields.fields,
                             fields.count) == 1,
              "create fields: the retinue declaration records");
        applyContent();
        void* object = retinueObject("probe_ret");
        Check(object != nullptr && RetinueStandInVectorCount() == 2 &&
                  RetinueStandInVectorAt(0) == shipped &&
                  RetinueStandInVectorAt(1) == object && g_retinueCtorCalls == 2,
              "create fields: the new retinue is appended after the shipped one (linear scan sees "
              "both)");
        if (object != nullptr) {
            Check(RetString(object, 0x10) == "probe_ret" &&
                      RetWord(object, 0x30) == 1 && RetWord(object, 0x34) == 5 &&
                      RetWord(object, 0x38) == 150 && RetWord(object, 0x3c) == 50 &&
                      RetWide(object, 0x4c8) == 75LL * 0x8000 &&
                      RetWide(object, 0x4d0) == 0x8000LL * 3 / 4 &&
                      RetWord(object, 0x4d8) == 1 &&
                      RetPointer(object, 0x40) == special,
                  "create fields: name, types/amounts, Q15 costs, the prestige enum and the "
                  "resolved special-troop pointer land at their offsets");
            Check(RetWord(object, 0x48 + 0x28 + 85 * 4) == 250 &&
                      RetByte(object, 0x48 + 0x391) == 0,
                  "create fields: the modifier key martial stores x1000 into the block at +0x48 "
                  "(slot 85) and clears the has-value byte at 0x3d9");
        }
        clearPending();
        resetApplied();
    }

    // costs_piety stores 2 in the shared enum; costs_piety = no leaves the slot unchanged.
    {
        resetAll();
        FieldBuilder piety;
        piety.Bool("costs_piety", true);
        Check(declareContent("retinue_subunit", "testmod", "piety_ret", 0, 0, piety.fields,
                             piety.count) == 1,
              "cost enum: the costs_piety declaration records");
        applyContent();
        void* object = retinueObject("piety_ret");
        Check(object != nullptr && RetWord(object, 0x4d8) == 2,
              "cost enum: costs_piety = yes stores 2 (piety) at +0x4d8");
        clearPending();
        resetApplied();

        resetAll();
        FieldBuilder no;
        no.Bool("costs_piety", false);
        Check(declareContent("retinue_subunit", "testmod", "gold_ret", 0, 0, no.fields,
                             no.count) == 1,
              "cost enum: the costs_piety = no declaration records");
        applyContent();
        void* gold = retinueObject("gold_ret");
        Check(gold != nullptr && RetWord(gold, 0x4d8) == 0,
              "cost enum: costs_piety = no leaves the slot at gold (0)");
        clearPending();
        resetApplied();
    }

    // Special-troop name miss refuses the declaration one line and inserts nothing.
    {
        resetAll();
        FieldBuilder fields;
        fields.Text("special_troops", "nonexistent_special_troop");
        Check(declareContent("retinue_subunit", "testmod", "bad_ret", 0, 0, fields.fields,
                             fields.count) == 1,
              "special troop: the unresolved declaration records");
        applyContent();
        Check(retinueObject("bad_ret") == nullptr &&
                  PluginLogged("special troop 'nonexistent_special_troop' does not resolve"),
              "special troop: an unresolved name refuses the declaration one line and nothing is "
              "inserted");
        clearPending();
        resetApplied();
    }

    // Enum validation: values outside 0..6 refuse at declaration time; both cost flags refuse.
    {
        resetAll();
        FieldBuilder badType;
        badType.Int("first_type", 7);
        Check(declareContent("retinue_subunit", "testmod", "bad_type_ret", 0, 0,
                             badType.fields, badType.count) == 0 &&
                  PluginLogged("outside the unit-type enum 0..6"),
              "enum validation: first_type 7 refuses the declaration one line");
        FieldBuilder negative;
        negative.Int("second_type", -1);
        Check(declareContent("retinue_subunit", "testmod", "neg_type_ret", 0, 0,
                             negative.fields, negative.count) == 0 &&
                  PluginLogged("outside the unit-type enum 0..6"),
              "enum validation: second_type -1 refuses the declaration one line");
        FieldBuilder both;
        both.Bool("costs_prestige", true);
        both.Bool("costs_piety", true);
        Check(declareContent("retinue_subunit", "testmod", "both_cost_ret", 0, 0,
                             both.fields, both.count) == 0 &&
                  PluginLogged("share the +0x4d8 cost enum - write one flag only"),
              "cost enum: setting both cost flags refuses the declaration one line");
        clearPending();
        resetApplied();
    }

    // Modify existing: safe fields, the cost enum and the modifier block are written in place;
    // special_troops and an unknown key are refused.
    {
        resetAll();
        void* shipped = SeedRetinueStandIn("TRIBAL_RET_1");
        Check(shipped != nullptr, "modify: the shipped retinue seeds");
        if (shipped != nullptr) {
            FieldBuilder fields;
            fields.Int("first_type", 3);
            fields.Int("first_amount", 200);
            fields.Int("hire_cost", 50LL * 0x8000);
            fields.Bool("costs_piety", true);
            fields.Float("martial", 0.5f);
            Check(declareContent("retinue_subunit", "testmod", "TRIBAL_RET_1", 0, 0,
                                 fields.fields, fields.count) == 1,
                  "modify: the existing retinue fields record");
            applyContent();
            Check(retinueObject("TRIBAL_RET_1") == shipped &&
                      RetinueStandInVectorCount() == 1 && g_retinueCtorCalls == 1 &&
                      PluginLogged("written into the object the registry already answers"),
                  "modify: the existing object is updated in place and nothing is inserted");
            Check(RetWord(shipped, 0x30) == 3 && RetWord(shipped, 0x38) == 200 &&
                      RetWide(shipped, 0x4c8) == 50LL * 0x8000 &&
                      RetWord(shipped, 0x4d8) == 2 &&
                      RetPointer(shipped, 0x40) == SpecialTroopSentinelStandIn() &&
                      RetWord(shipped, 0x48 + 0x28 + 85 * 4) == 500 &&
                      RetByte(shipped, 0x48 + 0x391) == 0,
                  "modify: the safe types/amounts/costs and modifier block are written onto the "
                  "shipped object while the special-troop pointer stays untouched");
        }
        clearPending();
        resetApplied();

        resetAll();
        void* shippedAgain = SeedRetinueStandIn("TRIBAL_RET_1");
        if (shippedAgain != nullptr) {
            FieldBuilder special;
            special.Text("special_troops", "horse_archers");
            Check(declareContent("retinue_subunit", "testmod", "TRIBAL_RET_1", 0, 0,
                                 special.fields, special.count) == 1,
                  "create-only: the special_troops declaration records");
            applyContent();
            Check(PluginLogged("field 'special_troops' cannot change on an existing definition "
                               "(create-only)") &&
                      RetPointer(shippedAgain, 0x40) == SpecialTroopSentinelStandIn(),
                  "create-only: special_troops on an existing retinue is refused one line");
        }
        clearPending();
        resetApplied();

        resetAll();
        FieldBuilder unknown;
        unknown.Int("bogus_key", 1);
        Check(declareContent("retinue_subunit", "testmod", "unknown_ret", 0, 0, unknown.fields,
                             unknown.count) == 1,
              "unknown key: the declaration with an unplaced key records");
        applyContent();
        Check(PluginLogged("modifier key 'bogus_key'") &&
                  retinueObject("unknown_ret") != nullptr &&
                  RetinueStandInVectorCount() == 1,
              "unknown key: a key with no descriptor row and no modifier slot logs one warning "
              "line and is not written");
        clearPending();
        resetApplied();
    }

    // Potential through the clause seam: the embedded trigger at +0x468 takes one managed child.
    {
        resetAll();
        void* object = SeedRetinueStandIn("clause_ret");
        Check(object != nullptr, "clauses: the seeded retinue stands in");
        int body = 41;
        int state = 42;
        Check(setDefinitionClause("retinue_subunit", "testmod", "clause_ret", "potential", 0,
                                  &body, &state) == 1,
              "clauses: the potential clause records");
        applyPendingClauses();
        if (object != nullptr) {
            Check(RetChildren(object, 0x468) == 1,
                  "clauses: potential lands in the +0x468 block with one managed child");
            destroyRetinueClauses(object);
        }
        clearPending();
        resetApplied();
    }

    // Generic read: the scalar rows read back and the width-0 cost/special rows do not.
    {
        resetAll();
        SeedSpecialTroopStandIn("horse_archers");
        FieldBuilder fields;
        fields.Int("first_type", 4);
        fields.Int("first_amount", 220);
        fields.Int("hire_cost", 125LL * 0x8000);
        fields.Text("special_troops", "horse_archers");
        fields.Bool("costs_prestige", true);
        Check(declareContent("retinue_subunit", "testmod", "read_ret", 0, 0, fields.fields,
                             fields.count) == 1,
              "read: the retinue declaration records");
        applyContent();
        void* object = retinueObject("read_ret");
        Check(object != nullptr, "read: the retinue object is answerable");
        std::vector<unsigned char> buffer(65536);
        int written = 0;
        Check(readContentFields("retinue_subunit", "read_ret", buffer.data(),
                                static_cast<int>(buffer.size()), &written) == 0 &&
                  written >= 16,
              "read: ReadContentFields answers the retinue object through the linear-scan finder");
        auto fieldAt = [&](const char* name, int& type, long long& integer) -> bool {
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
                std::int32_t nameAt = 0, typeAt = 0;
                long long integerAt = 0;
                std::memcpy(&nameAt, buffer.data() + at, 4);
                std::memcpy(&typeAt, buffer.data() + at + 4, 4);
                std::memcpy(&integerAt, buffer.data() + at + 8, 8);
                if (textAt(nameAt) != name) continue;
                type = typeAt;
                integer = integerAt;
                return true;
            }
            return false;
        };
        int type = -1;
        long long integer = -1;
        Check(fieldAt("first_type", type, integer) &&
                  type == static_cast<int>(Ck2NetValueType::Enum) && integer == 4 &&
                  fieldAt("first_amount", type, integer) &&
                  type == static_cast<int>(Ck2NetValueType::Int32) && integer == 220 &&
                  fieldAt("hire_cost", type, integer) &&
                  type == static_cast<int>(Ck2NetValueType::Int64) &&
                  integer == 125LL * 0x8000,
              "read: first_type (enum), first_amount and hire_cost read back");
        Check(!fieldAt("special_troops", type, integer) &&
                  !fieldAt("costs_prestige", type, integer) &&
                  !fieldAt("potential", type, integer),
              "read: the special-troop name, width-0 cost flags and potential are not readable");
        clearPending();
        resetApplied();
    }

    setContentRva(0, nullptr);
    setContentRegistry(nullptr);
    ResetRetinueStandIn();
}

}  // namespace ck2net_test
