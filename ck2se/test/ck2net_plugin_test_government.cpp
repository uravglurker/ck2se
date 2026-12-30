// The government content kind: descriptor/fields, the 5-flag ctor, the 40 bit-packed flags
// through the bit writer, the list adapters (holding/tier names), the three embedded modifier
// blocks, the inherited base clauses and default law group link, modify-existing safe fields and
// the create-only/refused fields.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

namespace {

const ck2net::Ck2NetFieldDesc* GovField(const ck2net::Ck2NetKindDesc& kind, const char* script) {
    for (std::uint32_t index = 0; index < kind.fieldCount; ++index) {
        if (std::strcmp(kind.fields[index].script, script) == 0) return &kind.fields[index];
    }
    return nullptr;
}

std::string GovString(void* object, std::size_t offset) {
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

std::int32_t GovWord(void* object, std::size_t offset) {
    std::int32_t value = 0;
    std::memcpy(&value, static_cast<unsigned char*>(object) + offset, sizeof(value));
    return value;
}

unsigned char GovByte(void* object, std::size_t offset) {
    return static_cast<unsigned char*>(object)[offset];
}

int GovChildren(void* object, std::size_t offset) {
    if (object == nullptr) return -1;
    auto* container = static_cast<unsigned char*>(object) + offset;
    auto** begin = *reinterpret_cast<void***>(container + 0x10);
    auto** end = *reinterpret_cast<void***>(container + 0x18);
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    return static_cast<int>(end - begin);
}

int GovIntListCount(void* object, std::size_t offset) {
    auto* begin = *reinterpret_cast<std::int32_t**>(static_cast<unsigned char*>(object) + offset);
    auto* end =
        *reinterpret_cast<std::int32_t**>(static_cast<unsigned char*>(object) + offset + 8);
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    return static_cast<int>(end - begin);
}

std::int32_t GovIntListAt(void* object, std::size_t offset, int index) {
    auto* begin = *reinterpret_cast<std::int32_t**>(static_cast<unsigned char*>(object) + offset);
    auto* end =
        *reinterpret_cast<std::int32_t**>(static_cast<unsigned char*>(object) + offset + 8);
    if (begin == nullptr || end == nullptr || index < 0 || begin + index >= end) return -1;
    return begin[index];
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
    void List(const char* name, const char* const* items, int itemCount) {
        fields[count].field = name;
        fields[count].type = static_cast<std::uint32_t>(ck2net::Ck2NetValueType::StringList);
        fields[count].items = items;
        fields[count].itemCount = static_cast<std::uint32_t>(itemCount);
        ++count;
    }
};

}  // namespace

void RunGovernmentTests(HMODULE module) {
    std::printf("\n[government: descriptor, bit flags, lists, blocks, clauses, modify-existing]\n");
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
    auto governmentObject = reinterpret_cast<void* (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_GovernmentObject"));
    auto setDefinitionClause = reinterpret_cast<int (*)(const char*, const char*, const char*,
                                                        const char*, int, void*, void*)>(
        GetProcAddress(module, "Ck2NetTest_SetDefinitionClause"));
    auto applyPendingClauses = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ApplyPendingDefinitionClauses"));
    auto destroyLawClauses = reinterpret_cast<int (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_DestroyLawClauses"));
    auto readContentFields = reinterpret_cast<int (*)(const char*, const char*, void*, int, int*)>(
        GetProcAddress(module, "Ck2NetTest_ReadContentFields"));
    Check(declareContent != nullptr && applyContent != nullptr && resetApplied != nullptr &&
              clearPending != nullptr && setContentRegistry != nullptr &&
              setContentRva != nullptr && governmentObject != nullptr &&
              setDefinitionClause != nullptr && applyPendingClauses != nullptr &&
              destroyLawClauses != nullptr && readContentFields != nullptr,
          "the government content, read and clause seams are exported");
    if (declareContent == nullptr || applyContent == nullptr || resetApplied == nullptr ||
        clearPending == nullptr || setContentRegistry == nullptr || setContentRva == nullptr ||
        governmentObject == nullptr || setDefinitionClause == nullptr ||
        applyPendingClauses == nullptr || destroyLawClauses == nullptr ||
        readContentFields == nullptr)
        return;

    auto resetAll = [&]() {
        ResetLawStandIn();
        ResetGovernmentStandIn();
        setContentRegistry(LawManagerSlot());
        setContentRva(0x1665e70u, LawDefaultGroupCell());
        clearPending();
        resetApplied();
    };

    // Descriptor and fields.
    {
        const Ck2NetKindDesc& kind = government::kKind;
        Check(kind.size == 0x1978u && kind.ctor == 14070u && kind.loader == 8886u &&
                  kind.registry.rva == 0x176dad8u && kind.registry.indirect == 1u &&
                  kind.registry.add == 0x240u && kind.registry.count == 0u &&
                  kind.registry.bucket == 4u && kind.registry.buckets == 8u &&
                  kind.registry.begin == 0x10u && kind.registry.end == 0x18u &&
                  kind.registry.cap == 0x20u && kind.nameOffset == 0x368u &&
                  kind.shape == Ck2NetShape::A1 &&
                  kind.insert.kind == Ck2NetInsert::HashVector &&
                  kind.insert.helper == 4121u && kind.insert.push == 2710u &&
                  kind.finaliser == 0u && kind.finaliserScope == Ck2NetScope::None &&
                  kind.save == Ck2NetSave::Name && kind.find == Ck2NetFind::NameHash &&
                  kind.findId == 4122u && std::strcmp(kind.family, "governments") == 0,
              "descriptor: government is A1 hash+vector on DAT_14176DAD8 +0x240/+0x250, size "
              "0x1978, ctor 14070, insert 4121, push 2710, finder 4122, save name, family "
              "governments");
        Check(kind.fieldCount == 88u, "fields: government carries all 88 descriptor rows");
        const Ck2NetFieldDesc* aggression = GovField(kind, "aggression");
        const Ck2NetFieldDesc* allowLooting = GovField(kind, "allow_looting");
        const Ck2NetFieldDesc* grantKingdoms =
            GovField(kind, "can_grant_kingdoms_and_empires_to_other_government");
        const Ck2NetFieldDesc* canBuildHoldings = GovField(kind, "can_build_holdings");
        const Ck2NetFieldDesc* preferred = GovField(kind, "preferred_holdings");
        const Ck2NetFieldDesc* tiers = GovField(kind, "free_revoke_on_tiers");
        const Ck2NetFieldDesc* potential = GovField(kind, "potential");
        const Ck2NetFieldDesc* allow = GovField(kind, "allow");
        Check(aggression != nullptr && aggression->offset == 0x193cu &&
                  aggression->width == 4u && aggression->type == Ck2NetValueType::Int32 &&
                  std::strcmp(aggression->defaultValue, "1000") == 0 &&
                  allowLooting != nullptr && allowLooting->offset == 0x196du &&
                  allowLooting->width == 0u && allowLooting->bit == 4u &&
                  allowLooting->type == Ck2NetValueType::BitFlag &&
                  std::strcmp(allowLooting->write, "bit-flag") == 0 &&
                  grantKingdoms != nullptr && grantKingdoms->offset == 0x196fu &&
                  grantKingdoms->bit == 4u && std::strcmp(grantKingdoms->defaultValue, "1") == 0 &&
                  canBuildHoldings != nullptr &&
                  std::strcmp(canBuildHoldings->write, "bit-flag") == 0,
              "fields: aggression (+0x193c, default 1000), the bit-packed flags (0x196c..0x1971, "
              "zero width, bit index) and the can_build_holdings alias land at their offsets");
        Check(preferred != nullptr && preferred->offset == 0x940u &&
                  preferred->width == 0x18u &&
                  preferred->type == Ck2NetValueType::HoldingIndexList &&
                  std::strcmp(preferred->write, "holding-index-list") == 0 &&
                  tiers != nullptr && tiers->offset == 0xc28u &&
                  tiers->type == Ck2NetValueType::TierList &&
                  std::strcmp(tiers->write, "tier-list") == 0,
              "fields: the holding-index and tier lists carry the 0x18 header and the name-list "
              "writers");
        Check(potential != nullptr && potential->offset == 0x3b8u && potential->width == 8u &&
                  potential->type == Ck2NetValueType::ClauseTriggerPointer &&
                  allow != nullptr && allow->offset == 0x428u &&
                  allow->type == Ck2NetValueType::ClauseTrigger,
              "fields: the inherited base clauses (potential pointer at +0x3b8, allow at +0x428) "
              "are in the descriptor for the clause seam");
        Check(GovField(kind, "color") == nullptr && GovField(kind, "offmap_power") == nullptr &&
                  GovField(kind, "group") == nullptr,
              "fields: color, offmap_power and group are refused first cut (no descriptor row)");
        const KindAudit audit = AuditKind(kind);
        Check(!audit.failed, "self-check: the government layout audit passes");
    }

    // Create default: the ctor defaults and the default law group link.
    {
        resetAll();
        Check(declareContent("government", "testmod", "default_gov", 0, 0, nullptr, 0) == 1,
              "create default: the empty government declaration records");
        applyContent();
        void* object = governmentObject("default_gov");
        Check(object != nullptr && GovernmentManagerVectorCount(0x250) == 1 &&
                  GovernmentManagerVectorAt(0x250, 0) == object && g_governmentCtorCalls == 1,
              "create default: the new government is in the +0x240 hash and +0x250 vector");
        if (object != nullptr) {
            void* group = nullptr;
            std::memcpy(&group, static_cast<unsigned char*>(object) + 0x398, sizeof(group));
            Check(GovString(object, 0x368) == "default_gov" && GovWord(object, 0x193c) == 1000 &&
                      GovByte(object, 0x196c) == 0x01 && GovByte(object, 0x196d) == 0x64 &&
                      GovByte(object, 0x196e) == 0xfc && GovByte(object, 0x196f) == 0xbf &&
                      GovByte(object, 0x1970) == 0xf8 && GovByte(object, 0x1971) == 0x09 &&
                      group == LawDefaultGroupObject(),
                  "create default: name, default aggression 1000, section bit 0 (feudal), the ctor "
                  "flag defaults 0x64/0xfc/0xbf/0xf8/0x09 and the default law group at +0x398");
        }
        clearPending();
        resetApplied();
    }

    // Create fields: section flag, scalars/strings, bit flags (read-modify-write), lists,
    // base + named modifier blocks.
    {
        resetAll();
        FieldBuilder fields;
        fields.Bool("feudal", true);
        fields.Bool("republic", false);
        fields.Bool("theocracy", false);
        fields.Bool("tribal", false);
        fields.Bool("nomadic", false);
        fields.Int("aggression", 1500);
        fields.Int("max_consorts", 3);
        fields.Text("frame_suffix", "custom");
        fields.Text("title_prefix", "custom_");
        fields.Bool("allow_looting", true);
        fields.Bool("allows_matrilineal_marriage", false);
        fields.Bool("can_grant_kingdoms_and_empires_to_other_government", false);
        fields.Bool("can_build_holdings", false);
        const char* holdings[] = {"castle", "city"};
        const char* allowed[] = {"temple"};
        const char* tiers[] = {"duke", "king"};
        fields.List("preferred_holdings", holdings, 2);
        fields.List("allowed_holdings", allowed, 1);
        fields.List("free_revoke_on_tiers", tiers, 2);
        fields.Float("court_size_modifier", 0.5f);
        fields.Float("unit_modifier.martial", 0.1f);
        fields.Float("character_modifier.martial", 0.2f);
        Check(declareContent("government", "testmod", "probe_gov", 0, 0, fields.fields,
                             fields.count) == 1,
              "create fields: the government declaration records");
        applyContent();
        void* object = governmentObject("probe_gov");
        Check(object != nullptr, "create fields: the government object is answerable");
        if (object != nullptr) {
            Check(GovByte(object, 0x196c) == 0x01 &&
                      GovWord(object, 0x193c) == 1500 && GovWord(object, 0x1928) == 3 &&
                      GovString(object, 0x18e8) == "custom" &&
                      GovString(object, 0x1908) == "custom_",
                  "create fields: the section bits, ints and strings land at their offsets");
            Check(GovByte(object, 0x196d) == 0x70 && GovByte(object, 0x196e) == 0x3c &&
                      GovByte(object, 0x196f) == 0xac && GovByte(object, 0x1971) == 0x09,
                  "create fields: bit flags write through read-modify-write (allow_looting sets "
                  "0x196d bit 4, allows_matrilineal_marriage clears bit 2, can_grant... clears "
                  "0x196f bit 4, can_build_holdings clears 0x196e bits 6/7 and 0x196f bits 0/1)");
            Check(GovIntListCount(object, 0x940) == 2 &&
                      GovIntListAt(object, 0x940, 0) == 0 &&
                      GovIntListAt(object, 0x940, 1) == 1 &&
                      GovIntListCount(object, 0x958) == 1 &&
                      GovIntListAt(object, 0x958, 0) == 2 &&
                      GovIntListCount(object, 0xc28) == 2 &&
                      GovIntListAt(object, 0xc28, 0) == 3 &&
                      GovIntListAt(object, 0xc28, 1) == 4,
                  "create fields: holding-index lists store 0..9 and tier lists 1..5 in the int "
                  "vectors");
            Check(GovWord(object, 0x28 + 189 * 4) == 500 && GovByte(object, 0x391) == 0 &&
                      GovWord(object, 0xc88 + 0x28 + 85 * 4) == 100 &&
                      GovByte(object, 0xc88 + 0x391) == 0 &&
                      GovWord(object, 0x14c8 + 0x28 + 85 * 4) == 200 &&
                      GovByte(object, 0x14c8 + 0x391) == 0,
                  "create fields: the base block (+0, slot 189) and unit_modifier (+0xc88) / "
                  "character_modifier (+0x14c8) slots (martial 85) store x1000 and clear the "
                  "has-value byte");
        }
        clearPending();
        resetApplied();
    }

    // Generic read: BitFlag rows come back as Bool values and string lists come back as items;
    // the can_build_holdings alias (bit on the group row) is not readable.
    {
        resetAll();
        FieldBuilder fields;
        fields.Bool("allow_looting", true);
        fields.Bool("allow_title_revokation", false);
        const char* names[] = {"muslim_government", "tribal_government"};
        fields.List("accepts_liege_governments", names, 2);
        Check(declareContent("government", "testmod", "read_gov", 0, 0, fields.fields,
                             fields.count) == 1,
              "read: the government declaration records");
        applyContent();
        void* object = governmentObject("read_gov");
        Check(object != nullptr, "read: the government object is answerable");
        std::vector<unsigned char> buffer(65536);
        int written = 0;
        Check(readContentFields("government", "read_gov", buffer.data(),
                                static_cast<int>(buffer.size()), &written) == 0 &&
                  written >= 16,
              "read: ReadContentFields answers the government object");
        auto fieldAt = [&](const char* name, int& type, long long& integer,
                           std::vector<std::string>& items) -> bool {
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
                std::int32_t nameAt = 0, typeAt = 0, itemsAt = -1, itemCount = 0;
                long long integerAt = 0;
                std::memcpy(&nameAt, buffer.data() + at, 4);
                std::memcpy(&typeAt, buffer.data() + at + 4, 4);
                std::memcpy(&integerAt, buffer.data() + at + 8, 8);
                std::memcpy(&itemsAt, buffer.data() + at + 20, 4);
                std::memcpy(&itemCount, buffer.data() + at + 24, 4);
                if (textAt(nameAt) != name) continue;
                type = typeAt;
                integer = integerAt;
                items.clear();
                for (int item = 0; item < itemCount; ++item) {
                    std::int32_t cell = 0;
                    const std::size_t cellAt = static_cast<std::size_t>(itemsAt) + item * 4;
                    if (itemsAt < 0 || cellAt + 4 > buffer.size()) break;
                    std::memcpy(&cell, buffer.data() + cellAt, 4);
                    items.push_back(textAt(cell));
                }
                return true;
            }
            return false;
        };
        int type = -1;
        long long integer = -1;
        std::vector<std::string> items;
        Check(fieldAt("allow_looting", type, integer, items) && type == 3 && integer == 1 &&
                  fieldAt("allow_title_revokation", type, integer, items) && type == 3 &&
                  integer == 0,
              "read: the bit-flag rows read back as Bool values (allow_looting 1, "
              "allow_title_revokation 0)");
        Check(fieldAt("accepts_liege_governments", type, integer, items) && type == 6 &&
                  items.size() == 2 && items[0] == "muslim_government" &&
                  items[1] == "tribal_government",
              "read: the string-list field reads back its items");
        Check(!fieldAt("can_build_holdings", type, integer, items),
              "read: the can_build_holdings alias row is not readable (its four bits are)");
        clearPending();
        resetApplied();
    }

    // Section: a republic flag packs bit 1; two flags refuse; an existing government refuses a
    // section change; color/offmap_power/group refuse.
    {
        resetAll();
        FieldBuilder fields;
        fields.Bool("republic", true);
        Check(declareContent("government", "testmod", "republic_gov", 0, 0, fields.fields,
                             fields.count) == 1,
              "section: the republic government declaration records");
        applyContent();
        void* object = governmentObject("republic_gov");
        Check(object != nullptr && GovByte(object, 0x196c) == 0x02,
              "section: the republic flag is 0x196c bit 1");
        clearPending();
        resetApplied();

        FieldBuilder two;
        two.Bool("feudal", true);
        two.Bool("republic", true);
        Check(declareContent("government", "testmod", "two_section_gov", 0, 0, two.fields,
                             two.count) == 1,
              "section refusal: the two-flag declaration records");
        applyContent();
        Check(governmentObject("two_section_gov") == nullptr &&
                  PluginLogged("section flags are set"),
              "section refusal: two section flags refuse the declaration and nothing is inserted");
        clearPending();
        resetApplied();

        resetAll();
        void* shipped = SeedGovernmentStandIn("shipped_gov", 0);
        Check(shipped != nullptr && governmentObject("shipped_gov") == shipped,
              "modify existing: a seeded shipped government is answerable");
        FieldBuilder change;
        change.Bool("republic", true);
        Check(declareContent("government", "testmod", "shipped_gov", 0, 0, change.fields,
                             change.count) == 1,
              "modify existing: the section-change declaration records");
        applyContent();
        Check(PluginLogged("cannot change on an existing government") &&
                  GovernmentManagerVectorCount(0x250) == 1,
              "modify existing: the section ctor bits are create-only and nothing new is "
              "inserted");
        clearPending();
        resetApplied();

        const char* refused[] = {"color", "offmap_power", "group"};
        for (const char* field : refused) {
            resetAll();
            FieldBuilder bad;
            bad.Int(field, 1);
            bool logged = false;
            int accepted = declareContent("government", "testmod", "refused_gov", 0, 0,
                                           bad.fields, bad.count);
            if (field[0] == 'c') logged = PluginLogged("'color' is a 0x28 sub-object");
            else if (field[0] == 'o') logged = PluginLogged("'offmap_power' is an interned token");
            else logged = PluginLogged("'group' would link the government");
            Check(accepted == 0 && logged, "refusal: color/offmap_power/group refuse with one line");
            clearPending();
            resetApplied();
        }
    }

    // Modify existing: safe scalar, flag and list writes into the parsed object.
    {
        resetAll();
        void* shipped = SeedGovernmentStandIn("shipped_gov", 0);
        Check(shipped != nullptr, "modify fields: the seeded government stands in");
        FieldBuilder fields;
        fields.Int("aggression", 1200);
        fields.Bool("allow_looting", true);
        const char* holdings[] = {"temple"};
        fields.List("preferred_holdings", holdings, 1);
        fields.Float("court_size_modifier", 0.25f);
        fields.Float("unit_modifier.martial", 0.3f);
        fields.Float("character_modifier.martial", 0.4f);
        Check(declareContent("government", "testmod", "shipped_gov", 0, 0, fields.fields,
                             fields.count) == 1,
              "modify fields: the safe-field declaration records");
        applyContent();
        void* again = governmentObject("shipped_gov");
        Check(again == shipped && g_governmentCtorCalls == 1 &&
                  GovernmentManagerVectorCount(0x250) == 1,
              "modify fields: the existing object is written in place (no construct, no insert)");
        if (shipped != nullptr) {
            Check(GovWord(shipped, 0x193c) == 1200 && GovByte(shipped, 0x196d) == 0x74 &&
                      GovIntListCount(shipped, 0x940) == 1 &&
                      GovIntListAt(shipped, 0x940, 0) == 2 &&
                      GovWord(shipped, 0x28 + 189 * 4) == 250 &&
                      GovByte(shipped, 0x391) == 0 &&
                      GovWord(shipped, 0xc88 + 0x28 + 85 * 4) == 300 &&
                      GovByte(shipped, 0xc88 + 0x391) == 0 &&
                      GovWord(shipped, 0x14c8 + 0x28 + 85 * 4) == 400 &&
                      GovByte(shipped, 0x14c8 + 0x391) == 0,
                  "modify fields: the existing government takes the scalar, the bit flag, the "
                  "replaced holding list and the base + named modifier-block values (has-value "
                  "cleared)");
        }
        clearPending();
        resetApplied();
    }

    // Base clauses through the clause seam: the pointer-stored potential block and the embedded
    // allow trigger both install on a government.
    {
        resetAll();
        void* object = SeedGovernmentStandIn("clause_gov", 0);
        Check(object != nullptr, "clauses: the seeded government stands in");
        int body = 31;
        int state = 32;
        Check(setDefinitionClause("government", "testmod", "clause_gov", "allow", 0, &body,
                                  &state) == 1 &&
                  setDefinitionClause("government", "testmod", "clause_gov", "potential", 0,
                                      &body, &state) == 1,
              "clauses: the inline allow and pointer potential clauses record");
        applyPendingClauses();
        if (object != nullptr) {
            void* block = nullptr;
            std::memcpy(&block, static_cast<unsigned char*>(object) + 0x3b8, sizeof(block));
            Check(GovChildren(object, 0x428) == 1 && block != nullptr &&
                      GovChildren(block, 0) == 1,
                  "clauses: allow lands in the +0x428 block and potential creates its 0x60 block "
                  "with one managed child");
            destroyLawClauses(object);
        }
        clearPending();
        resetApplied();
    }

    ResetGovernmentStandIn();
    setContentRegistry(nullptr);
    setContentRva(0, nullptr);
}

}  // namespace ck2net_test
