// The mercenary content kind: descriptor/fields, create defaults, the x1000 composition stores,
// the special-troop name resolver (special_troops registry), modify-existing safe fields and the
// create-only refusals for the special-troop slot and unknown keys.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

namespace {

const ck2net::Ck2NetFieldDesc* MercField(const ck2net::Ck2NetKindDesc& kind, const char* script) {
    for (std::uint32_t index = 0; index < kind.fieldCount; ++index) {
        if (std::strcmp(kind.fields[index].script, script) == 0) return &kind.fields[index];
    }
    return nullptr;
}

std::string MercString(void* object, std::size_t offset) {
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

struct FieldBuilder {
    ck2net::content::DeclaredField fields[16] = {};
    int count = 0;

    void Int(const char* name, long long value) {
        fields[count].field = name;
        fields[count].type = static_cast<std::uint32_t>(ck2net::Ck2NetValueType::Int32);
        fields[count].integer = value;
        ++count;
    }
    void Text(const char* name, const char* value) {
        fields[count].field = name;
        fields[count].type = static_cast<std::uint32_t>(ck2net::Ck2NetValueType::SpecialTroopName);
        fields[count].text = value;
        ++count;
    }
};

}  // namespace

void RunMercenaryTests(HMODULE module) {
    std::printf("\n[mercenary: descriptor, composition fields, special troop, modify-existing]\n");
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
    auto mercObject = reinterpret_cast<void* (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_MercenaryObject"));
    Check(declareContent != nullptr && applyContent != nullptr && resetApplied != nullptr &&
              clearPending != nullptr && setContentRegistry != nullptr &&
              setContentRva != nullptr && mercObject != nullptr,
          "the mercenary content seams are exported");
    if (declareContent == nullptr || applyContent == nullptr || resetApplied == nullptr ||
        clearPending == nullptr || setContentRegistry == nullptr || setContentRva == nullptr ||
        mercObject == nullptr)
        return;

    auto resetAll = [&]() {
        ResetMercenaryStandIn();
        setContentRegistry(MercenaryStandInSlot());
        setContentRva(0x16674c0u, SpecialTroopStandInSlot());
        clearPending();
        resetApplied();
    };

    // Descriptor and fields: shape A1 on DAT_141666D38 (hash + vector), 0x80 object, ctor 14899,
    // insert 14912, finder 8446, no finaliser, save none, 11 rows.
    {
        const Ck2NetKindDesc& kind = mercenary::kKind;
        Check(kind.size == 0x80u && kind.ctor == 14899u && kind.loader == 14907u &&
                  kind.registry.rva == 0x1666d38u && kind.registry.indirect == 1u &&
                  kind.registry.add == 0u && kind.registry.count == 0u &&
                  kind.registry.bucket == 4u && kind.registry.buckets == 8u &&
                  kind.registry.begin == 0x10u && kind.registry.end == 0x18u &&
                  kind.registry.cap == 0x20u && kind.nameOffset == 0x10u &&
                  kind.shape == Ck2NetShape::A1 &&
                  kind.insert.kind == Ck2NetInsert::HashVector &&
                  kind.insert.helper == 14912u && kind.insert.push == 2710u &&
                  kind.finaliser == 0u && kind.finaliserScope == Ck2NetScope::None &&
                  kind.save == Ck2NetSave::None && kind.find == Ck2NetFind::NameHash &&
                  kind.findId == 8446u && std::strcmp(kind.family, "mercenaries") == 0 &&
                  kind.requiresKinds[0] == '\0',
              "descriptor: mercenary is A1 hash+vector into manager 0x1666d38, size 0x80, ctor "
              "14899, insert 14912, finder 8446, no finaliser, save none, family mercenaries");
        Check(kind.fieldCount == 11u, "fields: mercenary carries all 11 descriptor rows");
        const Ck2NetFieldDesc* levy = MercField(kind, "levy_size");
        const Ck2NetFieldDesc* light = MercField(kind, "light_infantry");
        const Ck2NetFieldDesc* heavy = MercField(kind, "heavy_infantry");
        const Ck2NetFieldDesc* pike = MercField(kind, "pikemen");
        const Ck2NetFieldDesc* cav = MercField(kind, "light_cavalry");
        const Ck2NetFieldDesc* knights = MercField(kind, "knights");
        const Ck2NetFieldDesc* archers = MercField(kind, "archers");
        const Ck2NetFieldDesc* galleys = MercField(kind, "galleys");
        const Ck2NetFieldDesc* subunits = MercField(kind, "num_subunits");
        const Ck2NetFieldDesc* specialCount = MercField(kind, "special_troop_count");
        const Ck2NetFieldDesc* special = MercField(kind, "special_troop");
        Check(levy != nullptr && levy->offset == 0x38u && levy->width == 4u &&
                  levy->type == Ck2NetValueType::Int32 && (levy->access & kCreateOnly) == 0 &&
                  light != nullptr && light->offset == 0x3cu &&
                  heavy != nullptr && heavy->offset == 0x40u &&
                  pike != nullptr && pike->offset == 0x44u &&
                  cav != nullptr && cav->offset == 0x48u &&
                  knights != nullptr && knights->offset == 0x4cu &&
                  archers != nullptr && archers->offset == 0x50u &&
                  galleys != nullptr && galleys->offset == 0x58u &&
                  subunits != nullptr && subunits->offset == 0x5cu &&
                  subunits->type == Ck2NetValueType::Int32 &&
                  std::strcmp(subunits->defaultValue, "3") == 0,
              "fields: levy_size (+0x38), the six unit counts (+0x3c..+0x50), galleys (+0x58) and "
              "num_subunits (+0x5c, ctor default 3) land at their offsets");
        Check(specialCount != nullptr && specialCount->offset == 0x54u &&
                  specialCount->width == 4u &&
                  (specialCount->access & kCreateOnly) != 0 &&
                  special != nullptr && special->offset == 0x60u && special->width == 8u &&
                  special->type == Ck2NetValueType::SpecialTroopName &&
                  std::strcmp(special->write, "special-troop-name") == 0 &&
                  (special->access & kCreateOnly) != 0,
              "fields: special_troop_count (+0x54) and special_troop (+0x60, resolver writer) are "
              "the create-only special-troop slot");
        Check(MercField(kind, "father") == nullptr && MercField(kind, "name") == nullptr,
              "fields: father is not a field and name is the identity surface");
        const KindAudit audit = AuditKind(kind);
        Check(!audit.failed && audit.fieldCount == 11 && audit.checked == 10 &&
                  audit.unverifiable == 1,
              "self-check: the mercenary layout audit passes with 10 scalar rows checked and 1 "
              "special-troop name row unverifiable");
    }

    // Create: composition counts, levy_size, num_subunits and the special-troop slot (name
    // resolved through the special_troops registry into +0x60 with count at +0x54).
    {
        resetAll();
        void* shipped = SeedMercenaryStandIn("shipped_merc");
        void* special = SeedSpecialTroopStandIn("horse_archers");
        Check(shipped != nullptr && special != nullptr, "create: the shipped merc and special troop seed");
        FieldBuilder fields;
        fields.Int("levy_size", 4000);
        fields.Int("light_infantry", 1500);
        fields.Int("heavy_infantry", 3000);
        fields.Int("pikemen", 2500);
        fields.Int("light_cavalry", 500);
        fields.Int("knights", 200);
        fields.Int("archers", 1200);
        fields.Int("galleys", 50);
        fields.Int("num_subunits", 4);
        fields.Text("special_troop", "horse_archers");
        fields.Int("special_troop_count", 1500);
        Check(declareContent("mercenary", "testmod", "probe_merc", 0, 0, fields.fields,
                             fields.count) == 1,
              "create: the mercenary declaration records");
        applyContent();
        void* object = mercObject("probe_merc");
        Check(object != nullptr && MercenaryStandInVectorCount() == 2 &&
                  MercenaryStandInVectorAt(0) == shipped &&
                  MercenaryStandInVectorAt(1) == object && g_mercenaryCtorCalls == 2,
              "create: the new mercenary is inserted in the name hash and appended after the "
              "shipped one");
        if (object != nullptr) {
            auto* bytes = static_cast<unsigned char*>(object);
            auto word = [&](std::size_t offset) {
                int value = 0;
                std::memcpy(&value, bytes + offset, sizeof(value));
                return value;
            };
            void* specialPointer = nullptr;
            std::memcpy(&specialPointer, bytes + 0x60, sizeof(specialPointer));
            Check(MercString(object, 0x10) == "probe_merc" &&
                      word(0x38) == 4000 && word(0x3c) == 1500 && word(0x40) == 3000 &&
                      word(0x44) == 2500 && word(0x48) == 500 && word(0x4c) == 200 &&
                      word(0x50) == 1200 && word(0x54) == 1500 && word(0x58) == 50 &&
                      word(0x5c) == 4 && specialPointer == special,
                  "create: name, x1000 composition counts, special-troop count and the resolved "
                  "special-troop pointer land at their offsets");
        }
        clearPending();
        resetApplied();
    }

    // Create default: an empty declaration keeps the ctor defaults (num_subunits 3 and the
    // special-troop sentinel pointer).
    {
        resetAll();
        Check(declareContent("mercenary", "testmod", "default_merc", 0, 0, nullptr, 0) == 1,
              "create default: the empty mercenary declaration records");
        applyContent();
        void* object = mercObject("default_merc");
        if (object != nullptr) {
            auto* bytes = static_cast<unsigned char*>(object);
            int subunits = 0;
            void* specialPointer = nullptr;
            std::memcpy(&subunits, bytes + 0x5c, sizeof(subunits));
            std::memcpy(&specialPointer, bytes + 0x60, sizeof(specialPointer));
            Check(subunits == 3 && specialPointer == SpecialTroopSentinelStandIn(),
                  "create default: num_subunits starts at 3 and the special-troop pointer starts "
                  "at the sentinel");
        } else {
            Check(false, "create default: the empty mercenary object is answerable");
        }
        clearPending();
        resetApplied();
    }

    // Special-troop name miss: an unknown special troop refuses the declaration one line and
    // inserts nothing.
    {
        resetAll();
        SeedMercenaryStandIn("shipped_merc");
        FieldBuilder fields;
        fields.Text("special_troop", "nonexistent_special_troop");
        fields.Int("special_troop_count", 1000);
        Check(declareContent("mercenary", "testmod", "bad_merc", 0, 0, fields.fields,
                             fields.count) == 1,
              "special troop: the unresolved declaration records");
        applyContent();
        Check(mercObject("bad_merc") == nullptr &&
                  PluginLogged("special troop 'nonexistent_special_troop' does not resolve"),
              "special troop: an unresolved name refuses the declaration one line and nothing is "
              "inserted");
        clearPending();
        resetApplied();
    }

    // Modify existing: composition counts, levy_size and num_subunits are written in place; no
    // new object is inserted and the special-troop slot stays untouched.
    {
        resetAll();
        void* shipped = SeedMercenaryStandIn("shipped_merc");
        Check(shipped != nullptr, "modify: the shipped mercenary seeds");
        if (shipped != nullptr) {
            FieldBuilder fields;
            fields.Int("levy_size", 5000);
            fields.Int("pikemen", 750);
            fields.Int("num_subunits", 5);
            Check(declareContent("mercenary", "testmod", "shipped_merc", 0, 0, fields.fields,
                                 fields.count) == 1,
                  "modify: the existing mercenary fields record");
            applyContent();
            auto* bytes = static_cast<unsigned char*>(shipped);
            auto word = [&](std::size_t offset) {
                int value = 0;
                std::memcpy(&value, bytes + offset, sizeof(value));
                return value;
            };
            Check(mercObject("shipped_merc") == shipped && MercenaryStandInVectorCount() == 1 &&
                      PluginLogged("written into the object the registry already answers"),
                  "modify: the existing object is updated in place and nothing is inserted");
            Check(word(0x38) == 5000 && word(0x44) == 750 && word(0x5c) == 5,
                  "modify: levy_size, pikemen and num_subunits are written onto the shipped "
                  "object");
        }
        clearPending();
        resetApplied();
    }

    // Refusals: the special-troop slot is create-only on an existing mercenary, and an unknown
    // key (father) is not in the descriptor.
    {
        resetAll();
        void* shipped = SeedMercenaryStandIn("shipped_merc");
        if (shipped != nullptr) {
            FieldBuilder specialCount;
            specialCount.Int("special_troop_count", 1000);
            Check(declareContent("mercenary", "testmod", "shipped_merc", 0, 0,
                                 specialCount.fields, specialCount.count) == 1,
                  "create-only: the special_troop_count declaration records");
            applyContent();
            Check(PluginLogged("field 'special_troop_count' cannot change on an existing "
                               "definition (create-only)"),
                  "create-only: special_troop_count on an existing mercenary is refused one line");
        }
        clearPending();
        resetApplied();

        resetAll();
        void* shippedAgain = SeedMercenaryStandIn("shipped_merc");
        if (shippedAgain != nullptr) {
            FieldBuilder specialName;
            specialName.Text("special_troop", "horse_archers");
            Check(declareContent("mercenary", "testmod", "shipped_merc", 0, 0,
                                 specialName.fields, specialName.count) == 1,
                  "create-only: the special_troop declaration records");
            applyContent();
            Check(PluginLogged("field 'special_troop' cannot change on an existing definition "
                               "(create-only)"),
                  "create-only: special_troop on an existing mercenary is refused one line");
        }
        clearPending();
        resetApplied();

        resetAll();
        FieldBuilder father;
        father.Int("father", 42);
        Check(declareContent("mercenary", "testmod", "father_merc", 0, 0, father.fields,
                             father.count) == 1,
              "refusal: the father declaration records");
        applyContent();
        Check(PluginLogged("field 'father' is not in the descriptor") &&
                  mercObject("father_merc") == nullptr,
              "refusal: father is not a field and is refused one line");
        clearPending();
        resetApplied();
    }

    setContentRva(0, nullptr);
    setContentRegistry(nullptr);
    ResetMercenaryStandIn();
}

}  // namespace ck2net_test
